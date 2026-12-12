#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"

#include "BSLib/StdextHash.h"
#include <map>

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"   // InstanceRecord_IsCOSTypeID4_3or4
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GameExtern.h"          // g_wGameServerIndex
#include "SR_GameServer/GameAI.h"               // CGameAI::FindForRef
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CMap
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorldExtern.h"     // g_pRegionManager, CGObj::GetPlace
#include "SR_GameServer/GItem.h"               // CMap::FitPlace
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/GObjPC.h"             // m_WorldContext
#include "NavMesh_new/RegionManagerBody.h"

#include <string>
#include <vector>
#include "ServerCommon/RefDataTeleport.h"           // RefTeleportLinkedEvent
#include "ServerCommon/ReferenceData.h"             // RefRegionRow
#include "ServerCommon/ShardDB.h"                   // GetSingleton_CShardDB
#include "SR_GameServer/GObjChar.h"                    // DBTable_ReleaseRecord
#include "SR_GameServer/OpenMarketAgent.h"                  // CGame::RemoveObject
#include "SR_GameServer/Region.h"
#include "SR_GameServer/WorldMap.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/MainProcess.h"
#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/GameTriggerAction.h"   // CGameTrigger, CGameTriggerVariable
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/Transaction.h"            // trs_sm_gameworldjob
#include "SR_GameServer/AsyncQuery.h"             // AQ_GameWorld
#include "SR_GameServer/GObjStruct.h"             // CGObjStruct::SetStructInfo
#include "SR_GameServer/BoxOffice.h"              // CWicket
#include "SR_GameServer/SiegeFortressMgr.h"       // CSiegeFortressMgr::CloseDungeon
#include "SR_GameServer/GameWorld_Siege.h"        // CGameWorld_Siege::GetFortress
#include "SR_GameServer/QuestManager.h"           // Quest::CQuestManager::OnQuestDataJob
#include "ServerFramework/ServerApp.h"            // CServerApp::SetServerState
#include "ServerFramework/ServerBody.h"           // g_pSelfBody
#include "ServerFramework/ServerFramework.h"      // g_pServerApp
#include "SR_GameServer/BattleArenaContextController.h" // CDefaultWorldContextController
#include "SR_GameServer/FlagWorldContextController.h"
#include "SR_GameServer/SiegeWorldContextController.h"
#include "SR_GameServer/InstanceWorldContextController.h"
#include "SR_GameServer/GameWorld_Normalize_A.h"
#include "SR_GameServer/EventHandlers.h"        // CReferenceData::GetParamString
#include "SR_GameServer/PublicInstance.h"         // CPublicInstanceWorldMgr::Create
#include "BSLib/DB/Database.h"

namespace
{

// The two monsters whose spawns are traced (CompareStringA, case-insensitive).
const char SPAWN_TRACE_NAME1[] = "MOB_RM_WINGTRIBEKNIGHT";

const char SPAWN_TRACE_NAME2[] = "MOB_RM_TAHOMET_ROC";

inline BOOL IsSameName(const char* pszName, const char* pszConst)
{
    int nConst = lstrlenA(pszConst);
    int nName = lstrlenA(pszName);
    return CompareStringA(0x400, 0x10001, pszName, nName, pszConst, nConst) == CSTR_EQUAL;
}

}  // namespace

CGameWorld* CGameWorldMgr::FindByCodeName(const std::string& strCodeName)
{
    WorldByCodeNameMap::iterator it = m_hashWorldByCodeName.find(strCodeName);
    if (it == m_hashWorldByCodeName.end())
        return NULL;
    return it->second;
}

BOOL CGameWorldMgr::HasWorld48(WORD wWorldID)
{
    return m_map48.find((DWORD)wWorldID) != m_map48.end();
}

void* CGameWorldMgr::Sub5F8F90(const DWORD* pdwKey)
{
    return GetBoxOffice()->FindWicket(pdwKey, 0);
}


// sub_5F8FA0: the code name goes through a temporary std::string; the AI lookup gets the full
// flags argument, SpawnMonster their low nibble.
void* CGameWorldMgr::SpawnMonsterAt(const char* pszCodeName, GOBJ_PLACE* pPlace, BYTE byFlags,
                                    const WORD* pwWorldKey, float fRadius)
{
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszCodeName));
    if (!pRefObj)
    {
        BSAssertFail();
        return NULL;
    }
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pwWorldKey[0]);
    if (!pWorld)
    {
        BSAssertFail();
        return NULL;
    }
    const BYTE* pRegion = GameWorld_FindRegion(pWorld->GetWorldMap(), pPlace->wRegionID);
    if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
        return NULL;
    if (!pPlace->dw00)
    {
        g_pRegionManager->ResolveCell(pPlace, NULL);
        if (!pPlace->dw00)
            return NULL;
    }
    float fRandom = (float)((double)rand() / 32767.0);
    double dDegrees = fRandom * 360.0;
    float fAngle = (float)((dDegrees + 0.0) * 0.01745329238474369);
    void* pAI = GetSingleton_CGameAI()->FindForRef(
        reinterpret_cast<const RefObjCommon*>(pRefObj), byFlags);
    return GetSingleton_CGameWorldMgr()->SpawnMonster(
        pPlace, *(const DWORD*)pwWorldKey, 0, pRefObj, 0, (INT_PTR)pAI, fAngle, fRadius,
        (BYTE)(byFlags & 0x0F), 0, 0, 0.0f, 1);
}

// sub_5F9150: every spawn first asserts the manager singleton (GetSingleton_CGameWorldMgr,
// inline in modes 1 and 3).
int CGameWorldMgr::SpawnMonstersAroundUsers(int nMode, DWORD dwID, const char* pszCodeName,
                                            BYTE byFlags, BYTE byCount, const WORD* pwWorldKey,
                                            float fRadius)
{
    CGameWorld* pWorld = FindWorld(pwWorldKey[0]);
    if (!pWorld)
        return 0;
    CGameWorldLayer* pLayer = pWorld->GetLayer(pwWorldKey[1]);
    if (!pLayer)
        return 0;
    GObjUserMap* pUsers = pLayer->GetUsers();
    DWORD dwUserCount = (DWORD)pUsers->size();
    if (!dwUserCount)
        return 0;
    if (byCount)
    {
        if (byCount >= 250)
            byCount = 250;
    }
    else
    {
        byCount = 1;
    }

    switch (nMode)
    {
    case 1:
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
        {
            CGObj* pObj = it->second;
            if (pObj && pObj->IsPC() == 1 && byCount)
            {
                for (int n = byCount; n; --n)
                {
                    GetSingleton_CGameWorldMgr();
                    SpawnMonsterAt(pszCodeName, &pObj->GetPlace(), byFlags, pwWorldKey, fRadius);
                }
            }
        }
        return 1;
    case 2:
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
        {
            CGObj* pObj = it->second;
            if (pObj && pObj->IsPC() == 1 && ((CGObjPC*)pObj)->IsPartyMaster() && byCount)
            {
                for (int n = byCount; n; --n)
                {
                    GetSingleton_CGameWorldMgr();
                    SpawnMonsterAt(pszCodeName, &pObj->GetPlace(), byFlags, pwWorldKey, fRadius);
                }
            }
        }
        return 1;
    case 3:
    {
        DWORD dwPick = rand() % dwUserCount;
        DWORD dwIndex = 0;
        CGObj* pPicked = NULL;
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it, ++dwIndex)
        {
            if (dwIndex == dwPick)
                pPicked = it->second;
        }
        if (!pPicked)
            return 0;
        if (pPicked->IsPC() != 1 || !byCount)
            return 1;
        for (int n = byCount; n; --n)
        {
            GetSingleton_CGameWorldMgr();
            SpawnMonsterAt(pszCodeName, &pPicked->GetPlace(), byFlags, pwWorldKey, fRadius);
        }
        return 1;
    }
    case 4:
    {
        GObjUserMap::iterator it = pUsers->find(dwID);
        if (it == pUsers->end())
            return 1;
        CGObj* pObj = it->second;
        if (!pObj)
            return 0;
        if (pObj->IsPC() == 1 && byCount)
        {
            for (int n = byCount; n; --n)
            {
                GetSingleton_CGameWorldMgr();
                SpawnMonsterAt(pszCodeName, &pObj->GetPlace(), byFlags, pwWorldKey, fRadius);
            }
        }
        return 1;
    }
    default:
        BSAssertFail();
        return 0;
    }
}
// sub_5F6B80: an ID 0 or above the world count (+0x0C, the map's size) is asserted like a
// missing world.
CGameWorld* CGameWorldMgr::FindWorld(WORD wWorldID)
{
    if (wWorldID && (DWORD)wWorldID <= (DWORD)m_mapWorld.size())
    {
        WorldMap::iterator it = m_mapWorld.find((DWORD)wWorldID);
        if (it != m_mapWorld.end())
            return it->second;
    }
    BSAssertFail();
    return NULL;
}

