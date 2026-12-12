#pragma once
#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <vector>
#include <string>
#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/BattleArenaInfo.h"
#include "SR_GameServer/EventHandlers.h"        // CEVENTHandler

class CGObj;

class CGObjChar;

class CGObjPC;

struct GOBJ_PLACE;

struct RefSkill;

class CGameEventArg;

// BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster (vftable 0xB05948, 0x24 bytes; ctor 0x663840: the
// base and the vftable): the death of an arena monster (its creator comes with a later chunk).
namespace BATTLE_ARENA_EVENT_HANDLERS
{

class OnDead_Monster : public CEVENTHandler
{
public:
    // BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster::vf01 (0x662DF0): {monster, killer}: the
    // arena of the monster's world (the manager asserted; none asserted, 2) gets slot 8
    // (OnMonsterKilled) unless the table value (kind, m_by32) is set (2). 1; 2 without both or
    // for a killer that is no player.
    virtual int Handle(CGameEventArg* pArg);                    // 1
};

C_ASSERT(sizeof(OnDead_Monster) == 0x24);

}  // namespace BATTLE_ARENA_EVENT_HANDLERS

class CByteStream;

class CMsg;

// ---------------------------------------------------------------------------------------------
// CBattleArenaManager: only the members chunk 4 reaches are laid out; +00 .. +17 and the part
// after the map +4C follow the constructor of a later chunk.

class CBattleArenaManager
{
public:
    // sub_6673E0 (the dynamic initializer of the static object 0xD15ED8, chunk 110): asserted
    // when g_pBattleArenaManager is set already; g_pBattleArenaManager = this, the hash map, the
    // map and the vector empty, the three BYTE tables (+00, +0C, +18) and m_adwD0 zero, m_w10C 0,
    // m_w10E 4, m_dw114 0. The other members are not written (zero as a static object).
    CBattleArenaManager();
    // sub_667520 (the atexit destructor, chunk 110): the vector freed, the map, the hash map,
    // then g_pBattleArenaManager = NULL.
    ~CBattleArenaManager();

    // The initializer CGame calls with the battle arena enabled: a folded "return TRUE"
    // (ReturnConst_1_3, call 0x41350F).
    BOOL Initialize()
    {
        return TRUE;
    }

