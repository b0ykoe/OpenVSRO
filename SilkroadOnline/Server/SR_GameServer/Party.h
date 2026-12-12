#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/GObjChar.h"            // GOBJ_PARTY_SHARE
#include "SR_GameServer/GameExtern.h"          // g_pPartyManager
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/Transaction.h"         // sPartyMember
#include <string>
#include "BSLib/SingletonT.h"

struct STORAGE_UPDATE;

struct sPartyMember
{
    sPartyMember();
    // sub_5BAD90 (__stdcall member): while the game runs (g_pGame), the player of the member's
    // ID (when online) leaves the party (CGObjPC::SetParty(NULL)) and loses its matching ID
    // (+0x1CD0), then +00 = 0; the info is destroyed in any case.
    ~sPartyMember();

    // sub_5BAE80 (member in eax, player in esi; trs_sm_partyjob::Request, the 0x7064 relay):
    // the whole info from the player (nothing for NULL): JID, the character name in job state
    // 4 else the nick name (an empty name asserts and logs "Party Matching Data was in
    // trouble!!"), the job state as party type, the guild name, RefObjID, level, the HP / MP
    // tenths (truncated), region, truncated position, world / layer and the top masteries.
    void FillFromPC(CGObjPC* pPC);

    // sub_5BB0B0 (member in eax, packet in esi; sub_5BB0A0 only forwards to it): m_Info.Read.
    BYTE ReadInfo(CMsg* pMsg);
    // sub_5BAE20 (member in eax, party in esi; sub_5BC210): +00 = the party, and the player of
    // the member's ID (when online) gets it (CGObjPC::SetParty).
    void SetParty(CParty* pParty);
    // sub_5BB0C0 (member in edi, player in esi; flags pushed; sub_5BC730, Party.cpp): the parts
    // of the info the flags ask for, from the player (8 level, 2 HP / MP tenths, 1 region /
    // position / world, 0x10 guild name, 0x20 top masteries, 0x40 name / RefObjID). Returns the
    // write mask of the parts (HP / MP only when a tenth changed).
    BYTE UpdateInfo(CGObjPC* pPC, BYTE byFlags);
    // sub_5BAE40 (member in esi; the 0x7064 relay, CPartyManager::RequestMatchingJoin): +00 0,
    // then m_Info.Clear (the guild name stays). Called before the destructor, so the player of
    // the cleared ID 0 keeps his party.
    void Clear();

    DWORD_PTR           m_dw00;     // +00 the party (CParty*)
    sPartyMemberInfo    m_Info;     // +04
};

class CGObjPC;

// Party.h: the game server's party (CParty, RTTI CParty, vftable 0xAFE5FC, 0x40 bytes, pooled
// through CQue<CParty>) and the party manager (CPartyManager 0xD6A990, vftable 0xAFE604, the
// object 0xCE2ECC built by the static constructor sub_5BDE00).
//
// The members of later chunks keep their placeholders (Party_* / PartyManager_* with void* /
// BYTE* parties in GObjPC_Party.h, GObjPC_Calls.h, GObjPC_Social.h, GObjCOS_Pet.h, ...).

typedef std::list<sPartyMember*> PartyMemberList;

// The party info CGObjPC::GetPartyInfo (slot 76) fills (packed: the vector sits at +0x11).
#pragma pack(push, 1)
struct PARTY_INFO
{
    DWORD               dwMaxLevel;         // +00
    DWORD               dwAvgLevel;         // +04
    DWORD               nMemberCount;       // +08
    BYTE                byType;             // +0C
    DWORD               dwMasterJID;        // +0D
    std::vector<DWORD>  vecMemberID;        // +11
};
#pragma pack(pop)

typedef std::map<DWORD, GOBJ_PARTY_SHARE> PartyShareMap;     // event ID -> share

// The party. Layout from sub_5BAA60 (the constructor inlined in the pool's sub_5C1DD0) and
// CParty::dtor (0x5BAB00).
class CParty
{
public:
    // CParty::vf00 (0x5BB300): not taken from the pool: "why do you about to delete already
    // deleted !!! [CParty]" and an assert; else the mark is cleared, ResetForPool and back to
    // s_Pool.
    virtual void Release();                                                 // 0

    // sub_5BAA60 (inlined in the pool's sub_5C1DD0; chunk 107): type, master JID and ID 0, the
    // lists and the share map built, then type, master JID, ID and both levels 0 (the in-use
    // byte is left to the pool).
    CParty();
    // CParty::dtor (0x5BAB00; the pool's blocks): ResetForPool, then the members.
    ~CParty();

