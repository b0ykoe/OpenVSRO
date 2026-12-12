#include "SR_GameServer/BoxOffice.h"

#include "ServerCommon/ReferenceData.h"            // CReferenceData

#include <algorithm>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/PoolObject.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr
#include "SR_GameServer/EventHandlers.h"
#include "SR_GameServer/Game.h"                 // CGame::FindPCByJID / FindObjectByID
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"       // GetSingleton_CGameWorldMgr
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/TradeMgr.h"             // trs_wait_response::Post
#include "BSLib/Util/DateTimeUtil.h"            // GM_GetLocalTimestamp
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager::ResolveMove
#include "ServerCommon/InstanceRecords.h"       // InstanceItem_IsTypeID
#include "ServerCommon/RefDataObj.h"            // RefObjItem
#include "ServerCommon/RefRecords.h"            // RefInstanceWorldStartPosData
#include "SR_GameServer/AsyncQuery.h"           // AQ_GameWorld
#include "SR_GameServer/DataDrivenGameWorld.h"  // CDataDrivenGameWorld::AddLayerObject
#include "SR_GameServer/GameWorldContextEX.h"
#include "SR_GameServer/GameWorldExtern.h"      // g_pRegionManager
#include "SR_GameServer/Guild.h"                // CGuildManager, PackedDateTime_ToTimestamp
#include "SR_GameServer/InstanceItem.h"         // GameDBJob_Post
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SiegeFortressMgr.h"

// BoxOffice.cpp: CWicket (0x601CF0 .. 0x6043C0 of SR_GameServer).

// sub_601D70
CWicket::CWicket()
{
    m_Key.wWorldID = 1;
    m_Key.wLayerID = 1;
    m_listJID.clear();
    *(DWORD*)&m_Key = 0;
    m_dw0C = 0;
}

// CWicket::vf00
void CWicket::Release()
{
    PoolObject_Release(this, "CWicket");
}

// CWicket::dtor
CWicket::~CWicket()
{
}

// CWicket::vf02
void CWicket::Init(const DWORD* pdwWorldKey, DWORD dwArg, const sGameWorldCreateParam* pParam)
{
    *(DWORD*)&m_Key = *pdwWorldKey;
    m_dw0C = dwArg;
    pParam->CopyTo(m_Param);
    CollectMembers();
    EnterMembers();
}

// CWicket::vf03
void CWicket::Reset()
{
    Clear();
}

// CWicket::vf04: the player is looked up again for the move (CGame's JID map, the game
// asserted).
void CWicket::OnTicketCreated(DWORD dwJID, const CCharInstanceGameWorldData* pTicket)
{
    if (m_Param.m_b12 == 4)
    {
        if (!CGame::FindPCByJID(dwJID))
        {
            LogPrintf(0x2000001,
                      "Dump in CWicket::OnTicketCreated WorldID = %d , LayerID = %d, Line %d",
                      pTicket->WorldID, pTicket->LayerID, 297);
            BSAssertFail();
            return;
        }
    }
    if (pTicket->IsActivated != 1)
        return;
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        LogPrintf(0x2000001,
                  "Dump in CWicket::OnTicketCreated WorldID = %d , LayerID = %d, Line %d",
                  pTicket->WorldID, pTicket->LayerID, 316);
        BSAssertFail();
        return;
    }
    float fZ = (float)pTicket->PosZ;
    float fY = (float)pTicket->PosY;
    float fX = (float)pTicket->PosX;
    pPC->MoveTo((DWORD*)&m_Key, (WORD)pTicket->RegionID, fX, fY, fZ, 2);
}