    // sub_667700 (world / layer DWORD pointer in eax, manager in ecx; CGObjChar::vf396,
    // CGObjPC::vf411, chunk 110): the arena of the world has its slot (kind, m_by32) time over
    // (IsSlotTimeOver) and the table value of the slot is not 1. 0 without the arena.
    BOOL IsArenaInPlay(const DWORD* pdwWorld);                              // 0x667700
    // sub_669350 (manager in ebx, JID in ecx, request in al, packet in edi; CGObjPC::
    // OnBattleArenaReq, chunk 110): request 1 registers the player (RequestRegistration with the
    // BYTE kind and value of the packet; a registered JID gets the notice 2 and the packet is
    // skipped); request 2 cancels it (SendRegistration; an unregistered JID gets the notice 1).
    void OnPlayerRequest(DWORD dwJID, BYTE byRequest, CMsg* pMsg);          // 0x669350
    // sub_669480 (__stdcall manager, packet, JID, kind, value; chunk 110): the registration of
    // an online player: max level 20 (notice 5), the participation of the kind open (notice 4;
    // BUG(GS-3395): the kind of the client indexes m_adwD0 without a bound), kind 1 a party
    // master (11), kind 2 a guild master (12), CanJoin (its code). Then 0x74D0 {1, JID, kind,
    // value, ...} to the shard manager: kind 0 the max level, 1 the party ID, 2 the guild ID and
    // the DWORDs left in the packet (a packet with fewer than 4 bytes left: notice 1, the
    // allocated message released), 3 the max level and the job state; another
    // kind nothing more. The rest of the packet is skipped on every path. 1 when sent, else 0.
    int RequestRegistration(CMsg* pMsg, DWORD dwJID, BYTE byKind, BYTE byValue); // 0x669480
    // sub_6675C0 (manager in edi, world / layer DWORD pushed; CGObjPC::CheckPartyInvitee, the
    // game world ...): the arena of the world, NULL without one.
    CBattleArenaInfo* FindArena(DWORD dwWorld);
    // sub_668DE0 (manager in eax, world in esi): "Battle Arena Begin Play %d!!", the arena of the
    // world (none: nothing) gets m_dw114 (Set58) and SendBeginPlay.
    void BeginPlay(DWORD dwWorld);
    // sub_669C80 (owner in eax, caster in ecx, manager pushed; the attack / buff checks): the two
    // are enemies in an arena: both at the same world / layer with an arena, one of them a
    // monster (not both), or the JIDs (a COS takes its owner's) in different teams. 1, else 0.
    BOOL AreEnemies(CGObjChar* pOwner, CGObjChar* pCaster);
    // sub_669F00 (player in eax; manager, stream pushed; CGObjPC::WriteStateToStream): the team
    // BYTE of the player in the arena of his world / layer. 0 without player or arena, else 1.
    BOOL WriteToStream(CGObjPC* pPC, CByteStream* pStream);
    // sub_6676A0 (row in al, manager in ecx, column pushed; the OnDead handlers, sub_669980):
    // the BYTE of the table +0x18 (3 columns a row), zero-extended.
    DWORD GetTableValue(BYTE byRow, BYTE byColumn);
    // sub_669440 (manager in eax, JID pushed; sub_669350): TRUE when the JID is registered.
    BOOL IsRegistered(DWORD dwJID);
    // sub_6697F0 (manager in eax, JID pushed; sub_669350): a registered JID goes to the shard
    // manager (0x74D0 {2, JID, byte 2 of the value, byte 0 of the value}); 1, else 0.
    int SendRegistration(DWORD dwJID);
    // sub_669DD0 (player in eax, NPC in edi, manager pushed; CGObjChar::
    // WriteAvailableInteractions): for "NPC_BATTLE_ARENA_MANAGER" (code name substring) and a
    // player while the shard has the battle arena: 0x8000 for a JID that is registered (offer
    // cancel), else the WORDs +0x10E | +0x10C. 0 otherwise (ax; the 0x8000 / 0 paths keep the
    // upper half of eax).
    WORD GetNPCFlags(CGObjChar* pPC, CGObjChar* pNPC);
    // sub_667620 (row in al, column in dl, manager in ecx; sub_6685E0): the BYTE of the
    // table +00 and the DWORD of the table +0x68 (3 columns a row) are reset (0 / -1).
    void ResetSlot(BYTE byRow, BYTE byColumn);
    // sub_667640 (row in al, manager in ecx, column pushed; sub_667660, sub_669940): the BYTE of
    // the table +00, zero-extended.
    DWORD GetSlotFlag(BYTE byRow, BYTE byColumn);
    // sub_667660 (column in bl, manager in esi, row pushed; OnUpdate_OnPlayStarted::vf01,
    // sub_6676C0, sub_667700, sub_669980): with the slot's flag set, 1 when 15 seconds have
    // passed since its tick (m_adw68 + 15000 below GetTickCount, unsigned), else 0.
    DWORD IsSlotTimeOver(BYTE byRow, BYTE byColumn);
    // sub_669940 (column in bl, manager in edi, row pushed; CBattleArenaInfo::UpdatePlayTime):
    // GetTickCount() - 15000 - the slot's tick (m_adw68) while the slot's flag is set, else 0.
    DWORD GetSlotElapsed(BYTE byRow, BYTE byColumn);
    // sub_669980 (world / layer DWORD in eax, manager in ecx; BATTLE_ARENA_EVENT_HANDLERS::
    // OnUpdate_Arena::vf01): for the arena of the world whose slot (kind, m_by32) is time over:
    // 0 while the table value of the slot is set; else, once the play time moved on
    // (CBattleArenaInfo::UpdatePlayTime), the arena's slot 4. 2 otherwise.
    int UpdateArena(DWORD dwWorld);
    // sub_669BD0 (player in esi, manager pushed; BATTLE_ARENA_EVENT_HANDLERS::OnResurrectMyChar):
    // a player gets the respawn wait of the arena of his world / layer (CBattleArenaInfo::
    // OnMemberResurrect); nothing without one.
    void OnResurrect(CGObj* pObj);
    // sub_6698D0 (__thiscall manager, world pushed; OnUpdate_OnPlayStarted::vf01): the arena of
    // the world (not checked for NULL) reports its play start once: 0x74D0 {8, the world DWORD}
    // to the shard manager, then SetPlayStarted. al: 1 when it was reported before, else the
    // low byte of the arena pointer.
    BYTE NotifyPlayStarted(DWORD dwWorld);
    // sub_6676C0 (world DWORD pointer in eax, manager in ecx; chunk 75): the arena of the world
    // has its slot (kind, m_by32) time over (IsSlotTimeOver != 0). 0 (the NULL arena) without one.
    BOOL IsArenaSlotTimeOver(const DWORD* pdwWorld);
    // sub_668530 (world DWORD pointer in ebx, manager in edi; JID, team pushed): the player of
    // the JID moves to the gate of the team in the arena of the world (CGObj slot 222, mode 2;
    // the region is written over the JID argument). 2 without the player; 1 without the arena,
    // the gate or when the move failed; 0 when it worked.
    int MovePlayerToGate(const DWORD* pdwWorld, DWORD dwJID, BYTE byTeam);
    // sub_6688F0 (packet in eax, manager in ecx; the shard manager's 0x34D2 member join): {JID,
    // world, layer, team}; the player moves to the gate (MovePlayerToGate). A failed move sends
    // him the notice 8. Otherwise (also without the player) the JID joins the team of the arena
    // (asserted without one) and an online player gets the log 239 / 3 (team | world << 16).
    void OnMemberJoined(CMsg* pMsg);
    // sub_668850 (manager in edi, packet in esi): {world, layer, JID}; the JID leaves the arena
    // of the world / layer (CBattleArenaInfo::RemoveMember).
    void OnMemberRemoved(CMsg* pMsg);
    // sub_669C20 (player in esi; manager, event pushed; CGameWorld_BattleArena::OnPCLeave with
    // event 2): for a player, the arena of his world / layer gets slot 5 (OnMemberEvent) and
    // EraseRespawnTick.
    void OnMemberEvent(CGObj* pObj, BYTE byEvent);

