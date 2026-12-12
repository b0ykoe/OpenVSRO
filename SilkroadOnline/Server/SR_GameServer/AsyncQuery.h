#pragma once

#include <list>
#include <string>
#include <vector>

#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/AsyncQuery_WhisperBlockingJob.h"

class CGuildMemberGS;

class CGObjPC;

// Five database jobs whose constructors and destructors are of the GS9 part; their slots 2 and
// 6 .. 10 (unless defined here) are provided by GS10 (0x440060 .. 0x442050). Members that only
// later code fills have neutral names; the element types of the lists and the vector follow
// from the clear helpers (strings for 0x6c8ad0, trivial types otherwise) and are guesses.

// The operations of an AQ_COSManipulator (m_nKind) and what the two arguments of Init are.
enum
{
    COS_OP_ADD_NEW          = 0,    // target: the RefObjChar, subject: the summon item
    COS_OP_DELETE           = 1,    // target: the COS ID, subject: an object (or NULL)
    COS_OP_2                = 2,    // no statement of its own (refused by Init)
    COS_OP_LOAD             = 3,    // target: the COS ID, subject: an object; then its storage
    COS_OP_CHANGE_STATE     = 4,    // target: +0C the COS object, subject: the state (BYTE)
    COS_OP_UPDATE           = 5,    // target: an object, subject: the record (all groups)
    COS_OP_UPDATE_HGP       = 6,    // target: the COS object (record +34, group 9)
    COS_OP_UPDATE_RENTTIME  = 7,    // target: the COS record
    COS_OP_CHANGE_STATE_8   = 8,    // like 4, the save statements only when slot 271 is set
    COS_OP_NAMING           = 9,    // target: +0C the COS object, subject: the name
};

// AQ_COSManipulator (vftable 0xAE3578): a COS (pet) of a player.
class AQ_COSManipulator : public AQ_Base
{
    AQ_JOB_PARTS(AQ_COSManipulator)
public:
    // AQ_COSManipulator::ctor (0x43c800)
    AQ_COSManipulator();
    // sub_43C9C0 (deleting vf00 0x446510): the members only (no ReleaseId).
    virtual ~AQ_COSManipulator() {}                                         // 0

    // AQ_COSManipulator::vf02 (0x440080): the values, the list, the string +5C, the vector
    // and the COS data (CharData::Release).
    virtual void ReleaseId();                                               // 2
    // AQ_COSManipulator::vf06 (0x440870): runs m_strQuery by the operation (the new COS once
    // per guild mercenary, the storage load, the save statements of m_listQuery).
    virtual bool Execute();                                                 // 6
    // AQ_COSManipulator::vf07 (0x441180) / vf08 (0x4411c0): the object m_dw2C gets the answer
    // (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // AQ_COSManipulator::vf09 (0x440800): the object m_dw2C busy (slot 342 1).
    virtual void OnPost();                                                  // 9
    // AQ_COSManipulator::vf10 (0x440830): a player m_dw2C free again (slot 342 0).
    virtual void OnUnpost();                                                // 10

    // sub_440120 (subject in ecx, job in edx; kind, player, target on the stack): the owner
    // task, the members reset, the statement of the operation into m_strQuery (kind 0 also
    // fills m_COS; kinds 4 / 8 the save statements of the COS). FALSE (asserted) when the
    // player has no CharID, the kind is unknown or a statement does not fit.
    BOOL Init(DWORD_PTR dwSubject, int nKind, CGObjPC* pPC, DWORD_PTR dwTarget);

    // sub_440CB0 (__stdcall): the expired rent items of the COS storage deleted, then its slots,
    // items, binding options and rent infos into pData. FALSE on failure.
    static BOOL LoadStorage(CharData* pData, DWORD dwCOSID);

public:
    int                     m_nKind;        // +028 COS_OP_*, -1
    DWORD                   m_dwOwnerID;    // +02C the object ID of the player
    DWORD_PTR               m_dwTarget;     // +030 by the kind (see COS_OP_*)
    DWORD_PTR               m_dwSubject;    // +034
    __int64                 m_nResult;      // +038 the return value of the procedure
    std::string             m_strName;      // +040 the name of COS_OP_NAMING
    std::string             m_strQuery;     // +05C
    std::list<std::string>  m_listQuery;    // +078 the save statements of kinds 4 / 8
    DWORD                   m_dw84;         // +084
    __int64                 m_nItemSerial;  // +088 slot 319 of the summon item (kind 0)
    CharData                m_Data;         // +090
    CInstanceCOS            m_COS;          // +100
    std::vector<DWORD>      m_vecNewCOS;    // +180 the IDs _AddNewCOS returned
};

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_nResult) == 0x38);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_strName) == 0x40);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_strQuery) == 0x5C);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_listQuery) == 0x78);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_nItemSerial) == 0x88);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_Data) == 0x90);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_COS) == 0x100);

