#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GObjPC.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"

#include "SR_GameServer/GObjFactory.h"
#include <algorithm>
#include <string>
#include <vector>
#include <strsafe.h>
#include "BSLib/DB/Database.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/Region.h"

// ---------------------------------------------------------------------------------------------
// The lookups of the game world (CGame, g_pGame) and of the object factory

namespace
{

// ---------------------------------------------------------------------------------------------
// CGObj: the TypeID predicates. A TypeID packs bit 0 (cash item), bit 1 (set for characters,
// clear for items and structures), TypeID1 (bits 2 .. 4), TypeID2 (5 .. 6), TypeID3 (7 .. 10)
// and TypeID4 (11 .. 15). Every predicate reads the TypeID with GetTID and tests the fields in
// that order; -1 leaves a field untested.


inline BOOL TypeID_Is(WORD wTypeID, BOOL bBit1, int nTID1, int nTID2, int nTID3, int nTID4)
{
    if (((wTypeID & 2) != 0) != (bBit1 != FALSE))
        return FALSE;
    if (((wTypeID >> 2) & 7) != nTID1)
        return FALSE;
    if (nTID2 >= 0 && ((wTypeID >> 5) & 3) != nTID2)
        return FALSE;
    if (nTID3 >= 0 && ((wTypeID >> 7) & 0xF) != nTID3)
        return FALSE;
    if (nTID4 >= 0 && (wTypeID >> 11) != nTID4)
        return FALSE;
    return TRUE;
}

// An item TypeID 3-<nTID2> whose TypeID3 is one of the two values.
inline BOOL TypeID_IsItemTID3Of(WORD wTypeID, int nTID2, int nTID3A, int nTID3B)
{
    if (!TypeID_Is(wTypeID, FALSE, 3, nTID2, -1, -1))
        return FALSE;
    WORD wTID3 = (WORD)((wTypeID >> 7) & 0xF);
    return wTID3 == nTID3A || wTID3 == nTID3B;
}

}  // namespace

WORD CGObj::ReadTID()
{
    WORD wTypeID;
    return *GetTID(&wTypeID);
}

// The field tests: function, bit 1, TypeID1 .. TypeID4 (slot and address in the comment).
#define GOBJ_TID_PREDICATE(func, bBit1, nTID1, nTID2, nTID3, nTID4)                            \
    BOOL CGObj::func()                                                                      \
    {                                                                                       \
        return TypeID_Is(this->ReadTID(), bBit1, nTID1, nTID2, nTID3, nTID4);            \
    }

// The items whose TypeID3 is one of two values: function, TypeID2, the two TypeID3.
#define GOBJ_TID3_PREDICATE(func, nTID2, nTID3A, nTID3B)                                     \
    BOOL CGObj::func()                                                                      \
    {                                                                                       \
        return TypeID_IsItemTID3Of(this->ReadTID(), nTID2, nTID3A, nTID3B);              \
    }

namespace
{

// ---------------------------------------------------------------------------------------------
// GameWorldContextEX: the position of a game object and the _CharInstanceWorldData records


// The slot of the _CharInstanceWorldData table (CCharInstanceGameWorldData) in g_pShardDB.
const unsigned int GOBJ_CHAR_INSTANCE_WORLD_TABLE = 0x1A;

// sub_4840B0 (region in edi, buffer in esi): the region ID (+0x10 points to it, asserted).
WORD* GameRegion_GetID(void* pRegion, WORD* pwRegionID)
{
    if (!(const WORD*)((const CRegion*)pRegion)->m_pRef)
        BSAssertFail();
    *pwRegionID = *(const WORD*)((const CRegion*)pRegion)->m_pRef;
    return pwRegionID;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CGObj: the reference object

// The flag tests of the reference object (RefObjCommon::Flags): function, the slot that must
// hold, the bit.
#define GOBJ_REF_FLAG(func, gate, nBit)                                                    \
    int CGObj::func()                                                                       \
    {                                                                                       \
        if (!(gate))                                                                        \
            return 0;                                                                       \
        return (m_pRecord->m_pRefObj->Flags >> nBit) & 1;                                   \
    }

// ---------------------------------------------------------------------------------------------
// CGObj: the record accessors and the small slots

// sub_4824F0 (slot 1): the ID of the reference object. A missing reference is asserted and
// still read.
DWORD CGObj::GetRefObjID()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return pRecord->m_pRefObj->ID;
}

// CGObj::vf05 (0x482510): the world / layer DWORD of the context (+0x78) into the buffer.
GOBJ_POSITION* CGObj::GetWorldID(GOBJ_POSITION* pOut)
{
    *(DWORD*)pOut = *(const DWORD*)&m_WorldContext.m_wWorldID;
    return pOut;
}

// CGObj::vf58 (0x4824C0): the code name of the reference object.
const char* CGObj::GetCodeName()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return pRecord->m_pRefObj->CodeName128.c_str();
}

