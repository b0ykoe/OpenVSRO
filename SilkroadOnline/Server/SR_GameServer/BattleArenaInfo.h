#pragma once
#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>
#include "EngineCommon/EngineMath.h"         // Vector3
#include "SR_GameServer/ZoeZoeRnd.h"

class CGObj;

// BattleArena.h: the battle arena of the game server: CBattleArenaInfo (one arena, vftable
// 0xB05898; CBattleArenaInfoFlag / CBattleArenaInfoOccupy / CBattleArenaInfoPoint derive from
// it) and
// CBattleArenaManager (0xD6A9FC, GetSingleton_CBattleArenaManager). Only the members of the
// ported chunks are defined; the other members and slots come with later chunks.

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfo: layout from the constructor sub_661FC0 (__stdcall) and the destructor
// 0x6620C0 (scalar deleting 0x6620A0); 0x60 bytes.

class CBattleArenaInfo
{
public:
    // sub_661FC0
    CBattleArenaInfo();
    // 0x6620C0
    virtual ~CBattleArenaInfo();                                            // 0

    // Slot 1 (empty here, 0x66B100): the arena is set up for a play (CBattleArenaInfoPoint
    // loads its rewards and spawns its monsters).
    virtual void Initialize() {}                                            // 1  0x66B100
    // Slot 2 (empty here, 0x66B100): a pending score board goes out (CBattleArenaInfoPoint).
    virtual void FlushScore() {}                                            // 2  0x66B100
    // Slot 3 (0x9A7320, one folded "mov al, 2" with CRTNavCellQuad slot 7): the winning team,
    // 2 for a draw (the callers read al).
    virtual int GetWinner();                                                // 3  0x9A7320
    // Slot 4 (0x662A20): unless the manager's m_dw110 is set, every respawn entry whose tick
    // has passed is erased; a dead player of it is revived (ReturnToTown 1, HP / MP to the
    // maximum, SendVitalChange) and moved to the gate of his team (GetGatePosition; asserted
    // when there is none).
    virtual void Update();                                                  // 4  0x662A20
    // Slot 5 (0x662C40): event 4 of a player: the JID leaves the member list and, when it has a
    // team, the team map with the char log 239 / 8 (m_byKind << 16 | m_by32).
    virtual void OnMemberEvent(CGObj* pObj, BYTE byEvent);                  // 5  0x662C40
    // Slots 6 .. 8 are empty here (0x9371F0, retn 8): two objects each.
    virtual void Slot06(CGObj* pObj1, CGObj* pObj2) {}                      // 6  0x9371F0
    // Slot 7: a player (pVictim) was killed by pKiller.
    virtual void OnPlayerKilled(CGObj* pVictim, CGObj* pKiller) {}          // 7  0x9371F0
    // Slot 8: a monster of the arena was killed by pKiller.
    virtual void OnMonsterKilled(CGObj* pMonster, CGObj* pKiller) {}        // 8  0x9371F0
    // Slot 9 is empty (0x934DA0, retn 0Ch): three arguments.
    virtual void Slot09(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3) {}        // 9  0x934DA0

    // sub_662160 (arena in eax; CBattleArenaManager::NotifyPlayStarted): m_dwPlayStarted 1.
    // Returns the arena.
    CBattleArenaInfo* SetPlayStarted()
    {
        m_dwPlayStarted = 1;
        return this;
    }
    // sub_662170 (arena in eax): m_dwPlayStarted is set (al).
    bool IsPlayStarted() const { return m_dwPlayStarted != 0; }
    // 0x662810 / 0x662820 (arena in eax; IDA's OnUpdate_OnPlayStarted::GetField_0x31 / 0x32):
    // m_byKind / m_by32.
    BYTE GetKind() const { return m_byKind; }
    BYTE Get32() const { return m_by32; }
    // sub_662230 (arena in eax, JID in ebx; slot 5, sub_668850): the first entry of the JID
    // leaves the member list (nothing without one).
    void RemoveMember(DWORD dwJID);
    // sub_662380 (__thiscall arena; team, region out, position out; slot 4, sub_668530): the
    // teleport the parameter REF_TELEPORT_BATTLE_ARENA_A_GATE (team 0) / _B_GATE (team 1) of
    // the game world's config group names: its region, and its position spread by up to the
    // area radius on x / z (rand()). 1; 0 with a log line for another team, no game world, no
    // teleport row or a teleport without a region.
    BOOL GetGatePosition(BYTE byTeam, WORD* pwRegion, Vector3* pPos);

