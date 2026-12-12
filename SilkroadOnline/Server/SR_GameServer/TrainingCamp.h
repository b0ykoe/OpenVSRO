#pragma once

#include <winsock2.h>
#include <windows.h>

#include <map>
#include <string>

#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Transaction.h"
#include <vector>
#include "BSLib/SingletonT.h"

// TrainingCamp.h: the leaf functions of the game server's training camp (CTrainingCampCommon
// and its members, shared with SR_ShardManager), the game server's camp (CTrainingCamp) and the
// camp manager (CTrainingCampManager, GetSingleton_CTrainingCampManager). The camp of a player
// is CGObjPC +0x1CCC.
//
// The game server's copies of the shared code: TrainingCampMemberBuffData::ctor (0x5E3300),
// TrainingCampMember::ctor (0x5E3320), PoolObject_Alloc<TrainingCampMemberBuffData> (0x5E3400,
// inlined in SR_ShardManager's TrainingCampMember::Init), CTrainingCampCommon::CountMentors /
// CountTrainees (0x5E43E0 / 0x5E4460).

class CGObjPC;

class CTrainingCampManager;

class AQ_TrainingCampQuery;

// The failure answers of sub_5E0FA0 (job in eax / edi, error pushed / in ebx), Transaction.h:
//   sub_5E1110 WaitResponse_SendError<0xB471>, sub_5E10B0 WaitResponse_SendErrorByParam2<0xB474,
//   0xB473>, sub_5E10E0 <0xB475, 0xB476>, sub_5E12A0 <0xB477>, sub_5E12D0 <0xB47A>, sub_5E1300
//   <0xB47B>, sub_5E1330 <0xB47C>, sub_5E1360 <0xB47D>.

// The codes of the training camp honor buff skills by honor rank (0xC67418, 5 strings of 0x1C;
// dynamic initializer sub_ACC430, destroyed at exit by the vector destructor iterator it
// registers). The honor buff code (sub_5DD9B0, "[EngageHonorBuffSkill]") walks it from the last
// entry down. The last entry is empty.
const int TRAINING_CAMP_HONOR_BUFF_COUNT = 5;

extern std::string g_astrTrainingCampHonorBuffSkill[TRAINING_CAMP_HONOR_BUFF_COUNT];

// ---------------------------------------------------------------------------------------------
// CTrainingCamp (vftable 0xAFF298, 6 slots, 0x18 bytes; no data of its own): the game server's
// camp. Slots 4 / 5 (0x5DD1B0 / 0x5DD010) and BroadcastToLocalMember: chunk 80; the destructor
// (vf00 0x5DCD70, body sub_5DCD90) is the implicit one.

class CTrainingCamp : public CTrainingCampCommon
{
public:
    virtual void WriteToMsg(CMsg* pMsg, BYTE byMask);                      // 4
    virtual void WriteMembersToMsg(CMsg* pMsg);                            // 5

