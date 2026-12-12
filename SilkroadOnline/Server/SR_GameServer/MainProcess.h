#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerProcessMain.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/Lobby.h"
#include "BSLib/SingletonT.h"

namespace ServerFramework { class COverlapJob_Local; }

// Packets of the main process of SR_GameServer.
enum
{
    // agent server
    GS_MSG_SWITCH_SESSION_REQ       = 0x6208,   // DWORD JID, DWORD agent session
    GS_MSG_SWITCH_SESSION_ACK       = 0xA208,   // BYTE 1 / 2
    // shard manager (relayed)
    GS_MSG_PREPARE_USER_REQ         = 0x7802,   // BYTE mode, the login data (CLobby)
    GS_MSG_PREPARE_USER_ACK         = 0xB002,   // DWORD JID, BYTE 2, WORD error
    GS_MSG_ENTER_GAME_REQ           = 0x7803,   // DWORD JID, WORD
    GS_MSG_ENTER_GAME_ACK           = 0xB003,   // DWORD JID, {BYTE 1, BYTE mode} / {2, WORD}
    GS_MSG_LOGOUT_REQ               = 0x7804,   // DWORD JID
    GS_MSG_LOGOUT_ACK               = 0xB004,   // DWORD JID, BYTE 1
    GS_MSG_LOGOUT_LOBBY_ACK         = 0x7005,   // DWORD JID, BYTE 4 (the player was in the lobby)
    GS_MSG_SHARD_INFO               = 0x3C06,   // sShardInfo
    GS_MSG_SET_PC_VALUE             = 0x6903,   // DWORD JID, DWORD (CGObjPC + 0x2300)
    GS_MSG_RELAY_TO_CLIENT          = 0x3D02,   // DWORD JID, WORD opcode, payload
    GS_MSG_OPEN_MARKET              = 0x3510,   // DWORD JID
    // client (through the agent)
    GS_MSG_READY_TO_PLAY            = 0x3012,   // DWORD JID (trailing)
    GS_MSG_RESET_CLIENT             = 0x34B5,   // WORD region (the player left the world)
    GS_MSG_RESET_CLIENT_ACK         = 0x34B6,   // DWORD JID
    GS_MSG_CHAR_DATA_BEGIN          = 0xB001,   // BYTE 1, to the client of a login (mode 1)

    // Results of the login steps (the WORD error of the answers).
    GS_LOGIN_OK                     = 0x401,
    GS_LOGIN_NO_ENTRY               = 0x407,    // no lobby entry / no character
    GS_LOGIN_BAD_SEQUENCE           = 0x40E,
    GS_LOGIN_ENTER_WORLD_FAILED     = 0x416,

    // The tasks of SR_GameServer (dword_C66938 .. dword_C66954; CGameServer::vf07).
    GS_TASK_MAIN                    = 0x01000000,
    GS_TASK_OVERLAP                 = 0x0100000A,
    GS_TASK_OVERLAP_B               = 0x0100000B,
    GS_TASK_OVERLAP_C               = 0x0100000C,
    GS_TASK_OVERLAP_D               = 0x0100000D,
    GS_TASK_OVERLAP_E               = 0x0100000E,
    GS_TASK_OVERLAP_F               = 0x0100000F,
    GS_TASK_OVERLAP_G               = 0x01000010,
};

#define GS_MSG_HANDLER(name) \
    void name(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext, \
              ServerFramework::CMassiveMsg* pMassive)

class CMainProcess;

// 0xD6A8DC
#define g_pMainProcess (CSingletonT<CMainProcess>::ms_pInstance)
// 0xC825D0: the session of the shard manager, 0 while not connected (set by
// CMainProcess::OnCordEstablished, GS4).
extern DWORD g_dwShardManagerSession;

// The main process of SR_GameServer (task GS_TASK_MAIN, RTC_CMainProcess): the login sequence
// between the shard manager, the agent servers and the lobby, the game world pass after every
// round of messages, and the overlap tasks of the jobs.
class CMainProcess : public ServerFramework::CServerProcessMain, public CSingletonT<CMainProcess>
{
    BS_DECLARE_DYNCREATE(CMainProcess)                                          // 0

public:
    // CMainProcess::ctor (0x4025f0)
    CMainProcess();
    // sub_402790 (deleting destructor vf01 0x4026e0): the lobby is cleared first.
    virtual ~CMainProcess();                                                    // 1

