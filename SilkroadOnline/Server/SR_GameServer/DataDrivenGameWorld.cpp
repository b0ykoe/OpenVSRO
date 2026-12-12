#include "SR_GameServer/DataDrivenGameWorld.h"

#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr, CGameWorldLayer
#include "SR_GameServer/EventHandlers.h"        // CReferenceData::GetParamString
#include "SR_GameServer/GameAI.h"               // CGameAI::FindForRef
#include "SR_GameServer/GameExtern.h"           // GetSingleton_CGameAI, GetSingleton_CGuildWarManager
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"      // CReferenceData::FindWorld, CGObjPC::HasServiceEntry
#include "SR_GameServer/AssociationReputationMgr.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"           // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GObj.h"                 // CReferenceData::GetParamInt / Float
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_COSManager.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SiegeFortressCommon.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/BoxOffice.h"             // CWicket::EnterInstance
#include "SR_GameServer/GameWorldContextEX.h"    // GameWorldContextEX::FindInstanceData
#include "SR_GameServer/GObjRelationMgr.h"       // GameMsg_Alloc
#include "BSLib/Util/DateTimeUtil.h"           // GM_GetLocalTimestamp
#include "BSNet/Msg.h"

// DataDrivenGameWorld.cpp: the members of CDataDrivenGameWorld ported so far (chunk 50), and
// two game server members of CReferenceData linked in this obj.