// sub_5F6C90: only the low WORD of the position is the world ID.
BOOL CGameWorldMgr::Sub5F6C90(DWORD dwWorldRegion)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldRegion);
    if (!pWorld)
    {
        BSAssertFail();
        return FALSE;
    }
    return pWorld->Slot30();
}

// sub_5F6DF0: no world manager is used; the send's result is dropped.
void CGameWorldMgr::RequestGameWorlds()
{
    if (g_dwShardManagerSession)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(0x7C10);
        CMainProcess::SendToShardManager(pMsg);
    }
}

// sub_5F7390: slot 16 of every world of the map +0x04 (a NULL entry is skipped).
void CGameWorldMgr::Update()
{
    for (WorldMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        if (it->second)
            it->second->Update();
    }
}

// sub_5F6EB0: byFlags goes to the world slot as the DWORD the callers push (the rewrite's callers
// pass a BYTE). nResultPtr is a DWORD* (1: the place collides).
void* CGameWorldMgr::SpawnMonster(GOBJ_PLACE* pPlace, DWORD dwWorldRegion, INT_PTR nOwner,
                                  const BYTE* pRefObj, INT_PTR nArg6, INT_PTR nAI, float fAngle,
                                  float fRadius, BYTE byFlags, INT_PTR nArg11, INT_PTR nResultPtr,
                                  float f3, int bNotify)
{
    DWORD* pdwResult = (DWORD*)nResultPtr;
    const RefObjCommon* pRef = (const RefObjCommon*)pRefObj;
    if (pdwResult)
        *pdwResult = 0;
    GOBJ_PLACE place = *pPlace;
    GetSingleton_CMap();
    CMap::RandomOffset(&place.pos, fRadius, &place.wRegionID, 0.0f);
    GetSingleton_CMap();
    CMap::FitPlace(&place, &dwWorldRegion, 0, *pPlace);
    BS_ASSERT(place.wRegionID);
    if (!nOwner && !nArg6
        && (!g_pRegionManager->ResolveCell(pPlace, 0)
            || !g_pRegionManager->ResolveCell(&place, 0)))
    {
        return NULL;
    }
    if (pRef)
    {
        const char* pszName = pRef->CodeName128.c_str();
        if (IsSameName(pszName, SPAWN_TRACE_NAME1)
            || IsSameName(pRef->CodeName128.c_str(), SPAWN_TRACE_NAME2))
        {
            LogPrintf(0x3000000, "SpawnNPC Skill Engaged [%s]", pRef->CodeName128.c_str());
        }
    }
    DWORD dwMove = g_pRegionManager->ResolveMove(0, 1, pPlace, &place, 0, NULL);
    if (dwMove & 0x10000000)
    {
        // The place was refused: only a monster with flags (or a COS of TypeID 1-2-3-3 / 4)
        // stays at the given place.
        if (!(byFlags & 0x0F) && !InstanceRecord_IsCOSTypeID4_3or4(pRef->TypeID))
        {
            // pRef is not checked on this path (the TypeID read above neither).
            if (!Util_StrCmpNoCase(pRef->CodeName128.c_str(), SPAWN_TRACE_NAME1)
                || !Util_StrCmpNoCase(pRef->CodeName128.c_str(), SPAWN_TRACE_NAME2))
            {
                LogPrintf(0x3000000, "Invalid Region at SpanwatNPC [%s]",
                          pRef->CodeName128.c_str());
            }
            return NULL;
        }
        place = *pPlace;
    }
    if (pdwResult && (dwMove & 1))
    {
        *pdwResult = 1;
        return NULL;
    }
    CGameWorld* pWorld = FindWorld((WORD)dwWorldRegion);
    if (!pWorld)
    {
        BSAssertFail();
        return NULL;
    }
    CGObj* pObj = (CGObj*)pWorld->SpawnObject(dwWorldRegion, nOwner, pRefObj, nArg6,
                                                nAI, &place, fAngle, byFlags, nArg11, f3);
    if (pObj && pObj->IsMonster() && bNotify == 1 && pObj->GetMonsterClass() == 3)
    {
        // The spawn notice of a unique monster to the shard manager.
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(0x7808);
        DWORD dwRefObjID = pObj->GetRefObjID();
        WORD wKind = 0x0C05;
        WORD wOpcode = 0x300C;
        pMsg->WriteBytes(&wOpcode, 2);
        pMsg->WriteBytes(&wKind, 2);
        pMsg->WriteBytes(&dwRefObjID, 4);
        GOBJ_PLACE placeObj = pObj->GetPlace();                     // sub_4115D0
        pMsg->WriteBytes(&placeObj.wRegionID, 2);
        pMsg->WriteBytes(&placeObj.x, 4);
        pMsg->WriteBytes(&placeObj.y, 4);
        pMsg->WriteBytes(&placeObj.z, 4);
        CMainProcess::SendToShardManager(pMsg);
    }
    if (pRef)
    {
        if (IsSameName(pRef->CodeName128.c_str(), SPAWN_TRACE_NAME1)
            || !Util_StrCmpNoCase(pRef->CodeName128.c_str(), SPAWN_TRACE_NAME2))
        {
            LogPrintf(0x3000000, "SpawnNPC Skill Done [%s]", pRef->CodeName128.c_str());
        }
    }
    return pObj;
}

// sub_5F8A20: the key goes whole to the siege test and as its low WORD to FindWorld (ax).
DWORD CGameWorldMgr::GetSiegeWorldSlot45(DWORD dwWorldKey)
{
    if (IsSiegeWorld(dwWorldKey) != 1)
        return 0;
    CGameWorld* pWorld = FindWorld((WORD)dwWorldKey);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot45();
}

// sub_5F88C0
void CGameWorldMgr::Sub5F88C0(DWORD dwWorldLayer, CGObjPC* pPC)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
    {
        BSAssertFail();
        return;
    }
    pWorld->Slot38((DWORD_PTR)pPC);
}

// sub_5F88F0
BOOL CGameWorldMgr::IsSiegeWorld(DWORD dwWorld)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot31();
}

// sub_5F8920
DWORD CGameWorldMgr::OnLoginInSiegeWorld(WORD wGameWorldID)
{
    if (IsSiegeWorld(wGameWorldID) != 1)
        return 0;
    CGameWorld* pWorld = FindWorld(wGameWorldID);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot32();
}

// sub_5F8960
DWORD CGameWorldMgr::GetSiegeWorldSlot41(DWORD dwWorld)
{
    if (IsSiegeWorld(dwWorld) != 1)
        return 0;
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot41();
}