    // sub_5BABA0 (party in edi): type, master JID and ID 0, every member deleted, both lists
    // emptied, the levels 0 (the shares stay).
    void ResetForPool();
    // sub_5BB340 (party in eax, ID in ecx, type in dl, master pushed): the three values; 1.
    int Init(DWORD_PTR dwID, BYTE byType, DWORD dwMasterJID);
    // sub_5BB360 (__fastcall packet, party; ID pushed; CPartyManager::OnPartyCreated): the ID,
    // then master JID, type and the members (count BYTE, each a new member with its info,
    // AddMember). A refused member asserts, is deleted and gives 0; else 1.
    int LoadFromMsg(CMsg* pMsg, DWORD dwID);
    // sub_5BB460 (__thiscall packet; party, ID pushed; CPartyManager::OnMatchingPartyCreated):
    // the same, and every member online here gets 0xB060 {1, its JID} (the master) or 0xB067
    // {1, its JID} (the others) before AddMember. A refused member asserts, is deleted, 0.
    int LoadFromMatchingMsg(CMsg* pMsg, DWORD dwID);
    // sub_5BC390 (party in ebx; JID, reason pushed; CPartyManager::OnMemberLeft): nothing for an
    // empty party. The member of the JID: 0x3864 {3, JID, reason} to the local members, slot 419
    // (3, JID), it leaves both lists (the second list's entry asserted to be the same), its
    // player loses the dungeon key of the instance record it entered last (backup 0x200) and
    // the member is deleted. A master that left gives the master to the first member: 0x3864
    // {9, JID} and slot 419 (9, JID). Then the levels are counted (not for the last member). 1.
    int RemoveMember(DWORD dwJID, BYTE byReason);
    // sub_5BC730 (player in eax; party, flags pushed; CGObjPC::NotifyRelations): the player
    // (slot 7 asserted) as member: sPartyMember::UpdateInfo with the flags; a changed part goes
    // to the shard manager as 0x3864 {6, party ID, JID, the parts}.
    void SendMemberInfoToShard(CGObjPC* pPC, BYTE byFlags);
    // sub_5BB670 (party in edi, reason pushed; DismissParty): 0x3864 {1, the reason WORD} to the
    // members online here, then slot 419 (1, 0) of each member's player.
    void NotifyDismiss(WORD wReason);
    // sub_5BC210 (party in edi, member pushed; sub_5BEB80): 2 for no member, 0x2C23 when its
    // party type does not go with the first member's; else the member gets the party, 0x3864
    // {2, its info (mask 0xFF)} goes to the members, it joins both lists, the levels are
    // counted, slot 419 (2, its JID) of every member's player, and its player (when online)
    // gets the party info and its shares; 1 (ax).
    WORD AddMember(sPartyMember* pMember);
    // sub_5BDBD0 (packet in eax, party in ebx; sub_5BEDF0): the JID and the info parts of the
    // member (ReadInfo; mask 2 recounts the levels); 0x3864 {6, JID, the parts} to the other
    // members. Nothing for an unknown JID.
    void UpdateMemberInfo(CMsg* pMsg);
    // sub_5BB650 (party in esi; sub_5BDF90): the player of the master's JID (asserted).
    CGObjPC* GetMasterPC();
    // sub_5BB6D0 (party in eax; two values pushed; sub_5BB670, sub_5BC210, sub_5BC390): slot 419
    // of the player of every member that is online (with both values); NULL entries leave the
    // list.
    void CallMembersSlot419(DWORD dwArg1, DWORD dwArg2);
    // sub_5BC340 (__stdcall party; sub_5BC210, sub_5BC390, sub_5BDBD0): the highest member level
    // and the average level (the list is never empty here: a division by the size). Returns the
    // average.
    DWORD CountMembers();
    // sub_5BC650 (party in eax, packet pushed): the mask 0xFF, ID, master JID, type, the member
    // count (asserted against 8 members with type bit 0, else 4) and every member's info with
    // mask 0xFF.
    void WriteToMsg(CMsg* pMsg);
    // sub_5BB930 (player in esi, party pushed; sub_5BC210, sub_5BF150): 0x3065 with WriteToMsg
    // to the player (nothing for NULL).
    void SendInfoTo(CGObjPC* pPC);
    // sub_5BBAE0 (__stdcall party, player; sub_5BC210, sub_5BF150): for a party with type bits 0
    // and 1, every event ID of the player's +0x21F0 gets a share (slot 423 of the player gives
    // its kind) holding the player's JID, or the JID is added to the existing share; nothing for
    // no player or another type.
    void AddMemberShares(CGObjPC* pPC);
    // sub_5BDD70 (party in eax, info pushed; CGObjPC::GetPartyInfo): the levels, the member
    // count, the type, the master JID, and every member's ID appended to the vector.
    void GetInfo(PARTY_INFO* pInfo);