C_ASSERT(FIELD_OFFSET(AQ_COSManipulator, m_vecNewCOS) == 0x180);

AQ_JOB_POOL_DECL(AQ_COSManipulator);

// AQ_TrainingCampQuery (vftable 0xAE35E0)
class AQ_TrainingCampQuery : public AQ_Base
{
    AQ_JOB_PARTS(AQ_TrainingCampQuery)
public:
    // AQ_TrainingCampQuery::ctor (0x43cbd0)
    AQ_TrainingCampQuery();
    // sub_43CC70 (deleting vf00 0x4465d0)
    virtual ~AQ_TrainingCampQuery() {}                                      // 0

    // AQ_TrainingCampQuery::vf02 (0x441740): kind 0 gives the honor ranks back (slot 0x18).
    virtual void ReleaseId();                                               // 2
    // AQ_TrainingCampQuery::vf06 (0x4417a0): kind 0 selects the honor ranks ("WHERE CampID IS
    // NOT NULL", connection 6); kinds 1 / 2 run m_strQuery on connection 7 (true when empty).
    virtual bool Execute();                                                 // 6
    // AQ_TrainingCampQuery::vf07 (0x4418a0) / vf08 (0x4418d0): to the training camp manager.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // nullsub_1 (0x66b100)
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // sub_4414C0 (job in esi, __stdcall): the owner task, the values, the string, then for
    // kind 1 the UPDATE of the first buff record of the member (exp save-up) and for kind 2 the
    // UPDATE of the buff of the donor (or a free one): DonorCharID (0 for buff types 5 / 8 / 9)
    // and RemainBuffPoint (unless -1). FALSE (logged) when the camp, the member, the buff or
    // the statement is missing; TRUE for the other kinds.
    BOOL Init(int nKind, DWORD dwCharID, DWORD dwDonorCharID, BYTE byBuffType,
              const std::string* pStr, int nRemainBuffPoint);
    // sub_5E13C0 (job in eax; the failure path of the manager's answer, TrainingCamp.cpp): the
    // failed update of the kind logged (0 honor ranking, 1 exp save-up, 2 exp buff). The binary
    // returns LogPrintf's al (or the kind minus 2); the only caller passes it on.
    void LogUpdateFailure();

public:
    int                 m_nKind;        // +28 the kind: 0 honor ranks, 1 / 2 an update; 3
    CDBRecordList       m_listHonorRank;    // +2C slot 0x18 (CInstanceTrainingCampHonorRank)
    DWORD               m_dwCharID;     // +38
    DWORD               m_dwDonorCharID;    // +3C
    BYTE                m_byBuffType;   // +40
    std::string         m_str44;        // +44
    std::string         m_strQuery;     // +60 the update of kinds 1 / 2
};

C_ASSERT(FIELD_OFFSET(AQ_TrainingCampQuery, m_listHonorRank) == 0x2C);

C_ASSERT(FIELD_OFFSET(AQ_TrainingCampQuery, m_str44) == 0x44);

C_ASSERT(FIELD_OFFSET(AQ_TrainingCampQuery, m_strQuery) == 0x60);

AQ_JOB_POOL_DECL(AQ_TrainingCampQuery);

// AQ_GuildQuery (vftable 0xAE3614)
class AQ_GuildQuery : public AQ_Base
{
    AQ_JOB_PARTS(AQ_GuildQuery)
public:
    // AQ_GuildQuery::ctor (0x43cd20)
    AQ_GuildQuery();
    // sub_43CDB0 (deleting vf00 0x446630)
    virtual ~AQ_GuildQuery() {}                                             // 0

    // AQ_GuildQuery::vf02 (0x441a10)
    virtual void ReleaseId();                                               // 2
    // AQ_GuildQuery::vf06 (0x441a30): kind 0 only; m_strQuery on connection 1 with the return
    // value into m_nResult. False for an empty statement.
    virtual bool Execute();                                                 // 6
    // AQ_GuildQuery::vf07 (0x441ac0) / vf08 (0x441ae0): to the guild manager.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // sub_441940 (member in edi, job in esi, __stdcall): kind 0, the master election check
    // "_Guild_Master_Election_Available" of the member's guild. FALSE when the statement does
    // not fit.
    BOOL InitElectionCheck(CGuildMemberGS* pMember, DWORD dwArg);

public:
    int             m_nKind;        // +28 the kind (0 the election check); 1
    DWORD           m_dwGuildID;    // +2C
    DWORD           m_dw30;         // +30
    DWORD           m_dw34;         // +34
    int             m_nResult;      // +38 the return value of the procedure
    DWORD           m_dw3C;         // +3C
    std::string     m_strQuery;     // +40
};