    // CTrainingCamp::BroadcastToLocalMember (0x5DE1E0): the packet to every online member
    // except the CharID (0: nobody), then the packet is freed.
    BOOL BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptCharID);
    // sub_5DD1C0 (__fastcall camp, packet; the ranking answer of AQ_TrainingCampQuery kind 0):
    // the rank (DWORD), the BYTE, the leader's name, his CharCurLevel and CharMaxLevel, the
    // camp's GraduateCount and the name of the leader's guild (empty without one). Names above
    // 12 characters and a camp without a record are asserted.
    void WriteRankingEntry(CMsg* pMsg, DWORD dwRank, BYTE byValue);
    // sub_5DCDE0 (camp in eax, player in esi; CGObjPC::vf391): the member of the player's CharID
    // gets the player (+0x38) and the player the camp (+0x1CCC); the member keeps the player's
    // world / layer (+08), region and truncated position (+0C .. +12). Nothing for no player or
    // no member.
    void AttachPC(CGObjPC* pPC);
    // sub_5DCE80 (player in eax, camp pushed; CGObjPC::NotifyRelations, sub_5DFE10, sub_5E0A30):
    // the member of the player's CharID keeps the player's world / layer, region and truncated
    // position, the camp members get it (BroadcastMemberPosition) and the shard manager gets
    // 0x7C81 {13, camp ID, CharID, world / layer, region, x, y, z}. Nothing without the player
    // or its member.
    void OnMemberMoved(CGObjPC* pPC);
    // sub_5DE340 (__stdcall camp, member; sub_5DCE80, sub_5DD4A0): 0x3C80 {13, CharID, the
    // online player's name (his character name in job state 4, else his nick name; "" when
    // offline), world / layer, region, x, y, z} to the online members except the member itself.
    // Asserts for no member.
    void BroadcastMemberPosition(TrainingCampMember* pMember);
    // sub_5DD4A0 (packet in eax, camp in ebx; sub_5E08C0): CharID, then the member's world /
    // layer, region and WORD x / y / z (forward only), BroadcastMemberPosition. Nothing for an
    // unknown member.
    void OnMemberPosition(CMsg* pMsg);
    // sub_5DDAF0 (camp in eax; sub_5E04F0): 0x3C80 {1} to the local members; every member is
    // logged (102: CharID, leader flag) and its online player loses the camp pointer (a leader
    // also the honor buffs, CancelHonorBuffs).
    void NotifyDisbanded();
    // sub_5DE820 (camp in ecx, CharID in edi; CGObjPC::vf391): the buff records of a member that
    // is not a mentor are loaded again (asserted) and taken by the member (LoadBuffs). 1, or 0
    // for an unknown CharID.
    int ReloadMemberBuffs(DWORD dwCharID);

    // sub_5DD9B0 (camp in eax, player pushed; sub_5DD8B0): the honor buff skills of the camp's
    // rank, from the last (empty) entry of g_astrTrainingCampHonorBuffSkill down to the rank's
    // own (rank 0 or 1: all of them), each used on the player ("EngageBuffSkill Failed (%s)";
    // "[EngageHonorBuffSkill] pOfferingSkill is NULL!! (%s)" for a named skill that is not
    // found). "m_pTrainingCampData is NULL!!" without a record (al: the log result). al: the rank
    // when the loop stops at it, else the low byte of the table address (0x18).
    BYTE EngageHonorBuffs(CGObjPC* pPC);
    // sub_5DD8B0 (camp in edi; was TrainingCamp_5DD8B0; chunk 107): the online leader loses the
    // honor buffs (CancelHonorBuffs) and gets those of the camp's rank (EngageHonorBuffs);
    // nothing without a record, a leader record, its member or its player.
    void RefreshLeaderHonorBuffs();
    // sub_5DD830 (camp in eax, rank pushed; chunk 107): a new honor rank into the record (dirty
    // group 2), RefreshLeaderHonorBuffs, 0x3C80 {12, rank} to the local members.
    void SetHonorRank(BYTE byRank);
    // sub_5DE080 (record in ebx; camp, buffs pushed; sub_5E0790, sub_5E0A30): slot 3 (AddMember,
    // status 1, no player), then 0x3C80 {2, the member, the player's name (GetCharName when its
    // job state is 4, else GetNickName; empty when offline)} to the local members except the new
    // one.
    void AddMemberAndNotify(CInstanceTrainingCampMember* pRecord, CDBRecordList* pBuffs);
    // sub_5DE2D0 (text in eax, name in ecx; camp, type pushed; sub_5E03C0): 0x3026 {type, name,
    // text} to the local members; the broadcast's result.
    BOOL SendChatToLocal(const std::string& strText, const std::string& strName, BYTE byType);
    // sub_5DD660 (__thiscall packet, camp pushed; sub_5E0900): comment title and comment from the
    // packet into the record, 0x3C80 {7, title, comment} to the local members.
    void OnCommentChanged(CMsg* pMsg);
    // sub_5DD4F0 (packet in eax, camp pushed; sub_5E0C40): CharID, kind (forward only); 0x3C80
    // {5, CharID, kind, value} to the local members: kind 1 the member's status (BYTE), 2 the
    // record's CharMaxLevel, 3 HonorPoint (DWORD), 6 CharCurLevel, 7 RefObjID (DWORD). Nothing
    // for an unknown member. Another kind asserts and releases the packet.
    void OnMemberValueChanged(CMsg* pMsg);
    // sub_5DE510 (__thiscall camp; CharID, name by value; sub_5E0C80): the member record's
    // CharName (no dirty group; the dirty bits are cleared), then 0x3C80 {5, CharID, 5, name} to
    // the local members. An unknown member asserts.
    void SetMemberName(DWORD dwCharID, std::string strName);
    // sub_5DDBE0 (__stdcall camp, CharID, reason; CTrainingCampManager::OnMemberDeletedMsg):
    // nothing for an unknown member. The online player loses the camp (+0x1CCC), 0x3C80 {3,
    // CharID, reason} goes to the local members, the leader's exp buff from the member ends
    // (UpdateExpBuff kind 9; "CTrainingCamp::MemberDeleted Mentor's ExpBuff Deactivate
    // Failed!!" when it fails), an online player with reason 1 gets a timed job (category 2,
    // ID 9 for a trainee, else 10), then the member goes back to its pool and leaves the map.
    void OnMemberDeleted(DWORD dwCharID, BYTE byReason);
    // sub_5DDD50 (__stdcall camp, CharID, flag; CTrainingCampManager::OnMemberGraduatedMsg):
    // nothing for an unknown member. 0x3C80 {4, CharID, flag} to the local members, the
    // leader's exp buff from the member ends (kind 8, logged as above). A trainee raises the
    // camp's GraduateCount; one that joined at level 30 or below gives the leader his
    // graduate honor and every mentor a tenth (float 0.1, truncated) after he left: each
    // HonorPoint change goes out as 0x3C80 {5, CharID, 3, HonorPoint}. The member's online
    // player loses the camp, the member goes back to its pool and leaves the map.
    void OnMemberGraduated(DWORD dwCharID, BYTE byFlag);

