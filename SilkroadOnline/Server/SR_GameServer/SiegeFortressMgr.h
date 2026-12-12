#pragma once
#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <string>
#include <vector>
#include "SR_GameServer/SiegeFortressCommon.h"
#include "BSLib/SingletonT.h"

class CGObjChar;

class CGObjPC;

class CParty;

class CMsg;

class CMsgStream;

// ---------------------------------------------------------------------------------------------
// CSiegeFortressMgr (vftable 0xB0454C, 3 slots, 0x40 bytes; the global at 0xD158C8 built by
// sub_62E2B0, which asserts g_pSiegeFortressMgr was NULL and sets it; the dtor 0x62E380 clears
// it).

class CSiegeFortressMgr : public CSingletonT<CSiegeFortressMgr>
{
public:
    typedef std::map<DWORD, CSiegeFortress*> FortressMap;
    // The siege quests: per quest type (m_vec14, index type - 1) the kill counts by CharID; per
    // victim (key: GetSiegeQuestKey) the damage by attacker (m_map24) and the top attacker
    // (m_map30).
    typedef std::map<DWORD, sSiegeQuestPCStatus*> SiegeQuestCountMap;
    typedef std::map<DWORD, sSiegeQuestAccumulateDamage*> SiegeQuestDamageMap;
    typedef std::map<__int64, SiegeQuestDamageMap> SiegeQuestVictimMap;
    typedef std::map<__int64, sSiegeQuestAccumulateDamage*> SiegeQuestTopMap;
    enum { SIEGE_QUEST_TYPE_COUNT = 7 };

    CSiegeFortressMgr();                                                    // 0x62E2B0
    virtual ~CSiegeFortressMgr();                                           // 0 (0x62E430 / 0x62E380)
    // vf01 (0x62E960): loads the fortresses (sub_62E680), then sub_631D10; FALSE on failure.
    virtual BOOL Initialize();                                              // 1
    // vf02 (0x62EAB0): ClearQuests, then DeleteFortresses.
    virtual void Clear();                                                   // 2

    // Chunk 109.
    // sub_631D20 (__stdcall manager; Clear, the siege end): every kill count entry of m_vec14
    // and every damage entry of m_map24 goes back to its pool, then the maps (and m_map30) are
    // emptied; the vector keeps its 7 maps.
    void ClearQuests();                                                     // 0x631D20
    // sub_62E8A0 (manager in eax; Clear): every fortress (a NULL one asserted) gets slot 3
    // (Clear) and slot 0 (the deleting destructor), then the map is emptied.
    void DeleteFortresses();                                                // 0x62E8A0
    // sub_62E640 (__cdecl; the zone callback of the region manager's slot 8 while a siege runs):
    // 1 without a zone; a zone of kind 1 (+0x2C) is passable when its D0 entry (+0x04) is free
    // (CGame::IsRef0D0FortressFree; g_pGame asserted); 0 for another kind.
    static BOOL __cdecl OnZoneEvent(void* pZone);                           // 0x62E640
    // sub_6354F0 (__stdcall manager; CGameSJ_SiegePeriod::OnUpdateMsg kind 2): the shard's siege
    // flag is set; unless m_dw10 is set, every fortress of this server gets OnSiegeServerReady,
    // m_dw10 1 and the log 1, then the region manager's slot 8 the zone callback. eax: the slot's
    // result (the main process without it); the caller returns it.
    DWORD_PTR OnSiegeStarted();                                                 // 0x6354F0
    // sub_6355E0 (end in eax, begin in ecx, manager pushed; CGameSJ_SiegePeriod::OnEnd): the
    // shard's siege flag is cleared and its times move on (the previous begin, the begin and the
    // end); m_dw3C 1, ClearQuests; every fortress of this server gets ApplySiegeFinished and the
    // log 2, every fortress with requests loses them (ClearRequests); m_dw10 0 and the slot 8
    // callback 0. eax: the slot's result.
    DWORD OnSiegeEnded(const SYSTEMTIME* pEnd, const SYSTEMTIME* pBegin);   // 0x6355E0
    // sub_62EE90 (manager in ecx, packet in edx; Game.cpp 0x385F, formerly GameMsg_62EE90): the
    // siege notices of the shard manager by their kind byte (see the definition).
    void OnShardMsg(CMsg* pMsg);                                            // 0x62EE90

