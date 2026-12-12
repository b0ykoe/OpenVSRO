#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"

#include "BSLib/BSDebug.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/MapFind.h"
#include "BSLib/SingletonT.h"

class CMsg;
class CGObjPC;
class CLobby;
struct PCData;
class AQ_CharDataLoader;
namespace ServerFramework { class COverlapJob_Local; }

// 0xD6A900 (CLobby::ctor sets it, the destructor clears it)
#define g_pLobby (CSingletonT<CLobby>::ms_pInstance)

// One player of the lobby (RTTI LobbyEntry, vftable 0xAE10EC, 0x158 bytes): the login data
// of the 0x7802 request until the player is in the game world.
struct LobbyEntry
{
public:
    // sub_436F20 (entry in eax)
    LobbyEntry();
    // sub_436FB0 (deleting destructor vf00 0x436f90): the character leaves the game, the
    // packet goes back to the network engine, then the elapsed time, the last tick and the
    // mode are reset.
    virtual ~LobbyEntry();                                                  // 0

    // sub_437030 (packet in eax, login data in edx, entry in ebx): keeps one more reference of
    // the 0x7802 packet (asserted to be the second); TRUE.
    BOOL Create(CMsg* pMsg, const GAME_USER_INFO* pInfo, BYTE byMode);
    // sub_4370A0 (character in edi, entry in esi): the entry of a player already in the world
    // (state 3); TRUE.
    BOOL CreateForPC(CGObjPC* pPC, BYTE byMode);
    // sub_4370E0 (entry in eax): TRUE when the entry is older than 300 seconds.
    BOOL AddElapsed(float fElapsed);
    // sub_437110 (CGame::EnterWorld): the BYTE the world entry passes on: mode 1 -> 1, mode 2
    // -> 2 (dead) / 3 (alive, slot 66), mode 3 -> 4, mode 4 asserts, else 0.
    BYTE GetEnterFlag();

public:
    float           m_fElapsed;                 // +004 0 when the character data was sent
    DWORD           m_dwRelayID;                // +008 the 0x7803 relay, answered by 0x3012
    GAME_USER_INFO  m_Info;                     // +00C the login data (JID +0C, agent +1C)
    CGObjPC*        m_pPC;                      // +138 the character
    CMsg*           m_pMsg;                     // +13C the 0x7802 packet (one reference)
    BYTE            m_byMode;                   // +140 the 0x7802 mode (1 login, 2, 3 ...)
    BYTE            m_ab141[3];                 // +141
    int             m_nState;                   // +144 -1 new, 0 loading, 1 prepared, 2 char
                                                //      data sent, 3 from the world
    DWORD           m_dwPartyID;                // +148 the party of modes 2 and 3
    DWORD           m_dwPartyMatchingID;        // +14C copied to the player's +0x1CD0
    DWORD           m_dwPrepareTick;            // +150 GetTickCount of the 0x7802
    DWORD           m_dwLastTick;               // +154 GetTickCount of the last step
};

C_ASSERT(FIELD_OFFSET(LobbyEntry, m_dwRelayID) == 0x08);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_Info) == 0x0C);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_Info.dwClientID) == 0x1C);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_pPC) == 0x138);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_pMsg) == 0x13C);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_byMode) == 0x140);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_nState) == 0x144);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_dwPartyMatchingID) == 0x14C);
C_ASSERT(FIELD_OFFSET(LobbyEntry, m_dwLastTick) == 0x154);
C_ASSERT(sizeof(LobbyEntry) == 0x158);

typedef stdext::hash_map<DWORD, LobbyEntry*> LobbyEntryMap;

// The lobby of the game server (RTTI CLobby, vftable 0xAE10F4; CMainProcess + 0x423B0): the
// players the shard manager sent here (0x7802) until they are in the game world (0x3012) or
// were logged out. The singleton step is the base at +4 (the unwind code of the destructor).
class CLobby : public CSingletonT<CLobby>
{
public:
    // CLobby::ctor (0x437170)
    CLobby() {}
    // sub_437250 (deleting destructor vf00 0x4371e0): Clear, then the map.
    virtual ~CLobby();                                                      // 0

