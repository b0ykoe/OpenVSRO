#pragma once
#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <string>
#include <utility>
#include <vector>
#include "BSNet/Msg.h"
#include "ServerCommon/GuildCommon.h"
#include "SR_GameServer/Transaction.h"
#include "BSLib/SingletonT.h"

// Guild.h: the game server's guild (CGuild : CGuildCommon, RTTI CGuild, vftable 0xAFEAC8, no
// data of its own) and guild manager (CGuildManager : CGuildMgrCommon, the object 0xCF6F68
// built by the static constructor sub_5C5B90, pointer 0xD6A994). The guild of a player is
// CGObjPC +0x1CBC. The alliance's game server members are in GuildCommon.h (Alliance.cpp).
//
// CGuild::~CGuild (0x5C3480) has an empty body: the implicit destructor of the class.
// Guild.cpp: the guild and the leaf functions; GuildManagerMsg.cpp: the guild manager's answers
// to the shard manager's guild messages (dispatcher sub_5C9BD0, chunk 75) and their readers.
//
// The 0x38F5 guild notification goes to the local members of a guild (CGuild::
// BroadcastToLocalMember); its first byte is the kind: 1 disbanded, 2 member joined, 5 guild
// info, 6 member info, 13 / 14 ally info, 18 alliance left, 20 / 22 member list updates, 25 .. 31
// guild war, 35 hostile guild renamed.

class CGObjChar;

struct GUILD_WAR_REQUEST;

class CGObjPC;

class CGuild;

class CGuildMemberGS;

struct trs_sm_guildjob;

class AQ_GuildQuery;

typedef std::vector<std::pair<DWORD, DWORD> > GuildValuePairVector;    // (CharID, value)

// ---------------------------------------------------------------------------------------------
// CGuild

class CGuild : public CGuildCommon
{
public:
    // CGuild::vf04 / vf05 (0x5C3820 / 0x5C37A0, chunk 70): the base's record and members, then
    // the master vote candidates.
    virtual void WriteToMsg(CMsg* pMsg, BYTE bFlag);                        // 4
    virtual void Serialize(CByteStream* pStream, BYTE bFlag);              // 5
    // CGuild::vf08 (0x5C38A0, chunk 70): the hostile guild count and the guild wars.
    virtual void WriteHostileWars(CMsg* pMsg);                              // 8
    // CGuild::vf09 (0x5C4490, chunk 70): 0x38F5 {14, the mask, the ally's WriteInfo of the mask}
    // to the local members; the broadcast's result.
    virtual BOOL NotifyAllyInfo(CGuildCommon* pAlly, BYTE byMask);          // 9
    // CGuild::vf10 (0x5C4DC0, chunk 70): after a master change (new, old member).
    virtual INT_PTR OnMasterChanged(GuildMember* pNewMaster, GuildMember* pOldMaster);    // 10