namespace
{

// CompareStringA(0x400, 0, ...) == CSTR_EQUAL (the binary takes the lengths with lstrlenA).
BOOL IsEqualLocale(const char* pszA, const char* pszB)
{
    int nLenB = lstrlenA(pszB);
    int nLenA = lstrlenA(pszA);
    return CompareStringA(0x400, 0, pszA, nLenA, pszB, nLenB) == 2;
}

CReferenceData* GameRefData()
{
    return GetSingleton_CGameReferenceData();
}

// The parameter readers of LoadParams: the group is the world reference's
// ConfigGroupCodeName128; each read asserts the reference data first.
BOOL ReadParamString(const char* pszName, const RefGameWorld* pRef, std::string& strOut)
{
    return GetSingleton_CGameReferenceData()->GetParamString(pszName, pRef->ConfigGroupCodeName128,
                                                             strOut);
}

BOOL ReadParamInt(const char* pszName, const RefGameWorld* pRef, int* pnValue)
{
    return GetSingleton_CGameReferenceData()->GetParamInt(pszName,
                                                          (const BYTE*)&pRef->ConfigGroupCodeName128,
                                                          pnValue);
}

BOOL ReadParamFloat(const char* pszName, const RefGameWorld* pRef, float* pfValue)
{
    return GetSingleton_CGameReferenceData()->GetParamFloat(pszName,
                                                            (const BYTE*)&pRef->ConfigGroupCodeName128,
                                                            pfValue);
}

// A parameter "ON" sets the flag to 1; anything else leaves it.
void ReadParamOn(const char* pszName, const RefGameWorld* pRef, std::string& strValue,
                 DWORD* pbFlag)
{
    strValue.assign("", (size_t)0);
    if (ReadParamString(pszName, pRef, strValue) == 1 && IsEqualLocale(strValue.c_str(), "ON"))
        *pbFlag = 1;
}

// The ON flags read in one row (the order of the binary).
struct DDGW_FLAG_PARAM
{
    const char*                     pszName;
    DWORD CDataDrivenGameWorld::*   pMember;
};

const DDGW_FLAG_PARAM s_aEnterFlags1[] =
{
    { "ENTER_LIMIT_CONDITION_PARTY",                &CDataDrivenGameWorld::m_bLimitParty },
    { "ENTER_LIMIT_CONDITION_GAME_WORLD_ASSIGNED",  &CDataDrivenGameWorld::m_bLimitWorldAssigned },
    { "ENTER_LIMIT_CONDITION_JOB_CLOTHES_PUT_ON",   &CDataDrivenGameWorld::m_bLimitJobSuitOn },
    { "ENTER_LIMIT_CONDITION_JOB_CLOTHES_TAKE_OFF", &CDataDrivenGameWorld::m_bLimitJobSuitOff },
};

const DDGW_FLAG_PARAM s_aEnterFlags2[] =
{
    { "ENTER_LIMIT_CONDITION_RIDE_COS_RIDING",      &CDataDrivenGameWorld::m_bLimitRiding },
    { "ENTER_LIMIT_CONDITION_RIDE_COS_NOT_RIDING",  &CDataDrivenGameWorld::m_bLimitNotRiding },
    { "ENTER_LIMIT_CONDITION_TRADE_COS_RIDING",     &CDataDrivenGameWorld::m_bLimitCart },
    { "ENTER_LIMIT_CONDITION_TRADE_COS_NOT_RIDING", &CDataDrivenGameWorld::m_bLimitNoCart },
    { "ENTER_LIMIT_CONDITION_FRPVP_VOUCHER_PUT_ON", &CDataDrivenGameWorld::m_bLimitFreeBattleOn },
    { "ENTER_LIMIT_CONDITION_FRPVP_VOUCHER_TAKE_OFF", &CDataDrivenGameWorld::m_bLimitFreeBattleOff },
};

const DDGW_FLAG_PARAM s_aSpawnFlags[] =
{
    { "CONTROL_NOTIFY_SPAWN_UNIQUE_MONSTER_MSG",    &CDataDrivenGameWorld::m_bNotifyUniqueSpawn },
};

const DDGW_FLAG_PARAM s_aLateFlags[] =
{
    { "ENTERWORLD_LIMIT_CONDITION_FLEAMARKET",      &CDataDrivenGameWorld::m_bLimitStall },
    { "ENTERWORLD_LIMIT_CONDITION_TRADE",           &CDataDrivenGameWorld::m_bLimitTrade },
    { "CAN_WEARING_CONDITION_TRIJOB_EQUIP",         &CDataDrivenGameWorld::m_bWearTrijobEquip },
    { "CAN_WEARING_CONDITION_FREEBATTLE_EQUIP",     &CDataDrivenGameWorld::m_bWearFreeBattleEquip },
};

// The level limits (an int read into a BYTE; the local is 0 before each read).
struct DDGW_BYTE_PARAM
{
    const char*                     pszName;
    BYTE CDataDrivenGameWorld::*    pMember;
};

const DDGW_BYTE_PARAM s_aLevelParams[] =
{
    { "ENTER_LIMIT_CONDITION_LEVEL_MINIMUM_NUM",     &CDataDrivenGameWorld::m_byLevelMin },
    { "ENTER_LIMIT_CONDITION_LEVEL_MAXIMUM_NUM",     &CDataDrivenGameWorld::m_byLevelMax },
    { "ENTER_LIMIT_CONDITION_MAX_LEVEL_MINIMUM_NUM", &CDataDrivenGameWorld::m_byMaxLevelMin },
    { "ENTER_LIMIT_CONDITION_MAX_LEVEL_MAXIMUM_NUM", &CDataDrivenGameWorld::m_byMaxLevelMax },
};

// One special target (FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_*_<suffix>).
void ReadSpecialTarget(const RefGameWorld* pRef, std::string& strValue, const char* pszWorld,
                       const char* pszRegion, const char* pszX, const char* pszY,
                       const char* pszZ, WORD* pwWorldID, GOBJ_ENTRY_POINT* pPoint)
{
    strValue.assign("", (size_t)0);
    if (ReadParamString(pszWorld, pRef, strValue) == 1)
    {
        const BYTE* pWorld = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName(strValue);
        if (pWorld)
            *pwWorldID = *(const WORD*)pWorld;
    }
    int nValue = 0;
    if (ReadParamInt(pszRegion, pRef, &nValue) == 1)
        pPoint->wRegionID = (WORD)nValue;
    float fValue = 0.0f;
    if (ReadParamFloat(pszX, pRef, &fValue) == 1)
        pPoint->vPos.x = fValue;
    fValue = 0.0f;
    if (ReadParamFloat(pszY, pRef, &fValue) == 1)
        pPoint->vPos.y = fValue;
    fValue = 0.0f;
    if (ReadParamFloat(pszZ, pRef, &fValue) == 1)
        pPoint->vPos.z = fValue;
}

// The temple association users of the reputation manager (CAssociationReputationMgr):
// traders + hunters and thieves.
void GetTempleUserCounts(int* pnMerchantHunter, int* pnThief)
{
    CAssociationReputationMgr* pMgr = GetSingleton_CGuildWarManager();
    *pnMerchantHunter = (int)pMgr->m_listMerchant.size()
                      + (int)pMgr->m_listHunter.size();
    *pnThief = (int)pMgr->m_listThief.size();
}

// The objects of a layer get SetLifeState(3, 255, 0) and leave the vector.
void ReleaseObjects(std::vector<CGObj*>* pvecObject)
{
    size_t nCount = pvecObject->size();
    for (size_t i = 0; i < nCount; ++i)
    {
        CGObj* pObj = pvecObject->at(i);
        if (pObj)
            pObj->SetLifeState(3, 255, 0.0f);
    }
    pvecObject->erase(pvecObject->begin(), pvecObject->end());
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CReferenceData (game server only)

// sub_60B960
RefGameWorldGroup* CReferenceData::FindGameWorldGroup(int nGroupID)
{
    RefGameWorldGroupMap::iterator it = m_mapGameWorldGroup.find(nGroupID);
    if (it == m_mapGameWorldGroup.end())
        return NULL;
    return it->second;
}

// sub_60B640
BOOL CReferenceData::GetGroupCoolTime(const std::string* pstrGroup, int* pnValue)
{
    typedef RefGameWorldGroupConfigMap::iterator Iter;
    Iter itEnd = m_mmapGameWorldGroupConfig.upper_bound(*pstrGroup);
    for (Iter it = m_mmapGameWorldGroupConfig.lower_bound(*pstrGroup); it != itEnd; ++it)
    {
        RefGameWorldGroupConfig* pConfig = it->second;
        if (IsEqualLocale(pConfig->ValueCodeName128.c_str(), "ENTER_WORLD_GROUP_COOL_TIME")
            && IsEqualLocale(pConfig->Type.c_str(), "INT32"))
        {
            *pnValue = (int)_atoi64(pConfig->Value.c_str());
            return TRUE;
        }
    }
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// CDataDrivenGameWorld

// CDataDrivenGameWorld::dtor (0x6085A0): the members' destructors, then CGameWorld::dtor.
CDataDrivenGameWorld::~CDataDrivenGameWorld()
{
}

// CDataDrivenGameWorld::vf04
void CDataDrivenGameWorld::Release()
{
    CGameWorld::Release();
    ReleaseLayerObjects();
}

// CDataDrivenGameWorld::vf06
void* CDataDrivenGameWorld::SpawnObject(DWORD dwWorldRegion, INT_PTR nOwner, const BYTE* pRefObj,
                                        INT_PTR nArg6, INT_PTR nAI, GOBJ_PLACE* pPlace,
                                            float fAngle,
                                        DWORD dwFlags, INT_PTR nArg11, float f3)
{
    if (!m_bPartyMonsterSpawn)
    {
        BYTE byKind = (BYTE)dwFlags;
        BYTE byHigh = ((byKind & 0xF0) == 0x10) ? 0 : (BYTE)(byKind >> 4);
        dwFlags = (dwFlags & ~0xFFu) | (BYTE)((byKind & 0x0F) | (byHigh << 4));
    }
    return CGameWorld::SpawnObject(dwWorldRegion, nOwner, pRefObj, nArg6, nAI, pPlace, fAngle,
                                   dwFlags, nArg11, f3);
}

// CDataDrivenGameWorld::vf10
INT_PTR CDataDrivenGameWorld::Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1,
                                     DWORD dwArg2)
{
    if (*pwWorldID != (WORD)m_pRef->ID)
        BSAssertFail();
    return CGameWorld::Slot10(pwWorldID, wKind, dwArg1, dwArg2);
}

// CDataDrivenGameWorld::vf14 (0x60A070; CGameWorld_Normalize_A inherits it): CGameWorld's entry,
// then for a player: the temple user list (USER_COUNTING_ON_TEMPLE_ASSOCIATION) and the group
// cool time: a player with the entry of the group must have it for this layer's instance (31),
// else the entry is registered (timed job kind 12, the group's seconds, the instance ID). 2
// (asserted) without the layer or when the registration fails. The world ID 0xFFFF asserts.
BYTE CDataDrivenGameWorld::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    BYTE byResult = CGameWorld::OnObjectEnter(wLayerID, pObj);
    if (byResult != 1)
        return byResult;
    if ((WORD)m_pRef->ID >= 0xFFFF)
        BSAssertFail();
    if (pObj->IsPC() != 1 || !m_pRef)
        return 1;
    CGObjPC* pPC = (CGObjPC*)pObj;
    if (m_bUserCountingTemple == 1)
        GetSingleton_CGuildWarManager()->AddTempleUser(pPC);
    if (!m_dwCoolTimeGroupID || m_bCoolTime != 1)
        return 1;
    if (pPC->HasTimedJob(TIMED_JOB_ENTER_WORLD_GROUP, m_dwCoolTimeGroupID) == 1)
    {
        CTimedJob* pEntry = pPC->FindEnterWorldGroupJob(m_dwCoolTimeGroupID);
        if (!pEntry)
            return 31;
        CGameWorldLayer* pLayer = GetLayer(wLayerID);
        if (!pLayer)
        {
            BSAssertFail();
            return 2;
        }
        if ((DWORD)pEntry->GetData1() != pLayer->m_dwInstanceID)
            return 31;
        return 1;
    }
    CGameWorldLayer* pLayer = GetLayer(wLayerID);
    if (!pLayer
        || !pPC->RegisterTimedJob(12, m_dwCoolTimeGroupID, m_dwCoolTimeSeconds,
                                  (int)pLayer->m_dwInstanceID, 0, 0, 0, 0, 0, 0))
    {
        BSAssertFail();
        return 2;
    }
    return 1;
}

// CDataDrivenGameWorld::vf16 (0x609850): CGameWorld::Update; with ENTER_LIMIT_CONDITION_PARTY
// every layer (checked index) removes its players without a party.
void CDataDrivenGameWorld::Update()
{
    CGameWorld::Update();
    if (m_bLimitParty != 1)
        return;
    LayerVector* pLayers = GetLayers();
    DWORD dwCount = (DWORD)pLayers->size();
    for (DWORD i = 0; i < dwCount; ++i)
    {
        CGameWorldLayer* pLayer = pLayers->at(i);
        if (pLayer)
            pLayer->RemovePCsWithoutParty();
    }
}

// CDataDrivenGameWorld::vf15
BYTE CDataDrivenGameWorld::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    BYTE byResult = CGameWorld::OnPCLeave(pPC, wLayerID);
    if (byResult != 1)
        return byResult;
    if (pPC->IsPC() == 1 && m_pRef)
    {
        if (m_bUserCountingTemple == 1)
            GetSingleton_CGuildWarManager()->RemoveTempleUser(pPC);
        if (m_bSiegeDungeon)
        {
            CGameWorldLayer* pLayer = GetLayer(wLayerID);
            if (pLayer)
            {
                DWORD dwFortressID = pLayer->m_Param.m_dw8;
                CSiegeFortress* pFortress =
                    GetSingleton_CSiegeFortressMgr()->FindFortress(dwFortressID);
                if (!pFortress)
                {
                    BSAssertFail();
                    return 2;
                }
                pFortress->SendKind25ToShardManager();
            }
        }
    }
    return 1;
}