// CGObj::vf222 (0x4823D0): not supported by the base (asserted, 0).
int CGObj::MoveTo(DWORD* pdwWorldRegion, WORD wRegionID, float x, float y, float z, int nMode)
{
    BSAssertFail();
    return 0;
}

// CGObj::vf225 (0x4823E0): clears the dirty group nGroup (0 .. 63, asserted) of the record.
void CGObj::ClearDirty(unsigned int nGroup)
{
    CInstanceObj* pRecord = m_pRecord;
    if (nGroup > 0x3F)
    {
        BSAssertFail();
        return;
    }
    pRecord->m_qwDirty &= ~((unsigned __int64)1 << nGroup);
}

// CGObj::vf226 (0x482420): slot 124 with (1, 0xFF, 0).
BYTE CGObj::SetSpawnLifeState()
{
    return SetLifeState(1, 0xFF, 0.0f);
}

// CGObj::vf230 (0x482440): the direction of the angle on the ground plane (cos, 0, sin).
void CGObj::SetDirection(float fAngle)
{
    float fCos = (float)cos((double)fAngle);
    float fSin = (float)sin((double)fAngle);
    m_vDir.x = fCos;
    m_vDir.y = 0.0f;
    m_vDir.z = fSin;
}

// CGObj::vf234 (0x482490): the price of the reference object.
int CGObj::GetRefPrice()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return pRecord->m_pRefObj->Price;
}

// CGObj::vf235 (0x482520)
void CGObj::SetRegion(void* pRegion)
{
    m_pRegion = static_cast<CRegion*>(pRegion);
}

// Characters (bit 1 set, TypeID1 1)
GOBJ_TID_PREDICATE(IsChar,              TRUE,  1, -1, -1, -1)   // 6   0x482530

GOBJ_TID_PREDICATE(IsPC,                TRUE,  1,  1, -1, -1)   // 7   0x482560

GOBJ_TID_PREDICATE(IsNPC,               TRUE,  1,  2, -1, -1)   // 8   0x482590

GOBJ_TID_PREDICATE(IsNPCNPC,            TRUE,  1,  2,  2, -1)   // 9   0x4825C0

GOBJ_TID_PREDICATE(IsMonster,           TRUE,  1,  2,  1, -1)   // 10  0x482600

GOBJ_TID_PREDICATE(IsThiefMonster,      TRUE,  1,  2,  1,  2)   // 237 0x482640

GOBJ_TID_PREDICATE(IsMonsterType1,      TRUE,  1,  2,  1,  1)   // 238 0x482690

GOBJ_TID_PREDICATE(IsHunterMonster,     TRUE,  1,  2,  1,  3)   // 239 0x4826E0

GOBJ_TID_PREDICATE(IsMonsterType5,      TRUE,  1,  2,  1,  5)   // 240 0x482730

GOBJ_TID_PREDICATE(IsCOS,               TRUE,  1,  2,  3, -1)   // 11  0x4827B0

GOBJ_TID_PREDICATE(IsCart,              TRUE,  1,  2,  3,  2)   // 12  0x4827F0