    // CGuild::BroadcastToLocalMember (0x5C4260, guild in ecx; packet, CharID pushed): the packet
    // to every online member except the CharID (0: nobody), then the packet is freed.
    BOOL BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptCharID);
    // sub_5C4350 (guild in eax, packet in ebx; chunk 75): a copy of the packet (opcode and the
    // whole payload; the packet is marked read) to the region of every online member, then
    // the packet is released. The release's result. A failed copy allocation is not checked.
    BOOL BroadcastToMemberRegions(CMsg* pMsg);
    // sub_5C4FA0 (vote in ebx; guild, kind, flag, value pushed; chunk 75): 0x3908 {kind, ...} to
    // the local members: kind 1 PushCandidate and the vote's WriteInfo; kind 3
    // RemoveMasterCandidate of the vote ID, the vote ID, the flag and with flag 1 the value;
    // kind 5 the vote ID and its m_dw14. Another kind asserts (the packet is released). A NULL vote is asserted and then read. The broadcast's
    // result (the assert's leftover for another kind).
    BOOL OnVoteNotify(CVote* pVote, BYTE byKind, BYTE byFlag, DWORD dwValue);

    // sub_5C34D0 (text in eax, name in ecx; guild, type pushed; sub_5CA040, CAlliance::
    // SendChatToLocal): 0x3026 {type, name, text} to the local members; the broadcast's result.
    BOOL SendChatToLocal(const std::string& strText, const std::string& strName, BYTE byType);
    // sub_5C3540 (__stdcall guild, CharID, level; CGObjPC::SetLevel): 0x78FE {6, guild ID, CharID,
    // 1, level (DWORD)} to the shard manager.
    void OnMemberLevel(DWORD dwCharID, DWORD dwLevel);
    // sub_5C35E0 (guild in eax, position in ebx; world region pointer, region pushed; the GM
    // recall): slot 222 (MoveTo, mode 2) of every member online by name.
    void Recall(const Vector3* pPos, DWORD* pdwWorldRegion, WORD wRegionID);
    // sub_5C3770 (player in eax, guild in edi; CGObjPC::vf391, sub_5C8BF0, sub_5C8D40): the
    // member of the player's CharID gets the player (+0x10) and the player the guild
    // (CGObjPC::SetGuild). Nothing for no player or no member.
    void AttachPC(CGObjPC* pPC);
    // sub_5C3D80 (guild in eax; sub_5CA1B0): 0x38F5 {1} to the local members; a guild in a war
    // asserts (the low byte of the hostile count); then for every member log 63 (master flag)
    // and, when online, the player loses the guild and 0x3100 {its game ID} goes to its region.
    void OnDisbanded();
    // sub_5C4070 (guild in eax, record pushed; sub_5CA3F0): AddMember(1, the record, NULL), 0x38F5
    // {2, the member} to the local members except the new one, then the alliance's
    // NotifyGuildInfo with mask 8.
    void AddMemberAndNotify(CInstanceGuildMember* pRecord);
    // sub_5C4110 (GP in eax, guild in edi, CharID pushed; sub_5CA500): GatheredSP and the
    // member's GP_Donation rise by the GP; 0x38F5 {5, 8, GatheredSP} and {6, CharID, 8, the
    // donation} to the local members. Nothing for an unknown member.
    void OnDonateGP(int nGP, DWORD dwCharID);
    // sub_5C44F0 (ally in edi, guild pushed; CAlliance::NotifyGuildJoined): 0x38F5 {13, the ally's
    // WriteInfo 0xFF} to the local members; asserts for no ally.
    void NotifyAllyJoined(CGuild* pAlly);
    // sub_5C4550 (alliance in eax, guild in esi; sub_5CA5A0, sub_5CA740): the record's Alliance
    // (group 4) becomes the alliance's ID; 0x3102 (CAlliance::WriteToMsg) to the local members.
    void SetAlliance(CAlliance* pAlliance);
    // sub_5C45B0 (guild in edi; guild ID, reason pushed; CAlliance::RemoveGuild): the guild that
    // leaves (this one) clears its Alliance; 0x38F5 {18, reason, guild ID} to the local members.
    // Nothing without a record.
    void OnAllianceGuildRemoved(DWORD dwGuildID, BYTE byReason);
    // sub_5C4650 (guild in edi; CAlliance::Disband): Alliance 0 and 0x38F5 {18, 3} to the local
    // members; asserts without a record or alliance.
    void OnAllianceDisbanded();
    // sub_5C46E0 (__stdcall guild, new master, old master; sub_5CA910): the records swap the
    // master class (0 / 10), the permission (-1 / 0) and the siege authority (1 / 0); 0x38F5 {22,
    // 2, 0x54, both members} to the local members, then slot 10. Asserts for an unknown member.
    void ChangeMaster(DWORD dwNewMasterID, DWORD dwOldMasterID);
    // sub_5C4910 (GP in ecx, guild in edi; sub_5CC630): GatheredSP, then 0x38F5 {5, 8,
    // GatheredSP} to the local members.
    void SetGatheredSP(int nGP);
    // sub_5C49A0 (__stdcall guild, changes; sub_5C69F0): the members with permission 4, changed
    // by the (CharID, permission) pairs, are at most 12.
    BOOL CanApplyPermissions(const GuildValuePairVector& vecChange);
    // sub_5C4BA0 (guild in eax; CGObjPC::OnAvatarInventoryLoaded): the guild chest size of the
    // guild's level (0 / 0 / 30 / 60 / 90 / 120 for level 0 .. 5).
    int GetChestSize();
    // sub_5C4BB0 (__stdcall guild, changes; sub_5CAA20): every (CharID, permission) pair sets the
    // member's permission; the member gets 0x38F5 {6, CharID, 0x10, permission}, the online
    // master the list {22, count, 0x10, the pairs}. BUG(GS-1730): an unknown member asserts and
    // ends the function; the master's list is neither sent nor freed.
    void ApplyPermissions(const GuildValuePairVector& vecChange);
    // sub_5C4F20 / sub_5C4F60 (guild in eax, amount pushed; sub_5CB1E0 / sub_5CB9A0): Booty plus
    // / minus the amount.
    void AddBooty(int nAmount);
    void SubBooty(int nAmount);
    // sub_5C5490 (ally in eax, guild in ecx; CAlliance::NotifyGuildRenamed): slot 9 with mask 1;
    // asserts for no ally.
    void NotifyAllyRenamed(CGuild* pAlly);
    // sub_5C54B0 (name in eax; guild, guild ID pushed; sub_5C50B0): 0x38F5 {35, the guild ID, the
    // new name} to the local members.
    void NotifyHostileRenamed(const std::string& strName, DWORD dwGuildID);
    // sub_5C5510 (kind in al, guild in edx, CharID in ecx; sub_5CBFD0): kind 1 locks the guild
    // for the member (SetLockMember); kind 2 by the lock member clears the guild chest of its
    // player (when online) and the lock; without a lock member it does nothing (the original
    // reads through NULL).
    void OnLockChanged(BYTE byKind, DWORD dwCharID);
    // sub_5C5590 (guild in edi, revision in esi; sub_5CC330): CurCrestRev, and LastCrestRev 0
    // with a revision of 0 (asserted without a record, which is used anyway).
    void SetCurCrestRev(int nCrestRev);
    // sub_5C5600 (GP in eax, attribute in cl, guild in edi; sub_5CC590): MercenaryAttr and
    // GatheredSP, then 0x38F5 {5, 0x48, the record with mask 0x48} to the local members.
    void SetMercenaryAttr(int nGP, BYTE byAttr);
    // sub_5C57C0 (__stdcall guild, CharID, authority; sub_5CC6B0): the member's siege authority,
    // 0x38F5 {6, CharID, 0x40, authority} to the local members and 0x3103 {guild ID, name,
    // authority} to the region of the member's player. Nothing for an unknown member.
    void SetSiegeAuthority(DWORD dwCharID, BYTE byAuthority);
    // sub_5C58C0 (__stdcall guild; sub_5CC750): the members with siege authority 4 / 8 / 0x10
    // lose it; 0x38F5 {22, count, 0x40, (CharID, 0) ...} to the local members and 0x3103 {guild
    // ID, name, 0} to the regions of their online players.
    void ResetSiegeAuthorities();
    // sub_5C52E0 (__thiscall guild; CharID, name by value; sub_5CBDD0): the member's CharName
    // (no dirty group; the dirty bits are cleared), then 0x38F5 {6, CharID, 0x20, name} to the
    // local members. An unknown member asserts.
    void SetMemberName(DWORD dwCharID, std::string strName);
    // sub_5C50B0 (__stdcall guild, name; sub_5CBB00): the record's Name (dirty bits cleared), the
    // guild info to every online member (asserted when the member's player differs from the
    // player of its name), the alliance's NotifyGuildRenamed, and NotifyHostileRenamed on the
    // other guild of every war (a war whose other guild is not loaded is skipped; the original
    // calls through NULL).
    void Rename(const std::string& strName);
    // sub_5C3B50 (packet in eax, guild pushed; sub_5CA480): CharID, kind, value (forward only);
    // kind 1 the CharLevel, kind 2 the member's state; 0x38F5 {6, CharID, kind, value} to the
    // local members (kinds 4 / 8 assert and send {6, CharID, kind}). Another kind asserts and
    // releases the packet.
    void OnMemberValueChanged(CMsg* pMsg);
    // sub_5C3C90 (packet in eax, guild pushed; sub_5CA4B0): the mask and the record fields
    // (CInstanceGuild::ReadFromMsg), 0x38F5 {5, mask, the fields} to the local members, then the
    // alliance's NotifyGuildInfo (name 1, level 2).
    void OnInfoChanged(CMsg* pMsg);

    // sub_5D1350 / sub_5D13C0 (guild in eax; the siege code sub_632A50 / sub_632660): a member
    // has the siege authority (one function per authority in the binary: 16 / 8).
    BOOL HasMemberWithSiegeAuthority(BYTE byAuthority);
    // sub_5D1120 (__fastcall, ecx unused, guild in edx, CharID pushed; sub_5C60B0): the first
    // master candidate vote of kind 0 has the CharID as a candidate; 0 without such a vote.
    BOOL IsCandidateOfMasterVote(DWORD dwCharID);
    // sub_5C5570 (CharID in eax, guild in ecx, name pushed; sub_5CC070): the member's
    // GuildMember::SetCharName; nothing for an unknown member.
    void SetMemberCharName(DWORD dwCharID, const std::string& strName);
    // sub_5C3EA0 (__stdcall guild, CharID, reason; sub_5CA360): 0x38F5 {3, CharID, reason} to the
    // local members; an online member loses the guild (0x3100 to its region) and gets the
    // three-day guild timed job (kind 2), an offline one gets it through the timed job manager
    // of the first online member (none: no job); the member is freed and erased, the alliance's
    // NotifyGuildInfo with mask 8, CountMembers. Nothing for an unknown member.
    void RemoveMember(DWORD dwCharID, BYTE byReason);