// CDataDrivenGameWorld::vf17
BYTE CDataDrivenGameWorld::CloseLayer(WORD wLayerID)
{
    ReleaseLayerObjects(wLayerID);
    return CGameWorld::CloseLayer(wLayerID);
}

// CDataDrivenGameWorld::vf19
int CDataDrivenGameWorld::IsSiegeDungeon()
{
    return (int)m_bSiegeDungeon;
}

// CDataDrivenGameWorld::vf20
DWORD CDataDrivenGameWorld::CheckEnter(CGObjPC* pPC, WORD wLayerID)
{
    DWORD dwResult = CGameWorld::CheckEnter(pPC, wLayerID);
    if ((WORD)dwResult != 1)
        return dwResult;
    if ((WORD)m_pRef->ID == 0xFFFF)
        BSAssertFail();
    if (IsEqualLocale(m_strEnterLimit.c_str(), "LIMIT"))
        return 16;
    if (m_bLimitParty == 1)
    {
        CParty* pParty = pPC->m_pParty;
        if (!pParty || (int)pParty->m_listMember.size() < 2)
            return 19;
    }
    if (m_bLimitJobSuitOn == 1)
    {
        CGItem* pSuit = pPC->m_Inventory.GetItem(8);
        if (!pSuit || !pSuit->IsJobSuit())
            return 23;
    }
    if (m_bLimitJobSuitOff == 1)
    {
        CGItem* pSuit = pPC->m_Inventory.GetItem(8);
        if (pSuit && pSuit->IsJobSuit() == 1)
            return 22;
    }
    if (pPC->GetLevel() < m_byLevelMin || pPC->GetLevel() > m_byLevelMax
        || pPC->GetMaxLevel() < m_byMaxLevelMin || pPC->GetMaxLevel() > m_byMaxLevelMax)
    {
        return 20;
    }
    if (m_bLimitRiding == 1 && !pPC->m_COSManager.m_pRide)
        return 27;
    if (m_bLimitNotRiding == 1 && pPC->m_COSManager.m_pRide)
        return 26;
    if (m_bLimitCart == 1 && !pPC->m_COSManager.GetCart())
        return 25;
    if (m_bLimitNoCart == 1 && pPC->m_COSManager.GetCart())
        return 24;
    if (m_bLimitFreeBattleOn == 1 && !pPC->IsInFreeBattleTeam())
        return 29;
    if (m_bLimitFreeBattleOff == 1 && pPC->IsInFreeBattleTeam())
        return 28;
    if (m_bLimitTemple == 1)
    {
        GOBJ_POSITION pos;
        WORD wWorldID = pPC->GetWorldID(&pos)->wGameWorldID;
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
        if (!pWorld)
            return 2;
        if (pWorld->IsUserCountingOnTemple() != 1 || pWorld->GetID() == GetID())
        {
            int nMerchantHunter;
            int nThief;
            GetTempleUserCounts(&nMerchantHunter, &nThief);
            DWORD dwTotal = (DWORD)(nMerchantHunter + nThief);
            if (m_dwTempleMinimum <= dwTotal)
            {
                // Without a suit in slot 8 the rate checks are skipped (the original calls it
                // through NULL).
                CGItem* pSuit = pPC->m_Inventory.GetItem(8);
                WORD wRateMH = (WORD)((DWORD)(100 * nMerchantHunter) / dwTotal);
                WORD wRateThief = (WORD)((DWORD)(100 * nThief) / dwTotal);
                if (pSuit && (pSuit->IsJobSuitType3() || pSuit->IsTraderSuit())
                    && wRateMH >= m_nTempleRateMerchantHunter)
                {
                    return 21;
                }
                if (pSuit && pSuit->IsJobSuitType2() && wRateThief >= m_nTempleRateThief)
                    return 21;
            }
        }
    }
    if (m_dwCoolTimeGroupID && m_bCoolTime == 1
        && pPC->HasTimedJob(TIMED_JOB_ENTER_WORLD_GROUP, m_dwCoolTimeGroupID) == 1)
    {
        CTimedJob* pEntry = pPC->FindEnterWorldGroupJob(m_dwCoolTimeGroupID);
        if (!pEntry)
            return 31;
        CGameWorldLayer* pLayer = GetLayer(wLayerID);
        if (!pLayer)
        {
            BSAssertFail();
            return 2;
        }
        if ((DWORD)pEntry->GetData1() != pLayer->m_dwInstanceID)
            return 31;
    }
    BYTE byState = pPC->m_pLifeState[6];
    if (m_bLimitStall == 1 && (byState == 7 || byState == 4))
        return 32;
    byState = pPC->m_pLifeState[6];
    if (m_bLimitTrade == 1 && (byState == 6 || byState == 2))
        return 33;
    return 1;
}