GOBJ_TID_PREDICATE(IsVehicle,           TRUE,  1,  2,  3,  1)   // 13  0x482840

GOBJ_TID_PREDICATE(IsGoldPet,           TRUE,  1,  2,  3,  3)   // 270 0x4838E0

GOBJ_TID_PREDICATE(IsSilkPet,           TRUE,  1,  2,  3,  4)   // 271 0x483930

GOBJ_TID_PREDICATE(IsMercenary,         TRUE,  1,  2,  3,  5)   // 15  0x483980

GOBJ_TID_PREDICATE(IsSiegeObject,       TRUE,  1,  2,  4, -1)   // 241 0x482890

GOBJ_TID_PREDICATE(IsSiegeObjectType1,  TRUE,  1,  2,  4,  1)   // 242 0x4828D0

GOBJ_TID_PREDICATE(IsSiegeObjectType2,  TRUE,  1,  2,  4,  2)   // 244 0x482970

GOBJ_TID_PREDICATE(IsSiegeObjectType3,  TRUE,  1,  2,  4,  3)   // 245 0x4829C0

GOBJ_TID_PREDICATE(IsSiegeObjectType4,  TRUE,  1,  2,  4,  4)   // 243 0x482920

GOBJ_TID_PREDICATE(IsSiegeStruct,       TRUE,  1,  2,  5, -1)   // 248 0x482AB0

GOBJ_TID_PREDICATE(IsSiegeStructType1,  TRUE,  1,  2,  5,  1)   // 249 0x482AF0

GOBJ_TID_PREDICATE(IsSiegeStructType2,  TRUE,  1,  2,  5,  2)   // 250 0x482B40

GOBJ_TID_PREDICATE(IsSiegeStructType3,  TRUE,  1,  2,  5,  3)   // 251 0x482B90

GOBJ_TID_PREDICATE(IsSiegeStructType4,  TRUE,  1,  2,  5,  4)   // 252 0x482BE0

GOBJ_TID_PREDICATE(IsSiegeStructType5,  TRUE,  1,  2,  5,  5)   // 253 0x482C30

GOBJ_TID_PREDICATE(IsSiegeStructType6,  TRUE,  1,  2,  5,  6)   // 254 0x482C80

// Structures (TypeID1 4)
GOBJ_TID_PREDICATE(IsStruct,            FALSE, 4, -1, -1, -1)   // 17  0x482D20

GOBJ_TID_PREDICATE(IsTeleportGate,      FALSE, 4,  1, -1, -1)   // 37  0x483490

GOBJ_TID_PREDICATE(IsEventZone,         FALSE, 4,  2, -1, -1)   // 256 0x482D50

// Items (TypeID1 3): equipment (TypeID2 1)
GOBJ_TID_PREDICATE(IsEquip,             FALSE, 3,  1, -1, -1)   // 33  0x483210

GOBJ_TID_PREDICATE(IsWeapon,            FALSE, 3,  1,  6, -1)   // 34  0x4833E0

GOBJ_TID_PREDICATE(IsBow,               FALSE, 3,  1,  6,  6)   // 40  0x4835D0

GOBJ_TID_PREDICATE(IsCrossBow,          FALSE, 3,  1,  6, 12)   // 41  0x483620

GOBJ_TID_PREDICATE(IsWeaponType16,      FALSE, 3,  1,  6, 16)   // 255 0x482CD0

GOBJ_TID_PREDICATE(IsJobEquip,          FALSE, 3,  1,  7, -1)   // 260 0x483240

GOBJ_TID_PREDICATE(IsTraderSuit,        FALSE, 3,  1,  7,  1)   // 262 0x4832A0

GOBJ_TID_PREDICATE(IsJobSuitType2,      FALSE, 3,  1,  7,  2)   // 263 0x4832F0

GOBJ_TID_PREDICATE(IsJobSuitType3,      FALSE, 3,  1,  7,  3)   // 264 0x483340

