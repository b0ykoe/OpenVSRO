#include "SR_GameServer/Game.h"
#include "ServerCommon/RefDataTeleport.h"

#include "ServerFramework/MonitorGraph.h"          // MonitorGraph_AddCounterLocked

#include "ServerFramework/ServerApp.h"             // g_dwServerDumpFlags

#include "ServerFramework/ServerConfig.h"          // g_ServerGlobals

#include "SR_GameServer/GEventDaemon.h"        // CClassLink<CGEventDaemon>
#include "SR_GameServer/GSkillObject.h"        // CClassLink<CGSkillObject>

#include "SR_GameServer/GObjPCProvidedB.h"    // g_PCDataBuffer / g_GuildDataBuffer

#include <algorithm>
#include <direct.h>
#include <stdio.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_GameServer/TrijobMgr.h"            // GameInit_60C6C0
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/ServerEvent_Middleman.h"
#ifndef OPENVSRO_NO_UI
#include "SR_GameServer/DisplayWindow.h"             // CDisplayWindow::DrawFrame
#endif
#include "SR_GameServer/UserMsgDumpMgr.h"            // g_pSuspectUserManager
#include "SR_GameServer/WorldMap.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/TrainingCamp.h"        // CTrainingCampManager::Load / Clear
#include "SR_GameServer/Vote.h"                // CVoteManager::OnShardMsg
#include "SR_GameServer/MessengerMgr.h"        // CMessengerMgr::OnShardMsg
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GPackageItem.h"

#include <string>
#include "BSLib/Util/TimeSpan.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GameSJ_TempleOfSelkisAndNeithGate.h"   // CGame_ScheduleExecutor::OnMsg34FE

#include "SR_GameServer/AssociationReputationMgr.h"
#include <list>
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GObjPC.h"              // CGObjChar::m_SkillBlock
#include "SR_GameServer/Lobby.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/SiegeFortressCommon.h"      // CSiegeFortressMgr::HasActiveStruct
#include "ServerFramework/CertArch.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjStruct.h"          // AttachTeleportByCodeName
#include "SR_GameServer/PublicInstance.h"
#include <math.h>
#include <stdarg.h>
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GameTime.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/SiegeFortressMgr.h"       // CSiegeFortressMgr::OnShardMsg
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/GItemExpendable.h"      // CTimedJobManager::HasJobWithID
#include "SR_GameServer/DataDrivenGameWorld.h" // CDataDrivenGameWorld::AddLayerObject
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/QuestManager.h"
#include "SR_GameServer/Region.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/ShopAppFactory.h"         // CGShopFactory, CShopAppGroup
#include "SR_GameServer/Party.h"                 // CPartyManager::RejoinParty
#include <strsafe.h>
#include "SR_GameServer/GObjNPCNPC.h"
#include "SR_GameServer/WhisperManager.h"
#include "SR_GameServer/GParamKeeper.h"          // g_mapParamDef
#include "BSLib/DB/Database.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"
#include "ServerCommon/GMLevelManager.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/OverlappedJobMgr.h"

// The packets of the shard manager CGame::OnUnhandledMsg passes to free handlers: the relay to
// the players' clients, the time and the notices of the shard, the GM answers and the events.

// The objects of the game world: the entry of a player, the removal of an object, the items on
// the ground and the save queries of the shutdown.

// The cords of the game server to its peers, the game servers of the shard that come and go
// and the timer jobs of the game.

// The packets of the game world: the shard manager's notices, the managers' answers and the
// players' commands (the rest goes to the command dispatcher).

// The instance worlds of the shard manager's packets: the gate of Chin's tomb, the monsters of
// the default instance and the teleports of the temple.

// ---------------------------------------------------------------------------------------------
// The lookups of the game world (CGame, g_pGame) and of the object factory

// The monitor values (defined below, with the 1 s job and the update timings).
extern DWORD g_dwQueryCountShown;
extern DWORD g_dwUpdateAverage;
extern DWORD g_dwMsgAverage;

// The GM commands the shard manager passes on (0x780B): {DWORD, DWORD JID of the GM, WORD
// command, arguments}. The answer 0xB80B {DWORD, JID, command, result} goes back for the
// commands 1, 8 and 31 when they found their target; every command with a log text is written
// to the GM's command log.

namespace
{

const char* const GAME_FATAL_LOG_FILE = "very_fatal_log.txt";

void WriteFatalLogPumpNetMsg()
{
    FILE* pFile = NULL;
    if (fopen_s(&pFile, GAME_FATAL_LOG_FILE, "a") == 0)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fprintf(pFile, "[PumpNetMsg] %04d-%02d-%02d %02d:%02d:%02d Latest Updated TID (%d) / "
                       "Latest Processed Msg ID: %x \r\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                g_dwLatestUpdatedTID, g_dwLatestProcessedMsgID);
        fclose(pFile);
    }
}

void WriteFatalLogUpdate()
{
    FILE* pFile = NULL;
    if (fopen_s(&pFile, GAME_FATAL_LOG_FILE, "a") == 0)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fprintf(pFile, "[Update] %04d-%02d-%02d %02d:%02d:%02d Latest Updated TID (%d), "
                       "Codename(%s) \r\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                g_dwLatestUpdatedTID, g_pszLatestCodename ? g_pszLatestCodename : "");
        fclose(pFile);
    }
}

// The start-up buffers: at least nSize bytes, both positions 0.
void ReserveGameBuffer(CStreamBuffer* pBuffer, int nSize)
{
    if (pBuffer->m_nCapacity < nSize)
    {
        if (pBuffer->m_pBuffer)
        {
            operator delete(pBuffer->m_pBuffer);
            pBuffer->m_pBuffer = NULL;
        }
        pBuffer->m_pBuffer = (BYTE*)operator new(nSize);
        pBuffer->m_nCapacity = nSize;
    }
    if (!pBuffer->m_pBuffer)
        BSAssertFail();
    pBuffer->m_nWritePos = 0;
    pBuffer->m_nReadPos = 0;
}

}  // namespace

// sub_411F90 (TriggeredActor.h; chunk 110). sub_4120A0 is the insert-if-absent of the pair (find
// with the checked iterators, then insert); the key string is built after the value string.
void TriggeredActorStep::SetParam(const char* pszValue, const char* pszKey)
{
    std::string strValue(pszValue);
    std::string strKey(pszKey);
    if (m_mapParam.find(strKey) == m_mapParam.end())
        m_mapParam.insert(ParamMap::value_type(strKey, strValue));
}

// Rewrite helper (GameExtern.h) for the quest scripts: CReferenceData::FindRefObj.
const BYTE* CReferenceData::FindObj(DWORD dwRefObjID)
{
    return (const BYTE*)FindRefObj(dwRefObjID);
}

// Rewrite helper (GameServerExtern.h, LINKGAP pass 3): the region map +4 of the reference data
// (std::map<DWORD, RefRegionRow*> under the CRefOwnerMap wrapper; the same tree).
RefRegionDataMap& CReferenceData::GetRegionMap()
{
    return reinterpret_cast<RefRegionDataMap&>(m_mapRegion);
}

namespace
{

// The monitor callbacks (__cdecl): the value to fValue (+8) of the counter; al 1.
// sub_4122E0
bool ReadObjectCount(MONITOR_COUNTER* pCounter)
{
    pCounter->fValue = (float)(int)GetSingleton_CGame()->m_mapObject.size();
    return true;
}

// 0x412310 (the "DBQuery Count" monitor): the
// count of the last 10 s period, unsigned (fild, + 2^32 when negative).
bool ReadQueryCount(MONITOR_COUNTER* pCounter)
{
    pCounter->fValue = (float)g_dwQueryCountShown;
    return true;
}

// 0x412340
bool ReadUpdateAverage(MONITOR_COUNTER* pCounter)
{
    pCounter->fValue = (float)(int)g_dwUpdateAverage;
    return true;
}

// 0x412350
bool ReadMsgAverage(MONITOR_COUNTER* pCounter)
{
    pCounter->fValue = (float)(int)g_dwMsgAverage;
    return true;
}

MONITOR_COUNTER* NewMonitor(PFN_MONITOR_COUNTER_UPDATE pfnUpdate)
{
    MONITOR_COUNTER* pCounter = new MONITOR_COUNTER;
    pCounter->dwMaxSamples = 0;
    pCounter->dw4 = 0;
    pCounter->fValue = 0.0f;
    pCounter->dwSampleCount = 0;
    pCounter->dwID = 0;
    pCounter->dw14 = 0;
    pCounter->pfnUpdate = pfnUpdate;
    return pCounter;
}

// The unread part of the packet (no room check).
inline void WriteUnread(CMsg* pOut, CMsg* pMsg)
{
    pOut->WriteBytes(pMsg->m_pData + pMsg->m_wReadPos,
                     (WORD)(pMsg->m_wWritePos - pMsg->m_wReadPos));
}

// The relayed error of the instance entry: 0x3D02 {JID, 0xB51A, 2, error} to the shard manager.
void SendInstanceEnterError(DWORD dwJID, WORD wError)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x3D02);
    WORD wOpcode = 0xB51A;
    BYTE byResult = 2;
    pOut->WriteBytes(&dwJID, 4);
    pOut->WriteBytes(&wOpcode, 2);
    pOut->WriteBytes(&byResult, 1);
    pOut->WriteBytes(&wError, 2);
    CMainProcess::SendToShardManager(pOut);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The shop groups (CShopAppFactory, ShopAppFactory.h; CShopAppGroup, ShopApp.h): the bodies of
// 0x4119E0 .. 0x411BC0 lie in this file's range (former item mall placeholders CSilkmall /
// SilkmallItem_*, converted by chunk 79).

// sub_4119E0 (row in eax, group pushed)
void CShopAppGroup::Build(const RefShopGroup* pRef)
{
    m_pRef = pRef;
    for (std::vector<RefShop*>::const_iterator it = pRef->m_vecRefShops.begin();
         it != pRef->m_vecRefShops.end(); ++it)
    {
        CShopApp* pShopApp = CreateShopApp();
        if (!pShopApp)
            BSAssertFail();
        m_vecShopApp.push_back(pShopApp);
        pShopApp->Initialize(this, *it);
    }
}

// sub_411A80 (group in eax)
void CShopAppGroup::LoadShopGoods()
{
    for (std::vector<CShopApp*>::iterator it = m_vecShopApp.begin(); it != m_vecShopApp.end();
         ++it)
        (*it)->LoadGoods();
}

// sub_411B30 (factory in ebx)
void CShopAppFactory::Build()
{
    CReferenceData::RefShopGroupMap& mapGroup =
        GetSingleton_CGameReferenceData()->m_mapShopGroup;
    for (CReferenceData::RefShopGroupMap::iterator it = mapGroup.begin(); it != mapGroup.end();
         ++it)
    {
        const RefShopGroup* pRef = it->second;
        if (!pRef->RefNPCID && !AddGroup(pRef))
        {
            BSAssertFail();
            return;
        }
    }
}

// sub_411BC0 (factory in eax)
CShopAppGroup* CShopAppFactory::AddGroup(const RefShopGroup* pRef)
{
    if (m_mapGroup.find(pRef->ID) != m_mapGroup.end())
        BSAssertFail();
    CShopAppGroup* pGroup = CreateShopAppGroup();
    if (!pGroup)
        return NULL;
    pGroup->Build(pRef);
    pGroup->LoadShopGoods();
    m_mapGroup.insert(std::make_pair((DWORD)pRef->ID, pGroup));
    return pGroup;
}

// sub_4193D0 (packet in edi): {DWORD 0 register / 1 unregister, DWORD count, count JIDs} of
// the suspected users.
static void OnSuspectUsers(CMsg* pMsg)
{
    DWORD dwType = 0;
    pMsg->Read(dwType);
    DWORD dwCount = 0;
    pMsg->Read(dwCount);
    for (DWORD i = 0; i < dwCount; ++i)
    {
        DWORD dwJID = 0;
        pMsg->Read(dwJID);
        if (dwType == 0)
        {
            if (!g_pSuspectUserManager)
                BSAssertFail();
            g_pSuspectUserManager->RegisterUser(dwJID);
            LogPrintf(0x2000000, "Suspected User has been registered JID : %d", dwJID);
        }
        else if (dwType == 1)
        {
            if (!g_pSuspectUserManager)
                BSAssertFail();
            g_pSuspectUserManager->UnregisterUser(dwJID);
            LogPrintf(0x2000000, "Suspected User has been unregistered JID : %d", dwJID);
        }
    }
}

namespace
{

struct GATE_PARAM_NAMES
{
    const char* pszRegion;
    const char* pszX;
    const char* pszY;
    const char* pszZ;
    const char* pszTargetRegion;
    const char* pszTargetX;
    const char* pszTargetY;
    const char* pszTargetZ;
};

const GATE_PARAM_NAMES ENTER_GATE_PARAMS =
{
    "ENTER_GATE_REGION", "ENTER_GATE_X", "ENTER_GATE_Y", "ENTER_GATE_Z",
    "ENTER_GATE_TARGAET_REGION", "ENTER_GATE_TARGAET_X", "ENTER_GATE_TARGAET_Y",
    "ENTER_GATE_TARGAET_Z",
};

const GATE_PARAM_NAMES LEAVE_GATE_PARAMS =
{
    "LEAVE_GATE_REGION", "LEAVE_GATE_X", "LEAVE_GATE_Y", "LEAVE_GATE_Z",
    "LEAVE_GATE_TARGAET_REGION", "LEAVE_GATE_TARGAET_X", "LEAVE_GATE_TARGAET_Y",
    "LEAVE_GATE_TARGAET_Z",
};

// The body of sub_41AF60 / sub_41B0C0: the region is read into an int and stored as a WORD.
BOOL ReadGate(const GATE_PARAM_NAMES& names, GAME_POINT* pTarget, const BYTE* pWorldRef,
              GAME_POINT* pGate)
{
    if (!pWorldRef)
        return FALSE;
    int nRegion = 0;
    const BYTE* pParams = (const BYTE*)&((const RefGameWorld*)pWorldRef)->ConfigGroupCodeName128;
    if (!GetSingleton_CGameReferenceData()->GetParamInt(names.pszRegion, pParams, &nRegion))
        return FALSE;
    pGate->wRegionID = (WORD)nRegion;
    if (!GetSingleton_CGameReferenceData()->GetParamFloat(names.pszX, pParams, &pGate->x))
        return FALSE;
    if (!GetSingleton_CGameReferenceData()->GetParamFloat(names.pszY, pParams, &pGate->y))
        return FALSE;
    if (!GetSingleton_CGameReferenceData()->GetParamFloat(names.pszZ, pParams, &pGate->z))
        return FALSE;
    nRegion = 0;
    if (!GetSingleton_CGameReferenceData()->GetParamInt(names.pszTargetRegion, pParams, &nRegion))
        return FALSE;
    pTarget->wRegionID = (WORD)nRegion;
    if (!GetSingleton_CGameReferenceData()->GetParamFloat(names.pszTargetX, pParams, &pTarget->x))
        return FALSE;
    if (!GetSingleton_CGameReferenceData()->GetParamFloat(names.pszTargetY, pParams, &pTarget->y))
        return FALSE;
    return GetSingleton_CGameReferenceData()->GetParamFloat(names.pszTargetZ, pParams, &pTarget->z) != 0;
}

// StringCchPrintfA_wrap (0x425F70) is a plain StringCchPrintfA; each of the eight calls of the
// command handler tests the result and asserts when it is not 0 (inlined here).
void FormatChecked(char* pszDest, size_t cchDest, const char* pszFormat, ...)
{
    va_list args;
    va_start(args, pszFormat);
    if (StringCchVPrintfA(pszDest, cchDest, pszFormat, args) != S_OK)
        BSAssertFail();
    va_end(args);
}

// The position block of the commands 17 and 18 is a Vector3 (sub_4240A0, CMsg::Read of 12
// bytes).

// sub_4115D0: the place of an object (+0x7C).
GOBJ_PLACE CopyPlace(CGObj* pObj)
{
    return pObj->GetPlace();
}

}  // namespace

// sub_411440 (manager in eax; category, job ID pushed): a job of the category has the job ID.
BOOL CTimedJobManager::HasJobWithID(BYTE byCategory, int nJobID)
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        ITimedJobCommonData* pItem = (*it)->GetRecord();
        if (pItem->GetCategory() == byCategory && pItem->GetJobID() == nJobID)
            return TRUE;
    }
    return FALSE;
}

