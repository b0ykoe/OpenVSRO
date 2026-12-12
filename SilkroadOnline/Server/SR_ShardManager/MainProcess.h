#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <set>
#include <string>

#include "BSLib/Util/StringCheck.h"
#include "ServerFramework/ServerProcessMain.h"
#include "SR_ShardManager/ClientManager.h"
#include "SR_ShardManager/Climate.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_ShardManager/ShardData.h"
#include "SR_ShardManager/ShardDBQueries.h"
#include "SR_ShardManager/ShardMaintainer.h"
#include "BSLib/SingletonT.h"

// Packets of the main process of SR_ShardManager.
enum
{
    // agent server
    SHARD_MSG_PREPARE_USER_REQ      = 0x6204,   // relayed from the agent: the login data
    SHARD_MSG_PREPARE_USER_ACK      = 0xA204,   // {2, BYTE error} (OK answers come from 0x6318)
    SHARD_MSG_USER_LOGOUT_REQ       = 0x6205,   // DWORD JID (trailing)
    SHARD_MSG_USER_LOGOUT_ACK       = 0xA205,
    SHARD_MSG_SWITCH_SESSION_REQ    = 0x6207,   // DWORD session, DWORD JID, WORD body
    SHARD_MSG_USER_INFO_REQ         = 0x6318,   // DWORD JID, to the GlobalManager
    SHARD_MSG_CHAR_CREATE_REQ       = 0x620E,   // WORD shard, DWORD JID, string name
    // client (through the agent, trailing DWORD JID)
    SHARD_MSG_SELECT_CHAR_REQ       = 0x7001,   // string name
    SHARD_MSG_SELECT_CHAR_ACK       = 0xB001,   // {2, WORD error}
    SHARD_MSG_CHAR_LOBBY_REQ        = 0x7007,   // BYTE action (1 create .. 5 restore)
    SHARD_MSG_CHAR_LOBBY_ACK        = 0xB007,   // BYTE action, {1} or {2, WORD error}
    // game server
    SHARD_MSG_ENTER_GAME_REQ        = 0x7802,   // BYTE mode, sUserLoginInfo, ...
    SHARD_MSG_PREPARE_USER_GS_ACK   = 0xB002,   // DWORD JID, BYTE result, ...
    SHARD_MSG_ENTER_GAME_ACK        = 0xB003,   // DWORD JID, BYTE result, ...
    SHARD_MSG_LOGOUT_GS_REQ         = 0x7005,   // DWORD JID, BYTE migration type
    SHARD_MSG_LOGOUT_GS_ACK         = 0xB004,
    SHARD_MSG_SHARD_INFO            = 0x3C06,   // sShardInfo to every game server
    SHARD_MSG_DELETED_CHAR          = 0x380E,   // to the shard maintainer: WORD type, ...
    SHARD_MSG_RELAY_TO_CLIENTS      = 0xB808,   // WORD inner opcode, data, to the game servers
    SHARD_MSG_AUTHORIZE_REQ         = 0x7C00,   // DWORD JID, WORD opcode, ...
    SHARD_MSG_AUTHORIZE_FAILED      = 0x3C01,   // DWORD JID, WORD opcode, WORD error
    SHARD_MSG_START_PLAYTIME        = 0x6900,   // DWORD JID, to the GlobalManager
    SHARD_MSG_MENTOR_EXP_BUFF       = 0x7C85,
    SHARD_MSG_MENTOR_EXP_BUFF_ACK   = 0xB483,

    // The tasks of SR_ShardManager (dword_846A40 .. dword_846A58; the class names from the
    // runtime class records registered by CShardManager::vf07).
    SHARD_TASK_MAIN                 = 0x01000000,
    SHARD_TASK_OVERLAP              = 0x0100000A,
    SHARD_TASK_SHARD_MAINTAINER     = 0x0100000C,
    SHARD_TASK_CREST_UPLOADER       = 0x0100000D,
    SHARD_TASK_ONE_BY_ONE           = 0x0100000E,
    SHARD_TASK_MULTIFARM_BILLING    = 0x01000010,
};

// sShardInfo and the locales: ServerCommon/ShardInfo.h.

class AQ_Base;
class CMainProcess;

#define SHARD_MSG_HANDLER(name) \
    void name(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext, \
              ServerFramework::CMassiveMsg* pMassive)