GOBJ_TID_PREDICATE(IsFreeBattleEquip,   FALSE, 3,  1,  7,  5)   // 45  0x483800

GOBJ_TID_PREDICATE(IsAvatarType4,       FALSE, 3,  1, 13,  4)   // 265 0x483390

GOBJ_TID_PREDICATE(IsAvatarItem,        FALSE, 3,  1, 13, -1)   // 277 0x483B70

GOBJ_TID_PREDICATE(IsAvatarType1,       FALSE, 3,  1, 13,  1)   // 280 0x483BD0

GOBJ_TID_PREDICATE(IsAvatarType2,       FALSE, 3,  1, 13,  2)   // 281 0x483C20

GOBJ_TID_PREDICATE(IsAvatarType3,       FALSE, 3,  1, 13,  3)   // 279 0x483C70

// Slots 282 / 283 (folded with slot 279 / 265 in the original: the same bodies).
GOBJ_TID_PREDICATE(IsAvatarType3_2,     FALSE, 3,  1, 13,  3)   // 282 0x483C70

GOBJ_TID_PREDICATE(IsAvatarType4_2,     FALSE, 3,  1, 13,  4)   // 283 0x483390

GOBJ_TID_PREDICATE(IsDevilSpirit,       FALSE, 3,  1, 14, -1)   // 284 0x483CC0

// Items: containers (TypeID2 2)
GOBJ_TID_PREDICATE(IsContainerItem,     FALSE, 3,  2, -1, -1)   // 20  0x4839D0

GOBJ_TID_PREDICATE(IsContainerSummonerItem, FALSE, 3, 2, 1, -1) // 21  0x483A00

// Items: expendables (TypeID2 3)
GOBJ_TID_PREDICATE(IsItem,              FALSE, 3, -1, -1, -1)   // 18  0x482D80

GOBJ_TID_PREDICATE(IsExpendables,       FALSE, 3,  3, -1, -1)   // 19  0x482DB0

GOBJ_TID_PREDICATE(IsHPPotion,          FALSE, 3,  3,  1,  1)   // 28  0x483030

GOBJ_TID_PREDICATE(IsMPPotion,          FALSE, 3,  3,  1,  2)   // 29  0x483080

GOBJ_TID_PREDICATE(IsElixir,            FALSE, 3,  3,  1,  3)   // 30  0x4830D0

GOBJ_TID_PREDICATE(IsPotionType10,      FALSE, 3,  3,  1, 10)   // 247 0x482A60

GOBJ_TID_PREDICATE(IsScroll,            FALSE, 3,  3,  3, -1)   // 24  0x482F10

GOBJ_TID_PREDICATE(IsTownPortal,        FALSE, 3,  3,  3,  1)   // 32  0x4831C0

GOBJ_TID_PREDICATE(IsSummonScroll,      FALSE, 3,  3,  3,  2)   // 42  0x483670

GOBJ_TID_PREDICATE(IsBullet,            FALSE, 3,  3,  4, -1)   // 25  0x482F50

GOBJ_TID_PREDICATE(IsArrow,             FALSE, 3,  3,  4,  1)   // 26  0x482F90

GOBJ_TID_PREDICATE(IsBolt,              FALSE, 3,  3,  4,  2)   // 27  0x482FE0

GOBJ_TID_PREDICATE(IsGoldType1,         FALSE, 3,  3,  5,  1)   // 259 0x483170

GOBJ_TID_PREDICATE(IsTypeID_3_3_6_2,    FALSE, 3,  3,  6,  2)   // 246 0x482A10

GOBJ_TID_PREDICATE(IsSpecialty,         FALSE, 3,  3,  8, -1)   // 22  0x482DE0

GOBJ_TID_PREDICATE(IsSpecialtyType1,    FALSE, 3,  3,  8,  1)   // 258 0x482E70

GOBJ_TID_PREDICATE(IsSpecialtyType2,    FALSE, 3,  3,  8,  2)   // 257 0x482E20

