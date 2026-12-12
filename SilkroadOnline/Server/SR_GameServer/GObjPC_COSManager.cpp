#include "SR_GameServer/GObjPC_COSManager.h"

#include <math.h>
#include <new>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"
#include "BSNet/Msg.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemCOSSummoner.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjCOS_Mercenary.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_Calls.h"       // CGObjPC::MountCOS / CGObjPC::DismountCOS
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/GObjExtern.h"
#include "BSLib/DB/Database.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/EventArg.h"

namespace
{

// The log texts of SpawnLoaded (byte_AF6140 / byte_AF6174 / byte_AF6194): the pet data is
// still there, the COS / the pet could not be made ([name, ID] of the record).
const char s_szPetDataLeft[] =
    "\xBE\xBE\xB9\xD9! \xBF\xD6 \xC6\xEA \xB5\xA5\xC0\xCC\xC5\xCD\xB0\xA1 \xBE\xC6\xC1\xF7"
    "\xB1\xEE\xC1\xF6 \xB3\xB2\xBE\xC6\xC0\xD6\xB4\xC2\xB0\xC5\xBE\xDF![%s, %d]";

const char s_szCOSFailed[] = "\xBE\xBE\xB9\xD9! COS \xBB\xFD\xBC\xBA \xBD\xC7\xC6\xD0! [%s, %d]";

const char s_szPetFailed[] = "\xBE\xBE\xB9\xD9! PET \xBB\xFD\xBC\xBA \xBD\xC7\xC6\xD0! [%s, %d]";

// The distance limits of CanMoveBy (dbl_B45C68 / flt_B45C40) and the spawn offset of the pets
// and mercenaries (flt_B45B20).
const double CART_MOVE_LIMIT = 1000.0;

const float MONSTER_MOVE_LIMIT = 300.0f;

const float PET_SPAWN_DISTANCE = 20.0f;

// TypeID 1-2-3 with TypeID4 nTID4 (the inlined tests of sub_4F9DC0).
inline BOOL TypeID_IsCOS4(WORD wTypeID, int nTID4)
{
    return (wTypeID & 2) && (wTypeID & 0x1C) == 4 && (wTypeID & 0x60) == 0x40 &&
           (wTypeID & 0x780) == 0x180 && (wTypeID & 0xF800) == (nTID4 << 11);
}

// sub_44B460 (TypeID in eax): a pet COS (TypeID 1-2-3-3 or 1-2-3-4).
inline BOOL RefTypeID_IsPetCOS(WORD wTypeID)
{
    return InstanceRecord_IsCOSTypeID4_3or4(wTypeID);
}

inline WORD RefObj_TypeID(const RefObjCommon* pRef)
{
    return pRef->TypeID;
}

inline CInstanceCOS* COS_Record(CGObjCOS* pCOS)
{
    return static_cast<CInstanceCOS*>(pCOS->m_pRecord);
}

// +0x7C of an object: its place (GOBJ_PLACE, sub_4115D0 copies it).
inline GOBJ_PLACE& GObj_PlaceOf(void* pObj)
{
    return static_cast<CGObj*>(pObj)->GetPlace();
}

// The distance on X / Z of a RegionID::GetOffsetChecked offset (Y counts as 0).
inline float Offset_LengthXZ(const Vector3* pOffset)
{
    float fZero = 0.0f * 0.0f;
    float fSquare = (fZero + pOffset->x * pOffset->x) + pOffset->z * pOffset->z;
    return (float)sqrt(fSquare);
}

// The inlined Free of the CharData pool (no NULL check).
inline void CharDataPool_Free(CharData* pData)
{
    CGObjPC_COSManager::s_CharDataPool.m_FreeQue.Push(pData);
    --CGObjPC_COSManager::s_CharDataPool.m_nInUse;
}

// The stream 0xCD3A80 (g_PCDataStream) attached to a packet (sub_42C8F0).
inline CMsgStream& PCDataStream_Attach(CMsg* pMsg)
{
    CMsgStream& stream = g_PCDataStream;
    new (&stream) CMsgStream(pMsg);
    return stream;
}

}  // namespace

// The byte +0x0E of the state block of a player (CGObj +0x30): 1 while it rides.
BYTE& CGObjPC::RidingFlag()
{
    return m_pLifeState[0x0E];
}

// ---------------------------------------------------------------------------------------------
// CGObjPC_COSManager: construction, the loaded data and the release

CGObjPC_COSManager::CGObjPC_COSManager()
{
    m_pOwner = NULL;
    m_pRide = NULL;
}

CGObjPC_COSManager::~CGObjPC_COSManager()
{
    Release();
}

BOOL CGObjPC_COSManager::Initialize(CGObjPC* pOwner, std::vector<CharData>* pvecData)
{
    if (m_pOwner)
        BSAssertFail();
    m_pOwner = pOwner;
    m_pRide = NULL;
    if (pvecData->empty())
        return TRUE;

    m_mapPetData.clear();
    m_Positioner.Reset();
    for (std::vector<CharData>::iterator it = pvecData->begin(); it != pvecData->end(); ++it)
    {
        WORD wTypeID = static_cast<CInstanceObj*>(it->m_pRecord)->m_pRefObj->TypeID;
        if (TypeID_IsCOS4(wTypeID, 1) || TypeID_IsCOS4(wTypeID, 2) || TypeID_IsCOS4(wTypeID, 5))
        {
            CharData* pData = s_CharDataPool.Alloc();
            *pData = *it;                                   // sub_431A30
            m_mapLoadedData.insert(CharDataMap::value_type(
                static_cast<CInstanceCOS*>(pData->m_pRecord)->ID, pData));
            it->Clear();
        }
    }
    return TRUE;
}

void CGObjPC_COSManager::Release()
{
    m_pOwner = NULL;
    m_pRide = NULL;
    m_mapPetData.clear();
    for (CharDataMap::iterator it = m_mapLoadedData.begin(); it != m_mapLoadedData.end(); ++it)
    {
        CharData* pData = it->second;
        pData->Release();
        CharDataPool_Free(pData);
    }
    m_mapLoadedData.clear();
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        COSData* pData = it->second;
        COSData::Destroy(&pData);
    }
    m_mapCOS.clear();
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        COSData* pData = it->second;
        COSData::Destroy(&pData);
    }
    m_mapCart.clear();
}

void CGObjPC_COSManager::RemoveAll(BYTE byReason)
{
    if (!m_pOwner)
        BSAssertFail();
    if (!m_mapCOS.size() && !m_mapCart.size() && !m_mapMonster.size())
        return;

    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end();)
    {
        COSData* pData = it->second;
        ++it;
        if (byReason == 4 && pData->m_pCOS->IsVehicle() == 1)
        {
            DWORD dwReason = byReason;
            ReleaseCOS(pData, FALSE, 1, (DWORD_PTR)&dwReason);
        }
        else
        {
            pData->m_pCOS->DetachFromOwner();
            COSData::Destroy(&pData);
        }
    }
    m_mapCOS.clear();

    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end();)
    {
        COSData* pData = it->second;
        if (pData->m_pCOS->IsCart() != 1)
            BSAssertFail();
        ++it;
        if (GObj_Cast(m_pOwner)->GetLifeState() == 2)
        {
            // The despawn releases the cart through its owner (CGObjCOS::DieDefault ->
            // ReleaseCOSByID), which erases the map node and destroys the entry.
            pData->m_pCOS->Despawn();
        }
        else
        {
            pData->m_pCOS->DetachFromOwner();
            COSData::Destroy(&pData);
        }
    }
    m_mapCart.clear();

    for (MonsterMap::iterator it = m_mapMonster.begin(); it != m_mapMonster.end();)
    {
        CGObjCOS* pMonster = it->second;
        pMonster->DetachFromOwner();
        ++it;
    }
    m_mapMonster.clear();
}