    // sub_668080 (__stdcall JID, kind; no manager; sub_667E60): 0 when the player of the JID
    // may join an arena of the kind, else 9 (offline, no player (slot 7), not alive (slot 62),
    // in a free battle team, state byte +6 2 / 4 / 6 / 7, guild byte +0x44, no region (asserted)
    // or a region whose reference byte +2 is 1, riding (+0x1D18), a cart, slot 145 (0x40000)
    // 1) or 13 (job state, slot 71: kind 3 wants 1 / 2 / 3, the others 4). The binary returns
    // al.
    static BYTE CanJoin(DWORD dwJID, BYTE byKind);
    // sub_667E60 (packet in edi; the shard manager's 0x74D1; the caller only asserts the
    // manager): 0xB4D1 {kind, BYTE} to the shard manager with per JID of the packet {JID,
    // CanJoin, slot 74} for an online player, else {JID, 3, 0}.
    void OnJoinCheckReq(CMsg* pMsg);
    // sub_6685E0 (__fastcall packet, manager; sub_667B40): {WORD +0x2E, WORD +0x2C, BYTE kind,
    // BYTE type}: an occupy (0), point (1) or flag (2) arena for the world / layer; the table
    // entries of the kind and type are reset and the arena goes into the map +0x24. Another
    // type asserts.
    void CreateArena(CMsg* pMsg);
    // sub_6687B0 (manager in edi, packet in esi; sub_667B40): {world, layer, JID}: the JID joins
    // the arena of the world / layer.
    void AddArenaMember(CMsg* pMsg);
    // sub_668A70 (packet in eax, manager in edi; sub_667B40): {world, layer, BYTE level}: logged,
    // then SetTeamAndInitialize of the arena (asserted without one).
    void SetArenaLevel(CMsg* pMsg);
    // sub_668E20 (__thiscall manager, kind; CGame_BattleArenaSchedule::vf09, sub_667760): the
    // table rows of the kind are closed (m_ab00 rows kind + 4 0, m_abTable 1), m_dw114 0; then
    // per arena slots 2 / 3 (the winner) and per team member online in the arena's world /
    // layer 0x34D2 {9, kind, result 1 won / 2 lost / 3 draw, the reward} with the log 239 / 4.
    void FinishArenas(BYTE byKind);
    // sub_667B40 (packet in eax, manager pushed; the shard manager's 0xB4D0): {BYTE type, JID,
    // BYTE result}; type 1 (registered) / 2 (unregistered) with result 0 also {BYTE value, BYTE
    // value 2}: the JID goes into / out of m_mapRegistered (value 2 | value << 16; a JID already
    // there / missing asserts), the online player gets 0x34D2 {0xFF, 0, type, value} and the log
    // 239 / type; another result goes to the player as the notice of the result. Other types are
    // dropped.
    void OnMsgB4D0(CMsg* pMsg);