// CWicket::vf05 (chunk 94). The position starts as 0 / 0 / 0 and the region as 0; the saved
// place's world is read and dropped.
int CWicket::MoveToInstance(DWORD dwJID)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return 0;
    Vector3 vPos;
    vPos.z = 0.0f;
    WORD wRegion = 0;
    vPos.y = 0.0f;
    vPos.x = 0.0f;
    if (GetSingleton_CGameWorldMgr()->CanReturnTo(m_Key.wWorldID) == 1 && m_Key.wLayerID == 1)
    {
        WORD wSavedWorld;
        pPC->GetSavedPlace(&wRegion, &vPos, &wSavedWorld);
    }
    else
    {
        CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindInstanceData(&m_Key.wWorldID);
        if (!pData)
            return BSAssertFail();
        wRegion = (WORD)pData->RegionID;
        vPos.x = (float)pData->PosX;
        vPos.y = (float)pData->PosY;
        vPos.z = (float)pData->PosZ;
    }
    return pPC->MoveTo((DWORD*)&m_Key, wRegion, vPos.x, vPos.y, vPos.z, 2);
}

// CWicket::vf06
void CWicket::OnAnswer(DWORD dwObjID, BYTE byAnswer)
{
    BYTE byState = m_Param.m_b12;
    if (byState != 3 && byState != 2)
        BSAssertFail();
    if (byAnswer != 1)
    {
        if (m_Param.m_b12 != 2)
            return;
        if (byAnswer)
            BSAssertFail();
    }
    CGObjChar* pObj = CGame::FindObjectByID(dwObjID);
    if (!pObj)
    {
        BSAssertFail();
        return;
    }
    if (pObj->GetLifeState() != 1)
        return;
    if (!pObj->GetEventHandlers()->IsEventBlocked(1, 24))
    {
        CGameEventArg arg;
        arg.WritePtr(pObj);
        arg.WriteDWORD(*(DWORD*)&m_Key);
        if (pObj->GetEventHandlers()->Fire(1, 24, &arg) == 3)
            return;
    }
    EnterInstance(pObj, byAnswer == 1);
}

// CWicket::vf09: the start position is a random one of the world (abs(rand()) % count); the
// record goes to the DB with AQ_GameWorld kind 0 (sub_441B40, the player in edx).
BYTE CWicket::EnterInstance(CGObjChar* pChar, BYTE byActivated)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(m_Key.wWorldID);
    CGameWorldLayer* pLayer = pWorld ? pWorld->GetLayer(m_Key.wLayerID) : NULL;
    if (!pLayer)
    {
        BSAssertFail();
        return 0;
    }
    size_t nCount = pWorld->m_vecStartPos.size();
    if (nCount == 0)
    {
        BSAssertFail();
        LogPrintf(0x2000000, "There are no start position (WorldID : %d)", m_Key.wWorldID);
        // The original goes on and divides by zero.
        return 0;
    }
    size_t nIndex = (size_t)abs(rand()) % nCount;
    const RefInstanceWorldStartPosData* pStart = pWorld->m_vecStartPos.at(nIndex);
    if (!pStart)
        return 0;

    AQ_GameWorld* pJob = AQ_GameWorld::Alloc();
    CCharInstanceGameWorldData& record = pJob->m_Record;
    // Slot 224 (GetID64): its low DWORD is the CharID.
    record.SetColumn(&CharInstanceGameWorldData::CharID, (int)pChar->GetID64());
    record.SetColumn(&CharInstanceGameWorldData::DungeonKeyID, (int)m_dw0C);
    record.SetColumn(&CharInstanceGameWorldData::WorldID, (int)m_Key.wWorldID);
    record.SetColumn(&CharInstanceGameWorldData::LayerID, (int)m_Key.wLayerID);
    CCharInstanceGameWorldData* pData = pChar->m_WorldContext.FindInstanceData(&m_Key.wWorldID);
    record.SetColumn(&CharInstanceGameWorldData::EnterCount, pData ? pData->EnterCount : 1);
    TIMESTAMP_STRUCT tsNow;
    GM_GetLocalTimestamp(&tsNow);
    record.SetColumn(&CharInstanceGameWorldData::LastEnterTime, tsNow);
    record.SetColumn(&CharInstanceGameWorldData::RegionID, pStart->RegionID);
    record.SetColumn(&CharInstanceGameWorldData::PosX, pStart->PosX);
    record.SetColumn(&CharInstanceGameWorldData::PosY, pStart->PosY);
    record.SetColumn(&CharInstanceGameWorldData::PosZ, pStart->PosZ);
    record.SetColumn(&CharInstanceGameWorldData::IsActivated, byActivated);
    // The opened time is written directly (no setter): the layer's packed create time.
    PackedDateTime_ToTimestamp(&record.OpenedTime, &pLayer->m_dw14);
    if (pData)
        pData->ClearAllDirty();
    // The binary passes the character as the player (the callers give players).
    pJob->Init(0, static_cast<CGObjPC*>(pChar));
    // GameDBJob_Post gives a job it cannot post back to its pool itself (the original returns
    // it a second time).
    if (GameDBJob_Post(pJob, 1))
        return 1;
    return 0;
}