public:
    // Former free functions (R4b, CTrainingCamp placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CTrainingCamp. DBLoadMember / DBLoadMemberBuffs / DBLoadCamp are static members
    // of CTrainingCampCommon (ServerCommon\TrainingCampCommon.h).
    // sub_5DD8F0 (__stdcall player; sub_5DD8B0, sub_5DDAF0): every honor buff skill of
    // g_astrTrainingCampHonorBuffSkill ends on the player (CGCharSkillBlock::EndBuff);
    // "[CancelHonorBuffSkill] pOfferingSkill is NULL!! (%s)" for a named skill that is not found.
    static void CancelHonorBuffs(CGObjPC* pPC);             // 0x5DD8F0
    // sub_5DE6C0 (__stdcall camp, CharID, kind, value; CGObjPC's level / honor / model changes,
    // was TrainingCamp_OnMemberChanged): 0x7C81 {5, the camp ID, CharID, the kind BYTE, the
    // value} to the shard manager (kinds 2 / 6 the level, 3 the honor points, 7 the RefObjID of
    // a new model).
    static void SendMemberChanged(CTrainingCampCommon* pCamp, DWORD dwCharID, int nKind,
                                  DWORD dwValue);
    // sub_5DE760 (text in eax, sender name in ecx, camp pushed; CGObjChar::vf382): the training camp
    // chat to the shard manager: 0x7C81 {6, the camp ID, 16, the name, the text}.
    // 0x5DE760
    static void SendChat(const std::string& strText, const std::string& strName,
                         CTrainingCampCommon* pCamp);
    // sub_5E42C0 (name in ebx, camp pushed): the member of the name, NULL without one
    // (TrainingCamp.cpp).
    // sub_5E42C0 (name in ebx, camp pushed): the member whose name equals the name (case
    // insensitive, CompareStringA), NULL for a name shorter than two characters or no such member.
    // 0x5E42C0
    static TrainingCampMember* FindMemberByName(CTrainingCampCommon* pCamp, const char* pszName);
};

// The data of a recruit board request (0x2C bytes; sub_5DF260).
struct TrainingCampBoardRequest
{
    // sub_5E2F20 (__stdcall)
    TrainingCampBoardRequest()
    {
        m_dw00 = 0;
        m_dw04 = 0;
        m_by08 = 0;
        m_by09 = 0;
        m_dw0C = 0;
        m_strText.clear();
    }

    DWORD           m_dw00;         // +00
    DWORD           m_dw04;         // +04
    BYTE            m_by08;         // +08
    BYTE            m_by09;         // +09
    DWORD           m_dw0C;         // +0C
    std::string     m_strText;      // +10

    // sMentorJobData_Write (0x5E2C80): the same body as SR_ShardManager's
    // TrainingCampApplyReq::Write (0x427AE0): the values, then the text.
    void Write(CMsg* pMsg) const;
};

C_ASSERT(sizeof(TrainingCampBoardRequest) == 0x2C);

// ---------------------------------------------------------------------------------------------
// CTrainingCampManager (vftable 0xAFF2B4, 5 slots; the object of
// GetSingleton_CTrainingCampManager 0xD6A99C). Slots 1 .. 4: chunk 80 (TrainingCamp.cpp); the
// transaction answers (Transaction.h, GObjPC_TrainingCampReq.h) are still free functions of
// later chunks.

typedef std::map<DWORD, CTrainingCampCommon*> TrainingCampCharMap;