public:
    // Former free functions (R4b, CGuild placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGuild.
    // CGuild::ResetSiegeAuthority (0x437b00): _Guild_ResetSiegeAuthority, then the authorities
    // above 2 are cleared in the records (not saved again).
    void ResetSiegeAuthority();                             // 0x437B00
    // sub_5C36C0 (text in eax, sender name in ecx; guild, type pushed; CGObjChar::vf382): the guild
    // (5) / alliance (11) chat to the shard manager: 0x78FE {7, the guild ID, the type, the name,
    // the text}.
    void SendChat(const std::string& strText, const std::string& strName, int nType); // 0x5C36C0
    // sub_5C6240 (player in ecx, level pushed; sub_5C63D0): the guild may rise from the level
    // (1 .. 4): the player's gold (signed 64-bit) is at least the level's gold cost (0x4C31 if not),
    // then the guild's GatheredSP at least the level's GP cost (0x4C32 if not); 1 when both hold.
    // 2 (asserted) without the player; another level is asserted and gives 1. The guild record is
    // read before the level is checked (ax).
    static WORD CheckLevelUpCost(CGObjPC* pPC, BYTE byLevel); // 0x5C6240
    // GS59: sub_580900 Quest::CQuestManager::FindQuestByName (GItemExpendableUse.h).
    // sub_5C3540 is CGuild::OnMemberLevel (Guild.h).
    // sub_5C62E0 (player in edi, points pushed; Guild.cpp): the gathered skill points go to the
    // shard manager (0x78F7 {8, guild ID, CharID, points}) for a living player in a guild up to
    // level 5 (sub_4DEF90, CGObjPC::vf92).
    static void GatherSkillPoints(CGObjPC* pPC, int nPoints); // 0x5C62E0
    // sub_5C7A20 (__stdcall; CSiegeFortress::OnQueryDone sub_6232C0; linked inside
    // GuildCommon.obj): 0x78F7 {45, dwValue1, dwValue2, BYTE 1} to the shard manager. 1.
    static WORD SendShardGuildJob45(DWORD dwValue1, DWORD dwValue2); // 0x5C7A20
    // sub_5D0CF0 (name in ebx, guild pushed): the member of the name, NULL without one (Guild.cpp).
    // sub_5D0CF0 (name in ebx, guild pushed): the member whose name equals the name (case
    // insensitive, CompareStringA), NULL for a name shorter than two characters or no such member.
    static GuildMember* FindMemberByName(const char* pszName, CGuildCommon* pGuild); // 0x5D0CF0
    // sub_5D0E00 (GP cost in eax, attribute in dl, gold cost in ecx; sub_5C7900): the costs of a
    // mercenary attribute: 0 -> 500000 gold / 10000 GP, 1 / 2 / 4 / 8 / 0x10 -> 500000 / 50000,
    // else 100000000 / 100000000. Returns pdwGP.
    static DWORD* GetMercenaryAttrCost(DWORD* pdwGP, BYTE byAttr, DWORD* pdwGold); // 0x5D0E00
    // sub_5D0E80 (guild in eax): the level of the record, 0 without one (al; with a record the upper
    // bits of eax keep the record pointer). Unlike CGuildCommon::GetLevel it checks the record.
    // sub_5D0E80 (guild in eax): the level of the guild (Guild.cpp).
    static BYTE GetLevelChecked(CGuildCommon* pGuild);      // 0x5D0E80
    // sub_5C5730 (__stdcall guild; the callers leave a pointer in ecx, unused): a siege
    // fortress belongs to the guild (CSiegeFortressMgr::FindFortressOfGuild).
    static BOOL HasFortress(CGuildCommon* pGuild);          // 0x5C5730
    // sub_5C5760 (guild in esi; CGObjPC's siege world mask, was Guild_Sub5C5760; the guild
    // requests 0xB103 / 0xB0FF): while a siege runs, a guild that holds a fortress or has a
    // request at one (CSiegeFortressMgr::FindRequestOfGuild).
    static BOOL IsInSiege(CGuildCommon* pGuild);            // 0x5C5760
    // sub_5D0FF0 (guild in eax; sub_5C7900): two of the five mercenary attribute bits are set
    // (more than two asserts).
    static BOOL HasTwoMercenaryAttrs(CGuildCommon* pGuild); // 0x5D0FF0
    // sub_5C56C0 (guild in edi; AQ_COSManipulator::Init, CGObjPC_COSManager's mercenary summon,
    // TypeID4 5): the mercenaries the guild may summon by its level (the record is not
    // checked): 0 / 0 / 0 / 1 / 3 / 6 for levels 0 .. 5, 0 / 0 / 0 / 1 / 5 / 10 when the guild
    // is the master guild of its alliance (0xADE900 / 0xADE93C, DWORD tables read as bytes).
    static BYTE GetMercenaryCount(CGuildCommon* pGuild);    // 0x5C56C0
    // sub_5D0E90 (guild in eax): the alliance ID of the record, 0 without one.
    // sub_5D0E90 (guild in eax): the alliance ID of the guild (Guild.cpp).
    DWORD GetAllianceIDChecked();                           // 0x5D0E90
    // sub_5D0F80 (CharID in eax, guild in ecx, permission in esi; Guild.cpp, declared in Guild.h
    // too): the member has every bit of the permission.
    // sub_5D0F80 (CharID in eax, guild in ecx, permission in esi; CGObjChar::vf382, the invite /
    // kick requests): the member's record has every bit of the permission (Permission +0x54);
    // FALSE without the member, asserted FALSE without its record.
    static BOOL HasPermission(DWORD dwCharID, CGuildCommon* pGuild, DWORD dwPermission); // 0x5D0F80

public:
    // Former free functions (R4b2, CGuild placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    BYTE GetByte44();                                       // rewrite helper
};

C_ASSERT(sizeof(CGuild) == 0x50);

// The byte +0x44 of a guild (tested above 0 by CGObjPC::vf391): the low byte of the element
// count of m_mapHostile (+0x3C, its size at +0x44). R4b2: formerly Guild_GetByte44
// (GObjPCProvidedB.h).
inline BYTE CGuild::GetByte44()
{
    return (BYTE)m_mapHostile.size();
}

// ---------------------------------------------------------------------------------------------
// CGuildManager

typedef stdext::hash_map<std::string, CGuild*> GuildNameHashMap;