void CGObjPC_COSManager::SpawnLoaded()
{
    if (!m_pOwner)
        BSAssertFail();

    for (CharDataMap::iterator it = m_mapLoadedData.begin(); it != m_mapLoadedData.end();)
    {
        CharData* pData = it->second;
        CDBRecord* pRecord = pData->m_pRecord;
        CInstanceObj* pInstance = static_cast<CInstanceObj*>(pRecord);
        DWORD dwItemID = pData->m_dwSummonerGameID;
        const RefObjCommon* pRef = pInstance->m_pRefObj;
        if (InstanceRecord_IsCOSTypeID4_3or4(pRef->TypeID))
        {
            CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(pRecord);
            LogPrintf(0x2000000, s_szPetDataLeft, pCOS->GetName(), pCOS->ID);
            pData->Release();
        }
        else
        {
            CGObjCOS* pNew = SpawnCOS(pRef, pData, 0xFF);
            if (pNew)
            {
                COSData* pEntry = COSData::New();
                pEntry->m_pCOS = pNew;
                pEntry->m_dwItemID = (DWORD)dwItemID;
                AddCOS(pEntry);
                if (pNew->CanBeVehicle() && !m_pRide)
                {
                    WORD wError;
                    m_pOwner->MountCOS(&wError, pNew->m_dwGameID);
                }
            }
            else
            {
                CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(pRecord);
                LogPrintf(0x2000000, s_szCOSFailed, pCOS->GetName(), pCOS->ID);
                pData->Release();
            }
        }
        pData->Clear();
        CharDataPool_Free(pData);
        ++it;
    }
    m_mapLoadedData.clear();

    for (CharDataMap::iterator it = m_mapPetData.begin(); it != m_mapPetData.end();)
    {
        CharData* pData = it->second;
        CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(pData->m_pRecord);
        const RefObjCommon* pRef = pCOS->m_pRefObj;
        if (!InstanceRecord_IsCOSTypeID4_3or4(pRef->TypeID))
            BSAssertFail();
        if (!(pCOS->State & 1) || !(pCOS->State & 2))
            BSAssertFail();
        DWORD dwItemID = pData->m_dwSummonerGameID;
        BYTE bySlot = 0xFF;
        CGObjChar* pItem;
        if (!dwItemID || (pItem = CGame::FindObjectByID(dwItemID)) == NULL ||
            (bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pItem, 13)) ==
                0xFF)
        {
            BSAssertFail();
        }
        CGObjCOS* pNew = SpawnCOS(pRef, pData, bySlot);
        if (pNew)
        {
            COSData* pEntry = COSData::New();
            pEntry->m_pCOS = pNew;
            pEntry->m_dwItemID = (DWORD)dwItemID;
            AddCOS(pEntry);
        }
        else
        {
            LogPrintf(0x2000000, s_szPetFailed, pCOS->GetName(), pCOS->ID);
            pData->Release();
        }
        ++it;
    }
    m_mapPetData.clear();
}

// ---------------------------------------------------------------------------------------------
// The living COS

void CGObjPC_COSManager::AddCOS(COSData* pData)
{
    if (!pData)
        return;
    if (pData->m_pCOS->IsCart() == 1)
    {
        if (m_mapCart.size())
            BSAssertFail();
        m_mapCart.insert(COSDataMap::value_type(pData->m_pCOS->m_dwGameID, pData));
        if (pData->m_pCOS->IHaveTradeItem() == 1)
        {
            if (!g_pGame)
                BSAssertFail();
            CGame::AddCaravan(m_pOwner->m_dwGameID);
            m_pOwner->UpdateTraderState(1, 0);
        }
    }
    else
    {
        m_mapCOS.insert(COSDataMap::value_type(pData->m_pCOS->m_dwGameID, pData));
    }
}

BOOL CGObjPC_COSManager::ReleaseCOS(COSData* pData, BOOL bKeepCOS, BYTE byKind, DWORD_PTR dwUnused)
{
    CGObjChar* pItem = CGame::FindObjectByID(pData->m_dwItemID);
    if (pItem)
    {
        BYTE bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pItem, 13);
        if (bySlot != 0xFF)
        {
            BYTE byState;
            if (byKind == 1)
                byState = 1;
            else if (byKind == 4)
                byState = 3;
            else
                byState = 4;
            // BUILD: the call was lost in restructure R4a (375c825); restored from its parent.
            m_pOwner->SendItemChange(&m_pOwner->m_Inventory,
                                     bySlot, 0x40, byState, 0);
        }
    }

    CInstanceCOS* pRecord = COS_Record(pData->m_pCOS);
    if (byKind == 8)
    {
        BYTE byState = pRecord->State;
        if (byState & 1)
            byState ^= 1;
        if (byState & 2)
            byState ^= 2;
        pRecord->SetColumn(&InstanceCOSData::State, byState);
    }
    pData->m_pCOS->GetID64();

    switch (byKind)
    {
    case 1:
    {
        AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
        DWORD dwCOSID = (DWORD)pData->m_pCOS->GetID64();
        if (!pJob->Init((DWORD_PTR)pItem, COS_OP_DELETE, m_pOwner, dwCOSID))
        {
            pJob->ReturnToPool();
            return FALSE;
        }
        if (!GameDBJob_Post(pJob, 1))
            return FALSE;
        break;
    }
    case 8:
    {
        AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
        if (!pJob->Init(pRecord->State, COS_OP_CHANGE_STATE_8, m_pOwner, (DWORD_PTR)pData))
        {
            pJob->ReturnToPool();
            return FALSE;
        }
        if (!GameDBJob_Post(pJob, 1))
            return FALSE;
        break;
    }
    default:
        BSAssertFail();
        break;
    }

    OnCOSLeave(pData, bKeepCOS);
    COSData::Destroy(&pData);
    return TRUE;
}

BOOL CGObjPC_COSManager::PostLoadJob(DWORD dwTarget, DWORD_PTR dwSubject)
{
    AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
    if (!pJob->Init(dwSubject, COS_OP_LOAD, m_pOwner, dwTarget))
    {
        pJob->ReturnToPool();
        return FALSE;
    }
    return GameDBJob_Post(pJob, 1) != 0;
}

