#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/InstanceCOS.h"
#include "BSLib/SingletonT.h"

// The calls CGame (Game.cpp, GameMsg.cpp) makes into the managers and objects of later parts.
// Each block names the owner; the owner replaces the declarations with its class.

class CMsg;

class CGObj;

class CGObjPC;

class CGObjChar;

class CGItem;

class CLobby;

// ---------------------------------------------------------------------------------------------
// Provided by GS20 / GS34 (CGObj, the base of every object): virtual slots in the comments.

// GObj_OnRemoveRequested: CGObjChar::OnRemoveRequested (slot 390).

// GObj_OnTownGuardCreated: CGObjChar::OnTownGuardCreated (slot 391).

// +0x14C of an item (CGItem::Field14C, GItem.h).

// GObjPC_OnTimer10Min: CGObjNPCNPC::UpdateQuotationStock (sub_4C8B90; asm 0x41400A: the entries of CGame +0x2224 with a quotation list (+0x1CF0) are NPCs; LINKGAP pass 3).

// The object lists of the update are the class links (BSNet\Session.h): CClassLink<CGObjChar>
// 0xC825F0 (the characters, link +0x178), CClassLink<CGSkillObject> 0xC825D8,
// CClassLink<CGObjStruct> 0xC82608 and CClassLink<CGEventDaemon> 0xC826DC (link +0x14C).

// The last object the update reached (written by the objects; 0xC825C4 .. 0xC825CC).
extern DWORD        g_dwLatestUpdatedTID;       // 0xC825C4

extern DWORD        g_dwLatestProcessedMsgID;   // 0xC825C8

extern const char*  g_pszLatestCodename;        // 0xC825CC

// ---------------------------------------------------------------------------------------------
// Provided by the settings part of the game server (globals of the start-up)

// The data path 0xD6769C is g_ServerGlobals.szModuleDir (ServerFramework\ServerConfig.h, block
// 0xD67550), 0xC82794 the framework's g_pServerFrameWindow and 0xC8279C its g_pSelfBody (the
// server ID is its wID).

// 0xC82514: the 1-based position of this game server (CGame::GetGameServerIndex; Game.cpp).
extern WORD         g_wGameServerIndex;         // 0xC82514

// g_bGObjCountEnabled, g_bDisplayWindowUpdate, g_bEnableScheduleJobLogFatal, GameConfig_GetValue and GameConfig_LoadRates
// (sub_427050): GameConfig.h.
// sub_4B3960 (GParamKeeper.cpp): the parameter definitions into g_mapParamDef.
void GameInit_ParamDefs();

// The two start-up buffers are g_PCDataBuffer 0xC66A00 (10000000 bytes) and g_GuildDataBuffer
// 0xC66A14 (10000 bytes), CStreamBuffer objects (GObjPCProvidedB.h, defined in Game.cpp).

// 0xD161F4 / 0xD16208, sub_9757C0 and sub_676490 are g_GameScheduleExecutor, its m_dw14,
// CScheduleExecutor::CreateJobList and CGame_ScheduleExecutor::RegisterDefaultJobs
// (GameSJ_TempleOfSelkisAndNeithGate.h).

// Counter of the queries (the "DBQuery Count" monitor; summed by the 1 s job). Game.cpp.
extern volatile LONG g_lQueryCount;             // 0xC825D4

// ---------------------------------------------------------------------------------------------
// Singletons of later parts (getter in the comment; every getter asserts without the object)

class CPartyManager;            // 0xD6A990 sub_41BAA0

class CFMarketManager;          // 0xD6A954 sub_41BAE0

class CGuildManager;            // 0xD6A994 sub_41BAC0, vf1 Initialize

class CTrainingCampManager;     // 0xD6A99C sub_41CEA0, vf1 Initialize, vf2 Clear

class CGShopFactory;            // 0xD6A9E4 sub_41D050 (ShopAppFactory.h)

class CFlagWorldManager;        // 0xD6A9F4 sub_41D090

class CBattleArenaManager;      // 0xD6A9FC sub_41D0B0

class CDisplayWindow;           // 0xD6A980 sub_41CEC0 (DisplayWindow.h)

class CCallUserMgr;             // 0xD6A98C sub_41CEE0 (CallUserMgr.h)

class CVoteManager;          // 0xD6A9A0 sub_41CE80

class CMessengerMgr;          // 0xD6A998 sub_41CE60

class CManager_D6A9B0;          // 0xD6A9B0