    // The quest shares (m_mapShare by quest ID) of a party with type bits 0 and 1 (chunk 93;
    // the members' accepted quests). FALSE / 0 for another party type.
    // sub_5BBD80 (__thiscall on the player; party, quest ID pushed; CGObjPC_QuestManager, was
    // Party_OnMemberQuestAccepted): a new share of the quest (kind: slot 423 of the player)
    // holding the player's JID, or the JID joins the share once. 0 for no player, else 1.
    int OnMemberQuestAccepted(CGObjPC* pPC, DWORD dwQuestID);
    // sub_5BC090 (party in eax; player, quest ID pushed; was Party_OnMemberQuestRemoved): the
    // player's JID leaves the share of the quest; an emptied share leaves the map. 1 when the
    // JID was in it, else 0 (also for no player or no share).
    int OnMemberQuestRemoved(CGObjPC* pPC, DWORD dwQuestID);
    // sub_5BBF60 (party in eax, JID pushed; sub_5BE1A0): the JID leaves every share; the
    // shares it empties leave the map. 0 for JID 0, else 1.
    int RemoveMemberFromShares(DWORD dwJID);

    // sub_5BB970 (party in eax; event ID, next, value pushed; CGObjPC::vf424): the share of the
    // event gets the next member and the value. FALSE when the party has no share of the event.
    BOOL SetShareNext(DWORD dwEventID, BYTE byNext, DWORD dw02);
    // sub_5BB9E0 (party in eax; share, event ID pushed; CGObjPC::vf425): copies the share of the
    // event (the JIDs one by one). FALSE without a share; a share without JIDs is asserted.
    BOOL FillShare(GOBJ_PARTY_SHARE* pShare, DWORD dwEventID);
    // sub_5BC7F0 (__stdcall party, player, amount, place of the player; CGObjPC::AddGold): a party
    // that shares the items (type bit 1, else an assert and FALSE) splits a positive amount over
    // the player and every member in the player's world within 1000 of the place (reason 23);
    // the player also gets the rest. FALSE when no member takes part, else TRUE.
    BOOL ShareGold(CGObjPC* pPC, DWORD dwAmount, GOBJ_PLACE place);
    // sub_5BCA60 (party in edx, killer in ecx; NPC, damage, count pushed; CGObjNPC::vf399,
    // CGObjCOS_GoldPet::vf399): the experience of the kill for the living members within 1000
    // of the killer (of the NPC without one), with the bonus of the member countries and the
    // level rate of a party support monster. *pwCount: the members that took part.
    BOOL ShareKillExp(CGObjChar* pKiller, CGObjChar* pNPC, DWORD dwDamage, WORD* pwCount);
    // sub_5BCF30 (party in eax; target, count pushed; sub_593800): a party that shares the
    // experience (type bit 0, else an assert) gives every living member in the target's world
    // the Hwan points (CGObjPC::AddHwanCount with the target's game ID).
    void GiveHwanPoints(CGObjChar* pTarget, DWORD dwCount);
    // sub_5BCFF0 (party in eax; job, player, vector pushed; sub_5BD180, sub_5BD510): the living
    // members in the player's world within 1000 of the player whose job state (slot 71) is
    // byJob, appended to the vector.
    void CollectJobMembersInRange(BYTE byJob, CGObjPC* pPC, std::vector<CGObjPC*>* pvecMember);
    // sub_5BD180 (profit in ecx, player in edx; party, amount pushed; sub_6194E0): the gold of a
    // trade sale. A trader (job 1) gets the amount plus the hunters' rate of the trader profit
    // (minus the old profit, which becomes the new one), the hunters (job 3) in range their
    // part; a thief (job 2) shares the amount with the thieves in range. FALSE for other jobs.
    BOOL ShareTradeProfit(__int64* pnProfit, CGObjPC* pPC, __int64 nAmount);
    // sub_5BD510 (__thiscall on the player; party, value pushed; sub_6194E0): the job experience
    // of a trade sale (CFormulae::CalcValueByKind): a trader gets his own, the hunters in range
    // a rate of theirs; the thieves in range share the thief's. FALSE for other jobs.
    BOOL ShareTradeExp(CGObjPC* pPC, __int64 nValue);
    // sub_5BD7F0 (__thiscall on the player; party, target pushed; CGObjPC::sub_4E1F60, was the
    // free Party_ShareTrijobExp): the job experience of a kill (job state 4 asserts, FALSE): the
    // living members in the target's world within 1000 of it (a hunter: only the hunters)
    // share CalcLevelValueRate by their levels, raised by 5 % per other member. TRUE.
    BOOL ShareTrijobExp(CGObjPC* pPC, CGObjChar* pTarget);
    // sub_5BDC80 (update in eax, party pushed; CGObjCOS_Pet's pick-up, CGObjPC's storage
    // manipulator; was the free Party_NotifyPickedItem): 0x3068 {picker JID, RefObjID, the
    // count / durability} to the other members online here.
    void NotifyPickedItem(STORAGE_UPDATE* pUpdate);
    // sub_5BB770 (__stdcall packet, JID; party in ecx): the packet to the client of every member
    // online on this server except dwExceptJID (0: nobody is left out); a NULL member is logged
    // and its node removed. The read position of the packet is reset and the packet released
    // (vf19 of the network engine). eax: the release's result.
    LONG BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptJID);
    // GetMemberByJID (0x5BC5B0, party in eax, JID pushed): the member of the JID (its info's
    // m_dwID), NULL without one; a NULL member is logged and its node removed.
    sPartyMember* GetMemberByJID(DWORD dwJID);