    // vf03 (0x402870): the message loop; after every round the game world pass while this
    // server is up (state 4 or 5).
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);                      // 3
    // vf06 (0x402a20)
    virtual void InitMsgHandlers();                                             // 6
    // vf09 (0x402c20): every other packet goes to the game.
    virtual void OnUnhandledMsg(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                                ServerFramework::CMassiveMsg* pMassive);        // 9
    // vf41 (0x402c50), vf42 (0x402c70), vf43 (0x402af0)
    // sub_416E90 (Game.cpp)
    virtual void OnCordEstablished(SERVER_CORD* pCord, SERVER_BODY* pPeer);    // 41
    virtual void OnCordClosed(SERVER_CORD* pCord, SERVER_BODY* pPeer);         // 42
    virtual void OnServerBodyStateChanged(SERVER_BODY* pBody, int nOldState);  // 43

    // sub_402830: the game (CGame::Initialize) and the game world request to the shard manager.
    // CGameServer::vf11 calls it after the database.
    BOOL InitGame();

    // sub_403020: the 0x7803 step of a prepared player: the character data to the client and,
    // for a login, the checks of the login position; mode 3 enters the world directly. Removes
    // the entry from the lobby unless the result is GS_LOGIN_OK.
    WORD EnterGame(CMsg* pMsg, LobbyEntry* pEntry);

    // sub_403600: hands a job to one of the overlap tasks; a job it cannot post goes back to its
    // pool (the caller releases only a job it does not post).
    bool PostJobToTask(ServerFramework::COverlapJob_Local* pJob, CTask* pTask);

    // sub_4393A0 (main process in esi; inlined in the Init of the jobs): the main task, which
    // owns the database jobs; asserts without one.
    CTask* GetMainTask()
    {
        if (!m_pMainTask)
            BSAssertFail();
        return m_pMainTask;
    }

    GS_MSG_HANDLER(OnSwitchSessionReq);
    GS_MSG_HANDLER(OnPrepareUserReq);
    GS_MSG_HANDLER(OnEnterGameReq);
    GS_MSG_HANDLER(OnReadyToPlay);
    GS_MSG_HANDLER(OnLogoutReq);
    GS_MSG_HANDLER(OnShardInfo);
    GS_MSG_HANDLER(OnResetClientAck);
    GS_MSG_HANDLER(OnBillingExtra);
    GS_MSG_HANDLER(OnRelayMsgToClient);
    GS_MSG_HANDLER(OnOpenMarketSoldItemNotice);

    CGame& GetGame()                            { return m_Game; }
    CLobby& GetLobby()                          { return m_Lobby; }
    sShardInfo& GetShardInfo()                  { return m_ShardInfo; }

private:
    // The step before the game initialisation; the original calls a shared return-TRUE stub
    // (0x5ecfd0) here.
    BOOL PreInitGame()                          { return TRUE; }

public:
    volatile LONG   m_dwLoopTick;           // +400CC watched by the endless loop checker
    CGame           m_Game;                 // +400D0
    CLobby          m_Lobby;                // +423B0
    CTask*          m_pMainTask;            // +423E0 GS_TASK_MAIN
    CTask*          m_apOverlapTask[7];     // +423E4 GS_TASK_OVERLAP .. GS_TASK_OVERLAP_G
    sShardInfo      m_ShardInfo;            // +42400 from the shard manager (0x3C06)

public:
    // Former free functions (R4b, CMainProcess placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CMainProcess.
    // sub_403310: "Char Login Failed(Invalid Pos)" for a player with a character ID (slot 224).
    static void LogInvalidPosition(CGObjPC* pPC);           // 0x403310
    // sub_403730: a login (mode 1) in a game world: the world decides whether the player may stay
    // (slot 20); otherwise the player goes to the world's entry point (slot 50).
    static void CheckLoginGameWorld(CGObjPC* pPC, BYTE byMode); // 0x403730
    // CMainProcess_GetServerBodyField13 (0x402bf0, body ID in esi; SR_ShardManager 0x40ded0 has the
    // same code): the route cord session of the body wBodyID in state 5, 0 without one.
    static DWORD GetBodySession(WORD wBodyID);              // 0x402BF0
    // sub_430990 (GameNet.cpp): sends the message to the shard manager session and releases it;
    // without a session it is logged, marked read and released. eax: see GameNet.cpp.
    static int SendToShardManager(CMsg* pMsg);              // 0x430990
};

C_ASSERT(FIELD_OFFSET(CMainProcess, m_dwLoopTick) == BS_LAYOUT(0x400CC, 0x400C8));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_Game) == 0x400D0);
C_ASSERT(FIELD_OFFSET(CMainProcess, m_Lobby) == BS_LAYOUT(0x423B0, 0x423B8));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_pMainTask) == BS_LAYOUT(0x423E0, 0x423E8));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_apOverlapTask) == BS_LAYOUT(0x423E4, 0x423EC));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_ShardInfo) == BS_LAYOUT(0x42400, 0x42408));
// RTC_CMainProcess (0xADEBEC) gives the object size 0x424A8: m_ShardInfo +42400 + 0xA8 (the
// game server's sShardInfo has no dwOsTimeChangeState); CGame is 8-byte aligned.
C_ASSERT(sizeof(CMainProcess) == BS_LAYOUT(0x424A8, 0x424B0));

// sub_401D30
inline CMainProcess* GetSingleton_CMainProcess()
{
    if (!g_pMainProcess)
        BSAssertFail();
    return g_pMainProcess;
}