// sub_411560 (player in esi; category, job ID pushed): 0 without a manager (slot 374), else
// CTimedJobManager::HasJobWithID on it (slot 374 called again).
int CGObjPC::HasTimedJob(int nCategory, DWORD dwJobID)
{
    if (!vf374())
        return 0;
    return vf374()->HasJobWithID((BYTE)nCategory, (int)dwJobID);
}

// sub_4114D0 (manager in eax; category, job ID pushed): the loop of sub_411440; the first job
// of the category with the job ID, NULL when there is none.
CTimedJob* CTimedJobManager::FindJobWithID(BYTE byCategory, int nJobID)
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        ITimedJobCommonData* pItem = (*it)->GetRecord();
        if (pItem->GetCategory() == byCategory && pItem->GetJobID() == nJobID)
            return *it;
    }
    return NULL;
}

// sub_4115A0 (player in esi; job ID pushed): NULL without a manager (slot 374), else
// CTimedJobManager::FindJobWithID of TIMED_JOB_ENTER_WORLD_GROUP on it (slot 374 called again).
CTimedJob* CGObjPC::FindEnterWorldGroupJob(DWORD dwJobID)
{
    if (!vf374())
        return NULL;
    return vf374()->FindJobWithID(TIMED_JOB_ENTER_WORLD_GROUP, (int)dwJobID);
}

// sub_411660 (region in ax, map in ecx; declared in WorldMap.h): find on the regions (+0xC);
// the region, NULL without one.
CRegion* CWorldMap::FindRegion(WORD wRegionID)
{
    RegionMap::iterator it = m_mapRegion.find(wRegionID);
    if (it == m_mapRegion.end())
        return NULL;
    return it->second;
}

// Rewrite helper (GameWorldExtern.h): the byte view of CWorldMap::FindRegion.
const BYTE* GameWorld_FindRegion(void* pRegions, WORD wRegionID)
{
    return (const BYTE*)((CWorldMap*)pRegions)->FindRegion(wRegionID);
}

// sub_411CC0 (manager in eax; CGame::OnShardManagerClosed): the bound layers are emptied, every
// instance is deleted (slot 0 with 1, NULL entries skipped), then the instance map is emptied.
void CPublicInstanceWorldMgr::Clear()
{
    m_mapBoundLayer.clear();
    for (InstanceMap::iterator it = m_mapInstance.begin(); it != m_mapInstance.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapInstance.clear();
}

#pragma warning(push)
#pragma warning(disable: 4355)  // the condition keeps a pointer to its description

GOBJ_SPAWN_INFO::GOBJ_SPAWN_INFO()
    : x(this)
{
    Reset();
}
#pragma warning(pop)

GOBJ_SPAWN_X::GOBJ_SPAWN_X(GOBJ_SPAWN_INFO* pOwnerInfo)
{
    pOwner = pOwnerInfo;
    nKind = -1;
    pfnCheck = NULL;
    setID.clear();
    dwValue = 0;
}

// 0xD6A8E8

// 0xCC3FD4
std::map<WORD, int> g_mapShardGameServerIndex;

// The elapsed time of the main loop not yet given to the timer jobs and to the slow pass.
float g_fGameUpdateElapsed = 0.0f;              // 0xD6A8EC

float g_fGameSlowElapsed = 0.0f;                // 0xD6A8F0

// The 1 s job: milliseconds towards the next second, the query counts (0xCC3F90 / 0xCC3F94).
DWORD g_dwGameSecondElapsed = 0;                // 0xD6A8F4

DWORD g_dwQueryCountSum = 0;                    // 0xCC3F90

DWORD g_dwQueryCountSeconds = 0;                // 0xCC3F94

// The query counts of the last ten 10 s periods (CGame::StoreQueryCounts).
DWORD g_dwQueryCountShown = 0;                  // 0xCC3F98

int   g_nQueryCountSlot = 0;                    // 0xCC3F9C

DWORD g_adwQueryCountHistory[10] = { 0 };       // 0xCC3FA0

// The timings of the object update (the "Game Update" / "Msg Dispatch" monitors).
// The three periods are initialised data of the original (100 passes each); nothing sets them.
GAME_TICK_STAT g_SlowPassStat = { 0, 0, 0, 0, 0, 100, 0 };  // 0xC669AC (average +10: 0xC669BC)

DWORD g_dwUpdateC669C8 = 0;                     // 0xC669C8

DWORD g_dwUpdateStartTick = 0;                  // 0xC669CC

DWORD g_dwUpdateTickSum = 0;                    // 0xC669D0

DWORD g_dwUpdateCount = 0;                      // 0xC669D4

DWORD g_dwUpdateAverage = 0;                    // 0xC669D8

DWORD g_dwUpdateAveragePeriod = 100;            // 0xC669DC

DWORD g_dwUpdateAverageCopy = 0;                // 0xC669E0

DWORD g_dwMsgC669E4 = 0;                        // 0xC669E4

DWORD g_dwMsgStartTick = 0;                     // 0xC669E8

DWORD g_dwMsgTickSum = 0;                       // 0xC669EC

DWORD g_dwMsgCount = 0;                         // 0xC669F0

DWORD g_dwMsgAverage = 0;                       // 0xC669F4

DWORD g_dwMsgAveragePeriod = 100;               // 0xC669F8

DWORD g_dwMsgAverageCopy = 0;                   // 0xC669FC

// 0xC82514 (GameExtern.h)
WORD g_wGameServerIndex = 0;

// 0xC825D4 (GameExtern.h): the queries since the last 1 s pass (InterlockedExchange there).
volatile LONG g_lQueryCount = 0;

// The last object the update reached (GameExtern.h; .bss 0xC825C4 .. 0xC825CC).
DWORD g_dwLatestUpdatedTID = 0;                 // 0xC825C4

DWORD g_dwLatestProcessedMsgID = 0;             // 0xC825C8

const char* g_pszLatestCodename = NULL;         // 0xC825CC

// The data buffers of the player / guild data (GObjPCProvidedB.h): static vftable 0xAE0828 in
// .data, the destructors 0xAD1660 / 0xAD16A0 registered by the initializers 0xACB0D0 / 0xACB0E0.
CStreamBuffer g_PCDataBuffer;                   // 0xC66A00

CStreamBuffer g_GuildDataBuffer;                // 0xC66A14

// ---------------------------------------------------------------------------------------------
// The game server index table

// sub_412360
void CGame::CollectGameServerIDs()
{
    g_mapShardGameServerIndex.clear();
    std::map<WORD, int> mapID;
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (CompareNoCase(pBody->pModule->szName, "SR_GameServer") == CSTR_EQUAL)
            mapID.insert(std::make_pair(pBody->wID, 0));
    }
    int nIndex = 1;
    for (std::map<WORD, int>::iterator it = mapID.begin(); it != mapID.end(); ++it, ++nIndex)
        g_mapShardGameServerIndex.insert(std::make_pair(it->first, nIndex));
}

// sub_412530
BYTE CGame::GetGameServerIndex(WORD wBodyID)
{
    std::map<WORD, int>::iterator it = g_mapShardGameServerIndex.find(wBodyID);
    if (it == g_mapShardGameServerIndex.end())
    {
        BSAssertFail();
        return 0xFF;
    }
    return (BYTE)it->second;
}

// sub_412590
WORD CGame::GetGameServerIDByIndex(BYTE byIndex)
{
    BYTE n = 1;
    for (std::map<WORD, int>::iterator it = g_mapShardGameServerIndex.begin();
         it != g_mapShardGameServerIndex.end(); ++it, ++n)
    {
        if (n == byIndex)
            return it->first;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Construction

CGame::CGame()
    : m_fFrameElapsed(0.0f)
    , m_fFrameTime(0.033333335f)
    , m_nFPS(30)
{
    m_bClosing = 0;
    m_pTownGuard = NULL;
}

CGame::~CGame()
{
    Shutdown();
}

// The class links the update walks (GameExtern.h): the object of a link.
typedef CClassLink<CGObjChar>   CharLink;
typedef CClassLink<CGObjStruct> StructLink;

template <class T>
inline CGObj* LinkedObject(CClassLink<T>* pLink)
{
    return (T*)((BYTE*)pLink - FIELD_OFFSET(T, m_Link));
}

// One of the loops of CGame::UpdateObjects over the objects linked at +0x14C: slot Update, and
// an object in life state 3 is removed.
template <class T>
void UpdateLinkedObjects(CGame* pGame, float fElapsed)
{
    for (CClassLink<T>* pLink = CClassLink<T>::IterFirst(); pLink;
         pLink = CClassLink<T>::IterNext())
    {
        CGObj* pObj = LinkedObject<T>(pLink);
        GObj_Cast(pObj)->Update(fElapsed);
        if (GObj_Cast(pObj)->GetLifeState() == 3)
            pGame->RemoveObject(pObj);
    }
}

// sub_4129F0
void CGame::Shutdown()
{
    m_bClosing = 1;
    m_mapItem.clear();

    std::list<std::string> lstQuery;
    CollectCharDataQueries(&lstQuery);

    for (CharLink* pLink = CharLink::IterFirst(); pLink; pLink = CharLink::IterNext())
    {
        CGObj* pObj = LinkedObject<CGObjChar>(pLink);
        if (!pObj)
            BSAssertFail();
        RemoveObject(pObj);
    }

    // The objects left, one by one until the map is empty (or holds an empty slot).
    while (!m_mapObject.empty())
    {
        GameObjectMap::iterator it = m_mapObject.begin();
        CGObj* pObj = it->second;
        m_mapObject.erase(it);
        if (!pObj)
            break;
        RemoveObject(pObj);
    }

    RunCharDataQueries(&lstQuery);
    g_mapParamDef.clear();                                          // 0x4B40A0
    GetSingleton_CMap()->Clear();
    if (!g_pTrainingCampManager)
        BSAssertFail();
    g_pTrainingCampManager->Clear();
}

// ---------------------------------------------------------------------------------------------
// Objects

// sub_4117E0
BOOL CGame::AddObject(CGObj* pObj, DWORD dwID)
{
    if (FindObject(dwID))
        BSAssertFail();
    if (GObj_Cast(pObj)->IsNPCNPC() == 1)
        m_vecPC.push_back((CGObjPC*)pObj);
    if (FindObject(dwID))
        return FALSE;
    m_mapObject.insert(std::make_pair(dwID, pObj));
    return TRUE;
}

// sub_411780
BOOL CGame::IsGameServerOnline(DWORD dwBodyID)
{
    return std::find(m_vecGameServer.begin(), m_vecGameServer.end(), dwBodyID)
        != m_vecGameServer.end();
}

// sub_411870
CGObjPC* CGame::FindPCByName(const char* pszName)
{
    GamePCNameMap::iterator it = m_mapPCByName.find(std::string(pszName));
    if (it == m_mapPCByName.end())
        return NULL;
    return it->second;
}

// sub_412BE0
void CGame::SetHour(BYTE byHour)
{
    if (byHour >= 23)
        byHour = 23;
    BYTE byMinute = m_Time.GetMinute();
    WORD wDay = m_Time.GetDay();
    m_Time.SetHourField(byHour);
    m_Time.SetTime(wDay, byHour, byMinute);
    m_Map.OnTimeChanged(TRUE);
}

// sub_4116C0
int CGame::CountActiveRegions()
{
    if (!GetSingleton_CGameWorldMgr()->FindWorld(1))
        BSAssertFail();
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(1);
    // The world map (+8) is checked; its region map is at +0xC.
    CWorldMap* pMap = pWorld->GetWorldMap();
    if (!pMap)
        BSAssertFail();
    int nCount = 0;
    if (pMap)
    {
        const std::map<DWORD, CRegion*>* pRegions = &pMap->m_mapRegion;
        for (std::map<DWORD, CRegion*>::const_iterator it = pRegions->begin();
             it != pRegions->end(); ++it)
        {
            if (it->second->IsActive() == 1)
                ++nCount;
        }
    }
    return nCount;
}

// sub_414260
void CGame::OnUnhandledMsg(CMsg* pMsg)
{
    try
    {
        switch (pMsg->GetOpcode())
        {
        case 0x3122:
            GameMsg_3122_PlayTime(pMsg);
            break;
        case 0x3167:
        {
            WORD wItemID = pMsg->ReadForwardOnly<WORD>();
            DWORD dwChildID = pMsg->ReadForwardOnly<DWORD>();
            BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
            CShopAppGroup* pGroup =
                MapFindValue(GetSingleton_CGShopFactory()->m_mapGroup, (DWORD)wItemID);
            if (pGroup)
            {
                // sub_411AD0: the stock quantity package item of the group.
                CPackageItem* pPackageItem =
                    MapFindValue(pGroup->m_mapStockQuantity, dwChildID);
                if (pPackageItem)
                    pPackageItem->ReduceStockQuantity(byValue);
            }
            break;
        }
        case 0x34B1:
            GetSingleton_CFlagWorldManager()->OnMsg34B1(pMsg);
            break;
        case 0x34BA:
        {
            DWORD dwValue = 0;
            BYTE byValue = 0;
            *pMsg >> dwValue;
            *pMsg >> byValue;
            if (!g_pManager_D6A9B0)
                BSAssertFail();
            g_pManager_D6A9B0->OnMsg34BA(dwValue, byValue);
            break;
        }
        case 0x34BB:
            GameMsg_34BB_SpawnMonster(pMsg);
            break;
        case 0x34D2:
            GetSingleton_CBattleArenaManager()->OnMsg34D2(pMsg);
            break;
        case 0x34F2:
            GetSingleton_CServerEventMiddleman()->OnMsg34F2(pMsg);
            break;
        case 0x34FE:
            GameMsg_34FE_ScheduleNotify(pMsg);
            break;
        case 0x3542:
            GameMsg_3542_SiegeFortressIntroduction(pMsg);
            break;
        case 0x3809:
            m_Map.OnShardMsg(pMsg);                         // sub_414880
            break;
        case 0x3833:
            GetSingleton_CCallUserMgr();
            GameMsg_5BA170(pMsg);
            break;
        case 0x385F:
            GetSingleton_CSiegeFortressMgr()->OnShardMsg(pMsg);    // sub_62EE90
            break;
        case 0x3864:
            GetSingleton_CPartyManager()->OnShardMsg(pMsg);
            break;
        case 0x38E9:
            GameMsg_38E9_SpecialGoodsSale(pMsg);
            break;
        case 0x38F5:
            GetSingleton_CGuildManager()->OnShardMsg(pMsg);
            break;
        case 0x3908:
            GetSingleton_CVoteManager()->OnShardMsg(pMsg);
            break;
        case 0x3B07:
            GetSingleton_CMessengerMgr();
            CMessengerMgr::OnShardMsg(pMsg);
            break;
        case 0x3C01:
            GameMsg_3C01_AuthorizeFailed(pMsg);
            break;
        case 0x3C03:
            GameMsg_3C03_ShardTime(pMsg);
            break;
        case 0x3C04:
            GameMsg_3C04_Punishment(pMsg);
            break;
        case 0x3C15:
            GetSingleton_CGameWorldMgr()->OnMsg3C15(pMsg);
            break;
        case 0x3C80:
            GetSingleton_CTrainingCampManager()->OnShardMsg(pMsg);
            break;
        case 0x3C90:
            GameMsg_OnChangeExpRatioEvent(pMsg);
            break;
        case 0x3C92:
            GameMsg_3C92_ChinsTombGate(pMsg);
            break;
        case 0x3CC3:
            GameMsg_3CC3_SuspectedUser(pMsg);
            break;
        case 0x3CDE:
            GameMsg_3CDE_TempleGate(pMsg);
            break;
        case 0x3CE8:
            GameMsg_3CE8_GameWorldRemainTime(pMsg);
            break;
        case 0x74B7:
            GetSingleton_CFlagWorldManager()->OnParticipantLevelsReq(pMsg);
            break;
        case 0x74D1:
            GetSingleton_CBattleArenaManager()->OnJoinCheckReq(pMsg);
            break;
        case 0x780B:
            OnGMCommand(pMsg);
            break;
        case 0x7C00:
            GameMsg_7C00_AuthorizeReq(pMsg);
            break;
        case 0x7C85:
            GameMsg_7C85_MentorExpBuff(pMsg);
            break;
        case 0xB11B:
            GameMsg_B11B_RelayToClient(pMsg);
            break;
        case 0xB4B0:
            GetSingleton_CFlagWorldManager()->OnParticipationResult(pMsg);
            break;
        case 0xB4D0:
            GetSingleton_CBattleArenaManager()->OnMsgB4D0(pMsg);
            break;
        case 0xB808:
            OnShardMsg(pMsg);
            break;
        case 0xB866:
        case 0xB8F7:
        case 0xBB06:
        case 0xBC14:
        case 0xBC80:
        {
            DWORD dwJobID = pMsg->ReadForwardOnly<DWORD>();
            GetSingleton_COverlappedJobMgr()->OnJobResult(dwJobID, pMsg);
            break;
        }
        case 0xBC10:
            GetSingleton_CGameWorldMgr()->OnMsgBC10(pMsg);
            break;
        case 0xBCDC:
            GameMsg_BCDC_AssociationReputation(pMsg);
            break;
        case 0xBCE6:
            GameMsg_BCE6_TempleTeleport(pMsg);
            break;
        case 0xBD1B:
            GameMsg_BD1B_InstanceEnterCheckAck(pMsg);
            break;
        default:
            m_CmdDispatcher.Dispatch(pMsg);
            break;
        }
    }
    catch (...)
    {
        // The opcode is read but the log gets 0.
        if (pMsg)
        {
            pMsg->SkipRemaining();
            pMsg->GetOpcode();
        }
        LogPrintf(0x2000001, " An Exception occurred in CGame::ProcessMessage() MsgID : %x", 0);
    }
}

// sub_414890
void CGame::OnShardMsg(CMsg* pMsg)
{
    WORD wOpcode;
    *pMsg >> wOpcode;
    switch (wOpcode)
    {
    case 0xAA00:
        OnShardMsg_AA00(pMsg);
        break;
    case 0x300C:
        OnShardMsg_300C_Notice(pMsg);
        break;
    case 0xB010:
        OnShardMsg_B010_GMCommandAck(pMsg);
        break;
    case 0x7025:
    case 0xB025:
        OnShardMsg_7025_Chat(pMsg, wOpcode);
        break;
    case 0xB832:
        // Only the getter of the manager 0xD6A98C is left.
        GetSingleton_CCallUserMgr();
        break;
    }
}

// sub_414930
void CGame::OnShardMsg_AA00(CMsg* pMsg)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    CGObjPC* pPC = MapFindValue(m_mapPCByJID, dwJID);
    if (!pPC)
    {
        pMsg->SkipRemaining();
        return;
    }
    pPC->OnShardMsgAA00(pMsg);
}

// sub_414970: a unique monster appeared (0xC05) or was killed (0xC06), or a notice (0xC16);
// the packet goes to every player and the first two are logged.
void CGame::OnShardMsg_300C_Notice(CMsg* pMsg)
{
    CMsg* pOut;
    WORD wSubOpcode = pMsg->ReadForwardOnly<WORD>();
    switch (wSubOpcode)
    {
    case 0xC05:
    {
        DWORD dwRefObjID = pMsg->ReadForwardOnly<DWORD>();
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        WORD wRegionID = 0;
        *pMsg >> wRegionID >> x >> y >> z;
        pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(0x300C);
        WORD wType = 0xC05;
        pOut->WriteBytes(&wType, 2);
        pOut->WriteBytes(&dwRefObjID, 4);
        std::string strName("UnknownUnique");
        const BYTE* pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefObjID);
        if (pRefObj)
            strName.assign(((const RefObjCommon*)pRefObj)->CodeName128.c_str());
        LogPrintf(0x2000001, "Unique Monster Entered! UNIQUE[%s] POS[rid:%d (%.2f,%.2f,%.2f)]",
                  strName.c_str(), wRegionID, (double)x, (double)y, (double)z);
        break;
    }
    case 0xC06:
    {
        DWORD dwRefObjID = pMsg->ReadForwardOnly<DWORD>();
        std::string strKiller;
        *pMsg >> strKiller;
        pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(0x300C);
        WORD wType = 0xC06;
        pOut->WriteBytes(&wType, 2);
        pOut->WriteBytes(&dwRefObjID, 4);
        *pOut << strKiller.c_str();
        std::string strName("UnknownUnique");
        const BYTE* pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefObjID);
        if (pRefObj)
            strName.assign(((const RefObjCommon*)pRefObj)->CodeName128.c_str());
        LogPrintf(0x2000001, "Unique Monster Killed! UNIQUE[%s] by [%s]", strName.c_str(),
                  strKiller.c_str());
        break;
    }
    case 0xC16:
    {
        std::string strText;
        *pMsg >> strText;
        pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(0x300C);
        WORD wType = 0xC16;
        pOut->WriteBytes(&wType, 2);
        *pOut << strText;
        break;
    }
    default:
        return;
    }
    GetSingleton_CGameWorldMgr()->Broadcast(pOut);
}