    // sub_662150 (arena in eax, value in ecx; sub_668DE0 "Battle Arena Begin Play %d!!"): the
    // DWORD +0x58 is set (sub_668DE0 passes the arena of CBattleArenaManager::FindArena without
    // a NULL check and tests the returned pointer afterwards). Returns the arena.
    CBattleArenaInfo* Set58(DWORD dwValue);
    // sub_662D00 (__stdcall arena; CBattleArenaManager::BeginPlay): when the game world manager
    // has the arena's world (m_w2C), every member online gets 0x34D2 {8, m_dw58}.
    void SendBeginPlay();
    // sub_662290 (arena in eax, JID pushed; slots 4 of CBattleArenaInfo / 7 of ...Flag / 9 of
    // ...Occupy, CGObjPC::CheckPartyInvitee ...): the team of the player, 0xFF without one. The
    // binary returns al; the upper bits of eax are the tree node or the container address.
    BYTE GetTeam(DWORD dwJID);
    // sub_662830 (index in al, arena in ecx; sub_669070): the rate of the index (x87), 1.0 for
    // an index of 3 or more.
    float GetRate(BYTE byIndex);
    // sub_662320 (__stdcall arena; slot 1 of ...Flag / ...Occupy / ...Point, sub_662380): the
    // DWORD +4 of the game world of the WORD +0x2C (CGameWorldMgr::FindWorld); 0 and a log line
    // without the world.
    DWORD_PTR GetGameWorldID();
    // sub_662840 (arena in ecx, victim in ebx, killer in edi; CBattleArenaInfoPoint slots 7 /
    // 8): the ticket roll (m_Rnd, chance m_byTicketDropRate, key 1111); a hit drops one
    // "ITEM_ETC_BATTLE_ARENA_TICKET" at the victim for the killer (ForceDropItem with the
    // killer's game ID). eax: the drop result, or the roll's 0.
    int DropTicket(CGObj* pVictim, CGObj* pKiller);
    // sub_662DD0 (arena in eax, player in ecx; sub_663910, the flag arena; chunk 60): the name the
    // arena shows for the player: slot 60 for the arena kind 3 (m_byKind), else slot 59.
    const char* GetMemberName(CGObj* pPC);
    // sub_662180 (JID in eax, team in cl, arena pushed; sub_6688F0): the JID's team into the
    // map +0x10 (nothing when the JID is there).
    void AddTeamMember(DWORD dwJID, BYTE byTeam);
    // sub_662770 (player in eax, arena pushed; CBattleArenaManager::OnMemberEvent): a player's
    // JID leaves m_mapRespawnTick (find, then erase).
    void EraseRespawnTick(CGObj* pObj);
    // sub_6621B0 (arena in eax, JID pushed; sub_6687B0): the JID joins the list +04; a JID that
    // is there asserts.
    void AddMember(DWORD dwJID);
    // sub_6622F0 (arena in eax, BYTE +0x32 in dl, kind in cl; sub_6685E0): returns the arena.
    CBattleArenaInfo* SetKind(BYTE byKind, BYTE by32);
    // sub_662300 (arena in eax, +0x2E in dx, +0x2C in cx; sub_6685E0): returns the arena.
    CBattleArenaInfo* SetWorld(WORD w2C, WORD w2E);
    // 0x662310 (arena in eax): the address of the world WORD (followed by the layer WORD).
    WORD* GetWorldPtr();
    // The DWORD +0x2C (world | layer << 16), the key of the manager's map.
    DWORD GetWorldLayer() const { return MAKELONG(m_w2C, m_w2E); }
    // sub_6627E0 (arena in esi, value in bl; sub_668A70): +0x30 (asserted above 6), then slot 1.
    void SetTeamAndInitialize(BYTE byValue);
    // 0x662800 (arena in eax): the address of the JID-to-team map.
    std::map<DWORD, BYTE>* GetTeamMap();
    // sub_662890 (__stdcall arena; CBattleArenaManager::UpdateArena): the play time of the slot
    // (GetSlotElapsed of kind, m_by32; the manager asserted): 0 when it did not move on by more
    // than 1000 ms since m_dw54; else m_dw54 takes it and every tenth time (m_by28) each team
    // member online gets 0x34D2 {0xFF, 0xF0, m_dw58, m_dw54, kind, m_by32}. 1.
    int UpdatePlayTime();
    // sub_662680 (player in edi, arena pushed; CBattleArenaManager::OnResurrect): a player of a
    // team without a respawn entry gets one (GetTickCount() + 10000) and the notice 0xF1. The
    // manager is asserted before the notice.
    void OnMemberResurrect(CGObj* pObj);

public:
    std::list<DWORD>        m_listMember;       // +04 (sub_662230 finds a DWORD in it)
    std::map<DWORD, BYTE>   m_mapTeamByJID;     // +10 JID -> team
    std::map<DWORD, DWORD>  m_mapRespawnTick;   // +1C JID -> GetTickCount() of the revival
    BYTE                    m_by28;             // +28 UpdatePlayTime's count (to 10)
    BYTE                    m_ab29[3];          // +29 .. +2B not used by the port (BUILD: layout)
    WORD                    m_w2C;              // +2C 1
    WORD                    m_w2E;              // +2E 1
    BYTE                    m_by30;             // +30 (the team of the arena's NPC data)
    BYTE                    m_byKind;           // +31 (3: GetMemberName uses slot 60)
    BYTE                    m_by32;             // +32 sub_6622F0
    float                   m_afRate[3];        // +34 1.0 each (the win / lose / draw rewards)
    BYTE                    m_byTicketDropRate; // +40 1 (BATTLE_ARENA_TICKET_DROP_RATE)
    CZoeZoeRnd              m_Rnd;              // +44 the ticket roll (key 1111, DropTicket)
    DWORD                   m_dw54;             // +54 the play time of the last UpdatePlayTime
    DWORD                   m_dw58;             // +58
    DWORD                   m_dwPlayStarted;    // +5C the shard manager knows the play began
    void GiveReward(CGObj* pPC, BYTE byResult, CMsg* pMsg);  // 0x669070
    // sub_669270 (player in esi, value pushed; the arena code; BattleArenaInfoFlag.cpp): 0x34D2
    // {0xFF, value} to the player; nothing without one.
    static void SendNotify(CGObj* pPC, BYTE byValue);
    // sub_6692D0 (player in edi, two values pushed; sub_667B40; BattleArenaInfoFlag.cpp): 0x34D2
    // {0xFF, 0, value 1, value 2} to the player; nothing without one.
    static void SendNotify2(CGObj* pPC, BYTE byValue1, BYTE byValue2);
};

C_ASSERT(FIELD_OFFSET(CBattleArenaInfo, m_mapTeamByJID) == 0x10);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfo, m_byKind) == 0x31);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfo, m_afRate) == 0x34);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfo, m_Rnd) == 0x44);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfo, m_dw58) == 0x58);

C_ASSERT(sizeof(CBattleArenaInfo) == 0x60);