// sub_5F89A0
DWORD CGameWorldMgr::GetSiegeWorldSlot42(DWORD dwWorld)
{
    if (IsSiegeWorld(dwWorld) != 1)
        return 0;
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot42();
}

// sub_5F89E0
BOOL CGameWorldMgr::Sub5F89E0(DWORD dwWorld)
{
    if (IsSiegeWorld(dwWorld) != 1)
        return 0;
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot44();
}

// sub_5F7330 (chunk 80; asm: retn 8). The slot gets the dword at the argument's +2, whose low
// WORD is the layer (the slot reads a WORD).
BYTE CGameWorldMgr::EnterInstanceWorld(DWORD dwWorldLayer, CGObj* pObj)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
        return 2;
    return pWorld->OnObjectEnter(HIWORD(dwWorldLayer), pObj);
}

// sub_5F7360
void CGameWorldMgr::OnPCLeave(CGObjPC* pPC)
{
    CGameWorld* pWorld = pPC->m_WorldContext.m_pGameWorld;
    if (pWorld)
        pWorld->OnPCLeave(pPC, pPC->m_WorldContext.m_wLayerID);
    else
        BSAssertFail();
}

// sub_5F6D80
int CGameWorldMgr::ResetWorlds()
{
    for (WorldMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        if (it->second)
            it->second->ResetLayers();
    }
    // The binary returns CBoxOffice::Clear's eax (the wicket map's head node).
    GetBoxOffice()->Clear();
    return 0;
}

// sub_5F7730 (message in ecx, manager pushed; chunk 96): the game worlds the shard manager
// opens on this server. The world count and each world ID are forward reads (a short packet
// asserts and crashes), the rest follows the read direction. Per world its layers: layer ID,
// instance ID, a DWORD and the create parameters; the world creates the layer (slot 13) and
// the box office gets a wicket of { world, layer }. A created layer gets its event zone
// objects and, in a siege world, the fortress spawns its objects (a world without a fortress
// skips its other layers; a failed spawn asserts and does the same). An unknown world asserts
// and ends the packet. Then a server body in state 3 goes to state 4 and the quest manager
// gets the job 28.
void CGameWorldMgr::OnMsgBC10(CMsg* pMsg)
{
    ResetWorlds();
    WORD wWorldCount = pMsg->ReadForwardOnly<WORD>();
    DWORD dw14 = 0;
    sGameWorldCreateParam param;
    for (WORD wWorld = 0; wWorld < wWorldCount; ++wWorld)
    {
        WORD wWorldID = pMsg->ReadForwardOnly<WORD>();
        CGameWorld* pWorld = FindWorld(wWorldID);
        if (!pWorld)
        {
            BSAssertFail();
            return;
        }
        WORD wLayerCount;
        *pMsg >> wLayerCount;
        for (WORD wLayer = 0; wLayer < wLayerCount; ++wLayer)
        {
            WORD wLayerID;
            DWORD dwInstanceID;
            *pMsg >> wLayerID;
            *pMsg >> dwInstanceID;
            *pMsg >> dw14;
            param.ReadFromMsg(pMsg);
            BYTE byResult = 1;
            CGameWorldLayer* pLayer = pWorld->CreateLayer(dwInstanceID, wLayerID, &dw14, &param,
                                                          &byResult);
            if (wWorldID == 0xFFFF)
                BSAssertFail();
            DWORD dwKey = MAKELONG(wWorldID, wLayerID);
            GetBoxOffice()->CreateWicket(&dwKey, dwInstanceID, &param);
            if (byResult != 1)
                continue;
            pLayer->CreateEventZoneObjects();
            if (byResult != 1 || !pWorld->Slot31())
                continue;
            CSiegeFortress* pFortress = static_cast<CGameWorld_Siege*>(pWorld)->GetFortress();
            if (!pFortress)
                break;
            if (!pFortress->SpawnObjects())
            {
                BSAssertFail();
                break;
            }
        }
    }
    // 0xC8279C is the framework's g_pSelfBody (GameExtern.h; the server ID is its wID).
    if (g_pSelfBody->nState == 3)
        g_pServerApp->SetServerState(4);
    GetSingleton_CQuestManager()->OnQuestDataJob(0, NULL, 0, NULL, 28, 1);
}

// sub_5F9950
void CGameWorldMgr::ToErrorCode(WORD* pwError, const DWORD* pdwResult)
{
    switch (*(const WORD*)pdwResult)
    {
    case 2:
    case 6:
        *pwError = 3;
        break;
    case 7:
        *pwError = 0x1C29;
        break;
    case 0x0E:
        *pwError = 0x1C25;
        break;
    case 0x10:
    case 0x19:
    case 0x1B:
        *pwError = 0x1C2F;
        break;
    case 0x11:
        *pwError = 0x1C27;
        break;
    case 0x12:
        *pwError = 0x1C28;
        break;
    case 0x13:
        *pwError = 0x1C2A;
        break;
    case 0x14:
        *pwError = 0x1C2C;
        break;
    case 0x15:
        *pwError = 0x1C2D;
        break;
    case 0x16:
    case 0x1C:
        *pwError = 0x1C2B;
        break;
    case 0x17:
    case 0x1D:
        *pwError = 0x1C2E;
        break;
    case 0x18:
        *pwError = 0x1C10;
        break;
    case 0x1A:
        *pwError = 0x1C30;
        break;
    case 0x1F:
        *pwError = 0x1C32;
        break;
    default:
        *pwError = 2;
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// CGameWorldMgr (chunk 44)

// sub_5F87E0
DWORD CGameWorldMgr::GetLayerUserCount(DWORD dwWorldLayer)
{
    CGameWorld* pWorld = FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    CGameWorldLayer* pLayer = pWorld->GetLayer(HIWORD(dwWorldLayer));
    if (!pLayer)
        return 0;
    return (DWORD)pLayer->GetUsers()->size();
}

// sub_5F7400: no world asserts; eax then is FindWorld's NULL.
INT_PTR CGameWorldMgr::Sub5F7400(DWORD dwWorld, WORD wKind, DWORD_PTR dwValue)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot10((const WORD*)&dwWorld, wKind, dwValue, 0);
}

// The first argument of slots 33 / 34: the DWORD at byte 2 of the key on the stack, the layer
// with the low WORD of the next argument above it.
static DWORD GameWorldMgr_LayerArg(DWORD dwWorldLayer, DWORD dwNext)
{
    return MAKELONG(HIWORD(dwWorldLayer), LOWORD(dwNext));
}

// sub_5F8700
BOOL CGameWorldMgr::Sub5F8700(DWORD dwWorldLayer, DWORD dwArg1, DWORD_PTR dwArg2)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
    {
        BSAssertFail();
        return FALSE;
    }
    return pWorld->SendToLayerAlliance((WORD)GameWorldMgr_LayerArg(dwWorldLayer, dwArg1),
                                      dwArg1, (CMsg*)dwArg2) != 0;
}

// sub_5F8740
BOOL CGameWorldMgr::Sub5F8740(DWORD dwWorldLayer, DWORD dwArg1, DWORD_PTR dwArg2)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
    {
        BSAssertFail();
        return FALSE;
    }
    return pWorld->SendToLayerGuild((WORD)GameWorldMgr_LayerArg(dwWorldLayer, dwArg1),
                                   dwArg1, (CMsg*)dwArg2) != 0;
}

// sub_5F8780 (FindWorld asserts a missing world itself).
void CGameWorldMgr::GiveExpToGuildMembers(DWORD dwWorldLayer, DWORD dwGuildID,
                                          __int64 nMultiplier)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (pWorld)
        pWorld->GiveExpToGuildMembers(HIWORD(dwWorldLayer), dwGuildID, nMultiplier);
}