BOOL CGObjPC_COSManager::StoreCOS(COSData* pData)
{
    CGObjChar* pItem = CGame::FindObjectByID(pData->m_dwItemID);
    if (pItem)
    {
        BYTE bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pItem, 13);
        if (bySlot != 0xFF)
            // BUILD: the call was lost in restructure R4a (375c825); restored from its parent.
            m_pOwner->SendItemChange(&m_pOwner->m_Inventory,
                                     bySlot, 0x40, 3, 0);
    }
    DWORD dwRefObjID = pData->m_pCOS->GetRefObjID();
    const char* pszName = pData->m_pCOS->GetCharName();
    std::string strName(pszName, strlen(pszName));
    DWORD dwGameID = pData->m_pCOS->m_dwGameID;
    pData->m_pCOS->GetID64();

    CInstanceCOS* pRecord = COS_Record(pData->m_pCOS);
    BYTE byState = pRecord->State;
    BYTE byBit = byState & 2;
    if (!byBit)
        BSAssertFail();
    if (byBit)
    {
        byState ^= 2;
        pRecord->SetColumn(&InstanceCOSData::State, byState);
        // The store job writes the state itself.
        pRecord->m_qwDirty &= ~(unsigned __int64)0x40;
    }

    AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
    if (!pJob->Init(byState, COS_OP_CHANGE_STATE, m_pOwner, (DWORD_PTR)pData))
    {
        BSAssertFail();
        pJob->ReturnToPool();
        return FALSE;
    }
    OnCOSLeave(pData, FALSE);
    RemoveData(dwGameID);
    COSData::Destroy(&pData);
    if (!GameDBJob_Post(pJob, 1))
        return FALSE;
    GetSingleton_CLogBuilder()->LogChar(strName.c_str(), m_pOwner, 0xD4, dwRefObjID, 0);
    return TRUE;
}

BOOL CGObjPC_COSManager::RequestRename(DWORD dwGameID, const std::string* pstrName,
                                       WORD* pwError)
{
    COSData* pData = FindData(dwGameID);
    if (!pData)
    {
        *pwError = 3;
        return FALSE;
    }
    if (COS_Record(pData->m_pCOS)->CharName.size())
    {
        *pwError = 5;
        return FALSE;
    }
    AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
    if (!pJob->Init((DWORD_PTR)pstrName->c_str(), COS_OP_NAMING, m_pOwner, (DWORD_PTR)pData))
    {
        pJob->ReturnToPool();
        return FALSE;
    }
    return GameDBJob_Post(pJob, 1) != 0;
}

WORD CGObjPC_COSManager::SetPetOption(DWORD dwOption, CGObjPC_COSManager* pMgr,
                                      DWORD dwGameID, BYTE byKind)
{
    COSDataMap::iterator it = pMgr->m_mapCOS.find((DWORD)dwGameID);
    if (it == pMgr->m_mapCOS.end())
        return 3;
    CGObjCOS* pCOS = it->second->m_pCOS;
    CInstanceCOS* pRecord = COS_Record(pCOS);
    switch (byKind)
    {
    case 1:
        if (!pCOS->IsGoldPet())
            return 3;
        break;
    case 2:
        if (!pCOS->IsSilkPet())
            return 3;
        break;
    default:
        BSAssertFail();
        return 2;
    }
    pRecord->SetColumn(&InstanceCOSData::PetOption, (int)dwOption);

    std::string strQuery;
    if (!pRecord->BuildUpdate(strQuery, 10))
        return 2;
    AQ_BrutalQuery* pJob = AQ_BrutalQuery::Alloc();
    if (!pJob->Init(strQuery.c_str()))
    {
        pJob->ReturnToPool();
        return 2;
    }
    if (!GameDBJob_Post(pJob, 1))
        return 2;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The answers of the COS jobs

WORD CGObjPC_COSManager::OnCOSJob(AQ_COSManipulator* pJob)
{
    switch (pJob->m_nKind)
    {
    case COS_OP_ADD_NEW:
    {
        if (!pJob->m_dwTarget)
            BSAssertFail();
        const RefObjCommon* pRef = (const RefObjCommon*)pJob->m_dwTarget;
        if (!pRef)
            BSAssertFail();
        if (CanSummon(pRef) != 1)
        {
            BSAssertFail();
            return 0x4412;
        }
        CDBTable* pConn = GetSingleton_CShardDB()->GetTable(7);
        if (!pConn)
            BSAssertFail();
        WORD wTypeID = pRef->TypeID;
        BYTE byCount = 1;
        if (RefObj_IsGuildMercenary(wTypeID) == 1)
        {
            byCount = (BYTE)pJob->m_dwSubject;
            pJob->m_dwSubject = 0;
        }
        for (BYTE i = 0; i < byCount; ++i)
        {
            CDBRecord* pRecord = ((CDBTable*)pConn)->CreateRecord();
            pRecord->InitData();
            pJob->m_COS.CopyTo(pRecord);
            static_cast<CInstanceCOS*>(pRecord)->SetColumn(&InstanceCOSData::ID,
                                                           (int)pJob->m_vecNewCOS[i]);
            static_cast<CInstanceCOS*>(pRecord)->ResolveRefObj();
            pRecord->m_qwDirty = 0;
            if (!SpawnNewCOS(pRecord, pJob->m_dwSubject))
                return 0x4413;
        }
        wTypeID = pRef->TypeID;
        if (RefObj_IsGuildMercenary(wTypeID) == 1)
        {
            if (m_pOwner->HasTimedJob(TIMED_JOB_PENALTY, 4))
                BSAssertFail();
            GetSingleton_CLogBuilder()->LogChar(NULL, m_pOwner, 0x52, pRef->ID, byCount);
            if (!m_pOwner->RegisterTimedJob(2, 4, 1200, 0, 0, 0, 0, 0,
                                         pJob->m_nItemSerial, 0))
            {
                LogPrintf(0x2000000,
                          "AddNewTimedJob failed!!! PENALTY_TYPE_MERCENARY_SUMMON_DISABLE!");
                return 1;
            }
        }
        else if (RefTypeID_IsPetCOS(wTypeID) == 1)
        {
            GetSingleton_CLogBuilder()->LogChar(NULL, m_pOwner, 0xD2, pRef->ID, 0);
            return 1;
        }
        return 1;
    }
    case COS_OP_DELETE:
    {
        CGObjChar* pItem = CGame::FindObjectByID((DWORD)pJob->m_dwSubject);
        if (pItem && GObj_Cast(pItem)->IsItem() == 1)
        {
            ((CGItem*)pItem)->ReleaseCharData();
            return 1;
        }
        return 1;
    }
    case COS_OP_LOAD:
        if (!SpawnLoadedPet(&pJob->m_Data, (DWORD)pJob->m_dwSubject))
            return 0x4415;
        return 1;
    case COS_OP_CHANGE_STATE:
    case COS_OP_CHANGE_STATE_8:
        return 1;
    case COS_OP_UPDATE:
        COSItem_SendState((DWORD)pJob->m_dwTarget);
        return 1;
    case COS_OP_UPDATE_HGP:
        OnHGPChanged((int)pJob->m_dwSubject, (DWORD)pJob->m_dwTarget);
        return 1;
    case COS_OP_UPDATE_RENTTIME:
        SendRentTime((DWORD)pJob->m_dwSubject, (DWORD)pJob->m_dwTarget);
        return 1;
    case COS_OP_NAMING:
        if ((DWORD)pJob->m_nResult == 0xFFFFFFFE)
        {
            m_pOwner->SendError(0xB117, 0x440F);
            return 1;
        }
        OnRenamed((DWORD)pJob->m_dwTarget, &pJob->m_strName);
        return 1;
    default:
        return 5;
    }
}

BOOL CGObjPC_COSManager::SpawnNewCOS(CDBRecord* pRecord, DWORD_PTR dwItemID)
{
    CharData data;
    data.m_pRecord = pRecord;
    BYTE bySlot = 0xFF;
    if (dwItemID)
    {
        CGObjChar* pObj = CGame::FindObjectByID((DWORD)dwItemID);
        if (!pObj)
        {
            BSAssertFail();
            return FALSE;
        }
        if (!GObj_Cast(pObj)->IsContainerItem())
        {
            if (GObj_Cast(pObj)->IsContainerItem() != 1)
                BSAssertFail();
            return FALSE;
        }
        ((CGItemCOSSummoner*)pObj)->SetEngagedCOS(static_cast<CInstanceCOS*>(pRecord));
        bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pObj, 13);
        if (bySlot != 0xFF)
            // BUILD: the call was lost in restructure R4a (375c825); restored from its parent.
            m_pOwner->SendItemChange(&m_pOwner->m_Inventory,
                                     bySlot, 0x40, 2, 0);
    }
    const RefObjCommon* pRef = static_cast<CInstanceObj*>(pRecord)->m_pRefObj;
    if (!pRef)
        BSAssertFail();
    CGObjCOS* pCOS = SpawnCOS(pRef, &data, bySlot);
    if (!pCOS)
    {
        BSAssertFail();
        return FALSE;
    }
    data.Clear();
    COSData* pEntry = COSData::New();
    pEntry->m_dwItemID = (DWORD)dwItemID;
    pEntry->m_pCOS = pCOS;
    AddCOS(pEntry);
    if (pCOS->CanBeVehicle() && !m_pRide)
    {
        WORD wError;
        m_pOwner->MountCOS(&wError, pCOS->m_dwGameID);
    }
    BYTE byMask = 3;
    if (pCOS->IsCart() == 1)
        byMask = 7;
    pCOS->SendOwnerState(byMask);
    return TRUE;
}