class CTrainingCampManager : public CTrainingCampMgrCommon,
                             public CSingletonT<CTrainingCampManager>
{
public:
    // Inlined in sub_5DE900 (chunk 107): the base, the singleton step (g_pTrainingCampManager),
    // the vftable, the maps +0x14 / +0x20 and m_pBoardMsg NULL.
    CTrainingCampManager();
    virtual ~CTrainingCampManager();                                        // 0 (0x5DE9B0)
    virtual BOOL Load();                                                    // 1 (0x5DEAA0)
    virtual void Clear();                                                   // 2 (0x5DEC40)
    virtual BOOL Reload();                                                  // 3 (0x5DEBD0)
    virtual CTrainingCampCommon* AddCamp(CInstanceTrainingCamp* pCamp);     // 4 (0x5DECC0)

    // sub_4DDDE0 (__thiscall; CQue_CGObjNPCNPC::vf01, sub_4E4A10, sub_5DFCC0 ..; the lower_bound
    // helper checks the key: a find): the camp of the ID in the map +0x14, NULL for 0 or an
    // unknown ID.
    CTrainingCamp* FindCampByID(DWORD dwCampID)
    {
        if (!dwCampID)
            return NULL;
        std::map<DWORD, void*>::iterator it = m_mapCampByID.find(dwCampID);
        if (it == m_mapCampByID.end())
            return NULL;
        return (CTrainingCamp*)it->second;
    }
    // sub_5DCB70 (manager in eax, CharID pushed; sub_5E1860): the camp of the character, NULL
    // without one (CTrainingCampManager::FindCampByChar 0x455f70 of SR_ShardManager).
    CTrainingCampCommon* FindCampByChar(DWORD dwCharID);
    // sub_5DCAF0 (CharID in eax, camp in ecx, manager pushed; sub_5E0790): the character's
    // camp into the map +0x20 (nothing when the CharID is there).
    void AddCampByChar(DWORD dwCharID, CTrainingCampCommon* pCamp);
    // sub_5DF010 (player in edi, manager pushed; the 0xB478 request at an NPC): 0xB478 {1, the
    // payload of the packet +0x2C}; returns 1.
    WORD SendRecruitBoard(CGObjPC* pPC);

    // sub_5E0E80 (also through the thunk sub_5E0F90; CTrainingCampManager::vf01): an
    // AQ_TrainingCampQuery of kind 0 (the honor ranks) on the first overlap task; FALSE
    // ("Failed TO Post AQ_TrainingCamp!", the job back to its pool) when it cannot be posted.
    static BOOL PostHonorRankQuery();

    // The camp jobs and questions of the players (the callers assert the manager singleton;
    // the functions get no manager).
    // sub_5DEDC0 (player in ecx; the 0xB470 request): the char log 103 "CharName: %s (CurGold:
    // %I64d)" (an overlong text asserts: 2), then SendJobReq 0; 1, or 2 when the job did not
    // start.
    static WORD RequestCreate(CGObjPC* pPC);                                // 0x5DEDC0
    // sub_5DEEB0 (player in eax, member in ebx, kind pushed: 1 leave, 2 kick): 2 without a
    // player, 0x680B without a camp, 3 when the member's CharID is not in the camp; else
    // SendJobReq 3 (the member, its CharID, the kind, the found member is a trainee): 1 or 2.
    static WORD RequestRemoveMember(CGObjPC* pPC, TrainingCampMember* pMember,
                                    BYTE byKind);                           // 0x5DEEB0
    // sub_5DEF20 (player in ebx; member, kind, value pushed): the graduation, kind 1 own (char
    // log 111) with the rating, kind 0 by the leader with 1 (char log 112 for both sides);
    // another kind asserts. 2 without a player, 0x680B without a camp; SendJobReq 4: 1 or 2.
    static WORD RequestGraduate(CGObjPC* pPC, TrainingCampMember* pMember, BYTE byKind,
                                int nValue);                                // 0x5DEF20
    // sub_5DF070 (player in eax, text in ebx, title pushed; the 0xB477 request): 2 without a
    // player, 0x6807 not alive, 0x680B without a camp, 0x6816 not its leader, 0x6817 for a
    // title not 1 .. 0x80 or a text not 1 .. 0x800 characters; SendJobReq 7 (title, text): 1, or
    // 2 when the job did not start.
    static WORD RequestNotice(CGObjPC* pPC, std::string* pText, std::string* pTitle); // 0x5DF070
    // sub_5DF140 (player in eax; the 0xB471 request): 2 without a player, 0x680B without a camp,
    // 0x6816 not its leader; SendJobReq 1 with the camp ID: 1 or 2.
    static WORD RequestB471(CGObjPC* pPC);                               // 0x5DF140
    // sub_5DF1B0 (player in eax, packet pushed; no caller in the binary): CheckCampLeaderAction,
    // then SendBoardJob 16 (new entry). 1, 2 when the job did not start, or the check's error.
    static WORD RegisterBoardEntry(CGObjPC* pPC, CMsg* pMsg);               // 0x5DF1B0
    // sub_5DF260 (request in ebx, player in edi; the 0xB47E request): CheckCampApply, then the
    // application (board entry ID from the packet, the player's level, max level, name,
    // RefObjID and JID) goes to the shard manager: 1, 2 when it was not sent, or the error of
    // the check.
    static WORD Apply(CGObjPC* pPC, CMsg* pMsg);                            // 0x5DF260
    // sub_5DF3F0 (player in eax, application pushed): 0x7C00 {JID, 0x747E, the application} to
    // the shard manager (the job manager singleton is only asserted). al: 1.
    static BYTE SendApplication(CGObjPC* pPC, const TrainingCampBoardRequest* pReq); // 0x5DF3F0
    // sub_5DF430 (packet in ecx, player in ebx, query type pushed): a trs_sm_trainingcampjob of
    // the recruitment board (16 new entry, 17 changed entry, 18 removed entry, 19 the answer to
    // an application) from the packet, started in the overlapped job manager. 1 when started;
    // else the job's OnFailure(2), it is deleted, 0.
    static int SendBoardJob(CMsg* pMsg, CGObjPC* pPC, BYTE byQueryType);   // 0x5DF430
    // sub_5DF1E0 / sub_5DF210 (player in eax, packet pushed; no caller in the binary): the camp
    // leader checks (CheckCampLeader / CheckCampLeader2), then SendBoardJob 17 / 18. 1, 2 when
    // the job did not start, or the error of the check.
    static WORD ChangeBoardEntry(CGObjPC* pPC, CMsg* pMsg);                 // 0x5DF1E0
    static WORD RemoveBoardEntry(CGObjPC* pPC, CMsg* pMsg);                 // 0x5DF210
    // sub_5DF240 (packet in ecx, player in ebx; the 0xB47D request): SendBoardJob 19; 1 or 2.
    static WORD AnswerApplication(CGObjPC* pPC, CMsg* pMsg);                // 0x5DF240
    // sub_5DF5C0 (query type in cl, player in edi; argument, three values pushed;
    // "CTrainingCampMamager::SendOlappedTrainingCampJobReqToSM()"): a trs_sm_trainingcampjob
    // (0x7C80) of the player with the fields of the query type (0, 1, 2 join: pArg the target
    // player, 3 / 4: pArg the member, 7 leave), started in the overlapped job manager. 1 when
    // started; 0 for another type, a missing camp or member (logged) or a failed start (the
    // job's OnFailure(2)); the job is deleted then.
    static int SendJobReq(BYTE byQueryType, CGObjPC* pPC, void* pArg, DWORD dwValue1,
                          DWORD dwValue2, DWORD dwValue3);                  // 0x5DF5C0
    // sub_5DF8B0 (target in eax, player in ecx, camp pushed; the camp invitation): the char log
    // (107, the target's name), then the question of query type 9 (the camp ID) to the target.
    // 1, 2 when the question was not posted.
    static WORD Invite(CGObjPC* pTarget, CGObjPC* pPC, CTrainingCampCommon* pCamp); // 0x5DF8B0
    // sub_5E11B0 (kind in eax, job in ecx, error pushed; OnWaitResponse with kind 0, the failed
    // job of query type 2 with kind 1): kind 1 finds the requester and the target by JID, else
    // by object ID; the char log (108, CharID of the first parameter), 0xB472 to the requester,
    // 0x3C80 {10, 2, error} to the target.
    static void SendJoinFailed(DWORD dwKind, trs_wait_response* pJob, WORD wError); // 0x5E11B0
    // sub_5DF910 (job in esi, answer pushed; trs_wait_response::OnSuccess for query type 9):
    // the answer of the invited player; yes starts the join job (SendJobReq 2).
    static void OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer);  // 0x5DF910

    // The answers of the shard manager to the camp jobs (trs_sm_trainingcampjob::OnSuccess).
    // sub_5DF9B0 (job in eax, manager in ecx): by the query type (0 .. 4, 7, 16 .. 19; others
    // assert).
    void OnJobResult(trs_sm_trainingcampjob* pJob);                         // 0x5DF9B0
    // sub_5E0FA0 (error in ax, job in ecx; was TrainingCampManager_OnTrsFailed; chunk 107): the
    // failed camp transaction (0x3080 type 9, 0xBC80 types 0 .. 4, 7, 16 .. 19); others assert.
    static void OnTrsFailed(trs_wait_response* pJob, WORD wError);          // 0x5E0FA0
    // sub_5E1140 (error in eax, job in ebx; query type 0): 0xB470 and the char log 105 for an
    // online requester, else the char log 105 of the CharID +34.
    static void SendCreateFailed(trs_wait_response* pJob, WORD wError);     // 0x5E1140
    // sub_5E1390 (job in esi; manager, result pushed; was TrainingCampManager_OnQueryDone):
    // the job type 21 asserted; OnQueryCompleted, else LogUpdateFailure.
    void OnQueryDone(AQ_TrainingCampQuery* pJob, BOOL bSucceeded);          // 0x5E1390
    // sub_5E16A0 (job in eax, manager in ecx): kind 0 UpdateHonorRanks and the ranking packet
    // m_pBoardMsg; kinds 1 / 2 the char log 114 / 115 (not for buff type 10).
    void OnQueryCompleted(AQ_TrainingCampQuery* pJob);                      // 0x5E16A0
    // sub_5E1410 (__stdcall manager, rank records): the honor ranks of the records go to their
    // camps (CTrainingCamp::SetHonorRank); the ranked camps without a record get rank 5.
    void UpdateHonorRanks(CDBRecordList* pList);                            // 0x5E1410
    // sub_5E1E50 (player in esi; manager, kind, value, donor, out pushed; was
    // TrainingCampManager_Sub5E1E50): UpdateExpBuff for the player's CharID; 0 without one.
    int UpdateExpBuffOfPC(CGObjPC* pPC, int nKind, int nValue, DWORD dwDonorCharID,
                          DWORD* pnRemain);                                 // 0x5E1E50
    // sub_5DFCC0 (__stdcall manager, job; type 0, the camp created): the requester pays (the
    // char log 104 "Gold: %I64d ==> %I64d"), 0xB470 {1, the new camp (slot 4, mask 0xFF; the
    // camp of Param2 asserted)} and the camp takes the player; without the player the char log
    // 104 of the CharID (Param1).
    void OnCampCreated(trs_sm_trainingcampjob* pJob);                       // 0x5DFCC0
    // sub_5DFA80 (job in eax; type 1): a timed job (category 2, job ID 7) for the requester,
    // then 0xB471 {1}.
    static void OnJoinRequested(trs_sm_trainingcampjob* pJob);              // 0x5DFA80
    // sub_5DFE10 (__thiscall manager, job; type 2, a member joined): nothing without the camp of
    // the subject ID; the target player gets the char log 106, 0x3C80 {10, 1, the camp (slot 4,
    // mask 0xFF)}, joins the camp and its relations are updated (CTrainingCamp::OnMemberMoved);
    // without the target the char log 106 of Param2.
    void OnMemberJoined(trs_sm_trainingcampjob* pJob);                      // 0x5DFE10
    // sub_5DFB10 (__stdcall job; type 3, a member left or was banned): Param2 1: 0xB474 {1} and
    // the char log 109; Param2 2: (a timed job category 2, job ID 8 with Param3 1) 0xB473 {1},
    // the char log 110 (the member name m_strText) and the CharID log 110 of Param1; other
    // values: 0xB473 {1} and an assert.
    static void OnMemberLeft(trs_sm_trainingcampjob* pJob);                 // 0x5DFB10
    // sub_5DFC30 (job in eax; type 4, graduation): Param2 1: 2,000,000 experience with Param4
    // 1 (slot 92), 0xB475 {1}; else 0xB476 {1}. eax: SendMsgToPeer's result.
    static void OnGraduated(trs_sm_trainingcampjob* pJob);                  // 0x5DFC30
    // sub_5DFF00 (job in eax, manager pushed; type 7): 0xB477 {1} to the requester; a missing
    // requester or camp of the subject ID asserts.
    void OnCampLeft(trs_sm_trainingcampjob* pJob);                          // 0x5DFF00
    // sub_5DFF70 (__stdcall job; type 16): 0xB47A {1, the registration, the graduate count of
    // the player's camp (asserted)}; without the requester 0x3C80 {18, subject ID} goes to the
    // shard manager.
    static void OnBoardRegistered(trs_sm_trainingcampjob* pJob);            // 0x5DFF70
    // sub_5E0020 (job in eax; type 17): 0xB47B {1, the registration}; without the requester as
    // OnBoardRegistered.
    static void OnBoardChanged(trs_sm_trainingcampjob* pJob);               // 0x5E0020
    // sub_5E00B0 (job in eax; type 18): 0xB47C {1, subject ID}; nothing without the requester.
    static void OnBoardRemoved(trs_sm_trainingcampjob* pJob);               // 0x5E00B0
    // sub_5E0120 (job in eax; type 19): 0xB47D {1, the unread part of the job's answer m_Msg}.
    static void OnApplicationAnswered(trs_sm_trainingcampjob* pJob);        // 0x5E0120
    // sub_5DCBD0 (__thiscall, this unused): a new packet 0x3C80 {18} (the opcode stored
    // directly, GameMsg_Alloc is not called).
    static CMsg* NewCampNotify18();                                         // 0x5DCBD0
    // sub_5E1870 (__stdcall manager, CharID, kind; sub_4E4410, sub_5E1B10): the save-up buff of
    // a trainee changes (kind 0 on, 1 / 7 stay on, 5 / 8 / 9 off): its first buff record gets
    // the donor (the leader for kind 0, none for 5 / 8 / 9), the starting time (now when on,
    // 2000-01-01 when off), RemainBuffPoint 0 and the buff type (1 / 0 / 2), then an
    // AQ_TrainingCampQuery of kind 1 goes to the second overlap task. FALSE without the camp,
    // the member (or one that is no trainee), for a state that does not change, or when the job
    // cannot be posted; TRUE for kind 1 or a member without a record. BUG(GS-1752): the job's
    // string is one character, the result of _itoa_s, not the old RemainBuffPoint.
    BOOL OnSaveUpBuffChanged(DWORD dwCharID, BYTE byKind);
    // sub_5E1B10 (player in ecx, manager in edx; CharID, kind, value, donor CharID, out
    // pushed; CTrainingCamp::OnMemberDeleted / OnMemberGraduated with no player): the exp buff
    // a member (not a mentor) holds from the donor. 0 for donor 0, no camp or member, a leader
    // with more than 6 / a trainee with more than 2 donor buffs, a member without a record or
    // a missing buff / buff record (both logged). Kind 0 takes the donor's buff, else a free
    // one (a trainee's save-up buff first changes with kind 5: the player's Sub4E4410, else
    // OnSaveUpBuffChanged) and sets BuffType 4 and StartingTime now; a kind without a donor
    // (TrainingCamp_IsBuffWithoutDonor) sets BuffType 3 and 2000-01-01 on the donor's buff.
    // *pnRemain: the minutes of the day left since StartingTime (0 for a kind without a donor).
    // Then an AQ_TrainingCampQuery of kind 2 goes to the second overlap task: 1, else 0 (the
    // job back to its pool, "Failed TO Post AQ_TrainingCamp!"). See BUG(GS-1752) for its text.
    int UpdateExpBuff(CGObjPC* pPC, DWORD dwCharID, BYTE byKind, int nValue,
                      DWORD dwDonorCharID, DWORD* pnRemain);
    // sub_5DCB20 (manager in eax, CharID pushed): the CharID leaves the map +0x20 (nothing when
    // it is not there). The same code as SR_ShardManager's CGameWorldMgr::EraseReservation.
    void RemoveCampByChar(DWORD dwCharID);
    // sub_5E0630 / sub_5E0680 (packet in eax, manager pushed; dispatcher sub_5E0190): camp ID,
    // CharID, BYTE (forward only); for a known camp CTrainingCamp::OnMemberDeleted /
    // OnMemberGraduated, then the CharID leaves the map +0x20.
    void OnMemberDeletedMsg(CMsg* pMsg);
    void OnMemberGraduatedMsg(CMsg* pMsg);

    // The answers to the shard manager's camp messages (dispatcher sub_5E0190). A message for an
    // unknown camp is skipped (read position to its end).
    // sub_5E03C0 (__fastcall manager, packet): camp ID, type, name, text; SendChatToLocal.
    void OnChat(CMsg* pMsg);
    // sub_5E0940 (packet in esi): CharID, two BYTEs; 0xB47E {both} to the player of the JID,
    // then the packet is skipped (also without the player).
    static void OnRequestAnswer(CMsg* pMsg);
    // sub_5E0900 (packet in eax, manager pushed): camp ID; CTrainingCamp::OnCommentChanged.
    void OnCommentChanged(CMsg* pMsg);
    // sub_5E0C40 (packet in eax, manager pushed): camp ID; CTrainingCamp::OnMemberValueChanged.
    void OnMemberValueChanged(CMsg* pMsg);
    // sub_5E0C80 (__thiscall packet, manager pushed; sub_5E0190): camp ID, CharID, name; a name
    // CheckSqlInjection refuses skips the rest of the packet; the camp's (asserted)
    // SetMemberName.
    void OnMemberNameUpdated(CMsg* pMsg);
    // sub_5E04F0 (packet in eax, manager pushed): camp ID (forward only); the members leave the
    // map +0x20, the camp NotifyDisbanded, is deleted and leaves the map +0x14.
    void OnCampDisbanded(CMsg* pMsg);
    // sub_5E08C0 (packet in eax, manager pushed): camp ID (forward only); the camp's
    // OnMemberPosition, else the packet is skipped.
    void OnMemberPosition(CMsg* pMsg);
    // sub_5E06D0 (packet in eax, manager in edi): camp ID (forward only); the record from the DB
    // (CTrainingCamp::DBLoadCamp), slot 4 (AddCamp), then every member of the camp of the ID goes
    // into the map +0x20 ("LoadTrainingCamp Data Failed!! TrainingCampID[%d]" without the
    // record). The camp is not checked after slot 4.
    void OnCampCreated(CMsg* pMsg);
    // sub_5E0790 (kind 2, __thiscall packet, manager pushed): camp ID (forward only), then a new
    // member record from the packet (sub_5E2E10; the record table 0x17 of the shard), its buffs
    // from the DB unless it is a mentor, AddMemberAndNotify and the CharID into the map +0x20
    // (AddCampByChar). An unknown camp skips the packet.
    void OnMemberAddedMsg(CMsg* pMsg);
    // sub_5E0A30 (kind 21, __thiscall packet, manager pushed): camp ID (Read), the member as
    // OnMemberAddedMsg (the map insert inline); its online player (by CharID) gets the camp
    // (AttachPC), 0x3C80 {10, 1, the camp (slot 4, mask 0xFF)}, its relations are updated
    // (CTrainingCamp::OnMemberMoved) and the char log 106 (camp ID). Nothing for an unknown camp.
    void OnMemberJoinedMsg(CMsg* pMsg);
    // sub_5E0190 (packet in eax, manager in ecx; CGame's 0x3C80): the kind BYTE: 0 OnCampCreated,
    // 1 OnCampDisbanded, 2 OnMemberAddedMsg, 3 OnMemberDeletedMsg, 4 OnMemberGraduatedMsg,
    // 5 OnMemberValueChanged, 6 OnChat, 7 OnCommentChanged, 8 Reload ("TrainingCamp Information
    // Reloaded!!" when it returns 1), 9 OnMemberNameUpdated, 11 PostHonorRankQuery,
    // 13 OnMemberPosition, 20 OnRequestAnswer, 21 OnMemberJoinedMsg; another kind asserts. The
    // rest of the packet is skipped afterwards.
    void OnShardMsg(CMsg* pMsg);