    // Chunk 93: the shard manager's 0x34D2 and its kinds (the 0x34D2 notices go to every game
    // world, CGameWorldMgr::Broadcast; the game world manager is asserted).
    // sub_667760 (packet in eax, manager in ecx; CGame::OnUnhandledMsg 0x34D2): the BYTE kind
    // (jump table 0x6677B0): 1 OnMemberJoined; 2 {BYTE kind, DWORD m_dw108, WORD m_w10C},
    // m_w10E the kind, m_dw110 0, OnParticipationStarted; 3 / 13 / 14 / 15 {BYTE kind}
    // OnParticipationEnded / Notify5MinutesLeft / Notify1MinuteLeft / NotifyParticipate; 4
    // {BYTE row, BYTE column} OnStartIn10Sec; 5 {BYTE kind} CloseArenas; 6 CreateArena; 7
    // AddArenaMember; 8 {DWORD world, DWORD m_dw114} BeginPlay; 9 {BYTE kind} FinishArenas; 11
    // OnMemberRemoved; 16 SetArenaLevel; 18 m_dw110 1 and a BYTE read; 0xFF {DWORD JID, BYTE
    // notice}: a notice erases the JID from m_mapRegistered (when there), then the player of the
    // JID gets the notice (CBattleArenaInfo::SendNotify; nothing offline). Other kinds assert.
    void OnMsg34D2(CMsg* pMsg);
    // sub_6681D0 (manager in eax, kind pushed): the three DWORDs m_adw98[kind] 0, m_adwD0[kind]
    // 1; 0x34D2 {2, kind, m_w10C}; "BattleArena : Participation Started %d".
    void OnParticipationStarted(BYTE byKind);
    // sub_669EB0 (value in ecx, kind in bl, manager in edx, WORD pushed;
    // CGameSJ_BattleArenaScheduleParticipation::OnBegin): m_dw108 the value (the folded setter of
    // +E4's +24), m_w10C the WORD, m_w10E the kind, m_dw110 0, then OnParticipationStarted (the
    // inlined twin of the 0x34D2 kind 2).
    void BeginParticipation(DWORD dwValue, BYTE byKind, WORD wValue);
    // sub_6682A0 (manager in esi, kind pushed; also CGame_BattleArenaSchedule): m_adwD0[kind] 0,
    // m_w10C 0, m_w10E 4; 0x34D2 {3, kind, m_w10C}; "BattleArena : Participation Ended %d".
    void OnParticipationEnded(BYTE byKind);
    // sub_668350 / sub_6683F0 / sub_668490 (__stdcall manager, kind; also
    // CGame_BattleArenaSchedule): 0x34D2 {15 / 13 / 14, kind, m_w10C}; "BattleArena : Let's
    // Participate battle arena %d" / "... : 5 minutes remain, ..." / "... : 1 minute remain, ...".
    void NotifyParticipate(BYTE byKind);
    void Notify5MinutesLeft(BYTE byKind);
    void Notify1MinuteLeft(BYTE byKind);
    // sub_668B40 (manager in edi, row and column pushed): "Battle Arena Start in 10 sec %d %d!!",
    // the slot's flag 1 and tick GetTickCount(), m_byE0 0; 0x34D2 {4, row, column}.
    void OnStartIn10Sec(BYTE byRow, BYTE byColumn);
    // sub_668BF0 (manager in edi, kind pushed; also CGame_BattleArenaSchedule): m_dw110 0, the
    // registered JIDs cleared, the slots of the rows kind and kind + 4 closed (flags 0, table
    // values 1), m_adwD0[kind] 0; 0x34D2 {5, kind}; every arena is deleted (slot 0) and the map
    // emptied; then 0x74D0 {17, kind} to the shard manager.
    void CloseArenas(BYTE byKind);