// CDataDrivenGameWorld::vf21
BOOL CDataDrivenGameWorld::CanEnter(CGObjPC* pPC, DWORD* pdwResult)
{
    if ((WORD)CheckEnter(pPC, 0) == 1)
        return TRUE;
    *(WORD*)pdwResult = 0x18F5;
    return FALSE;
}

// CDataDrivenGameWorld::vf27
BYTE CDataDrivenGameWorld::GetEntryKind(CGObjPC* pPC, DWORD* pdwInstance)
{
    CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindLastEnteredInstanceData();
    if (!pData)
        return 3;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)pData->WorldID);
    if (!pWorld)
    {
        BSAssertFail();
        return 2;
    }
    CGameWorldLayer* pLayer = pWorld->GetLayer((WORD)pData->LayerID);
    if (!pLayer || pLayer->IsLastEnteredInstance(pPC) != 1)
        return 3;
    if (GetID() == (WORD)pData->WorldID)
    {
        *(WORD*)pdwInstance = (WORD)pData->LayerID;
        return 1;
    }
    if (m_bLimitWorldAssigned != 1)
        return 3;
    return 30;
}

// CDataDrivenGameWorld::vf28
float CDataDrivenGameWorld::GetEntryUntouchableTime()
{
    return m_fEntryUntouchableTime;
}

// CDataDrivenGameWorld::vf29
DWORD CDataDrivenGameWorld::GetSquadMax()
{
    return m_dwMaxSquadMember;
}