public:
    // +10 / +11: the CSingletonT base (RTTI mdisp 0x11)
    std::map<DWORD, void*>  m_mapCampByID;      // +14 camp ID -> CTrainingCamp* (sub_4DDDE0)
    TrainingCampCharMap     m_mapCampByChar;    // +20 CharID -> camp
    CMsg*                   m_pBoardMsg;        // +2C the 0xB478 payload

public:
    // Former free functions (R4b, CTrainingCampManager placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_5E1860 (CharID in eax, manager pushed): the camp of the character, NULL without one.
    CTrainingCampCommon* FindCampByCharID(DWORD dwCharID);  // rewrite helper
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CTrainingCampManager, m_mapCampByID) == 0x14);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CTrainingCampManager, m_mapCampByChar) == 0x20);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CTrainingCampManager, m_pBoardMsg) == 0x2C);

// 0xD01154: the static object (dynamic initializer sub_5DE900).
extern CTrainingCampManager g_TrainingCampManager;

// Messenger.h: the game server's messenger data (the friends and memos of a character; manager
// 0xD6A998, GetSingleton_CMessengerMgr). The classes mirror SR_ShardManager's (SR_ShardManager\
// Messenger.h) with the player instead of the user; the memo carries one more DWORD. The pools
// (s_Pool, their dynamic initializers) come with chunk 25, the block allocations with chunk 86,
// the Release slots with chunk 46.