// sub_5F87B0
void CGameWorldMgr::GiveExpToAllianceMembers(DWORD dwWorldLayer, DWORD dwAllianceID,
                                             __int64 nMultiplier)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (pWorld)
        pWorld->GiveExpToAllianceMembers(HIWORD(dwWorldLayer), dwAllianceID, nMultiplier);
}

// sub_5F8810
int CGameWorldMgr::Sub5F8810(WORD wWorldID)
{
    CGameWorld* pWorld = FindWorld(wWorldID);
    if (pWorld && pWorld->Slot31())
        return pWorld->Slot39();
    BSAssertFail();
    return 0;
}

// sub_5F8850
int CGameWorldMgr::Sub5F8850(WORD wWorldID)
{
    CGameWorld* pWorld = FindWorld(wWorldID);
    if (pWorld && pWorld->Slot31())
        return pWorld->Slot40();
    BSAssertFail();
    return 0;
}

// sub_5F8890
int CGameWorldMgr::Sub5F8890(DWORD dwWorld)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        return 0;
    }
    return pWorld->Slot37();
}

// ---------------------------------------------------------------------------------------------
// Chunk 50

// sub_5F86C0. The message is released without the world too (the binary leaks it).
BOOL CGameWorldMgr::SendToWorldLayer(DWORD dwWorldLayer, CMsg* pMsg)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return 0;
    }
    return pWorld->SendToInstance((WORD)(dwWorldLayer >> 16), pMsg) != 0;
}

// sub_5F8A60
void CGameWorldMgr::SendFortressGuildInfo(DWORD dwWorldLayer, DWORD dwGuildID)
{
    CGameWorld* pWorld = FindWorld((WORD)dwWorldLayer);
    if (!pWorld)
    {
        BSAssertFail();
        return;
    }
    pWorld->SendFortressGuildInfo((WORD)(dwWorldLayer >> 16), dwGuildID);
}

// sub_5F8AA0: the angle is rand() / 32767.0 * 360 degrees in radians (both steps rounded to
// float); the gate condition's value (+0x14) and GetKind go to the structure.
CGObjChar* CGameWorldMgr::SpawnGateStruct(const char* pszCodeName, GAME_GATE* pGate,
                                          BYTE byValue, DWORD dwRefItemID, CGObjChar* pOwner)
{
    // Instance table 27 (_STRUCT, CInstanceStruct).
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1B);
    if (!pTable)
        return NULL;
    const BYTE* pRefObj;
    {
        std::string strCodeName(pszCodeName, strlen(pszCodeName));
        pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRefObj)
        return NULL;
    int nRefObjID = ((const RefObjCommon*)pRefObj)->ID;
    CInstanceStruct* pRecord = static_cast<CInstanceStruct*>(((CDBTable*)pTable)->CreateRecord());
    pRecord->m_nRefObjID = nRefObjID;       // raw store, no setter
    if (!nRefObjID)
        BSAssertFail();
    CGObjChar* pObj = CGObjFactory::CreateNPC(pGate->point.dw00, pRecord, NULL, NULL, 1);
    if (!pObj)
    {
        ((CDBTable*)pTable)->FreeRecord(pRecord);
        return NULL;
    }
    CGObj* pGObj = GObj_Cast((CGObj*)pObj);
    if (pGObj->IsStruct() == 1)
    {
        const char* pszName = pOwner ? pOwner->GetCharName() : "NoName";
        static_cast<CGObjStruct*>(pGObj)->SetStructInfo(byValue,
                                                        (BYTE)pGate->info.x.GetKind(),
                                                        pGate->info.x.dwValue, dwRefItemID,
                                                        pszName);
    }
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = pGate->point.wRegionID;
    place.w0A = 0;          // the original leaves the stack's high WORD here
    place.x = pGate->point.x;
    place.y = pGate->point.y;
    place.z = pGate->point.z;
    float fRand = (float)((double)rand() / 32767.0);
    float fAngle = (float)((fRand * 360.0 + 0.0) * 0.01745329238474369);
    if (!pGObj->EnterWorld(pGate->point.dw00, place, place, fAngle, 1) ||
        !pGObj->AttachCustomTeleportCapability((DWORD_PTR)&pGate->info))
    {
        GetSingleton_CGame()->RemoveObject(pGObj);
        return NULL;
    }
    return pObj;
}
// sub_5F8D40: SpawnGateStruct without the structure information; the object is used directly
// (no GObj_Cast).
CGObjChar* CGameWorldMgr::CreateTeleport(const char* pszCodeName, GAME_GATE* pGate)
{
    // Instance table 27 (_STRUCT, CInstanceStruct).
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1B);
    if (!pTable)
        return NULL;
    const BYTE* pRefObj;
    {
        std::string strCodeName(pszCodeName, strlen(pszCodeName));
        pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRefObj)
        return NULL;
    int nRefObjID = ((const RefObjCommon*)pRefObj)->ID;
    CInstanceStruct* pRecord = static_cast<CInstanceStruct*>(((CDBTable*)pTable)->CreateRecord());
    pRecord->m_nRefObjID = nRefObjID;       // raw store, no setter
    if (!nRefObjID)
        BSAssertFail();
    CGObjChar* pObj = CGObjFactory::CreateNPC(pGate->point.dw00, pRecord, NULL, NULL, 1);
    if (!pObj)
    {
        ((CDBTable*)pTable)->FreeRecord(pRecord);
        return NULL;
    }
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = pGate->point.wRegionID;
    place.w0A = 0;          // the original leaves the stack's high WORD here
    place.x = pGate->point.x;
    place.y = pGate->point.y;
    place.z = pGate->point.z;
    float fRand = (float)((double)rand() / 32767.0);
    float fAngle = (float)((fRand * 360.0 + 0.0) * 0.01745329238474369);
    CGObj* pGObj = (CGObj*)pObj;
    if (pGObj->EnterWorld(pGate->point.dw00, place, place, fAngle, 1) &&
        pGObj->AttachCustomTeleportCapability((DWORD_PTR)&pGate->info))
        return pObj;
    GetSingleton_CGame()->RemoveObject(pGObj);
    return NULL;
}

// sub_5F80B0: the players of the layer are matched by their world / layer (slot 5) and sent to
// the world of their record (CInstancePC::WorldID), layer 1. A layer that still had players
// sends nothing to the shard manager (their leaving does, CGameWorld::OnPCLeave).
void CGameWorldMgr::OnCloseLayer(CMsg* pMsg)
{
    WORD awKey[2];
    *pMsg >> awKey[0];
    *pMsg >> awKey[1];
    if (awKey[0] == 0xFFFF)
        BSAssertFail();
    CGameWorld* pWorld = FindWorld(awKey[0]);
    CGameWorldLayer* pLayer = pWorld ? pWorld->GetLayer(awKey[1]) : NULL;
    CWicket* pWicket =
        pLayer ? GetBoxOffice()->FindWicket((const DWORD*)awKey, 0) : NULL;
    if (!pWicket)
    {
        BSAssertFail();
        return;
    }
    if (pWicket->m_Param.m_b4 == 8)
        GetSingleton_CSiegeFortressMgr()->CloseDungeon(pWicket->m_Param.m_dw8);
    pLayer->m_dw6C = 1;
    GObjUserMap* pUsers = pLayer->GetUsers();
    if (!pUsers->size())
    {
        if (pWorld->IsOnThisServer() != 1)
            return;
        CMsg* pNotice = g_pBSNet->AllocMsg(FALSE);
        pNotice->SetOpcode(0x7C14);
        BYTE byKind = 3;
        DWORD dwWorldID = (WORD)pLayer->m_dwWorldID;
        DWORD dwLayerID = pLayer->m_wLayerID;
        pNotice->WriteBytes(&byKind, 1);
        pNotice->WriteBytes(&dwWorldID, 2);
        pNotice->WriteBytes(&dwLayerID, 2);
        CMainProcess::SendToShardManager(pNotice);
        return;
    }
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pObj = it->second;
        if (!pObj)
            continue;
        GOBJ_POSITION pos;
        if (pObj->GetWorldID(&pos)->wGameWorldID != awKey[0])
            continue;
        if (pObj->GetWorldID(&pos)->wRegionID != awKey[1])
            continue;
        WORD awReturn[2];
        awReturn[0] = (WORD)((CInstancePC*)pObj->m_pRecord)->WorldID;
        awReturn[1] = 1;
        Sub5F7520((CGObjPC*)pObj, (const DWORD*)awReturn);
    }
}