public:
    BYTE                m_bInUse;           // +04 taken from the pool
    DWORD               m_dwID;             // +08
    DWORD               m_dwMasterJID;      // +0C
    BYTE                m_byType;           // +10 bit 0: 8 members (else 4), bit 1: shared
    PartyMemberList     m_listMember;       // +14
    std::list<void*>    m_list20;           // +20
    DWORD               m_dwMaxLevel;       // +2C CountMembers
    DWORD               m_dwAvgLevel;       // +30
    PartyShareMap       m_mapShare;         // +34

    // CQue<CParty> (the pool 0xCECF00, static constructor sub_5C09E0: no init function, 500 per
    // block, the name "CParty" set by sub_5C1650; its Free is 0x5C0BC0).
    static CChunkAllocatorST<CParty> s_Pool;

public:
    // Former free functions (R4b, CParty placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CParty.
    // 0x5bc1c0 (types in al / cl; SR_ShardManager 0x44ed20 has the same code): party types 1 and 3
    // go together, 2 and 4 only with themselves.
    static BOOL IsCompatibleType(BYTE byType, BYTE byOther); // 0x5BC1C0
    // sub_4D4840 (party in eax; sub_4D5510, sub_525DC0): the member list of the party (+0x20, a
    // std::list of member pointers) is turned by one: the first member goes to the end; its DWORD
    // +4 (the JID) is returned, 0 for an empty list.
    static DWORD RotateMembers(BYTE* pParty);               // 0x4D4840
    // sub_5BB8C0 (text in eax, sender name in ecx, party pushed; CGObjChar::vf382; a function of
    // the party, CParty of chunk 18): the party chat to the shard manager: the party job message
    // kind 7 {the party ID (+8), the name, the text}.
    static void SendChat(const std::string& strText, const std::string& strName, void* pParty);
    // sub_5BC7F0: CParty::ShareGold (Party.h); sub_5B9350 (alliance in esi): CurCrestRev of the
    // record (asserted).
    // sub_5BDB30 (place in eax, character in ecx; GObjPC_Social.cpp): TRUE when the character is
    // within 1000 of the place (FALSE without a character).
    static BOOL IsInShareRange(const GOBJ_PLACE* pPlace, CGObjChar* pChar); // 0x5BDB30
    BYTE GetFlags() const;                                  // rewrite helper
    DWORD GetMasterJID() const;                             // rewrite helper
    int GetMemberCount() const;                             // rewrite helper
};

C_ASSERT(FIELD_OFFSET(CParty, m_dwID) == 0x08);

C_ASSERT(FIELD_OFFSET(CParty, m_byType) == 0x10);

C_ASSERT(FIELD_OFFSET(CParty, m_listMember) == 0x14);

C_ASSERT(FIELD_OFFSET(CParty, m_list20) == 0x20);

C_ASSERT(FIELD_OFFSET(CParty, m_dwMaxLevel) == 0x2C);

C_ASSERT(FIELD_OFFSET(CParty, m_mapShare) == 0x34);

C_ASSERT(sizeof(CParty) == 0x40);