class CGuildManager : public CGuildMgrCommon,
                      public CSingletonT<CGuildManager>
{
public:
    // Inlined in sub_5C5B90 (chunk 107): the base, the singleton step (g_pGuildManager), the
    // vftable and the name map.
    CGuildManager();
    // sub_5C5C90 (deleting destructor vf00): the name map, g_pGuildManager NULL, then
    // ~CGuildMgrCommon (sub_5D1750).
    virtual ~CGuildManager();                                               // 0
    // CGuildManager::vf01 (0x5C5D00): a jump to the base's Load.
    virtual BOOL Load();                                                    // 1
    // CGuildManager::vf03 (0x5C5D10): the name map is cleared, then the base's Reset (called
    // directly); exit(0) when it fails. 1.
    virtual BOOL Reset();                                                   // 3
    // CGuildManager::vf04 (0x5C5D70): a new CGuild (0x50) initialised from the record (slot 1;
    // deleted and NULL when that fails) goes into the guild map by ID and the name map by the
    // record's Name; a known ID or name is asserted (the insert then keeps the old entry). NULL
    // for no record.
    virtual CGuildCommon* CreateGuild(CInstanceGuild* pRecord);             // 4
    // CGuildManager::vf05 / vf06 (0x5C8800 / 0x5C88D0): both guilds of the war (Guild[0],
    // Guild[1]) get / lose the hostile entry; a guild whose war count (byte +0x44) goes from 0
    // to 1 / back to 0 sends 0x30EF {0 / 1, guild ID} to the regions of its members. 1; 0 when
    // a guild is missing (or the removal fails). vf05 asserts a NULL war (0); vf06 reads it.
    virtual BOOL AddHostileGuilds(CInstanceGuildWar* pWar);                 // 5
    virtual BOOL RemoveHostileGuilds(CInstanceGuildWar* pWar);              // 6
    // CGuildManager::vf07 (0x5C87F0): the shard manager's slot; asserts, 1.
    virtual WORD OnCombatResult(CInstanceGuildWar* pWar, GuildMember* pKiller,
                                GuildMember* pVictim, int nPoint,
                                const std::string& strKillerName,
                                const std::string& strVictimName);         // 7

    // sub_5DCC10 (TrainingCamp.cpp): the first guild (by ID) with a member of the CharID, NULL
    // for 0 or none.
    CGuildCommon* FindGuildByMember(DWORD dwCharID);
    // sub_411600 (manager in ecx, ID pushed): the game server's CGuildMgrCommon::FindGuild (one
    // folded copy with CTrainingCampMgrCommon::FindCamp).
    CGuild* FindGuild(DWORD dwGuildID)
    {
        return static_cast<CGuild*>(CGuildMgrCommon::FindGuild(dwGuildID));
    }
    // sub_5C7AA0 (manager in ecx, reason in ebx; guild ID, value, points pushed; the siege
    // query answers sub_6232C0; linked inside GuildCommon.obj like SendShardGuildJob45): a
    // change of the guild's gathered skill points goes to the shard manager (0x78F7 {53, guild
    // ID, value, points, BYTE reason, BYTE 0}): 1. Asserted failures: 0x4C0D without the guild,
    // 0x4C11 when GatheredSP is below nPoints (signed), 0x4C0B for a reason of 9 or more, 2 when
    // no packet could be allocated.
    WORD SendGatheredSPChange(int nReason, DWORD dwGuildID, DWORD dwValue, int nPoints);

    // sub_5C9BD0 (manager in ecx, packet in eax; Game.cpp 0x38F5, formerly GameMsg_5C9BD0): the
    // kind byte picks the handler below (9 and 10 both OnInfoChanged, 38 / 39 the guild crest,
    // 40 / 41 the alliance crest); 32 reloads (slot 3, "Guild Information Reloaded!!" when it
    // returns 1); an unknown kind asserts. Then the packet is marked read.
    void OnShardMsg(CMsg* pMsg);
    // sub_5CC330 (__fastcall manager, packet; kinds 38 / 39): guild ID, crest revision; the
    // guild's SetCurCrestRev, then 0x3257 {1, guild ID, name, revision} to the regions of its
    // members. 0; an unknown guild asserts (the assert's leftover).
    BOOL OnGuildCrestChanged(CMsg* pMsg);
    // sub_5CC4B0 (packet in eax, manager in ecx; kinds 40 / 41): alliance ID, crest revision;
    // the alliance (slot 9, asserted) gets SetCurCrestRev, then 0x3257 {2, alliance ID, the
    // guild names, revision} to the regions of the members of its guilds.
    void OnAllianceCrestChanged(CMsg* pMsg);

    // The answers to the shard manager's guild messages (dispatcher sub_5C9BD0, which rewinds the
    // packet afterwards). The functions that get no manager use the asserted singleton.
    // sub_5CA040 (__fastcall manager, packet): guild ID, type, name, text (forward only); type 11
    // goes to the alliance (nothing without one), the rest to the guild.
    void OnChat(CMsg* pMsg);
    // sub_5CA1B0 (__fastcall manager, packet): guild ID (forward only); the guild's OnDisbanded,
    // the name leaves the name map (asserted when missing), the guild is deleted and erased.
    void OnGuildDisbanded(CMsg* pMsg);
    // sub_5CA3F0 (packet in eax, manager pushed): guild ID (forward only), a new member record
    // (table 0x0C) read from the packet, AddMemberAndNotify.
    void OnMemberJoined(CMsg* pMsg);
    // sub_5CA480 (packet in eax, manager pushed): guild ID (forward only), the guild's
    // OnMemberValueChanged.
    void OnMemberValueChanged(CMsg* pMsg);
    // sub_5CA4B0 (packet in esi, manager pushed): guild ID, the guild's OnInfoChanged.
    void OnInfoChanged(CMsg* pMsg);
    // sub_5CA500 (packet in esi, manager pushed): guild ID, CharID, GP; the guild's OnDonateGP.
    void OnDonateGP(CMsg* pMsg);
    // sub_5CA5A0 (packet in eax, manager in ecx): alliance ID, two guild IDs: a new allied clan
    // record (table 0x0D; asserted without the table) becomes an alliance (slot 8) with the
    // guilds in slots 0 / 1, both guilds SetAlliance. A missing guild is asserted and the record
    // freed before the alliance is made.
    void OnAllianceCreated(CMsg* pMsg);
    // sub_5CA740 (packet in eax, manager pushed): alliance ID, guild ID, slot: the guild goes
    // into the slot (CAlliance::SetGuild), SetAlliance, CAlliance::NotifyGuildJoined. An
    // unknown alliance is asserted and logged ("Alliance Update handling error!! ..."), an
    // unknown guild logged ("No Guild!! ID[%d]").
    void OnAllianceGuildJoined(CMsg* pMsg);
    // sub_5CA850 (packet in eax): kind, alliance ID; kind 3 disbands the alliance, else guild ID
    // and RemoveAllianceGuild. al: their result.
    static BYTE OnAllianceChanged(CMsg* pMsg);
    // sub_5CD3B0 (__stdcall alliance ID, guild ID, reason): the alliance's RemoveGuild; 1, or 0
    // (asserted) for an unknown alliance (al).
    static BYTE RemoveAllianceGuild(DWORD dwAllianceID, DWORD dwGuildID, BYTE byReason);
    // sub_5CD400 (alliance ID in edi, manager in esi): the alliance's Disband, then slot 10
    // (RemoveAlliance); 1, or 0 (asserted) for an unknown alliance (al).
    BYTE DisbandAlliance(DWORD dwAllianceID);
    // sub_5CA910 (packet in esi): guild ID, new master, old master; the guild's ChangeMaster,
    // then its alliance's NotifyGuildInfo with mask 4 ("Ooops!! Alliance is invalid!!! ..." when
    // the alliance is not found).
    static void OnMasterChanged(CMsg* pMsg);
    // sub_5CAA20 (__thiscall packet): guild ID, count, (CharID, permission) pairs; the guild's
    // ApplyPermissions, then 0x38F5 {20, count, the pairs} to its local members.
    static void OnPermissionsChanged(CMsg* pMsg);
    // sub_5CAC40 (packet in eax, manager pushed): war ID, guild ID of the surrendering guild;
    // 0x38F5 {26, war} to it and {27, war} to the other guild, log 76 for both masters. Asserts
    // for an unknown war or guild.
    void OnGuildWarSurrendered(CMsg* pMsg);
    // sub_5CADE0 (__thiscall packet, manager pushed): a new war record (table 0x0E) read from the
    // packet, the packed current time; AddGuildWar, 0x38F5 {25, the war with the seconds left,
    // the other guild's name} to both guilds, log 75 for the online masters ("OnGuildWarBegun
    // can't AddGuildWar Failed!!! ..." when the war is known).
    void OnGuildWarBegun(CMsg* pMsg);
    // sub_5CB430 (__fastcall manager, packet): war ID, points, the killer's guild, CharID and name,
    // the victim's guild, CharID and name: the war's point gain of the killer's side, the
    // killer's contribution and kill count, the victim's death count; 0x38F5 {29, 1, ...} to the
    // killer's guild, {29, 2, ...} to the victim's. BUG(GS-1734): a name from the packet is
    // preceded by an extra empty string.
    void OnGuildWarKill(CMsg* pMsg);
    // sub_5CB9A0 (packet in eax, manager pushed): (the guild war table asserted) guild ID,
    // amount; Booty minus the amount and the online master gets it as gold (reason 11).
    void OnBootyPaid(CMsg* pMsg);
    // sub_5CBAB0 (packet in eax, manager pushed): the packed time; NotifyWarRemainingTimes.
    void OnWarRemainingTimes(CMsg* pMsg);
    // sub_5C7D10 (packed time pointer in eax, manager pushed): every war with an end time and
    // seconds left sends 0x38F5 {31, war ID, the seconds} to both guilds.
    void NotifyWarRemainingTimes(DWORD dwPackedNow);
    // sub_5CBFD0 (packet in esi, manager pushed): guild ID, CharID, kind; OnLockChanged.
    void OnLockChanged(CMsg* pMsg);
    // sub_5CC590 (packet in esi, manager pushed): guild ID, attribute, GP; SetMercenaryAttr.
    void OnMercenaryAttrChanged(CMsg* pMsg);
    // sub_5CC630 (packet in esi, manager pushed): guild ID, GP; SetGatheredSP.
    void OnGatheredSPChanged(CMsg* pMsg);
    // sub_5CC6B0 (packet in esi, manager pushed): guild ID, CharID, authority; SetSiegeAuthority.
    void OnSiegeAuthorityChanged(CMsg* pMsg);
    // sub_5CC7A0 (packet in ebx, manager pushed): a new GP history record (table 0x0F) read from
    // the packet goes to the front of its guild's history. Asserts for no packet or nothing to
    // read; the record of a guild that is not found is freed (asserted).
    void OnGPHistoryAdded(CMsg* pMsg);
    // sub_5CC750 (packet in eax, manager pushed): guild ID; ResetSiegeAuthorities (asserted for
    // an unknown guild).
    void OnSiegeAuthoritiesReset(CMsg* pMsg);
    // sub_5CC840 (packet in esi, manager pushed): guild ID, count; PopGPHistory. Asserts for no
    // packet; nothing for an unknown guild.
    void OnGPHistoryPopped(CMsg* pMsg);
    // sub_5CA3B0 (packet in eax, manager in edi): guild ID (forward only); the record from the
    // DB (LoadGuildById) and slot 4 (CreateGuild), else "LoadGuild Data Failed!! GUILDID[%d]".
    void OnGuildCreated(CMsg* pMsg);
    // sub_5CA360 (packet in eax, manager pushed): guild ID, CharID, reason (forward only); the
    // guild's RemoveMember.
    void OnMemberLeft(CMsg* pMsg);
    // sub_5CB1E0 (__fastcall manager, packet): war ID, winner guild ID; the winner gets the
    // lodged gold as booty, both guilds of the war get 0x38F5 {28, war ID, winner} and log 77
    // for their masters (the war record, the winner's name), then RemoveGuildWar. An unknown war
    // or winner asserts and logs; the notification of a guild that is not found is released.
    void OnGuildWarWon(CMsg* pMsg);
    // sub_5CBB00 (__fastcall manager, packet): guild ID, name; a name CheckSqlInjection refuses
    // skips the rest of the packet. The guild (asserted) leaves the name map under its old name
    // (asserted when missing), joins it under the new one and is renamed (CGuild::Rename).
    void OnGuildRenamed(CMsg* pMsg);
    // sub_5CBDD0 (__thiscall packet, manager pushed): guild ID, CharID, name (CheckSqlInjection
    // as above); the guild's (asserted) SetMemberName.
    void OnMemberNameUpdated(CMsg* pMsg);
    // sub_5CC070 (__fastcall manager, packet): guild ID, CharID, name (CheckSqlInjection as
    // above); the guild's (asserted) SetMemberCharName, then 0x3256 {guild ID, the member's
    // CharName, name} to the local members and, for a logged-in member, to its region (the
    // member asserted when missing).
    void OnMemberCharRenamed(CMsg* pMsg);

public:
    // +28 / +29: the CSingletonT base (RTTI mdisp 0x29)
    GuildNameHashMap    m_hashGuildByName;  // +2C (sub_5CDAA0)

public:
    // Former free functions (R4b, CGuildManager placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGuildManager.
    // CGuildManager::ResetSiegeAuthority (0x43c5a0, CSiegeFortressMgr::OnMsg_385F) on
    // GetSingleton_CGuildManager: the reset and 0x38F5 subtype 47.
    static void ResetSiegeAuthority(DWORD dwGuildID);       // 0x43C5A0
    // sub_51DD40 (name in eax, manager in esi; sub_51DE90, sub_5C6B60; part 43): the guild of the
    // name in the hash map +0x2C of the guild manager, NULL without one.
    void* FindGuildByName(const std::string& strName);      // 0x51DD40
    // sub_5C6550 (__stdcall player, target object ID; Guild.cpp; the caller takes the guild manager
    // singleton first, but the function gets no object): the alliance invitation of the target's
    // guild (0xB0FB). The player must be alive, the master of a guild of level 2 or more that leads
    // its alliance (if any); the target alive, the master of another, non-hostile guild of level 2
    // or more without an alliance. Then a wait response of query type 6 (the requester's game ID
    // and guild ID) goes to the target: 1, or 3 when it cannot be posted. Error codes otherwise (2
    // without a player, 3 without a living target or one that is not a player; the original reads
    // any object as a player).
    static WORD CheckAllianceInvite(CGObjPC* pPC, DWORD dwTargetID); // 0x5C6550
    // sub_5C72A0 (player in esi; the 0xB114 request at a guild NPC): 0xB114 {1, the booty of the
    // guild}; 2 without a player, 0x4C0D without a guild, 0x4C45 while the booty is 0, else 1.
    static WORD Sub5C72A0(CGObjPC* pPC);                    // 0x5C72A0
    // sub_5CD020 / sub_5CD100 (__stdcall job; sub_5CC8D0): the failed guild crest (un)registration
    // is logged with the guild name (slot 94) of the requester when he is online.
    static void LogGuildCrestRegisterFailed(trs_wait_response* pJob); // 0x5CD020
    static void LogGuildCrestUnregisterFailed(trs_wait_response* pJob); // 0x5CD100
    // sub_5CD1E0 / sub_5CD220 (job in eax): the failed alliance crest (un)registration is logged
    // with the name of the requester when he is online.
    static void LogCrestRegisterFailed(trs_wait_response* pJob); // 0x5CD1E0
    static void LogCrestUnregisterFailed(trs_wait_response* pJob); // 0x5CD220
    // sub_5C8510 (__stdcall job, answer; trs_wait_response::OnSuccess for the query types 5, 6
    // and 10): the answer of the target to a guild question (Guild.cpp).
    static void OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer);  // 0x5C8510
    // sub_5CCBD0 (kind in eax, job in ecx, error pushed; OnWaitResponse 5 with kind 0, the failed
    // job of query type 2 with kind 1): the failed guild join to both players and the char log.
    static void SendJoinFailed(DWORD dwKind, trs_wait_response* pJob, WORD wError); // 0x5CCBD0
    // sub_5CCC60 (error in eax, player in edx, opcode in ecx): the error when there is a player.
    static void SendErrorIfOnline(CGObjPC* pPC, WORD wOpcode, WORD wError); // 0x5CCC60
    // sub_5CCB50 (error in eax, job in ebx; query type 0 of OnTrsFailed): 0xB0F0 to the
    // requester when he is online, then the char log 62 of him or of the CharID +34.
    static void SendCreateFailed(trs_wait_response* pJob, WORD wError); // 0x5CCB50
    // sub_5CCE50 (job in ecx, error pushed; query type 36): 0xB250 {2, error} to the requester
    // when he is online; with 0x4C48 also the CharName of the guild's lock member.
    static void SendB250Failure(trs_wait_response* pJob, WORD wError); // 0x5CCE50
    // sub_5CC8D0 (error in ax, job in ecx; was GuildManager_OnTrsFailed): the failed guild
    // transaction (0x3080 types 5 / 6 / 10, 0xB8F7 types 0 .. 50); others assert.
    static void OnTrsFailed(trs_wait_response* pJob, WORD wError);     // 0x5CC8D0
    // The guild NPC requests of chunk 107 (player in a register; were the GuildManager_Sub5C6900
    // / 5C7880 / 5C7900 / 5C7BB0 placeholders; 1 started, 2 not, else the error).
    // sub_5C6900 (player in edi, CharID pushed; 0xB103): query type 19.
    static WORD RequestB103(CGObjPC* pPC, DWORD dwCharID);              // 0x5C6900
    // sub_5C7880 (amount in edi, player in esi; 0xB258): skill points, query type 42.
    static WORD RequestB258(DWORD dwAmount, CGObjPC* pPC);              // 0x5C7880
    // sub_5C7900 (attribute in bl, player in esi; 0xB259): mercenary attribute, query type 43.
    static WORD RequestB259(BYTE byAttr, CGObjPC* pPC);                 // 0x5C7900
    // sub_5C7BB0 (authority in bl; player, CharID pushed; 0xB0FF): siege authority, query
    // type 46.
    static WORD RequestB0FF(BYTE byAuthority, CGObjPC* pPC, DWORD dwCharID); // 0x5C7BB0

    // sub_5C80A0 (__fastcall value, argument; player, query type, value 2 pushed; the callers
    // take the guild manager singleton first, the function gets no object;
    // "CGuildMamager::SendOlappedGuildJobReqToSM()"): a trs_sm_guildjob (0x78F7) of the player
    // with the fields of the query type (see Guild.cpp), started in the overlapped job manager.
    // 1 when started; 0 for an unknown type, a missing guild or member (logged for 2 / 3) or a
    // failed start (the job's OnFailure(2)); the job is deleted then.
    static int SendGuildJobReq(DWORD_PTR dwValue, void* pArg, CGObjPC* pPC, BYTE byQueryType,
                               DWORD_PTR dwValue2);                         // 0x5C80A0
    // sub_5C7000 (__fastcall war, killer; victim, attacker pushed): 0x78FE {29, war ID, the
    // victim's guild ID, ID and nickname, the killer's guild ID, ID and nickname, the points}
    // to the shard manager. The points come from the level of the attacker (a COS) or of the
    // killer against the victim's: 1 up to -6, 100 + 15 per level up to 10, else 251. A
    // nickname is empty for job state 4. All four are asserted.
    static void SendWarKill(CInstanceGuildWar* pWar, CGObjPC* pKiller, CGObjPC* pVictim,
                            CGObjChar* pAttacker);                      // 0x5C7000
    // sub_5C7CC0 (result in ax, out in ecx; CGItemExpendable's guild crest item): the result
    // of the crest operations as the item's result: 1 1, 0x4C0D 0x18BA, 0x4C1E 0x18BC, 0x4C2F
    // 0x18BD, 0x4C4A 0x18BB, else 2.
    static void ToItemResult(WORD wResult, WORD* pwResult);             // 0x5C7CC0

    // Chunk 93: the requests of CGObjPC's guild message handlers (player in a register; the
    // callers take the guild manager singleton first, the functions get no object; the job's
    // result: 1 started, 2 not).
    // sub_5C5F90 (player in ecx, name in ebx; 0x70F0): 0x4C18 for an empty name; log 60
    // "Name: %s (CurGold: %I64d)" (2, asserted, when it does not fit), query type 0 with the
    // name.
    static WORD CreateGuild(CGObjPC* pPC, const std::string* pName);   // 0x5C5F90
    // sub_5C60B0 (__stdcall player, member, mode; 0x70F4 leave / 0x70F5 kick): 2 without a
    // player or for another mode (asserted), 0x4C0D without a guild, 0x4C48 for the member who
    // holds the guild lock. Leave (1): 0x4C38 for a master vote candidate, 5 for another
    // member than the player, 0x4C1F for the master; log 70. Kick (2): 0x4C39 for a candidate,
    // 0x4C36 for the player himself, 0x4C1F for the master; log 71 for the player (the member's
    // name) and the member. Then query type 3 with the member's CharID, the member and the mode.
    static WORD RemoveMember(CGObjPC* pPC, GuildMember* pMember, BYTE byMode); // 0x5C60B0
    // sub_5C84B0 (player in ecx, target in eax, guild pushed; 0x70F3): log 67 with the target's
    // name, then a wait response of query type 5 to the target (the player's game ID, the
    // guild ID): 1, or 2 when it was not posted.
    static WORD Invite(CGObjPC* pPC, CGObjPC* pTarget, CGuildCommon* pGuild); // 0x5C84B0
    // sub_5C7390 (player in ebx; manager, war ID pushed; no caller in the binary): 0x4C0D
    // without a guild, 2 for an unknown war, 0x4C1E when the player is not the master, 0x4C25
    // when the other guild of the war is unknown; else the hostile request to the shard
    // manager: 1.
    WORD RequestWarHostile(CGObjPC* pPC, DWORD dwWarID);               // 0x5C7390
    // sub_5C8050 (player in eax, war ID pushed): 0x7C00 {the player's JID, 0x7112, the war ID}
    // to the shard manager (the overlapped job manager is asserted). TRUE.
    static BOOL SendWarHostileRequest(CGObjPC* pPC, DWORD dwWarID);    // 0x5C8050

    // The answers of AQ_GuildQuery (vf07 / vf08; the callers assert the guild manager).
    // sub_5C7F10 (job in eax, result pushed): the job type 11 is asserted; the master election
    // check's answer (TRUE) or failure.
    static void OnQueryDone(AQ_GuildQuery* pJob, BOOL bSucceeded);     // 0x5C7F10
    // sub_5C7F40 (job in edi): kind 0 only (else asserted); for the online player (+30, a JID;
    // asserted when gone): result 0 0xB105 0x4C33, 1 query type 21 of the player's guild
    // ("SendOlappedGuildJobReqToSM FAILED!! ..." and 0xB105 2 when it fails), -1000 asserted,
    // "AsyncQuery GUILD FAILED!! ..." and 0xB105 2; another result is asserted.
    static void OnElectionCheckDone(AQ_GuildQuery* pJob);              // 0x5C7F40
    // sub_5C8000 (job in eax): kind 0 only (else asserted); 0xB105 2 to the online player
    // (asserted when gone).
    static void OnElectionCheckFailed(AQ_GuildQuery* pJob);            // 0x5C8000

    // The guild NPC requests (player in a register; 2 without a player, 0x4C0D without a
    // guild, 0x4C1E when the player is not the master; the job's result: 1 started, 2 not).
    // sub_5C7330 (0xB113): the booty (above 0, else 0x4C45) as query type 30.
    static WORD RequestB113(CGObjPC* pPC);                              // 0x5C7330
    // sub_5C7440 / sub_5C74D0 (0xB250 / 0xB251): guild level 2 (else 0x4C4A); the master or a
    // member with permission 8; query type 36 with the value 1 / 2.
    static WORD RequestB250(CGObjPC* pPC);                              // 0x5C7440
    static WORD RequestB251(CGObjPC* pPC);                              // 0x5C74D0
    // sub_5C7560 (name in ebx; player in esi, value pushed; 0xB256): guild level 4 (else
    // 0x4C51); a name of at most 12 characters that CGame::IsValidCharName accepts (else
    // 0x4C4D) as query type 37 with the value.
    static WORD RequestB256(const std::string* pName, CGObjPC* pPC, DWORD dwValue); // 0x5C7560

    // Chunk 66: the guild requests of a player (player in a register; 0x4C0D without a guild,
    // 0x4C1E when the player is not the master; the job's result: 1 started, 2 not).
    // sub_5C63D0 (player in esi; 0xB0FA): 2 without a player, 0x4C07 when not alive (slot 62),
    // 0x4C21 from guild level 5, the error of CGuild::CheckLevelUpCost; query type 9.
    static WORD RequestLevelUp(CGObjPC* pPC);                           // 0x5C63D0
    // sub_5C6480 (player in ebx, title and text pushed; 0xB0F9): 2 / 0x4C07 as above, the
    // member needs permission 16 (else 0x4C1E), the title 1 .. 0x80 (else 0x4C22) and the text
    // 1 .. 0x800 characters (else 0x4C23); query type 10 with both strings.
    static WORD RequestNotice(CGObjPC* pPC, const std::string* pTitle,
                              const std::string* pText);                // 0x5C6480
    // sub_5C6710 (player in esi): 0x4C2F without an alliance (or an unknown one); query type 16
    // with the CharID.
    static WORD RequestLeaveAlliance(CGObjPC* pPC);                     // 0x5C6710
    // sub_5C67A0 (player in ebx, guild ID pushed; 0xB0FD): 0x4C2F without an alliance, 0x4C1E
    // when the guild is not the alliance's master guild, 0x4C30 when the guild ID is not in the
    // alliance; query type 17 with the CharID and the guild ID.
    static WORD RequestKickAllianceGuild(CGObjPC* pPC, DWORD dwGuildID); // 0x5C67A0
    // sub_5C6870 (player in esi): 2 without a player, 0x4C46 for a guild at war (hostile
    // entries), 0x4C48 while a member holds the guild lock; query type 1 with the guild ID
    // and the CharID.
    static WORD RequestDisband(CGObjPC* pPC);                           // 0x5C6870
    // sub_5C69F0 (pairs in edi, player pushed; 0xB104): 0x4C4B when CGuild::CanApplyPermissions
    // refuses; while a member holds the guild lock, 0x4C4C when a pair takes permission 8 from
    // him; query type 20 with the pairs.
    static WORD RequestPermissions(GuildValuePairVector* pPairs, CGObjPC* pPC); // 0x5C69F0
    // sub_5C6AC0 (player in ebx; 0xB105): 0x4C37 while a master candidate vote runs, 0x4C33 when
    // the master's member is missing (asserted) or offline (state 0); else an AQ_GuildQuery
    // election check (the player's JID) posted to the DB: 1, or 2 (the job back to its pool).
    static WORD RequestMasterElection(CGObjPC* pPC);                    // 0x5C6AC0
    // sub_5C6B60 (__thiscall guild name; player, request pushed; 0xB0F7): 0x4C25 for an
    // unknown guild; its master (record and member asserted) must be online (else 0x4C60) and
    // within 300 of the player (else 0x4C60); 0x4C0D without a guild; 2 for no request, a
    // victory point index from 8 or a duration above 30 days / 23 hours / 50 minutes; 3 for
    // the own guild; 0x4C1E not the master; 0x4C43 the gold below the lodged gold, 0x4C5E a
    // lodged gold above 500,000,000; 0x4C3E / 0x4C3F 50 wars of either guild; 0x4C3A already at
    // war; 0x4C41 the same alliance; 0x4C79 both in flag worlds; 0x4C7A either in a world of
    // slot 30; else the question (query type 10, the request) to the master: 1, or 3 when it
    // was not posted.
    static WORD RequestWar(const std::string* pGuildName, CGObjPC* pPC,
                           const GUILD_WAR_REQUEST* pRequest);          // 0x5C6B60
    // sub_5C6FB0 (attacker in ebx, victim in edi, killer in esi; CGObjPC::OnKill kind 5): 2 for
    // a missing object or guild; 0x4C40 when the victim's guild has no hostile entry of the
    // killer's guild; else SendWarKill with its war: 1.
    static WORD OnWarKill(CGObjChar* pAttacker, CGObjPC* pVictim, CGObjPC* pKiller); // 0x5C6FB0

    // The crest items (CGItemEquip's guild crest item; guild level 4, 5 for the alliance, else
    // 0x4C4A; the master only).
    // sub_5C7600 (player in esi, crest pushed): the guild crest (0x100 bytes) as query type 38;
    // 0x4C4E while the guild has a crest (CurCrestRev).
    static WORD RegisterGuildCrest(CGObjPC* pPC, const BYTE* pCrest);   // 0x5C7600
    // sub_5C7690 (player in edi): query type 39; 0x4C4F while the guild has no crest.
    static WORD UnregisterGuildCrest(CGObjPC* pPC);                     // 0x5C7690
    // sub_5C7710 (manager in ebx, player in edi, crest pushed): the alliance of the guild
    // (slot 9; 0x4C2F without one) must be led by the guild (else 0x4C1E); 0x4C4E while it has
    // a crest; the crest as query type 40.
    WORD RegisterAllianceCrest(CGObjPC* pPC, const BYTE* pCrest);       // 0x5C7710
    // sub_5C77D0 (manager in ebx, player in edi): the same checks, 0x4C4F while the alliance
    // has no crest; query type 41.
    WORD UnregisterAllianceCrest(CGObjPC* pPC);                         // 0x5C77D0

    // The shard manager's answers to the guild jobs (trs_sm_guildjob::OnSuccess). The requester
    // (+2C, a JID) gets the answer under the job's opcode with the byte 1; a requester who is no
    // longer online is asserted unless noted otherwise.
    // sub_5C8990 (job in eax, manager in ecx): by query type; 11, 13, 30, 38 .. 41, 44 and 50
    // have no answer, an unknown type asserts.
    void OnJobResult(trs_sm_guildjob* pJob);                            // 0x5C8990
    // sub_5C8BF0 (__stdcall manager, job; type 0): the creation fee is logged (61, "Gold: %I64d
    // ==> %I64d"), the new guild (+38, asserted) gets the player and goes with 0xB0F0 (its
    // WriteToMsg 0xFF), then CGObjPC::SendGuildInfo. Without the player only log 61 by +34.
    void OnGuildCreated(trs_sm_guildjob* pJob);                         // 0x5C8BF0
    // sub_5C8B00 (job in eax; type 1, the player left the guild): the guild leave penalty (timed
    // job category 2, job ID 1, 259200 seconds, Data1 1) when the player has a timed job
    // manager, then 0xB0F1. Nothing without the player.
    static void OnGuildLeft(trs_sm_guildjob* pJob);                     // 0x5C8B00
    // sub_5C8D40 (__fastcall manager, job; type 2): the guild (+24) of the joining player (+30):
    // log 68 with the guild name, the guild gets the player, 0x34B3, the guild data (slot 5,
    // 0xFF) through the stream 0xCD3A80 on the buffer 0xC66A14 as 0x3101, 0x34B4, the alliance
    // (0x3102), the hostile wars (0x3109) when there are any, then CGObjPC::SendGuildInfo.
    // Without the player only log 68 by +38; nothing without the guild.
    void OnGuildJoined(trs_sm_guildjob* pJob);                          // 0x5C8D40
    // sub_5C8B90 (job in eax; type 3): 0xB0F2 for +38 1 (the player left), else 0xB0F4.
    // Nothing without the player.
    static void OnMemberRemoved(trs_sm_guildjob* pJob);                 // 0x5C8B90
    // sub_5C8FD0 (__thiscall manager, job; type 9): the level-up fee of the new level (2 .. 5,
    // asserted and clamped) is taken (OffsetGold, reason 5), the player is saved (slot 157 0x80),
    // 0xB0FA, log 65 (guild name, guild ID, level). Asserts without the player or the guild.
    void OnGuildLevelUp(trs_sm_guildjob* pJob);                         // 0x5C8FD0
    // sub_5C91A0 (job in eax, manager pushed; type 10): 0xB0F9; asserts without the player or
    // the guild.
    void OnJobAckB0F9(trs_sm_guildjob* pJob);                           // 0x5C91A0
    // sub_5C9210 / sub_5C9270 / sub_5C9530 / sub_5C9590 / sub_5C95F0 (job in eax; types 16,
    // 17, 20, 21, 33): 0xB0FC / 0xB0FD / 0xB104 / 0xB105 / 0xB115.
    static void OnJobAckB0FC(trs_sm_guildjob* pJob);                    // 0x5C9210
    static void OnJobAckB0FD(trs_sm_guildjob* pJob);                    // 0x5C9270
    static void OnJobAckB104(trs_sm_guildjob* pJob);                    // 0x5C9530
    static void OnJobAckB105(trs_sm_guildjob* pJob);                    // 0x5C9590
    static void OnJobAckB115(trs_sm_guildjob* pJob);                    // 0x5C95F0
    // sub_5C92D0 (__thiscall manager, job; type 19): 0xB103, then log 85 "[Guild : %s]
    // GuildMaster : %s =====> %s" (guild, player, master record name) for the player and for the
    // master when he is online.
    void OnMasterTransferred(trs_sm_guildjob* pJob);                    // 0x5C92D0
    // sub_5C9650 (__thiscall manager, job; type 36): 0xB250 (+38 1, log 78) or 0xB251 (log 79),
    // then the log with the guild name and the player's guild ID when the guild is found.
    void OnRequestB250Done(trs_sm_guildjob* pJob);                      // 0x5C9650
    // sub_5C97C0 (__thiscall job; type 37): 0xB256 {1, guild ID, target CharID, nickname}, log
    // 80 "GuildNick Updated to [%s] by [%s]" for the target.
    static void OnNicknameUpdated(trs_sm_guildjob* pJob);               // 0x5C97C0
    // sub_5C98E0 (job in eax; type 42): the SP of +38 are taken (slot 93), the player is saved,
    // 0xB258 {1, SP}, log 73.
    static void OnSPDonated(trs_sm_guildjob* pJob);                     // 0x5C98E0
    // sub_5C99A0 (job in eax; type 43): the player (asserted the master of his guild) pays the
    // gold of +34 (reason 15), is saved, sub_4EA690, log 84 (+3C, the MercenaryAttr).
    static void OnMercenaryAttrPaid(trs_sm_guildjob* pJob);             // 0x5C99A0
    // sub_5C9A80 (job in ebx; type 46): the master gets 0xB0FF {1, guild ID, CharID, authority};
    // log 230 "Guild Member[DBID: %d] Authority Updated to [%d] by [%s]".
    static void OnSiegeAuthorityUpdated(trs_sm_guildjob* pJob);         // 0x5C9A80
};

