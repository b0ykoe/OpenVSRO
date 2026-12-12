#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <utility>
#include <vector>
#include "SR_GameServer/GObj.h"

class CGObjPC;

class CMsg;

class CGuildCommon;

struct GuildMember;

class CSiegeFortressMgr;

class CVoteManager;

struct GUILD_WAR_REQUEST;

// GObjPC_Guild.cpp (part 42): the guild and union requests of a player. The handlers are
// __thiscall on the player with the request pushed (the player's message table); each answers
// its refusals with the opcode in its name (or in the comment).

// The (DWORD, DWORD) list of the request 0x7104 (sub_51C480 makes it with the count).
typedef std::vector<std::pair<DWORD, DWORD> > GuildValuePairVector;

class CGuildManager;

// ---------------------------------------------------------------------------------------------
// Provided by GS69 (CGuildManager 0xD6A994; the callers assert the manager, it is not passed).
// Each is the only callee of its request handler.

// sub_5C5F90 / sub_5C84B0 / sub_5C60B0: CGuildManager::CreateGuild / Invite / RemoveMember
// (Guild.h).

// sub_5C6870: CGuildManager::RequestDisband (Guild.h).

// sub_5C63D0 / sub_5C6AC0: CGuildManager::RequestLevelUp / RequestMasterElection (Guild.h);
// sub_5C72A0 (0xB114): Guild.cpp.

// sub_5C7440 / sub_5C74D0 / sub_5C7330: CGuildManager::RequestB250 / RequestB251 /
// RequestB113 (Guild.h).

// sub_5C6480 / sub_5C67A0: CGuildManager::RequestNotice / RequestKickAllianceGuild (Guild.h).

// sub_5C6900: CGuildManager::RequestB103 (Guild.h).

// sub_5C69F0: CGuildManager::RequestPermissions (Guild.h).

// sub_5C7560 (0xB256): CGuildManager::RequestB256 (Guild.h).

// sub_5C7880: CGuildManager::RequestB258 (Guild.h).

// sub_5C7900: CGuildManager::RequestB259 (Guild.h).

// sub_5C7BB0: CGuildManager::RequestB0FF (Guild.h).

// sub_5C6B60: CGuildManager::RequestWar (Guild.h).

// Provided by GS71 (the guild of the game server, CGuildCommon)

// sub_5D1560: CGuildCommon::WriteGPHistoryList (GuildCommon.h, defined in Guild.cpp).

// Provided by GS74 / GS86

// sub_5E7EA0: CVoteManager::Vote (Vote.h).
// sub_635470 (manager in eax, guild ID in ebx): the guild may change its members while a siege
// runs.
// CSiegeFortressMgr::Sub635470 (SiegeFortress.h).

namespace Skill
{

// ---------------------------------------------------------------------------------------------
// Provided by GS65: Skill::sAbnormalStatus (vftable slot 0 0x5AA1C0, the release to its pool;
// 0x60 bytes), the description of one abnormal state, and the mask table 0xC63EC8 (one bit per
// status index: indexes 6, 7 and 14 are 0x40, 0x80 and 0x4000 in sub_4A4390).


struct sAbnormalStatus
{
    sAbnormalStatus()
        : byInUse(0), w54(0)
    {
    }
    // sub_50FDA0 (target in eax, source in ecx): the copy leaves by07, by19, w26, w32 and w56
    // out.
    sAbnormalStatus(const sAbnormalStatus& other)
        : byInUse(other.byInUse), byIndex(other.byIndex), byKind(other.byKind),
          dwMask(other.dwMask), dwDuration(other.dwDuration), dwInterval(other.dwInterval),
          dw14(other.dw14), byLevel(other.byLevel), wLevel2(other.wLevel2), dw1C(other.dw1C),
          f20(other.f20), w24(other.w24), dw28(other.dw28), dw2C(other.dw2C), w30(other.w30),
          dw34(other.dw34), dw38(other.dw38), dw3C(other.dw3C), dw40(other.dw40),
          dw44(other.dw44), dw48(other.dw48), dwCasterID(other.dwCasterID), dw50(other.dw50),
          w54(other.w54), dw58(other.dw58), dwPvPValue(other.dwPvPValue)
    {
    }
    // Skill::sAbnormalStatus::vf00 (0x5AA1C0): back to the pool (+4 cleared), or logged.
    virtual void Release();                                                         // 0
    // sub_5AA190 / sub_5AA1A0 (pointer in esi; sTargetHitResult.cpp): the pool getter (in-use
    // byte set) and release (the pointer NULL).
    static sAbnormalStatus* New();
    static void Delete(sAbnormalStatus** ppStatus);