// CWicket::vf10: the list gets the JIDs of the wicket's kind (m_Param.m_b4); returns the size
// of the list. Kind 3 only looks the guild up; kind 8 tells the siege fortress manager; kind 9
// spawns the structure of the item (m_Param.m_dw8) in front of the player (m_Param.m_dw0) and
// puts it into the layer's objects of the world.
DWORD CWicket::CollectMembers()
{
    switch (m_Param.m_b4)
    {
    case 1:
        if (m_Param.m_dw0)
            BSAssertFail();
        if (m_Key.wLayerID != 1)
            BSAssertFail();
        return (DWORD)m_listJID.size();
    case 2:
        m_listJID.push_back(m_Param.m_dw0);
        return (DWORD)m_listJID.size();
    case 3:
        // The guild is looked up and not used.
        GetSingleton_CGuildManager()->FindGuild(m_Param.m_dw8);
        return (DWORD)m_listJID.size();
    case 4:
    {
        // An unknown party adds nobody (the original reads through NULL).
        CParty* pParty = GetSingleton_CPartyManager()->FindParty(m_Param.m_dw8);
        if (!pParty)
            return (DWORD)m_listJID.size();
        for (PartyMemberList::iterator it = pParty->m_listMember.begin();
             it != pParty->m_listMember.end(); ++it)
        {
            m_listJID.push_back((*it)->m_Info.m_dwID);
        }
        return (DWORD)m_listJID.size();
    }
    case 5:
    case 7:
        return (DWORD)m_listJID.size();
    case 6:
        for (std::vector<DWORD>::iterator it = m_Param.m_vecParam.begin();
             it != m_Param.m_vecParam.end(); ++it)
        {
            m_listJID.push_back(*it);
        }
        return (DWORD)m_listJID.size();
    case 8:
        GetSingleton_CSiegeFortressMgr()->OnDungeonCreated(m_Param.m_dw8, (const DWORD*)&m_Key);
        return (DWORD)m_listJID.size();
    case 9:
        return SpawnItemStruct() ? (DWORD)m_listJID.size() : 0;
    default:
        BSAssertFail();
        return (DWORD)m_listJID.size();
    }
}