// The main process of SR_ShardManager (task SHARD_TASK_MAIN, 0x423E4 bytes, g_pMainProcess
// 0x8A88F8): the users and their characters, the login sequence between the agent servers and
// the game servers, the relays between the game servers and the shard managers (guild, party,
// messenger, training camp, game worlds, ...), and the timers of the shard.
class CMainProcess : public ServerFramework::CServerProcessMain,
                     public CSingletonT<CMainProcess>
{
    BS_DECLARE_DYNCREATE(CMainProcess)                                          // 0

public:
    // CMainProcess::ctor (0x40c280): asserts that there is no other instance and becomes
    // g_pMainProcess.
    CMainProcess();
    // CMainProcess::dtor (0x40c430, deleting destructor vf01 0x40c380)
    virtual ~CMainProcess();                                                    // 1

    // vf03 (0x40d7c0): the message loop with the scheduler tick after every pass.
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);                      // 3
    // vf06 (0x40d190): the framework handlers and the table g_aMainProcessHandler.
    virtual void InitMsgHandlers();                                             // 6
    // vf09 (0x40dda0): an unknown packet of a server is skipped; one of a user disconnects it.
    virtual void OnUnhandledMsg(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                                ServerFramework::CMassiveMsg* pMassive);        // 9
    // vf17 (0x40f670): a relay started here failed.
    virtual void OnRelayFailed(WORD wOpcode, DWORD_PTR dwContext);                  // 17
    // vf42 (0x40df00): CClientManager::OnServerDisconnected.
    virtual void OnCordClosed(SERVER_CORD* pCord, SERVER_BODY* pPeer);         // 42
    // vf43 (0x4123d0, SM_main2)
    virtual void OnServerBodyStateChanged(SERVER_BODY* pBody, int nOldState);  // 43

    // CMainProcess::InitGameWorld (0x40c4f0): configuration, game server list, climates,
    // timers, abuse filter, siege fortress and server event managers, schedule jobs and the
    // rent item check; the first failure ends it.
    void InitGameWorld();
    // CMainProcess::LoadLocaleConfig (0x40cb40)
    void LoadLocaleConfig();
    // CMainProcess::OnTickScheduler (0x40d9a0)
    void OnTickScheduler(DWORD dwElapsed);

    // Timer callbacks (InitGameWorld).
    void TickUserTimeouts();                    // 0x40da20
    void TickVoteManager();                     // 0x40dc70
    void TickOverlappedJobMgr();                // 0x40dcd0
    void TickPartyMatchExpiry();                // 0x40dd10
    void OnTickUserPlayTime();                  // 0x40dd50
    // The timers of the managers.
    // CClimateManager_BroadcastWeather_3809 (0x40da30, every 10 s) and
    // CClimateManager_BroadcastWeatherActive_3809 (0x40db50, vf43): the climates UpdateAll
    // reports (all of them for the active one) to the game servers as 0x3809.
    void TickClimate();
    void BroadcastWeatherActive();
    void TickGuildWarTimeouts();                // MainTimer_GuildWarTimeouts 0x40dc90
    void BroadcastGuildWarState();              // MainTimer_BroadcastGuildWarState 0x40dcb0
    void TickGameWorldMgr();                    // MainTimer_GameWorldMgrTick 0x40dcf0
    void FlushAssociationReputation();          // MainTimer_AssociationReputationFlush 0x40dd30
    void TickServerEventMgr();                  // 0x417140 (SM_main2)
    void SyncServerEventRewardProgress();       // MainTimer_ServerEventRewardProgressSync 0x417160

    // CMainProcess::EnterGameWorld_7802 (0x40e6b0): selects the character and sends 0x7802
    // {mode, login info, pExtra, [party, +0x24C for modes 2 / 3]} to the user's game server.
    static WORD EnterGameWorld(CUser* pUser, const char* pszCharName, BYTE byMode,
                               CMsg* pExtra);
    // CMainProcess::SendCharLobbyAck_B007 (0x40ef80)
    static void SendCharLobbyAck(DWORD dwClientSession, DWORD dwAgentSession, BYTE byAction,
                                 WORD wResult);

    static int BroadcastToGameServers(CMsg* pMsg, DWORD dwExceptSession);     // 0x412120
    static int BroadcastToAllGameServers(CMsg* pMsg);                         // 0x4121e0
    static BOOL SendToServerBody(CMsg* pMsg, WORD wBodyID, DWORD dwJID);      // 0x412290
    // CMainProcess_CollectGameServerIDs (0x40c030): g_mapGameServerIndex, the 1-based position of
    // every SR_GameServer body by ID.
    static void CollectGameServerIDs();                                       // 0x40C030
    // CMainProcess_GetGameServerIDByIndex (0x40c200): the ID at position byIndex, -1 if none.
    static WORD GetGameServerIDByIndex(BYTE byIndex);                         // 0x40C200
    // CMainProcess_GetServerBodyField13 (0x40ded0): the route cord session of the body wBodyID in
    // state 5, 0 without one.
    static DWORD GetBodySession(WORD wBodyID);                                // 0x40DED0
    // CMainProcess_GetServerBodyIDIfGameServer (0x40dea0): the peer body of the session's cord
    // when it runs (state 5), 0 otherwise.
    static WORD GetServerBodyIDIfGameServer(DWORD dwSessionID);               // 0x40DEA0
    // 0x40D790: the exception filter of the main loop (a mini dump for a fault within 10 s of
    // the last one let through).
    static LONG ExceptionFilter(EXCEPTION_POINTERS* pInfo);                   // 0x40D790
    // CMainProcess::DisconnectUser (0x40e140): byFlags 1 logs the user out of its game server
    // (0x7804), 4 removes it, 2 has the agent close the client (0x2206).
    static void DisconnectUser(DWORD dwJID, BYTE byFlags);
    static void SendSwitchSession(CUser* pUser);                              // 0x7803
    // CMainProcess::CountReadyGameServers (0x4142c0): TRUE when every game server of the
    // shard is up (state 5) and connected.
    static BOOL AreAllGameServersReady();
    static int CountReadyGameServers()          { return AreAllGameServersReady(); }

    // Handlers ported here.
    SHARD_MSG_HANDLER(OnMsg_6204);
    SHARD_MSG_HANDLER(OnMsg_6205);
    SHARD_MSG_HANDLER(OnMsg_7001);
    SHARD_MSG_HANDLER(OnMsg_B002);          // OnSR_PREPARE_USER_ACK
    SHARD_MSG_HANDLER(OnMsg_B003);          // OnSR_ENTERGAME_ACK
    SHARD_MSG_HANDLER(OnMsg_7005);          // OnSR_LOGOUT_REQ
    SHARD_MSG_HANDLER(OnMsg_B004);
    SHARD_MSG_HANDLER(OnMsg_7007);
    SHARD_MSG_HANDLER(OnMsg_231F);
    SHARD_MSG_HANDLER(OnMsg_7866);
    SHARD_MSG_HANDLER(OnMsg_3864);
    SHARD_MSG_HANDLER(OnMsg_3833);
    SHARD_MSG_HANDLER(OnMsg_3167);
    SHARD_MSG_HANDLER(OnMsg_78F7);
    SHARD_MSG_HANDLER(OnMsg_78FE);
    SHARD_MSG_HANDLER(OnMsg_7C80);
    SHARD_MSG_HANDLER(OnMsg_7C81);
    SHARD_MSG_HANDLER(OnMsg_7C84);
    SHARD_MSG_HANDLER(OnMsg_7B06);
    SHARD_MSG_HANDLER(OnMsg_7908);
    SHARD_MSG_HANDLER(OnMsg_7C10);
    SHARD_MSG_HANDLER(OnMsg_7C14);
    SHARD_MSG_HANDLER(OnMsg_7C16);
    SHARD_MSG_HANDLER(OnMsg_7C00);
    SHARD_MSG_HANDLER(OnMsg_BC00);
    SHARD_MSG_HANDLER(OnMsg_7808);
    SHARD_MSG_HANDLER(OnMsg_B80B);
    SHARD_MSG_HANDLER(OnMsg_4001);
    SHARD_MSG_HANDLER(OnMsg_4002);
    SHARD_MSG_HANDLER(OnMsg_4005);
    SHARD_MSG_HANDLER(OnMsg_400C);
    SHARD_MSG_HANDLER(OnMsg_400E);
    SHARD_MSG_HANDLER(OnMsg_4010);
    SHARD_MSG_HANDLER(OnMsg_401F);
    // nullsub_3: registered for 0xBC85, does nothing.
    SHARD_MSG_HANDLER(OnMsg_Ignore);

    // Handlers of SM_main2 (0x411ab0 .. 0x417a30), registered here.
    SHARD_MSG_HANDLER(OnMsg_A207);
    SHARD_MSG_HANDLER(OnMsg_A20C);
    SHARD_MSG_HANDLER(OnMsg_A318);
    SHARD_MSG_HANDLER(OnMsg_6317);
    SHARD_MSG_HANDLER(OnMsg_4004);
    SHARD_MSG_HANDLER(OnMsg_4007);
    SHARD_MSG_HANDLER(OnMsg_4008);
    SHARD_MSG_HANDLER(OnMsg_4009);
    SHARD_MSG_HANDLER(OnMsg_400A);
    SHARD_MSG_HANDLER(OnMsg_380E);
    SHARD_MSG_HANDLER(OnMsg_6A00);
    SHARD_MSG_HANDLER(OnMsg_A900);
    SHARD_MSG_HANDLER(OnMsg_6903);
    SHARD_MSG_HANDLER(OnMsg_6904);
    SHARD_MSG_HANDLER(OnMsg_7450);
    SHARD_MSG_HANDLER(OnMsg_711B);
    SHARD_MSG_HANDLER(OnMsg_B11C);
    SHARD_MSG_HANDLER(OnMsg_A31A);
    SHARD_MSG_HANDLER(OnMsg_385F);
    SHARD_MSG_HANDLER(OnMsg_34BB);
    SHARD_MSG_HANDLER(OnMsg_74B0);
    SHARD_MSG_HANDLER(OnMsg_B4B7);
    SHARD_MSG_HANDLER(OnMsg_74D0);
    SHARD_MSG_HANDLER(OnMsg_B4D1);
    SHARD_MSG_HANDLER(OnMsg_4014);
    SHARD_MSG_HANDLER(OnMsg_74DB);
    SHARD_MSG_HANDLER(OnMsg_7CDC);
    SHARD_MSG_HANDLER(OnMsg_7CE6);
    SHARD_MSG_HANDLER(OnMsg_3CF1);
    SHARD_MSG_HANDLER(OnMsg_4018);
    SHARD_MSG_HANDLER(OnMsg_4019);
    SHARD_MSG_HANDLER(OnMsg_401A);
    SHARD_MSG_HANDLER(OnMsg_401B);
    SHARD_MSG_HANDLER(OnMsg_4020);
    SHARD_MSG_HANDLER(OnMsg_4021);
    SHARD_MSG_HANDLER(OnMsg_4022);
    SHARD_MSG_HANDLER(OnMsg_4023);
    SHARD_MSG_HANDLER(OnMsg_3D02);
    SHARD_MSG_HANDLER(OnMsg_3510);

    // CMainProcess::IsValidCharName (0x40f200): no space, no SQL injection token, allowed by
    // the abuse filter.
    BOOL IsValidCharName(const std::string& strName);
    // CharName_CheckAvailable (0x40f300): 3..12 characters, valid and not taken.
    WORD CheckCharNameAvailable(const char* pszName);

    // The 0x7007 actions (CharLobby_*).
    WORD OnCharLobbyCreate(DWORD dwJID, CMsg* pMsg);    // 0x40f3e0
    WORD OnCharLobbyList(DWORD dwJID, CMsg* pMsg);      // 0x40f110
    WORD OnCharLobbyDelete(DWORD dwJID, CMsg* pMsg);    // 0x40f8e0
    WORD OnCharLobbyCheckName(DWORD dwJID, CMsg* pMsg); // 0x40fbc0
    WORD OnCharLobbyRestore(DWORD dwJID, CMsg* pMsg);   // 0x40fd00

    // CMainProcess_RelayGMCommand_780B (0x410bd0) / CMainProcess_RelayChat_B808 (0x410fe0): the
    // 0x7808 sub-handlers.
    void RelayGMCommand(CMsg* pMsg);
    void RelayChat(CMsg* pMsg);

    CTask* GetJobOwnerTask() const              { return m_pMainTask; }
    sShardInfo& GetShardInfo()                  { return m_ShardInfo; }
    const std::string& GetCrestFtpAddress() const   { return m_ShardInfo.strCrestFtpUrl; }
    // CMainProcess + 0x423B0: one BYTE per battle arena match type (occupy, point, flag), 0 while
    // the match type is switched off.
    BYTE IsArenaMatchOpen(BYTE byMatch) const   { return (&m_ShardInfo.bArenaMatchOccupy)[byMatch]; }