// sub_5F7520: the world's answer is compared as a WORD; the box office's byte decides 1 / 9.
WORD CGameWorldMgr::Sub5F7520(CGObjPC* pPC, const DWORD* pdwKey)
{
    const WORD* pwKey = (const WORD*)pdwKey;
    if (!pwKey[0] || !pwKey[1])
        return 8;
    CGameWorld* pWorld = FindWorld(pwKey[0]);
    if (!pWorld)
        return 6;
    WORD wResult = (WORD)pWorld->CheckEnter(pPC, pwKey[1]);
    if (wResult != 1)
        return wResult;
    return GetBoxOffice()->EnterWicket(pPC, pdwKey, -1) ? 1 : 9;
}

// sub_5F7580: the key is the stack DWORD {1, 1}; the object's position (slot 5) is compared as
// one DWORD.
WORD CGameWorldMgr::LeaveWorld(CGObj* pObj)
{
    if (!pObj)
        return 2;
    DWORD dwKey;
    ((WORD*)&dwKey)[0] = 1;
    ((WORD*)&dwKey)[1] = 1;
    GOBJ_POSITION pos;
    if (*(DWORD*)pObj->GetWorldID(&pos) == dwKey)
        return 6;
    pObj->RaiseEvent2(27, 0, NULL);
    return Sub5F7520((CGObjPC*)pObj, &dwKey);
}

// sub_5F75F0
BYTE CGameWorldMgr::Sub5F75F0(const WORD* pwKey)
{
    CGameWorld* pWorld = FindWorld(pwKey[0]);
    if (!pWorld || !pWorld->GetLayer(pwKey[1]))
        return 6;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C16);
    BYTE byType = 2;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(pwKey, 4);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_5F82D0: the binary would write through the NULL result of a failed operator new.
int CGameWorldMgr::RequestCreateWorld(CGObjPC* pPC, DWORD dwWorldID,
                                      const sGameWorldCreateParam* pParam)
{
    trs_sm_gameworldjob* pJob = new trs_sm_gameworldjob(pPC->m_dwGameID);
    pJob->m_byQueryType = 1;
    pJob->m_dwRequester = pPC->GetJID();
    pJob->m_dwParam1 = dwWorldID;
    pJob->m_dwParam2 = (DWORD_PTR)pParam;
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult != 1)
    {
        pJob->OnFailure(2);
        delete pJob;
        return 0;
    }
    return nResult;
}

// sub_5F8550: only the game world question (query type 7) is known; its answer goes to the box
// office (slot 10: the wicket of the world key +24 gets the answer of the target +30).
void CGameWorldMgr::OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer)
{
    if (pJob->m_byQueryType == 7)
    {
        GetBoxOffice()->OnAnswer(pJob->m_dwTarget, (DWORD)pJob->m_dwSubjectID, byAnswer);
        return;
    }
    BSAssertFail();
    NetEngineLog(0x2000001, "Unknown GameWorld QueryType! TYPE[%d]", pJob->m_byQueryType);
}

// ---------------------------------------------------------------------------------------------
// Chunk 93: the answers of AQ_GameWorld and trs_sm_gameworldjob, CanReturnTo and Broadcast

// sub_5F7660
void CGameWorldMgr::OnQueryDone(AQ_GameWorld* pJob, BOOL bSucceeded)
{
    if (!pJob)
        BSAssertFail();
    if (bSucceeded == TRUE)
        OnGameWorldQueryDone(pJob);
    else
        OnGameWorldQueryFailed(pJob);
}

// sub_5F7690: the record of the job is the ticket of the box office (WICKET_TICKET is the
// layout of CCharInstanceGameWorldData).
void CGameWorldMgr::OnGameWorldQueryDone(AQ_GameWorld* pJob)
{
    if (pJob->m_nKind == 0)
    {
        m_BoxOffice.OnTicketCreated(pJob->m_dwJID, &pJob->m_Record);
        return;
    }
    if (pJob->m_nKind != 1)
    {
        BSAssertFail();
        return;
    }
    WORD wLayerID = (WORD)pJob->m_Record.LayerID;
    WORD wWorldID = (WORD)pJob->m_Record.WorldID;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    m_BoxOffice.Slot09(pJob->m_dwJID, MAKELONG(wWorldID, wLayerID));
}

// sub_5F7700: the kind is compared unsigned.
void CGameWorldMgr::OnGameWorldQueryFailed(AQ_GameWorld* pJob)
{
    if ((DWORD)pJob->m_nKind > 1)
    {
        BSAssertFail();
        return;
    }
    BSAssertFail();
    LogPrintf(0x2000001, "Async GameWorldQuery failed!!! TYPE[%d] RequestorJID[%d]",
              pJob->m_nKind, pJob->m_dwJID);
}

// sub_5F83B0
void CGameWorldMgr::OnJobResult(trs_sm_gameworldjob* pJob, CMsg* pMsg)
{
    if (pJob->m_byQueryType != 1)
    {
        BSAssertFail();
        return;
    }
    OnCreateWorldResult(pJob, pMsg);
}

// sub_5F83D0: both DWORDs of the answer go into the same local (unused); the world / layer
// DWORD is built before the manager is asserted.
void CGameWorldMgr::OnCreateWorldResult(trs_sm_gameworldjob* pJob, CMsg* pMsg)
{
    WORD wLayerID;
    DWORD dwValue;
    *pMsg >> wLayerID;
    *pMsg >> dwValue;
    *pMsg >> dwValue;
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    WORD wWorldID = (WORD)pJob->m_dwParam1;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldLayer = MAKELONG(wWorldID, wLayerID);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(wWorldID);
    if (!pWorld)
    {
        LogPrintf(0x2000001, "Confirmed GameWorld is not exists!! what's going on!! GAMEWORLDID[%d]",
                  wWorldID);
        return;
    }
    if (!pWorld->GetLayer(wLayerID))
    {
        LogPrintf(0x2000001,
                  "Confirmed GameWorld Layer is not exists!! what's going on!! GAMEWORLDID[%d] "
                  "LAYER[%d]",
                  wWorldID, wLayerID);
        BSAssertFail();
        return;
    }
    BYTE byEvent = pJob->m_Param.m_b24;
    if (byEvent)
        pPC->RaiseEvent2(byEvent, 0, (void*)(DWORD_PTR)dwWorldLayer);
}

// sub_5F8510
void CGameWorldMgr::OnTrsFailed(transaction* pJob)
{
    if (pJob->m_wOpcode != 0xBC14)
        BSAssertFail();
    if (((trs_wait_response*)pJob)->m_byQueryType == 1)
        OnCreateWorldFailed(pJob);
    else
        BSAssertFail();
}

// sub_5F8540
void CGameWorldMgr::OnCreateWorldFailed(transaction* pJob)
{
    if (pJob->m_wOpcode != 0xBC14)
        BSAssertFail();
}