// CWicket::vf10 case 9 (inline in the binary): the reference item (m_Param.m_dw8) of TypeID
// 3-3-12-7 names the structure (Params[7].Desc) and gives its two bytes (Params[5] the
// condition kind of the gate, Params[6] the structure's first value). The gate is 50 units in
// front of the player (fitted by the navigation, else the player's place); its one point
// (kind 2) is a random start position of the wicket's world.
BOOL CWicket::SpawnItemStruct()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_Param.m_dw0);
    if (!pPC)
        return FALSE;
    const RefObjItem* pItem = (const RefObjItem*)(const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(m_Param.m_dw8);
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(m_Key.wWorldID);
    if (!pItem || !pWorld || !pWorld->GetLayer(m_Key.wLayerID) ||
        !InstanceItem_IsTypeID(pItem->TypeID, 3, 12, 7))
    {
        BSAssertFail();
        return FALSE;
    }
    BYTE byCondKind = (BYTE)pItem->Params[5].Param;
    BYTE byValue = (BYTE)pItem->Params[6].Param;
    GAME_GATE gate;
    GAME_POINT point;
    point.InitTarget();
    gate.info.x.nKind = byCondKind;
    if (!gate.info.x.SetValueFrom(pPC))
    {
        BSAssertFail();
        return FALSE;
    }
    GOBJ_POSITION pos;
    gate.point.dw00 = *(DWORD*)pPC->GetWorldID(&pos);
    GOBJ_PLACE& place = pPC->GetPlace();
    GOBJ_PLACE target = place;
    const Vector3& vDir = pPC->m_vDir;
    float fX = vDir.x * 50.0f;
    float fY = vDir.y * 50.0f;
    float fZ = 50.0f * vDir.z;
    target.pos.x = fX + target.pos.x;
    target.pos.y = target.pos.y + fY;
    target.pos.z = target.pos.z + fZ;
    if (g_pRegionManager->ResolveMove(0, 1, &place, &target, NULL, NULL))
        target = place;
    // The gate's point holds the place from +4 on (cell, mesh object, region, position).
    gate.point.dw04 = target.dw00;
    gate.point.dw08 = target.dw04;
    gate.point.wRegionID = target.wRegionID;
    gate.point.w0E = target.w0A;
    gate.point.x = target.pos.x;
    gate.point.y = target.pos.y;
    gate.point.z = target.pos.z;

    std::vector<RefInstanceWorldStartPosData*> vecStart(pWorld->m_vecStartPos);
    if (vecStart.empty())
    {
        BSAssertFail();
        return FALSE;
    }
    // Unsigned rand() % count here (EnterInstance takes abs first).
    size_t nIndex = (size_t)rand() % vecStart.size();
    point.dw08 = *(DWORD*)&m_Key;
    point.wRegionID = (WORD)vecStart.at(nIndex)->RegionID;
    point.x = (float)vecStart.at(nIndex)->PosX;
    point.y = (float)vecStart.at(nIndex)->PosY;
    point.z = (float)vecStart.at(nIndex)->PosZ;
    point.dw00 = 2;
    gate.info.vecPoint.push_back(point);
    GetSingleton_CGameWorldMgr();
    CGObjChar* pStruct = CGameWorldMgr::SpawnGateStruct(pItem->Params[7].Desc.c_str(), &gate,
                                                         byValue, (DWORD)pItem->ID, pPC);
    if (!pStruct)
    {
        BSAssertFail();
        return FALSE;
    }
    static_cast<CDataDrivenGameWorld*>(pWorld)->AddLayerObject(m_Key.wLayerID, pStruct);
    return TRUE;
}

// CWicket::vf11: the players of the list are looked up in CGame's JID map (the game asserted
// for each); an iterator past the end throws (STL_list_Xran_50).
void CWicket::EnterMembers()
{
    switch (m_Param.m_b12)
    {
    case 1:
    case 4:
    {
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(m_Key.wWorldID);
        if (!pWorld)
            BSAssertFail();
        if (!pWorld->GetLayer(m_Key.wLayerID))
            BSAssertFail();
        BYTE bFirstState = m_Param.m_b12 == 1;
        for (std::list<DWORD>::iterator it = m_listJID.begin(); it != m_listJID.end(); ++it)
        {
            CGObjPC* pPC = CGame::FindPCByJID(*it);
            if (pPC)
                EnterInstance(pPC, bFirstState);
        }
        return;
    }
    case 2:
    case 3:
    {
        CGObjPC* pTarget = CGame::FindPCByJID(m_Param.m_dw0);
        if (!pTarget)
            return;
        EnterInstance(pTarget, 1);
        for (std::list<DWORD>::iterator it = m_listJID.begin(); it != m_listJID.end(); ++it)
        {
            CGObjPC* pPC = CGame::FindPCByJID(*it);
            if (pPC && pPC != pTarget)
            {
                trs_wait_response::Post(7, (DWORD_PTR)&m_Param, pPC, pTarget->m_dwGameID,
                                     *(DWORD*)&m_Key, 0, 0, 0);
            }
        }
        return;
    }
    case 5:
        return;
    default:
        BSAssertFail();
        return;
    }
}