typedef stdext::hash_map<DWORD, CParty*> PartyHashMap;      // party ID -> party

// The party manager (the hash map from sub_5C0390; the rest of the object is not known yet).
// sub_5BDE00 (the static constructor of 0xCE2ECC) is the singleton step (assert, then
// g_pPartyManager), the vftable and the hash map.
class CPartyManager : public CSingletonT<CPartyManager>
{
public:
    // Inlined in sub_5BDE00 (chunk 107): the singleton step, the hash map (sub_5C0390).
    CPartyManager() {}
    // CPartyManager::vf00 (0x5BDE80): the scalar deleting destructor of sub_5BDEF0 (the hash
    // map, sub_5BDEA0, then the singleton pointer).
    virtual ~CPartyManager();                                               // 0

    // sub_5BACD0 (manager in edi, party ID pushed; CWicket::vf10 and the party code): the party
    // of the ID, NULL when there is none.
    CParty* FindParty(DWORD dwPartyID);

    // The answers of the shard manager's party messages (sub_5BEB80):
    // sub_5BFAC0 (__stdcall packet; kind 17; no manager): JID, kind, result (WORD). When the
    // player is online: kind 2 or a result other than 1 clears byte 7 of its state block when it
    // is 1; then 0xB06D {kind, result} to the player. The packet is read to its end.
    static void OnMatchingJoinAnswer(CMsg* pMsg);
    // sub_5BFD80 (manager in edi, packet in esi; kind 18): party ID, JID, matching ID; for a known
    // party and an online player a matching ID other than 0 goes to the player's +0x1CD0.
    void OnMatchingIDChanged(CMsg* pMsg);
    // sub_5BDF90 (manager in eax; party ID, reason pushed; sub_5BEE30): the party of the ID is
    // dismissed: NotifyDismiss, the shares cleared, every member online loses the dungeon key
    // of the instance record it entered last (which becomes the active one; backup slot 157
    // 0x200); the master's game world gets slot 10 (kind 0, the party ID); the party leaves
    // the map and goes back to its pool. Nothing for an unknown ID.
    void DismissParty(DWORD dwPartyID, WORD wReason);
    // sub_5BEDF0 (manager in edi, packet in esi; kind 6): party ID, then
    // CParty::UpdateMemberInfo of a known party.
    void OnMemberInfo(CMsg* pMsg);
    // sub_5BEE30 (packet in esi, manager pushed): party ID, reason BYTE; DismissParty.
    void OnDismiss(CMsg* pMsg);
    // sub_5BEF50 (__fastcall manager, packet): party ID, name, text; 0x3026 {4, name, text} to
    // the members of a known party.
    void OnChat(CMsg* pMsg);
    // sub_5BF150 (party ID in eax, manager in edx, player in ecx; the player's login): nothing
    // for party ID 0; a member of the party gets it back (SetParty, SendInfoTo,
    // AddMemberShares), else 0x3864 {1, WORD 0x2C0B} to the player.
    void RejoinParty(DWORD dwPartyID, CGObjPC* pPC);

    // sub_5BEB80 (manager in ecx, packet in eax; CGame's 0x3864): the kind BYTE, then 1
    // OnDismiss, 2 OnMemberJoined, 3 OnMemberLeft, 6 OnMemberInfo, 7 OnChat, 8 OnPartyCreated,
    // 15 OnMatchingPartyCreated, 16 OnMatchingMemberJoined, 17 OnMatchingJoinAnswer, 18
    // OnMatchingIDChanged (others assert); the packet is read to its end. ax: the read position.
    WORD OnShardMsg(CMsg* pMsg);
    // sub_5BED20 (__thiscall packet, manager pushed; kind 2): party ID; a new member with its
    // info joins a known party (deleted when AddMember refuses it).
    void OnMemberJoined(CMsg* pMsg);
    // sub_5BEEA0 (packet in esi, manager pushed; kind 3): party ID, JID, reason BYTE (3
    // asserts); CParty::RemoveMember of a known party.
    void OnMemberLeft(CMsg* pMsg);
    // sub_5BF0E0 / sub_5BFBE0 (manager in eax, packet pushed; kinds 8 / 15): party ID (forward
    // only; 0 asserts); an unknown ID gets a new party from the pool, CParty::LoadFromMsg /
    // LoadFromMatchingMsg, and goes into the map. The load result is not checked.
    void OnPartyCreated(CMsg* pMsg);
    void OnMatchingPartyCreated(CMsg* pMsg);
    // sub_5BFC50 (__thiscall packet, manager pushed; kind 16): party ID; for a known party a new
    // member with its info: its player (when online) gets 0xB067 {1, its JID}, then AddMember
    // (the member is deleted when refused).
    void OnMatchingMemberJoined(CMsg* pMsg);

