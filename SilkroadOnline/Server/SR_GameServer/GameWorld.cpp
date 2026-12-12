#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"

#include <stdio.h>
#include <stdlib.h>
#include "BSLib/StdextHash.h"
#include <map>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"   // InstanceRecord_IsCOSTypeID4_3or4
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GameExtern.h"          // g_wGameServerIndex
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CMap
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/WorldMap.h"             // CWorldMap::m_wServerIndex
#include "SR_GameServer/GameWorldExtern.h"     // g_pRegionManager, CGObj::GetPlace
#include "SR_GameServer/GItem.h"               // CMap::FitPlace
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/GObjPC.h"             // m_WorldContext
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/BoxOffice.h"
#include "SR_GameServer/GObjExtern.h"          // CReferenceData::GetLevelData
#include "BSLib/DB/Database.h"                   // CDBTable::FreeRecord
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/RefDataMisc.h"            // RefTID_Is_1_2_4 / 1_2_5
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"                // GetSingleton_CShardDB
#include "SR_GameServer/AgentMsg.h"
#include "SR_GameServer/AINest.h"                // AI::NestSpawnKind_GetFactor
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/GameTime.h"              // CharData
#include "SR_GameServer/GameTriggerAction.h"     // CGameTriggerVariable
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/MainProcess.h"           // CMainProcess::SendToShardManager
#include "SR_GameServer/BattleArena.h"           // BattleArena_HasGameWorld
#include "SR_GameServer/BattleArenaInfoFlag.h"   // CBattleArenaManager::OnMemberEvent
#include "SR_GameServer/TriggeredActor.h"        // CFlagWorldManager
#include "SR_GameServer/Transaction.h"           // GetSingleton_CLogBuilder
#include "SR_GameServer/GObjChar.h"              // CGObjChar::StopMove
#include "SR_GameServer/WorldContextController.h"

// sub_5ECFB0
BOOL CGameWorld::IsOnThisServer() const
{
    return m_pWorldMap && m_pWorldMap->m_wServerIndex == g_wGameServerIndex;
}

// sub_5ECCE0
void CGameWorld::GiveExpToGuildMembers(WORD wLayerID, DWORD dwGuildID, __int64 nMultiplier)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return;
    }
    pLayer->GiveExpToMembers(FALSE, dwGuildID, nMultiplier);
}

// sub_5ECE20
void CGameWorld::GiveExpToAllianceMembers(WORD wLayerID, DWORD dwAllianceID,
                                          __int64 nMultiplier)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return;
    }
    pLayer->GiveExpToMembers(TRUE, dwAllianceID, nMultiplier);
}

// ---------------------------------------------------------------------------------------------
// CGameWorld slots (chunk 49)

namespace
{

// 0xD01318: the agent message of the world sends (slots 24, 25, 33 .. 35).
CAgentMsg s_WorldAgentMsg;

enum GAMEWORLD_SEND_FILTER
{
    SEND_ALL        = 0,
    SEND_ALLIANCE   = 1,    // CGObjPC::GetAllianceID
    SEND_GUILD      = 2,    // CGObjPC::GetGuildID
};

// The players of the layer (the filter's ID matching) go to s_WorldAgentMsg; the count. A
// player without a client context is logged with pszLog.
int GameWorld_AddLayerClients(CGameWorldLayer* pLayer, int nFilter, DWORD dwID,
                              const char* pszLog)
{
    int nCount = 0;
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj || !pObj->IsPC())
            continue;
        CGObjPC* pPC = static_cast<CGObjPC*>(pObj);
        if (nFilter == SEND_ALLIANCE && pPC->GetAllianceID() != dwID)
            continue;
        if (nFilter == SEND_GUILD && pPC->GetGuildID() != dwID)
            continue;
        if (pPC->GetClientContext())
        {
            s_WorldAgentMsg.AddTargetClient(pPC->GetClientContext());
            ++nCount;
        }
        else
        {
            LogPrintf(0x2000001, pszLog);
        }
    }
    return nCount;
}

} // namespace

// sub_5EB360: the controller +0x38 is not set here (CGameWorldMgr::Initialize sets it through
// slot 22 right after the world is made).
CGameWorld::CGameWorld()
    : m_pRef(NULL), m_pWorldMap(NULL), m_dw3C(0)
{
    CGameTriggerVariable::ClearMap(&m_mapVariable);                     // sub_5EB1B0
}

// CGameWorld::dtor (0x5EB410): slot 4's body called directly, then the members.
CGameWorld::~CGameWorld()
{
    CGameWorld::Release();
}

// CGameWorld::vf14 (0x5EC010). The slot vector is indexed checked (no WorldMaxCount test); the
// user limit counts the objects of the layer; event 0x20101 of the layer's triggers gets
// {world / layer, JID}.
BYTE CGameWorld::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return 8;
    }
    if (pObj->IsPC() != 1)
        return 1;
    if (!wLayerID)
        BSAssertFail();
    WORD wMaxUser = (WORD)m_pRef->WorldMaxUserCount;
    GObjUserMap* pUsers = pLayer->GetUsers();
    if (wMaxUser && (DWORD)wMaxUser <= (DWORD)pUsers->size()
        && static_cast<CGObjChar*>(pObj)->IsGM() != 1)
    {
        return 14;
    }
    if (pUsers->find(pObj->GetJID()) != pUsers->end())                  // STL_tree_LowerBound_3
    {
        BSAssertFail();
        return 10;
    }
    pUsers->insert(GObjUserMap::value_type(pObj->GetJID(), pObj));      // sub_534D20
    DWORD dwType = 0x20101;
    if ((DWORD)m_pRef->ID >= 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG((WORD)m_pRef->ID, wLayerID);
    CGameEventArg arg;
    DWORD dwJID = pObj->GetJID();
    arg.WriteDWORD(dwWorldLayer);
    arg.WriteDWORD(dwJID);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorldMgr::FireTriggerEvent(dwWorldLayer, &dwType, &arg);
    return 1;
}

// sub_5EC530 (world in esi; CGameWorldMgr::CreateInstanceWorld): 1 when the world may be
// returned to (CGameWorldMgr::CanReturnTo) or a layer slot from 1 on is empty; 0 without the
// reference (asserted) or a free slot.
BOOL CGameWorld::HasFreeLayerSlot()
{
    if (!m_pRef)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!g_pGameWorldMgr)
        BSAssertFail();
    if (g_pGameWorldMgr->CanReturnTo((WORD)m_pRef->ID) == 1)
        return TRUE;
    for (DWORD i = 1; !m_vecLayer.empty() && i < (DWORD)m_vecLayer.size(); ++i)
    {
        if (!m_vecLayer.at(i))
            return TRUE;
    }
    return FALSE;
}

// CGameWorld::vf01. Slots 2 and 3 are called through the vtable.
int CGameWorld::Init(const RefGameWorld* pRef)
{
    m_pRef = pRef;
    InitLayers();
    CollectStartPositions();
    return CGameTriggerVariable::LoadVariables(pRef->ID, &m_mapVariable, "Gameworld");
}

// CGameWorld::vf02 (the slot vector is checked before the layer is taken from the pool).
CGameWorldLayer* CGameWorld::InitLayers()
{
    m_vecLayer.resize((WORD)m_pRef->WorldMaxCount + 1);                    // sub_5ED370
    CGameWorldLayer*& rLayer0 = m_vecLayer.at(0);
    rLayer0 = PoolObject_Alloc<CGameWorldLayer>();                          // sub_5F2640
    return rLayer0;
}

// CGameWorld::vf03
void CGameWorld::CollectStartPositions()
{
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    CReferenceData::RefInstanceWorldStartPosVector& vecPos =
        pRefData->m_vecInstanceWorldStartPos;
    for (CReferenceData::RefInstanceWorldStartPosVector::iterator it = vecPos.begin();
         it != vecPos.end(); ++it)
    {
        if ((*it)->WorldID == m_pRef->ID)
            m_vecStartPos.push_back(*it);                                   // sub_5ED100
    }
}

// CGameWorld::vf04. Slot 0 is freed through its slot pointer (the slot becomes NULL); the
// other layers through a copy (their slots keep the pointer until the vector is emptied).
void CGameWorld::Release()
{
    if (m_pRef)
    {
        PoolObject_FreePtr(m_vecLayer.at(0));                               // sub_5F2650
        WORD wCount = (WORD)m_vecLayer.size();
        for (int i = 1; i < (int)wCount; ++i)
        {
            CGameWorldLayer* pLayer = m_vecLayer.at(i);
            PoolObject_FreePtr(pLayer);
        }
        m_vecLayer.erase(m_vecLayer.begin(), m_vecLayer.end());             // sub_5ED430
    }
    for (LayerList::iterator it = m_listLayer.begin(); it != m_listLayer.end(); ++it)
    {
        CGameWorldLayer* pLayer = *it;
        PoolObject_FreePtr(pLayer);
    }
    m_listLayer.clear();
    if (m_pController)
    {
        delete (CWorldContextController*)m_pController;
        m_pController = NULL;
    }
    m_pWorldMap = NULL;
    m_pRef = NULL;
}