    // sub_669A00 (code name in edx, place in edi; world and radius, BYTE flags pushed; the flag
    // arena, chunk 60; the callers assert the manager, which is not passed): a monster of the
    // reference object of the code name at the place of the world (*pwWorldID, as a DWORD with
    // the layer above it): the world must have the region (its +0xC set); a place without a
    // cell gets one (region manager slot 11) or 0 is returned. The angle is random (rand() /
    // 32767 * 360 degrees); the kind flags are the reference object's BYTE +0x89 unless
    // byFlags is not 0xFF; the AI of the reference object and the flags & 0x0F go to
    // CGameWorldMgr::SpawnMonster (the unique notice on). The new object, NULL on failure.
    static CGObj* SpawnArenaMonster(const char* pszCodeName, GOBJ_PLACE* pPlace,
                                    const WORD* pwWorldID, float fRadius, BYTE byFlags);
    // sub_669EF0 (__thiscall player; the flag arena asserts the manager first): slot 426 of
    // the player (CGObjPC::vf426, its actions stop); nothing for NULL.
    static void StopPCActions(CGObjPC* pPC);

public:
    BYTE                                        m_ab00[0x18];       // +00 (BYTE [row * 3 + col])
    BYTE                                        m_abTable[4][3];    // +18
    stdext::hash_map<DWORD, CBattleArenaInfo*>  m_hmArena;          // +24 world -> arena
    std::map<DWORD, DWORD>                      m_mapRegistered;    // +4C JID -> value
    std::vector<DWORD>                          m_vec58;            // +58 (only freed by the
                                                                    //     destructor; element
                                                                    //     type open)
    DWORD                                       m_adw68[12];        // +68 [row * 3 + col]
    DWORD                                       m_adw98[4][3];      // +98 0 by
                                                                    //     OnParticipationStarted
    BYTE                                        m_abC8[8];          // +C8
    DWORD                                       m_adwD0[4];         // +D0 the participation of
                                                                    //     the kind is open
    BYTE                                        m_byE0;             // +E0 (OnStartIn10Sec: 0)
    BYTE                                        m_abE1[0x27];       // +E1
    DWORD                                       m_dw108;            // +108 the DWORD of the
                                                                    //     0x34D2 kind 2 (set
                                                                    //     through the folded
                                                                    //     setter of +E4's +24)
    WORD                                        m_w10C;             // +10C
    WORD                                        m_w10E;             // +10E
    DWORD                                       m_dw110;            // +110 (sub_667760 sets 1)
    DWORD                                       m_dw114;            // +114 (FinishArenas: 0)
};

C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_w10C) == 0x10C);

C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_hmArena) == 0x24);

C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_mapRegistered) == 0x4C);