// sub_414E40: the messenger of the shard manager. 0x7025: a notice to everybody (6 / 7) or a
// message to one player (2); 0xB025: the answer to a player's message.
void CGame::OnShardMsg_7025_Chat(CMsg* pMsg, WORD wOpcode)
{
    BYTE byType;
    if (wOpcode == 0x7025)
    {
        *pMsg >> byType;
        if (byType == 2)
        {
            DWORD dwJID;
            *pMsg >> dwJID;
            CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
            if (!pPC)
                return;
            std::string strSender;
            std::string strText;
            *pMsg >> strSender >> strText;
            if (pPC->m_WhisperMgr.Find(strSender) != 2)
            {
                CMsg* pOut = pPC->AllocClientMsg(0x3026);
                BYTE byOutType = 2;
                pOut->WriteBytes(&byOutType, 1);
                *pOut << strSender.c_str();
                *pOut << strText.c_str();
                pPC->SendClientMsg(pOut);
            }
        }
        else if (byType == 6)
        {
            std::string strSender;
            std::string strText;
            *pMsg >> strSender >> strText;
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            pOut->SetOpcode(0x3026);
            BYTE byOutType = 6;
            pOut->WriteBytes(&byOutType, 1);
            *pOut << strSender << strText;
            GetSingleton_CGameWorldMgr()->Broadcast(pOut);
        }
        else if (byType == 7)
        {
            std::string strText;
            *pMsg >> strText;
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            pOut->SetOpcode(0x3026);
            BYTE byOutType = 7;
            pOut->WriteBytes(&byOutType, 1);
            *pOut << strText.c_str();
            GetSingleton_CGameWorldMgr()->Broadcast(pOut);
        }
        return;
    }

    if (wOpcode != 0xB025)
    {
        BSAssertFail();
        return;
    }
    *pMsg >> byType;
    if (byType != 2)
    {
        BSAssertFail();
        return;
    }
    WORD wResult;
    DWORD dwJID;
    BYTE byValue;
    *pMsg >> wResult >> dwJID >> byValue;
    CGObjPC* pPC = MapFindValue(m_mapPCByJID, dwJID);
    if (!pPC)
        return;
    CMsg* pOut = pPC->AllocClientMsg(0xB025);
    BYTE byResult;
    if (wResult == 1)
    {
        byResult = 1;
        pOut->WriteBytes(&byResult, 1);
    }
    else
    {
        byResult = 2;
        pOut->WriteBytes(&byResult, 1);
        pOut->WriteBytes(&wResult, 2);
    }
    pOut->WriteBytes(&byType, 1);
    pOut->WriteBytes(&byValue, 1);
    pPC->SendClientMsg(pOut);
}

// sub_4152E0: the answer of a GM request of the player (1: a text; 8 / 31: move the player).
void CGame::OnShardMsg_B010_GMCommandAck(CMsg* pMsg)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    WORD wType = pMsg->ReadForwardOnly<WORD>();
    CGObjPC* pPC = MapFindValue(m_mapPCByJID, dwJID);
    if (!pPC)
        return;

    if (wType == 1)
    {
        std::string strText;
        *pMsg >> strText;
        CMsg* pOut = pPC->AllocClientMsg(0xB010);
        BYTE byResult = 1;
        pOut->WriteBytes(&byResult, 1);
        pOut->WriteBytes(&wType, 2);
        *pOut << strText.c_str();
        pPC->SendClientMsg(pOut);
    }
    else if (wType == 8 || wType == 31)
    {
        WORD wRegionID = pMsg->ReadForwardOnly<WORD>();
        float x;
        float y;
        float z;
        *pMsg >> x >> y >> z;
        WORD wWorldID = pMsg->ReadForwardOnly<WORD>();
        if (wWorldID == 0xFFFF)
            BSAssertFail();
        // {WORD world, WORD 1}
        DWORD dwWorldRegion = MAKELONG(wWorldID, 1);
        GObj_Cast((CGObjChar*)pPC)->MoveTo(&dwWorldRegion, wRegionID, x, y, z, 2);
    }
}

// sub_4154D0 (packet in ecx, game pushed)
void CGame::OnGMCommand(CMsg* pMsg)
{
    BOOL bNoAnswer = FALSE;
    DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwCommand = pMsg->ReadForwardOnly<WORD>();
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0xB80B);
    pOut->WriteBytes(&dwValue, 4);
    pOut->WriteBytes(&dwJID, 4);
    pOut->WriteBytes(&dwCommand, 2);
    char szLog[1024];
    memset(szLog, 0, sizeof(szLog));
    CGObjPC* pGM = MapFindValue(m_mapPCByJID, dwJID);

    BOOL bSend = FALSE;
    switch ((short)dwCommand)
    {
    case 1:
    {
        // FindPlayer: the name, the text of the player's +0x128 block and the position.
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(strName.c_str());
        BOOL bFound = FALSE;
        const std::string* pText = pPC ? pPC->GetBlock128Name(&bFound) : NULL;
        if (pPC && bFound)
        {
            GOBJ_PLACE place = CopyPlace((CGObj*)pPC);
            char szText[516];
            FormatChecked(szText, 0x200, "Pos of %s: %s (%.2f, %.2f, %.2f)", strName.c_str(),
                          pText->c_str(), (double)place.x, (double)place.y, (double)place.z);
            *pOut << (const char*)szText;
            FormatChecked(szLog, 0x400, "FindPlayer: %s", szText);
        }
        else
        {
            bNoAnswer = TRUE;
        }
        bSend = TRUE;
        break;
    }
    case 3:
    {
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pPC)
        {
            ((CGObjChar*)pPC)->ReturnToTown(0);
            FormatChecked(szLog, 0x400, "MoveTargetToTown: %s", GObj_Cast(pPC)->GetCharName());
        }
        break;
    }
    case 8:
    {
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pPC)
        {
            GOBJ_PLACE place = CopyPlace((CGObj*)pPC);
            pOut->WriteBytes(&place.wRegionID, 2);
            pOut->WriteBytes(&place.x, 4);
            pOut->WriteBytes(&place.y, 4);
            pOut->WriteBytes(&place.z, 4);
            GOBJ_POSITION pcPos;
            DWORD dwWorldID = GObj_Cast(pPC)->GetWorldID(&pcPos)->wGameWorldID;
            pOut->WriteBytes(&dwWorldID, 2);
            FormatChecked(szLog, 0x400,
                          "MoveToPlayer: %s [WorldID(%d), RegionID(%d), (%f, %f, %f)]",
                          GObj_Cast(pPC)->GetCharName(), (WORD)dwWorldID, place.wRegionID, (double)place.x,
                          (double)place.y, (double)place.z);
        }
        else
        {
            bNoAnswer = TRUE;
        }
        bSend = TRUE;
        break;
    }
    case 10:
    {
        BYTE byHour = pMsg->ReadForwardOnly<BYTE>();
        SetHour(byHour);
        FormatChecked(szLog, 0x400, "SetTime: %d", byHour);
        break;
    }
    case 17:
    {
        // Recall a character: {string name, WORD region, position, DWORD world / instance}.
        std::string strName;
        DWORD dwWorldRegion = MAKELONG(1, 1);
        WORD wRegionID;
        Vector3 pos;
        *pMsg >> strName;
        pMsg->Read(wRegionID);
        pMsg->Read(pos);
        pMsg->Read(dwWorldRegion);
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pPC)
            GObj_Cast((CGObjChar*)pPC)->MoveTo(&dwWorldRegion, wRegionID, pos.x, pos.y, pos.z, 2);
        FormatChecked(szLog, 0x400, "Recall Charactor[%s] To REGION[%d] POS[%.2f,%.2f,%.2f]",
                      strName.c_str(), wRegionID, (double)pos.x, (double)pos.y, (double)pos.z);
        break;
    }
    case 18:
    {
        // Recall a guild: {DWORD guild ID, WORD region, position}.
        DWORD dwGuildID;
        WORD wRegionID;
        Vector3 pos;
        pMsg->Read(dwGuildID);
        pMsg->Read(wRegionID);
        pMsg->Read(pos);
        std::string strGuild;
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
        if (pGuild)
        {
            DWORD dwWorldRegion = MAKELONG(1, 1);
            pGuild->Recall(&pos, &dwWorldRegion, wRegionID);
            pGuild->GetName(strGuild);
            FormatChecked(szLog, 0x400, "Recall Guild[%s] To REGION[%d] POS[%.2f,%.2f,%.2f]",
                          strGuild.c_str(), wRegionID, (double)pos.x, (double)pos.y,
                          (double)pos.z);
        }
        break;
    }
    case 31:
    {
        // MoveToNPC: the first object with the code name, unless its game world's reference
        // has the BYTE +0x20 set (the world is not checked for NULL).
        bNoAnswer = TRUE;
        std::string strCodeName;
        *pMsg >> strCodeName;
        if (strCodeName.size())
        {
            CGObj* pObj = GetSingleton_CGame()->FindObjectByCodeName(strCodeName);
            if (pObj)
            {
                GOBJ_PLACE place = CopyPlace(pObj);
                GOBJ_POSITION objPos;
                DWORD dwWorldID = ((CGObjChar*)pObj)->GetPosition(&objPos)->wGameWorldID;
                CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)dwWorldID);
                if (!pWorld->GetRefRow()->Type)
                {
                    pOut->WriteBytes(&place.wRegionID, 2);
                    pOut->WriteBytes(&place.x, 4);
                    pOut->WriteBytes(&place.y, 4);
                    pOut->WriteBytes(&place.z, 4);
                    pOut->WriteBytes(&dwWorldID, 2);
                    bNoAnswer = FALSE;
                    FormatChecked(szLog, 0x400,
                                  "MoveToNPC: %s [WorldID(%d), RegionID(%d), (%f, %f, %f)]",
                                  GObj_Cast((CGObjPC*)pObj)->GetCharName(), (WORD)dwWorldID,
                                  place.wRegionID, (double)place.x, (double)place.y,
                                  (double)place.z);
                }
            }
        }
        bSend = TRUE;
        break;
    }
    default:
        break;
    }

    if (bSend && !bNoAnswer)
        CMainProcess::SendToShardManager(pOut);
    else
        g_pBSNet->ReleaseMsg(pOut);

    if (pGM)
    {
        std::string strLog(szLog, strlen(szLog));
        pGM->LogGMCommand(&strLog);
    }
}

// sub_4168F0 (message in edi): 0xBC00 {the first two DWORDs of the message, the opcode, the rest}
// to the shard manager.
void GameMsg_SendBC00(CMsg* pMsg, WORD wOpcode)
{
    DWORD dw1;
    DWORD dw2;
    pMsg->Read(dw1);
    pMsg->Read(dw2);
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0xBC00);
    pOut->WriteBytes(&dw1, 4);
    pOut->WriteBytes(&dw2, 4);
    pOut->WriteBytes(&wOpcode, 2);
    WriteUnread(pOut, pMsg);
    CMainProcess::SendToShardManager(pOut);
    pMsg->m_wReadPos = pMsg->m_wWritePos;
}