GOBJ_TID_PREDICATE(IsQuest_n_EventItem, FALSE, 3,  3,  9, -1)   // 46  0x483850

GOBJ_TID_PREDICATE(IsReinforceRecipe,   FALSE, 3,  3, 10,  1)   // 43  0x4836C0

GOBJ_TID_PREDICATE(IsReinforceProbUP,   FALSE, 3,  3, 10,  2)   // 44  0x4837B0

GOBJ_TID_PREDICATE(IsReinforceType4,    FALSE, 3,  3, 10,  4)   // 268 0x483710

GOBJ_TID_PREDICATE(IsTypeID_3_3_14,     FALSE, 3,  3, 14, -1)   // 272 0x483A40

GOBJ_TID_PREDICATE(IsTypeID_3_3_14_1,   FALSE, 3,  3, 14,  1)   // 273 0x483A80

GOBJ_TID_PREDICATE(IsTypeID_3_3_14_2,   FALSE, 3,  3, 14,  2)   // 274 0x483AD0

GOBJ_TID_PREDICATE(IsTypeID_3_3_15,     FALSE, 3,  3, 15, -1)   // 275 0x483B20

GOBJ_TID_PREDICATE(IsScrollType10,      FALSE, 3,  3,  3, 10)   // 285 0x483D00

GOBJ_TID3_PREDICATE(IsPotion,    3,  1,  2)     // 23  0x482EC0

GOBJ_TID3_PREDICATE(IsAccessory, 1,  5, 12)     // 36  0x483440

GOBJ_TID3_PREDICATE(IsRobe,      1,  1,  9)     // 38  0x4834E0

GOBJ_TID3_PREDICATE(IsLightArmor, 1,  2, 10)    // 266 0x483530

GOBJ_TID3_PREDICATE(IsHeavyArmor, 1,  3, 11)    // 267 0x483580

GOBJ_TID3_PREDICATE(IsAlchemyItem, 3, 10, 11)   // 269 0x483760

// CGObj::vf14 (0x4838C0): RefTypeID_Is_1_2_3_PetCOS (0x44B460), TypeID 1-2-3-3 or 1-2-3-4.
BOOL CGObj::IsPet()
{
    return InstanceRecord_IsCOSTypeID4_3or4(ReadTID());
}

// CGObj::vf16 (0x482780): a COS (slot 11) whose reference object has a default skill.
BOOL CGObj::IsAttackableCOS()
{
    return IsCOS() && ((const RefObjChar*)m_pRecord->m_pRefObj)->HasDefaultSkill;
}

// CGObj::vf31 (0x483120): TypeID 3-3-5 with any TypeID4 but 1.
BOOL CGObj::IsGold()
{
    WORD wTypeID = ReadTID();
    return TypeID_Is(wTypeID, FALSE, 3, 3, 5, -1) && (wTypeID >> 11) != 1;
}

// CGObj::vf35 (0x483420)
BOOL CGObj::IsShield()
{
    WORD wTypeID;
    return TypeID_IsShield(GetTID(&wTypeID));
}

// CGObj::vf39 (0x4834C0)
BOOL CGObj::IsArmor()
{
    WORD wTypeID;
    return TypeID_IsArmor(GetTID(&wTypeID));
}

// CGObj::vf261 (0x483280)
BOOL CGObj::IsJobSuit()
{
    WORD wTypeID;
    return TypeID_Is3_1_7_123(GetTID(&wTypeID));
}