    FortressMap& GetFortresses() { return m_mapFortress; }

    // sub_62E680 (__stdcall manager; slot 1): the fortresses of the _SiegeFortress records
    // (instance table 0x25), then LoadFortressData. FALSE (logged) without the table, when the
    // select fails or a fortress refuses its record (the fortress and the rest of the records are
    // freed).
    BOOL LoadFortresses();
    // sub_62EAD0 (manager in eax): slot 2 (Load) of every fortress; FALSE (asserted) for a
    // NULL fortress or a failed Load.
    BOOL LoadFortressData();
    // sub_631D10 (manager in eax; slot 1): m_vec14 resized to the 7 quest types.
    void AddSlot14();

    // sub_456E20 (manager in eax): the fortress with the ID, NULL without one (MapFindValue).
    CSiegeFortress* FindFortress(DWORD dwFortressID);
    // sub_5C32D0 (manager in eax, guild ID in ebx; sub_5C5730, linked inside GuildCommon.obj):
    // the first fortress whose record names the guild: TempGuildID while it is set, else
    // GuildID (the record asserted after it was read). NULL without one.
    CSiegeFortress* FindFortressOfGuild(DWORD dwGuildID);              // 0x5C32D0
    // sub_5C3380 (manager in eax, guild ID in ebx; the jobs of the kinds 6 / 7 / 8): the request
    // of the guild at the first fortress that has one (CSiegeFortress::FindRequest; a NULL
    // fortress asserted), NULL without one.
    SiegeFortressRequest* FindRequestOfGuild(DWORD dwGuildID);         // 0x5C3380

    // sub_62EB50 / sub_62EB80 / sub_62EBB0 (the manager is only asserted by the callers): the
    // shard information's siege flags (+0x25 the siege runs, +0x24 the request period, +0x26
    // the tax period) are 1.
    BOOL IsSiegeRunning();
    BOOL IsRequestPeriod();
    BOOL IsTaxPeriod();
    // sub_62EBE0 (manager in ecx, stream in eax, guild ID pushed; sub_4E04D0): BYTE 0, the
    // count of the fortresses, every fortress (CSiegeFortress::WriteGuildInfo), the period
    // flags (1 siege, 2 request, 4 tax) and the collected DWORD.
    void WriteGuildInfo(CMsgStream* pStream, DWORD dwGuildID);
    // sub_62ED60 (manager in eax, spot ID pushed; CGObjChar::UseTeleport): 1 when a fortress
    // has a structure on the spot, else 0.
    int HasStruct(DWORD dwSpotID);
    // sub_62EDF0 (manager in eax, spot ID in ebx; CGObjChar::UseTeleport, the game world): 1
    // when a fortress has a structure on the spot whose state (slot 405) is not 0, else 0.
    int HasActiveStruct(DWORD dwSpotID);