// sub_415EB0 (0x7C00): {WORD opcode, DWORD JID, payload} for the client of the player. The
// instance entry request (0x751A) and its check (0x7D1B) are answered here.
void GameMsg_7C00_AuthorizeReq(CMsg* pMsg)
{
    WORD wOpcode;
    DWORD dwJID;
    pMsg->Read(wOpcode);
    pMsg->Read(dwJID);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        pMsg->m_wReadPos = pMsg->m_wWritePos;
        return;
    }
    if (wOpcode == 0x7030 && (GObj_Cast(pPC)->QB_IsBlocked(0x20000) || GObj_Cast(pPC)->GetTeleportState()))
        return;

    if (wOpcode == 0x751A)
    {
        // {DWORD, DWORD JID, DWORD world (WORD world, WORD instance), DWORD, string, BYTE level};
        // the values go back to the end of the packet, which is relayed when the entry is
        // allowed.
        DWORD dwValue1;
        DWORD dwJID2;
        DWORD dwWorld = MAKELONG(1, 1);
        DWORD dwValue4;
        std::string strText;
        BYTE byLevel = 0;
        pMsg->Read(dwValue1);
        pMsg->Read(dwJID2);
        pMsg->Read(dwWorld);
        pMsg->Read(dwValue4);
        *pMsg >> strText;
        pMsg->Read(byLevel);
        pMsg->WriteBytes(&dwValue1, 4);
        pMsg->WriteBytes(&dwJID2, 4);
        pMsg->WriteBytes(&dwValue4, 4);
        *pMsg << strText;

        WORD wWorldID = LOWORD(dwWorld);
        WORD wInstanceID = HIWORD(dwWorld);
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
        if (!pWorld)
        {
            SendInstanceEnterError(dwJID2, 2);
            return;
        }
        CGameWorldLayer* pInstance = pWorld->GetLayer(wInstanceID);
        if (!pInstance)
        {
            SendInstanceEnterError(dwJID2, 2);
            return;
        }
        DWORD dwRefID = GetSingleton_CGameReferenceData()->GetWorldRefID(wWorldID);
        if (dwRefID && pPC->HasTimedJob(TIMED_JOB_ENTER_WORLD_GROUP, dwRefID) == 1)
        {
            CTimedJob* pTicket = pPC->FindEnterWorldGroupJob(dwRefID);
            if (pTicket &&
                (DWORD)pTicket->GetData1() != pInstance->m_dwInstanceID)
            {
                SendInstanceEnterError(dwJID2, 0x1C32);
                return;
            }
        }
        GOBJ_POSITION pos;
        if (dwWorld == *(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos))
        {
            SendInstanceEnterError(dwJID2, 0x1C35);
            return;
        }
        if (pPC->IsInSpecialState128())
        {
            SendInstanceEnterError(dwJID2, 0x1C37);
            return;
        }
        WORD wLimit = (WORD)((const RefGameWorld*)pWorld->GetRef())->WorldMaxUserCount;
        if (wLimit && wLimit <= byLevel)
        {
            SendInstanceEnterError(dwJID2, 0x1C25);
            return;
        }
        DWORD dwResult = pWorld->CheckEnter(pPC, wInstanceID);
        if (dwResult != 1)
        {
            WORD wError;
            GetSingleton_CGameWorldMgr()->ToErrorCode(&wError, &dwResult);
            SendInstanceEnterError(dwJID2, wError);
            return;
        }
        if (pPC->StateBlock()[0x0D])
        {
            SendInstanceEnterError(dwJID2, 0x1C38);
            return;
        }
        if (pPC->IsBusy1CBC())
        {
            SendInstanceEnterError(dwJID2, 0x1C39);
            return;
        }
        GOBJ_POSITION pos2;
        WORD wCurWorld = GObj_Cast(pPC)->GetWorldID(&pos2)->wGameWorldID;
        if (!GetSingleton_CGameWorldMgr()->CanReturnTo(wCurWorld))
        {
            SendInstanceEnterError(dwJID2, 0x1C37);
            return;
        }
        if (GObj_Cast((CGObj*)pPC)->GetLifeState() == 2)
        {
            SendInstanceEnterError(dwJID2, 0x1C36);
            return;
        }
        if (pPC->StateBlock()[6])
        {
            SendInstanceEnterError(dwJID2, 0x1C0B);
            return;
        }
        // allowed: relayed below
    }
    else if (wOpcode == 0x7D1B)
    {
        // {DWORD, DWORD, DWORD world, BYTE level}: 1 already there, 2 can enter, 3 cannot,
        // with the minutes left of the player's entry; the answer goes back as 0xBD1B (0xBC00).
        DWORD dwValue1;
        DWORD dwValue2;
        DWORD dwWorld = MAKELONG(1, 1);
        BYTE byLevel = 0;
        pMsg->Read(dwValue1);
        pMsg->Read(dwValue2);
        pMsg->Read(dwWorld);
        pMsg->Read(byLevel);

        const BYTE* pWorldRef = GetSingleton_CGameReferenceData()->FindWorld(LOWORD(dwWorld));
        DWORD dwRefID = pWorldRef ? (DWORD)((const RefTriggerBind*)pWorldRef)->ID2 : 0;
        DWORD dwMinutes = 0;
        if (dwRefID && pPC->HasTimedJob(TIMED_JOB_ENTER_WORLD_GROUP, dwRefID) == 1)
        {
            CTimedJob* pTicket = pPC->FindEnterWorldGroupJob(dwRefID);
            if (!pTicket)
                return;
            CDateTime dtNow = CDateTime::GetCurrent();
            CDateTime dtTicket;
            dtTicket.m_time = pTicket->GetTimeToKeep();
            CTimeSpan span = dtTicket - dtNow;
            dwMinutes = (WORD)span.GetTotalMinutes();
        }

        BYTE byResult = 2;
        GOBJ_POSITION pos;
        if (dwWorld == *(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos))
        {
            byResult = 1;
        }
        else
        {
            CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(LOWORD(dwWorld));
            if (!pWorld)
                return;
            WORD wLimit = (WORD)((const RefGameWorld*)pWorld->GetRef())->WorldMaxUserCount;
            if (wLimit && wLimit <= byLevel)
                byResult = 3;
            if (pWorld->CheckEnter(pPC, HIWORD(dwWorld)) != 1)
                byResult = 3;
            BYTE* pState = pPC->StateBlock();
            if (pState[6])
                byResult = 3;
            if (pPC->IsInSpecialState128())
                byResult = 3;
            if (pState[0x0D])
                byResult = 3;
            if (pPC->IsBusy1CBC())
                byResult = 3;
            GOBJ_POSITION pos2;
            WORD wCurWorld = GObj_Cast(pPC)->GetWorldID(&pos2)->wGameWorldID;
            if (!GetSingleton_CGameWorldMgr()->CanReturnTo(wCurWorld))
                byResult = 3;
            if (GObj_Cast((CGObj*)pPC)->GetLifeState() == 2)
                byResult = 3;
        }

        CMsg* pAnswer = g_pBSNet->AllocMsg(FALSE);
        pAnswer->SetOpcode(pMsg->GetOpcode());
        pAnswer->WriteBytes(&dwValue1, 4);
        pAnswer->WriteBytes(&dwValue2, 4);
        pAnswer->WriteBytes(&dwJID, 4);
        pAnswer->WriteBytes(&byResult, 1);
        BYTE byPCLevel = GObj_Cast(pPC)->GetLevel();
        pAnswer->WriteBytes(&byPCLevel, 1);
        pAnswer->WriteBytes(&dwMinutes, 2);
        GetSingleton_CGame();
        GameMsg_SendBC00(pAnswer, 0xBD1B);
        pMsg->m_wReadPos = pMsg->m_wWritePos;
        pAnswer->m_wReadPos = pAnswer->m_wWritePos;
        g_pBSNet->ReleaseMsg(pAnswer);
        return;
    }

    CMsg* pOut = pPC->AllocClientMsg(wOpcode);
    WriteUnread(pOut, pMsg);
    pPC->SendClientMsg(pOut);
    pMsg->m_wReadPos = pMsg->m_wWritePos;
}

// sub_4169D0 (0x3C01, packet in eax): {DWORD JID, WORD request opcode, WORD error}: the failure
// answer (opcode 0x8000 | low 14 bits, {2, error}) to the client. 0x706D also clears the BYTE
// +7 of the player's state; a request without bit 0x4000 asserts.
void GameMsg_3C01_AuthorizeFailed(CMsg* pMsg)
{
    DWORD dwJID;
    WORD wRequest;
    WORD wError;
    pMsg->Read(dwJID);
    pMsg->Read(wRequest);
    pMsg->Read(wError);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return;
    if (wRequest == 0x706D)
        pPC->StateBlock()[7] = 0;
    if (!(wRequest & 0x4000))
        BSAssertFail();
    CMsg* pOut = pPC->AllocClientMsg((wRequest & 0x3FFF) | 0x8000);
    BYTE byResult = 2;
    pOut->WriteBytes(&byResult, 1);
    pOut->WriteBytes(&wError, 2);
    pPC->SendClientMsg(pOut);
}

// sub_416AD0 (0x3C03, packet in esi): the shard's local time {year, month, day, hour, minute,
// second}.
void GameMsg_3C03_ShardTime(CMsg* pMsg)
{
    SYSTEMTIME st;
    memset(&st, 0, sizeof(st));
    pMsg->Read(st.wYear);
    pMsg->Read(st.wMonth);
    pMsg->Read(st.wDay);
    pMsg->Read(st.wHour);
    pMsg->Read(st.wMinute);
    pMsg->Read(st.wSecond);
    SetLocalTime(&st);
}

// sub_416BD0 (0x3C04, packet in eax): {DWORD JID, BYTE 1: kind and time / 2: kind} sets or
// clears the extra value of the player's command source.
void GameMsg_3C04_Punishment(CMsg* pMsg)
{
    DWORD dwJID;
    pMsg->Read(dwJID);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return;
    CCmdSrcNet* pSource = pPC->GetCmdSource();
    BYTE byType;
    pMsg->Read(byType);
    if (byType == 1)
    {
        BYTE byKind;
        SYSTEMTIME st;
        pMsg->Read(byKind);
        pMsg->Read(st);
        pSource->SetExtra(byKind, (const DWORD*)&st);
    }
    else if (byType == 2)
    {
        BYTE byKind;
        pMsg->Read(byKind);
        pSource->ClearExtra(byKind);
    }
}

// sub_416D00 (0x3122, packet in eax): {DWORD JID, WORD value}: stored with the player, then
// 0x3122 {value, the two meter rate hours} to the client.
void GameMsg_3122_PlayTime(CMsg* pMsg)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    WORD wValue = pMsg->ReadForwardOnly<WORD>();
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return;
    pPC->SetEnterGameValue(wValue);
    CMsg* pOut = pPC->AllocClientMsg(0x3122);
    pOut->WriteBytes(&wValue, 2);
    BYTE abHours[2];
    *(WORD*)abHours = *(const WORD*)MeterRateConfig_GetStatic();
    pOut->WriteBytes(&abHours[0], 1);
    pOut->WriteBytes(&abHours[1], 1);
    pPC->SendClientMsg(pOut);
}

// sub_416DB0 (0x38E9, packet in eax): the special goods sale (0xC09 started, 0xC0A finished,
// 0xC08 a notice only; anything else asserts); the type goes to every player as 0x300C.
void GameMsg_38E9_SpecialGoodsSale(CMsg* pMsg)
{
    WORD wType;
    pMsg->Read(wType);
    switch (wType)
    {
    case 0xC08:
        break;
    case 0xC09:
        GetSingleton_CMainProcess()->m_ShardInfo.b05 = 1;
        LogPrintf(0x1000000, "Started Selling Special Goods");
        break;
    case 0xC0A:
        GetSingleton_CMainProcess()->m_ShardInfo.b05 = 0;
        LogPrintf(0x1000000, "Finished Selling Special Goods");
        break;
    default:
        BSAssertFail();
        break;
    }
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x300C);
    pOut->WriteBytes(&wType, 2);
    GetSingleton_CGameWorldMgr()->Broadcast(pOut);
}

// sub_416E90 (peer in esi; CMainProcess slot 41): a cord to a peer was established ("Connected
// to ShardManager" sets g_dwShardManagerSession).
void CMainProcess::OnCordEstablished(SERVER_CORD* pCord, SERVER_BODY* pPeer)
{
    if (pPeer->pModule == CertModule_FindByName("SR_GameServer"))
    {
        CMap::SetGameServerOnline(pPeer->wID, TRUE);
        LogPrintf(0, "Connected to GameServer [#%d]", pPeer->wID);
    }
    else if (pPeer->pModule == CertModule_FindByName("AgentServer"))
    {
        LogPrintf(0, "Connected to AgentServer [#%d]", pPeer->wID);
    }
    else if (pPeer->pModule == CertModule_FindByName("FarmManager"))
    {
        LogPrintf(0, "Connected to FarmManager [#%d]", pPeer->wID);
    }
    else
    {
        CERT_MODULE* pModule = pPeer->pModule;
        if (pModule == CertModule_FindByName("SR_ShardManager"))
        {
            LogPrintf(0, "Connected to ShardManager [#%d]", pPeer->wID);
            g_dwShardManagerSession = pCord->dwSessionID;
        }
        else
        {
            LogPrintf(0x1000000, "Connected to Unknown Module!! [#%d - Name: %s]", pPeer->wID,
                      pModule->szName);
        }
    }
}

// sub_416F80 (game in ebx, peer in esi): a cord to a peer closed.
void CGame::OnCordClosed(SERVER_BODY* pPeer)
{
    if (pPeer->pModule == CertModule_FindByName("SR_GameServer"))
    {
        CMap::SetGameServerOnline(pPeer->wID, FALSE);
        LogPrintf(0x2000000, "Disconnected from GameServer! [#%d]", pPeer->wID);
    }
    else if (pPeer->pModule == CertModule_FindByName("AgentServer"))
    {
        LogPrintf(0x2000000, "Disconnected from AgentServer! [#%d]", pPeer->wID);
        OnAgentServerClosed(pPeer->wID);
    }
    else if (pPeer->pModule == CertModule_FindByName("FarmManager"))
    {
        LogPrintf(0x2000000, "Disconnected from FarmManager! [#%d]", pPeer->wID);
    }
    else
    {
        CERT_MODULE* pModule = pPeer->pModule;
        if (pModule == CertModule_FindByName("SR_ShardManager"))
        {
            LogPrintf(0x2000000,
                      "Disconnected from ShardManager, all user connections will be lost (but, "
                      "data saved)!!! [#%d]",
                      pPeer->wID);
            OnShardManagerClosed();
            g_dwShardManagerSession = 0;
        }
        else
        {
            LogPrintf(0x2000000, "Diconnected from unknown server!! [#%d - Name: %s]",
                      pPeer->wID, pModule->szName);
        }
    }
}

// CGame::EnterWorld (0x417240, ecx: game, edx: entry)
BOOL CGame::EnterWorld(LobbyEntry* pEntry)
{
    CGObjPC* pPC = pEntry->m_pPC;
    std::string strName(GObj_Cast(pPC)->GetCharName());

    // The player may be in none of the maps yet: 1 + 2 + 4.
    int nIntegrity = 0;
    if (m_mapPCByName.find(strName) == m_mapPCByName.end())
        nIntegrity = 1;
    if (!MapFindValue(m_mapPCByJID, pEntry->m_Info.dwJID))
        nIntegrity += 2;
    if (!FindObject(pPC->m_dwGameID))
        nIntegrity += 4;
    if (nIntegrity != 7)
    {
        LogPrintf(0x2000000,
                  "CGame::EnterWorld() failed! (incorrect integrity counter[expected: 0x07, but: "
                  "0x%x]) [JID: %d]",
                  nIntegrity, pEntry->m_Info.dwJID);
        BSAssertFail();
        return FALSE;
    }

    float fEntry = pPC->PrepareWorldEntry();
    GOBJ_PLACE place = ((CGObj*)pPC)->GetPlace();

    DWORD dwWorldRegion;
    GOBJ_POSITION pos;
    CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
    if (pWorldMgr->CanReturnTo(GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID))
    {
        // The world of the player's data (+0x34, WORD +0xEC), sub-ID 1.
        WORD wWorldID = (WORD)((CInstancePC*)pPC->m_pRecord)->WorldID;
        dwWorldRegion = MAKELONG(wWorldID, 1);
    }
    else
    {
        GOBJ_POSITION pos2;
        dwWorldRegion = *(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos2);
    }

    if (pEntry->m_byMode == 2 || pEntry->m_byMode == 3)
        GetSingleton_CPartyManager()->RejoinParty(pEntry->m_dwPartyID, pPC);
    pPC->m_dwPartyMatchingID = pEntry->m_dwPartyMatchingID;

    BYTE byFlag = pEntry->GetEnterFlag();
    if (!GObj_Cast((CGObj*)pPC)->EnterWorld(dwWorldRegion, place, place, fEntry, byFlag))
    {
        LogPrintf(0x2000001,
                  "CGame::EnterWorld() => CGObj::EnterWorld() Failed!!!\t%s\t[JID:%d, "
                  "CharID:%d][rid: 0x%x(x:%d, y:%d)][worldid : %d, pos: %.3f, %.3f, %.3f]",
                  strName.c_str(), GObj_Cast(pPC)->GetJID(), pPC->GetCharID(), place.wRegionID,
                  place.wRegionID & 0xFF, place.wRegionID >> 8, LOWORD(dwWorldRegion),
                  (double)place.x, (double)place.y, (double)place.z);
        return FALSE;
    }
    if (!pPC->OnTownGuardCreated())
    {
        LogPrintf(0x2000000, "CGame::EnterWorld() -> ActivatePC() Failed!! [JID: %d]",
                  pEntry->m_Info.dwJID);
        return FALSE;
    }

    MapInsertIfAbsent(m_mapPCByCharID, pPC->GetCharID(), pPC);
    MapInsertIfAbsent(m_mapPCByJID, pEntry->m_Info.dwJID, pPC);
    AddObject((CGObj*)pPC, pPC->m_dwGameID);
    m_mapPCByName.insert(GamePCNameMap::value_type(strName, pPC));
    if (lstrlenA(pPC->GetName2()) > 0)
    {
        std::string strName2(pPC->GetName2());
        m_mapPCByName2.insert(GamePCNameMap::value_type(strName2, pPC));
    }
    if (pPC->IsGM() == 1)
    {
        MapInsertIfAbsent(m_map22A8, pPC->m_dwGameID, pPC);
        pPC->m_SkillBlock.AddHarmonySkills();
    }
    pPC->OnEnteredWorld();
    pEntry->m_pPC = NULL;
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 9, 0, 0);
    return TRUE;
}