// CGObj::vf47 (0x483890): an item (TypeID1 3) with the cash item bit.
BOOL CGObj::IsCashItem()
{
    WORD wTypeID = ReadTID();
    return (wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0xC && (wTypeID & 1) != 0;
}

// sub_484050: the ID is dropped when it is in use; 0 is ignored.
void CGObjFactory::ReleaseGameID(DWORD dwGameID)
{
    if (!dwGameID)
        return;
    stdext::hash_set<DWORD>& setID = m_IDAllocator.m_setID;
    stdext::hash_set<DWORD>::iterator it = setID.find(dwGameID);
    if (it != setID.end())
        setID.erase(it);
}

GameWorldContextEX::GameWorldContextEX()
{
    m_pLayer = NULL;
    m_pGameWorld = NULL;
    m_pActiveData = NULL;
    m_pController = NULL;
}

GameWorldContextEX::~GameWorldContextEX()
{
    Clear();
}

void GameWorldContextEX::Clear()
{
    m_pLayer = NULL;
    m_pGameWorld = NULL;
    m_pController = NULL;
    ReleaseInstanceData();
    m_dw08 = 0;
    m_fX = 0.0f;
    m_wRegionID = 0;
    m_fY = 0.0f;
    m_fZ = 0.0f;
}

void GameWorldContextEX::AddInstanceData(std::list<CCharInstanceGameWorldData*>* pList)
{
    for (std::list<CCharInstanceGameWorldData*>::iterator it = pList->begin();
         it != pList->end(); ++it)
    {
        CCharInstanceGameWorldData* pData = *it;
        if (GetSingleton_CGameWorldMgr()->IsInstanceDataOpen(pData) && pData->IsActivated == 1)
            m_pActiveData = pData;
        m_vecInstanceData.push_back(pData);
    }
}

void GameWorldContextEX::CollectSaveQuery(std::list<std::string>* pList)
{
    CCharInstanceGameWorldData* pData = m_pActiveData;
    if (!pData)
        return;
    if ((WORD)pData->WorldID >= 0xFFFF)
        BSAssertFail();
    const CDBTableInfo& info = CCharInstanceGameWorldData::s_TableInfo;
    DBRecord_SetColumn(pData, info, pData->RegionID, (short)m_wRegionID, 3);
    DBRecord_SetColumn(pData, info, pData->PosX, (int)m_fX, 3);
    DBRecord_SetColumn(pData, info, pData->PosY, (int)m_fY, 3);
    DBRecord_SetColumn(pData, info, pData->PosZ, (int)m_fZ, 3);
    std::string strQuery;
    pData->BuildUpdate(strQuery, -1);
    if (strQuery.size() != 0)
        pList->push_back(strQuery);
}

CCharInstanceGameWorldData* GameWorldContextEX::FindInstanceData(const WORD* pwWorldID)
{
    for (std::vector<CCharInstanceGameWorldData*>::iterator it = m_vecInstanceData.begin();
         it != m_vecInstanceData.end(); ++it)
    {
        if ((DWORD)(*it)->WorldID == *pwWorldID)
            return *it;
    }
    return NULL;
}

BOOL GameWorldContextEX::RemoveInstanceData(const WORD* pwWorldID)
{
    if (m_vecInstanceData.empty())
        return FALSE;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(GOBJ_CHAR_INSTANCE_WORLD_TABLE);
    if (!pTable)
        BSAssertFail();
    for (std::vector<CCharInstanceGameWorldData*>::iterator it = m_vecInstanceData.begin();
         it != m_vecInstanceData.end(); ++it)
    {
        CCharInstanceGameWorldData* pData = *it;
        if (pData && (DWORD)pData->WorldID == *pwWorldID)
        {
            if (pData == m_pActiveData)
                m_pActiveData = NULL;
            pTable->FreeRecord(pData);
            m_vecInstanceData.erase(it);
            return TRUE;
        }
    }
    return FALSE;
}

void GameWorldContextEX::ReleaseInstanceData()
{
    if (!m_vecInstanceData.empty())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(GOBJ_CHAR_INSTANCE_WORLD_TABLE);
        if (!pTable)
            BSAssertFail();
        for (std::vector<CCharInstanceGameWorldData*>::iterator it = m_vecInstanceData.begin();
             it != m_vecInstanceData.end(); ++it)
        {
            if (pTable)
                pTable->FreeRecord(*it);
        }
        m_vecInstanceData.erase(m_vecInstanceData.begin(), m_vecInstanceData.end());
    }
    m_pActiveData = NULL;
}