// CGameWorld::vf05. The count is taken once.
void CGameWorld::ResetLayers()
{
    WORD wCount = (WORD)m_vecLayer.size();
    for (int i = 1; i < (int)wCount; ++i)
    {
        CGameWorldLayer* pLayer = m_vecLayer.at(i);
        if (!pLayer)
            continue;
        pLayer->ResetForPool();
        m_listLayer.push_back(pLayer);                                      // sub_5EDB40
        m_vecLayer.at(i) = NULL;
    }
}

// CGameWorld::vf06. The spawn kind is narrowed by the level of the reference (below 40 only
// some kinds stay; up to level 10 kind 4 becomes 1).
void* CGameWorld::SpawnObject(DWORD dwWorldRegion, INT_PTR nOwner, const BYTE* pRefObj,
                              INT_PTR nArg6,
                              INT_PTR nAI, GOBJ_PLACE* pPlace, float fAngle, DWORD dwFlags,
                              INT_PTR nArg11, float f3)
{
    const RefObjChar* pRef = (const RefObjChar*)pRefObj;
    CGObj* pOwner = (CGObj*)nOwner;
    const int* pNestKey = (const int*)nArg6;
    RefTacticsRow* pTacticsRef = (RefTacticsRow*)nAI;
    CharData* pData = (CharData*)nArg11;
    if (!pPlace->dw00 || !pRef)
    {
        BSAssertFail();
        return NULL;
    }
    BYTE byKind = (BYTE)dwFlags;
    BYTE byLevel = pRef->Lvl;
    if (byLevel <= 10 && (byKind & 0x0F) == 4)
        byKind = (BYTE)((byKind & 0xF1) | 1);
    // The cases fall through like the binary's jump table.
    switch (byLevel / 10)
    {
    case 0:
        byKind &= 0x0F;
        // fall through
    case 1:
        if (byKind & 0x0F)
            byKind &= 0x0F;
        // fall through
    case 2:
        if ((byKind & 0x0F) && (byKind & 0x0F) != 1)
            byKind &= 0x0F;
        // fall through
    case 3:
        if ((byKind & 0x0F) && (byKind & 0x0F) != 1 && (byKind & 0x0F) != 4
            && (byKind & 0x0F) != 6)
        {
            byKind &= 0x0F;
        }
        break;
    default:
        break;
    }
    if (!pTacticsRef)
    {
        pTacticsRef = (RefTacticsRow*)GetSingleton_CGameAI()->FindForRef(pRef, byKind & 0x0F);
        if (!pTacticsRef)
        {
            LogPrintf(0x1000000, "::SpwanNPCAt() can't find tactics!! [CodeName: %s]",
                      pRef->CodeName128.c_str());
            return NULL;
        }
    }

    AI::CNest* pNest = NULL;
    CharData localData;
    int bLocalData = 0;
    CDBTable* pTable = NULL;
    CGObjChar* pObj;
    if (RefTID_Is_1_2_5(pRef->TypeID))
    {
        pObj = CreateSpawnObject(dwWorldRegion, pRef, &pData, &localData, &pTable, &bLocalData);
    }
    else if (RefTID_Is_1_2_4(pRef->TypeID))
    {
        pObj = CreateSpawnObject2(dwWorldRegion, pRef, &pData, &localData, &pTable,
                                  &bLocalData);
    }
    else
    {
        CDBTable* pConn = GetSingleton_CShardDB()->GetTable(7);
        if (!pData)
        {
            WORD wTypeID = pRef->TypeID;
            float fFactor = 1.0f;
            if (TypeID_Is1_2_1(&wTypeID) == 1)
                fFactor = (float)AI::NestSpawnKind_GetFactor(&byKind);
            CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(((CDBTable*)pConn)->CreateRecord());
            localData.m_pRecord = pCOS;
            pCOS->InitData();
            pCOS->SetColumn(&InstanceCOSData::RefCharID, pRef->ID);
            // The HP / MP are read as unsigned and truncated through a 64-bit integer.
            pCOS->SetColumn(&InstanceCOSData::HP,
                            (int)(__int64)((double)(DWORD)pRef->MaxHP * fFactor));
            pCOS->SetColumn(&InstanceCOSData::MP,
                            (int)(__int64)((double)(DWORD)pRef->MaxMP * fFactor));
            pData = &localData;
            bLocalData = 1;
        }
        if (pOwner)
            pData->m_dw4C = pOwner->m_dwGameID;
        WORD wTypeID = pRef->TypeID;
        if (TypeID_Is1_2_1(&wTypeID))
            pData->m_dwSummonerGameID = byKind;
        pObj = CGObjFactory::CreateNPC(dwWorldRegion, pData->m_pRecord, NULL, pData, 1);
    }

    AI::CTactics* pTactics = NULL;
    BOOL bOK = FALSE;
    if (pObj)
    {
        pData = NULL;
        bOK = TRUE;
        if (pNestKey)
        {
            pNest = GetSingleton_CGameAI()->FindNest((WORD)dwWorldRegion, pNestKey[1],
                                                     pNestKey[0]);
            if (!pNest)
            {
                BSAssertFail();
                bOK = FALSE;
            }
        }
        if (bOK)
        {
            if (pObj->IsMonster() == 1 && pNestKey)
                static_cast<CGObjMob*>(pObj)->m_dw1D20 = pNestKey[1];
            GOBJ_PLACE place = *pPlace;                                     // sub_4115D0
            GOBJ_PLACE place2 = *pPlace;
            bOK = pObj->EnterWorld(dwWorldRegion, place2, place, fAngle, 1)
                  && (pTactics = GetSingleton_CGameAI()->AllocTactics()) != NULL;
        }
        if (bOK)
        {
            if (!pTactics->Init(pObj, pTacticsRef, pNest, pPlace, f3)
                || !pObj->SetCmdSource(pTactics))
            {
                pTactics->Destroy();
                bOK = FALSE;
            }
        }
        if (bOK)
        {
            pObj->OnTownGuardCreated();
            if (!pObj->m_pCmdSource)
                BSAssertFail();
            localData.Clear();
            return pObj;
        }
    }

    // The failure paths.
    if (bLocalData == 1)
    {
        if (!pObj)
        {
            localData.Release();
            return NULL;
        }
        if (!pObj->m_pRecord)
        {
            // The local record goes back to the COS table (7) that made it and the test skips the
            // cleared pData (the original frees it through the NULL pTable of the COS path and
            // reads address 4).
            if (pData && pData->m_pRecord)
            {
                pTable->FreeRecord(pData->m_pRecord);
                pData->m_pRecord = NULL;
            }
            else if (localData.m_pRecord)
            {
                GetSingleton_CShardDB()->GetTable(7)->FreeRecord(localData.m_pRecord); // sub_972210
                localData.m_pRecord = NULL;
            }
            if ((pData && pData->m_pRecord) || localData.m_pRecord)
                BSAssertFail();
        }
        else
        {
            if (pData)
                pData->m_pRecord = NULL;
            localData.m_pRecord = NULL;
        }
    }
    else
    {
        if (!pObj)
            return NULL;
        pObj->m_pRecord = NULL;
    }
    GetSingleton_CGame()->RemoveObject(pObj);
    return NULL;
}

// CGameWorld::vf07 (retn 0x18; this is not used).
CGObjChar* CGameWorld::CreateSpawnObject(DWORD dwWorldRegion, const RefObjCommon* pRef,
                                         CharData** ppData, CharData* pLocalData,
                                         CDBTable** ppTable, int* pbLocalData)
{
    if (*ppData)
        return CGObjFactory::CreateNPC(dwWorldRegion, (*ppData)->m_pRecord, NULL, *ppData, 1);
    BSAssertFail();
    return NULL;
}

// Slot 8: the same body (0x5EBF30).
CGObjChar* CGameWorld::CreateSpawnObject2(DWORD dwWorldRegion, const RefObjCommon* pRef,
                                          CharData** ppData, CharData* pLocalData,
                                          CDBTable** ppTable, int* pbLocalData)
{
    return CGameWorld::CreateSpawnObject(dwWorldRegion, pRef, ppData, pLocalData, ppTable,
                                         pbLocalData);
}

// CGameWorld::vf09
void CGameWorld::SetWorldMap(CWorldMap* pMap)
{
    m_pWorldMap = pMap;
}

// CGameWorld::vf10. Another kind is asserted; eax is then the assert's leftover (0 here).
INT_PTR CGameWorld::Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2)
{
    if (!wKind)
        return Slot11(pwWorldID, dwArg1, dwArg2);
    if (wKind == 1)
        return Slot12(pwWorldID, dwArg1, dwArg2);
    BSAssertFail();
    return 0;
}