BOOL CGObjPC_COSManager::SpawnLoadedPet(CharData* pData, DWORD dwItemID)
{
    if (!dwItemID)
        return FALSE;
    CGObjChar* pObj = CGame::FindObjectByID(dwItemID);
    if (!pObj)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!GObj_Cast(pObj)->IsItem())
    {
        if (GObj_Cast(pObj)->IsItem() != 1)
            BSAssertFail();
        return FALSE;
    }
    CGItemCOSSummoner* pItem = (CGItemCOSSummoner*)pObj;
    pItem->TakeCharData(pData);
    CharData* pItemData = pItem->GetCharData();
    if (!pItemData)
    {
        BSAssertFail();
        return FALSE;
    }
    const RefObjCommon* pRef = static_cast<CInstanceObj*>(pItemData->m_pRecord)->m_pRefObj;
    if (!pRef)
        BSAssertFail();
    BYTE bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pItem, 13);
    if (!pRef)
        return FALSE;
    CGObjCOS* pCOS = SpawnCOS(pRef, pItemData, bySlot);
    if (!pCOS)
    {
        BSAssertFail();
        return FALSE;
    }
    CInstanceCOS* pRecord = COS_Record(pCOS);
    if (!(pRecord->State & 1))
        pRecord->SetColumn(&InstanceCOSData::State, (BYTE)(pRecord->State | 1));   // sub_44A7A0
    if (!(pRecord->State & 2))
        pRecord->SetColumn(&InstanceCOSData::State, (BYTE)(pRecord->State | 2));
    BYTE byState = pItem->GetSummonState(pRecord->State);
    // BUILD: the call was lost in restructure R4a (375c825); restored from its parent.
    m_pOwner->SendItemChange(&m_pOwner->m_Inventory,
                             bySlot, 0x40, byState, 0);
    COSData* pEntry = COSData::New();
    pEntry->m_dwItemID = (DWORD)dwItemID;
    pEntry->m_pCOS = pCOS;
    if (pCOS->IsPet() != 1)
        BSAssertFail();
    AddCOS(pEntry);
    pCOS->SendOwnerState(3);
    CLogBuilder* pLog = GetSingleton_CLogBuilder();
    const char* pszName = pCOS->GetCharName();
    pLog->LogChar(pszName, m_pOwner, 0xD3, pCOS->GetRefObjID(), 0);
    return TRUE;
}

void CGObjPC_COSManager::OnRenamed(DWORD dwGameID, const std::string* pstrName)
{
    COSData* pData = FindData(dwGameID);
    if (!pData)
    {
        BSAssertFail();
        return;
    }
    CInstanceCOS* pRecord = COS_Record(pData->m_pCOS);
    std::string strOldName;
    strOldName.assign(pRecord->CharName, 0, std::string::npos);
    pRecord->SetColumn(&InstanceCOSData::CharName, std::string(*pstrName));  // sub_449720
    // The naming job saved the name already.
    pRecord->m_qwDirty &= ~(unsigned __int64)0x80;
    if (!strOldName.size())
        strOldName.assign("##Nonamed##", 0xB);

    char szDesc[0x400];
    StringCchPrintfA(szDesc, 0x400, "%s -> %s", strOldName.c_str(), pstrName->c_str());
    GetSingleton_CLogBuilder()->LogChar(szDesc, m_pOwner, 0xDA, 0, 0);

    CMsg* pMsg = GObj_Cast(m_pOwner)->AllocMsgForPeer(0x30C9);
    DWORD dwID = pData->m_pCOS->m_dwGameID;
    BYTE byKind = 5;
    pMsg->WriteBytes(&dwID, 4);
    pMsg->WriteBytes(&byKind, 1);
    *pMsg << pstrName->c_str();
    GObj_Cast(m_pOwner)->SendMsgToPeer(pMsg);

    pMsg = GameMsg_Alloc(0x30C9);
    dwID = pData->m_pCOS->m_dwGameID;
    byKind = 5;
    pMsg->WriteBytes(&dwID, 4);
    pMsg->WriteBytes(&byKind, 1);
    *pMsg << pstrName->c_str();
    CGObj::SendToRegion((CGObjChar*)pData->m_pCOS, pMsg);
}

void COSItem_SendState(DWORD dwItemID)
{
    CGObjChar* pObj = CGame::FindObjectByID(dwItemID);
    if (pObj && GObj_Cast(pObj)->IsContainerItem())
    {
        ((CGItemCOSSummoner*)pObj)->SendStateToOwner();
        return;
    }
    BSAssertFail();
}

void CGObjPC_COSManager::OnHGPChanged(int nOldHGP, DWORD dwGameID)
{
    COSData* pData = FindData(dwGameID);
    if (!pData || !pData->m_pCOS)
    {
        BSAssertFail();
        return;
    }
    CInstanceCOS* pRecord = COS_Record(pData->m_pCOS);
    float fOld = (float)((double)(unsigned int)(100 * nOldHGP) / 10000.0);
    if (fOld < 30.0)
    {
        float fNew = (float)((double)(100 * (WORD)pRecord->HGP) / 10000.0);
        if (fNew >= 30.0)
            pData->m_pCOS->InitParams();
    }
    CMsg* pMsg = GObj_Cast(m_pOwner)->AllocMsgForPeer(0x30C9);
    BYTE byKind = 4;
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&pRecord->HGP, 2);
    GObj_Cast(m_pOwner)->SendMsgToPeer(pMsg);
}