    // sub_5BE680 (job in eax, manager pushed; trs_sm_partyjob::OnSuccess): by the query type 0
    // OnCreateJobResult, 2 OnJoinJobResult, 10 .. 13 the matching answers; others assert.
    void OnJobResult(trs_sm_partyjob* pJob);
    // sub_5BE710 (job in ebx, manager pushed; query type 0): the party ID (asserted non-zero
    // and unknown). With both members and both players: a pooled party (Init: ID, the type
    // m_dwParam1, the requester as master), 0xB060 {1, JID} to the requester, AddMember of the
    // requester's member (asserted 1), 0xB067 {1, JID} to the target, AddMember of the target's
    // member; the job forgets both members and the party goes into the map. Otherwise 0x3864
    // {3, party ID, requester JID, 1} to the shard manager.
    void OnCreateJobResult(trs_sm_partyjob* pJob);
    // sub_5BE940 (job in eax; query type 2): 0xB067 {1, JID} to the target when online.
    static void OnJoinJobResult(trs_sm_partyjob* pJob);
    // sub_5BF7D0 / sub_5BF870 (job in eax; query types 10 / 11): 0xB069 / 0xB06A {1, the
    // matching entry} to the requester; type 10 also sets his party byte to 4 (without a party)
    // and his matching ID (+0x1CD0) to the entry ID. Without the requester 0x3864 {12, subject
    // ID} to the shard manager.
    static void OnMatchingRegistered(trs_sm_partyjob* pJob);
    static void OnMatchingChanged(trs_sm_partyjob* pJob);
    // sub_5BF900 (__stdcall job; query type 12): 0xB06B {1, subject ID} to the requester, his
    // party byte 0 (without a party) and his matching ID 0. Nothing without the requester.
    static void OnMatchingDeleted(trs_sm_partyjob* pJob);
    // sub_5BF980 (job in eax; query type 13): 0xB06C {1, the unread part of the job's m_Msg}.
    static void OnMatchingListed(trs_sm_partyjob* pJob);
    // sub_5BDF50 (__cdecl kind): a new message 0x3864 with the kind BYTE (the shard manager's
    // party message; the caller sends it).
    static CMsg* NewShardMsg(BYTE byKind);