C_ASSERT(FIELD_OFFSET(AQ_GuildQuery, m_nResult) == 0x38);

C_ASSERT(FIELD_OFFSET(AQ_GuildQuery, m_strQuery) == 0x40);

AQ_JOB_POOL_DECL(AQ_GuildQuery);

// AQ_GameWorld (vftable 0xAE3648): the instance game world record of a character.
class AQ_GameWorld : public AQ_Base
{
    AQ_JOB_PARTS(AQ_GameWorld)
public:
    // AQ_GameWorld::ctor (0x43ce30)
    AQ_GameWorld();
    // CDBRecord::dtor_4 of the analysis (0x43CF70, deleting vf00 0x446690)
    virtual ~AQ_GameWorld() {}                                              // 0

    // AQ_GameWorld::vf02 (0x441e30): also WorldID (group 0) / LayerID (group 2) of the record
    // to 0.
    virtual void ReleaseId();                                               // 2
    // AQ_GameWorld::vf06 (0x441e90): kinds 0 / 1, m_strQuery on connection 0 with the return
    // value into m_nResult. False for an empty statement.
    virtual bool Execute();                                                 // 6
    // AQ_GameWorld::vf07 (0x441f30) / vf08 (0x441f60): to the game world manager.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // sub_441B40 (kind in ecx, player in edx, job on the stack): the owner task, then kind 0
    // _CharInstanceWorldDataUpdate of m_Record, kind 1 _CharInstanceWorldDataMarkUpLastWorld,
    // into m_strQuery with the player's JID. FALSE (asserted) when a statement does not fit.
    BOOL Init(INT_PTR nKind, CGObjPC* pPC);

public:
    int                         m_nKind;        // +28 the kind; 2
    DWORD                       m_dw2C;         // +2C
    int                         m_nResult;      // +30 the return value of the procedure
    DWORD                       m_dw34;         // +34
    std::string                 m_strQuery;     // +38
    DWORD                       m_dwJID;        // +54 (slot 2 of the player)
    CCharInstanceGameWorldData  m_Record;       // +58
};

C_ASSERT(FIELD_OFFSET(AQ_GameWorld, m_strQuery) == 0x38);

C_ASSERT(FIELD_OFFSET(AQ_GameWorld, m_dwJID) == 0x54);

C_ASSERT(FIELD_OFFSET(AQ_GameWorld, m_Record) == 0x58);

AQ_JOB_POOL_DECL(AQ_GameWorld);

// AQ_BrutalQuery (vftable 0xAE367C): one statement text.
class AQ_BrutalQuery : public AQ_Base
{
    AQ_JOB_PARTS(AQ_BrutalQuery)
public:
    // AQ_BrutalQuery::ctor (0x43d010)
    AQ_BrutalQuery();
    // sub_43D080 (deleting vf00 0x4466f0)
    virtual ~AQ_BrutalQuery() {}                                            // 0

    // AQ_BrutalQuery::vf02 (0x442050)
    virtual void ReleaseId();                                               // 2
    // AQ_BrutalQuery::vf06 (0x441fd0): m_strQuery on connection 0; false when empty.
    virtual bool Execute();                                                 // 6
    AQ_JOB_RETURN_TRUE(OnComplete)                                          // 7
    AQ_JOB_RETURN_TRUE(OnFail)                                              // 8
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // sub_442070 (job in ebx, text in edi): always TRUE.
    BOOL Init(const char* pszQuery);

    // sub_4420C0 (text in eax): a job for a non-empty statement, posted to the second overlap
    // task; a job that cannot be filled or posted goes back to its pool (slot 3). FALSE for an
    // empty statement or a failed post. Most callers ignore it; Post(std::string) returns it and
    // CGObjPC_QuestManager::SaveQuestNow (CGObjPC slot 104) passes that on to the quest scripts.
    static bool Post(const char* pszQuery);
    // sub_442120 (string in eax): Post of a non-empty string.
    static bool Post(const std::string& strQuery);

public:
    std::string     m_strQuery;     // +28
};