    BYTE            byInUse;        // +04
    BYTE            byIndex;        // +05 the status index (0 .. 31)
    BYTE            byKind;         // +06 1: mask & 0x3F, 2: mask & 0x17FEFC0, else 0
    BYTE            by07;           // +07
    DWORD           dwMask;         // +08 g_adwAbnormalStatusMask[byIndex]
    DWORD           dwDuration;     // +0C ms
    DWORD           dwInterval;     // +10 ms between two ticks (status 11)
    DWORD           dw14;           // +14
    BYTE            byLevel;        // +18
    BYTE            by19;           // +19
    WORD            wLevel2;        // +1A compared before the level when it is set
    DWORD           dw1C;           // +1C
    float           f20;            // +20
    WORD            w24;            // +24
    WORD            w26;            // +26
    DWORD           dw28;           // +28
    DWORD           dw2C;           // +2C
    WORD            w30;            // +30
    WORD            w32;            // +32
    DWORD           dw34;           // +34
    DWORD           dw38;           // +38
    DWORD           dw3C;           // +3C
    DWORD           dw40;           // +40
    DWORD           dw44;           // +44
    DWORD           dw48;           // +48
    DWORD           dwCasterID;     // +4C the game ID of the character that caused it
    DWORD           dw50;           // +50
    WORD            w54;            // +54
    WORD            w56;            // +56
    DWORD           dw58;           // +58
    DWORD           dwPvPValue;     // +5C
    void SetIndex(BYTE byIndex);  // 0x5AA450
};

C_ASSERT(FIELD_OFFSET(sAbnormalStatus, byIndex) == 0x05);

C_ASSERT(FIELD_OFFSET(sAbnormalStatus, dwCasterID) == 0x4C);

C_ASSERT(sizeof(sAbnormalStatus) == 0x60);

}  // namespace Skill

// ---------------------------------------------------------------------------------------------
// One status slot of a character (vftable 0xAEBE1C, slot 0 inherited): the state, its timers.

struct sGCharAbnormalStatus : public Skill::sAbnormalStatus
{
    sGCharAbnormalStatus() {}
    // sGCharAbnormalStatus::ctor (0x50FD60, source in edi, target in esi): the base copy, then
    // the fields (by63 and the padding stay out).
    sGCharAbnormalStatus(const sGCharAbnormalStatus& other)
        : Skill::sAbnormalStatus(other), byActive(other.byActive), byCured(other.byCured),
          byRefreshed(other.byRefreshed), dwStartTick(other.dwStartTick),
          dwLastTick(other.dwLastTick), byCasterLost(other.byCasterLost)
    {
    }

    BYTE            byActive;       // +60
    BYTE            byCured;        // +61 ended by a cure (1) instead of by time (0)
    BYTE            byRefreshed;    // +62 replaced by a stronger one while active
    BYTE            by63;           // +63
    DWORD           dwStartTick;    // +64
    DWORD           dwLastTick;     // +68
    BYTE            byCasterLost;   // +6C the caster died or left (no kill credit)
    BYTE            pad6D[3];       // +6D
};

C_ASSERT(FIELD_OFFSET(sGCharAbnormalStatus, byActive) == 0x60);

C_ASSERT(FIELD_OFFSET(sGCharAbnormalStatus, byCasterLost) == 0x6C);

C_ASSERT(sizeof(sGCharAbnormalStatus) == 0x70);

class CGObjPC;

class CMsg;

// GObjPC_CallUser.cpp (part 43): the party call requests of a player (0xB518 .. 0xB51D): the
// party master calls the party (0x7D1B through the shard manager) or one member (the call user
// manager CCallUserMgr 0xD6A98C), and a called player returns to his saved place. The NPCs
// offer the interactions 38, 39 and 41. The relay of the request 0xB51A to the shard manager
// (sub_51BF10) is CGObjPC::RelayRequestB51A (GObjPC_Shard.cpp).

// ---------------------------------------------------------------------------------------------
// Provided by GS67

// GetMemberByJID (0x5BC5B0): CParty::GetMemberByJID (Party.h, chunk 50).

// sub_5B9F70: CGObjPC::RequestUserRecall (GObjPC.h, Party.cpp).

class CGObjPC;

class CMsg;

class CGObjPC;

class CMsg;

// GObjPC_Messenger.cpp (part 42): the messenger requests of a player (__thiscall on the player,
// request pushed; the player's message table).

// ---------------------------------------------------------------------------------------------
// Provided by GS72 (the messenger manager 0xD6A998; the callers assert it, it is not passed).
// Each is the only callee of its request handler.