private:
    // The AQ job requests 0x4001 .. 0x401F: a job reads the request and runs on the overlap
    // task; a request it cannot read is answered with opcode | 0x8000 and the job released.
    void StartAdminQueryJob(AQ_Base* pJob, WORD wOpcode, CMsg* pMsg, DWORD dwRelayID);
    // The jobs 0x4019 .. 0x4023: a request that cannot be read only releases the job.
    void PostAdminQueryJob(AQ_Base* pJob, BOOL bRequestRead);

public:
    // +400C8 / +400C9: the CSingletonT base
    CTask*                              m_pMainTask;            // +400CC
    CStringCheck                        m_StringCheck;          // +400D0 abuse filter
    CClientManager                      m_ClientManager;        // +421B8
    CClimateManager                     m_ClimateManager;       // +422F8
    CTask*                              m_pOverlapProcessTask;  // +42308 SHARD_TASK_OVERLAP
    CTask*                              m_pCrestUploaderTask;   // +4230C SHARD_TASK_CREST_UPLOADER
    sShardInfo                          m_ShardInfo;            // +42310
    volatile LONG                       m_dwLoopTick;           // +423BC watched by the watchdog
    DWORD                               m_dwPlayTimeTick;       // +423C0
    CScheduledCallbacker<CMainProcess, DWORD> m_Timers;               // +423C4
    std::set<DWORD>                     m_setSuspectedUser;     // +423D8 JIDs (0x4014 command 0)
    // SuspectedUser_LoadFromFile (0x415ca0, CShardManager::vf17; MainProcessWorld1.cpp): the JIDs
    // of SuspectedUserJID.txt and SendSuspectedUserCommand with them.
    void LoadSuspectedUsers(DWORD dwCommand);
    // SuspectedUser_SendCommand (0x415df0, also CMainProcess::OnMsg_4014; MainProcessWorld1.cpp):
    // command 0 registers,
    // 1 unregisters the JIDs of *pvecJID (0x3CC3 to the game servers), 2 logs the registered ones
    // (and appends them to *pvecJID): 1. Any other command is logged as unhandled: 2.
    DWORD SendSuspectedUserCommand(std::vector<DWORD>* pvecJID, DWORD dwCommand);
};