// CDataDrivenGameWorld::vf47
BYTE CDataDrivenGameWorld::CheckWorldLayer(const WORD* pwWorldLayer)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pwWorldLayer[0]);
    if (!pWorld)
    {
        LogPrintf(0x2000000, "not exists GameWorld = %d !!", pwWorldLayer[0]);
        BSAssertFail();
        return 0;
    }
    // A missing world or reference fails the check, the reference with the world ID in the log
    // (the original goes on through NULL and logs the ID read from address 0).
    const RefGameWorld* pRef = pWorld->GetRefRow();
    if (!pRef)
    {
        LogPrintf(0x2000000, "Invalid RefGameWorld = %d!!", pwWorldLayer[0]);
        BSAssertFail();
        return 0;
    }
    if (pWorld->GetLayer(pwWorldLayer[1]))
        return 1;
    LogPrintf(0x2000000,
              "Invalid GameWorldLayer!!! GameWorldName = %s , Layer Number = %d !!",
              pRef->ConfigGroupCodeName128.c_str(), pwWorldLayer[1]);
    BSAssertFail();
    return 0;
}

// CDataDrivenGameWorld::vf48
int CDataDrivenGameWorld::IsCosRidingAllowed()
{
    return m_bLimitNotRiding != 1;
}

// 0x60AAF0
int CDataDrivenGameWorld::IsUserCountingOnTemple()
{
    return (int)m_bUserCountingTemple;
}

// CDataDrivenGameWorld::vf50
int CDataDrivenGameWorld::GetEntryPoint(CGObjPC* pPC, WORD* pwWorldID, GOBJ_ENTRY_POINT* pPoint)
{
    if (m_bSpecialTarget != 1 || !pPC)
        return 0;
    PC_TRIJOB_BLOCK* pTrijob = &pPC->m_Trijob;
    if (!pTrijob)
        return 0;
    switch (pTrijob->GetJobType())
    {
    case 0:
    case 2:
        *pwWorldID = m_wThiefWorldID;
        *pPoint = m_ThiefPoint;
        return 1;
    case 1:
    case 3:
        *pwWorldID = m_wHunterWorldID;
        *pPoint = m_HunterPoint;
        return 1;
    default:
        return 0;
    }
}

// CDataDrivenGameWorld::vf52
int CDataDrivenGameWorld::IsUniqueSpawnMsgControlled()
{
    return (int)m_bNotifyUniqueSpawn;
}

// CDataDrivenGameWorld::vf53
int CDataDrivenGameWorld::IsNoSpawnOverMaxLevel()
{
    return m_bNoSpawnOverMaxLevel;
}

// CDataDrivenGameWorld::vf54
WORD CDataDrivenGameWorld::CreateRelayEntry(CGObjPC* pPC, DWORD* pdwInstance)
{
    *(WORD*)pdwInstance = 1;
    if (m_bLimitParty != 1)
        return 1;
    DWORD dwJID = pPC->GetJID();
    CParty* pParty = pPC->m_pParty;
    if (!pParty)
        return 2;
    if (dwJID == pParty->m_dwMasterJID)
    {
        *(WORD*)pdwInstance = 0;
        return 1;
    }
    if (!pParty->GetMemberByJID(dwJID))
    {
        BSAssertFail();
        return 2;
    }
    sPartyMember* pMaster = pParty->GetMemberByJID(pParty->m_dwMasterJID);
    if (!pMaster)
        return 2;
    // The member info's +0x54 holds the world (low WORD) and the layer (high WORD) here.
    DWORD dwWorldLayer = pMaster->m_Info.m_dwAngle;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)dwWorldLayer);
    if (!pWorld || GetID() != pWorld->GetID())
        return 18;
    *(WORD*)pdwInstance = HIWORD(dwWorldLayer);
    return 1;
}