class CManager_D6A9B4;          // 0xD6A9B4

class CGameAI;                  // 0xD6A96C

class CAssociationReputationMgr;         // 0xD6A988

#define g_pPartyManager (CSingletonT<CPartyManager>::ms_pInstance)

#define g_pFMarketManager (CSingletonT<CFMarketManager>::ms_pInstance)

#define g_pGuildManager (CSingletonT<CGuildManager>::ms_pInstance)

// sub_41BAA0
inline CPartyManager* GetSingleton_CPartyManager()
{
    if (!g_pPartyManager)
        BSAssertFail();
    return g_pPartyManager;
}

// sub_41BAE0
inline CFMarketManager* GetSingleton_CFMarketManager()
{
    if (!g_pFMarketManager)
        BSAssertFail();
    return g_pFMarketManager;
}

// sub_41BAC0
inline CGuildManager* GetSingleton_CGuildManager()
{
    if (!g_pGuildManager)
        BSAssertFail();
    return g_pGuildManager;
}

extern CManager_D6A9B0* g_pManager_D6A9B0;

extern CManager_D6A9B4* g_pManager_D6A9B4;      // 0xD6A9B4

#define g_pGameAI (CSingletonT<CGameAI>::ms_pInstance)

#define g_pGuildWarManager (CSingletonT<CAssociationReputationMgr>::ms_pInstance)

#define g_pDisplayWindowGame (CSingletonT<CDisplayWindow>::ms_pInstance)            // 0xD6A980

#define g_pTrainingCampManager (CSingletonT<CTrainingCampManager>::ms_pInstance)

#define g_pShopFactory (CSingletonT<CGShopFactory>::ms_pInstance)

extern CFlagWorldManager* g_pFlagWorldManager;  // 0xD6A9F4

extern CBattleArenaManager* g_pBattleArenaManager;      // 0xD6A9FC

#define g_pCallUserMgr (CSingletonT<CCallUserMgr>::ms_pInstance)

#define g_pVoteManager (CSingletonT<CVoteManager>::ms_pInstance)

#define g_pMessengerMgr (CSingletonT<CMessengerMgr>::ms_pInstance)

#define g_pLobby (CSingletonT<CLobby>::ms_pInstance)

GAME_SINGLETON_GETTER(CMessengerMgr, GetSingleton_CMessengerMgr, g_pMessengerMgr)  // 0x41CE60

GAME_SINGLETON_GETTER(CVoteManager, GetSingleton_CVoteManager, g_pVoteManager)       // 0x41CE80

GAME_SINGLETON_GETTER(CTrainingCampManager, GetSingleton_CTrainingCampManager,
                      g_pTrainingCampManager)                                           // 0x41CEA0

#ifndef OPENVSRO_NO_UI
GAME_SINGLETON_GETTER(CDisplayWindow, GetSingleton_CDisplayWindowGame,
                      g_pDisplayWindowGame)                                             // 0x41CEC0
#endif

GAME_SINGLETON_GETTER(CCallUserMgr, GetSingleton_CCallUserMgr, g_pCallUserMgr)        // 0x41CEE0

GAME_SINGLETON_GETTER(CGShopFactory, GetSingleton_CGShopFactory, g_pShopFactory)       // 0x41D050

GAME_SINGLETON_GETTER(CFlagWorldManager, GetSingleton_CFlagWorldManager,
                      g_pFlagWorldManager)                                              // 0x41D090

GAME_SINGLETON_GETTER(CBattleArenaManager, GetSingleton_CBattleArenaManager,
                      g_pBattleArenaManager)                                            // 0x41D0B0

GAME_SINGLETON_GETTER(CAssociationReputationMgr, GetSingleton_CGuildWarManager,
                      g_pGuildWarManager)                                               // 0x41D2E0

GAME_SINGLETON_GETTER(CManager_D6A9B4, GetSingleton_D6A9B4, g_pManager_D6A9B4)         // 0x41D300

// sub_41BC40
inline CGameAI* GetSingleton_CGameAI()
{
    if (!g_pGameAI)
        BSAssertFail();
    return g_pGameAI;
}

// sub_41BC60
inline CLobby* GetSingleton_CLobby()
{
    if (!g_pLobby)
        BSAssertFail();
    return g_pLobby;
}

// sub_41BCA0
inline CGObjFactory* GetSingleton_CGObjFactory()
{
    if (!g_pGObjFactory)
        BSAssertFail();
    return g_pGObjFactory;
}