void CGObjPC_COSManager::SendRentTime(DWORD dwItemID, DWORD dwCOSID)
{
    CGObjChar* pObj = CGame::FindObjectByID(dwItemID);
    if (!pObj)
    {
        BSAssertFail();                         // the item left the world
        return;
    }
    if (!GObj_Cast(pObj)->IsContainerItem())
        return;
    CGItemCOSSummoner* pItem = (CGItemCOSSummoner*)pObj;
    CInstanceCOS* pRecord = static_cast<CInstanceCOS*>(pItem->GetCharData()->m_pRecord);
    if (!pRecord)
    {
        BSAssertFail();
        return;
    }
    if (pRecord->ID != (int)dwCOSID)
        BSAssertFail();
    BYTE bySlot = m_pOwner->m_Inventory.FindItemSlotFrom((CGItem*)pItem, 13);
    if (bySlot == 0xFF)
    {
        BSAssertFail();
        return;
    }
    CDateTime now = CDateTime::GetCurrent();
    const TIMESTAMP_STRUCT& end = pRecord->RentEndTime;
    CDateTime timeEnd(end.year, end.month, end.day, end.hour, end.minute, end.second);
    CTimeSpan span = timeEnd - now;
    BYTE byState = pItem->GetSummonState(pRecord->State);
    // BUILD: the call was lost in restructure R4a (375c825); restored from its parent.
    m_pOwner->SendItemChange(&m_pOwner->m_Inventory,
                                   bySlot, 0xC0, byState, span.m_lSpan);
}

CGObjCOS* CGObjPC_COSManager::SpawnCOS(const RefObjCommon* pRef, CharData* pData, BYTE bySlot)
{
    if (!m_pOwner)
        BSAssertFail();
    GOBJ_PLACE place = GObj_PlaceOf(m_pOwner);
    float fAngle = m_pOwner->GetMoveAngle();
    float fDistance = 0.0f;
    WORD wTypeID = pRef->TypeID;
    if (InstanceRecord_IsCOSTypeID4_3or4(wTypeID) || RefObj_IsGuildMercenary(wTypeID) == 1)
        fDistance = PET_SPAWN_DISTANCE;

    void* pAI = GetSingleton_CGameAI()->FindForRef(pRef, 0);
    if (!pAI)
    {
        pAI = GetSingleton_CGameReferenceData()->FindTactics(1001);
    }
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION worldPos;
    DWORD dwWorld = *(DWORD*)GObj_Cast(m_pOwner)->GetWorldID(&worldPos);
    CGObjCOS* pCOS = (CGObjCOS*)pWorldMgr->SpawnMonster(&place, dwWorld, (INT_PTR)m_pOwner,
                                                        (const BYTE*)pRef, 0, (INT_PTR)pAI, fAngle,
                                                        fDistance, 0, (INT_PTR)pData, 0, 0.0f, 1);
    if (!pCOS)
        return NULL;

    pCOS->FollowOwner();
    if (!pCOS->IsMercenary())
    {
        int nIndex = 1;
        if (pCOS->IsPet() == 1)
            nIndex = (pCOS->IsGoldPet() != 1) + 2;
        CGObjRelation* pRelation = m_pOwner->m_RelationMgr.GetRelation(nIndex);
        pRelation->Observe((CGObjChar*)pCOS, 6, -1);               // sub_4F9A90
    }

    CMsg* pMsg = GObj_Cast(m_pOwner)->AllocMsgForPeer(0x30C8);
    CMsgStream& stream = PCDataStream_Attach(pMsg);
    pCOS->WriteToStream(&stream, 1);
    stream.Detach(pMsg);
    if (RefTypeID_IsPetCOS(pRef->TypeID) == 1)
    {
        if (bySlot == 0xFF)
            BSAssertFail();
        pMsg->WriteBytes(&bySlot, 1);
    }
    GObj_Cast(m_pOwner)->SendMsgToPeer(pMsg);

    if (pCOS->vf374())
    {
        if (!((CTimedJobManager*)pCOS->vf374())->Init(pCOS, &pData->m_listTimedJob))
            return NULL;
        ((CTimedJobManager*)pCOS->vf374())->Start();
    }
    return pCOS;
}

BYTE CGObjPC_COSManager::OnCOSLeave(COSData* pData, BOOL bKeepCOS)
{
    CGObjCOS* pCOS = pData->m_pCOS;
    if (m_pRide && m_pRide == pCOS)
    {
        if (m_pOwner->IsRiding() != 1)
            BSAssertFail();
        WORD wError = 0;
        m_pOwner->DismountCOS(&wError);
    }
    if (!bKeepCOS)
        pCOS->DetachFromOwner();
    return 1;
}

// The entry of a failed release is destroyed (the binary has erased it from its map already and
// loses it).
BOOL CGObjPC_COSManager::ReleaseCOSByID(DWORD_PTR dwGameID, BOOL bKeepCOS, BYTE byKind,
                                        DWORD_PTR dwUnused)
{
    COSDataMap::iterator it = m_mapCart.find((DWORD)dwGameID);
    if (it != m_mapCart.end())
    {
        COSData* pData = it->second;
        m_mapCart.erase(it);
        if (ReleaseCOS(pData, bKeepCOS, byKind, dwUnused))
            return TRUE;
        COSData::Destroy(&pData);
        return FALSE;
    }
    it = m_mapCOS.find((DWORD)dwGameID);
    if (it != m_mapCOS.end())
    {
        COSData* pData = it->second;
        m_mapCOS.erase(it);
        if (ReleaseCOS(pData, bKeepCOS, byKind, dwUnused))
            return TRUE;
        COSData::Destroy(&pData);
        return FALSE;
    }
    return FALSE;
}

BOOL CGObjPC_COSManager::AddPetData(CharData* pData)
{
    const DWORD& dwID = (DWORD&)static_cast<CInstanceCOS*>(pData->m_pRecord)->ID;
    if (m_mapPetData.find(dwID) != m_mapPetData.end())
    {
        BSAssertFail();
        return FALSE;
    }
    m_mapPetData.insert(CharDataMap::value_type(dwID, pData));
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// The lookups

COSData* CGObjPC_COSManager::FindData(DWORD dwGameID)
{
    COSDataMap::iterator it = m_mapCOS.find((DWORD)dwGameID);
    if (it != m_mapCOS.end())
        return it->second;
    it = m_mapCart.find((DWORD)dwGameID);
    if (it != m_mapCart.end())
        return it->second;
    return NULL;
}

COSData* CGObjPC_COSManager::FindDataByCOSID(DWORD dwCOSID)
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        COSData* pData = it->second;
        if (pData->m_pCOS->GetID64() == (__int64)dwCOSID)
            return pData;
    }
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        COSData* pData = it->second;
        if (pData->m_pCOS->GetID64() == (__int64)dwCOSID)
            return pData;
    }
    return NULL;
}

CGObjCOS* CGObjPC_COSManager::FindCOS(DWORD dwGameID)
{
    COSDataMap::iterator it = m_mapCart.find((DWORD)dwGameID);
    if (it != m_mapCart.end())
        return it->second->m_pCOS;
    it = m_mapCOS.find((DWORD)dwGameID);
    if (it != m_mapCOS.end())
        return it->second->m_pCOS;
    return NULL;
}