// CGameWorld::vf13
CGameWorldLayer* CGameWorld::CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult)
{
    *pbyResult = 1;
    if (!wLayerID)
    {
        BSAssertFail();
        *pbyResult = 8;
        return NULL;
    }
    if (!m_listLayer.size())
    {
        if ((WORD)m_pRef->WorldMaxCount)
        {
            for (DWORD i = 1; i < m_vecLayer.size(); ++i)
            {
                if (!m_vecLayer[i])
                {
                    m_listLayer.push_back(PoolObject_Alloc<CGameWorldLayer>());
                    break;
                }
            }
            if (!m_listLayer.size())
            {
                *pbyResult = 7;
                return NULL;
            }
        }
        else
        {
            CGameWorldLayer* pNew = PoolObject_Alloc<CGameWorldLayer>();
            m_listLayer.push_back(pNew);                                    // sub_5ED1F0
        }
    }
    CGameWorldLayer* pLayer = m_listLayer.front();
    m_listLayer.erase(m_listLayer.begin());                                 // sub_5ED490
    if (m_vecLayer.at(wLayerID) || pLayer->GetUsers()->size())
        BSAssertFail();
    pLayer->Init(m_pRef->ID, dwInstanceID, wLayerID, pdw14, pParam);
    m_vecLayer.at(wLayerID) = pLayer;
    return pLayer;
}

// CGameWorld::vf15 (the find: STL_tree_LowerBound_3 with the key test).
BYTE CGameWorld::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return 2;
    }
    if (pPC->IsPC() == 1)
    {
        GObjUserMap* pUsers = pLayer->GetUsers();
        GObjUserMap::iterator it = pUsers->find(pPC->GetJID());
        if (it == pUsers->end())
        {
            BSAssertFail();
            return 11;
        }
        pUsers->erase(it);                                                  // sub_534E00
        if (pLayer->m_dw6C == 1 && !pUsers->size())
        {
            CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
            pMsg->SetOpcode(0x7C14);
            BYTE byKind = 3;
            DWORD dwWorldID = (WORD)pLayer->m_dwWorldID;
            DWORD dwLayerID = pLayer->m_wLayerID;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&dwWorldID, 2);
            pMsg->WriteBytes(&dwLayerID, 2);
            CMainProcess::SendToShardManager(pMsg);
        }
    }
    return 1;
}

// CGameWorld::vf16
void CGameWorld::Update()
{
    DWORD dwCount = (DWORD)m_vecLayer.size();
    for (DWORD i = 0; i < dwCount; ++i)
    {
        CGameWorldLayer* pLayer = m_vecLayer.at(i);
        if (pLayer)
            pLayer->Slot06();
    }
}

// CGameWorld::vf17
BYTE CGameWorld::CloseLayer(WORD wLayerID)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return 0;
    }
    m_vecLayer.at(wLayerID) = NULL;
    pLayer->m_dw14 = 0;
    if (pLayer->GetUsers()->size())
    {
        BSAssertFail();
        pLayer->GetUsers()->clear();
    }
    m_listLayer.push_back(pLayer);
    int nWorldID = (WORD)m_pRef->ID;
    if (nWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(nWorldID, wLayerID);
    GetSingleton_CGame()->ExpelObjectsOfWorld(&dwWorldLayer);
    return 1;
}

// CGameWorld::vf20
DWORD CGameWorld::CheckEnter(CGObjPC* pPC, WORD wLayerID)
{
    if (!pPC || !m_pRef)
    {
        BSAssertFail();
        return 2;
    }
    if (!(WORD)m_pRef->WorldMaxUserCount || !wLayerID)
        return 1;
    CGameWorldLayer* pLayer = GetLayer(wLayerID);
    if (!pLayer)
        return 2;
    int nGM = pPC->IsGM();
    if (nGM == 1)
        return (WORD)nGM;
    return pLayer->GetUsers()->size() < (WORD)m_pRef->WorldMaxUserCount ? 1 : 14;
}

// CGameWorld::vf22
void* CGameWorld::SetWorldContextController(void* pController)
{
    m_pController = pController;
    return pController;
}

// CGameWorld::vf24
void CGameWorld::SendToAll(CMsg* pMsg)
{
    s_WorldAgentMsg.Reset();
    int nCount = 0;
    for (LayerVector::iterator it = m_vecLayer.begin(); it != m_vecLayer.end(); ++it)
    {
        if (*it)
        {
            nCount += GameWorld_AddLayerClients(*it, SEND_ALL, 0,
                "CGameWorld::SendMsgToAllGameWorldUser() - Cant get client context from PC!!!");
        }
    }
    if (nCount > 0)
        s_WorldAgentMsg.Send(pMsg);
}

// CGameWorld::vf25. The message is released on every path (the binary leaks it without the
// layer).
int CGameWorld::SendToInstance(WORD wLayerID, CMsg* pMsg)
{
    s_WorldAgentMsg.Reset();
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return 2;
    }
    int nCount = GameWorld_AddLayerClients(pLayer, SEND_ALL, 0,
        "CGameWorld::SendMsgToGameWorldUser() - Cant get client context from PC!!!");
    if (nCount > 0)
        s_WorldAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
    return 1;
}

// CGameWorld::vf26
WORD CGameWorld::CreateEntry(CGObjPC* pPC, DWORD* pdwInstance)
{
    return 1;
}

// CGameWorld::vf27: only the low WORD of *pdwInstance is written.
BYTE CGameWorld::GetEntryKind(CGObjPC* pPC, DWORD* pdwInstance)
{
    *(WORD*)pdwInstance = 1;
    return 1;
}

// CGameWorld::vf28 (fld 6.0)
float CGameWorld::GetEntryUntouchableTime()
{
    return 6.0f;
}

// CGameWorld::vf29
DWORD CGameWorld::GetSquadMax()
{
    return 6;
}

// CGameWorld::vf33
int CGameWorld::SendToLayerAlliance(WORD wLayerID, DWORD dwAllianceID, CMsg* pMsg)
{
    s_WorldAgentMsg.Reset();
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return 2;
    }
    int nCount = GameWorld_AddLayerClients(pLayer, SEND_ALLIANCE, dwAllianceID,
        "CGameWorld::SendMsgToGameWorldAllianceUser() - Cant get client context from PC!!!");
    if (nCount > 0)
        s_WorldAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
    return 1;
}

// CGameWorld::vf34 (the log text is the alliance one of slot 33).
int CGameWorld::SendToLayerGuild(WORD wLayerID, DWORD dwGuildID, CMsg* pMsg)
{
    s_WorldAgentMsg.Reset();
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return 2;
    }
    int nCount = GameWorld_AddLayerClients(pLayer, SEND_GUILD, dwGuildID,
        "CGameWorld::SendMsgToGameWorldAllianceUser() - Cant get client context from PC!!!");
    if (nCount > 0)
        s_WorldAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
    return 1;
}

// CGameWorld::vf35
void CGameWorld::SendToGuild(DWORD dwGuildID, CMsg* pMsg)
{
    s_WorldAgentMsg.Reset();
    int nCount = 0;
    for (LayerVector::iterator it = m_vecLayer.begin(); it != m_vecLayer.end(); ++it)
    {
        if (*it)
        {
            nCount += GameWorld_AddLayerClients(*it, SEND_GUILD, dwGuildID,
                "CGameWorld::SendMsgToAllGameWorldGuildUser() - Cant get client context from PC!!!");
        }
    }
    if (nCount > 0)
        s_WorldAgentMsg.Send(pMsg);
}

// CGameWorld::vf36 (retn 0x10)
BOOL CGameWorld::GetReturnPoint(CGObjPC* pPC, WORD* pwWorld, WORD* pwRegion, Vector3* pPos)
{
    return FALSE;
}

// CGameWorld::vf43
int CGameWorld::GetFortressGatePos(WORD* pwWorld, WORD* pwRegion, Vector3* pPos)
{
    BSAssertFail();
    return 0;
}

// CGameWorld::vf46
void CGameWorld::SendFortressGuildInfo(WORD wLayerID, DWORD dwGuildID)
{
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
    {
        BSAssertFail();
        return;
    }
    GObjUserMap* pUsers = pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (pObj && pObj->IsPC() && static_cast<CGObjPC*>(pObj)->GetGuildID() == dwGuildID)
            static_cast<CGObjPC*>(pObj)->SendFortressGuildInfo();
    }
}