// sub_5D7620 (player in ecx, name in ebx): CMessenger::RequestAddFriend (Messenger.h).
// sub_5D77D0 / sub_5D7890 / sub_5D7900: CMessengerMgr::RequestRemoveFriend / RequestSendMemo /
// SendGuildMail (MessengerMgr.h).

// sub_5D79C0 / sub_5D7A90: CMessengerMgr::ReadMemo / DeleteMemo (MessengerMgr.h).



class CGObjPC;

class CMsg;

// GObjPC_OpenMarket.cpp (part 43): the open market search of a player (state byte 6 of the
// state block is 9 while it runs). CGObjPC::EndOpenMarketSearch (sub_51B5D0) is declared in
// GObjPCProvidedA.h.

// GObjPC_Requests.cpp: NPC and COS requests of a player (part 41). The request handlers are
// reached through the player's message table (g_apfnPCMsgHandler, GObjPC_Msg.cpp).

class CGObjPC;

struct CharData;

class CMsg;

// ---------------------------------------------------------------------------------------------
// GObjPC_Select.cpp (part 41)

// sub_52B040 (__fastcall object, player; GS45, GObjPC_Select.cpp): the select of an object by
// the siege world controller (slot 13 through sub_52DA40).
class CGObjChar;

// ---------------------------------------------------------------------------------------------
// GObjPC_Quest.cpp (part 41)

class CInstanceQuest;

#pragma pack(push, 1)
// The head of a quest entry as sub_50CDE0 reads it (the owner parts own the rest): the record
// and the two quest data values.
struct PC_QUEST_DATA_HEAD
{
    BYTE            ab00[3 * sizeof(void*) + 1]; // +00
    CInstanceQuest* pRecord;        // +0D
    __int64         nQuestData1;    // +11
    __int64         nQuestData2;    // +19
    // sub_50CDE0 (sub_516870, sub_56FDF0, sub_571600): QuestData1 / QuestData2 into
    // the _CHARQUEST record (dirty group 2; asserted when the table may not be updated).
    void StoreQuestData();
};
#pragma pack(pop)

C_ASSERT(sizeof(PC_QUEST_DATA_HEAD) == 0x21);

// ---------------------------------------------------------------------------------------------
// GObjPC_NPCTalk.cpp (part 41); CGObjPC::TerminateMenuReq (sub_5107C0) is declared in
// GObjPC_Calls.h.

class CGObjChar;

// ---------------------------------------------------------------------------------------------
// GObjPC_StatPoints.cpp (part 41); CGObjPC::InvestStatPoints (sub_511470) is in GObjPC_Exp.h.

// ---------------------------------------------------------------------------------------------
// GObjPC_UseItem.cpp (part 41)

// ---------------------------------------------------------------------------------------------
// GObjPC_Requests.cpp (part 41): the service, item mall, buy back, chest and COS requests.

// ---------------------------------------------------------------------------------------------
// GObjPC_Trijob.cpp (part 42): the job requests at the job NPCs.

// ---------------------------------------------------------------------------------------------
// GObjPC_NPCService.cpp (part 42)

// ---------------------------------------------------------------------------------------------
// Part 42: GObjPC_NPCTalk.cpp / GObjPC_Quest.cpp

class CGObjPC_QuestManager;

// ---------------------------------------------------------------------------------------------
// Part 43: GObjPC_Requests.cpp / GObjPC_Messenger.cpp (CGObjPC::OnClientConfigRequest is in
// GObjPC_Calls.h, the auto invest request in GObjPC_Exp.h)

// GObjPC_Trijob.cpp (part 43; CGObjPC::SendTrijobState is declared in GObjNPCNPC.h)

// GObjPC_Quest.cpp (part 43)

class CGObjChar;

class CGObjPC;

class CMsg;

class CSiegeFortressMgr;

// GObjPC_Siege.cpp (part 43): the fortress war requests of a player. The NPC request 0x705E
// (answer 0xB05E) picks one of the jobs of the siege fortress manager (g_pSiegeFortressMgr
// 0xD6A9EC) by its kind byte; the teleport request 0xB05D moves the player to a structure of a
// fortress.

// ---------------------------------------------------------------------------------------------
// Provided by GS85 / GS86 (CSiegeFortressMgr)

