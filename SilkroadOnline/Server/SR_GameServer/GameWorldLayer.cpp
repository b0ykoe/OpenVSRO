#include "SR_GameServer/GameWorldLayer.h"
#include "NavMesh_new/RegionManagerBody.h"

#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"          // g_wGameServerIndex
#include "SR_GameServer/GameAI.h"               // CGameAI::FindForRef
#include "SR_GameServer/GObjPC.h"             // m_WorldContext
#include "ServerCommon/RefDataTeleport.h"           // RefTeleportLinkedEvent
#include "ServerCommon/ShardDB.h"                   // GetSingleton_CShardDB
#include "SR_GameServer/Region.h"
#include "SR_GameServer/WorldMap.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GameTriggerAction.h"   // CGameTrigger, CGameTriggerVariable

// The members of CGameWorldLayer (GameWorldLayer.h).

namespace
{

// The place data of an event zone (the _RefEventZone row's +0xDC): +0xC the region, +0x10 /
// +0x14 / +0x18 the position, +0x1C the angle.
const SNavCallBack* EventZone_GetPlaceData(const RefTeleportLinkedEvent* pZone)
{
    return (const SNavCallBack*)pZone->dwDC;
}

}  // namespace

// sub_5F3220
CGameTriggerVariable* CGameWorldLayer::FindTriggerVariable(const std::string* pName,
                                                           const std::string* pScope,
                                                           DWORD dwTriggerID)
{
    // BUG(GS-2170): the branches are swapped: "Trigger" (any scope but "Layer") reads the
    // layer's variables and "Layer" reads the trigger's.
    if (!TriggerScope_Equals(*pScope, "Layer"))
        return CGameTriggerVariable::Find(&m_mapTriggerVariable, *pName);
    if (TriggerScope_Equals(*pScope, "Trigger"))
    {
        BSAssertFail();
        return NULL;
    }
    CGameTrigger* pTrigger = MapFindValue(m_mapTrigger, dwTriggerID);       // sub_67EE70
    if (!pTrigger)
        return NULL;
    return pTrigger->FindVariable(*pName);
}

// sub_5F3310
CGObjChar* CGameWorldLayer::CreateEventZoneObject(const RefTeleportLinkedEvent* pZone)
{
    if (!pZone || !pZone->dwDC || !m_wLayerID)
        return NULL;

    DWORD dwWorldLayer = GameWorld_MakeKey(m_dwWorldID, m_wLayerID);
    const BYTE* pRefObj;
    {
        std::string strCodeName("STORE_EVENTZONE_DEFAULT");
        pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRefObj)
        return NULL;
    WORD wTypeID = ((const RefObjCommon*)pRefObj)->TypeID;
    if (!TypeID_Is4_2(&wTypeID))
        return NULL;

    // Instance table 27 (_STRUCT, CInstanceStruct): the record gets the reference object's ID.
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1B);
    if (!pTable)
        return NULL;
    DWORD dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
    CDBRecord* pRecord = ((CDBTable*)pTable)->CreateRecord();
    static_cast<CInstanceStruct*>(pRecord)->m_nRefObjID = (int)dwRefObjID;
    if (!dwRefObjID)
        BSAssertFail();
    CGObjChar* pObj = CGObjFactory::CreateNPC(dwWorldLayer, pRecord, NULL, (void*)pZone, 1);
    if (!pObj)
    {
        ((CDBTable*)pTable)->FreeRecord(pRecord);
        return NULL;
    }

    const SNavCallBack* pData = EventZone_GetPlaceData(pZone);
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = pData->m_wRegionID;
    place.w0A = 0;          // the original leaves the stack's high WORD here
    place.x = pData->m_fX;
    place.y = pData->m_fY;
    place.z = pData->m_fZ;
    float fAngle = pData->m_fRadius;
    if (!GObj_Cast((CGObj*)pObj)->EnterWorld(dwWorldLayer, place, place, fAngle, 1))
    {
        GetSingleton_CGame()->RemoveObject((CGObj*)pObj);
        return NULL;
    }
    return pObj;
}

// sub_5F2A40
void CGameWorldLayer::CreateEventZoneObjects()
{
    if (!m_wLayerID)
        return;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)m_dwWorldID);
    if (!pWorld)
        return;

    RegionMap& regions = pWorld->GetWorldMap()->m_mapRegion;
    for (RegionMap::iterator it = regions.begin(); it != regions.end(); ++it)
    {
        const RefRegionRow* pRef = (const RefRegionRow*)it->second->m_pRef;
        std::vector<RefTeleportLinkedEvent*> vecZone(pRef->vecEventZone);
        for (UINT i = 0; i < vecZone.size(); ++i)
        {
            if (!CreateEventZoneObject(vecZone[i]))
                BSAssertFail();
        }
    }
}

// CGameWorldLayer::vf01 (0x5F2680)
void CGameWorldLayer::Release()
{
    PoolObject_Release(this, "CGameWorldLayer");
}