class CGObjPC;

// One friend (20 bytes, RTTI Friend, vftable 0xAFED90).
struct Friend
{
public:
    // sub_5DB020 (sub_5DBBB0): the same code as Friend::ctor (0x44c8e0) of SR_ShardManager.
    Friend()
        : m_nState(-1)
    {
        m_pRecord = NULL;
        m_pPC = NULL;
        m_nState = 1;
    }

    // Friend::vf00 (0x5DB0E0, chunk 107; TrainingCamp.cpp)
    virtual void Release();                                         // 0

    // sub_5DB080 (the same body as GuildMember::Alloc, another pool): a friend from the pool,
    // marked as taken.
    static Friend* Alloc()
    {
        return PoolObject_Alloc<Friend>();
    }
    // Friend::ReleaseRecord (0x5DB290) / Friend::WriteToMsg (0x5DB1A0): the same code as
    // SR_ShardManager's (0x44CA90 / 0x44CA30) with the player: the player and the state (1) are
    // reset, the record goes back to the friend table (0x14); CharID, name, RefObjID, state.
    void ReleaseRecord();
    void ResetForPool()
    {
        ReleaseRecord();
    }
    void WriteToMsg(CMsg* pMsg) const;
    // sub_5DB200 (friend in ebx, packet in esi; CMessenger::ReadFriendList): FriendCharID, name
    // and RefObjID straight into the record, then the state (BYTE).
    void ReadFromMsg(CMsg* pMsg);

public:
    int                 m_nState;       // +0x04  0 online, 1 offline
    BYTE                m_bInUse;       // +0x08
    CInstanceFriend*    m_pRecord;      // +0x0C
    CGObjPC*            m_pPC;          // +0x10