    // sub_62E980 (manager in eax; CGame start-up): after the game worlds are created, the
    // fortresses of this server take the siege state of the shard (see the definition). al:
    // the region manager's slot 8 result or the flag.
    BYTE OnGameWorldsCreated();
    // sub_6351F0 (manager in eax): a server cord closed.
    void OnServerClosed();
    // sub_631FE0 (ID in eax, BYTE in bl, manager pushed; the 0x3542 notice): the record's
    // IntroductionModificationPermission of the fortress. Asserted without the fortress or its
    // record.
    void SetIntroductionPermission(DWORD dwID, BYTE byValue);
    // sub_631FB0 (ID in eax, manager and text pushed; the 0x3542 notice): the fortress's
    // SetIntroduction, asserted without the fortress.
    void SetIntroduction(DWORD dwID, const std::string* pText);
    // NoOp_11 (0x62ED40; the manager is only asserted by the caller): the packet to every player
    // of the game worlds (CGameWorldMgr::Broadcast). eax: the broadcast's.
    void Broadcast(CMsg* pMsg);
    // CGameSJ_SiegePeriod::vf05 (inline store; chunk 95): m_dw3C.
    void SetDword3C(DWORD dwValue) { m_dw3C = dwValue; }
    // sub_630CB0 (manager in eax, fortress ID in ecx, world key pushed; CWicket::vf10 kind 8):
    // the dungeon of the fortress was created: the flag +0xFC is set; on this server the
    // record's CreatedDungeonCount goes up by one, the key is kept (+0xC0) and the log 12 (the
    // CharID of the dungeon's player +0xD0, 0 when offline) written; then 0x385F {21} to the
    // owner guild's alliance, or to the guild's local members without one. Asserted without
    // the fortress; asserted and logged without the guild.
    void OnDungeonCreated(DWORD dwFortressID, const DWORD* pdwWorldKey);
    // sub_630E50 (manager in eax, fortress ID in ecx; CGameWorldMgr for the worlds of the kind
    // 8): the open dungeon of the fortress is closed: the flag +0xFC is cleared; on this server
    // QUERY_SIEGE_7 is posted, +0xFD cleared and the log 13 written; then 0x385F {22} to the
    // owner guild's alliance, or to the guild's local members without one. Asserted and logged
    // without the guild.
    void CloseDungeon(DWORD dwFortressID);