C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_adw68) == 0x68);
C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_adwD0) == 0xD0);
C_ASSERT(FIELD_OFFSET(CBattleArenaManager, m_dw108) == 0x108);

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoFlag (vftable 0xB0591C, 10 slots, 0x94 bytes: operator new in sub_6685E0;
// ctor 0x664030 __stdcall, chunk 107; deleting destructor vf00 0x6640E0): the flag arena. Each
// team has flag poles; a flap (the flag on a pole) of the other team is captured by standing at
// it for 5 seconds; its carrier (the buff SKILL_BATTLE_ARENA_FLAG_GET_01) brings it to a pole of
// his own team. A captured flap / pole respawns as the other kind (RespawnFlag). The score is
// m_wRedScore / m_wBlueScore plus 1000 per flap a team holds. Slots 8 / 9 are
// CBattleArenaInfo's.

class CBattleArenaInfoFlag : public CBattleArenaInfo
{
public:
    // A flap or a pole of the arena (the value of m_mapFlag, 0x10 bytes; RegisterFlag).
    struct FLAG_ENTRY
    {
        DWORD   dwTeam;         // +00 0 red, 1 blue, 2 white
        DWORD   dwCaptureTick;  // +04 GetTickCount() when the capture ends, 0 without one
        DWORD   dwKind;         // +08 1 flap, 2 pole
        DWORD   dwCaptureJID;   // +0C the capturing player
    };

    typedef std::map<CGObj*, FLAG_ENTRY> FlagMap;

    // CBattleArenaInfoFlag::ctor (0x664030, chunk 107)
    CBattleArenaInfoFlag();
    // 0x664150 (deleting destructor vf00 0x6640E0): the list, the carrier map and the flag map,
    // then the base.
    virtual ~CBattleArenaInfoFlag();                                        // 0
    // CBattleArenaInfoFlag::vf01 (0x6641E0): the scores reset, the carrier buff skill; for an
    // arena world the reward rates, the ticket drop rate and the flags of the NPC data.
    virtual void Initialize();                                              // 1
    // CBattleArenaInfoFlag::vf02 (0x665AB0): a pending score goes out; the first running capture
    // is cancelled.
    virtual void FlushScore();                                              // 2
    // CBattleArenaInfoFlag::vf03 (0x665B80): 0 red, 1 blue, 2 a draw (al).
    virtual int GetWinner();                                                // 3
    virtual void Update();                                                  // 4 (0x664FB0)
    virtual void OnMemberEvent(CGObj* pObj, BYTE byEvent);                  // 5 (0x6658B0)
    // CBattleArenaInfoFlag::vf06 (0x6644C0): a player (pObj1) touches an object (pObj2): a
    // dropped flag, or a flap / pole of the map (by whether he carries a flag).
    virtual void Slot06(CGObj* pObj1, CGObj* pObj2);                        // 6
    virtual void OnPlayerKilled(CGObj* pVictim, CGObj* pKiller);            // 7 (0x665BD0)

    // sub_6647E0 (JID in eax, arena pushed): the player takes a flag: the carrier buff (logged
    // "EngageBuffSkill Failed (%s)" and asserted when it fails), a body mode 4 / 6 / 7 ends
    // (slot 198), the JID enters the carrier map; every team member online gets 0x34D2 {0xFF,
    // 0x80, the carrier's name} (own team) or {0xFF, 0x81}; the carrier's lock (slot 342) is
    // cleared. 1, or 0 without the player or team.
    BYTE PickUpFlag(DWORD dwJID);
    // sub_664A00 (object in eax, arena pushed): an object of the six flap / pole code names
    // joins m_mapFlag (no capture); other names are left out.
    void RegisterFlag(CGObj* pObj);
    // sub_664D60 (flag in ebx; player and range pushed; no arena): 1 when the player is within
    // fRange + 5 of the flag; else the player gets the command 0x7021 to move to fRange from
    // the flag on the line to him, and 0.
    static int PullToFlag(CGObj* pPC, CGObj* pFlag, float fRange);
    // sub_6652A0 (__stdcall arena, player): the carrier brings the flag home: the buff ends, the
    // lock is cleared and the JID leaves the carrier map (asserted when it is not there); every
    // member online gets 0x34D2 {0xFF, 0x84, the carrier's team, the carrier's name}.
    void DeliverFlag(CGObj* pPC);
    // sub_6654C0 (team in eax, kind in ecx): the code name of a flap (kind 1) / pole (kind 2) of
    // the team, "" for anything else.
    static const char* GetFlagCodeName(DWORD dwTeam, DWORD dwKind);
    // sub_6658F0 (arena in eax; red, blue pushed): the flaps of each team. Returns pbyBlue.
    BYTE* CountFlaps(BYTE* pbyRed, BYTE* pbyBlue);
    // sub_665990 (arena in eax): every member online gets 0x34D2 {0xFF, 0x88, red score, blue
    // score}.
    void SendScore();
    // sub_665430 (entry in ebx, old object in esi, arena pushed): the other kind of flag object
    // of the entry's team spawns at the old one's place, the old one dies (slot 124, state 3).
    // The new object (NULL when the spawn failed).
    CGObj* RespawnFlag(const FLAG_ENTRY* pEntry, CGObj* pOld);
    // sub_664600 (__stdcall arena, player, flag): a dropped flag is taken when the player
    // carries none (else notify 0x89), the way to it is free (else 0x34D2 {0xFF, 0x87}) and he
    // is near it (PullToFlag 10).
    void OnTouchDroppedFlag(CGObj* pPC, CGObj* pFlag);
    // sub_664F10 (entry in ebx, player in esi): the capture starts: 0x34D2 {0xFF, 0x82}, it ends
    // in 5 seconds, the player is locked (slot 342) and stops.
    static void BeginCapture(FLAG_ENTRY* pEntry, CGObj* pPC);
    // sub_664B90 (entry in eax, player in edx, flag in ecx, arena pushed): a player without a
    // flag at a flap of another team: {0xFF, 0x85} while it is being captured, else the capture
    // starts when he is near. Both pointers are asserted (eax: BSAssertFail's).
    void TouchFlap(FLAG_ENTRY* pEntry, CGObj* pPC, CGObj* pFlag);
    // sub_664C70 (same registers): a carrier at a pole of his team: {0xFF, 0x86} while it is
    // being captured, else the capture starts when he is near; at a flap notify 0x89.
    void TouchPole(FLAG_ENTRY* pEntry, CGObj* pPC, CGObj* pFlag);
    // sub_665030 (__stdcall; slot 4): the captures that ended: the player takes the flap or
    // delivers his flag and the object respawns as the other kind (a player who is gone ends
    // the capture); the new objects are registered and the score goes out (at most every 3
    // seconds, else it is marked pending). Returns 0.
    int UpdateCaptures();
    // sub_665810 (arena in eax, player in ebx): the capture of the player ends, his lock is
    // cleared and he stops.
    void CancelCapture(CGObj* pPC);
    // sub_6656A0 (player in eax, arena pushed; slots 4 / 5 / 7): a carrier drops his flag (a
    // flag object at his place joins m_listDropped, the JID leaves the carrier map, the members
    // get 0x34D2 {0xFF, 0x83}).
    void DropFlag(CGObj* pPC);
    // sub_665510 (__stdcall; slot 4): the gone carriers leave the map, the ones who carried the
    // flag for more than 60 seconds drop it and their capture ends.
    void DropExpiredFlags();

public:
    const RefSkill*         m_pFlagSkill;   // +60 SKILL_BATTLE_ARENA_FLAG_GET_01 (not initialised)
    FlagMap                 m_mapFlag;      // +64
    std::map<DWORD, DWORD>  m_mapCarrier;   // +70 JID -> GetTickCount() of the pick-up
    std::list<CGObj*>       m_listDropped;  // +7C the dropped flags
    DWORD                   m_dwScoreTick;  // +88 the last score message
    BYTE                    m_bScorePending;// +8C
    WORD                    m_wRedScore;    // +8E
    WORD                    m_wBlueScore;   // +90
};

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoFlag, m_mapFlag) == 0x64);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoFlag, m_listDropped) == 0x7C);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoFlag, m_dwScoreTick) == 0x88);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoFlag, m_wBlueScore) == 0x90);