// sub_5F85A0: the find is STL_tree_LowerBound_3; the size is compared unsigned.
BOOL CGameWorldMgr::CanReturnTo(DWORD dwWorldID)
{
    WORD wWorldID = (WORD)dwWorldID;
    if (!wWorldID || (DWORD)wWorldID > m_mapWorld.size())
    {
        BSAssertFail();
        return FALSE;
    }
    WorldMap::iterator it = m_mapWorld.find(wWorldID);
    if (it == m_mapWorld.end())
    {
        BSAssertFail();
        return FALSE;
    }
    return it->second->GetRefRow()->Type == 0;
}

// sub_5F8620
void CGameWorldMgr::Broadcast(CMsg* pMsg)
{
    for (WorldMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        CGameWorld* pWorld = it->second;
        if (!pWorld)
            BSAssertFail();
        pWorld->SendToAll(pMsg);
    }
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// Chunk 75: the destructor, the trigger lookups and the trigger notice

// sub_5F5AC0: in the binary g_pGameWorldMgr is cleared after the members are destroyed; here
// the member destructors run after the body.
CGameWorldMgr::~CGameWorldMgr()
{
    DeleteWorlds();
}

// sub_5F6CC0
void CGameWorldMgr::DeleteWorlds()
{
    for (WorldMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        CGameWorld* pWorld = it->second;
        if (pWorld)
        {
            pWorld->Release();
            delete pWorld;
        }
    }
    m_mapWorld.clear();
}

// sub_5F98D0
CGameTrigger* CGameWorldMgr::FindTrigger(DWORD dwWorldLayer, DWORD dwTriggerID)
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
        return NULL;
    CGameWorldLayer* pLayer = pWorld->GetLayer(HIWORD(dwWorldLayer));
    if (!pLayer)
        return NULL;
    return pLayer->FindTrigger(dwTriggerID);
}

// sub_5F9860
CGameTriggerVariable* CGameWorldMgr::FindTriggerVariable(DWORD dwWorldLayer,
                                                         const std::string* pName,
                                                         const std::string* pScope,
                                                         DWORD dwTriggerID)
{
    CGameWorld* pWorld = FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
        return NULL;
    return pWorld->FindTriggerVariable(HIWORD(dwWorldLayer), pName, pScope, dwTriggerID);
}

// NoOp_8 (0x5F9910)
int CGameWorldMgr::IsUniqueSpawnMsgControlled(WORD wWorldID)
{
    CGameWorld* pWorld = FindWorld(wWorldID);
    if (!pWorld)
        return 0;
    return pWorld->IsUniqueSpawnMsgControlled();
}

// NoOp_9 (0x5F9930, chunk 94)
int CGameWorldMgr::IsNoSpawnOverMaxLevel(WORD wWorldID)
{
    CGameWorld* pWorld = FindWorld(wWorldID);
    if (!pWorld)
        return 0;
    return pWorld->IsNoSpawnOverMaxLevel();
}

namespace
{

// The notice of SendNoticeToUsers: 0x300C {WORD 0x0C1C, type, text}.
void SendUserNotice(CGObj* pObj, BYTE byType, const std::string* pText)
{
    CMsg* pMsg = pObj->AllocMsgForPeer(0x300C);
    WORD wKind = 0x0C1C;
    pMsg->WriteBytes(&wKind, 2);
    pMsg->WriteBytes(&byType, 1);
    *pMsg << *pText;
    pObj->SendMsgToPeer(pMsg);
}

}  // namespace

// sub_5F9450
int CGameWorldMgr::SendNoticeToUsers(const WORD* pwWorldKey, DWORD dwID,
                                     const std::string* pText, int nMode, BYTE byType)
{
    CGameWorld* pWorld = FindWorld(pwWorldKey[0]);
    if (!pWorld)
        return 0;
    CGameWorldLayer* pLayer = pWorld->GetLayer(pwWorldKey[1]);
    if (!pLayer)
        return 0;
    GObjUserMap* pUsers = pLayer->GetUsers();
    DWORD dwUserCount = (DWORD)pUsers->size();
    if (!dwUserCount)
        return 0;
    CGObj* pPicked = NULL;
    switch (nMode)
    {
    case 1:
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
        {
            CGObj* pObj = it->second;
            if (pObj && pObj->IsPC() == 1)
                SendUserNotice(pObj, byType, pText);
        }
        return 1;
    case 2:
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
        {
            CGObj* pObj = it->second;
            if (pObj && pObj->IsPC() == 1 && ((CGObjPC*)pObj)->IsPartyMaster())
                SendUserNotice(pObj, byType, pText);
        }
        return 1;
    case 3:
    {
        DWORD dwPick = rand() % dwUserCount;
        DWORD dwIndex = 0;
        for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it, ++dwIndex)
        {
            if (dwIndex == dwPick)
                pPicked = it->second;
        }
        break;
    }
    case 4:
    {
        GObjUserMap::iterator it = pUsers->find(dwID);
        if (it == pUsers->end())
            return 1;
        pPicked = it->second;
        break;
    }
    default:
        BSAssertFail();
        return 0;
    }
    if (!pPicked)
        return 0;
    if (pPicked->IsPC() == 1)
        SendUserNotice(pPicked, byType, pText);
    return 1;
}