    // The party matching requests of a player (chunk 86; the callers assert the manager, it is
    // not passed). ax: 1 when the request went to the shard manager, else the error.
    // sub_5BF2A0 (packet in ecx, player in ebx, query type pushed): a trs_sm_partyjob of the
    // player (requester his JID): 10 new entry (from the packet; party ID the player's, 0x2C23
    // when PartyMatch_IsJoinAllowed refuses his job state for the purpose; a player without a
    // party puts his nick name into m_strText), 11 changed entry (subject the entry ID, the
    // same check), 12 removed entry (subject ID from the packet), 13 the list (the page BYTE in
    // m_dwParam1, subject his JID); another type asserts. Started in the overlapped job manager:
    // 1; a failed start gives 2 (the job's OnFailure(2)); the job is deleted then. A NULL
    // player is asserted and used.
    static WORD SendMatchingJob(CMsg* pMsg, CGObjPC* pPC, BYTE byQueryType);   // 0x5BF2A0
    // sub_5BF4D0 / sub_5BF500 / sub_5BF530 (player in eax, packet pushed; no caller in the
    // binary): the check (CheckPartyMatchingForm / Master / Entry), then SendMatchingJob 10 / 11
    // / 12. The check's error, else the job's result.
    static WORD RequestMatchingRegister(CGObjPC* pPC, CMsg* pMsg);             // 0x5BF4D0
    static WORD RequestMatchingChange(CGObjPC* pPC, CMsg* pMsg);               // 0x5BF500
    static WORD RequestMatchingDelete(CGObjPC* pPC, CMsg* pMsg);               // 0x5BF530
    // sub_5BF560 (packet in ecx, player in ebx; CGObjPC::OnPartyMatchingReqA): SendMatchingJob
    // 13.
    static WORD RequestMatchingList(CMsg* pMsg, CGObjPC* pPC);                 // 0x5BF560
    // sub_5BF570 (packet in ecx, player in ebx; CGObjPC::OnPartyMatchingReqB): the join of a
    // matching party: CheckPartyMatchingJoin, then the request (the entry ID from the packet,
    // the player's top masteries, his job state as setting and his member info; the member is
    // cleared before its destructor) goes out (SendMatchingJoin) and the player's party byte
    // (+0x30 +7) becomes 1: 1. The check's error, or 2 when nothing was sent (cannot happen).
    static WORD RequestMatchingJoin(CMsg* pMsg, CGObjPC* pPC);                 // 0x5BF570
    // sub_5BF1F0 (player in eax, request in edi; the job manager singleton is only asserted):
    // 0x7C00 {JID, 0x706D, the request} to the shard manager; the member's guild name is cleared
    // first unless its party type is 4. al: 1.
    static BYTE SendMatchingJoin(CGObjPC* pPC, sPartyInfo* pInfo);             // 0x5BF1F0

public:
    PartyHashMap        m_hashParty;        // +04

public:
    // Former free functions (R4b, CPartyManager placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CPartyManager.
    // sub_5BF9E0 / sub_5BFA20 / sub_5BFA50 / sub_5BFA90 (job in eax, error pushed; the failure of a
    // party job of the query types 10 .. 13, sub_5BEAC0): the error 0xB069 / 0xB06A / 0xB06B /
    // 0xB06C to the requester (+0x2C) when he is online; 0xB069 and 0xB06B also clear BYTE 7 of his
    // state block when he has no party. eax: not used by the caller (GObjPC_Party.cpp).
    static void SendJobErrorB069(trs_wait_response* pJob, WORD wError); // 0x5BF9E0
    static void SendJobErrorB06A(trs_wait_response* pJob, WORD wError); // 0x5BFA20
    static void SendJobErrorB06B(trs_wait_response* pJob, WORD wError); // 0x5BFA50
    static void SendJobErrorB06C(trs_wait_response* pJob, WORD wError); // 0x5BFA90
    // sub_5BEA90 (player in eax, error in edx, opcode pushed): the error to the player when there
    // is one; his party state byte (BYTE 7 of the state block) 3 becomes 4, any other 0.
    static void SendInviteError(CGObjPC* pPC, WORD wError, WORD wOpcode); // 0x5BEA90
    // sub_5BE9B0 / sub_5BEA20 (job in eax, error in ebx, kind pushed; the failed party question
    // of query type 2 / 3, sub_5BE350 with kind 0 and the failed job sub_5BEAC0): kind 1 finds
    // the requester and the target by JID, else by object ID. 2: SendInviteError 0xB060 to the
    // requester, 3: plain 0xB062 to him; both: SendInviteError 0xB067 to the target. eax: not
    // used by the callers.
    static void SendCreateFailed(trs_wait_response* pJob, WORD wError, BYTE byKind); // 0x5BE9B0
    static void SendJoinFailed(trs_wait_response* pJob, WORD wError, BYTE byKind); // 0x5BEA20

    // The party questions of a player (chunk 93; the callers assert the manager, it is not
    // passed; were the PartyManager_* placeholders of GObjPC_Party.h / Transaction.h).
    // sub_5BE280 (inviter in eax; target, party type pushed; CGObjPC::OnPartyCreateReq): asserts
    // that neither has a party; the question (trs_wait_response query type 2, value the type,
    // the inviter's object ID) to the target: the inviter's party state byte 4 becomes 3, any
    // other 1, the target's 1; ax 1. 2 when it is not posted.
    static WORD InviteToNewParty(CGObjPC* pInviter, CGObjPC* pTarget, BYTE byType);
    // sub_5BE2F0 (inviter in esi; target, flags pushed): asserts that the target has no party;
    // the question (query type 3, value the flags, the inviter's object ID and party ID) to the
    // target, whose party state byte becomes 1; ax 1. 2 when it is not posted.
    static WORD InviteToParty(CGObjPC* pInviter, CGObjPC* pTarget, BYTE byFlags);
    // sub_5BE350 (job in esi, answer in al; trs_wait_response::OnSuccess): the target's answer.
    // Type 2: SendCreateFailed (kind 0) with 0x2C0E (no requester), 3 (no target), 2 (the
    // target's state byte is not 1, or the job failed) or 0x2C0C (refused); else PostPartyJob
    // 0. Type 3: the same with SendJoinFailed, 0x2C17 for an answer other than 1, PostPartyJob
    // 2. Another type asserts.
    static void OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer);
    // sub_5BE490 (__cdecl party, JID, reason; sub_5BE1A0): 0x3864 {3, party ID, JID, reason}
    // to the shard manager. eax: the send result.
    static int SendLeaveRequest(CParty* pParty, DWORD dwJID, BYTE byReason);
    // sub_5BE1A0 (JID in ebx; party, mode pushed; CGObjPC::LeaveParty / the kick, was
    // PartyManager_RemoveMember; chunk 107): the member leaves the party: mode 1 clears his last
    // dungeon key, modes 2 / 4 tell the shard manager (SendLeaveRequest); then the shares
    // (CParty::RemoveMemberFromShares) and slot 10 of his game world (kind 1, the player).
    static void RemoveMember(DWORD dwJID, CParty* pParty, BYTE byMode);
    // sub_5BEAC0 (job in eax, error in ecx; was PartyManager_OnTrsFailed; chunk 107): the failed
    // party transaction: 0x3080 with type 2 / 3, 0xB866 with type 0 / 2 / 10 .. 13 (the
    // Send*Failed / SendJobError* answers); anything else asserts.
    static void OnTrsFailed(trs_wait_response* pJob, WORD wError);
    // sub_5BE4F0 (kind in cl, requester in edx; question, target pushed): a trs_sm_partyjob of
    // the kind (0 create: the two members filled from the players into +38 / +3C; 2 join: the
    // party ID of the question; others assert) with both JIDs and the question's +34, started
    // in the overlapped job manager: 1. A failed start gives OnFailure(2), the job is deleted,
    // 0.
    static int PostPartyJob(BYTE byKind, CGObjPC* pRequester, trs_wait_response* pQuestion,
                            CGObjPC* pTarget);
};