// CQue_CGameWorldLayer (0xD0B320; its dynamic initializer ends at 0x5F3974, the name is set
// by sub_5F3EF0; 500 objects per block).
CChunkAllocatorST<CGameWorldLayer> CGameWorldLayer::s_Pool(NULL, 0, 500, "CGameWorldLayer");

// sub_5F26C0. The three trigger maps are wrapped in the binary: the event map's constructor
// (sub_5F2420, inlined) runs CGameTrigger::ClearEventMap, the trigger map's (sub_5F2530)
// CGameTrigger::ClearTriggerMap (NoOp_13), the variable map's (sub_5EB1B0)
// CGameTriggerVariable::ClearMap; the body repeats the three. m_bInUse is not set.
CGameWorldLayer::CGameWorldLayer()
{
    m_dw14 = 0;
    CGameTrigger::ClearEventMap(&m_mapTriggerEvent);
    CGameTrigger::ClearTriggerMap(&m_mapTrigger);
    CGameTriggerVariable::ClearMap(&m_mapTriggerVariable);
    m_dwInstanceID = 0;
    m_wLayerID = 0;
    m_dw14 = 0;
    m_dwWorldID = 0;
    m_dw6C = 0;
    CGameTrigger::ClearEventMap(&m_mapTriggerEvent);
    CGameTrigger::ClearTriggerMap(&m_mapTrigger);
    CGameTriggerVariable::ClearMap(&m_mapTriggerVariable);
}

// sub_5F2820: no body; the members in reverse order. The wrapped maps run their clears: the
// variables back to their pool (sub_5EB210: ReleaseAll), the triggers cleared (sub_5F2590:
// CGameTrigger::ReleaseTriggers), the event map emptied (sub_5F2480).
CGameWorldLayer::~CGameWorldLayer()
{
    CGameTriggerVariable::ReleaseAll(&m_mapTriggerVariable);
    CGameTrigger::ReleaseTriggers(&m_mapTrigger);
    m_mapTriggerEvent.clear();
}

// CGameWorldLayer::vf04. The hive slots and the trigger / variable loads are asserted; the
// binary returns the variable load's eax (1), after a failed one whatever the assert leaves
// (0 here).
int CGameWorldLayer::Init(DWORD dwWorldID, DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                          const sGameWorldCreateParam* pParam)
{
    m_dwWorldID = dwWorldID;
    m_dw6C = 0;
    if (!GetSingleton_CGameAI()->CreateInstanceHiveSlots(this, (WORD)m_dwWorldID))
        BSAssertFail();
    m_wLayerID = wLayerID;
    m_dwInstanceID = dwInstanceID;
    m_dw14 = *pdw14;
    pParam->CopyTo(m_Param);
    m_mapUser.clear();
    m_mapData.clear();
    m_EventHandlers.Clear();
    m_ActorMgr.Reset();
    CGameTrigger::ClearEventMap(&m_mapTriggerEvent);
    CGameTrigger::ClearTriggerMap(&m_mapTrigger);
    CGameTriggerVariable::ClearMap(&m_mapTriggerVariable);
    DWORD dwWorldLayer = GameWorld_MakeKey(m_dwWorldID, m_wLayerID);
    if (CGameTrigger::LoadTriggers(&m_mapTrigger, dwWorldLayer, &m_mapTriggerEvent) != 1)
        BSAssertFail();
    int nResult = CGameTriggerVariable::LoadVariables(m_dwWorldID, &m_mapTriggerVariable, "Layer");
    if (nResult != 1)
        BSAssertFail();
    return nResult;
}

// CGameWorldLayer::vf05: the layer ID and +0x14 0, the objects and the layer data emptied, the
// actors reset, the event map emptied, the triggers cleared and deleted (unconditionally) and
// the variables back to their pool. The event handlers and the hive slots
// stay.
void CGameWorldLayer::ResetForPool()
{
    m_wLayerID = 0;
    m_dw14 = 0;
    m_mapUser.clear();
    m_mapData.clear();
    m_ActorMgr.Reset();
    m_mapTriggerEvent.clear();
    CGameTrigger::ReleaseTriggers(&m_mapTrigger);
    CGameTriggerVariable::ReleaseAll(&m_mapTriggerVariable);
}

// CGameWorldLayer::vf02 (0x5F2E70): find, else insert a 0 value and find again.
__int64* CGameWorldLayer::GetData(const char* pszName)
{
    if (!pszName)
        BSAssertFail();
    std::string strName(pszName, strlen(pszName));
    std::map<std::string, __int64>::iterator it = m_mapData.find(strName);
    if (it == m_mapData.end())
    {
        m_mapData.insert(std::map<std::string, __int64>::value_type(strName, 0));
        it = m_mapData.find(strName);
    }
    return &it->second;
}