int CGObjPC_COSManager::CollectCOS(std::vector<CGObjCOS*>* pvecCOS, CGObjPC_COSManager* pMgr)
{
    for (COSDataMap::iterator it = pMgr->m_mapCart.begin(); it != pMgr->m_mapCart.end(); ++it)
        pvecCOS->push_back(it->second->m_pCOS);                     // sub_4FEF30
    for (COSDataMap::iterator it = pMgr->m_mapCOS.begin(); it != pMgr->m_mapCOS.end(); ++it)
        pvecCOS->push_back(it->second->m_pCOS);
    for (MonsterMap::iterator it = pMgr->m_mapMonster.begin(); it != pMgr->m_mapMonster.end();
         ++it)
    {
        if (it->second)
            pvecCOS->push_back(it->second);
    }
    return (int)pvecCOS->size();
}

CGObjCOS* CGObjPC_COSManager::FindSilkPet()
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        COSData* pData = it->second;
        if (pData->m_pCOS->IsSilkPet() == 1)
            return pData->m_pCOS;
    }
    return NULL;
}

BYTE CGObjPC_COSManager::RemoveData(DWORD dwGameID)
{
    COSDataMap::iterator it = m_mapCOS.find((DWORD)dwGameID);
    if (it == m_mapCOS.end())
    {
        BSAssertFail();
        return 0;
    }
    m_mapCOS.erase(it);
    return 1;
}

WORD CGObjPC_COSManager::OnCOSCommand(DWORD dwGameID, CMsg* pMsg)
{
    COSDataMap::iterator it = m_mapCOS.find((DWORD)dwGameID);
    if (it != m_mapCOS.end())
        return it->second->m_pCOS->OnOwnerCommand(pMsg);
    it = m_mapCart.find((DWORD)dwGameID);
    if (it != m_mapCart.end())
        return it->second->m_pCOS->OnOwnerCommand(pMsg);
    pMsg->SkipRemaining();
    return 0x4406;
}

// ---------------------------------------------------------------------------------------------
// The ride

BOOL CGObjPC_COSManager::Mount(DWORD dwGameID, WORD* pwError)
{
    if (!dwGameID)
    {
        *pwError = 3;
        return FALSE;
    }
    CGObjCOS* pCOS = FindCOS(dwGameID);
    if (!pCOS)
    {
        *pwError = 7;
        return FALSE;
    }
    if (m_pOwner->IsCasting() || m_pOwner->m_SkillBlock.m_pShieldBuff)
    {
        *pwError = 2;
        return FALSE;
    }
    if (m_pOwner->RidingFlag() == 1 || m_pRide)
    {
        *pwError = 5;
        return FALSE;
    }
    if (!pCOS->CanBeVehicle())
    {
        *pwError = 8;
        return FALSE;
    }
    if (GObj_Cast(m_pOwner)->GetJobState() == 3 && pCOS->IsCart())
    {
        *pwError = 10;
        return FALSE;
    }
    if (GObj_Cast(m_pOwner)->GetBodyMode() == 7 || GObj_Cast(m_pOwner)->GetBodyMode() == 6)
    {
        *pwError = 12;
        return FALSE;
    }
    GOBJ_PLACE place = GObj_PlaceOf(pCOS);
    GOBJ_PLACE& ownerPlace = GObj_PlaceOf(m_pOwner);
    if ((WORD)(ownerPlace.wRegionID ^ place.wRegionID) & 0x8000)
    {
        *pwError = 4;
        return FALSE;
    }
    Vector3 vOffset = { 0.0f, 0.0f, 0.0f };
    RegionID::GetOffsetChecked(&vOffset, &place.pos, &ownerPlace.pos, &ownerPlace.wRegionID,
                            &place.wRegionID);
    if (vOffset.Length() > 30.0)
    {
        *pwError = 4;
        return FALSE;
    }
    if (GObj_Cast(m_pOwner)->MoveToPlace(place, 0) != 2)
    {
        *pwError = 9;
        return FALSE;
    }
    m_pRide = pCOS;
    return TRUE;
}

BOOL CGObjPC_COSManager::Dismount(WORD* pwError)
{
    if (!m_pRide)
    {
        *pwError = 3;
        return FALSE;
    }
    if (m_pOwner->RidingFlag() != 1)
    {
        *pwError = 5;
        return FALSE;
    }
    m_pRide->StopMove(m_pOwner->GetMoveAngle(), 1);
    m_pOwner->RidingFlag() = 0;
    m_pOwner->SetSpeedMode(((const CGObjCOS*)m_pRide)->m_Move.bySpeedMode);
    m_pRide->NotifyCmdSource10();
    m_pOwner->StopMove(m_pOwner->GetMoveAngle(), 0);
    m_pRide = NULL;
    *pwError = 1;
    return TRUE;
}

void CGObjPC_COSManager::StopRide(const float* pfAngle, const int* pnArg)
{
    if (m_pRide && m_pRide->IsMoving())
        m_pRide->StopMove(*pfAngle, *pnArg);
}

DWORD CGObjPC_COSManager::GetRideID()
{
    if (!m_pRide)
        return 0;
    return m_pRide->m_dwGameID;
}

void CGObjPC_COSManager::SetRideSpeedMode(BYTE byMode)
{
    if (!m_pRide)
    {
        BSAssertFail();
        return;
    }
    m_pRide->SetSpeedMode(byMode);
}

// ---------------------------------------------------------------------------------------------
// The loops over the COS

void CGObjPC_COSManager::BackupDB(INT_PTR nArg1, BYTE byArg2, DWORD dwGameID)
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        COSData* pData = it->second;
        if (!pData->m_pCOS)
            BSAssertFail();
        CGObjCOS* pCOS = pData->m_pCOS;
        if (pCOS && (!dwGameID || pCOS->m_dwGameID == dwGameID))
            pCOS->BackupDB(nArg1, byArg2, dwGameID);
    }
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        COSData* pData = it->second;
        if (!pData->m_pCOS)
            BSAssertFail();
        CGObjCOS* pCOS = pData->m_pCOS;
        if (pCOS && (!dwGameID || pCOS->m_dwGameID == dwGameID))
            pCOS->BackupDB(nArg1, byArg2, dwGameID);
    }
}

void CGObjPC_COSManager::SendOwnerState(BYTE byMask)
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
        it->second->m_pCOS->SendOwnerState(byMask);
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
        it->second->m_pCOS->SendOwnerState(byMask);
}

void CGObjPC_COSManager::RefreshCartInventory()
{
    if (!m_pOwner)
        BSAssertFail();
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        COSData* pData = it->second;
        CGObjCOS* pCOS = pData->m_pCOS;
        CGStorage* pInventory = &pCOS->m_Inventory;
        int nOldSize = pInventory->m_nSize;
        int nSize = pCOS->CalcInventorySize(GObj_Cast(m_pOwner)->GetMaxLevel());
        if (nSize > nOldSize)
        {
            CMsg* pMsg = GObj_Cast(m_pOwner)->AllocMsgForPeer(0x30C9);
            DWORD dwID = pData->m_pCOS->m_dwGameID;
            BYTE byKind = 2;
            BYTE bySize = (BYTE)nSize;
            pMsg->WriteBytes(&dwID, 4);
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&bySize, 1);
            CMsgStream& stream = PCDataStream_Attach(pMsg);
            pInventory->WriteRangeToPCData(nOldSize, pInventory->m_nSize);
            stream.Detach(pMsg);
            GObj_Cast(m_pOwner)->SendMsgToPeer(pMsg);
        }
    }
}