// sub_417090 (object in esi): the removal event (object, 0), then the object goes back to the
// factory and leaves the object map.
void CGame::RemoveObject(CGObj* pObj)
{
    CGameEventArg arg;
    arg.WritePtr(pObj);
    arg.WriteDWORD(0);
    pObj->GetEventHandler()->Fire(0, 1, &arg);
    DWORD dwID = GetSingleton_CGObjFactory()->Release(pObj);
    if (dwID > 0)
        MapDetachValue(m_mapObject, dwID);
}

// sub_4177D0
int CGame::OnPCDisconnected(CGObjPC* pPC)
{
    if (!pPC)
        return 0;
    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    DWORD dwID = pPC->m_dwGameID;
    std::string strName(GObj_Cast(pPC)->GetCharName());

    // The player must have left the lobby.
    if (GetSingleton_CLobby()->Find(dwJID))
        BSAssertFail();
    GetSingleton_CGameWorldMgr()->OnPCLeave(pPC);

    MapDetachValue(m_mapPCByCharID, pPC->GetCharID());
    MapDetachValue(m_mapPCByJID, dwJID);
    MapDetachValue(m_mapObject, dwID);
    MapDetachValue(m_map22A8, dwID);
    GamePCNameMap::iterator it = m_mapPCByName.find(strName);
    if (it != m_mapPCByName.end())
        m_mapPCByName.erase(it);
    if (lstrlenA(pPC->GetName2()) > 0)
    {
        GamePCNameMap::iterator it2 = m_mapPCByName2.find(std::string(pPC->GetName2()));
        if (it2 != m_mapPCByName2.end())
            m_mapPCByName2.erase(it2);
    }
    return GetSingleton_CLobby()->OnPCLeftWorld(pPC);
}

// sub_417A80 (game in eax): every player is disconnected (the count is taken first, then as
// many steps of the iterator).
void CGame::OnShardManagerClosed()
{
    GamePCMap::iterator it = m_mapPCByJID.begin();
    DWORD dwCount = (DWORD)m_mapPCByJID.size();
    for (DWORD i = 0; i < dwCount; ++i)
    {
        CGObjPC* pPC = it->second;
        GObj_Cast(pPC)->BackupData(-1, 0);
        pPC->Disconnect(4);
        ++it;
    }
    GetSingleton_CSiegeFortressMgr()->OnServerClosed();
    GetSingleton_CPublicInstanceWorldMgr()->Clear();
}

// sub_417B30 (__stdcall): the players of the agent server are disconnected. Slot 157 is called
// for every player, not only for those of the agent server.
void CGame::OnAgentServerClosed(WORD wAgentServerID)
{
    std::list<CGObjPC*> lstPC;
    GamePCMap::iterator it = m_mapPCByJID.begin();
    DWORD dwCount = (DWORD)m_mapPCByJID.size();
    for (DWORD i = 0; i < dwCount; ++i)
    {
        CGObjPC* pPC = it->second;
        GObj_Cast(pPC)->BackupData(-1, 0);
        if (pPC->GetAgentServerID() == wAgentServerID)
            lstPC.push_back(pPC);
        ++it;
    }
    GetSingleton_CSiegeFortressMgr()->OnServerClosed();
    LogPrintf(0x1000000, "Disconnected to AgentServer, all user connections are closed!!");
    for (std::list<CGObjPC*>::iterator itPC = lstPC.begin(); itPC != lstPC.end(); ++itPC)
        (*itPC)->Disconnect(4);
    lstPC.clear();
    GetSingleton_CLobby()->OnAgentServerClosed(wAgentServerID);
}

// sub_417D30 (item in edi): the item must be new and placed (+0x7C).
void CGame::AddItem(CGItem* pItem)
{
    if (!pItem)
        BSAssertFail();
    DWORD dwID = pItem->m_dwGameID;
    if (m_mapItem.find(dwID) != m_mapItem.end())
        BSAssertFail();
    if (!pItem->m_WorldContext.m_Place.dw00)
        BSAssertFail();
    m_mapItem.insert(GameItemMap::value_type(pItem->m_dwGameID, pItem));
}

// sub_417DB0 (item in eax, game in ecx)
void CGame::RemoveItem(CGItem* pItem)
{
    if (!pItem)
        return;
    GameItemMap::iterator it = m_mapItem.find(pItem->m_dwGameID);
    if (it != m_mapItem.end())
        m_mapItem.erase(it);
}

// sub_417E10 (list in edi): the save queries of every player of the player list.
void CGame::CollectCharDataQueries(std::list<std::string>* pList)
{
    for (CharLink* pLink = CharLink::IterFirst(); pLink; pLink = CharLink::IterNext())
    {
        CGObj* pObj = LinkedObject<CGObjChar>(pLink);
        if (GObj_Cast(pObj)->IsPC() == 1)
            ((CGObjPC*)pObj)->BackupDB((INT_PTR)pList, -1, 0);
    }
}

// sub_417E80 (list in ebx): runs the queries (a progress line every 1/100 of them, every 100
// for fewer than 100) and empties the list.
void CGame::RunCharDataQueries(std::list<std::string>* pList)
{
    DWORD dwCount = (DWORD)pList->size();
    int nStep = (int)(dwCount / 100);
    if (!nStep)
        nStep = 100;
    LogPrintf(0x2000000, "Start CharactorData Backup! [Query count: %d]", dwCount);

    int nSinceLog = 0;
    int nPercent = 0;
    int nDone = 0;
    for (std::list<std::string>::iterator it = pList->begin(); it != pList->end(); ++it)
    {
        if (it->size())
        {
            if (!g_pShardDB)
                BSAssertFail();
            DWORD dwResult = (DWORD)CDatabase::ExecDirectWithReturnValue((CDBSessionMgr*)g_pShardDB->m_pSession, 0, it->c_str(), 0, (SQLPOINTER)0);
            if (dwResult & 0xFFFFFFFE)
                LogPrintf(0x2000000, "DB Query Error(%d): %s", dwResult, it->c_str());
            ++nDone;
            if (nSinceLog >= nStep)
            {
                // The binary's format has "% p" here, which reads an argument the call does not
                // pass.
                LogPrintf(0x2000000, "Saving CharData [%d %% progress...]", ++nPercent);
                nSinceLog = 0;
            }
        }
        else
        {
            BSAssertFail();
        }
        ++nSinceLog;
    }
    LogPrintf(0x2000000, "CharData Backup completed!!! [Done/Total ==> %d/%d]", nDone,
              (DWORD)pList->size());
    pList->clear();
}

// sub_418060 (game in esi)
void CGame::OnGameServerUp(WORD wBodyID)
{
    if (IsGameServerOnline(wBodyID) == 1)
    {
        BSAssertFail();
        return;
    }
    m_vecGameServer.push_back(wBodyID);
}

// sub_418090 (game in eax, ID in ebx): the first entry of the ID is removed.
void CGame::OnGameServerDown(WORD wBodyID)
{
    std::vector<DWORD>::iterator it = std::find(m_vecGameServer.begin(), m_vecGameServer.end(),
                                                (DWORD)wBodyID);
    if (it != m_vecGameServer.end())
        m_vecGameServer.erase(it);
}

// sub_4181D0 (the world / region DWORD in ebx, game pushed): the players (3, 0xFF, 0), the
// items on the ground (2, 0xFF, the time of their data) and the objects of list B (3, 0xFF,
// 0) of the world are told to leave.
void CGame::ExpelObjectsOfWorld(const DWORD* pdwWorldRegion)
{
    GOBJ_POSITION pos;
    for (CharLink* pLink = CharLink::IterFirst(); pLink; pLink = CharLink::IterNext())
    {
        CGObj* pObj = LinkedObject<CGObjChar>(pLink);
        ((CGObjChar*)pObj)->GetPosition(&pos);
        if (*(DWORD*)&pos == *pdwWorldRegion)
            GObj_Cast(pObj)->SetLifeState(3, 0xFF, 0.0f);
    }
    for (GameItemMap::iterator it = m_mapItem.begin(); it != m_mapItem.end(); ++it)
    {
        CGObj* pObj = (CGObj*)it->second;
        if (*(const DWORD*)((CGObjChar*)pObj)->GetPosition(&pos) == *pdwWorldRegion)
        {
            const BYTE* pData = pObj->Field34_18();
            if (pData)
                GObj_Cast(pObj)->SetLifeState(
                    2, 0xFF, *(const float*)&((const RefObjCommon*)pData)->DecayTime);
        }
    }
    for (StructLink* pLink = StructLink::IterFirst(); pLink; pLink = StructLink::IterNext())
    {
        CGObj* pObj = LinkedObject<CGObjStruct>(pLink);
        ((CGObjChar*)pObj)->GetPosition(&pos);
        if (*(DWORD*)&pos == *pdwWorldRegion)
            GObj_Cast(pObj)->SetLifeState(3, 0xFF, 0.0f);
    }
}

// sub_418380 (world / region in ebx, value in edi): the first object of list B in the world
// whose slot 256 is 1 and slot 233 the value; NULL for a zero value or none.
CGObj* CGame::FindListBObject(const DWORD* pdwWorldRegion, int nValue)
{
    if (!nValue)
        return NULL;
    GOBJ_POSITION pos;
    for (StructLink* pLink = StructLink::IterFirst(); pLink; pLink = StructLink::IterNext())
    {
        CGObj* pObj = LinkedObject<CGObjStruct>(pLink);
        ((CGObjChar*)pObj)->GetPosition(&pos);
        if (*(DWORD*)&pos == *pdwWorldRegion && GObj_Cast(pObj)->IsEventZone() == 1 &&
            GObj_Cast(pObj)->GetEventZoneID() == nValue)
        {
            return pObj;
        }
    }
    return NULL;
}

// 0x418100 (LINKGAP pass 3): push ecx; push eax; call sub_60C5A0; pop ecx.
void CGame::AddCaravan(DWORD dwGameID)
{
    Caravan::Add(dwGameID);
}

// sub_418110 (character in esi): slot 6 of the character (no argument; ecx is the object),
// then slot 309 with the reference entry (+0xD0 map of the reference data); 0 when one of them
// is missing.
int CGame::ApplyRef0D0(CGObjChar* pChar, DWORD dwRefID, DWORD dwArg)
{
    if (!pChar || !GObj_Cast((CGObj*)pChar)->IsChar())
        return 0;
    const BYTE* pRef = GetSingleton_CGameReferenceData()->Find0D0(dwRefID);
    if (!pRef)
        return 0;
    return pChar->UseTeleport((const DWORD*)pRef, (int)dwArg);
}

// sub_418170 (__stdcall): TRUE for a reference entry of kind 3 (+0x3C) whose fortress (+0) the
// siege manager reports 0 for.
BOOL CGame::IsRef0D0FortressFree(DWORD dwRefID)
{
    const BYTE* pRef = GetSingleton_CGameReferenceData()->Find0D0(dwRefID);
    if (!pRef || ((const RefTeleportLinkedEvent*)pRef)->adwParam[0] != 3)
        return FALSE;
    if (GetSingleton_CSiegeFortressMgr()->HasActiveStruct(*(const DWORD*)pRef))
        return FALSE;
    return TRUE;
}

// sub_418410 (text in eax): the notice 0xC07 (0x300C) through the shard manager (0x7808); eax
// is the result of the send.
int CGame::SendNoticeToShard(const std::string& strText, BYTE byValue)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x7808);
    WORD wOpcode = 0x300C;
    WORD wType = 0xC07;
    pOut->WriteBytes(&wOpcode, 2);
    pOut->WriteBytes(&wType, 2);
    pOut->WriteBytes(&byValue, 1);
    *pOut << strText.c_str();
    return CMainProcess::SendToShardManager(pOut);
}

// sub_4184A0
BYTE CGame::IsValidCharName(const std::string& strName)
{
    if (strName.find(" ", 0, 1) != std::string::npos)
        return 0;
    std::string strResult;
    if (!g_pShardDB)
        BSAssertFail();
    if (g_pShardDB->CheckSqlInjection(strName, strResult) == 1)
        return 0;
    return m_NameFilter.IsAllowedName(strName);
}

// sub_4185A0 (0x7C85): {string name, DWORD, DWORD} for the player of the name.
void GameMsg_7C85_MentorExpBuff(CMsg* pMsg)
{
    std::string strName;
    DWORD dwFirst = 0;
    DWORD dwSecond = 0;
    *pMsg >> strName;
    pMsg->Read(dwFirst);
    pMsg->Read(dwSecond);
    CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(strName.c_str());
    if (pPC)
        pPC->UpdateTrainingCampExpBuff(0, dwSecond, dwFirst);
}

// sub_4186D0 (0xB11B, packet in eax): {DWORD JID, DWORD object ID, payload} relayed as 0xB11A to
// the player when the object is still the player.
void GameMsg_B11B_RelayToClient(CMsg* pMsg)
{
    DWORD dwJID = 0;
    DWORD dwID = 0;
    pMsg->Read(dwJID);
    pMsg->Read(dwID);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        LogPrintf(0x2000001, "pPC is NULL");
        return;
    }
    if (dwID != pPC->m_dwGameID)
    {
        LogPrintf(0x2000001, "PC is not same");
        return;
    }
    CMsg* pOut = pPC->AllocClientMsg(0xB11A);
    pOut->CopyPayloadFrom(pMsg, 1);
    pPC->SendClientMsg(pOut);
}

// sub_4187C0 (0x3C90, packet in esi): the exp ratio event (1 start: 1.2, 2 stop: 1.0); the
// notice 0x300C (0xC0E / 0xC0F) goes to every player, empty for an unknown type.
void GameMsg_OnChangeExpRatioEvent(CMsg* pMsg)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x300C);
    BYTE byType = 2;
    pMsg->Read(byType);
    if (byType == 1)
    {
        g_fExpRatio = 1.2f;
        g_fExpRatio2 = 1.2f;
        WORD wNotice = 0xC0E;
        pOut->WriteBytes(&wNotice, 2);
        LogPrintf(0x2000001, "OnChangeExpRatioEvent CHANGE_EXP_RATIO_EVENT_START (%f)",
                  (double)1.2f);
    }
    else if (byType == 2)
    {
        g_fExpRatio = 1.0f;
        g_fExpRatio2 = 1.0f;
        WORD wNotice = 0xC0F;
        pOut->WriteBytes(&wNotice, 2);
        LogPrintf(0x2000001, "OnChangeExpRatioEvent CHANGE_EXP_RATIO_EVENT_STOP");
    }
    else
    {
        LogPrintf(0x2000001, "OnChangeExpRatioEvent, Unhandled Msg has been detected! (%d)",
                  byType);
    }
    // The broadcast (sub_5F8620) releases the notice.
    GetSingleton_CGameWorldMgr()->Broadcast(pOut);
}

// sub_419390 (0x3CC3, packet in eax): {DWORD kind}; kind 0 is the suspected users.
void GameMsg_3CC3_SuspectedUser(CMsg* pMsg)
{
    DWORD dwKind = 0;
    pMsg->Read(dwKind);
    if (!dwKind)
        OnSuspectUsers(pMsg);
}

// sub_419520 (0xBCDC, packet in esi): {BYTE 0: two reputation blocks / 1: the check failed}.
void GameMsg_BCDC_AssociationReputation(CMsg* pMsg)
{
    BYTE byType;
    pMsg->Read(byType);
    if (byType)
    {
        if (byType == 1)
            LogPrintf(0, "Association Reputation Check is Failed ");
        return;
    }
    ASSOCIATION_REPUTATION ar[2];
    memset(ar, 0, sizeof(ar));
    for (int n = 0; n < 2; ++n)
    {
        for (int i = 0; i < 9; ++i)
            pMsg->Read(ar[n].ab[i]);
        pMsg->Read(ar[n].dw0C);
        pMsg->Read(ar[n].dw10);
    }
    if (!g_pGuildWarManager)
        BSAssertFail();
    if (!g_pGuildWarManager->SetReputation(&ar[0], 0))
        BSAssertFail();
    if (!g_pGuildWarManager)
        BSAssertFail();
    if (!g_pGuildWarManager->SetReputation(&ar[1], 1))
        BSAssertFail();
}