C_ASSERT(FIELD_OFFSET(CPartyManager, m_hashParty) == 0x04);

// 0xCE2ECC: the static object (dynamic initializer sub_5BDE00).
extern CPartyManager g_PartyManager;

class CGObjPC;

// GameMsg3833.h: the teleports of the shard manager's 0x3833 message (GameMsg_5BA170,
// GameExtern.h, kinds 1 and 4). The player goes to the point (world region, region, position)
// through a teleport job of state 1 / 3 that owns a new AJ_TELEPORT_POINT (AJ_TARGET_POINT).

// sub_5BA520 (player in edx, position in ecx; world region pointer, region pushed; kind 4,
// answer 1 of the target): log 0xF4 (1, 0), the last teleport position, StopMove facing the move
// angle, the teleport with a timer of 5 s, then 0x7CE6 {6, the world region, the JID} to the
// shard manager. FALSE (asserted) when the point cannot be allocated, else TRUE.
BOOL GameMsg3833_TeleportAndReport(CGObjPC* pPC, const Vector3* pPos,
                                   const DWORD* pdwWorldRegion, WORD wRegionID);

// sub_5BA690 (player in edx, position in ecx; world region pointer, region pushed; kind 1):
// FALSE for a player blocked for 0x20000 (slot 145), in a teleport (slot 72), in state 2 of
// its state block (+0x30 -> +0x0C) or with a cart (slot 187); else log 0x51 (1, 0), the last
// teleport position, StopMove and the teleport with timer 0 (it becomes 0.1 s); TRUE. FALSE
// (asserted) when the point cannot be allocated.
BOOL GameMsg3833_Teleport(CGObjPC* pPC, const Vector3* pPos, const DWORD* pdwWorldRegion,
                          WORD wRegionID);

// sub_5BA490 (player in edi, world / layer key in esi; kind 4): 2 for an unknown world, 0x1C0B
// for a player in state 6 of its state block, 1 when the world's slot 20 lets the player into
// the layer, else the error code of its entry result (CGameWorldMgr::ToErrorCode) (ax).
WORD GameMsg3833_CheckEnterWorld(CGObjPC* pPC, const WORD* pwWorldLayer);

class CGObjPC;

// ---------------------------------------------------------------------------------------------
// Provided by GS62 / GS67 / GS68 / GS69 / GS70 / GS72 / GS73 / GS77 / GS18 (the managers that
// own the query types). The managers pass the job; the getters before the calls only assert.

// sub_59B8D0: CGCharSkillBlock::UseSkill (GCharSkillBlock.h; CGItemMonsterCapsule::vf307 passes
// the item serial and the item Data, CGItemExpendable::vf309 the item serial).

// A member of a game server party (0x68 bytes): sub_5BAD30 ctor (Party.cpp: the info, then
// +00 = 0), sub_5BAD90 dtor (the lock of the player is cleared), sub_46C6A0 the deleting
// destructor; sub_5BAE80 (member in eax, player in esi) fills the member info from the player.
class CParty;