    // The jobs of the NPC request 0x705E (the kind in the comment; GObjPC_Siege.cpp). They are
    // called with the manager pushed, the request in eax / ecx / edx, the player in ebx / edi /
    // pushed and the NPC in ecx / pushed as each needs them; the rewrite passes all three
    // (pNPC: the NPC of the request; the GM command passes NULL, or the player for
    // Sub634E30).
    int Sub62F4E0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 0
    int Sub62F640(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 1
    int Sub62F7C0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 2
    int Sub632020(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 3
    int Sub632100(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 4
    // Kind 5 (sub_6322A0; also the GM command 0x51A0F1): {5, 1, the month / day / day of week /
    // hour / minute bytes of the previous and of the next siege begin, WriteHasOpenRequest}
    // for a fortress, else {5, 2, WORD 3}. eax: the send's result.
    int Sub6322A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 5
    int Sub633610(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 6
    int Sub633910(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 7
    int Sub633C40(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 8
    int Sub6341B0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 10
    int Sub634350(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 11
    int Sub634950(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 12
    int Sub6324A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 13
    int Sub632660(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 14
    int Sub632E50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 15
    int Sub633170(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 16
    int Sub632580(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 17
    int Sub632A50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 18
    int Sub632FE0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 19
    int Sub6333C0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 20
    int Sub634C90(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 21
    int Sub634850(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 24
    int Sub62F940(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 25
    int Sub62FA80(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 26
    int Sub62FD50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 27
    int Sub62FE70(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 28
    int Sub6301A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 29
    int Sub630450(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 30
    int Sub630760(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 31
    int Sub630AC0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);     // 32
    // The GM command's kind 21 (the player pushed where the NPC job takes the NPC).
    int Sub634E30(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);
    // The kinds 22 / 23 (no NPC; the game ID of the request pushed).
    int Sub633EC0(CGObjPC* pPC, CMsg* pMsg, DWORD dwGameID);
    int Sub634020(CGObjPC* pPC, CMsg* pMsg, DWORD dwGameID);

    // sub_635370 (ID in eax, result in ebx, player in edi, manager pushed): the player may go
    // to the fortress of the ID; FALSE with the error in *pwResult.
    BOOL Sub635370(DWORD dwID, WORD* pwResult, CGObjPC* pPC);
    // sub_6353A0 (ID in eax, manager pushed): the WORD +0x10 of the fortress of the ID, 0
    // without one (ax; the upper half of eax is that of the fortress pointer).
    DWORD Sub6353A0(DWORD dwID);
    // sub_635340 (fortress ID in eax; manager, player, error pushed): the fortress of the ID
    // lets the player through its gate (FALSE without the fortress); the error goes to
    // *pwError.
    BOOL CanPassGate(DWORD dwFortressID, CGObjPC* pPC, WORD* pwError);
    // sub_6353F0 (__stdcall manager, fortress ID; guild in edi; sub_4C93D0): the fortress of the
    // ID and the guild (0: FALSE) pass the owner checks of sub_61D280.
    BOOL Sub6353F0(DWORD dwFortressID, DWORD dwGuildID);
    // sub_635440 (__stdcall manager, fortress ID; guild in esi; sub_4C93D0): IsAllianceGuild of
    // the fortress for the guild (0: FALSE).
    BOOL Sub635440(DWORD dwFortressID, DWORD dwGuildID);
    // sub_6353C0 (fortress ID in eax; __stdcall manager, kind; sub_4C93D0): sub_620310 of the
    // fortress with the kind (1, 2 or 4), FALSE without the fortress.
    BOOL Sub6353C0(DWORD dwFortressID, int nKind);
    // sub_635470 (manager in eax, guild ID in ebx): the guild may change its members while a
    // siege runs.
    BOOL Sub635470(DWORD dwGuildID);
    // sub_635190 (fortress in eax, player in edi; manager, stream pushed; sub_4E05A0): FALSE
    // when nothing was written.
    BOOL WriteFortressOwnerState(CMsgStream* pStream, DWORD dwFortress, CGObjPC* pPC);
    // sub_635170 (fortress in eax; manager, stream pushed; sub_4E0680).
    void WriteFortressGuildList(CMsgStream* pStream, DWORD dwFortress);
    // sub_6351C0 (fortress in eax; manager, player, stream pushed; sub_4E0750): FALSE when
    // nothing was written.
    BOOL WriteFortressBattleRecord(CGObjPC* pPC, CMsgStream* pStream, DWORD dwFortress);
    // Fortress ID in eax, the manager and the ID pushed: sub_635130 the siege object of the
    // fortress is saved (asserted without one); sub_635100 the siege object is removed;
    // sub_634F90 the structure of the RefEventStructID is saved.
    void SaveObject(DWORD dwFortressID, DWORD dwObjectID);
    void RemoveObject(DWORD dwFortressID, DWORD dwObjectID);
    void SaveStruct(DWORD dwFortressID, DWORD dwRefEventStructID);
    // The combat hooks (GObjCombat.cpp), the fortress ID in eax unless noted:
    // sub_634F60 (the manager and the RefEventStructID pushed): a structure of type 6 is
    // destroyed; sub_634FD0 (all pushed): a structure of type 5 is destroyed; sub_6352C0
    // (attacker in ecx, damage in ebx, manager pushed): a structure of type 1 is hit;
    // sub_6317D0 (attacker in eax; the manager, the character and the damage pushed);
    // sub_635290 (the manager, the attacker and the killed character pushed): a kill in a
    // siege; sub_631050 (all pushed): the kill of a character with a siege entry.
    void Sub634F60(DWORD dwFortressID, DWORD dwRefEventStructID);
    void Sub634FD0(DWORD dwFortressID, DWORD dwRefEventStructID);
    void Sub6352C0(DWORD dwFortressID, CGObjChar* pAttacker, int nDamage);
    void AddQuestDamage(CGObjChar* pAttacker, CGObjChar* pChar, int nDamage);   // 0x6317D0
    void Sub635290(DWORD dwFortressID, CGObjChar* pAttacker, CGObjChar* pChar);
    void OnQuestKill(DWORD dwFortressID, CGObjChar* pAttacker, CGObjChar* pChar,
                     int nQuestType);                                           // 0x631050

    // The siege quests (SiegeFortressMgr.cpp).
    // sub_630F90 (character in esi; no manager): the quest type of a victim: 1 .. 5 the
    // structure types 2, 3, 1, the siege object type 2 and the structure type 5 (slots 250, 251,
    // 249, 244, 253), 6 the siege object types 1 / 4 (242 / 243), 7 a player, else 0 (asserted
    // 0 without a character).
    static int GetSiegeQuestType(CGObjChar* pChar);                             // 0x630F90
    // The key of a victim (inlined): a player's GetID64, else the negated GetGameID (64-bit).
    static __int64 GetSiegeQuestKey(CGObjChar* pChar);                          // rewrite helper
    // sub_631900 (character in eax, manager pushed): the top attacker of the victim (m_map30),
    // NULL without one (0, asserted, without a character).
    sSiegeQuestAccumulateDamage* FindTopAttacker(CGObjChar* pChar);                     // 0x631900
    // sub_6319A0 (manager in eax; CharID, type pushed): the kill count of the CharID for the
    // type 1 .. 7 (a new pool entry the first time) goes up by one; the entry, or 0 (asserted)
    // for another type or a failed allocation.
    sSiegeQuestPCStatus* AddQuestKill(DWORD dwCharID, int nQuestType);  // 0x6319A0
    // sub_631A30 (status in ebx; manager, victim key pushed): the status becomes the victim's
    // top attacker when there is none or when it did more damage than another attacker.
    void UpdateTopAttacker(sSiegeQuestAccumulateDamage* pStatus, __int64 nVictimKey);  // 0x631A30
    // sub_631BD0 (character in eax, manager pushed): the victim leaves m_map30.
    void RemoveTopAttacker(CGObjChar* pChar);                                   // 0x631BD0
    // sub_631A80 (__stdcall manager, character): the damage entries of the victim go back to
    // their pool and the victim leaves m_map24, then RemoveTopAttacker; nothing when it has none.
    void ClearQuestDamage(CGObjChar* pChar);                                    // 0x631A80
    // sub_631C70 (manager in eax, type in ecx, CharID pushed): the kill count of the CharID for
    // the type becomes 0 (asserted for another type, an unknown CharID or a NULL entry).
    void ResetQuestKills(int nQuestType, DWORD dwCharID);                       // 0x631C70
    // sub_6313E0 (party in eax, player in ebx; fortress ID, RefItemID, count pushed): every
    // living party member in the player's world within 1000 of him gets the items (AddItem_EXT
    // kind 6; 0x385F {24} when it fails) and the fortress log "Item" (26, 27 on failure).
    // Asserted without the party, the player, the item or a member.
    static void GiveQuestItemToParty(CParty* pParty, CGObjPC* pPC, DWORD dwFortressID,
                                     DWORD dwRefItemID, DWORD dwCount);         // 0x6313E0
    // sub_631630 (party in eax; fortress ID, player, skill points pushed): the same with the
    // skill points (OffsetExpPoint) and the log "Skill Point" (26).
    static void GiveQuestSPToParty(CParty* pParty, DWORD dwFortressID, CGObjPC* pPC,
                                   int nSP);                                    // 0x631630

private:
    FortressMap             m_mapFortress;  // +04
    DWORD                   m_dw10;         // +10
    std::vector<SiegeQuestCountMap> m_vec14; // +14 by quest type - 1 (element dtor sub_6397A0)
    SiegeQuestVictimMap     m_map24;        // +24
    SiegeQuestTopMap        m_map30;        // +30 node 0x28
    DWORD                   m_dw3C;         // +3C 1
};

C_ASSERT(sizeof(CSiegeFortressMgr) == 0x40);

// The job table of GObjPC_Siege.cpp.
typedef int (CSiegeFortressMgr::*SIEGE_NPC_JOB)(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC);