// CDataDrivenGameWorld::vf55
void CDataDrivenGameWorld::LoadParams(const RefGameWorld* pRef)
{
    if (!pRef)
    {
        BSAssertFail();
        return;
    }
    if (pRef->Type == 0)
        m_dw3C = 0;
    else if (pRef->Type == 1)
        m_dw3C = 1;
    std::string strValue;
    strValue.assign("", (size_t)0);
    ReadParamOn("PARTYMONSTER_SPAWN", pRef, strValue, &m_bPartyMonsterSpawn);
    float fValue = 6.0f;
    if (ReadParamFloat("GAMEWORLD_ENTRY_UNTOUCHABLE_TIME", pRef, &fValue) == 1)
        m_fEntryUntouchableTime = fValue;
    int nValue = 6;
    if (ReadParamInt("MAX_SQUAD_MEMBER_COUNT", pRef, &nValue) == 1)
        m_dwMaxSquadMember = (DWORD)nValue;
    if (ReadParamString("ENTER_LIMIT_CONDITION_ENTRY", pRef, strValue) == 1)
        m_strEnterLimit.assign(strValue, 0, std::string::npos);
    size_t i;
    for (i = 0; i < sizeof(s_aEnterFlags1) / sizeof(s_aEnterFlags1[0]); ++i)
        ReadParamOn(s_aEnterFlags1[i].pszName, pRef, strValue, &(this->*s_aEnterFlags1[i].pMember));
    for (i = 0; i < sizeof(s_aLevelParams) / sizeof(s_aLevelParams[0]); ++i)
    {
        nValue = 0;
        if (ReadParamInt(s_aLevelParams[i].pszName, pRef, &nValue) == 1)
            this->*s_aLevelParams[i].pMember = (BYTE)nValue;
    }
    nValue = 0;
    if (ReadParamInt("ENTER_LIMIT_CONDITION_ENTRY_MAXIMUM_NUM", pRef, &nValue) == 1)
        m_dwEntryMax = (DWORD)nValue;
    for (i = 0; i < sizeof(s_aEnterFlags2) / sizeof(s_aEnterFlags2[0]); ++i)
        ReadParamOn(s_aEnterFlags2[i].pszName, pRef, strValue, &(this->*s_aEnterFlags2[i].pMember));
    strValue.assign("", (size_t)0);
    if (ReadParamString("ENTER_LIMIT_CONDITION_TEMPLE_ASSOCIATION", pRef, strValue) == 1)
    {
        if (IsEqualLocale(strValue.c_str(), "ON"))
            m_bLimitTemple = 1;
        if (m_bLimitTemple == 1)
        {
            nValue = 0;
            if (ReadParamInt("ENTER_LIMIT_CONDITION_TEMPLE_ASSOCIATION_MINIMUM_NUM", pRef,
                             &nValue) == 1)
                m_dwTempleMinimum = (DWORD)nValue;
            nValue = 0;
            if (ReadParamInt("ENTER_LIMIT_CONDITION_TEMPLE_ASSOCIATION_RATE_MERCHANT_HUNTER",
                             pRef, &nValue) == 1)
                m_nTempleRateMerchantHunter = nValue;
            nValue = 0;
            if (ReadParamInt("ENTER_LIMIT_CONDITION_TEMPLE_ASSOCIATION_RATE_THIEF", pRef,
                             &nValue) == 1)
                m_nTempleRateThief = nValue;
        }
    }
    ReadParamOn("USER_COUNTING_ON_TEMPLE_ASSOCIATION", pRef, strValue, &m_bUserCountingTemple);
    strValue.assign("", (size_t)0);
    if (ReadParamString("FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_SWITCH", pRef, strValue) == 1
        && IsEqualLocale(strValue.c_str(), "ON"))
    {
        m_bSpecialTarget = 1;
        ReadSpecialTarget(pRef, strValue,
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_GAMEWORLD_THIEF",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_REGION_THIEF",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSX_THIEF",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSY_THIEF",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSZ_THIEF",
                          &m_wThiefWorldID, &m_ThiefPoint);
        ReadSpecialTarget(pRef, strValue,
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_GAMEWORLD_MERCHANT_HUNTER",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_REGION_MERCHANT_HUNTER",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSX_MERCHANT_HUNTER",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSY_MERCHANT_HUNTER",
                          "FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_POSZ_MERCHANT_HUNTER",
                          &m_wHunterWorldID, &m_HunterPoint);
    }
    for (i = 0; i < sizeof(s_aSpawnFlags) / sizeof(s_aSpawnFlags[0]); ++i)
        ReadParamOn(s_aSpawnFlags[i].pszName, pRef, strValue, &(this->*s_aSpawnFlags[i].pMember));
    strValue.assign("", (size_t)0);
    if (ReadParamString("DO_NOT_SPAWN_MONSTER_OVER_MAX_SERVICE_LEVEL", pRef, strValue) == 1
        && IsEqualLocale(strValue.c_str(), "ON"))
    {
        m_bNoSpawnOverMaxLevel = 1;
    }
    const BYTE* pWorld = GetSingleton_CGameReferenceData()->FindWorld((WORD)pRef->ID);
    if (pWorld)
    {
        int nGroupID = ((const RefTriggerBind*)pWorld)->ID2;
        if (nGroupID)
        {
            RefGameWorldGroup* pGroup = GameRefData()->FindGameWorldGroup(nGroupID);
            if (pGroup)
            {
                m_dwCoolTimeGroupID = (DWORD)pGroup->ID;
                if (GameRefData()->GetGroupCoolTime(&pGroup->ConfigGroupCodeName128,
                                                    &nValue) == 1)
                {
                    m_bCoolTime = 1;
                    m_dwCoolTimeSeconds = 60 * nValue;
                }
            }
        }
    }
    for (i = 0; i < sizeof(s_aLateFlags) / sizeof(s_aLateFlags[0]); ++i)
        ReadParamOn(s_aLateFlags[i].pszName, pRef, strValue, &(this->*s_aLateFlags[i].pMember));
    if (IsEqualLocale(pRef->WorldCodeName128.c_str(), "INS_SIEGE_DUNGEON"))
        m_bSiegeDungeon = 1;
}

// CDataDrivenGameWorld::vf56
int CDataDrivenGameWorld::CanWearItem(CGObj* pItem)
{
    if (pItem->IsJobSuit())
        return (int)m_bWearTrijobEquip;
    if (pItem->IsFreeBattleEquip())
        return (int)m_bWearFreeBattleEquip;
    return 1;
}