C_ASSERT(sizeof(CBattleArenaInfoFlag) == 0x94);

// ---------------------------------------------------------------------------------------------
// The binding option operators of a player (CGObjChar::m_apBindingOptionOP 1 .. 3, created by
// CGObjChar::CreateBindingOptionOP): 1 CAlchemyMagicOptionOP, 2 CSetMagicOptionOP, 3
// CSocketOptionOP. CGItemEquip::ApplyItemAbility calls slots 3, 6 and 7 with the owner and the
// item; CGObjPC::Initialize calls slot 0 after the inventory is loaded.

class CGItem;

class CGObjPC;

// No vftable of its own in the original (no locator for IBindingOptionOP).
class __declspec(novtable) IBindingOptionOP
{
public:
    // 0: the equipped items of the owner are bound (CAlchemyMagicOptionOP: nothing).
    virtual void Init(CGObjPC* pOwner) = 0;                                 // 0
    // 1: back to the empty state (CAlchemyMagicOptionOP: nothing).
    virtual void Reset() = 0;                                               // 1
    // 2 (sub_66C050, shared; chunk 62): slot 9.
    virtual void Release();                                                 // 2
    // 3: the options of the bound items go onto the owner; 1, an error code otherwise.
    virtual WORD Apply(CGObjPC* pOwner, CGItem* pItem) = 0;                 // 3
    virtual BYTE AddBindingOption(DWORD dwArg1, DWORD dwArg2) = 0;          // 4
    virtual BYTE RemoveBindingOption(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3) = 0; // 5
    // 6 / 7: an item is put on / taken off.
    virtual void PutOnTheBindingItem(CGObjPC* pOwner, CGItem* pItem) = 0;   // 6
    virtual void PutoutTheBindingItem(CGObjPC* pOwner, CGItem* pItem) = 0;  // 7
    virtual ~IBindingOptionOP() {}                                          // 8
    // 9: back to the pool of the class.
    virtual void Delete() = 0;                                              // 9

public:
    BYTE    m_bInUse;   // +04 set by the allocation (BindingOptionOP_New*), not by the ctor
};

// CSetOptionStatus (vftable 0xB05DC0, 0x10 bytes; its only slot is the scalar deleting
// destructor): the state of one item set of the player.
class CSetOptionStatus
{
public:
    CSetOptionStatus()
        : m_byCount(1), m_bDirty(1), m_dwMagicOptGroup(0)
    {
    }
    virtual ~CSetOptionStatus() {}                                          // 0

    BYTE    m_byCount;          // +04 the equipped items of the set
    DWORD   m_bDirty;           // +08 the count changed since the last Apply
    DWORD   m_dwMagicOptGroup;  // +0C the magic option group applied for the count
};

C_ASSERT(sizeof(CSetOptionStatus) == 0x10);

// CSetMagicOptionOP (vftable 0xB05DC8, 0x14 bytes; ctor sub_66BF20, dtor sub_66BFD0; pool
// 0xD16050 "CSetMagicOptionOP"): the set item bonuses. Every equipped set item counts for its
// SetID; Apply gives the owner the magic options of the _RefSetItemGroup group that the count
// selects.
class CSetMagicOptionOP : public IBindingOptionOP
{
public:
    typedef std::map<DWORD, CSetOptionStatus> SetStatusMap;