// CGameWorld::vf51
CGameTriggerVariable* CGameWorld::FindTriggerVariable(WORD wLayerID, const std::string* pName,
                                                      const std::string* pScope,
                                                      DWORD dwTriggerID)
{
    if (TriggerScope_Equals(*pScope, "Gameworld"))
    {
        // BUG(GS-2172): the world's variable is looked up by the scope string ("Gameworld"),
        // not by the name.
        return CGameTriggerVariable::Find(&m_mapVariable, *pScope);
    }
    if (!TriggerScope_Equals(*pScope, "Layer") && !TriggerScope_Equals(*pScope, "Trigger"))
    {
        BSAssertFail();
        return NULL;
    }
    CGameWorldLayer* pLayer = m_vecLayer.at(wLayerID);
    if (!pLayer)
        return NULL;
    return pLayer->FindTriggerVariable(pName, pScope, dwTriggerID);
}

// CGameWorld::vf54: only the low WORD of *pdwInstance is written.
WORD CGameWorld::CreateRelayEntry(CGObjPC* pPC, DWORD* pdwInstance)
{
    *(WORD*)pdwInstance = 1;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The slots of CGameWorld (vftable 0xAFF5E4) that are shared stubs of the binary (folded with
// other classes' bodies): nullsub_7 0x934DA0 (ret 0xC), ReturnConst_1_4 0x677A00 (1, ret 4),
// ReturnConst_0_6 0x559C70 (0), ReturnConst_1_5 0x9856E0 (1, ret 8), Obj::GetField_0xE
// 0x8240B0 (the DWORD +0x38), sub_5ECF60 (jmp to the assert), nullsub_4 0x9BF500 (ret 4),
// sub_5ECF80 (assert, 0), ReturnConst_1_3 0x5ECFD0 (1), ReturnConst_0 0x4A66C0 (0, ret 0xC).

// Slots 11 / 12: nullsub_7. The binary leaves eax as the caller (slot 10) had it; 0 here.
int CGameWorld::Slot11(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD_PTR /*dwArg2*/)
{
    return 0;
}

int CGameWorld::Slot12(const WORD* /*pwWorldID*/, DWORD_PTR /*dwArg1*/, DWORD_PTR /*dwArg2*/)
{
    return 0;
}

// Slot 18: ReturnConst_1_4.
BOOL CGameWorld::CheckEquipItem(CGItem* /*pItem*/)
{
    return 1;
}

// Slot 19: ReturnConst_0_6.
int CGameWorld::IsSiegeDungeon()
{
    return 0;
}

// Slot 21: ReturnConst_1_5 (*pdwResult is not written).
BOOL CGameWorld::CanEnter(CGObjPC* /*pPC*/, DWORD* /*pdwResult*/)
{
    return 1;
}

// Slot 23: Obj::GetField_0xE (0x8240B0).
void* CGameWorld::GetWorldContextController()
{
    return m_pController;
}

// Slots 30 / 31 / 32: ReturnConst_0_6.
BOOL CGameWorld::Slot30()
{
    return 0;
}

int CGameWorld::Slot31()
{
    return 0;
}

int CGameWorld::Slot32()
{
    return 0;
}

// Slot 37: sub_5ECF60 (jmp to the assert; eax: its result).
int CGameWorld::Slot37()
{
    return BSAssertFail();
}

// Slot 38: nullsub_4 (ret 4).
void CGameWorld::Slot38(DWORD_PTR /*dwArg*/)
{
}

// Slots 39 / 40 / 42 / 44 / 45: sub_5ECF80 (asserted; 0).
int CGameWorld::Slot39()
{
    BSAssertFail();
    return 0;
}

int CGameWorld::Slot40()
{
    BSAssertFail();
    return 0;
}

// Slot 41: ReturnConst_1_3.
int CGameWorld::Slot41()
{
    return 1;
}

int CGameWorld::Slot42()
{
    BSAssertFail();
    return 0;
}

int CGameWorld::Slot44()
{
    BSAssertFail();
    return 0;
}

DWORD CGameWorld::Slot45()
{
    BSAssertFail();
    return 0;
}

// CGameWorld::vf47 (0x5EB300): mov al, 1 (the upper bytes of eax are left; BYTE here).
BYTE CGameWorld::CheckWorldLayer(const WORD* /*pwWorldLayer*/)
{
    return 1;
}

// Slot 48: ReturnConst_1_3; slot 49: ReturnConst_0_6.
int CGameWorld::IsCosRidingAllowed()
{
    return 1;
}

int CGameWorld::IsUserCountingOnTemple()
{
    return 0;
}

// Slot 50: ReturnConst_0 (0x4A66C0, ret 0xC).
int CGameWorld::GetEntryPoint(CGObjPC* /*pPC*/, WORD* /*pwWorldID*/, GOBJ_ENTRY_POINT* /*pPoint*/)
{
    return 0;
}

// Slots 52 / 53: ReturnConst_0_6.
int CGameWorld::IsUniqueSpawnMsgControlled()
{
    return 0;
}

int CGameWorld::IsNoSpawnOverMaxLevel()
{
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_Chins (chunk 93; the constructor 0x5EEFC0 and destructor 0x5EF040 are inline)

// sub_5EE6B0 (folded with CGameWorld_RocTop::Slot10)
INT_PTR CGameWorld_Chins::Slot10(const WORD* pwWorldID, WORD /*wKind*/, DWORD_PTR /*dwArg1*/,
                             DWORD /*dwArg2*/)
{
    if ((DWORD)*pwWorldID != (DWORD)m_pRef->ID)
        return BSAssertFail();
    return (INT_PTR)m_pRef;
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_Chins_Floor5 / CGameWorld_Chins_Floor6: slot 47 builds the trigger script of the
// floor in the actor manager of the layer (chunk 110). The binary sets every parameter with
// TriggeredActorStep::SetParam (sub_411F90) in the order the helpers below use.

// A step of the type "MobShower": the monster, the count and the place.
TriggeredActorStep* CTriggeredActor::AddMobShowerStep(const char* pszCodeName, const char* pszCount,
                                                      const char* pszRegion, const char* pszX,
                                                      const char* pszY, const char* pszZ)
{
    TriggeredActorStep* pStep = AddStep();
    pStep->SetParam("MobShower", "Type");
    pStep->SetParam(pszCodeName, "CodeName");
    pStep->SetParam(pszCount, "Count");
    pStep->SetParam(pszRegion, "Pos_RegionID");
    pStep->SetParam(pszX, "Pos_X");
    pStep->SetParam(pszY, "Pos_Y");
    pStep->SetParam(pszZ, "Pos_Z");
    return pStep;
}

// A step of the type "RuntimePortal": the target instance, the place and the target place.
TriggeredActorStep* CTriggeredActor::AddRuntimePortalStep(const char* pszTarget,
                                                          const char* pszRegion, const char* pszX,
                                                          const char* pszY, const char* pszZ,
                                                          const char* pszDestRegion,
                                                          const char* pszDestX,
                                                          const char* pszDestY,
                                                          const char* pszDestZ)
{
    TriggeredActorStep* pStep = AddStep();
    pStep->SetParam("RuntimePortal", "Type");
    pStep->SetParam(pszTarget, "CodeName");
    pStep->SetParam("1", "Count");
    pStep->SetParam(pszRegion, "Pos_RegionID");
    pStep->SetParam(pszX, "Pos_X");
    pStep->SetParam(pszY, "Pos_Y");
    pStep->SetParam(pszZ, "Pos_Z");
    pStep->SetParam(pszDestRegion, "DestPos_RegionID");
    pStep->SetParam(pszDestX, "DestPos_X");
    pStep->SetParam(pszDestY, "DestPos_Y");
    pStep->SetParam(pszDestZ, "DestPos_Z");
    return pStep;
}

// The "Initialize" command of each actor name, in order (operator new 0x38; a failed new
// queues NULL, which PushCommand asserts).
void CTriggeredActorMgr::PushInitialize(const char* const* ppszActor, int nCount)
{
    for (int i = 0; i < nCount; ++i)
        PushCommand(new TriggeredActorCommand("Initialize", ppszActor[i]));
}

// CGameWorld_Chins_Floor5::vf47 (0x5EF090): the four guardians (east, south, west, north, one
// each) trigger the flame master; the flame master opens three portals to Chins_Floor6 at the
// three spots in one of the six orders (rand() % 6). A missing layer or actor is asserted: 0
// (the actors made so far stay). Else 1.
BYTE CGameWorld_Chins_Floor5::CheckWorldLayer(const WORD* pwWorldLayer)
{
    CGameWorldLayer* pLayer = GetLayer(pwWorldLayer[1]);
    if (!pLayer)
    {
        BSAssertFail();
        return 0;
    }
    CTriggeredActorMgr* pMgr = &pLayer->m_ActorMgr;
    DWORD dwWorldLayer = *(const DWORD*)pwWorldLayer;

    static const struct
    {
        const char* pszActor;
        const char* pszCodeName;
        const char* pszX;
        const char* pszY;
        const char* pszZ;
    } s_aGuardian[4] = {
        { "Chins_Floor5_East",  "MOB_TQ_EASTGUARDIAN",  "16203",  "-75", "-396"   },
        { "Chins_Floor5_South", "MOB_TQ_SOUTHGUARDIAN", "222",    "-38", "-15928" },
        { "Chins_Floor5_West",  "MOB_TQ_WESTGUARDIAN",  "-15163", "-10", "1733"   },
        { "Chins_Floor5_North", "MOB_TQ_NORTHGUARDIAN", "267",    "-10", "15848"  },
    };
    for (int i = 0; i < 4; ++i)
    {
        CTriggeredActor* pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner",
                                                    s_aGuardian[i].pszActor);
        if (!pActor)
        {
            BSAssertFail();
            return 0;
        }
        TriggeredActorStep* pStep = pActor->AddMobShowerStep(s_aGuardian[i].pszCodeName, "1",
                                                             "-32765", s_aGuardian[i].pszX,
                                                             s_aGuardian[i].pszY,
                                                             s_aGuardian[i].pszZ);
        pStep->SetParam("Chins_Floor5_FlameMaster", "Trigger");
    }

    CTriggeredActor* pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner",
                                                "Chins_Floor5_FlameMaster");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    TriggeredActorStep* pStep = pActor->AddMobShowerStep("MOB_TQ_FLAMEMASTER", "1", "-32765",
                                                         "-1210", "-51", "-932");
    pStep->SetParam("Chins_Floor5_East", "NeededTrigger1");
    pStep->SetParam("Chins_Floor5_West", "NeededTrigger2");
    pStep->SetParam("Chins_Floor5_North", "NeededTrigger3");
    pStep->SetParam("Chins_Floor5_South", "NeededTrigger4");
    pStep->SetParam("Chins_Floor5_Portal", "Trigger");

    // The three portal spots and the six orders (a stack table in the binary; the entry
    // index is 3 * (rand() % 6)). rand() runs before the portal actor is created.
    static const int s_aSpot[3][3] = {
        { 1498, 59, 1650 }, { 1815, 68, -1334 }, { -1349, 68, 1101 },
    };
    static const int s_aOrder[6][3] = {
        { 0, 1, 2 }, { 0, 2, 1 }, { 1, 2, 0 }, { 1, 0, 2 }, { 2, 0, 1 }, { 2, 1, 0 },
    };
    // The targets of the three portals, in this order.
    static const char* const s_aDest[3][3] = {
        { "7086", "140", "73" }, { "69", "140", "-7092" }, { "-7089", "140", "-71" },
    };
    int nOrder = rand() % 6;
    char szX[12];
    char szY[12];
    char szZ[12];
    sprintf_s(szX, sizeof(szX), "%d", s_aSpot[s_aOrder[nOrder][0]][0]);
    sprintf_s(szY, sizeof(szY), "%d", s_aSpot[s_aOrder[nOrder][0]][1]);
    sprintf_s(szZ, sizeof(szZ), "%d", s_aSpot[s_aOrder[nOrder][0]][2]);
    CTriggeredActor* pPortal = pMgr->CreateActor(dwWorldLayer, "PortalSpawner",
                                                 "Chins_Floor5_Portal");
    if (!pPortal)
    {
        BSAssertFail();
        return 0;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (i)
        {
            sprintf_s(szX, sizeof(szX), "%d", s_aSpot[s_aOrder[nOrder][i]][0]);
            sprintf_s(szY, sizeof(szY), "%d", s_aSpot[s_aOrder[nOrder][i]][1]);
            sprintf_s(szZ, sizeof(szZ), "%d", s_aSpot[s_aOrder[nOrder][i]][2]);
        }
        pPortal->AddRuntimePortalStep("Chins_Floor6", "-32765", szX, szY, szZ, "-32766",
                                      s_aDest[i][0], s_aDest[i][1], s_aDest[i][2]);
    }

    static const char* const s_aStart[4] = {
        "Chins_Floor5_East", "Chins_Floor5_West", "Chins_Floor5_North", "Chins_Floor5_South",
    };
    pMgr->PushInitialize(s_aStart, 4);
    return 1;
}

// CGameWorld_Chins_Floor6::vf47 (0x5EF9B0): the black snake (east) opens portal 1, the snake
// general and his three clones (south) portal 2, fifteen groups of five (west) portal 3, the
// white snake (north) portal 5; portals 1, 2, 3 and 5 lead to the centre ("this" instance) and
// trigger portal 4 there. A missing layer or actor is asserted: 0. Else 1.
BYTE CGameWorld_Chins_Floor6::CheckWorldLayer(const WORD* pwWorldLayer)
{
    CGameWorldLayer* pLayer = GetLayer(pwWorldLayer[1]);
    if (!pLayer)
    {
        BSAssertFail();
        return 0;
    }
    CTriggeredActorMgr* pMgr = &pLayer->m_ActorMgr;
    DWORD dwWorldLayer = *(const DWORD*)pwWorldLayer;

    CTriggeredActor* pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner",
                                                "Chins_Floor6_East");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    pActor->AddMobShowerStep("MOB_TQ_BLACKSNAKE", "1", "-32766", "8207", "132", "-10")
        ->SetParam("Chins_Floor6_Portal1", "Trigger");

    pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner", "Chins_Floor6_South");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    static const char* const s_aSouth[4] = {
        "MOB_TQ_SNAKEGENERAL", "MOB_TQ_SNAKEGENERAL_CLON", "MOB_TQ_SNAKEGENERAL_CLON2",
        "MOB_TQ_SNAKEGENERAL_CLON3",
    };
    TriggeredActorStep* pStep = NULL;
    for (int i = 0; i < 4; ++i)
        pStep = pActor->AddMobShowerStep(s_aSouth[i], "1", "-32766", "-17", "132", "-8213");
    pStep->SetParam("Chins_Floor6_Portal2", "Trigger");

    pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner", "Chins_Floor6_West");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    static const char* const s_aWest[15] = {
        "MOB_TQ_TOMBBUGGHOST_CLON2", "MOB_TQ_SNAKESLAVE_CLON2", "MOB_TQ_TOMBBUGGHOST_CLON",
        "MOB_TQ_SNAKEWOMAN_CLON2",   "MOB_TQ_TOMBBUGGHOST",     "MOB_TQ_SNAKESLAVE_CLON",
        "MOB_TQ_SNAKEWOMAN_CLON",    "MOB_TQ_SNAKEDEMON_CLON2", "MOB_TQ_SNAKESLAVE",
        "MOB_TQ_SNAKEDEMON_CLON",    "MOB_TQ_SNAKEMAN_CLON2",   "MOB_TQ_SNAKEWOMAN",
        "MOB_TQ_SNAKEMAN_CLON",      "MOB_TQ_SNAKEDEMON",       "MOB_TQ_SNAKEMAN",
    };
    for (int i = 0; i < 15; ++i)
        pStep = pActor->AddMobShowerStep(s_aWest[i], "5", "-32766", "-8199", "132", "25");
    pStep->SetParam("Chins_Floor6_Portal3", "Trigger");

    pActor = pMgr->CreateActor(dwWorldLayer, "WaveSpawner", "Chins_Floor6_North");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    pActor->AddMobShowerStep("MOB_TQ_WHITESNAKE", "1", "-32766", "37", "132", "8199")
        ->SetParam("Chins_Floor6_Portal5", "Trigger");

    static const struct
    {
        const char* pszActor;
        const char* pszX;
        const char* pszZ;
    } s_aPortal[4] = {
        { "Chins_Floor6_Portal1", "4585",  "39"    },
        { "Chins_Floor6_Portal2", "37",    "-4586" },
        { "Chins_Floor6_Portal3", "-4587", "-40"   },
        { "Chins_Floor6_Portal5", "-42",   "4584"  },
    };
    for (int i = 0; i < 4; ++i)
    {
        pActor = pMgr->CreateActor(dwWorldLayer, "PortalSpawner", s_aPortal[i].pszActor);
        if (!pActor)
        {
            BSAssertFail();
            return 0;
        }
        pActor->AddRuntimePortalStep("this", "-32766", s_aPortal[i].pszX, "-49", s_aPortal[i].pszZ,
                                     "-32766", "0", "1785", "59")
            ->SetParam("Chins_Floor6_Portal4", "Trigger");
    }

    pActor = pMgr->CreateActor(dwWorldLayer, "PortalSpawner", "Chins_Floor6_Portal4");
    if (!pActor)
    {
        BSAssertFail();
        return 0;
    }
    pActor->AddRuntimePortalStep("this", "-32766", "-131", "1890", "2535", "-32766", "-73", "140",
                                 "7089");

    static const char* const s_aStart[4] = {
        "Chins_Floor6_East", "Chins_Floor6_West", "Chins_Floor6_North", "Chins_Floor6_South",
    };
    pMgr->PushInitialize(s_aStart, 4);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_BattleArena (chunk 75)