// CGameWorldLayer::vf06 (0x5F2BA0, chunk 80): with objects in the layer and event 19 of kind 0
// not blocked, the event is fired with the first object (a DWORD of the argument); then the
// triggered actors update; then the same for kind 2. al: the kind 2 fire's result, else the
// block test's / the iterator compare's (0 when the layer is empty; Update leaves nothing).
BYTE CGameWorldLayer::Slot06()
{
    if (m_mapUser.size() && m_mapUser.begin() != m_mapUser.end()
        && !m_EventHandlers.IsEventBlocked(0, 19))
    {
        CGameEventArg arg;
        arg.WritePtr(m_mapUser.begin()->second);
        m_EventHandlers.Fire(0, 19, &arg);
    }
    m_ActorMgr.Update();
    BYTE byResult = 0;
    if (m_mapUser.size())
    {
        byResult = m_mapUser.begin() != m_mapUser.end();
        if (byResult)
        {
            byResult = (BYTE)m_EventHandlers.IsEventBlocked(2, 19);
            if (byResult != 1)
            {
                CGameEventArg arg;
                arg.WritePtr(m_mapUser.begin()->second);
                return (BYTE)m_EventHandlers.Fire(2, 19, &arg);
            }
        }
    }
    return byResult;
}

// CGameWorldLayer::vf03 (0x5F3000)
void CGameWorldLayer::SetData(const char* pszName, const __int64* pValue)
{
    if (!pszName)
        BSAssertFail();
    std::string strName(pszName, strlen(pszName));
    m_mapData[strName] = *pValue;
}

// sub_5F3100 (layer in eax; CDataDrivenGameWorld::Update with ENTER_LIMIT_CONDITION_PARTY): every
// player of the layer without a party leaves the world: the DungeonKeyID of the instance record
// he entered last is cleared (column 2), the record becomes the active one and is backed up
// (0x200), then CGameWorldMgr::LeaveWorld. The checked tree iterator is walked as a plain
// iterator; it is advanced after LeaveWorld (as in the binary).
void CGameWorldLayer::RemovePCsWithoutParty()
{
    if (!m_mapUser.size())
        return;
    for (GObjUserMap::iterator it = m_mapUser.begin(); it != m_mapUser.end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj || pObj->IsPC() != 1)
            continue;
        CGObjPC* pPC = (CGObjPC*)pObj;
        if (pPC->m_pParty)
            continue;
        CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindLastEnteredInstanceData();
        if (pData)
        {
            DBRecord_SetColumn(pData, CCharInstanceGameWorldData::s_TableInfo,
                               pData->DungeonKeyID, 0, 2);
            pPC->m_WorldContext.m_pActiveData = pData;
            pPC->BackupData(0x200, 0);
        }
        GetSingleton_CGameWorldMgr()->LeaveWorld(pPC);
    }
}

// sub_5F30D0
BOOL CGameWorldLayer::IsLastEnteredInstance(CGObjPC* pPC)
{
    CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindLastEnteredInstanceData();
    if (!pData)
        return 0;
    return (DWORD)pData->DungeonKeyID == m_dwInstanceID;
}

// sub_5F32F0
CGameTrigger* CGameWorldLayer::FindTrigger(DWORD dwTriggerID)
{
    std::map<DWORD, CGameTrigger*>::iterator it = m_mapTrigger.find(dwTriggerID);
    if (it == m_mapTrigger.end())
        return NULL;
    return it->second;
}

// sub_5F34D0
CGameTrigger* CGameWorldLayer::FindTriggerByCodeName(const std::string* pName)
{
    return CGameTrigger::FindByCodeName(&m_mapTrigger, pName);
}

// sub_5F3210 (layer in edx, type in ebx, argument in esi)
void CGameWorldLayer::FireTriggerEvents(const DWORD* pdwType, CGameEventArg* pArg)
{
    CGameTrigger::FireEvents(&m_mapTriggerEvent, pdwType, pArg);
}

// The members of the layer CGameWorld::GiveExpToGuildMembers / GiveExpToAllianceMembers reward
// (inlined in both); bAlliance: dwID is the alliance ID, else the guild ID.
void CGameWorldLayer::GiveExpToMembers(BOOL bAlliance, DWORD dwID, __int64 nMultiplier)
{
    for (GObjUserMap::iterator it = m_mapUser.begin(); it != m_mapUser.end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj || !pObj->IsPC())
            continue;
        CGObjPC* pPC = dynamic_cast<CGObjPC*>(pObj);
        if (!pPC)
            continue;
        if (bAlliance)
        {
            if (!pPC->GetGuildID() || pPC->GetAllianceID() != dwID)
                continue;
        }
        else if (pPC->GetGuildID() != dwID)
        {
            continue;
        }
        CReferenceData* pRef = GetSingleton_CGameReferenceData();
        BYTE byLevel = GObj_Cast(pPC)->GetLevel();
        // j_STL_vector_Xran_12 (0x411130): the level row.
        const BYTE* pLevel = pRef->GetLevelData(byLevel);
        if (!pLevel)
        {
            BSAssertFail();
            return;
        }
        __int64 nExp = (__int64)(DWORD)((const RefLevelData*)pLevel)->GUST_Mob_Exp * nMultiplier;
        // The sixth argument is a stale stack DWORD in the binary (slot 92 takes 0x18 bytes, five
        // are pushed); 0 here.
        GObj_Cast(pPC)->OffsetExpPoint(0, 0, 0, (int)(DWORD)nExp, (int)(DWORD)(nExp >> 32), 0);
    }
}