C_ASSERT(FIELD_OFFSET(CMainProcess, m_pMainTask) == BS_LAYOUT(0x400CC, 0x400C8));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_StringCheck) == BS_LAYOUT(0x400D0, 0x400CC));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_ClientManager) == BS_LAYOUT(0x421B8, 0x421B4));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_ClimateManager) == BS_LAYOUT(0x422F8, 0x422F4));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_pOverlapProcessTask) == BS_LAYOUT(0x42308, 0x42304));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_ShardInfo) == BS_LAYOUT(0x42310, 0x4230C));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_dwLoopTick) == BS_LAYOUT(0x423BC, 0x423B8));
C_ASSERT(FIELD_OFFSET(CMainProcess, m_Timers) == BS_LAYOUT(0x423C4, 0x423C0));
C_ASSERT(sizeof(CMainProcess) == BS_LAYOUT(0x423E4, 0x423E0));

// 0x8A88F8
#define g_pMainProcess (CSingletonT<CMainProcess>::ms_pInstance)

// GetSingleton_CMainProcess (0x401bf0): g_pMainProcess, asserted.
inline CMainProcess* GetSingleton_CMainProcess()
{
    if (!g_pMainProcess)
        BSAssertFail();
    return g_pMainProcess;
}

// The game server IDs of the shard by their 1-based position (unk_89A020, filled by
// CMainProcess_CollectGameServerIDs 0x40c030).
extern std::map<WORD, int> g_mapGameServerIndex;

// Util_StrContainsAtSign (0x40bed0): true when the name contains '@' (MBCS walk).
bool Util_StrContainsAtSign(const std::string& str);
// StringCchPrintfA_wrap (0x40a780): StringCchPrintfA.
HRESULT StringCchPrintfA_wrap(char* pszDest, size_t cchDest, const char* pszFormat, ...);

// Msg_ReadString / Msg_WriteString: the WORD-length strings of the packets (CMsg::ReadStdString,
// CMsg::WriteString of the shard = CMsg::operator>> / operator<<).
void Msg_ReadString(CMsg* pMsg, std::string& str);
void Msg_WriteString(CMsg* pMsg, const char* psz);

// The 8-byte member pointer of CMainProcess makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CMainProcess, DWORD> CMainProcessScheduler;
C_ASSERT(sizeof(CMainProcessScheduler::SCHEDULE) == 0x18);