// CWicket::vf12 (the vector's clear is sub_44B4E0)
void CWicket::Clear()
{
    m_listJID.clear();
    *(DWORD*)&m_Key = 0;
    m_dw0C = 0;
    m_Param.m_dw0 = 0;
    m_Param.m_dw8 = 0;
    m_Param.m_b12 = 0;
    m_Param.m_b13 = 0;
    m_Param.m_dwDuration = 0;
    m_Param.m_dwEmptyRemainTime = 0;
    m_Param.m_b24 = 0;
    m_Param.m_b4 = 1;
    m_Param.m_vecParam.clear();
}

// CWicket::vf07 (chunk 94). The JID is looked up with a checked list iterator (a broken list
// throws, STL_list_Xinvarg_20). The job of kind 1 gets the object as its player (the callers
// give players).
BYTE CWicket::InsertInstanceWorld(CGObj* pObj, DWORD dwKeyID)
{
    if (!pObj || !dwKeyID)
        return 0;
    if (!GetSingleton_CGameWorldMgr()->CanReturnTo(m_Key.wWorldID) || m_Key.wLayerID != 1)
    {
        if (m_dw0C != dwKeyID)
        {
            LogPrintf(0x2000000, "Trying to insert instance world with invalid key id!! CharID[%d]",
                      (DWORD)pObj->GetID64());
            return 0;
        }
        DWORD dwJID = pObj->GetJID();
        if (std::find(m_listJID.begin(), m_listJID.end(), dwJID) == m_listJID.end())
            return 0;
    }
    AQ_GameWorld* pJob = AQ_GameWorld::Alloc();
    CCharInstanceGameWorldData& record = pJob->m_Record;
    // Slot 224 (GetID64): its low DWORD is the CharID.
    record.SetColumn(&CharInstanceGameWorldData::CharID, (int)pObj->GetID64());
    record.SetColumn(&CharInstanceGameWorldData::WorldID, (int)m_Key.wWorldID);
    record.SetColumn(&CharInstanceGameWorldData::LayerID, (int)m_Key.wLayerID);   // sub_44A220
    pJob->Init(1, static_cast<CGObjPC*>(pObj));
    // As in EnterInstance: a job that is not posted is back in its pool already.
    if (GameDBJob_Post(pJob, 1))
        return 1;
    return 0;
}

// CWicket::vf08 (chunk 94)
void CWicket::DeleteInstanceWorld(CGObj* pObj)
{
    if (!pObj)
        return;
    if (GetSingleton_CGameWorldMgr()->CanReturnTo(m_Key.wWorldID) == 1 && m_Key.wLayerID == 1)
        return;
    if (m_Param.m_b13 != 1)
        return;
    if (!pObj->m_WorldContext.RemoveInstanceData(&m_Key.wWorldID))
        return;
    char szQuery[0xC00];
    // BUG(GS-3070): the WorldID of the statement is the whole world key DWORD (world | layer <<
    // 16), so for a layer other than 0 the row of the world is not deleted.
    DWORD dwKey = *(const DWORD*)&m_Key;
    if (FAILED(StringCchPrintfA(szQuery, 0xC00,
                                "delete _CharInstanceWorldData where CharID = %d and WorldID = %d",
                                (DWORD)pObj->GetID64(), dwKey)))
    {
        BSAssertFail();
        return;
    }
    AQ_BrutalQuery::Post(szQuery);
}

// ---------------------------------------------------------------------------------------------
// CBoxOffice (chunk 62)