    // sub_4024B0: the entry of the JID, NULL when there is none.
    LobbyEntry* Find(DWORD dwJID)               { return MapFindValue(m_mapEntry, dwJID); }
    // sub_402510: the entry of the JID taken out of the lobby (not deleted), NULL when there is
    // none.
    LobbyEntry* Detach(DWORD dwJID)             { return MapDetachValue(m_mapEntry, dwJID); }

    // sub_4372C0 (lobby in ebx): deletes every entry and empties the map.
    void Clear();
    // sub_437370 (lobby in eax, JID pushed): deletes the entry of the JID and erases it; FALSE
    // when the JID has none.
    BOOL Remove(DWORD dwJID);
    // sub_437410 (lobby in eax, JID in ebx): 0x401, or 0x411 when the JID is in the lobby, has
    // a command source or a player in the world.
    WORD CanEnter(DWORD dwJID);
    // sub_4374C0 (__stdcall): the 0x7802 request (the shard manager prepares a player); 0x401
    // when the entry was made and its character data requested, the error otherwise.
    // *pdwJID gets the JID read from the request.
    WORD OnPrepareUser(CMsg* pMsg, BYTE byMode, DWORD dwRelayID, DWORD* pdwJID);
    // sub_4376A0 (entry in ebx, lobby in edi): FALSE when the JID has an entry already.
    BOOL Enter(LobbyEntry* pEntry);
    // sub_437710 (entry in eax): posts the AQ_CharDataLoader job of the entry to the first
    // overlap task; FALSE without an entry or when the post fails.
    static BOOL LoadCharData(LobbyEntry* pEntry);
    // sub_437780 (__stdcall, AQ_CharDataLoader slots 7 / 8): the character of the loaded data
    // with its command source; 0xB002 {JID, 1} or {JID, 2, error} to the shard manager.
    void OnCharDataLoadingCompleted(AQ_CharDataLoader* pLoader, BOOL bSucceeded);

    // CLobby::_RemoveStalePlayers (0x437A50, __stdcall): deletes the entries that waited longer
    // than 300 s for the 0x3012 (state 2) and the NULL entries; an exception while one is
    // removed is logged and its entry erased. Always false.
    bool RemoveStalePlayers(float fElapsed);
    // sub_437BC0 (__stdcall; CGame::OnPCDisconnected): the player left the game world. The
    // player becomes an entry of state 3 (mode 2 / 3 from its state block, else 4) whose data
    // AQ_CharDataSaver saves; 1 when the job was posted (or could not be filled and the save was
    // completed at once), 0 when the player was dropped with 0x7005 {JID, 4}.
    int OnPCLeftWorld(CGObjPC* pPC);
    // sub_437DE0 (lobby in eax, __stdcall; AQ_CharDataSaver slots 7 / 8): the data of the JID
    // was saved. A player of mode 1 .. 3 first gets 0x34B5 (reset the client; its answer 0x34B6
    // completes the step), the others complete it at once.
    void OnCharDataSaved(DWORD dwJID, BOOL bSucceeded);
    // CharDataSavingCompleted (0x437E80, __stdcall): the entry leaves the lobby; 0x7005 {JID,
    // mode} with the moving data of the player (slot 292) or {JID, 4}, then the entry is
    // deleted (an exception there unregisters the command source of the JID).
    void OnCharDataSavingCompleted(DWORD dwJID, BOOL bSucceeded);
    // sub_437FC0 (__stdcall): deletes the entries of the agent server that are not players of
    // the world (state 3).
    void OnAgentServerClosed(WORD wAgentServerID);

public:
    DWORD           m_dw04;                     // +04 (the singleton base)
    LobbyEntryMap   m_mapEntry;                 // +08
};

C_ASSERT(FIELD_OFFSET(CLobby, m_dw04) == 0x04);
C_ASSERT(FIELD_OFFSET(CLobby, m_mapEntry) == 0x08);
C_ASSERT(sizeof(CLobby) == 0x30);

// ---------------------------------------------------------------------------------------------
// Provided by GS34 / GS36 (CGObjPC)

// slot 308 (+0x4D0) of the player: takes the command source; FALSE on failure.
// GObjPC_AttachCmdSource: CGObjChar::SetCmdSource (slot 308, 0x4A72B0; LINKGAP pass 3).