// CDataDrivenGameWorld::vf57
int CDataDrivenGameWorld::SpawnWorldNPCs(const DWORD* pdwWorldLayer,
                                         const std::string* pstrCodeName)
{
    typedef std::vector<RefGameWorldNPCEntry> EntryVector;
    const EntryVector* pvecEntry = reinterpret_cast<const EntryVector*>(
        GetSingleton_CGameReferenceData()->FindAA4ByName(*pstrCodeName));
    if (!pvecEntry)
    {
        LogPrintf(0x2000000, "Not Exits RefGameWorldNPC Data !!! InstanceWorldCodeName = %s!!",
                  pstrCodeName->c_str());
        BSAssertFail();
        return 0;
    }
    for (EntryVector::const_iterator it = pvecEntry->begin(); it != pvecEntry->end(); ++it)
    {
        std::string strName(it->str00.c_str());
        RefObjCommonRow* pRefObj = GameRefData()->FindRefObjByCodeName(strName);
        if (!pRefObj)
            continue;
        void* pTactics = GetSingleton_CGameAI()->FindForRef(pRefObj, pRefObj->Rarity);
        if (!pTactics)
            continue;
        // The upper WORD of +0A is a stale stack value in the binary; 0 here.
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = it->aw1C[0];
        place.w0A = 0;
        place.x = (float)(short)it->aw1C[1];
        place.y = (float)(short)it->aw1C[2];
        place.z = (float)(short)it->aw1C[3];
        GetSingleton_CGameWorldMgr()->SpawnMonster(&place, *pdwWorldLayer, 0,
                                                   (const BYTE*)pRefObj, 0, (INT_PTR)pTactics,
                                                   0.0f, 0.0f, (BYTE)(pRefObj->Rarity & 0x0F),
                                                   0, 0, 0.0f, 1);
    }
    return 1;
}

// sub_60A470
void CDataDrivenGameWorld::ReleaseLayerObjects()
{
    if (m_mapLayerObject.empty())
        return;
    for (LayerObjectMap::iterator it = m_mapLayerObject.begin(); it != m_mapLayerObject.end();
         ++it)
    {
        ReleaseObjects(it->second);
        delete it->second;
    }
    m_mapLayerObject.clear();
}

// sub_60A260: a failed operator new (NULL) is still used for the push_back.
void CDataDrivenGameWorld::AddLayerObject(WORD wLayerID, CGObj* pObj)
{
    LayerObjectMap::iterator it = m_mapLayerObject.find(wLayerID);
    if (it == m_mapLayerObject.end())
    {
        std::vector<CGObj*>* pVector = new std::vector<CGObj*>;
        pVector->push_back(pObj);
        m_mapLayerObject.insert(LayerObjectMap::value_type(wLayerID, pVector));
        return;
    }
    it->second->push_back(pObj);
}

// sub_60A370
void CDataDrivenGameWorld::ReleaseLayerObjects(WORD wLayerID)
{
    LayerObjectMap::iterator it = m_mapLayerObject.find(wLayerID);
    if (it == m_mapLayerObject.end())
        return;
    ReleaseObjects(it->second);
    delete it->second;
    m_mapLayerObject.erase(it);
}

// ---------------------------------------------------------------------------------------------
// Chunk 108

// CDataDrivenGameWorld::ctor (0x608370): the base, the map (sub_60ABE0) emptied once more and the
// parameter defaults; the thief / hunter targets 0.
CDataDrivenGameWorld::CDataDrivenGameWorld()
{
    m_dw3C = 0;
    m_mapLayerObject.clear();
    m_fEntryUntouchableTime = 6.0f;
    m_bPartyMonsterSpawn = 0;
    m_dwMaxSquadMember = 6;
    m_strEnterLimit.assign("UNLIMITED", 9);
    m_ThiefPoint.vPos.x = 0.0f;
    m_ThiefPoint.vPos.y = 0.0f;
    m_bLimitParty = 0;
    m_ThiefPoint.vPos.z = 0.0f;
    m_bLimitWorldAssigned = 0;
    m_HunterPoint.vPos.x = 0.0f;
    m_bLimitJobSuitOn = 0;
    m_HunterPoint.vPos.y = 0.0f;
    m_bLimitJobSuitOff = 0;
    m_HunterPoint.vPos.z = 0.0f;
    m_byLevelMin = 0;
    m_byLevelMax = 0xFF;
    m_byMaxLevelMin = 0;
    m_byMaxLevelMax = 0xFF;
    m_dwEntryMax = 0;
    m_bLimitRiding = 0;
    m_bLimitNotRiding = 0;
    m_bLimitCart = 0;
    m_bLimitNoCart = 0;
    m_bLimitFreeBattleOn = 0;
    m_bLimitFreeBattleOff = 0;
    m_bLimitTemple = 0;
    m_dwTempleMinimum = 0;
    m_nTempleRateMerchantHunter = 0;
    m_nTempleRateThief = 0;
    m_bLimitStall = 0;
    m_bLimitTrade = 0;
    m_bWearTrijobEquip = 0;
    m_bWearFreeBattleEquip = 0;
    m_bSiegeDungeon = 0;
    m_dwCoolTimeGroupID = 0;
    m_bCoolTime = 0;
    m_dwCoolTimeSeconds = 0;
    m_bUserCountingTemple = 0;
    m_bSpecialTarget = 0;
    m_ThiefPoint.wRegionID = 0;
    m_wThiefWorldID = 0;
    m_HunterPoint.wRegionID = 0;
    m_bNotifyUniqueSpawn = 0;
    m_bNoSpawnOverMaxLevel = 0;
}