// sub_5EE6B0 (folded with CGameWorld_RocTop::Slot10)
INT_PTR CGameWorld_BattleArena::Slot10(const WORD* pwWorldID, WORD /*wKind*/, DWORD_PTR /*dwArg1*/,
                                   DWORD /*dwArg2*/)
{
    if ((DWORD)*pwWorldID != (DWORD)m_pRef->ID)
        return BSAssertFail();
    return (INT_PTR)m_pRef;
}

// CGameWorld_BattleArena::vf13
CGameWorldLayer* CGameWorld_BattleArena::CreateLayer(DWORD dwInstanceID, WORD wLayerID,
                                                     const DWORD* pdw14,
                                                     const sGameWorldCreateParam* pParam,
                                                     BYTE* pbyResult)
{
    CGameWorldLayer* pLayer =
        CGameWorld::CreateLayer(dwInstanceID, wLayerID, pdw14, pParam, pbyResult);
    if (!pLayer)
    {
        LogPrintf(0x2000000, "failed CGameWorld_BattleArena::CreateWorld()");
        return pLayer;
    }
    WORD wWorldID = *(const WORD*)m_pRef;
    GetSingleton_CBattleArenaManager();
    if (BattleArena_HasGameWorld(wWorldID) == 1)
    {
        pLayer->GetEventHandlers()->AddHandler(
            2, 19, new BATTLE_ARENA_EVENT_HANDLERS::OnUpdate_OnPlayStarted, NULL);
        pLayer->GetEventHandlers()->AddHandler(
            2, 19, new BATTLE_ARENA_EVENT_HANDLERS::OnUpdate_Arena, NULL);
    }
    return pLayer;
}