CCharInstanceGameWorldData* GameWorldContextEX::FindLastEnteredInstanceData()
{
    CCharInstanceGameWorldData* pLast = NULL;
    for (std::vector<CCharInstanceGameWorldData*>::iterator it = m_vecInstanceData.begin();
         it != m_vecInstanceData.end(); ++it)
    {
        CCharInstanceGameWorldData* pData = *it;
        if (!pLast)
            pLast = pData;
        const TIMESTAMP_STRUCT& last = pLast->LastEnterTime;
        CDateTime timeLast(last.year, last.month, last.day, last.hour, last.minute, last.second);
        const TIMESTAMP_STRUCT& cur = pData->LastEnterTime;
        CDateTime timeData(cur.year, cur.month, cur.day, cur.hour, cur.minute, cur.second);
        if ((timeData - timeLast).m_lSpan > 0)
            pLast = pData;
    }
    return pLast;
}

// ---------------------------------------------------------------------------------------------
// CGObj: construction, reset, release

BS_IMPLEMENT_RUNTIME_CLASS(CGObj, NULL, NULL, &CBase::classCBase)

// CGObj::vf299 (0x484040)
void CGObj::SetRegionLink(void* pLink, DWORD dwArg2)
{
    m_pRegionLink = pLink;
}

// CGObj::vf82 (0x484030)
int CGObj::SetEventResult(DWORD dwArg1)
{
    m_dwEventResult = dwArg1;
    return (int)dwArg1;
}

GOBJ_REF_FLAG(CanTrade,  IsItem(), 0)               // 49  0x483D50

GOBJ_REF_FLAG(CanSell,   IsItem() || IsCOS(), 1)    // 50  0x483D80

// BUG(GS-553): bit 3 (0x8) is never set by RefObjCommon::Read; always FALSE.
GOBJ_REF_FLAG(CanBorrow, IsItem(), 3)               // 51  0x483DB0

GOBJ_REF_FLAG(CanDrop,   IsItem(), 4)               // 52  0x483DE0

GOBJ_REF_FLAG(CanPick,   IsItem(), 5)               // 53  0x483E50

GOBJ_REF_FLAG(CanRepair, IsItem(), 6)               // 54  0x483E80

GOBJ_REF_FLAG(CanRevive, IsItem(), 7)               // 55  0x483EB0

GOBJ_REF_FLAG(CanUse,    IsItem(), 8)               // 56  0x483EE0

GOBJ_REF_FLAG(CanThrow,  IsItem(), 9)               // 57  0x483F10

GOBJ_REF_FLAG(CanBeVehicle, IsCOS(), 10)            // 287 0x483F40

GOBJ_REF_FLAG(CanControl, IsCOS(), 11)              // 288 0x483F70

GOBJ_REF_FLAG(CanBorrowFlag80, IsItem(), 12)        // 289 0x483FA0

GOBJ_REF_FLAG(CanBorrowFlag40, IsItem(), 13)        // 290 0x483FD0

GOBJ_REF_FLAG(CanDropFlag2, IsItem() && IsCashItem() != 1, 14) // 286 0x483E10

// CGObj::vf276 (0x483B60)
BOOL CGObj::HasFortressID()
{
    return m_dwFortressID != 0;
}

// CGObj::vf278 (0x483BB0)
BOOL CGObj::vf278()
{
    WORD wTypeID;
    return TypeID_Is3_1_13_124(GetTID(&wTypeID));
}

// CGObj::vf291 (0x484000) / vf292 (0x484010): a BYTE from / into the message.
BYTE CGObj::ReadMoveState(CMsg* pMsg)
{
    return pMsg->ReadForwardOnly<BYTE>();
}

void CGObj::WriteMoveState(CMsg* pMsg, BYTE byValue)
{
    pMsg->WriteBytes(&byValue, 1);
}

#undef GOBJ_TID_PREDICATE
#undef GOBJ_TID3_PREDICATE
#undef GOBJ_REF_FLAG