// CDataDrivenGameWorld::vf26 (0x60A650; CGameWorld_Normalize_A inherits it). The record's
// LastEnterTime is compared by year / month and day only; a new day resets EnterCount (dirty
// group 5; the column setter asserts on a read-only table).
WORD CDataDrivenGameWorld::CreateEntry(CGObjPC* pPC, DWORD* pdwInstance)
{
    if (m_dwEntryMax)
    {
        DWORD dwWorldID = *(const WORD*)&m_pRef->ID;
        CCharInstanceGameWorldData* pData =
            pPC->m_WorldContext.FindInstanceData((const WORD*)&dwWorldID);     // sub_4844B0
        if (pData)
        {
            TIMESTAMP_STRUCT now;
            GM_GetLocalTimestamp(&now);
            const TIMESTAMP_STRUCT& last = pData->LastEnterTime;
            if (last.day != now.day || last.year != now.year || last.month != now.month)
            {
                if (pData->EnterCount)
                    pData->SetColumn(&CharInstanceGameWorldData::EnterCount, 0);
            }
            if ((DWORD)pData->EnterCount >= m_dwEntryMax)
                return 17;
        }
    }
    if (m_bLimitParty == 1)
        return CreatePartyEntry(pPC, pdwInstance);
    return (BYTE)SetDefaultLayer((WORD*)pdwInstance);
}

// sub_60A7F0 (player in esi; world, result pushed; CreateEntry with ENTER_LIMIT_CONDITION_PARTY):
// the party master opens a new layer of the world (CGameWorldMgr::CreateInstanceWorld with the
// parameters {JID, 2, 0, 1, 0, WorldDurationTime, WorldEmptyRemainTime}): 15 on 1, after the
// entry count of his record went up, 0xB05A {1} to him and 0x300C {0x0C1B, world ID} to the
// local members; else its result. A member follows the master's world / layer (18 when the
// master is in another world): the wicket of it (box office slot 6) takes him (slot 9), his
// entry count up (back down when the wicket refuses); 1 with the layer in *pdwInstance. 2
// without the party, the reference, the member (asserted), the master or the wicket.
WORD CDataDrivenGameWorld::CreatePartyEntry(CGObjPC* pPC, DWORD* pdwInstance)
{
    DWORD dwJID = pPC->GetJID();
    CParty* pParty = pPC->m_pParty;
    if (!pParty)
        return 2;
    if (dwJID != pParty->m_dwMasterJID)
    {
        if (!pParty->GetMemberByJID(dwJID))
        {
            BSAssertFail();
            return 2;
        }
        sPartyMember* pMaster = pParty->GetMemberByJID(pParty->m_dwMasterJID);
        if (!pMaster)
            return 2;
        DWORD dwWorldLayer = pMaster->m_Info.m_dwAngle;
        CGameWorld* pMasterWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)dwWorldLayer);
        if (!pMasterWorld)
            return 18;
        WORD wWorldID = (WORD)pMasterWorld->GetRefRow()->ID;
        if (*(const WORD*)&m_pRef->ID != wWorldID)
            return 18;
        DWORD dwWorldID = wWorldID;
        CCharInstanceGameWorldData* pData =
            pPC->m_WorldContext.FindInstanceData((const WORD*)&dwWorldID);     // sub_4844B0
        CWicket* pWicket = (CWicket*)GetSingleton_CGameWorldMgr()->Sub5F8F90(&dwWorldLayer);
        if (!pWicket)
            return 2;
        if (pData)
            pData->SetColumn(&CharInstanceGameWorldData::EnterCount, pData->EnterCount + 1);
        if (pWicket->EnterInstance(pPC, 0))
        {
            *(WORD*)pdwInstance = HIWORD(dwWorldLayer);
            return 1;
        }
        if (pData)
            pData->SetColumn(&CharInstanceGameWorldData::EnterCount, pData->EnterCount - 1);
        return 2;
    }

    const RefGameWorld* pRef = m_pRef;
    if (!pRef)
        return 2;
    sGameWorldCreateParam param;
    param.m_dw0 = dwJID;
    param.m_b4 = 2;
    param.m_dw8 = 0;
    param.m_b12 = 1;
    param.m_b13 = 0;
    param.m_dwDuration = (DWORD)pRef->WorldDurationTime;
    param.m_dwEmptyRemainTime = (DWORD)pRef->WorldEmptyRemainTime;
    param.m_b24 = 0;
    WORD wWorldID = *(const WORD*)&pRef->ID;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwKey = MAKELONG(wWorldID, 1);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    WORD wResult = g_pGameWorldMgr->CreateInstanceWorld(pPC, &dwKey, &param);
    if (wResult != 1)
        return wResult;
    DWORD dwWorldID = *(const WORD*)&m_pRef->ID;
    CCharInstanceGameWorldData* pData =
        pPC->m_WorldContext.FindInstanceData((const WORD*)&dwWorldID);         // sub_4844B0
    if (pData)
        pData->SetColumn(&CharInstanceGameWorldData::EnterCount, pData->EnterCount + 1);
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05A);
    BYTE byOne = 1;
    pAck->WriteBytes(&byOne, 1);
    pPC->SendMsgToPeer(pAck);
    CMsg* pNotice = GameMsg_Alloc(0x300C);
    WORD wNotice = 0x0C1B;
    WORD wID = *(const WORD*)&m_pRef->ID;
    pNotice->WriteBytes(&wNotice, 2);
    pNotice->WriteBytes(&wID, 2);
    pParty->BroadcastToLocalMember(pNotice, pPC->GetJID());                 // sub_5BB770
    return 15;
}

// sub_60AAE0 (result in eax; CreateEntry without ENTER_LIMIT_CONDITION_PARTY; this unused): a
// layer 0 becomes 1. al: 1.
BYTE CDataDrivenGameWorld::SetDefaultLayer(WORD* pwLayer)
{
    if (!*pwLayer)
        *pwLayer = 1;
    return 1;
}