// CGameWorld_BattleArena::vf14
BYTE CGameWorld_BattleArena::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    BYTE byResult = CGameWorld::OnObjectEnter(wLayerID, pObj);
    CEventHandlers* pHandlers = pObj->GetEventHandlers();
    if (!pHandlers)
    {
        BSAssertFail();
        return byResult;
    }
    if (pObj->IsPC())
    {
        pHandlers->AddHandler(0, 28, new BATTLE_ARENA_EVENT_HANDLERS::OnSelectObj, NULL);
        pHandlers->AddHandler(0, 2, new BATTLE_ARENA_EVENT_HANDLERS::OnDead, NULL);
        pHandlers->AddHandler(0, 29, new BATTLE_ARENA_EVENT_HANDLERS::OnResurrectMyChar, NULL);
        if (pObj->IsPC() == 1)
            pObj->SetBodyMode(2, 0, 6.0f, 0);
    }
    return byResult;
}

// CGameWorld_BattleArena::vf15
BYTE CGameWorld_BattleArena::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    BYTE byResult = CGameWorld::OnPCLeave(pPC, wLayerID);
    if (GObj_Cast(pPC)->IsPC())
        GetSingleton_CBattleArenaManager()->OnMemberEvent(GObj_Cast(pPC), 2);
    return byResult;
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_Flag (chunk 86)

// sub_5EE6B0 (folded with CGameWorld_RocTop::Slot10)
INT_PTR CGameWorld_Flag::Slot10(const WORD* pwWorldID, WORD /*wKind*/, DWORD_PTR /*dwArg1*/,
                                DWORD /*dwArg2*/)
{
    if ((DWORD)*pwWorldID != (DWORD)m_pRef->ID)
        return BSAssertFail();
    return (INT_PTR)m_pRef;
}

// CGameWorld_Flag::vf13
CGameWorldLayer* CGameWorld_Flag::CreateLayer(DWORD dwInstanceID, WORD wLayerID,
                                              const DWORD* pdw14,
                                              const sGameWorldCreateParam* pParam,
                                              BYTE* pbyResult)
{
    CGameWorldLayer* pLayer =
        CGameWorld::CreateLayer(dwInstanceID, wLayerID, pdw14, pParam, pbyResult);
    if (!pLayer)
        return pLayer;
    pLayer->GetEventHandlers()->AddHandler(
        2, 19, new FLAG_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn, NULL);
    pLayer->GetEventHandlers()->AddHandler(
        2, 19, new FLAG_WORLD_EVENT_HANDLERS::OnUpdate_OnPlayStarted, NULL);
    pLayer->GetEventHandlers()->AddHandler(
        2, 19, new FLAG_WORLD_EVENT_HANDLERS::OnUpdate_FlagChecker, NULL);
    return pLayer;
}

// CGameWorld_Flag::vf14
BYTE CGameWorld_Flag::OnObjectEnter(WORD wLayerID, CGObj* pObj)
{
    BYTE byResult = CGameWorld::OnObjectEnter(wLayerID, pObj);
    CEventHandlers* pHandlers = pObj->GetEventHandlers();
    if (!pHandlers)
    {
        BSAssertFail();
        return byResult;
    }
    pHandlers->AddHandler(1, 25, new FLAG_WORLD_EVENT_HANDLERS::OnEventZoneEntered, NULL);
    if (pObj->IsMonster() == 1)
        pHandlers->AddHandler(0, 30, new FLAG_WORLD_EVENT_HANDLERS::OnDropItems, NULL);
    if (pObj->IsPC())
    {
        pHandlers->AddHandler(0, 28, new FLAG_WORLD_EVENT_HANDLERS::OnSelectObj, NULL);
        pHandlers->AddHandler(0, 2, new FLAG_WORLD_EVENT_HANDLERS::OnDead, NULL);
        pHandlers->AddHandler(0, 29, new FLAG_WORLD_EVENT_HANDLERS::OnResurrectMyChar, NULL);
        if (pObj->IsPC() == 1)
            pObj->SetBodyMode(2, 0, 6.0f, 0);
    }
    return byResult;
}

// CGameWorld_Flag::vf15
BYTE CGameWorld_Flag::OnPCLeave(CGObjPC* pPC, WORD wLayerID)
{
    BYTE byResult = CGameWorld::OnPCLeave(pPC, wLayerID);
    if (GObj_Cast(pPC)->IsPC())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        g_pFlagWorldManager->OnPlayerLeave(GObj_Cast(pPC));
    }
    return byResult;
}

// ---------------------------------------------------------------------------------------------
// BATTLE_ARENA_EVENT_HANDLERS / FLAG_WORLD_EVENT_HANDLERS (chunk 93)

namespace BATTLE_ARENA_EVENT_HANDLERS
{

// BATTLE_ARENA_EVENT_HANDLERS::OnUpdate_OnPlayStarted::vf01 (0x5EE570). The binary reads into
// its argument slot: when nothing is read, the event argument itself is taken as the object.
// The manager is asserted before each use; the play start goes by the arena's +2C DWORD.
int OnUpdate_OnPlayStarted::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = (DWORD_PTR)pArg;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pManager = g_pBattleArenaManager;
    GOBJ_POSITION pos;
    CBattleArenaInfo* pArena = pManager->FindArena(*(DWORD*)pObj->GetWorldID(&pos));
    if (!pArena)
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    BYTE byColumn = pArena->Get32();
    BYTE byRow = pArena->GetKind();
    if (g_pBattleArenaManager->IsSlotTimeOver(byRow, byColumn) != 1)
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    g_pBattleArenaManager->NotifyPlayStarted(*(const DWORD*)&pArena->m_w2C);
    Unlink();
    return 1;
}

// BATTLE_ARENA_EVENT_HANDLERS::OnUpdate_Arena::vf01 (0x5EE640): as OnUpdate_OnPlayStarted
// for the argument.
int OnUpdate_Arena::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = (DWORD_PTR)pArg;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pManager = g_pBattleArenaManager;
    GOBJ_POSITION pos;
    int nResult = pManager->UpdateArena(*(DWORD*)pObj->GetWorldID(&pos));
    if (!nResult)
        Unlink();
    return nResult;
}

// BATTLE_ARENA_EVENT_HANDLERS::OnDead::vf01
int OnDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    if (!pVictim || !dwKiller || !pVictim->IsPC())
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pMgr = g_pBattleArenaManager;
    GOBJ_POSITION pos;
    CBattleArenaInfo* pArena = pMgr->FindArena(*(DWORD*)pVictim->GetWorldID(&pos));
    if (!pArena)
        return 2;
    BYTE by32 = pArena->Get32();
    BYTE byKind = pArena->GetKind();
    if (GetSingleton_CBattleArenaManager()->GetTableValue(byKind, by32))
        return 2;
    pArena->OnPlayerKilled(pVictim, (CGObj*)dwKiller);
    return 1;
}