C_ASSERT(FIELD_OFFSET(AQ_BrutalQuery, m_strQuery) == 0x28);

AQ_JOB_POOL_DECL(AQ_BrutalQuery);

// sub_44A250 (string in esi): "%d-%02d-%02d %02d:%02d:%02d" of the time (a 0x100 buffer);
// asserts and leaves the string unchanged when it does not fit.
void GS_FormatTimestamp(std::string* pstrOut, const TIMESTAMP_STRUCT* pTime);

AQ_JOB_POOL_DECL(AQ_WhisperBlockingJob);

// ---------------------------------------------------------------------------------------------
// Provided by the training camp, guild and game world managers

class CTrainingCampManager;

class CGameWorldMgr;

// sub_5E1390: CTrainingCampManager::OnQueryDone (TrainingCamp.h).

// sub_5C7F10: CGuildManager::OnQueryDone (Guild.h).

// sub_5F7660 (job in eax): the answer of a game world job.
// CGameWorldMgr::OnQueryDone: GameWorldMgr.h.
// sub_5E4390 (member in eax): the guild ID of a guild member (CGuild::GetID, Guild.cpp).
DWORD GuildMember_GetGuildID(CGuildMemberGS* pMember);

class CTrainingCampCommon;

struct TrainingCampMember;

struct TrainingCampMemberBuffData;

// sub_5E3980 / sub_5E38A0: TrainingCampMember::FindBuffByDonor / FindFreeBuff
// (ServerCommon/TrainingCampCommon.h, defined in TrainingCamp.cpp).

// 0x5E3A00: TrainingCampMember::GetSaveUpBuff (ServerCommon/TrainingCampCommon.h).
// sub_5E1E90 (type in al): TRUE for the buff types 5, 8 and 9.
BOOL TrainingCamp_IsBuffWithoutDonor(BYTE byBuffType);

// ---------------------------------------------------------------------------------------------
// Provided by GS69 and GS34 / GS36 (the calls of AQ_COSManipulator::Init)

class CGObjChar;

// sub_5C56C0: CGuild::GetMercenaryCount (Guild.h).

class CGObjPC;

// AQ_CharDataSaver (vftable 0xAE35AC, 0x40 bytes): runs the save statements of a player (the
// player builds them, slot 320) and reports the result to the player (slot 373) or, for a
// player who left the game world (CLobby::OnPCLeftWorld), to the lobby.
class AQ_CharDataSaver : public AQ_Base
{
    AQ_JOB_PARTS(AQ_CharDataSaver)
public:
    typedef std::list<std::string> StringList;

    // AQ_CharDataSaver::ctor (0x43cad0)
    AQ_CharDataSaver();
    // AQ_CharDataSaver::dtor (0x43cb50, deleting vf00 0x446570): ReleaseId, then the list.
    virtual ~AQ_CharDataSaver();                                            // 0

    // AQ_CharDataSaver::vf02 (0x441240): the statements stay.
    virtual void ReleaseId();                                               // 2
    // AQ_CharDataSaver::vf06 (0x4412e0): every statement on connection 0; m_nSaved counts the
    // ones that succeeded. Always true.
    virtual bool Execute();                                                 // 6
    // AQ_CharDataSaver::vf07 (0x4413c0) / vf08 (0x441420): always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // sub_44F420 (shared with AQ_BindOptionWithItem, AQ_MutatedItem): the player of the JID
    // (asserted) is busy (slot 342 with 1).
    virtual void OnPost();                                                  // 9
    // sub_44BE70 (shared with AQ_BindOptionWithItem): the player of the JID, when it is still
    // the same player, is free again (slot 342 with 0).
    virtual void OnUnpost();                                                // 10

    // sub_441260 (player in ebx, job in esi, __stdcall (-1, 0) from the lobby): the number of
    // statements the player built (0: nothing to save).
    BOOL Init(CGObjPC* pPC, int nArg1, int nArg2);

private:
    // vf07 / vf08
    void Report(BOOL bSucceeded);

public:
    int             m_nNotifyPC;        // +28 -1 after ReleaseId; 0: the lobby is told
    DWORD           m_dwJID;            // +2C
    int             m_nSaved;           // +30
    StringList      m_listQuery;        // +34 (element type from the clear helper 0x6c8ad0)
};

C_ASSERT(FIELD_OFFSET(AQ_CharDataSaver, m_nNotifyPC) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_CharDataSaver, m_listQuery) == 0x34);

C_ASSERT(sizeof(AQ_CharDataSaver) == 0x40);