void CGObjPC_COSManager::ShareExpWithGoldPet(CGObjChar* pTarget, DWORD dwDamage, float fRate,
                                             int nExpBonus, int nSpBonus, BYTE byFlags)
{
    if (!pTarget || !dwDamage)
        return;
    COSData* pData = NULL;
    int nEventExp = 0;
    int nEventSp = 0;
    COSDataMap::iterator it;
    for (it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        pData = it->second;
        if (pData->m_pCOS)
        {
            nEventExp = 0;
            nEventSp = 0;
            if (pData->m_pCOS->IsGoldPet() == 1)
                break;
        }
    }
    if (it == m_mapCOS.end())
        return;

    CFormulae* pFormulae = GetSingleton_CFormulae();
    float fDamage = (float)dwDamage;
    __int64 nExp = (__int64)pFormulae->CalcExp(pTarget, NULL, (CGObjChar*)pData->m_pCOS,
                                               fDamage);
    int nSp = GetSingleton_CFormulae()->CalcSkillExp((CGObjChar*)pData->m_pCOS, pTarget,
                                                     fDamage);
    if (nExp <= 0 && nSp <= 0)
        return;

    float fEvent;
    if (fRate > 0.0f)
    {
        nExp = (int)(__int64)((double)nExp * fRate);
        nSp = (int)(__int64)(fRate * (double)nSp);
        if (byFlags & 2)
        {
            fEvent = g_fExpRatio2;
            if (fEvent >= 1.01f)
            {
                nEventExp = (int)(__int64)((double)nExp * (fEvent - 1.0));
                nEventSp = (int)(__int64)((fEvent - 1.0) * (double)nSp);
            }
        }
    }
    else if (byFlags & 2)
    {
        fEvent = g_fExpRatio;
        if (fEvent >= 1.01f)
        {
            nEventExp = (int)(__int64)((double)nExp * (fEvent - 1.0));
            nEventSp = (int)(__int64)((fEvent - 1.0) * (double)nSp);
        }
    }

    int nBonusExp;
    int nBonusSp;
    if (nExpBonus > 0 || nSpBonus > 0)
    {
        nBonusExp = (int)(__int64)((double)nExpBonus / 100.0 * (double)nExp);
        nBonusSp = (int)(__int64)((double)nSpBonus / 100.0 * (double)nSp);
    }
    else
    {
        nBonusExp = 0;
        nBonusSp = 0;
    }
    float fParam = (float)(pData->m_pCOS->m_Param.GetValue(0xBA) / 100.0);
    if (fParam > 0.0f)
    {
        nBonusExp += (int)(__int64)((double)nExp * fParam);
        nBonusSp += (int)(__int64)(fParam * (double)nSp);
    }
    if (nEventExp < 0)
        nEventExp = 0;
    if (nEventSp < 0)
        nEventSp = 0;
    if (nBonusExp < 0)
        nBonusExp = 0;
    if (nBonusSp < 0)
        nBonusSp = 0;
    __int64 nTotalExp = nExp + (__int64)nEventExp + (__int64)nBonusExp;
    __int64 nTotalSp = (__int64)(nSp + nBonusSp + nEventSp);
    pData->m_pCOS->OffsetExpPoint(pTarget->m_dwGameID, (DWORD)nTotalExp, (int)(nTotalExp >> 32),
                                  (int)nTotalSp, (int)(nTotalSp >> 32), 0);
}

void CGObjPC_COSManager::ShareGoldExp(CGObjChar* pKilled)
{
    if (!pKilled || !GObj_Cast(pKilled)->IsPC())
        return;
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        COSData* pData = it->second;
        if (!pData->m_pCOS || pData->m_pCOS->IsGoldPet() != 1)
            continue;
        BYTE byLevel;
        if (pData->m_pCOS->GetLevel() >= GObj_Cast(pKilled)->GetLevel())
            byLevel = GObj_Cast(pKilled)->GetLevel();
        else
            byLevel = pData->m_pCOS->GetLevel();
        int nExp =
            ((const RefLevelData*)GetSingleton_CGameReferenceData()->GetLevelData(
                byLevel))->GUST_Mob_Exp;
        if (nExp)
        {
            if (pKilled->m_pLifeState[0x0C] == 2)
                nExp *= 2;
            pData->m_pCOS->OffsetExpPoint(pKilled->m_dwGameID, nExp, nExp >> 31, 0, 0, 0);
        }
    }
}

WORD CGObjPC_COSManager::CanSummon(const RefObjCommon* pRef)
{
    WORD wTypeID = pRef->TypeID;
    switch (wTypeID >> 11)
    {
    case 1:
    case 2:
        if (m_pRide || m_mapCart.size() >= 1)
            return 0x185C;
        if (TypeID_Is1_2_3_2(&wTypeID) == 1 && GObj_Cast(m_pOwner)->GetJobState() != 1 &&
            GObj_Cast(m_pOwner)->GetJobState() != 2)
        {
            return 0x1849;
        }
        return 1;
    case 3:
    case 4:
    {
        BYTE byLevel = GObj_Cast(m_pOwner)->GetLevel();
        if ((m_pOwner && byLevel < 5) ||
            static_cast<const RefObjChar*>(pRef)->Lvl > byLevel)
        {
            return 0x186C;
        }
        for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
        {
            WORD wCOSTypeID;
            if (*GObj_Cast((CGObj*)it->second->m_pCOS)->GetTID(&wCOSTypeID) == wTypeID)
                return 0x18A9;
        }
        return 1;
    }
    case 5:
    {
        CGuildCommon* pGuild = GObjPC_GetGuild(m_pOwner);
        if (!pGuild || CGuild::GetLevelChecked(pGuild) < 3)
            return 5;
        if (!pGuild->IsMemberMaster((DWORD)m_pOwner->GetID64()))
            return 0x18BC;
        if (!CGuild::GetMercenaryCount(pGuild))
        {
            LogPrintf(0x2000001,
                      "Trying to summon 0 mernacery count codename[%s] GuildID[%d] GuildLevel[%d]",
                      pRef->CodeName128.c_str(), ((CGuildCommon*)(CGuild*)pGuild)->GetID(),
                      CGuild::GetLevelChecked(pGuild));
            return 5;
        }
        for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
        {
            WORD wCOSTypeID;
            if (RefObj_IsGuildMercenary(*GObj_Cast((CGObj*)it->second->m_pCOS)->GetTID(&wCOSTypeID))
                == 1)
            {
                return 0x18C9;
            }
        }
        return 1;
    }
    default:
        BSAssertFail();
        return 5;
    }
}

CGObjCOS* CGObjPC_COSManager::FindCartWithInventory(int* pnSize)
{
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        COSData* pData = it->second;
        *pnSize = pData->m_pCOS->m_Inventory.m_nSize;
        if ((unsigned int)*pnSize > 0)
            return pData->m_pCOS;
    }
    *pnSize = 0;
    return NULL;
}