// sub_644CB0: CFlagWorldManager::Initialize (FlagWorld.h).
// ReturnConst_1_3 (a folded "return TRUE"; the call 0x4130A4): the overlapped message manager is
// created by this empty initializer (LINKGAP pass 3: bodies). The battle arena's (call 0x41350F)
// is CBattleArenaManager::Initialize.
inline BOOL OverlappedMsgManager_Create()
{
    return TRUE;
}

// sub_5893E0 (skills), sub_829BE0 (security), sub_57FE70 (quests), sub_62E980 (after the game
// worlds), sub_60C6C0, sub_60C610 (TrijobMgr.h). sub_6157E0: CManager_D6A9B4::Initialize.
void SkillSystem_Initialize();

// SecurityManager_Initialize: CGMLevelManager::Init (sub_829BE0, asm 0x413217; LINKGAP pass 3).

// sub_62E980: CSiegeFortressMgr::OnGameWorldsCreated (SiegeFortress.h).
// GameInit_60C6C0, Caravan::UpdateAll (sub_60C610): TrijobMgr.h.

// The siege fortress manager's vf1 (Initialize): FALSE on failure.
// CSiegeFortressMgr::Initialize (SiegeFortress.h).
// sub_5F5B60: the game world instances (BYTE, 0 on failure).
// CGameWorldMgr::Initialize: GameWorldMgr.h.
// sub_5F7390 (in eax): the 300 ms pass of the game worlds.
// CGameWorldMgr::Update: GameWorldMgr.h.
// The regions of a game world: the object +8 of the world holds them in a map at +0xC.
class CRegion;

// sub_54B1D0 / sub_54B300: the AI system.
BOOL GameAI_Initialize();

// sub_5B9840 / sub_5B9810: CAssociationReputationMgr::BroadcastState / RequestState
// (AssociationReputationMgr.h).

// GameServer_ClearGlobalMap: g_mapParamDef.clear() (STL_tree_EraseSubtree_Proactor_wrap_2
// 0x4B40A0, rizin: the map 0xCD3110; LINKGAP pass 3).
// GameSchedule_TickAllJobs: g_GameScheduleExecutor.TickAllJobs() (0x9759D0, the GS instance
// with the object 0xD161F4 built in; LINKGAP pass 3).

// sub_93B220 is the server body list of the framework (g_pServerBodyList).

// The character data the guard is created with: CharData (CharData.h). CDBConnPool_GetConnAt
// (0x4077F0, pool in ecx, index in esi) gives the table of the slot (7: _CHARCOS, CInstanceCOS);
// CDBTable::CreateBoundHelper (0x9721E0, connection in edi) is CDBTable::CreateRecord of BSLib.
// The setters sub_426540 / sub_426510 / sub_4264E0 are the column setters of CInstanceCOS
// (RefCharID, HP, MP; SR_RECORD_PARTS SetColumn).
class CDBRecord;

// ShardDB_GetConnAt: CShardDB::GetTable (CDBConnPool_GetConnAt 0x4077F0 = SR_ShardManager 0x4013D0; LINKGAP pass 3).

// DBTable_CreateBoundHelper: CDBTable::CreateRecord (0x9721E0 = SR_ShardManager 0x6B25F0; LINKGAP pass 3).

// sShardInfo::IsBattleArenaEnabled (sub_426410): ServerCommon/ShardInfo.h.
// sub_66F200 (middleman in esi): CServerEvent_Middleman::Initialize (ServerEvent.h).
// sub_94EAB0 (a monitor value of the server window) is MonitorGraph_AddCounterLocked and the
// record MONITOR_COUNTER (ServerFramework\MonitorGraph.h); the callbacks are in Game.cpp.

// The timing record of a pass (Game.cpp; the slow pass at 0xC669AC). The update and the
// message pass keep the same shape in single globals (0xC669C8 / 0xC669E4, inlined).
struct GAME_TICK_STAT
{
    DWORD   dw00;           // +00 cleared with each new average
    DWORD   dwStartTick;    // +04
    DWORD   dwSum;          // +08
    DWORD   dwCount;        // +0C
    DWORD   dwAverage;      // +10
    DWORD   dwPeriod;       // +14 passes per average (100, initialised data)
    DWORD   dwAverageCopy;  // +18
    void End();  // 0x41D3C0
};

C_ASSERT(sizeof(GAME_TICK_STAT) == 0x1C);

extern GAME_TICK_STAT g_SlowPassStat;            // 0xC669AC