// sub_5F9750
int CGameWorldMgr::ToTargetMode(const std::string* pTarget)
{
    static const char* const s_apszTarget[4] =
    {
        "TARGET_PLAYER_ALL", "TARGET_PLAYER_PARTY_MASTER", "TARGET_PLAYER_RANDOM",
        "TARGET_PLAYER_EVENT_USER"
    };
    for (int i = 0; i < 4; ++i)
    {
        const char* pszTarget = pTarget->c_str();
        if (CompareStringA(0x400, 0, pszTarget, lstrlenA(pszTarget), s_apszTarget[i],
                           lstrlenA(s_apszTarget[i])) == CSTR_EQUAL)
        {
            return i + 1;
        }
    }
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Chunk 108: the construction, the game world instances and the shard manager's 0x3C15

// 0xD6A9A4 (set by the constructor sub_5F5950, cleared by sub_5F5AC0).

// 0xD0B380: sub_5F5950 is its dynamic initializer.
CGameWorldMgr g_GameWorldMgr;

// sub_5F5950: the members are built after g_pGameWorldMgr is set (the maps, the hash map, the
// box office sub_602E30, the map +0x48); nothing reads them in between.
CGameWorldMgr::CGameWorldMgr()
{
}

namespace
{

// The first six code names of sub_5F5B60: CompareStringA with the user locale, case and kana
// ignored, the lengths by lstrlenA.
BOOL IsWorldCodeName(const std::string& strCodeName, const char* pszName)
{
    const char* psz = strCodeName.c_str();
    return CompareStringA(0x400, 0x10001, psz, lstrlenA(psz), pszName, lstrlenA(pszName))
           == CSTR_EQUAL;
}

// The arena test of sub_5F5B60: the arena worlds of the area name belong to this server when
// the area's associated server is this one.
BOOL IsArenaOfThisServer(const char* pszAreaName)
{
    std::string strArea(pszAreaName);
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    BYTE byServer = (BYTE)pRefData->FindAssocServerByAreaName(strArea);   // sub_5FBA80
    return g_pSelfBody->wID == CGame::GetGameServerIDByIndex(byServer);
}

} // namespace

// sub_5F5B60 (__stdcall manager): one game world and one world context controller per
// _RefGame_World row, by its code name. INS_DEFAULT a CGameWorld_Default, the fortresses a
// CGameWorld_Siege, the Qin-Shi floors 5 / 6, the flag event, the Roc worlds and the arenas
// their own worlds (the arenas of this server also go to the map +0x48); any other world is
// a CGameWorld_Normalize_A for GAME_WORLD_NORMALIZE_TYPE "GAME_WORLD_NORMALIZE_TYPE_A" (its
// slot 55 and the controller's slot 2 run here), a plain CGameWorld without the parameter.
// A world with REF_SIEGE_FORTRESS and REF_REGION_BIND_ASSOC_SERVER gets its fortress (slot 59;
// asserted without one). Then slot 1, the map +0x04 (an ID there already asserts, 0) and the
// code name map +0x10. 1 when the box office's slot 1 says so (else asserted, 0).
BYTE CGameWorldMgr::Initialize()
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    CReferenceData* pRefData = (CReferenceData*)g_pGameReferenceData;
    CReferenceData::RefGameWorldMap& mapRef = pRefData->m_mapGameWorld;
    CReferenceData::RefGameWorldMap::iterator itRef = mapRef.begin();
    DWORD dwCount = (DWORD)mapRef.size();
    for (DWORD i = 0; i < dwCount; ++i, ++itRef)
    {
        const RefGameWorld* pRef = itRef->second;
        const std::string& strCodeName = pRef->WorldCodeName128;
        const char* pszCodeName = strCodeName.c_str();
        CGameWorld* pWorld = NULL;
        CWorldContextController* pController = NULL;
        if (IsWorldCodeName(strCodeName, "INS_DEFAULT"))
        {
            pWorld = new CGameWorld_Default;
            pController = new CDefaultWorldContextController;
        }
        else if (IsWorldCodeName(strCodeName, "INS_FORT_JA")
                 || IsWorldCodeName(strCodeName, "INS_FORT_DW")
                 || IsWorldCodeName(strCodeName, "INS_FORT_HT")
                 || IsWorldCodeName(strCodeName, "INS_FORT_CT")
                 || IsWorldCodeName(strCodeName, "INS_FORT_SK")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_FORT_BJ")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_FORT_HM")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_FORT_ER"))
        {
            pWorld = new CGameWorld_Siege;
            pController = new CSiegeWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_QNO_RM_OLDWOMAN_6")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_QNO_EU_EASTEU_21")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_QNO_EU_IVY_3")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_QNO_CA_GORIA_7"))
        {
            pWorld = new CGameWorld;
            pController = new CInstanceWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_QINSHI_FLOOR_5"))
        {
            pWorld = new CGameWorld_Chins_Floor5;
            pController = new CInstanceWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_QINSHI_FLOOR_6"))
        {
            pWorld = new CGameWorld_Chins_Floor6;
            pController = new CInstanceWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_EVENT_RANDOMMATCH"))
        {
            pWorld = new CGameWorld_Flag;
            pController = new CFlagWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_ROC_TOP"))
        {
            pWorld = new CGameWorld_RocTop;
            pController = new CInstanceWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_ROC_FRONT"))
        {
            pWorld = new CGameWorld_RocFront;
            pController = new CInstanceWorldContextController;
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_ARENA_SCORE_8")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_ARENA_SCORE_16")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_ARENA_SCORE_32"))
        {
            pWorld = new CGameWorld_BattleArena;
            pController = new CBattleArenaContextController;
            if (IsArenaOfThisServer("ARENA_SCORE"))
                m_map48.insert(WorldMap48::value_type((DWORD)pRef->ID, pWorld));  // sub_5F9C40
        }
        else if (!Util_StrCmpNoCase(pszCodeName, "INS_ARENA_FLAG_8")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_ARENA_FLAG_16")
                 || !Util_StrCmpNoCase(pszCodeName, "INS_ARENA_FLAG_32"))
        {
            pWorld = new CGameWorld_BattleArena;
            pController = new CBattleArenaContextController;
            if (IsArenaOfThisServer("ARENA_FLAG"))
                m_map48.insert(WorldMap48::value_type((DWORD)pRef->ID, pWorld));  // sub_5F9C40
        }
        else
        {
            std::string strType("");
            if (GetSingleton_CGameReferenceData()->GetParamString("GAME_WORLD_NORMALIZE_TYPE",
                                                                  pRef->ConfigGroupCodeName128,
                                                                  strType) == 1)
            {
                // Another normalize type is logged and the row skipped.
                if (!Util_StrCmpNoCase(strType.c_str(), "GAME_WORLD_NORMALIZE_TYPE_A"))
                {
                    CGameWorld_Normalize_A* pNormal = new CGameWorld_Normalize_A;
                    CDataDrivenWCC_NormalizeA* pNormalController = new CDataDrivenWCC_NormalizeA;
                    pWorld = pNormal;
                    pController = pNormalController;
                    pNormal->LoadParams(pRef);
                    if (!pNormalController->Init((WORD)pRef->ID))
                    {
                        LogPrintf(0x2000001,
                                  "It has been failed to initialize World Context Controller "
                                  "(World : %s)",
                                  pszCodeName);
                    }
                }
                else
                {
                    LogPrintf(0x2000001, "Unknown GAME_WORLD_NORMALIZE_TYPE [%s] (World : %s)",
                              strType.c_str(), pszCodeName);
                    BSAssertFail();
                    continue;
                }
            }
            else
            {
                pWorld = new CGameWorld;
                pController = new CInstanceWorldContextController;
            }
        }

        pWorld->SetWorldContextController(pController);
        DWORD dwFortressID = 0;
        int nAssocServer = 0;
        std::string strFortress("", (size_t)0);
        std::string strAssoc("", (size_t)0);
        if (!g_pGameReferenceData)
            BSAssertFail();
        if (g_pGameReferenceData->GetParamString("REF_SIEGE_FORTRESS", pRef->ConfigGroupCodeName128,
                                                 strFortress) == 1)
        {
            if (!g_pGameReferenceData)
                BSAssertFail();
            dwFortressID = g_pGameReferenceData->FindFortressID(strFortress);
        }
        if (!g_pGameReferenceData)
            BSAssertFail();
        if (g_pGameReferenceData->GetParamString("REF_REGION_BIND_ASSOC_SERVER",
                                                 pRef->ConfigGroupCodeName128, strAssoc) == 1)
        {
            if (!g_pGameReferenceData)
                BSAssertFail();
            nAssocServer = ((CReferenceData*)g_pGameReferenceData)
                               ->FindAssocServerByAreaName(strAssoc);         // sub_5FBA80
        }
        if (dwFortressID && nAssocServer)
        {
            if (!g_pSiegeFortressMgr)
                BSAssertFail();
            CSiegeFortress* pFortress = g_pSiegeFortressMgr->FindFortress(dwFortressID);
            if (pFortress)
            {
                // Slot 59 is only in the vftable of CGameWorld_Siege.
                CGameWorld_Siege* pSiege = static_cast<CGameWorld_Siege*>(pWorld);
                pSiege->SetFortress(pFortress);
                pFortress->SetWorldAndServer((WORD)pRef->ID, (DWORD)nAssocServer);
                pSiege->ResetTimers();
            }
            else
            {
                BSAssertFail();
            }
        }
        pWorld->Init(pRef);
        if (m_mapWorld.find((DWORD)pRef->ID) != m_mapWorld.end())     // STL_tree_LowerBound_3
        {
            BSAssertFail();
            return 0;
        }
        m_mapWorld.insert(WorldMap::value_type((DWORD)pRef->ID, pWorld));      // sub_5F9C40
        m_hashWorldByCodeName.insert(WorldByCodeNameMap::value_type(strCodeName, pWorld));
    }
    if (m_BoxOffice.Slot01())
        return 1;
    BSAssertFail();
    return 0;
}

// sub_5F6E20 (no manager: g_pGameWorldMgr is asserted and used).
BOOL CGameWorldMgr::IsInstanceDataOpen(CCharInstanceGameWorldData* pData)
{
    if (!pData)
    {
        BSAssertFail();
        return FALSE;
    }
    WORD wWorldID = (WORD)pData->WorldID;
    WORD wLayerID = (WORD)pData->LayerID;
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(wWorldID);
    if (!pWorld)
        return FALSE;
    CGameWorldLayer* pLayer = pWorld->GetLayer(wLayerID);
    if (!pLayer)
        return FALSE;
    DWORD dwOpened = 0;
    RefObj_PackTypeID(dwOpened, (const WORD*)&pData->OpenedTime);
    return pLayer->m_dw14 == dwOpened;
}

// sub_5F7440 (player in ecx, manager in edx, key and parameters pushed). The key {1, 1} is a
// function static (guarded dynamic initializer); its address goes to Sub5F7520.
WORD CGameWorldMgr::CreateInstanceWorld(CGObjChar* pPC, const DWORD* pdwKey,
                                        sGameWorldCreateParam* pParam)
{
    if (!pPC)
        return 2;
    CGameWorld* pWorld = FindWorld(*(const WORD*)pdwKey);
    if (!pWorld)
        return 6;
    static DWORD s_dwDefaultKey = MAKELONG(1, 1);                          // 0xD6DDA0
    if (*pdwKey == s_dwDefaultKey)
        return Sub5F7520(static_cast<CGObjPC*>(pPC), &s_dwDefaultKey);
    if (!pWorld->HasFreeLayerSlot())
        return 7;
    return RequestCreateWorld(static_cast<CGObjPC*>(pPC), *(const WORD*)pdwKey, pParam) ? 1 : 2;
}

// sub_5F9890 (world / layer pushed, type in ebx, argument in esi; the manager singleton is
// asserted and used): the trigger events of the type in the layer (sub_5F3210). Nothing without
// the world or the layer. eax: FireEvents' (void here).
void CGameWorldMgr::FireTriggerEvent(DWORD dwWorldLayer, const DWORD* pdwType,
                                     CGameEventArg* pArg)
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
        return;
    CGameWorldLayer* pLayer = pWorld->GetLayer(HIWORD(dwWorldLayer));
    if (!pLayer)
        return;
    pLayer->FireTriggerEvents(pdwType, pArg);
}

// sub_5F9A20 (name in ecx; world / layer, JID pushed; the manager singleton is asserted and
// used): the trigger of the code name in the layer runs its actions with type 3 and {world /
// layer, JID}. 1; 0 without the world, the layer or the trigger.
int CGameWorldMgr::RunTriggerByCodeName(const std::string* pName, DWORD dwWorldLayer,
                                        DWORD dwJID)
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(LOWORD(dwWorldLayer));
    if (!pWorld)
        return 0;
    CGameWorldLayer* pLayer = pWorld->GetLayer(HIWORD(dwWorldLayer));
    if (!pLayer)
        return 0;
    CGameTrigger* pTrigger = pLayer->FindTriggerByCodeName(pName);
    if (!pTrigger)
        return 0;
    DWORD dwType = 3;
    CGameEventArg arg;
    arg.WriteDWORD(dwWorldLayer);
    arg.WriteDWORD(dwJID);
    pTrigger->RunActions(&arg, &dwType);
    return 1;
}

// sub_5F7B50 (manager in ebx, packet in esi; the jobs of kind 1 and 2 are the bodies 0x5F7BD0 /
// 0x5F7FA0 the dispatcher jumps to). Kind 1 {WORD world, WORD layer, DWORD instance, DWORD +14,
// the create parameters}: the layer is made (slot 13), its wicket opened (box office slot 4; a
// refusal is logged), the event zones created, a public world gets its instance (the world and
// the layer at +2C / +30) and the triggers of the layer get event 0x10101 {world / layer, the
// first DWORD of the parameters, instance}. Kind 2 {WORD world, WORD layer}: the public
// instance goes, a siege dungeon wicket closes the fortress dungeon and the layer closes (slot
// 17; its wicket is deleted on 1). Kind 3: OnCloseLayer. Every failure is asserted.
void CGameWorldMgr::OnMsg3C15(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 1:
    {
        WORD awKey[2];
        awKey[0] = 1;
        awKey[1] = 1;
        DWORD dwInstanceID;
        DWORD dw14 = 0;
        *pMsg >> awKey[0];
        *pMsg >> awKey[1];
        *pMsg >> dwInstanceID;
        *pMsg >> dw14;
        sGameWorldCreateParam param;
        param.ReadFromMsg(pMsg);                                            // sub_5FB740
        CGameWorld* pWorld = FindWorld(awKey[0]);
        if (!pWorld)
        {
            BSAssertFail();
            return;
        }
        BYTE byResult = 1;
        CGameWorldLayer* pLayer = pWorld->CreateLayer(dwInstanceID, awKey[1], &dw14, &param,
                                                      &byResult);
        if (byResult != 1 || !pLayer)
        {
            BSAssertFail();
            return;
        }
        if (awKey[0] == 0xFFFF)
            BSAssertFail();
        DWORD dwWorldLayer = MAKELONG(awKey[0], awKey[1]);
        if (!g_pGame)
            BSAssertFail();
        g_pGame->ExpelObjectsOfWorld(&dwWorldLayer);                        // sub_4181D0
        if (!m_BoxOffice.CreateWicket((const DWORD*)awKey, dwInstanceID, &param))
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Create Wicket Failed!!! WORDID(%d,%d)", awKey[0], awKey[1]);
            return;
        }
        pLayer->CreateEventZoneObjects();
        if (pWorld->m_dw3C == 1)
        {
            CPublicInstance* pInstance =
                GetSingleton_CPublicInstanceWorldMgr()->Create((const DWORD*)awKey);
            if (!pInstance)
            {
                BSAssertFail();
                LogPrintf(0x2000000, "New instance failed!! that the.. world_id(%d, %d)",
                          awKey[0], awKey[1]);
                return;
            }
            pInstance->m_pWorld = pWorld;
            pInstance->m_pLayer = pLayer;
        }
        DWORD dwType = 0x10101;
        CGameEventArg arg;
        arg.WriteDWORD(*(const DWORD*)awKey);
        arg.WriteDWORD(*(const DWORD*)&param);
        arg.WriteDWORD(dwInstanceID);
        GetSingleton_CGameWorldMgr();
        FireTriggerEvent(*(const DWORD*)awKey, &dwType, &arg);
        break;
    }
    case 2:
    {
        WORD wWorldID;
        WORD wLayerID;
        *pMsg >> wWorldID;
        *pMsg >> wLayerID;
        if (wWorldID == 0xFFFF)
            BSAssertFail();
        WORD awKey[2];
        awKey[0] = wWorldID;
        awKey[1] = wLayerID;
        CGameWorld* pWorld = FindWorld(wWorldID);
        if (!pWorld)
        {
            BSAssertFail();
            return;
        }
        if (pWorld->m_dw3C == 1)
        {
            if (!g_pPublicInstanceWorldMgr)
                BSAssertFail();
            g_pPublicInstanceWorldMgr->Remove((const DWORD*)awKey);         // sub_606D30
        }
        CWicket* pWicket = m_BoxOffice.FindWicket((const DWORD*)awKey, 0);
        if (!pWicket)
        {
            BSAssertFail();
            return;
        }
        if (pWicket->m_Param.m_b4 == 8)
        {
            if (!g_pSiegeFortressMgr)
                BSAssertFail();
            g_pSiegeFortressMgr->CloseDungeon(pWicket->m_Param.m_dw8);
        }
        if (pWorld->CloseLayer(awKey[1]) != 1)
        {
            BSAssertFail();
            return;
        }
        m_BoxOffice.DeleteWicket((const DWORD*)awKey);
        break;
    }
    case 3:
        OnCloseLayer(pMsg);
        break;
    default:
        BSAssertFail();
        LogPrintf(0x2000001, "Unknow GameWorldJobNM [%d]", byKind);
        break;
    }
}