// The jobs of the NPC request (the kind in the comment). They are called with the manager
// pushed, the request in eax / ecx / edx, the player in ebx / edi / pushed and the NPC in ecx /
// pushed as each needs them; the rewrite passes all four (pNPC: the NPC of the request; the GM
// command passes NULL, or the player for sub_634E30).
// SIEGE_NPC_JOB (the member function pointer of a job): SiegeFortress.h.
// CSiegeFortressMgr::Sub62F4E0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62F640 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62F7C0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632020 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632100 (SiegeFortress.h).
// CSiegeFortressMgr::Sub6322A0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub633610 (SiegeFortress.h).
// CSiegeFortressMgr::Sub633910 (SiegeFortress.h).
// CSiegeFortressMgr::Sub633C40 (SiegeFortress.h).
// CSiegeFortressMgr::Sub6341B0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub634350 (SiegeFortress.h).
// CSiegeFortressMgr::Sub634950 (SiegeFortress.h).
// CSiegeFortressMgr::Sub6324A0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632660 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632E50 (SiegeFortress.h).
// CSiegeFortressMgr::Sub633170 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632580 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632A50 (SiegeFortress.h).
// CSiegeFortressMgr::Sub632FE0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub6333C0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub634C90 (SiegeFortress.h).
// CSiegeFortressMgr::Sub634850 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62F940 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62FA80 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62FD50 (SiegeFortress.h).
// CSiegeFortressMgr::Sub62FE70 (SiegeFortress.h).
// CSiegeFortressMgr::Sub6301A0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub630450 (SiegeFortress.h).
// CSiegeFortressMgr::Sub630760 (SiegeFortress.h).
// CSiegeFortressMgr::Sub630AC0 (SiegeFortress.h).
// The GM command's kind 21 (the player pushed where the NPC job takes the NPC).
// CSiegeFortressMgr::Sub634E30 (SiegeFortress.h).
// The kinds 22 / 23 (no NPC; the game ID of the request pushed).
// CSiegeFortressMgr::Sub633EC0 (SiegeFortress.h).
// CSiegeFortressMgr::Sub634020 (SiegeFortress.h).
// sub_635370 (ID in eax, result in ebx, player in edi, manager pushed): the player may go to
// the fortress of the ID; FALSE with the error in *pwResult.
// CSiegeFortressMgr::Sub635370 (SiegeFortress.h).
// sub_6353A0 (ID in eax, manager pushed; SiegeFortress.cpp): the WORD +0x10 of the fortress of
// the ID, 0 without one (ax; the upper half of eax is that of the fortress pointer).
// CSiegeFortressMgr::Sub6353A0 (SiegeFortress.h).

class CGObjPC;

class CMsg;

class CGCharSkillBlock;

// GObjPC_SkillReq.cpp (part 42): the skill block requests of a player (__thiscall on the player,
// request pushed; the player's message table).

// ---------------------------------------------------------------------------------------------
// Provided by GS62 / GS63 (CGCharSkillBlock)

// sub_59C4E0 (1 when the request is taken) is CGCharSkillBlock::RaiseMastery.
// sub_59F8B0 / sub_59FD60 (0x7800 when the job is posted): CGCharSkillBlock::WithdrawSkill /
// WithdrawMastery (GCharSkillBlock.h); the restore kind is their flags.

class CGObjPC;

class CMsg;

// GObjPC_Trade.cpp (part 42): the trade requests of a player (__thiscall on the player, request
// pushed; the player's message table).

class CGObjPC;

class CMsg;

class CTrainingCampCommon;

class CTrainingCampManager;

struct TrainingCampMember;

// GObjPC_TrainingCampReq.cpp (part 43): the training camp (academy) requests of a player
// (0xB470 .. 0xB47E). They are checked here (GObjPC_TrainingCamp.cpp has the checks of
// sub_4E4680 ..) and carried out by the camp manager (g_pTrainingCampManager 0xD6A99C, asserted
// by the callers). The handlers are __thiscall on the player with the request pushed (the
// player's message table); each answers a refusal with CGObjPC::SendError and the opcode in its
// comment.

// ---------------------------------------------------------------------------------------------
// The camp manager jobs (chunk 70: CTrainingCampManager::RequestCreate 0x5DEDC0, RequestB471
// 0x5DF140, RequestRemoveMember 0x5DEEB0, RequestGraduate 0x5DEF20, RequestNotice 0x5DF070;
// TrainingCamp.h; the manager is asserted by the callers, it is not passed except to sub_5DF010)

// sub_5DF8B0: CTrainingCampManager::Invite (TrainingCamp.h).

// sub_5DF010: CTrainingCampManager::SendRecruitBoard (TrainingCamp.h).
// sub_5DF240 / sub_5DF260 (the requests 0xB47D / 0xB47E): CTrainingCampManager::
// AnswerApplication / Apply (TrainingCamp.h).

// sub_5DD3F0 / sub_5DD490 (a jump to sub_5DD3F0): TrainingCampMember::IsPastFirstDay
// (TrainingCampCommon.h), the member may be kicked / may leave.