// BATTLE_ARENA_EVENT_HANDLERS::OnSelectObj::vf01
int OnSelectObj::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    DWORD_PTR dwTarget = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&dwTarget, sizeof(dwTarget));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    CGObj* pTarget = (CGObj*)dwTarget;
    if (!pTarget)
        return 2;
    if (!pObj->IsPC())
        return 2;
    if (!pTarget->IsNPC())
        return 2;
    GOBJ_POSITION pos;
    DWORD dwWorld = *(DWORD*)pObj->GetWorldID(&pos);
    CBattleArenaInfo* pArena = GetSingleton_CBattleArenaManager()->FindArena(dwWorld);
    if (!pArena)
        return 2;
    pArena->Slot06(pObj, pTarget);
    return 0;
}

// BATTLE_ARENA_EVENT_HANDLERS::OnResurrectMyChar::vf01
int OnResurrectMyChar::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj || !pObj->IsPC())
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    g_pBattleArenaManager->OnResurrect(pObj);
    return 3;
}

}  // namespace BATTLE_ARENA_EVENT_HANDLERS

namespace FLAG_WORLD_EVENT_HANDLERS
{

// FLAG_WORLD_EVENT_HANDLERS::OnDropItems::vf01
int OnDropItems::Handle(CGameEventArg* pArg)
{
    // The binary reads into its argument slot: when nothing is read (an unwritten argument
    // asserts), the event argument itself is taken as the object.
    DWORD_PTR dwObj = (DWORD_PTR)pArg;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    return pObj->IsMonster() ? 3 : 2;
}

// FLAG_WORLD_EVENT_HANDLERS::OnEventZoneEntered::vf01: the move angle is read before the
// slot 300 call (x87).
int OnEventZoneEntered::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    DWORD_PTR dwZone = 0;
    DWORD dwArg3 = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&dwZone, sizeof(dwZone));
    pArg->Read(&dwArg3, 4);
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    const DWORD* pdwZone = (const DWORD*)dwZone;
    if (!pdwZone)
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    CFlagWorldManager* pMgr = g_pFlagWorldManager;
    GOBJ_POSITION pos;
    if (pMgr->GetGateTeamScore((const DWORD*)pObj->GetWorldID(&pos), pdwZone))
        return 1;
    if (pObj->IsChar())
    {
        CGObjChar* pChar = (CGObjChar*)pObj;
        pChar->StopMove(pChar->GetMoveAngle(), 1);
    }
    if (pObj->IsPC())
    {
        CMsg* pMsg = pObj->AllocMsgForPeer(0x34B1);
        BYTE byFF = 0xFF;
        BYTE byNotice = 8;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byNotice, 1);
        pObj->SendMsgToPeer(pMsg);
    }
    return 3;
}

// FLAG_WORLD_EVENT_HANDLERS::OnResurrectMyChar::vf01
// FLAG_WORLD_EVENT_HANDLERS::OnDead::vf01 (chunk 95; victim, killer): a dead player drops the
// flag (CFlagWorldManager::OnPlayerDead, ReleaseFlag; the manager asserted before each); a
// killing player whose level is at most 9 from the victim's gets one
// ITEM_ETC_E080723_ICETROPHY, logged (CLogBuilder::LogChar 0xEA with the time of the manager's
// m_dt60 and {3, the killer's level}) when the add result's low WORD is 1. 1; 2 without both or
// for a victim that is no player.
int OnDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    if (!pVictim)
        return 2;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pKiller || !pVictim->IsPC())
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->OnPlayerDead(pVictim);
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->ReleaseFlag(pVictim);
    // The lower and the higher level of the two (each level read again from the object).
    CGObj* pLow = pKiller->GetLevel() >= pVictim->GetLevel() ? pVictim : pKiller;
    BYTE byLow = pLow->GetLevel();
    CGObj* pHigh = pKiller->GetLevel() <= pVictim->GetLevel() ? pVictim : pKiller;
    BYTE byHigh = pHigh->GetLevel();
    if (pKiller->IsPC() && (int)byHigh - (int)byLow <= 9)
    {
        DWORD dwResult = 0;
        pKiller->AddItem_EXT(0, "ITEM_ETC_E080723_ICETROPHY", 1, &dwResult, 1, 0, 0, 0, 0, 1, 0,
                             0);
        if ((WORD)dwResult == 1)
        {
            DWORD dwTime = (DWORD)GetSingleton_CFlagWorldManager()->m_dt60.GetTime();
            CLogBuilder* pLog = GetSingleton_CLogBuilder();
            DWORD dwLevel = (DWORD)pKiller->GetLevel() << 8;
            pLog->LogChar(NULL, (CGObjPC*)pKiller, 0xEA, dwTime, dwLevel | 3);
        }
    }
    return 1;
}

// FLAG_WORLD_EVENT_HANDLERS::OnResurrectMyChar::vf01
int OnResurrectMyChar::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj || !pObj->IsPC())
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->OnResurrect(pObj);
    return 3;
}

// ---------------------------------------------------------------------------------------------
// Chunk 110: the update handlers of a flag world layer and the selection of a flag world NPC

// The match of the world / layer of the object (the folded hash map find of
// CPartyManager::FindParty), NULL without one.
static CFlagWorldMatch* FlagWorld_FindMatch(CFlagWorldManager* pMgr, CGObj* pObj)
{
    GOBJ_POSITION pos;
    CFlagWorldManager::MatchMap::iterator it =
        pMgr->m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    return it != pMgr->m_mapMatch.end() ? it->second : NULL;
}

// The head {0xFF, byKind} of a 0x34B1 notice.
static void FlagWorld_WriteKind(CMsg* pMsg, BYTE byKind)
{
    BYTE byFF = 0xFF;
    pMsg->WriteBytes(&byFF, 1);
    pMsg->WriteBytes(&byKind, 1);
}

// FLAG_WORLD_EVENT_HANDLERS::OnSelectObj::vf01 (0x5F1BB0): {player, NPC}: the master key NPC
// scores the player's gate (CFlagWorldManager::OnGateSelected) and dies (slot 124: 3, 0xFF,
// 0.0); the flag NPC is taken (TakeFlagNPC); both 0. Otherwise the match of the player's world
// / layer (asserted: 2) checks the three poles: without a holder the waving pole of a team takes
// the flag (TakeFlag), with a holder the bare pole returns it (ReturnFlag). 0; 2 without both, a
// player or an NPC.
int OnSelectObj::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    DWORD_PTR dwTarget = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    pArg->Read(&dwTarget, sizeof(dwTarget));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    CGObj* pNPC = (CGObj*)dwTarget;
    if (!pNPC || !pObj->IsPC() || !pNPC->IsNPC())
        return 2;
    if (!Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_EVENT_FLAGWAR_MASTERKEY"))
    {
        GetSingleton_CFlagWorldManager()->OnGateSelected(pObj);
        pNPC->SetLifeState(3, 0xFF, 0.0f);
        return 0;
    }
    if (!Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_EVENT_FLAGWAR_FLAG"))
    {
        GetSingleton_CFlagWorldManager()->TakeFlagNPC(pNPC, pObj);
        return 0;
    }
    CFlagWorldMatch* pMatch = FlagWorld_FindMatch(GetSingleton_CFlagWorldManager(), pObj);
    if (!pMatch)
    {
        BSAssertFail();
        return 2;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!pMatch->m_dwHolderJID)
        {
            const char* pszFlap = CFlagWorldManager::GetFlagPoleCodeName(i, 0);
            if (!Util_StrCmpNoCase(pNPC->GetCodeName(), pszFlap))
            {
                GetSingleton_CFlagWorldManager()->TakeFlag(pNPC, pObj);
                continue;
            }
            if (!pMatch->m_dwHolderJID)
                continue;
        }
        const char* pszPole = CFlagWorldManager::GetFlagPoleCodeName(i, 1);
        if (!Util_StrCmpNoCase(pNPC->GetCodeName(), pszPole))
            GetSingleton_CFlagWorldManager()->ReturnFlag(pNPC, pObj);
    }
    return 0;
}

// FLAG_WORLD_EVENT_HANDLERS::OnUpdate_OnPlayStarted::vf01 (0x5F0C90): {player}: 10 s after the
// start (m_dwTickBase) the event monsters of the player's world / layer appear
// (SpawnEventMonsters), the entry opens (OpenEntry) and the handler unlinks itself: 1. 2 before
// that or without a player. The manager is asserted before each use.
int OnUpdate_OnPlayStarted::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    if (g_pFlagWorldManager->m_dwTickBase + 10000 > GetTickCount())
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    CFlagWorldManager* pMgr = g_pFlagWorldManager;
    GOBJ_POSITION pos;
    pMgr->SpawnEventMonsters((const DWORD*)pObj->GetWorldID(&pos));
    if (!g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager->OpenEntry();
    Unlink();
    return 1;
}