// ---------------------------------------------------------------------------------------------
// The handlers CGame::OnUnhandledMsg (sub_414260) passes packets to. The register a handler
// takes the packet in is noted where it is not the first argument; the managers are the ones
// the dispatcher fetches before the call.

void GameMsg_3122_PlayTime(CMsg* pMsg);                         // 0x3122 (GS4)

// 0x34B1: CFlagWorldManager::OnMsg34B1 (sub_644FA0; FlagWorld.h)
// 0x34BA: CManager_D6A9B0::OnMsg34BA (sub_614900; GPackageItem.h)

void GameMsg_34BB_SpawnMonster(CMsg* pMsg);                     // 0x34BB (in edi)

// 0x34D2: CBattleArenaManager::OnMsg34D2 (sub_667760; BattleArenaInfoFlag.h)

// 0x34F2: CServerEvent_Middleman::OnMsg34F2 (sub_66F3D0; ServerEvent.h)
void GameMsg_34FE_ScheduleNotify(CMsg* pMsg);                   // 0x34FE

void GameMsg_3542_SiegeFortressIntroduction(CMsg* pMsg);        // 0x3542

// 0x3864: CPartyManager::OnShardMsg (sub_5BEB80, Party.h).

void __stdcall GameMsg_5BA170(CMsg* pMsg);                      // 0x3833 (manager 0xD6A98C)

// 0x385F: CSiegeFortressMgr::OnShardMsg (sub_62EE90, SiegeFortressMgr.h).

void GameMsg_38E9_SpecialGoodsSale(CMsg* pMsg);                 // 0x38E9 (GS4)

// 0x38F5: CGuildManager::OnShardMsg (sub_5C9BD0, Guild.h).

// 0x3908: CVoteManager::OnShardMsg (sub_5E8140, Vote.h).

// 0x3B07: CMessengerMgr::OnShardMsg (sub_5D7D20, MessengerMgr.h).

void GameMsg_3C01_AuthorizeFailed(CMsg* pMsg);                  // 0x3C01 (GS4)

void GameMsg_3C03_ShardTime(CMsg* pMsg);                        // 0x3C03 (GS4)

void GameMsg_3C04_Punishment(CMsg* pMsg);                       // 0x3C04 (GS4)

// 0x3C15: CGameWorldMgr::OnMsg3C15 (sub_5F7B50, manager in ebx; GameWorldMgr.h)
// 0x3C80: CTrainingCampManager::OnShardMsg (sub_5E0190, TrainingCamp.h).

void GameMsg_OnChangeExpRatioEvent(CMsg* pMsg);                 // 0x3C90 (GS4)

void GameMsg_3C92_ChinsTombGate(CMsg* pMsg);                    // 0x3C92 (GS4)

void GameMsg_3CC3_SuspectedUser(CMsg* pMsg);                    // 0x3CC3

void GameMsg_3CDE_TempleGate(CMsg* pMsg);                       // 0x3CDE (sub_419900)

void GameMsg_3CE8_GameWorldRemainTime(CMsg* pMsg);              // 0x3CE8

// 0x74B7: CFlagWorldManager::OnParticipantLevelsReq (sub_648360; FlagWorld.h)
// 0x74D1: CBattleArenaManager::OnJoinCheckReq (sub_667E60; BattleArena.h)
void GameMsg_7C00_AuthorizeReq(CMsg* pMsg);                     // 0x7C00

void GameMsg_7C85_MentorExpBuff(CMsg* pMsg);                    // 0x7C85 (GS4)

void GameMsg_B11B_RelayToClient(CMsg* pMsg);                    // 0xB11B (GS4)

// 0xB4B0: CFlagWorldManager::OnParticipationResult (sub_645910; FlagWorld.h)
// 0xB4D0: CBattleArenaManager::OnMsgB4D0 (sub_667B40; BattleArena.h)
// 0xBC10: CGameWorldMgr::OnMsgBC10 (sub_5F7730; GameWorldMgr.h)
void GameMsg_BCDC_AssociationReputation(CMsg* pMsg);            // 0xBCDC

void GameMsg_BCE6_TempleTeleport(CMsg* pMsg);                   // 0xBCE6

void GameMsg_BD1B_InstanceEnterCheckAck(CMsg* pMsg);            // 0xBD1B

// sub_435DB0 (the block +0x1FC0 of the player, the name by value): 2 = the sender is blocked.
// GObjPC_CheckMessenger: WMGR::CWhisperManager::Find (sub_435DB0; LINKGAP pass 3).