    static CChunkAllocatorST<Friend> s_Pool;        // 0xCF7090 (TrainingCamp.cpp)
};

C_ASSERT(FIELD_OFFSET(Friend, m_pRecord) == 0x0C);

C_ASSERT(sizeof(Friend) == 20);

// One memo (16 bytes, RTTI Memo, vftable 0xAFED98).
struct Memo
{
public:
    // sub_5DB050 (sub_5DBED0)
    Memo()
    {
        m_dwNo = 0;
        m_pRecord = NULL;
    }

    // Memo::vf00 (0x5DB160): not taken from the pool: "why do you about to delete already
    // deleted !!! [Memo]" and an assert; else the mark is cleared, ResetForPool (ReleaseRecord)
    // and back to s_Pool (sub_5DB7C0).
    virtual void Release();                                         // 0

    // sub_5DB120 (ecx passed through; sub_5D6ED0): a memo from the pool, marked as taken.
    static Memo* Alloc()
    {
        return PoolObject_Alloc<Memo>();
    }
    // sub_5DB2D0 (memo in eax, number pointer in edx, record in ecx; sub_5D6ED0): binds the
    // record and the number; returns the memo.
    Memo* Init(const DWORD* pdwNo, CInstanceMemo* pRecord)
    {
        m_pRecord = pRecord;
        m_dwNo = *pdwNo;
        return this;
    }
    // sub_5DB310 (packet in ecx, memo in ebx; sub_5D6BC0): sender name, RefObjID, the number,
    // status.
    void WriteToMsg(CMsg* pMsg) const;
    // Memo::ReleaseRecord (0x5DB2E0): the same code as SR_ShardManager's (0x44CAD0): the record
    // goes back to the memo table (0x15).
    void ReleaseRecord();
    void ResetForPool()
    {
        ReleaseRecord();
    }

public:
    BYTE            m_bInUse;       // +0x04
    CInstanceMemo*  m_pRecord;      // +0x08
    DWORD           m_dwNo;         // +0x0C