    // CSetMagicOptionOP::vf00 (0x66C3F0)
    virtual void Init(CGObjPC* pOwner);                                     // 0
    // CSetMagicOptionOP::vf01 (0x66C020): the map is emptied.
    virtual void Reset();                                                   // 1
    // CSetMagicOptionOP::vf03 (0x66C060)
    virtual WORD Apply(CGObjPC* pOwner, CGItem* pItem);                     // 3
    // CSetMagicOptionOP::vf04 / vf05 (0x66C460 / 0x66C480): logged and asserted, 0.
    virtual BYTE AddBindingOption(DWORD dwArg1, DWORD dwArg2);              // 4
    virtual BYTE RemoveBindingOption(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 5
    // CSetMagicOptionOP::vf06 / vf07 (0x66C4A0 / 0x66C620)
    virtual void PutOnTheBindingItem(CGObjPC* pOwner, CGItem* pItem);       // 6
    virtual void PutoutTheBindingItem(CGObjPC* pOwner, CGItem* pItem);      // 7
    // CSetMagicOptionOP::vf09 (0x66BEE0)
    virtual void Delete();                                                  // 9

    // sub_66C3D0 (count in cl): the mask bit of the set count: 0 below 2 items, else
    // 1 << (count - 2).
    static DWORD GetSetMaskBit(BYTE byCount);                               // 0x66C3D0
    // sub_66C360 (SetID in edi, count in cl, result pushed): the magic option group of the
    // count into *pdwGroup (untouched when the count gives no mask bit). 1, 2 for a SetID
    // that is not in _RefSetItemGroup (logged and asserted).
    static WORD GetSetMagicOptGroup(DWORD dwSetID, BYTE byCount, DWORD* pdwGroup); // 0x66C360
    // sub_66C6F0 (SetID in esi, owner in edi): the options of the set leave the owner (the
    // set items' option level 0, the parameter keeper entries and the resistances of the
    // SetID).
    static void RemoveSetOptions(CGObjPC* pOwner, DWORD_PTR dwSetID);           // 0x66C6F0

public:
    SetStatusMap    m_mapStatus;    // +08 by SetID

    static CChunkAllocatorST<CSetMagicOptionOP> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CSetMagicOptionOP, m_mapStatus) == 0x08);

C_ASSERT(sizeof(CSetMagicOptionOP) == 0x14);

// CAlchemyMagicOptionOP (vftable 0xB05BC8, 8 bytes; pool 0xD15FF0 "CAlchemyMagicOptionOP", its
// block constructor sub_66B160 only stores the vftable): the magic options of an item go onto
// its owner (CGObjChar::m_apBindingOptionOP[1]). Slots 0 and 1 are nullsubs (0x9BF500 /
// 0x66B100).
class CAlchemyMagicOptionOP : public IBindingOptionOP
{
public:
    virtual void Init(CGObjPC* pOwner)                                      // 0
    {
    }
    virtual void Reset()                                                    // 1
    {
    }
    // CAlchemyMagicOptionOP::vf03 (0x66B180): every magic parameter of the item (MagParamNum,
    // asserted above 12) on the item's owner (CGItemEquip::ApplyMagicOptParam with its MLevel);
    // a parameter without a descriptor asserts. 1.
    virtual WORD Apply(CGObjPC* pOwner, CGItem* pItem);                     // 3
    // 4 (sub_66E1E0, folded with CSocketOptionOP's) / 5 (sub_66B220, folded with
    // CSocketOptionOP's): logged ("CSocketOptionOP::..." in both) and asserted, 0.
    virtual BYTE AddBindingOption(DWORD dwArg1, DWORD dwArg2);              // 4
    virtual BYTE RemoveBindingOption(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 5
    // CAlchemyMagicOptionOP::vf06 / vf07 (0x66B240 / 0x66B260): logged and asserted. The binary
    // returns BSAssertFail's eax.
    virtual void PutOnTheBindingItem(CGObjPC* pOwner, CGItem* pItem);       // 6
    virtual void PutoutTheBindingItem(CGObjPC* pOwner, CGItem* pItem);      // 7
    // CAlchemyMagicOptionOP::vf09 (0x66B120)
    virtual void Delete();                                                  // 9

    static CChunkAllocatorST<CAlchemyMagicOptionOP> s_Pool;
};

C_ASSERT(sizeof(CAlchemyMagicOptionOP) == 0x08);