C_ASSERT(FIELD_OFFSET(CGuildManager, m_hashGuildByName) == BS_LAYOUT(0x2C, 0x28));

// 0xCF6F68: the static object (dynamic initializer sub_5C5B90).
extern CGuildManager g_GuildManager;

// ---------------------------------------------------------------------------------------------
// Readers of the shard manager's guild messages (GuildManagerMsg.cpp)

// sub_5CF8E0 (timestamp in eax, packed time pointer in ecx; CWicket::vf09, sub_5CF7D0): the
// packed local time as a timestamp (fraction 0). Returns pTime.
TIMESTAMP_STRUCT* PackedDateTime_ToTimestamp(TIMESTAMP_STRUCT* pTime, const DWORD* pdwPacked);


// ---------------------------------------------------------------------------------------------
// The guild and its record

DWORD GuildMember_GetGuildID(CGuildMemberGS* pMember);

// ---------------------------------------------------------------------------------------------
// The members

// ---------------------------------------------------------------------------------------------
// The guild manager

// The failure answers of sub_5CC8D0 (job in eax / edi, error pushed / in ebx):
//   sub_5CCB20 WaitResponse_SendError<0xB0F1>, sub_5CCAF0 WaitResponse_SendErrorByParam2<0xB0F2,
//   0xB0F4>, sub_5CCD30 <0xB0FC>, sub_5CCD60 <0xB0FD>, sub_5CCD90 <0xB103>, sub_5CCDC0 <0xB104>,
//   sub_5CCDF0 <0xB113>, sub_5CCE20 <0xB115>, sub_5CCC70 <0xB0FA>, sub_5CCCA0 <0xB0F9>,
//   sub_5CCCD0 <0xB0FB>, sub_5CCD00 <0xB110> (Transaction.h);
//   sub_5CCFB0 / sub_5CD260 / sub_5CD2D0 / sub_5CD340: WaitResponse_SendFailure<0xB256 / 0xB258 /
//   0xB259 / 0xB0FF>.
template <WORD wOpcode>
void WaitResponse_SendFailure(trs_wait_response* pJob, WORD wError);