    static CChunkAllocatorST<Memo> s_Pool;          // 0xCF70F0 (TrainingCamp.cpp)
};

C_ASSERT(FIELD_OFFSET(Memo, m_pRecord) == 0x08);

C_ASSERT(FIELD_OFFSET(Memo, m_dwNo) == 0x0C);

C_ASSERT(sizeof(Memo) == 16);

// CMessengerCommon (vftable 0xAFEDA0): only the virtual destructor (scalar deleting dtor
// 0x5DB380).
class CMessengerCommon
{
public:
    // sub_5DB370 (object in eax; CMessenger::ctor): sets the vftable, returns the object. The
    // same code as CMessengerCommon::ctor (0x44cb00) of SR_ShardManager.
    CMessengerCommon() {}
    virtual ~CMessengerCommon() {}
};

// One ballot (0x14 bytes, RTTI CVoteResult, vftable 0xAFF428).
class CVoteResult
{
public:
    // sub_5E74B0 (sub_5E9F60)
    CVoteResult()
    {
        m_dwVoteID = 0;
        m_dwCharID = 0;
        m_byChoice = 0xFF;
    }

    // CVoteResult::vf00 (0x5E76A0, chunk 107; Vote.cpp): a ballot in use is cleared (vote ID,
    // CharID 0, choice 0xFF) and goes back to the pool; else logged "CVoteResult" and asserted.
    virtual void Release();                                                 // 0
    // sub_5E7670 (pointer in esi; CVote::ClearResults, CVote::OnBallot): a ballot in use is
    // cleared (vote ID, CharID 0, choice 0xFF) and goes back to the pool; the pointer becomes
    // NULL.
    static void FreePtr(CVoteResult*& pResult);
    // vector deleting dtor 0x5EA2E0
    virtual ~CVoteResult() {}                                               // 1

public:
    BYTE    m_bInUse;       // +04
    DWORD   m_dwVoteID;     // +08
    DWORD   m_dwCharID;     // +0C
    BYTE    m_byChoice;     // +10 0xFF: none

    // sub_5E8DB0 (defined in Vote.cpp; the name "CVoteResult" is set by the inlined
    // CChunkAllocatorST::SetName 0x5E9610).
    static CChunkAllocatorST<CVoteResult> s_Pool;
};

C_ASSERT(sizeof(CVoteResult) == 0x14);