// sub_41AF60
BOOL GAME_POINT::ReadEnterGate(GAME_POINT* pTarget, const BYTE* pWorldRef)
{
    return ReadGate(ENTER_GATE_PARAMS, pTarget, pWorldRef, this);
}

// sub_41B0C0
BOOL GAME_POINT::ReadLeaveGate(GAME_POINT* pTarget, const BYTE* pWorldRef)
{
    return ReadGate(LEAVE_GATE_PARAMS, pTarget, pWorldRef, this);
}

// sub_4188E0 (0x3C92): {BYTE 1 open / other close, WORD instance of floor 5, WORD instance of
// floor 6}: the gate between the floors 5 and 6 of Chin's tomb; the notice 0xC10 / 0xC11
// (0x300C) goes to every player.
void GameMsg_3C92_ChinsTombGate(CMsg* pMsg)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x300C);
    BYTE byOpen = 1;
    WORD wInstance5 = 0;
    WORD wInstance6 = 0;
    pMsg->Read(byOpen);
    pMsg->Read(wInstance5);
    pMsg->Read(wInstance6);

    const BYTE* pFloor5 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_5")));
    const BYTE* pFloor6 = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_QINSHI_FLOOR_6")));
    if (!pFloor5 || !pFloor6)
    {
        LogPrintf(0x2000000, "Can't open chin's tomb instance!! reference data is not exists!!");
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pOut);
        return;
    }
    if (*(const WORD*)pFloor5 == 0xFFFF)
        BSAssertFail();
    DWORD dwKey5 = MAKELONG(*(const WORD*)pFloor5, wInstance5);
    if (*(const WORD*)pFloor6 == 0xFFFF)
        BSAssertFail();
    DWORD dwKey6 = MAKELONG(*(const WORD*)pFloor6, wInstance6);

    if (byOpen == 1)
    {
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        CPublicInstance* pInst5 = g_pPublicInstanceWorldMgr->Find(&dwKey5);
        if (!pInst5)
        {
            // The notice is released (the binary leaks it here and below).
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        if (pInst5 != GetSingleton_CPublicInstanceWorldMgr()->BindWorldLayer(LOWORD(dwKey5),
                                                                             HIWORD(dwKey5)))
            BSAssertFail();

        GOBJ_SPAWN_INFO info;
        GAME_POINT aPoint[5];
        for (int i = 0; i < 5; ++i)
            aPoint[i].InitTarget();
        info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
        aPoint[0].dw00 = 2;
        aPoint[0].dw08 = MAKELONG(pInst5->m_w34, pInst5->m_w36);
        aPoint[0].wRegionID = 0x8003;
        aPoint[0].x = -1335.0f;
        aPoint[0].y = -42.0f;
        aPoint[0].z = 642.0f;
        info.vecPoint.push_back(aPoint[0]);

        int nAttach = CGObjStruct::AttachTeleportByCodeName(1, std::string("STORE_TQ_SNAKEGATE"),
                                                            info);
        CPublicInstance* pInst6 = NULL;
        if (!nAttach ||
            (pInst6 = GetSingleton_CPublicInstanceWorldMgr()->Find(&dwKey6)) == NULL)
        {
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        if (pInst6 != GetSingleton_CPublicInstanceWorldMgr()->BindWorldLayer(LOWORD(dwKey6),
                                                                             HIWORD(dwKey6)))
            BSAssertFail();
        pInst5->LinkFloor6(pInst6);
        if (pInst5->m_pWorld)
            pInst5->m_pWorld->CheckWorldLayer((const WORD*)&dwKey5);
        if (pInst6->m_pWorld)
            pInst6->m_pWorld->CheckWorldLayer((const WORD*)&dwKey6);
        LogPrintf(0, "Chin's tomb gate is now opened!!");
        WORD wNotice = 0xC10;
        pOut->WriteBytes(&wNotice, 2);
    }
    else
    {
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        if (g_pPublicInstanceWorldMgr->Find(&dwKey5))
        {
            CGObjStruct::DetachTeleportByCodeNameAlways(1, std::string("STORE_TQ_SNAKEGATE"));
            GetSingleton_CPublicInstanceWorldMgr()->UnbindWorldLayer(LOWORD(dwKey5),
                                                                     HIWORD(dwKey5));
        }
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        if (g_pPublicInstanceWorldMgr->Find(&dwKey6))
            GetSingleton_CPublicInstanceWorldMgr()->UnbindWorldLayer(LOWORD(dwKey6),
                                                                     HIWORD(dwKey6));
        WORD wNotice = 0xC11;
        pOut->WriteBytes(&wNotice, 2);
        LogPrintf(0, "Chin's tomb gate is now closed!!");
    }
    // The broadcast (sub_5F8620) releases the notice.
    GetSingleton_CGameWorldMgr()->Broadcast(pOut);
}

// sub_4190C0 (0x34BB, packet in edi): {string code name, WORD region, float x, y, z}: a monster
// (flags +0x80 of the reference object: bit 1, kind 4 in bits 2..4, 0x40 in bits 5..6) in the
// default instance world (1 / 1).
void GameMsg_34BB_SpawnMonster(CMsg* pMsg)
{
    CGameWorld* pTemplate =
        GetSingleton_CGameWorldMgr()->FindByCodeName(std::string("INS_DEFAULT"));
    if (!pTemplate)
        return;
    std::string strCodeName;
    DWORD dwWorldRegion = MAKELONG(1, 1);
    WORD wRegionID;
    float x;
    float y;
    float z;
    *pMsg >> strCodeName;
    pMsg->Read(wRegionID);
    pMsg->Read(x);
    pMsg->Read(y);
    pMsg->Read(z);
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    WORD wFlags = pRefObj ? ((const RefObjCommon*)pRefObj)->TypeID : 0;
    if (!pRefObj || !(wFlags & 2) || (wFlags & 0x1C) != 4 || (wFlags & 0x60) != 0x40)
    {
        BSAssertFail();
        return;
    }
    GOBJ_PLACE place;
    place.x = x;
    place.dw00 = 0;
    place.y = y;
    place.dw04 = 0;
    place.wRegionID = wRegionID;
    place.z = z;
    void* pRegions = (void*)pTemplate->m_pWorldMap;
    if (!pRegions)
        return;
    const BYTE* pRegion = GameWorld_FindRegion(pRegions, wRegionID);
    if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
        return;
    if (!place.dw00)
    {
        g_pRegionManager->ResolveCell(&place, 0);
        if (!place.dw00)
            return;
    }
    GetSingleton_CGameWorldMgr()->SpawnMonster(&place, dwWorldRegion, 0, pRefObj, 0,
                                               0, 0.0f, 60.0f, 3, 0, 0, 0.0f, 1);
}

// Util_StrCompareLocale (0x426F30, defined in GObjPC_2.cpp): CompareStringA(0x400, 0); 0 when
// the strings are equal.
int Util_StrCompareLocale(const char* psz1, const char* psz2);

namespace
{

// The world code-name string object starts at row +4; its text is at row +8.
inline const char* TempleWorldName(const BYTE* pWorldRef)
{
    return reinterpret_cast<const RefGameWorld*>(pWorldRef)->WorldCodeName128.c_str();
}

// The public instance of the key, bound to its layer (rewrite helper; inlined twice). NULL
// without the instance (the caller asserts).
CPublicInstance* TempleGate_Bind(DWORD* pdwKey)
{
    CPublicInstance* pInstance = GetSingleton_CPublicInstanceWorldMgr()->Find(pdwKey);
    if (!pInstance)
        return NULL;
    if (pInstance != GetSingleton_CPublicInstanceWorldMgr()->BindWorldLayer(LOWORD(*pdwKey),
                                                                              HIWORD(*pdwKey)))
        BSAssertFail();
    return pInstance;
}

// The world object of the instance gets the teleports of the two gates (bTeleports) and checks
// its layer (rewrite helper; inlined twice). The world +0x2C of the instance is a
// CDataDrivenGameWorld here (AddLayerObject, slot 47 CheckWorldLayer).
void TempleGate_AddTeleports(CPublicInstance* pInstance, GAME_GATE* pGates, DWORD* pdwKey,
                             WORD wTemplateWorld, BOOL bTeleports)
{
    CDataDrivenGameWorld* pWorld = static_cast<CDataDrivenGameWorld*>(pInstance->m_pWorld);
    if (!pWorld)
        return;
    if (bTeleports)
    {
        for (int i = 0; i < 2; ++i)
        {
            // The place of a gate point starts at its +4.
            if (!g_pRegionManager->ResolveCell((NavPlace*)&pGates[i].point.dw04, NULL))
                continue;
            CGObjChar* pTeleport =
                GetSingleton_CGameWorldMgr()->CreateTeleport("INS_TEMPLE_TELEPORT", &pGates[i]);
            if (GameWorld_MakeKey(wTemplateWorld, 1) == pGates[i].point.dw00)
                pWorld->AddLayerObject(HIWORD(*pdwKey), pTeleport);
        }
    }
    if (pWorld->IsOnThisServer() == 1)
        pWorld->CheckWorldLayer((const WORD*)pdwKey);
}

// The enter / leave gate pair of one temple world (rewrite helper; inlined three times): the
// enter gate leads from the template (layer 1) into the instance, the leave gate back. 1 when
// the enter gate fails, 2 when the leave gate fails, 0 on success.
int TempleGate_ReadGates(GAME_GATE* pGates, GAME_POINT* pTargets, const BYTE* pWorldRef,
                         WORD wTemplateWorld, DWORD dwWorld, WORD wLayer)
{
    if (!pGates[0].point.ReadEnterGate(&pTargets[0], pWorldRef))
        return 1;
    pGates[0].point.dw00 = GameWorld_MakeKey(wTemplateWorld, 1);
    pTargets[0].dw00 = 2;
    pTargets[0].dw08 = GameWorld_MakeKey((WORD)dwWorld, wLayer);
    pGates[0].info.vecPoint.push_back(pTargets[0]);
    if (!pGates[1].point.ReadLeaveGate(&pTargets[1], pWorldRef))
        return 2;
    pGates[1].point.dw00 = GameWorld_MakeKey((WORD)dwWorld, wLayer);
    pTargets[1].dw00 = 2;
    pTargets[1].dw08 = GameWorld_MakeKey(wTemplateWorld, 1);
    pGates[1].info.vecPoint.push_back(pTargets[1]);
    return 0;
}

// The spawn kind of the gate kind of the message (1 trader / thief, 2 hunter, 3 no set); -1
// keeps the gates' kind.
int TempleGate_SpawnKind(BYTE byGateKind)
{
    switch (byGateKind)
    {
    case 1:
        return GOBJ_SPAWN_TRADER_THIEF;
    case 2:
        return GOBJ_SPAWN_HUNTER;
    case 3:
        return GOBJ_SPAWN_NOT_IN_SET;
    }
    return -1;
}

// The wave spawner of Haroeris and the shard manager message of its creation in the layer of
// the temple (the triggered actors of CGameSJ_TempleOfHaroerisGate::OpenGates). FALSE (the
// caller asserts) when an actor cannot be made.
BOOL TempleGate_StartHaroeris(CGameWorldLayer* pLayer, DWORD dwKey, DWORD dwWorld, WORD wLayer)
{
    CTriggeredActorMgr* pMgr = &pLayer->m_ActorMgr;
    CTriggeredActor* pSpawner = pMgr->CreateActor(dwKey, "WaveSpawner", "Temple_Of_Haroeris");
    if (!pSpawner)
        return FALSE;
    TriggeredActorStep* pStep = pSpawner->AddStep();
    pStep->SetParam("MobShower", "Type");
    pStep->SetParam("MOB_SD_HAROERIS", "CodeName");
    pStep->SetParam("1", "Count");
    pStep->SetParam("-32754", "Pos_RegionID");
    pStep->SetParam("9919.0", "Pos_X");
    pStep->SetParam("100.0", "Pos_Y");
    pStep->SetParam("24.0", "Pos_Z");
    pStep->SetParam("Temple_Of_Seth_Create_Msg", "Trigger");
    CTriggeredActor* pSender = pMgr->CreateActor(dwKey, "MsgSender", "Temple_Of_Seth_Create_Msg");
    if (!pSender)
        return FALSE;
    CMsg* pCreateMsg = g_pBSNet->AllocMsg(FALSE);
    pCreateMsg->SetOpcode(0x7CE6);
    BYTE byOne = 1;
    pCreateMsg->WriteBytes(&byOne, 1);
    DWORD dwWorldID = (WORD)dwWorld;
    pCreateMsg->WriteBytes(&dwWorldID, 2);
    pCreateMsg->WriteBytes(&wLayer, 2);
    // The 8 bytes of the value: the message pointer, then the second world DWORD of the
    // handler, which is 0 on the Haroeris path.
    __int64 nMsgPtr = (__int64)(DWORD_PTR)pCreateMsg;
    TriggeredActorStep* pSendStep = pSender->AddStep();
    pSendStep->SetParam("SendMsg", "Type");
    pSendStep->SetParam("ShardManager", "Target");
    pSendStep->SetMsgPtr(&nMsgPtr);
    pMgr->PushCommand(new TriggeredActorCommand("Initialize", "Temple_Of_Haroeris"));
    return TRUE;
}

}  // namespace

// sub_419900 (0x3CDE, __thiscall on the packet): the temple gates by hand from the shard
// manager. The notice (0x300C) is allocated first; then {BYTE kind}:
// 1: {BYTE temple 0 .. 2, BYTE state}: the notice 0xC17 to layer 1 of INS_TEMPLE_DEFAULT.
// 2: {DWORD world A, WORD layer A}: INS_TEMPLE_HARO then {BYTE gate kind, 8 state BYTEs}, the
//    other temples {DWORD world B, WORD layer B, BYTE gate kind} and for Anubis / Isis the 8
//    state BYTEs: the gates are built, the instances bound and given their teleports (Haroeris
//    also its wave spawner), the notice 0xC18 goes to every player.
// 3: {WORD world A, WORD layer A} (and {WORD world B, WORD layer B} but for Haroeris), {BYTE
//    temple, BYTE state}: the layers are unbound; the notice 0xC19 for the temples 0 / 1.
// Every path that does not send the notice releases it (kind 2 / 3 failures, the close of Selkis
// and Neith, an unknown kind; the binary leaks it there).
// A world ID without reference row drops the message (asserted).
void GameMsg_3CDE_TempleGate(CMsg* pMsg)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x300C);
    BYTE byKind = 0;
    pMsg->Read(byKind);
    CGameWorld* pTemplate =
        GetSingleton_CGameWorldMgr()->FindByCodeName(std::string("INS_TEMPLE_DEFAULT", 18));
    if (!pTemplate || !pTemplate->GetRefRow())
    {
        g_pBSNet->ReleaseMsg(pOut);
        return;
    }
    WORD wTemplateWorld = pTemplate->GetID();

    if (byKind == 1)
    {
        BYTE byTemple = 0xFF;
        BYTE byState = 0;
        pMsg->Read(byTemple);
        pMsg->Read(byState);
        if (byTemple > 2)
        {
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        WORD wNotice = 0xC17;
        pOut->WriteBytes(&wNotice, 2);
        pOut->WriteBytes(&byTemple, 1);
        pOut->WriteBytes(&byState, 1);
        pTemplate->SendToInstance(1, pOut);
        return;
    }

    if (byKind == 2)
    {
        DWORD dwWorldA = 0;
        DWORD dwWorldB = 0;
        WORD wLayerA = 0;
        WORD wLayerB = 0;
        BYTE byGateKind = 0;
        BYTE abState[8] = { 0 };
        const BYTE* pRefB = NULL;
        GAME_GATE aGate[4];
        GAME_POINT aTarget[4];
        for (int i = 0; i < 4; ++i)
            aTarget[i].InitTarget();
        WORD wNotice = 0xC18;
        pOut->WriteBytes(&wNotice, 2);
        pMsg->Read(dwWorldA);
        pMsg->Read(wLayerA);
        const BYTE* pRefA =
            GetSingleton_CGameReferenceData()->FindWorldRef(dwWorldA);
        if (!pRefA)
        {
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        BOOL bHaroeris = !Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_HARO");
        if (bHaroeris)
        {
            pMsg->Read(byGateKind);
            int nKind = -1;
            switch (byGateKind)
            {
            case 1:
                nKind = GOBJ_SPAWN_TRADER_THIEF;
                break;
            case 2:
                nKind = GOBJ_SPAWN_HUNTER;
                break;
            case 3:
                if (GetSingleton_CMainProcess()->m_ShardInfo.bTeenage != 1)
                {
                    BSAssertFail();
                    g_pBSNet->ReleaseMsg(pOut);
                    return;
                }
                nKind = GOBJ_SPAWN_NOT_IN_SET;
                break;
            }
            if (nKind != -1)
            {
                aGate[0].info.x.nKind = nKind;
                aGate[1].info.x.nKind = nKind;
            }
            if (byGateKind
                && TempleGate_ReadGates(&aGate[0], &aTarget[0], pRefA, wTemplateWorld, dwWorldA,
                                        wLayerA))
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
            BYTE byNotifyKind = 1;
            pOut->WriteBytes(&byNotifyKind, 1);
            pOut->WriteBytes(&byGateKind, 1);
            for (int i = 0; i < 8; ++i)
            {
                pMsg->Read(abState[i]);
                pOut->WriteBytes(&abState[i], 1);
            }
        }
        else
        {
            pMsg->Read(dwWorldB);
            pMsg->Read(wLayerB);
            pMsg->Read(byGateKind);
            pRefB = GetSingleton_CGameReferenceData()->FindWorldRef(dwWorldB);
            if (byGateKind == 0 || !pRefB)
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
            int nKind = TempleGate_SpawnKind(byGateKind);
            if (nKind != -1)
            {
                for (int i = 0; i < 4; ++i)
                    aGate[i].info.x.nKind = nKind;
            }
            if (TempleGate_ReadGates(&aGate[0], &aTarget[0], pRefA, wTemplateWorld, dwWorldA,
                                     wLayerA)
                || TempleGate_ReadGates(&aGate[2], &aTarget[2], pRefB, wTemplateWorld, dwWorldB,
                                        wLayerB))
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
            if (!Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_SELK")
                && !Util_StrCompareLocale(TempleWorldName(pRefB), "INS_TEMPLE_NEIT"))
            {
                BYTE byNotifyKind = 2;
                pOut->WriteBytes(&byNotifyKind, 1);
                pOut->WriteBytes(&byGateKind, 1);
            }
            else if (!Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_ANUB")
                     && !Util_StrCompareLocale(TempleWorldName(pRefB), "INS_TEMPLE_ISIS"))
            {
                BYTE byNotifyKind = 0;
                pOut->WriteBytes(&byNotifyKind, 1);
                pOut->WriteBytes(&byGateKind, 1);
                for (int i = 0; i < 8; ++i)
                {
                    pMsg->Read(abState[i]);
                    pOut->WriteBytes(&abState[i], 1);
                }
            }
            else
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
        }

        DWORD dwKeyA = GameWorld_MakeKey((WORD)dwWorldA, wLayerA);
        if (!g_pPublicInstanceWorldMgr)
            BSAssertFail();
        CPublicInstance* pInstA = TempleGate_Bind(&dwKeyA);
        if (!pInstA)
        {
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        TempleGate_AddTeleports(pInstA, &aGate[0], &dwKeyA, wTemplateWorld, byGateKind != 0);
        if (!Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_HARO"))
        {
            // Without a world object there is no layer (the binary does not check it again and
            // crashes in GetLayer).
            CGameWorldLayer* pLayer = pInstA->m_pWorld ? pInstA->m_pWorld->GetLayer(wLayerA) : NULL;
            if (pLayer && !TempleGate_StartHaroeris(pLayer, dwKeyA, dwWorldA, wLayerA))
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
        }
        else
        {
            DWORD dwKeyB = GameWorld_MakeKey((WORD)dwWorldB, wLayerB);
            CPublicInstance* pInstB = TempleGate_Bind(&dwKeyB);
            if (!pInstB)
            {
                BSAssertFail();
                g_pBSNet->ReleaseMsg(pOut);
                return;
            }
            TempleGate_AddTeleports(pInstB, &aGate[2], &dwKeyB, wTemplateWorld, TRUE);
        }
        // CompareStringA(0x400, 0) inlined here: the same test as Util_StrCompareLocale.
        if (!Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_HARO"))
            LogPrintf(0, "[%s] Temple gate is now Opened!!", TempleWorldName(pRefA));
        else
            LogPrintf(0, "[%s] And [%s] Temple gate is now Opened!!", TempleWorldName(pRefA),
                      TempleWorldName(pRefB));
        // The broadcast (sub_5F8620) releases the notice.
        GetSingleton_CGameWorldMgr()->Broadcast(pOut);
        return;
    }

    if (byKind == 3)
    {
        WORD wWorldA = 0;
        WORD wWorldB = 0;
        WORD wLayerA = 0;
        WORD wLayerB = 0;
        pMsg->Read(wWorldA);
        pMsg->Read(wLayerA);
        const BYTE* pRefA =
            GetSingleton_CGameReferenceData()->FindWorldRef(wWorldA);
        if (!pRefA)
        {
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            return;
        }
        GetSingleton_CPublicInstanceWorldMgr()->UnbindWorldLayer(wWorldA, wLayerA);
        if (Util_StrCompareLocale(TempleWorldName(pRefA), "INS_TEMPLE_HARO"))
        {
            pMsg->Read(wWorldB);
            pMsg->Read(wLayerB);
            // The row of the second world is looked up and not used.
            GetSingleton_CGameReferenceData()->FindWorldRef(wWorldB);
            GetSingleton_CPublicInstanceWorldMgr()->UnbindWorldLayer(wWorldB, wLayerB);
        }
        std::string strName("Unknown");
        BYTE byTemple = 0xFF;
        BYTE byState = 0;
        pMsg->Read(byTemple);
        pMsg->Read(byState);
        switch (byTemple)
        {
        case 0:
        case 1:
        {
            strName = byTemple == 0 ? "Anubis And Isis" : "Haroeris";
            WORD wNotice = 0xC19;
            pOut->WriteBytes(&wNotice, 2);
            pOut->WriteBytes(&byTemple, 1);
            pOut->WriteBytes(&byState, 1);
            LogPrintf(0, "[%s] Temple gate is now closed!!", strName.c_str());
            GetSingleton_CGameWorldMgr()->Broadcast(pOut);
            break;
        }
        case 2:
            strName = "Selkis And Neith";
            LogPrintf(0, "[%s] Temple gate is now closed!!", strName.c_str());
            g_pBSNet->ReleaseMsg(pOut);
            break;
        default:
            BSAssertFail();
            g_pBSNet->ReleaseMsg(pOut);
            break;
        }
        return;
    }

    BSAssertFail();
    g_pBSNet->ReleaseMsg(pOut);
}

// sub_41A9C0 (0xBCE6): {BYTE 2: WORD world, WORD instance, WORD target world, WORD target
// instance}: the teleports between a temple instance and its target (enter and leave gates of
// the target's reference); {BYTE 5: BYTE result, DWORD JID}: the teleport answer of a player.
void GameMsg_BCE6_TempleTeleport(CMsg* pMsg)
{
    BYTE byType = 0;
    pMsg->Read(byType);
    CGameWorld* pTemplate =
        GetSingleton_CGameWorldMgr()->FindByCodeName(std::string("INS_TEMPLE_DEFAULT"));
    if (!pTemplate)
        return;
    const BYTE* pTemplateRef = pTemplate->GetRef();
    if (!pTemplateRef)
        return;
    WORD wTemplateWorld = *(const WORD*)pTemplateRef;

    if (byType == 2)
    {
        WORD wWorldID;
        WORD wInstanceID;
        WORD wTargetWorld;
        WORD wTargetInstance;
        pMsg->Read(wWorldID);
        pMsg->Read(wInstanceID);
        pMsg->Read(wTargetWorld);
        pMsg->Read(wTargetInstance);
        if (wWorldID == 0xFFFF)
            BSAssertFail();
        if (wTargetWorld == 0xFFFF)
            BSAssertFail();
        DWORD dwTargetKey = MAKELONG(wTargetWorld, wTargetInstance);
        const BYTE* pWorldRef = GetSingleton_CGameReferenceData()->FindWorldRef(wWorldID);
        const BYTE* pTargetRef = GetSingleton_CGameReferenceData()->FindWorldRef(wTargetWorld);
        GAME_GATE aGate[2];
        GAME_POINT aTarget[2];
        for (int i = 0; i < 2; ++i)
            aTarget[i].InitTarget();
        if (!pWorldRef || !pTargetRef)
        {
            BSAssertFail();
            return;
        }
        aGate[0].info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
        aGate[1].info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;

        if (!aGate[0].point.ReadEnterGate(&aTarget[0], pTargetRef))
        {
            BSAssertFail();
            return;
        }
        aGate[0].point.dw00 = GameWorld_MakeKey(wWorldID, wInstanceID);
        aTarget[0].dw00 = 2;
        aTarget[0].dw08 = GameWorld_MakeKey(wTargetWorld, wTargetInstance);
        aGate[0].info.vecPoint.push_back(aTarget[0]);

        if (!aGate[1].point.ReadLeaveGate(&aTarget[1], pTargetRef))
        {
            BSAssertFail();
            return;
        }
        aGate[1].point.dw00 = GameWorld_MakeKey(wTargetWorld, wTargetInstance);
        aTarget[1].dw00 = 2;
        aTarget[1].dw08 = GameWorld_MakeKey(wTemplateWorld, 1);
        aGate[1].info.vecPoint.push_back(aTarget[1]);

        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
        if (!pWorld)
        {
            BSAssertFail();
            return;
        }
        if (!pWorld->GetLayer(wInstanceID))
        {
            BSAssertFail();
            return;
        }
        CPublicInstance* pTarget = GetSingleton_CPublicInstanceWorldMgr()->Find(&dwTargetKey);
        if (!pTarget)
        {
            BSAssertFail();
            return;
        }
        if (pTarget->m_pWorld)
        {
            GetSingleton_CGameWorldMgr()->CreateTeleport("INS_TEMPLE_SETH_TELEPORT", &aGate[0]);
            GetSingleton_CGameWorldMgr()->CreateTeleport("INS_TEMPLE_TELEPORT", &aGate[1]);
            pTarget->m_pWorld->CheckWorldLayer((const WORD*)&dwTargetKey);
        }
    }
    else if (byType == 5)
    {
        BYTE byResult;
        DWORD dwJID;
        pMsg->Read(byResult);
        pMsg->Read(dwJID);
        CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
        if (!pPC)
            return;
        if (byResult != 1)
        {
            pMsg->m_wReadPos = pMsg->m_wWritePos;
            DWORD dwResult = byResult;
            WORD wError;
            GetSingleton_CGameWorldMgr()->ToErrorCode(&wError, &dwResult);
            pPC->SendError(0xB05A, wError);
        }
        pPC->OnTeleportRequest(pMsg);
    }
    else
    {
        BSAssertFail();
    }
}

// sub_41B220 (0x3CE8, packet in eax): {WORD world, WORD instance, BYTE} as the notice 0xC1A
// (0x300C) to the players of the instance.
void GameMsg_3CE8_GameWorldRemainTime(CMsg* pMsg)
{
    WORD wWorldID;
    WORD wInstanceID;
    BYTE byValue;
    pMsg->Read(wWorldID);
    pMsg->Read(wInstanceID);
    pMsg->Read(byValue);
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
    if (!pWorld || !pWorld->GetLayer(wInstanceID))
        return;
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x300C);
    WORD wNotice = 0xC1A;
    pOut->WriteBytes(&wNotice, 2);
    pOut->WriteBytes(&byValue, 1);
    // Slot 25 (SendToInstance) releases the notice.
    pWorld->SendToInstance(wInstanceID, pOut);
}

// sub_41B320: a jump to sub_676AA0 (0x34FE).
void GameMsg_34FE_ScheduleNotify(CMsg* pMsg)
{
    CGame_ScheduleExecutor::OnMsg34FE(pMsg);
}


// sub_41B330 (code name in eax, game pushed): the objects in the order of the object map.
CGObj* CGame::FindObjectByCodeName(const std::string& strCodeName)
{
    for (GameObjectMap::iterator it = m_mapObject.begin(); it != m_mapObject.end(); ++it)
    {
        CGObj* pObj = it->second;
        if (pObj && GObj_Cast(pObj)->GetCodeName())
        {
            if (!strCodeName.compare(GObj_Cast(pObj)->GetCodeName()))
                return pObj;
        }
    }
    return NULL;
}

// sub_41B3C0 (0xBD1B, packet in esi): {DWORD JID}: the packet itself goes to the client.
void GameMsg_BD1B_InstanceEnterCheckAck(CMsg* pMsg)
{
    DWORD dwJID;
    pMsg->Read(dwJID);
    CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
    if (pPC)
        pPC->SendClientMsg(pMsg);
}

// sub_41B420 (0x3542, packet in esi): {BYTE 0: DWORD, string / 1: DWORD, BYTE} of the siege.
void GameMsg_3542_SiegeFortressIntroduction(CMsg* pMsg)
{
    BYTE byType = 0xFF;
    DWORD dwID = 0xFFFFFFFF;
    pMsg->Read(byType);
    pMsg->Read(dwID);
    if (byType == 0)
    {
        std::string strName;
        *pMsg >> strName;
        GetSingleton_CSiegeFortressMgr()->SetIntroduction(dwID, &strName);
    }
    else if (byType == 1)
    {
        pMsg->Read(byType);
        GetSingleton_CSiegeFortressMgr()->SetIntroductionPermission(dwID, byType);
    }
    else
    {
        BSAssertFail();
    }
}

// ---------------------------------------------------------------------------------------------
// Timer jobs

// sub_41D370: every 10 s of the 1 s job. The count of the period goes into the ring of ten;
// the shown value is always slot 0 of the ring, not the slot just written.
void CGame::StoreQueryCounts()
{
    g_adwQueryCountHistory[g_nQueryCountSlot] = g_dwQueryCountSum;
    g_dwQueryCountSum = 0;
    g_dwQueryCountSeconds = 0;
    g_nQueryCountSlot = (g_nQueryCountSlot + 1) % 10;
    g_dwQueryCountShown = g_adwQueryCountHistory[0];
}

// GetTickCount_wrap_2 (0x41D3C0, the record in esi): the end of a timed pass. Adds the time
// since dwStartTick; after dwPeriod passes the average replaces both copies and the sums restart.
void GAME_TICK_STAT::End()
{
    DWORD dwElapsed = GetTickCount() - dwStartTick;
    ++dwCount;
    dwSum += dwElapsed;
    if (dwCount >= dwPeriod)
    {
        DWORD dwAverage = dwSum / dwPeriod;
        dw00 = 0;
        dwAverageCopy = dwAverage;
        this->dwAverage = dwAverage;
        dwSum = 0;
        dwCount = 0;
    }
}

// sub_414140
void CGame::OnTimer_1s()
{
    static DWORD s_dwLastTick = GetTickCount();
    DWORD dwNow = GetTickCount();
    DWORD dwElapsed = dwNow - s_dwLastTick;
    if (!g_pLobby)
        BSAssertFail();
    float fElapsed = (float)((double)dwElapsed / 1000.0);
    g_pLobby->RemoveStalePlayers(fElapsed);
    g_dwGameSecondElapsed += dwElapsed;
    if (g_dwGameSecondElapsed >= 1000)
    {
        g_dwQueryCountSum += InterlockedExchange(&g_lQueryCount, 0);
        if (++g_dwQueryCountSeconds >= 10)
            StoreQueryCounts();
        g_dwGameSecondElapsed -= 1000;
    }
    s_dwLastTick = dwNow;
    m_OverlappedJobMgr.Update();
}

// 0x414100
void CGame::OnTimer_AI()
{
    if (!g_pGameAI)
        BSAssertFail();
    g_pGameAI->Update();
}

// sub_413FB0
void CGame::OnTimer_10min()
{
    int nCount = (int)m_vecPC.size();
    for (int i = 0; i < nCount; ++i)
    {
        CGObjPC* pPC = m_vecPC[i];
        if (pPC->Field1CF0())
            ((CGObjNPCNPC*)pPC)->UpdateQuotationStock();
    }

    SYSTEMTIME stPrevious = m_LocalTime;
    GetLocalTime(&m_LocalTime);
    if (stPrevious.wDay != m_LocalTime.wDay)
    {
        // As many steps as the map had players.
        GamePCMap::iterator it = m_mapPCByJID.begin();
        size_t nPlayers = m_mapPCByJID.size();
        for (size_t n = 0; n < nPlayers; ++n, ++it)
            it->second->OnDayChanged();
    }
}

// 0x414120
void CGame::OnTimer_GameWorld()
{
    GetSingleton_CGameWorldMgr()->Update();
}

// MainTimer_BroadcastGuildWarState (0x41af40)
void CGame::OnTimer_GuildWar()
{
    if (!g_pGuildWarManager)
        BSAssertFail();
    g_pGuildWarManager->BroadcastState();
}

// sub_414250
void CGame::OnTimer_Weather()
{
    m_Map.OnTimeChanged(FALSE);
}

// ---------------------------------------------------------------------------------------------
// The main loop

// sub_413840
void CGame::Update(float fElapsed)
{
    if (fElapsed == 0.0)
        return;
    if (fElapsed < 0.0)
        fElapsed = 0.0f;
    else if (!(1.0 > fElapsed))
        fElapsed = 1.0f;

    g_fGameUpdateElapsed = g_fGameUpdateElapsed + fElapsed;
    g_fGameSlowElapsed = g_fGameSlowElapsed + fElapsed;
    float fFrame = fElapsed + m_fFrameElapsed;
    m_fFrameElapsed = fFrame;
    if (!(m_fFrameTime > fFrame))
    {
        m_fFrameElapsed = fFrame - m_fFrameTime;
        UpdateObjects();
        Caravan::UpdateAll();
#ifndef OPENVSRO_NO_UI
        if (g_bDisplayWindowUpdate && g_pDisplayWindowGame)
            GetSingleton_CDisplayWindowGame()->DrawFrame();
#endif
        m_Timer.Tick((DWORD)(int)(g_fGameUpdateElapsed * 1000.0));
        g_GameScheduleExecutor.TickAllJobs();                       // 0x9759D0
        g_fGameUpdateElapsed = 0.0f;
    }

    if ((int)(m_fFrameTime * 1000.0) >= (int)(g_dwUpdateAverage + g_SlowPassStat.dwAverage)
        || g_fGameSlowElapsed >= 3.0f)
    {
        g_SlowPassStat.dwStartTick = GetTickCount();
        UpdateSlow();
        g_SlowPassStat.End();
        g_fGameSlowElapsed = 0.0f;
    }
}

// sub_413B30
void CGame::UpdateObjects()
{
    float fElapsed = g_fGameUpdateElapsed;

    // The network messages of the players.
    g_dwMsgStartTick = GetTickCount();
    try
    {
        for (CharLink* pLink = CharLink::IterFirst(); pLink; )
        {
            CGObj* pObj = LinkedObject<CGObjChar>(pLink);
            ((CGObjPC*)pObj)->PumpNetMsg();
            if (GObj_Cast(pObj)->GetLifeState() == 3)
            {
                ((CGObjChar*)pObj)->OnRemoveRequested();
                if (GObj_Cast((CGObjChar*)pObj)->IsPC() == 1)
                {
                    OnPCDisconnected((CGObjPC*)pObj);
                    pLink = CharLink::IterNext();
                    continue;
                }
                RemoveObject(pObj);
            }
            pLink = CharLink::IterNext();
        }
    }
    catch (...)
    {
        WriteFatalLogPumpNetMsg();
    }
    g_dwMsgTickSum += GetTickCount() - g_dwMsgStartTick;
    if (++g_dwMsgCount >= g_dwMsgAveragePeriod)
    {
        g_dwMsgC669E4 = 0;
        g_dwMsgAverageCopy = g_dwMsgAverage = g_dwMsgTickSum / g_dwMsgAveragePeriod;
        g_dwMsgTickSum = 0;
        g_dwMsgCount = 0;
    }

    // The update of the players.
    g_dwUpdateStartTick = GetTickCount();
    try
    {
        for (CharLink* pLink = CharLink::IterFirst(); pLink; )
        {
            CGObj* pObj = LinkedObject<CGObjChar>(pLink);
            if (pObj)
            {
                GObj_Cast(pObj)->Update(fElapsed);
                if (GObj_Cast(pObj)->GetLifeState() == 3)
                {
                    ((CGObjChar*)pObj)->OnRemoveRequested();
                    if (GObj_Cast((CGObjChar*)pObj)->IsPC() == 1)
                    {
                        OnPCDisconnected((CGObjPC*)pObj);
                        pLink = CharLink::IterNext();
                        continue;
                    }
                    RemoveObject(pObj);
                }
            }
            pLink = CharLink::IterNext();
        }
    }
    catch (...)
    {
        WriteFatalLogUpdate();
    }

    // The other objects: the skill objects, the event daemons, the structures.
    UpdateLinkedObjects<CGSkillObject>(this, fElapsed);
    UpdateLinkedObjects<CGEventDaemon>(this, fElapsed);
    UpdateLinkedObjects<CGObjStruct>(this, fElapsed);

    g_dwUpdateTickSum += GetTickCount() - g_dwUpdateStartTick;
    if (++g_dwUpdateCount >= g_dwUpdateAveragePeriod)
    {
        g_dwUpdateC669C8 = 0;
        g_dwUpdateAverage = g_dwUpdateAverageCopy = g_dwUpdateTickSum / g_dwUpdateAveragePeriod;
        g_dwUpdateTickSum = 0;
        g_dwUpdateCount = 0;
    }
}

// sub_4139B0
void CGame::UpdateItems(float fElapsed)
{
    GameItemMap::iterator it = m_mapItem.begin();
    while (it != m_mapItem.end())
    {
        GameItemMap::iterator itNext = it;
        ++itNext;
        CGItem* pItem = it->second;
        if (!pItem)
        {
            BSAssertFail();
            m_mapItem.erase(it);
            it = itNext;
            continue;
        }
        try
        {
            GObj_Cast((CGObj*)pItem)->Update(fElapsed);
            BYTE byState = GObj_Cast((CGObj*)pItem)->GetLifeState();
            if (byState != 2 && byState != 3)
                BSAssertFail();
            if (byState == 3)
            {
                m_mapItem.erase(it);
                if (pItem->Field14C())
                    BSAssertFail();
                RemoveObject((CGObj*)pItem);
            }
        }
        catch (...)
        {
            m_mapItem.erase(it);
            LogPrintf(0x2000001, "exception occured while updating Item (now erased)");
        }
        it = itNext;
    }
}

// sub_4140B0
void CGame::UpdateSlow()
{
    float fElapsed = g_fGameSlowElapsed;
    m_Time.Restart();
    m_Time.Advance();
    UpdateItems(fElapsed);
    GetSingleton_CQuestManager();
    Quest::CQuestManager::Update();
}

// ---------------------------------------------------------------------------------------------
// Initialisation

// sub_413590
void CGame::InitializeMonitors()
{
    MonitorGraph_AddCounterLocked(0x3020001, "Obj Count", NewMonitor(ReadObjectCount));
    MonitorGraph_AddCounterLocked(0x3020002, "DBQuery Count", NewMonitor(ReadQueryCount));
    MonitorGraph_AddCounterLocked(0x3020003, "Game Update", NewMonitor(ReadUpdateAverage));
    MonitorGraph_AddCounterLocked(0x3020004, "Msg Dispatch", NewMonitor(ReadMsgAverage));
}

// sub_413670
BOOL CGame::LoadInitialResources()
{
    // The data path of the map.
    std::string strPath(g_ServerGlobals.szModuleDir);
    strPath.append("\\");

    if (!m_Map.Initialize(strPath.c_str()))
    {
        LogPrintf(0x2000000, "Failed to initialize Map");
        return FALSE;
    }
    LogPrintf(0, "Successfully Map Initialized !!!");
    if (!m_Map.InitializeStructures())
    {
        LogPrintf(0x2000000, "Failed to initialize Buildings");
        return FALSE;
    }
    LogPrintf(0, "All Structures are Initialized !!!");
    if (!g_pGameAI)
        BSAssertFail();
    if (!GameAI_Initialize())
    {
        LogPrintf(0x2000000, "Failed to initialize Game AI");
        return FALSE;
    }
    LogPrintf(0, "Successfully A.I. System Initialized !!!");
    return TRUE;
}

// InitializeGame
BOOL CGame::Initialize()
{
    m_Time.Start();
    GetLocalTime(&m_LocalTime);

    const char* pszLocale = GameConfig_GetValue("LOCALE");
    int nLocale = 0;
    if (pszLocale)
    {
        if (CompareNoCase(pszLocale, "LOCALE_CHINA") == CSTR_EQUAL)
            nLocale = 1;
        else if (CompareNoCase(pszLocale, "LOCALE_KOREA") == CSTR_EQUAL)
            nLocale = 0;
        else if (CompareNoCase(pszLocale, "LOCALE_TAIWAN") == CSTR_EQUAL)
            nLocale = 2;
        else if (!StrCmpI_Locale(pszLocale, "LOCALE_JAPAN"))
            nLocale = 3;
        else if (!StrCmpI_Locale(pszLocale, "LOCALE_ENGLISH"))
            nLocale = 4;
        else if (!StrCmpI_Locale(pszLocale, "LOCALE_VIETNAM"))
            nLocale = 5;
        else
        {
            BSMessageBoxPrintf("Unknown Locale Info!!! [%s]", pszLocale);
            return FALSE;
        }
    }
    m_NameFilter.m_nLanguage = nLocale;

    char szDir[1024] = { 0 };
    _getcwd(szDir, 512);
    std::string strFilter(szDir);
    strFilter.append("\\AbuseFilter.txt", 16);
    if (!m_NameFilter.LoadFromFile(strFilter.c_str()))
    {
        BSMessageBoxPrintf("Can't find AbuseFilter.txt !!!");
        return FALSE;
    }

    CollectGameServerIDs();
    g_wGameServerIndex = GetGameServerIndex(g_pSelfBody->wID);
    GameInit_ParamDefs();
    GameConfig_LoadRates();
    if (g_bGObjCountEnabled == 1)
        g_dwServerDumpFlags |= SERVER_DUMP_CUSTOM;

    if (g_PCDataBuffer.m_pBuffer)
        BSAssertFail();
    ReserveGameBuffer(&g_PCDataBuffer, 10000000);
    ReserveGameBuffer(&g_GuildDataBuffer, 10000);

    m_fFrameTime = 0.033333335f;
    m_nFPS = 30;
    if (!g_pManager_D6A9B4)
        BSAssertFail();
    g_pManager_D6A9B4->Initialize();

    if (!m_GObjFactory.Create())
    {
        LogPrintf(0x2000000, "Failed To Create Obj Factory");
        return FALSE;
    }
    if (!GetSingleton_CSiegeFortressMgr()->Initialize())
    {
        LogPrintf(0x1000000, "Initialize Siege Fortress Manager Failed");
        return FALSE;
    }
    LogPrintf(0, "Siege Fortress Manager is successfully initialized");
    if (!GetSingleton_CGameWorldMgr()->Initialize())
    {
        LogPrintf(0x2000000, "Initialize GameWorld Failed!!");
        return FALSE;
    }
    LogPrintf(0, "GameWorld Instance Manager initialized");
    if (!LoadInitialResources())
    {
        LogPrintf(0x2000000, "Failed To Load Initial Resource");
        return FALSE;
    }
    LogPrintf(0, "Initial Resources are successfully loaded");
    if (!OverlappedMsgManager_Create())
    {
        LogPrintf(0x2000000, "Failed To Create Overlapped Msg Manager");
        return FALSE;
    }

    // The weather (time) job: 600000 ms shared by the active regions, 1 .. 120 s.
    int nRegions = CountActiveRegions();
    if (nRegions > 0)
    {
        DWORD dwInterval = 600000 / nRegions;
        if (dwInterval < 1000)
            dwInterval = 1000;
        else if (dwInterval >= 120000)
            dwInterval = 120000;
        m_Timer.Register(dwInterval, this, &CGame::OnTimer_Weather);
    }
    else
    {
        LogPrintf(0x2000000, "there is no region loaded!!!!");
    }

    static const struct
    {
        DWORD           dwInterval;
        void (CGame::*pfn)();
    }
    s_aJob[] =
    {
        { 1000,     &CGame::OnTimer_1s },
        { 300,      &CGame::OnTimer_AI },
        { 600000,   &CGame::OnTimer_10min },
        { 300,      &CGame::OnTimer_GameWorld },
        { 10000,    &CGame::OnTimer_GuildWar },
    };
    for (int i = 0; i < _countof(s_aJob); ++i)
    {
        m_Timer.Add(s_aJob[i].dwInterval, this, s_aJob[i].pfn);
    }
    LogPrintf(0, "Scheduled Jobs are successfully registered");

    SkillSystem_Initialize();
    LogPrintf(0, "Skill System is successfully initialized");
    GetSingleton_CGMLevelManager()->Init();                         // sub_829BE0
    LogPrintf(0, "Security Manager is successfully initialized");
    GetSingleton_CPartyManager();
    LogPrintf(0, "Party Manager is successfully created");
    GetSingleton_CFMarketManager();
    LogPrintf(0, "FMarket Manager is successfully created");
    GetSingleton_CGuildManager()->Load();
    LogPrintf(0, "Guild Manager is successfully created");
    GetSingleton_CTrainingCampManager()->Load();
    LogPrintf(0, "Training Camp Manager is successfully created");
    GetSingleton_CGShopFactory()->Build();
    LogPrintf(0, "Silkmall is successfully initialized");
    InitializeMonitors();
    LogPrintf(0, "Server Monitors are successfully initialized");
    GetSingleton_CQuestManager()->Initialize();
    LogPrintf(0, "Quest Manager Successfully initialized");
    GetSingleton_CSiegeFortressMgr()->OnGameWorldsCreated();
    LogPrintf(0, "Siege Fortress Manager initialized After CreateGameWorld");

    // The other game servers of the farm that are up already.
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (pBody->pShard == g_pSelfBody->pShard && pBody->nState == 5 && pBody != g_pSelfBody)
        {
            WORD wBodyID = pBody->wID;
            GetSingleton_CGame()->OnGameServerUp(wBodyID);
            GetSingleton_CMap();
            CMap::SetGameServerOnline(pBody->wID, TRUE);
        }
    }

    // The town guard.
    const BYTE* pRefObj;
    {
        std::string strCodeName("NPC_CH_SOLDIER_EM1");
        pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    CharData charData;
    CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(
        GetSingleton_CShardDB()->GetTable(7)->CreateRecord());
    pCOS->InitData();
    pCOS->SetColumn(&InstanceCOSData::RefCharID, ((const RefObjCommon*)pRefObj)->ID);
    pCOS->SetColumn(&InstanceCOSData::HP, ((const RefObjChar*)pRefObj)->MaxHP);
    pCOS->SetColumn(&InstanceCOSData::MP, ((const RefObjChar*)pRefObj)->MaxMP);
    m_pTownGuard = CGObjFactory::CreateNPC(1, pCOS, 0, &charData, 1);
    // A guard that could not be made is not used (the original calls it through NULL).
    if (!m_pTownGuard)
        LogPrintf(0x2000000, "Can't instantiate town guard [NPC_CH_SOLDIER_MOVE_EM1]");
    else
        ((CGObjChar*)((CGObj*)m_pTownGuard))->OnTownGuardCreated();
    charData.Clear();

    g_GameScheduleExecutor.m_dw14 = g_bEnableScheduleJobLogFatal;
    g_GameScheduleExecutor.CreateJobList();                         // sub_9757C0
    g_GameScheduleExecutor.RegisterDefaultJobs();                   // sub_676490

    if (GetSingleton_CMainProcess()->GetShardInfo().bFlagEvent == 1
        && !GetSingleton_CFlagWorldManager()->Initialize())
    {
        LogPrintf(0x2000001, "Check!! Failed to initialize flag world manager");
        return FALSE;
    }
    if (GetSingleton_CMainProcess()->GetShardInfo().IsBattleArenaEnabled() == 1
        && !GetSingleton_CBattleArenaManager()->Initialize())
    {
        LogPrintf(0x2000000, "Check!! Failed to initialize Battle Arena manager");
        return FALSE;
    }

    LogPrintf(0, "InitializeGame() Succeeded!");
    GameInit_60C6C0();
    if (GetSingleton_CMainProcess()->GetShardInfo().bServerEventSystem == 1
        && !GetSingleton_CServerEventMiddleman()->Initialize())
    {
        LogPrintf(0x2000001, "Failed to Initialize ServerEventMiddleman");
        return FALSE;
    }
    return TRUE;
}

// sub_411E50 (chunk 111; the pair is built by sub_41D260, inserted by sub_41D0F0)
void TriggeredActorStep::SetMsgPtr(const __int64* pnValue)
{
    std::string strKey("MsgPtr", 6);
    m_mapValue.insert(ValueMap::value_type(strKey, *pnValue));
}