BOOL CGObjPC_COSManager::CanMoveBy(const Vector3* pStep, BYTE* pbyReason)
{
    if (!m_pOwner)
        BSAssertFail();
    BOOL bCart = HasCart() != 0;
    BOOL bMonster = m_mapMonster.size() != 0;
    if (!bCart && !bMonster)
        return TRUE;

    GOBJ_PLACE ownerPlace = GObj_PlaceOf(m_pOwner);
    if (bCart)
    {
        for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
        {
            GOBJ_PLACE cosPlace = GObj_PlaceOf(it->second->m_pCOS);
            Vector3 vNow;
            RegionID::GetOffsetChecked(&vNow, &cosPlace.pos, &ownerPlace.pos, &ownerPlace.wRegionID,
                                    &cosPlace.wRegionID);
            GOBJ_PLACE newPlace = GObj_PlaceOf(m_pOwner);
            newPlace.x = pStep->x + newPlace.x;
            newPlace.y = pStep->y + newPlace.y;
            newPlace.z = pStep->z + newPlace.z;
            Vector3 vNew;
            RegionID::GetOffsetChecked(&vNew, &cosPlace.pos, &newPlace.pos, &newPlace.wRegionID,
                                    &cosPlace.wRegionID);
            float fNow = Offset_LengthXZ(&vNow);
            if (fNow > CART_MOVE_LIMIT && fNow < Offset_LengthXZ(&vNew))
            {
                *pbyReason = 1;
                return FALSE;
            }
        }
    }
    if (!bMonster)
        return TRUE;
    for (MonsterMap::iterator it = m_mapMonster.begin(); it != m_mapMonster.end(); ++it)
    {
        GOBJ_PLACE cosPlace = GObj_PlaceOf(it->second);
        Vector3 vNow;
        RegionID::GetOffsetChecked(&vNow, &cosPlace.pos, &ownerPlace.pos, &ownerPlace.wRegionID,
                                &cosPlace.wRegionID);
        GOBJ_PLACE newPlace = GObj_PlaceOf(m_pOwner);
        newPlace.x = pStep->x + newPlace.x;
        newPlace.y = pStep->y + newPlace.y;
        newPlace.z = pStep->z + newPlace.z;
        Vector3 vNew;
        RegionID::GetOffsetChecked(&vNew, &cosPlace.pos, &newPlace.pos, &newPlace.wRegionID,
                                &cosPlace.wRegionID);
        float fNow = Offset_LengthXZ(&vNow);
        if (MONSTER_MOVE_LIMIT < fNow && fNow < Offset_LengthXZ(&vNew))
        {
            *pbyReason = 2;
            return FALSE;
        }
    }
    return TRUE;
}

BOOL CGObjPC_COSManager::CartHasTradeItem()
{
    if (!m_mapCart.size())
        return FALSE;
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        if (it->second->m_pCOS->IHaveTradeItem() == 1)
            return TRUE;
    }
    return FALSE;
}

BOOL CGObjPC_COSManager::CartHas188()
{
    if (!m_mapCart.size())
        return FALSE;
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
    {
        if (it->second->m_pCOS->GetWorldLayerEventHandlers2() == 1)
            return TRUE;
    }
    return FALSE;
}

BOOL CGObjPC_COSManager::HasCart()
{
    if (!m_mapCart.size())
        return FALSE;
    return m_mapCart.begin()->second->m_pCOS->IsCart() == 1;
}

BOOL CGObjPC_COSManager::HasMercenary()
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        if (it->second->m_pCOS->IsMercenary() == 1)
            return TRUE;
    }
    return FALSE;
}

CGObjCOS* CGObjPC_COSManager::GetCart()
{
    if (!m_mapCart.size())
        return NULL;
    return m_mapCart.begin()->second->m_pCOS;
}

void CGObjPC_COSManager::SetBodyModeAll(BYTE byMode)
{
    for (COSDataMap::iterator it = m_mapCart.begin(); it != m_mapCart.end(); ++it)
        it->second->m_pCOS->SetBodyMode(byMode, 0xFF, 0.0f, 0);
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
        it->second->m_pCOS->SetBodyMode(byMode, 0xFF, 0.0f, 0);
    for (MonsterMap::iterator it = m_mapMonster.begin(); it != m_mapMonster.end(); ++it)
        it->second->SetBodyMode(byMode, 0xFF, 0.0f, 0);
}

// ---------------------------------------------------------------------------------------------
// The monsters that follow the player

BOOL CGObjPC_COSManager::AddMonster(CGObjCOS* pMonster, CGObjPC_COSManager* pMgr)
{
    if (!pMonster)
    {
        BSAssertFail();
        return FALSE;
    }
    DWORD dwKey = pMonster->GetRefObjID();
    if (pMgr->m_mapMonster.find(dwKey) != pMgr->m_mapMonster.end())
        return FALSE;
    pMgr->m_mapMonster.insert(MonsterMap::value_type(dwKey, pMonster));
    pMonster->FollowOwner();
    return TRUE;
}

CGObjCOS* CGObjPC_COSManager::FindMonster(DWORD dwKey)
{
    MonsterMap::iterator it = m_mapMonster.find(dwKey);
    if (it == m_mapMonster.end())
        return NULL;
    return it->second;
}

BOOL CGObjPC_COSManager::RemoveMonster(DWORD dwKey)
{
    MonsterMap::iterator it = m_mapMonster.find(dwKey);
    if (it == m_mapMonster.end())
        return FALSE;
    it->second->DetachFromOwner();
    m_mapMonster.erase(it);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// The mercenaries

WORD CGObjPC_COSManager::ReleaseMercenaries()
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end();)
    {
        COSData* pData = it->second;
        if (pData->m_pCOS->IsMercenary() == 1 && pData->m_pCOS->GetLifeState() == 1)
        {
            COSDataMap::iterator itNext = it;
            ++itNext;
            DWORD dwCOSID = (DWORD)pData->m_pCOS->GetID64();
            DWORD dwUnused;
            if (!ReleaseCOS(pData, FALSE, 1, (DWORD_PTR)&dwUnused))
            {
                // The entry is destroyed here (the binary drops it with the erase below).
                BSAssertFail();
                LogPrintf(0x2000001, "Release Mercenary failed!! OwnerCharID[%d] MercenaryDBID[%d]",
                          (DWORD)m_pOwner->GetID64(), dwCOSID);
                pData->m_pCOS->DetachFromOwner();
                COSData::Destroy(&pData);
            }
            m_mapCOS.erase(it);
            it = itNext;
        }
        else
        {
            ++it;
        }
    }
    GetSingleton_CLogBuilder()->LogChar(NULL, m_pOwner, 0x53, 3, 0);
    return 1;
}

void CGObjPC_COSManager::ApplyMercenaryGuildBonus()
{
    for (COSDataMap::iterator it = m_mapCOS.begin(); it != m_mapCOS.end(); ++it)
    {
        CGObjCOS* pCOS = it->second->m_pCOS;
        if (pCOS->IsMercenary() == 1 && pCOS->GetLifeState() == 1)
            static_cast<CGObjCOS_Mercenary*>(pCOS)->ApplyOwnerGuildBonus(1);
    }
}

// ---------------------------------------------------------------------------------------------
// The free functions the earlier parts declared


// sub_501AC0 (map in eax, key pushed)
RefTacticsRow* CReferenceData::FindTactics(DWORD dwTacticsID)
{
    return MapFindValue(m_mapTactics, dwTacticsID);
}