// CBoxOffice::vf02
void CBoxOffice::Reset()
{
    Clear();
}

// CBoxOffice::vf03
void CBoxOffice::Clear()
{
    for (WicketMap::iterator it = m_mapWicket.begin(); it != m_mapWicket.end(); ++it)
    {
        CWicket* pWicket = it->second;
        pWicket->Reset();
        PoolObject_FreePtr(pWicket);
    }
    m_mapWicket.clear();
}

// CBoxOffice::vf04
BYTE CBoxOffice::CreateWicket(const DWORD* pdwKey, DWORD dwArg,
                              const sGameWorldCreateParam* pParam)
{
    if (m_mapWicket.find(*pdwKey) != m_mapWicket.end())
    {
        BSAssertFail();
        return 0;
    }
    CWicket* pWicket = PoolObject_Alloc<CWicket>();
    pWicket->Init(pdwKey, dwArg, pParam);
    m_mapWicket.insert(WicketMap::value_type(*pdwKey, pWicket));
    return 1;
}

// CBoxOffice::vf05
void CBoxOffice::DeleteWicket(const DWORD* pdwKey)
{
    CWicket* pWicket = FindWicket(pdwKey, 1);
    if (!pWicket)
    {
        BSAssertFail();
        return;
    }
    pWicket->Reset();
    PoolObject_FreePtr(pWicket);
}

// CBoxOffice::vf06
CWicket* CBoxOffice::FindWicket(const DWORD* pdwKey, BYTE bErase)
{
    WicketMap::iterator it = m_mapWicket.find(*pdwKey);
    if (it == m_mapWicket.end())
    {
        BSAssertFail();
        return NULL;
    }
    CWicket* pWicket = it->second;
    if (bErase == 1)
        m_mapWicket.erase(it);
    return pWicket;
}

// CBoxOffice::vf07
BYTE CBoxOffice::EnterWicket(CGObj* pObj, const DWORD* pdwKey, int nArg)
{
    // The position is written into the stack slot of the first argument.
    GOBJ_POSITION pos;
    const GOBJ_POSITION* pPos = pObj->GetWorldID(&pos);
    if (!FindWicket((const DWORD*)pPos, 0))
        return 0;
    CWicket* pWicket = FindWicket(pdwKey, 0);
    if (!pWicket)
        return 0;
    return pWicket->InsertInstanceWorld(pObj, (DWORD)nArg);
}

// CBoxOffice::vf08
void CBoxOffice::OnTicketCreated(DWORD dwJID, const CCharInstanceGameWorldData* pTicket)
{
    WORD wLayerID = (WORD)pTicket->LayerID;
    WORD wWorldID = (WORD)pTicket->WorldID;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwKey = MAKELONG(wWorldID, wLayerID);
    CWicket* pWicket = FindWicket(&dwKey, 0);
    if (pWicket)
        pWicket->OnTicketCreated(dwJID, pTicket);
    else
        BSAssertFail();
}

// CBoxOffice::vf09
int CBoxOffice::Slot09(DWORD dwArg, DWORD dwWorldKey)
{
    CWicket* pWicket = FindWicket(&dwWorldKey, 0);
    if (pWicket)
        return pWicket->MoveToInstance(dwArg);
    return BSAssertFail();
}

// CBoxOffice::vf10
void CBoxOffice::OnAnswer(DWORD dwObjID, DWORD dwWorldKey, BYTE byAnswer)
{
    CWicket* pWicket = FindWicket(&dwWorldKey, 0);
    if (pWicket)
        pWicket->OnAnswer(dwObjID, byAnswer);
    else
        BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// The pool of the wickets (LINKGAP pass; no init function, 500 per block, the name from its
// SetName instance 0x603C10).
CChunkAllocatorST<CWicket> CWicket::s_Pool(NULL, 0, 500,
    "CWicket");                                                     // 0xD153E0, initializer 0x6036D0