// FLAG_WORLD_EVENT_HANDLERS::OnUpdate_InitialSpawn::vf01 (0x5F0C00): {player}: while the flag
// world runs (state 1) the flag poles of the player's world / layer appear
// (SpawnInitialFlagPoles) and the handler unlinks itself: 1. 2 otherwise.
int OnUpdate_InitialSpawn::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    if (g_pFlagWorldManager->GetState() != 1)
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    GOBJ_POSITION pos;
    g_pFlagWorldManager->SpawnInitialFlagPoles((const DWORD*)pObj->GetWorldID(&pos));
    Unlink();
    return 1;
}

// FLAG_WORLD_EVENT_HANDLERS::OnUpdate_FlagChecker::vf01 (0x5F0D40): {player}: the periodic
// update of the match of the player's world / layer while the flag world runs (2 otherwise or
// without a match):
// 1. every respawn entry (m_map28) that is due: a dead player in the match's world / layer is
//    revived (ReturnToTown 1, the HP / MP params, SendVitalChange) and moved to his team's start
//    in region 0x8009; a player elsewhere or alive leaves the respawn map (RemovePlayer), which
//    ends the walk.
// 2. before 10 s after the start: 2. After 1210 s: the entry closes (CloseEntry), the handler
//    unlinks itself: 0. Every 10 s (IsIntervalElapsed) the players of the team map in the
//    player's world / layer get 0x34B1 {0xFF, 0x0E, the last tick}.
// 3. per team state with a take time that is due: the players of the team map in the match's
//    world / layer get {0xFF, 0x10, the holder's team, his name} (no take running), {0xFF, 9,
//    the holder's name} (same team as the taker) or {0xFF, 10} while the holder is online; then
//    the poles are reset (ResetFlagPoles with the team, kind 1 when m_dw04 is 0), the taker
//    becomes the holder (SetFlagHolder) and the state is {m_dw04, 1, 0, 0}.
// 4. a holder who carried the flag for 60 s (m_dwC4) in the player's world / layer drops it
//    (OnPlayerDead, ReleaseFlag).
// Then 2.
int OnUpdate_FlagChecker::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwObj = 0;
    pArg->Read(&dwObj, sizeof(dwObj));
    CGObj* pObj = (CGObj*)dwObj;
    if (!pObj)
        return 2;
    CFlagWorldManager* pMgr = g_pFlagWorldManager;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pFlagWorldManager;
    }
    if (!pMgr->GetState())
        return 2;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pFlagWorldManager;
    }
    CFlagWorldMatch* pMatch = FlagWorld_FindMatch(pMgr, pObj);
    if (!pMatch)
        return 2;

    // 1. the respawns
    for (std::map<DWORD, DWORD>::iterator it = pMatch->m_map28.begin();
         it != pMatch->m_map28.end(); ++it)
    {
        DWORD dwJID = it->first;
        if (it->second > GetTickCount())
            continue;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            continue;
        GOBJ_POSITION posPC;
        GOBJ_POSITION posObj;
        DWORD dwPCWorld = *(DWORD*)pPC->GetWorldID(&posPC);
        if (*(DWORD*)pObj->GetWorldID(&posObj) != dwPCWorld || pPC->GetLifeState() != 2)
        {
            pMatch->RemovePlayer(pPC);
            break;
        }
        pPC->ReturnToTown(1);
        int nHP = (int)pPC->GetParam(3);
        int nMP = (int)pPC->GetParam(4);
        pPC->Recover(nHP, nMP, 8);
        pPC->SendVitalChange();
        BYTE byTeam = pMatch->GetTeamOfJID(dwJID);
        GetSingleton_CFlagWorldManager();
        Vector3 vPos;
        CFlagWorldManager::GetTeamPosition(&vPos, byTeam);
        pPC->MoveTo((DWORD*)&pMatch->m_wWorldID, 0x8009, vPos.x, vPos.y, vPos.z, 2);
    }

    // 2. the start / end times and the periodic tick notice
    if (!g_pFlagWorldManager)
        BSAssertFail();
    if (g_pFlagWorldManager->m_dwTickBase + 10000 > GetTickCount())
        return 2;
    if (!g_pFlagWorldManager)
        BSAssertFail();
    if (g_pFlagWorldManager->m_dwTickBase + 1210000 <= GetTickCount())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        g_pFlagWorldManager->CloseEntry();
        Unlink();
        return 0;
    }
    if (!g_pFlagWorldManager)
        BSAssertFail();
    if (g_pFlagWorldManager->IsIntervalElapsed())
    {
        for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
             it != pMatch->m_mapTeam.end(); ++it)
        {
            CGObjPC* pPC = CGame::FindPCByJID(it->first);
            if (!pPC)
                continue;
            GOBJ_POSITION posPC;
            GOBJ_POSITION posObj;
            DWORD dwPCWorld = *(DWORD*)pPC->GetWorldID(&posPC);
            if (*(DWORD*)pObj->GetWorldID(&posObj) != dwPCWorld)
                continue;
            CMsg* pMsg = pPC->AllocMsgForPeer(0x34B1);
            if (!g_pFlagWorldManager)
                BSAssertFail();
            DWORD dwLastTick = g_pFlagWorldManager->GetLastTick();
            BYTE byFF = 0xFF;
            BYTE byKind = 0x0E;
            pMsg->WriteBytes(&byFF, 1);
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&dwLastTick, 4);
            pPC->SendMsgToPeer(pMsg);
        }
    }

    // 3. the flag takes that are due
    for (int nTeam = 0; nTeam < 3; ++nTeam)
    {
        FlagWorldTeamState* pState = &pMatch->m_aState[nTeam];
        if (!pState->m_dw0C || pState->m_dw0C > GetTickCount())
            continue;
        CGObjPC* pHolder = CGame::FindPCByJID(pMatch->m_dwHolderJID);
        if (pHolder)
        {
            for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
                 it != pMatch->m_mapTeam.end(); ++it)
            {
                CGObjPC* pPC = CGame::FindPCByJID(it->first);
                if (!pPC)
                    continue;
                GOBJ_POSITION pos;
                if (pMatch->GetWorldLayer() != *(DWORD*)pPC->GetWorldID(&pos))
                    continue;
                CMsg* pMsg;
                if (!pState->m_dw04)
                {
                    pMsg = pPC->AllocMsgForPeer(0x34B1);
                    BYTE byHolderTeam = pMatch->GetTeamOfJID(pHolder->GetJID());
                    BYTE byFF = 0xFF;
                    BYTE byKind = 0x10;
                    pMsg->WriteBytes(&byFF, 1);
                    pMsg->WriteBytes(&byKind, 1);
                    pMsg->WriteBytes(&byHolderTeam, 1);
                    *pMsg << pHolder->GetCharName();
                }
                else
                {
                    pMsg = pPC->AllocMsgForPeer(0x34B1);
                    BYTE byTeam = pMatch->GetTeamOfJID(pPC->GetJID());
                    if (byTeam == pMatch->GetTeamOfJID(pState->m_dw08))
                    {
                        FlagWorld_WriteKind(pMsg, 9);
                        *pMsg << pHolder->GetCharName();
                    }
                    else
                    {
                        FlagWorld_WriteKind(pMsg, 10);
                    }
                }
                pPC->SendMsgToPeer(pMsg);
            }
        }
        if (!g_pFlagWorldManager)
            BSAssertFail();
        int nKind = pState->m_dw04 == 0;
        GOBJ_POSITION posReset;
        g_pFlagWorldManager->ResetFlagPoles((const DWORD*)pObj->GetWorldID(&posReset), nTeam,
                                            nKind);
        if (!g_pFlagWorldManager)
            BSAssertFail();
        DWORD dwTaker = pState->m_dw08;
        GOBJ_POSITION posHolder;
        g_pFlagWorldManager->SetFlagHolder((const DWORD*)pObj->GetWorldID(&posHolder), dwTaker);
        pState->m_dw00 = pState->m_dw04;
        pState->m_dw04 = 1;
        pState->m_dw0C = 0;
        pState->m_dw08 = 0;
    }

    // 4. the flag carried too long
    if (!pMatch->m_dwC4)
        return 2;
    for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
         it != pMatch->m_mapTeam.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
            continue;
        GOBJ_POSITION posPC;
        GOBJ_POSITION posObj;
        DWORD dwPCWorld = *(DWORD*)pPC->GetWorldID(&posPC);
        if (*(DWORD*)pObj->GetWorldID(&posObj) != dwPCWorld)
            continue;
        if (pMatch->m_dwHolderJID != pPC->GetJID())
            continue;
        if (pMatch->m_dwC4 + 60000 > GetTickCount())
            continue;
        if (!g_pFlagWorldManager)
            BSAssertFail();
        g_pFlagWorldManager->OnPlayerDead(pPC);
        if (!g_pFlagWorldManager)
            BSAssertFail();
        g_pFlagWorldManager->ReleaseFlag(pPC);
    }
    return 2;
}

}  // namespace FLAG_WORLD_EVENT_HANDLERS
