#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSNet/Session.h"
#include "ServerCommon/GameWorldCommon.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/PartyInfo.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/GObj.h"
#include <map>
#include "BSLib/SingletonT.h"

struct sPartyMember;

// The transactions of the game server: a request that waits for an answer, either of a player
// (trs_wait_response: the 0x3080 question to the client of the target) or of the shard manager
// (trs_sm_*: the party, training camp, guild, messenger and game world requests 0x7866,
// 0x7C80, 0x78F7, 0x7B06 and 0x7C14). COverlappedJobMgr (OverlappedJobMgr.h) registers a
// transaction under the ID of its owner, starts it (Request, then Lock), passes the answer
// (OnSuccess or OnFailure, then Unlock) and deletes it. The query type selects what the request
// carries and which manager gets the answer.
//
// The classes differ from SR_ShardManager's transaction / trs_*_job (SR_ShardManager\Transaction.h:
// pooled jobs with a participant list); only the request data blocks are shared (ServerCommon).

// CGame::FindPCByJID in the templates WaitResponse_SendError* (Game.h; VC2005 binds the name
// at the instantiation: Guild.cpp and TrainingCamp.cpp include Game.h).
class CGame;

class CGObjChar;

class CGObjPC;

class CGuild;

class CPartyManager;

class CGuildManager;

class CTrainingCampManager;

class CGameWorldMgr;

class CMessengerMgr;

struct RefSkill;

struct transaction;

// The transactions are linked in CClassLink<transaction> (0xC66910 .. 0xC66924) only when the
// auto link flag is set, which nothing does (see GS-312); its Unlink asserts an empty list.
// The specialisation precedes the CClassLink<> member, so every Unlink instantiation sees it.
template <>
struct CClassLinkTraits<transaction>
{
    enum { bAssertHead = 1 };
};

// ---------------------------------------------------------------------------------------------
// transaction (vftable 0xAE64DC, 0x24 bytes)

struct transaction
{
public:
    // sub_46C6C0: the link (CClassLink_transaction, vftable 0xAE6504), 30 seconds timeout.
    transaction(DWORD dwOwnerID, WORD wOpcode);
    // sub_46C560 (deleting vf00 0x46C5E0)
    virtual ~transaction();                                                     // 0

    // vf01 (0x46C780): the owner, when it is still a player with the ID, is disconnected.
    virtual void OnTimeout();                                                   // 1
    // The answer of the shard manager / the player (result byte 1).
    virtual void OnSuccess(CMsg* pMsg) = 0;                                     // 2
    // vf03 (0x46C750): the error 0x1811 to the owner (the error code is not used).
    virtual void OnFailure(WORD wError);                                        // 3
    // Sends the request; 1 when it was sent (then Lock).
    virtual int Request() = 0;                                                  // 4
    // vf05 (0x46C7D0): the object with the owner ID.
    virtual CGObjChar* GetOwner();                                              // 5
    virtual void Lock() = 0;                                                    // 6
    virtual void Unlock() = 0;                                                  // 7
    // vf08 (0x46C5C0): "unknown".
    virtual void Dump();                                                        // 8

    // sub_4E7310 (job in esi; GObjPC.cpp): starts the transaction in the overlapped job manager
    // (0xD6A950, asserted); when it does not start, its slot 3 gets the error 2 and the result
    // is FALSE.
    INT_PTR Start();

    static transaction* FromLink(CClassLink<transaction>* pLink)
    {
        return (transaction*)((BYTE*)pLink - 4);
    }

public:
    CClassLink<transaction> m_Link;         // +04
    WORD                    m_wOpcode;      // +14 the answer opcode (0xB866 ...)
    DWORD                   m_dwOwnerID;    // +18 the key of the job manager
    float                   m_fTimeout;     // +1C seconds
    float                   m_fElapsed;     // +20
};

C_ASSERT(FIELD_OFFSET(transaction, m_Link) == 0x04);

C_ASSERT(FIELD_OFFSET(transaction, m_wOpcode) == 0x14);

C_ASSERT(FIELD_OFFSET(transaction, m_dwOwnerID) == 0x18);

C_ASSERT(FIELD_OFFSET(transaction, m_fElapsed) == 0x20);

C_ASSERT(sizeof(transaction) == 0x24);

// ---------------------------------------------------------------------------------------------
// trs_wait_response (vftable 0xAE650C, 0x54 bytes): the question to the target player (0x3080)
// and the base of the trs_sm_* jobs. Query types: 1 trade, 2 / 3 party, 4 / 8 resurrection,
// 5 / 6 / 10 guild, 7 game world, 9 training camp.

struct trs_wait_response : public transaction
{
public:
    // trs_wait_response::ctor (0x46C7E0; owner ID in ecx)
    trs_wait_response(DWORD dwOwnerID, WORD wOpcode);

    // vf01 (0x46CE20): Fail with the timeout error of the query type.
    virtual void OnTimeout();                                                   // 1
    // vf02 (0x46CB30): the answer byte of the target to the manager of the query type.
    virtual void OnSuccess(CMsg* pMsg);                                         // 2
    // vf03 (0x46CEA0)
    virtual void OnFailure(WORD wError);                                        // 3
    // vf04 (0x46C8E0): the 0x3080 question to the target (+30); 0 without the target.
    virtual int Request();                                                      // 4
    virtual void Lock() {}                                                      // 6 nullsub_1
    virtual void Unlock() {}                                                    // 7 nullsub_1
    // vf08 (0x46C600)
    virtual void Dump();                                                        // 8

    // sub_46CEC0 (error in bl, job in esi): the failure to the manager of the query type.
    void Fail(WORD wError);

public:
    DWORD_PTR       m_dwSubjectID;      // +24 trade / party / guild ID of the request
    BYTE            m_byQueryType;      // +28 0xFF until set
    DWORD           m_dwRequester;      // +2C
    DWORD           m_dwTarget;         // +30
    DWORD_PTR       m_dwParam1;         // +34 a value, a string or an object by query type
    DWORD_PTR       m_dwParam2;         // +38
    DWORD_PTR       m_dwParam3;         // +3C
    DWORD_PTR       m_dwParam4;         // +40 not set by the constructor
    DWORD_PTR       m_dwParam5;         // +44 not set by the constructor
    sGuildJobData   m_GuildJob;         // +48
    // Party.cpp (the party failures): kind 1 finds the requester (+2C) and the target (+30) by
    // JID, else by object ID.
    void FindPlayers(BYTE byKind, CGObjPC** ppRequester, CGObjPC** ppTarget) const;
    // sub_4EA0D0 (query type in bl, value in edi; target, requester ID, request value, three
    // DWORDs pushed; GObjPC.cpp): posts a trs_wait_response (opcode 0x3080) owned by the
    // target; FALSE when it fails (the job is deleted).
    static BOOL Post(BYTE byQueryType, DWORD_PTR dwValue, CGObjChar* pTarget, DWORD dwRequesterID,
                     DWORD dwRequestValue, DWORD dwParam2, DWORD dwParam3, DWORD dwParam4);
};

C_ASSERT(FIELD_OFFSET(trs_wait_response, m_dwSubjectID) == 0x24);

C_ASSERT(FIELD_OFFSET(trs_wait_response, m_byQueryType) == 0x28);

C_ASSERT(FIELD_OFFSET(trs_wait_response, m_dwTarget) == 0x30);

C_ASSERT(FIELD_OFFSET(trs_wait_response, m_dwParam4) == 0x40);

C_ASSERT(FIELD_OFFSET(trs_wait_response, m_GuildJob) == 0x48);

C_ASSERT(sizeof(trs_wait_response) == 0x54);

// The failure answers of the guild and training camp jobs (the helpers of their managers'
// failure handlers sub_5CC8D0 / sub_5E0FA0, job in a register): the requester (+2C, a JID) gets
// the error under the answer opcode when he is still online. One function per opcode in the
// binary.
template <WORD wOpcode>
void WaitResponse_SendError(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
        pPC->SendError(wOpcode, wError);
}

// The same with the opcode chosen by the second parameter (+38): wOpcode1 when it is 1.
template <WORD wOpcode1, WORD wOpcodeOther>
void WaitResponse_SendErrorByParam2(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
    {
        WORD wOpcode = wOpcode1;
        if (pJob->m_dwParam2 != 1)
            wOpcode = wOpcodeOther;
        pPC->SendError(wOpcode, wError);
    }
}

// ---------------------------------------------------------------------------------------------
// The jobs to the shard manager. Each packet: opcode, BYTE query type, DWORD owner ID, the data
// of the query type; it goes to the shard manager (CMainProcess::SendToShardManager) and the job
// answers 1, also for an unknown query type (asserted).

// trs_sm_partyjob (vftable 0xAE6534, 0x1114 bytes): 0x7866 / answer 0xB866. Query types 0, 2,
// 10 .. 13.
struct trs_sm_partyjob : public trs_wait_response
{
public:
    // trs_sm_partyjob::ctor (0x46CF50; owner ID in ecx)
    explicit trs_sm_partyjob(DWORD dwOwnerID);
    // trs_sm_partyjob::dtor (0x46D080, deleting vf00 0x46CFF0): query type 0 deletes the two
    // members (+38 / +3C).
    virtual ~trs_sm_partyjob();                                                 // 0

    virtual void OnTimeout();                                                   // 1 (0x46D730)
    virtual void OnSuccess(CMsg* pMsg);                                         // 2 (0x46D3A0)
    virtual void OnFailure(WORD wError);                                        // 3 (0x46D750)
    virtual int Request();                                                      // 4 (0x46D4B0)
    virtual void Lock();                                                        // 6 (0x46D1A0)
    virtual void Unlock();                                                      // 7 (0x46D260)
    virtual void Dump();                                                        // 8 (0x46C620)

public:
    sPartyMatchEntryData    m_Entry;    // +54
    CMsg                    m_Msg;      // +7C the answer of query type 13
    std::string             m_strText;  // +10F8
};

C_ASSERT(FIELD_OFFSET(trs_sm_partyjob, m_Entry) == 0x54);

C_ASSERT(FIELD_OFFSET(trs_sm_partyjob, m_Msg) == 0x7C);

C_ASSERT(FIELD_OFFSET(trs_sm_partyjob, m_strText) == 0x10F8);

C_ASSERT(sizeof(trs_sm_partyjob) == 0x1114);

// trs_sm_trainingcampjob (vftable 0xAE655C, 0x1114 bytes): 0x7C80 / answer 0xBC80. Query types
// 0 .. 4, 7, 16 .. 19.
struct trs_sm_trainingcampjob : public trs_wait_response
{
public:
    // trs_sm_trainingcampjob::ctor (0x46D770; owner ID in ecx)
    explicit trs_sm_trainingcampjob(DWORD dwOwnerID);
    // trs_sm_trainingcampjob::dtor (0x46D8A0, deleting vf00 0x46D810)
    virtual ~trs_sm_trainingcampjob();                                          // 0

    virtual void OnTimeout();                                                   // 1 (0x46DCF0)
    virtual void OnSuccess(CMsg* pMsg);                                         // 2 (0x46D960)
    virtual void OnFailure(WORD wError);                                        // 3 (0x46DD10)
    virtual int Request();                                                      // 4 (0x46DA50)
    virtual void Lock();                                                        // 6 (0x46DD30)
    virtual void Unlock();                                                      // 7 (0x46DDE0)
    virtual void Dump();                                                        // 8 (0x46C640)

public:
    TrainingCampRegInfo     m_RegInfo;  // +54
    CMsg                    m_Msg;      // +7C the answer of query type 19
    std::string             m_strText;  // +10F8
};

C_ASSERT(FIELD_OFFSET(trs_sm_trainingcampjob, m_RegInfo) == 0x54);

C_ASSERT(FIELD_OFFSET(trs_sm_trainingcampjob, m_Msg) == 0x7C);

C_ASSERT(sizeof(trs_sm_trainingcampjob) == 0x1114);

// trs_sm_guildjob (vftable 0xAE6584, 0x198 bytes): 0x78F7 / answer 0xB8F7. Query types 0 .. 3,
// 9 .. 11, 16, 17, 19 .. 21, 30, 33, 36 .. 44, 46, 50.
struct trs_sm_guildjob : public trs_wait_response
{
public:
    // trs_sm_guildjob::ctor (0x46DF10; owner ID in ecx)
    explicit trs_sm_guildjob(DWORD dwOwnerID);
    // trs_sm_guildjob::dtor (0x46DFE0, deleting vf00 0x46DFC0)
    virtual ~trs_sm_guildjob();                                                 // 0

    virtual void OnTimeout();                                                   // 1 (0x46E7E0)
    virtual void OnSuccess(CMsg* pMsg);                                         // 2 (0x46E090)
    virtual void OnFailure(WORD wError);                                        // 3 (0x46E800)
    virtual int Request();                                                      // 4 (0x46E2B0)
    virtual void Lock();                                                        // 6 (0x46E0E0)
    virtual void Unlock();                                                      // 7 (0x46E160)
    virtual void Dump();                                                        // 8 (0x46C660)

public:
    std::string     m_strName;          // +54 the guild name of query type 0
    std::string     m_strText;          // +70 the text of query type 37
    BYTE            m_abData[0x100];    // +8C the block of query types 38 / 40
    sGuildJobData   m_WarData;          // +18C query type 50
};

C_ASSERT(FIELD_OFFSET(trs_sm_guildjob, m_strName) == 0x54);

C_ASSERT(FIELD_OFFSET(trs_sm_guildjob, m_strText) == 0x70);

C_ASSERT(FIELD_OFFSET(trs_sm_guildjob, m_abData) == 0x8C);

C_ASSERT(FIELD_OFFSET(trs_sm_guildjob, m_WarData) == 0x18C);

C_ASSERT(sizeof(trs_sm_guildjob) == 0x198);

// trs_sm_messengerjob (vftable 0xAE65AC, 0x9C bytes): 0x7B06 / answer 0xBB06. Query types 2, 3,
// 7.
struct trs_sm_messengerjob : public trs_wait_response
{
public:
    // trs_sm_messengerjob::ctor (0x46E820; owner ID in ecx)
    explicit trs_sm_messengerjob(DWORD dwOwnerID);
    // sub_46E8E0 (deleting vf00 0x46E8C0)
    virtual ~trs_sm_messengerjob();                                             // 0

    virtual void OnTimeout();                                                   // 1 (0x46EC90)
    virtual void OnSuccess(CMsg* pMsg);                                         // 2 (0x46E9E0)
    virtual void OnFailure(WORD wError);                                        // 3 (0x46ECB0)
    virtual int Request();                                                      // 4 (0x46EA30)
    // vf06 / vf07 (both 0x46EA10): only the query type check.
    virtual void Lock();                                                        // 6
    virtual void Unlock();                                                      // 7
    // vf08: trs_wait_response's (0x46C600).

public:
    std::string                 m_strTo;        // +54
    std::string                 m_strText;      // +70
    std::vector<std::string>    m_vecName;      // +8C the names of query type 7
};

C_ASSERT(FIELD_OFFSET(trs_sm_messengerjob, m_strTo) == 0x54);

C_ASSERT(FIELD_OFFSET(trs_sm_messengerjob, m_strText) == 0x70);

C_ASSERT(FIELD_OFFSET(trs_sm_messengerjob, m_vecName) == 0x8C);

C_ASSERT(sizeof(trs_sm_messengerjob) == 0x9C);

// trs_sm_gameworldjob (vftable 0xAE65D4, 0x80 bytes): 0x7C14 / answer 0xBC14. Query type 1.
struct trs_sm_gameworldjob : public trs_wait_response
{
public:
    // trs_sm_gameworldjob::ctor (0x46ECD0; owner ID in ecx)
    explicit trs_sm_gameworldjob(DWORD dwOwnerID);
    // sub_46EDD0 (deleting vf00 0x46ED40)
    virtual ~trs_sm_gameworldjob();                                             // 0

    virtual void OnTimeout();                                                   // 1 (0x46EF20)
    virtual void OnSuccess(CMsg* pMsg);                                         // 2 (0x46EE40)
    virtual void OnFailure(WORD wError);                                        // 3 (0x46EF40)
    virtual int Request();                                                      // 4 (0x46EE70)
    virtual void Lock();                                                        // 6 (0x46EF60)
    virtual void Unlock();                                                      // 7 (0x46EFA0)
    virtual void Dump();                                                        // 8 (0x46C680)

public:
    sGameWorldCreateParam   m_Param;    // +54 a copy of the parameters (+38) at the request
};

C_ASSERT(FIELD_OFFSET(trs_sm_gameworldjob, m_Param) == 0x54);

C_ASSERT(sizeof(trs_sm_gameworldjob) == 0x80);

// sub_46F530 (__stdcall): a new 0x7C00 packet with the DWORD and the WORD (not sent).
CMsg* Transaction_NewMsg7C00(DWORD dwID, WORD wValue);

// ---------------------------------------------------------------------------------------------
// Defined by GS34 / GS36 (CGObjChar / CGObjPC)

// ---------------------------------------------------------------------------------------------
// Provided by GS62 / GS67 / GS68 / GS69 / GS70 / GS72 / GS73 / GS77 / GS18 (the managers that
// own the query types). The managers pass the job; the getters before the calls only assert.

// sub_59B8D0: CGCharSkillBlock::UseSkill (GCharSkillBlock.h; CGItemMonsterCapsule::vf307 passes
// the item serial and the item Data, CGItemExpendable::vf309 the item serial).

// A member of a game server party (0x68 bytes): sub_5BAD30 ctor (Party.cpp: the info, then
// +00 = 0), sub_5BAD90 dtor (the lock of the player is cleared), sub_46C6A0 the deleting
// destructor; sub_5BAE80 (member in eax, player in esi) fills the member info from the player
// (sPartyMember::FillFromPC, Party.h).
class CParty;

// sub_5BEAC0: CPartyManager::OnTrsFailed (Party.h).

// sub_5BE350: CPartyManager::OnWaitResponse (Party.h).

// sub_5BE680: CPartyManager::OnJobResult (Party.h).

// sub_5CC8D0: CGuildManager::OnTrsFailed (Guild.h).

// sub_5C8510: CGuildManager::OnWaitResponse (Guild.h).

// sub_5C8990: CGuildManager::OnJobResult (Guild.h).

// Guild_PermVector_Size_43E620: the guild job's vector of query type 20 (8-byte elements).
struct GUILD_JOB_PAIR
{
    DWORD   dw0;
    DWORD   dw4;
};

typedef std::vector<GUILD_JOB_PAIR> GuildJobPairVector;

// sub_5E0FA0: CTrainingCampManager::OnTrsFailed (TrainingCamp.h).

// sub_5DF910: CTrainingCampManager::OnWaitResponse (TrainingCamp.h).

// sub_5DF9B0: CTrainingCampManager::OnJobResult (TrainingCamp.h).

// sub_5DD8B0: CTrainingCamp::RefreshLeaderHonorBuffs (TrainingCamp.h).

// sub_5D82F0: CMessengerMgr::OnJobResult (MessengerMgr.h).

// sub_5F8510 (job in esi)
// CGameWorldMgr::OnTrsFailed: GameWorldMgr.h.
// sub_5F8550 (job in esi; manager, answer pushed)
// CGameWorldMgr::OnWaitResponse: GameWorldMgr.h.
// sub_5F83B0 (job in ecx, packet pushed)
// CGameWorldMgr::OnJobResult: GameWorldMgr.h.

class CGObj;

class CGObjChar;

class CGObjPC;

class CGItem;

struct _LogChar;

struct _LogItem;

struct _LogSiegeFortress;

struct _LogServerEvent;

struct openmarket_goods;

struct STORAGE_UPDATE;

// CLogBuilder (vftable 0xAE630C, the object 0xCC4CAC, pointer 0xD6A94C): fills the _LogChar /
// _LogItem records of the game events (the detail text and the position of the character) and
// hands each to an AQ_LogWriter on an overlap task (char logs task 2, item logs task 3).
// The object has no data; the original passes no "this" to most of its functions.
class CLogBuilder : public CSingletonT<CLogBuilder>
{
public:
    // sub_466D90 (dynamic initializer): asserts that there is no builder yet.
    CLogBuilder();
    // sub_466E20 (deleting vf00 0x466e00): the pointer is cleared.
    virtual ~CLogBuilder();                                                 // 0

    // sub_466F90 (description in edi, player in esi; operation, two values pushed): an
    // _LogChar of a player (nothing without one).
    void LogChar(const char* pszDesc, CGObjPC* pPC, BYTE byOperation, DWORD_PTR dw10,
                 DWORD_PTR dw14);
    // sub_467050 (description in edi, CharID in esi): the same for a CharID without a player
    // (nothing for CharID 0).
    void LogCharByID(const char* pszDesc, DWORD_PTR dwCharID, BYTE byOperation, DWORD_PTR dw10,
                     DWORD_PTR dw14);
    // sub_468A80 (character in ecx, other character in edx, the rest pushed): an _LogItem of a
    // player (nothing for others): the operation, the from / to slots, +64, the 64-bit value,
    // the item, a second object or value (its meaning depends on the operation, see
    // FillItemLog), the second 64-bit value (+70).
    void LogItem(CGObjChar* pChar, CGObjChar* pOther, BYTE byOperation, BYTE byFrom, BYTE byTo,
                 DWORD dw64, __int64 n68, CGItem* pItem, const void* pParam, __int64 n70);
    // sub_468BB0 (update in ecx): the _LogItem of an inventory / storage update (nothing
    // without both players +28 / +2C).
    void LogStorageUpdate(STORAGE_UPDATE* pUpdate);
    // sub_468D60 (operation in cl, player in edx, goods pushed): the _LogItem of open market
    // goods (0xA3 .. 0xA8; nothing for others than players).
    void LogOpenMarketGoods(BYTE byOperation, CGObjPC* pPC, openmarket_goods* pGoods);

    // sub_46B860 (fortress ID in edi, description in esi; operation, three values pushed): an
    // _LogSiegeFortress (nothing for fortress ID 0); overlap task 4.
    void LogSiegeFortress(DWORD dwFortressID, const char* pszDesc, BYTE byOperation, DWORD dw10,
                          DWORD dw14, DWORD dw18);
    // sub_46B980 (event ID in edi, description in esi; ProcessingNotifyMsg_CompletionAndReward):
    // an _LogServerEvent with the value 4 (nothing for event ID 0); overlap task 5.
    void LogServerEvent(DWORD dwEventID, const char* pszDesc);
    // sub_46BA90 (__stdcall, the strings by value; CGameSJ_* slots 5 / 7): an _LogSchedule;
    // overlap task 6. The job is taken from the pool before the record is built.
    void LogSchedule(std::string str08, DWORD dw24, std::string str28, DWORD dw44,
                     std::string str48);

    // sub_466E70 (character in ecx, string in esi): the trijob of slot 71.
    static void GetJobName(CGObjChar* pChar, std::string* pstrName);
    // sub_466EC0 (state in al, string in ecx): the murder state.
    static void GetMurderStateName(BYTE byState, std::string* pstrName);
    // sub_466F10 (player in edi, string in esi): the free battle team (+0x21EC).
    static void GetFreeBattleTeamName(CGObjPC* pPC, std::string* pstrName);
    // sub_468630 (string in ebx, object pushed): "region name(region ID) (x, z)" of the
    // object; nothing without its region (+0x128).
    static void FormatPosition(std::string* pstrPos, CGObj* pObj);
    // sub_468770 (operation out in eax, +1C out in ecx, kind in bl, operation pushed): the log
    // operation and the value of _LogItem +1C of a storage operation (both 0xFF when it has
    // none).
    static void GetStorageLogOperation(BYTE* pbyLogOp, BYTE* pby1C, BYTE byKind,
                                       BYTE byOperation);

private:
    // sub_468710 / sub_468A20 (__stdcall): a copy of the record goes to an AQ_LogWriter on
    // overlap task 2 / 3; the job goes back to its pool when the record has no ID or there is
    // no task.
    static bool PostCharLog(_LogChar* pLog);
    static bool PostItemLog(_LogItem* pLog);
    // sub_46B920 / sub_46BA30 (__stdcall): the same for the fortress (task 4) and server event
    // (task 5) records.
    static bool PostSiegeFortressLog(_LogSiegeFortress* pLog);
    static bool PostServerEventLog(_LogServerEvent* pLog);

    // The detail builders.
    // sub_467100 (record in ecx, description in edx, player pushed; 0x13cb bytes): the detail
    // text (+34) and the position (+18) of the operation (operations 9 .. 243).
    static void FillCharLog(_LogChar* pLog, const char* pszDesc, CGObjPC* pPC);
    // DB_Insert_Skill (0x469100, item in ecx, parameter in edx; record, character, object,
    // other character, value pushed; 0x1dce bytes): the item part of the record (operations
    // 10 .. 170); FALSE when nothing is to be logged. The parameter is an item, a value or a
    // record depending on the operation; the storage of the record (+1C) gives the items of
    // the from / to slots (+1E / +1F).
    static BOOL FillItemLog(CGItem* pItem, const void* pParam, _LogItem* pLog, CGObjChar* pChar,
                            CGObj* pObj, CGObjChar* pOther, DWORD dwValue);
    // sub_46B070 (record in ecx, goods in edx, player pushed): the goods text of the record.
    static BOOL FillOpenMarketLog(_LogItem* pLog, openmarket_goods* pGoods, CGObjPC* pPC);
    // The common end of sub_46B070: the text into +44 unless the record has one. TRUE.
    static BOOL FinishOpenMarketLog(_LogItem* pLog, const char* pszText);
    // sub_468F00 (item in eax, from slot item in ecx, to slot item in edi, parameter in ebx,
    // record pushed): the serial (+10 / +14) of the item the operation logs; both 0 for
    // operations without one.
    static void FillItemSerial(_LogItem* pLog, CGItem* pItem, CGItem* pFrom, CGItem* pTo,
                               CGItem* pParam);
    // sub_46B5C0 (from slot item in ecx, item in edx; text, operation, to slot item pushed): the
    // rent info of the logged item ("@...@") appended to the text; FALSE when it does not fit.
    static BOOL AppendRentInfo(CGItem* pFrom, CGItem* pItem, std::string* pstrText,
                               BYTE byOperation, CGItem* pTo);
};

C_ASSERT(sizeof(CLogBuilder) == 4);

#define g_pLogBuilder (CSingletonT<CLogBuilder>::ms_pInstance)

// 0x41CE40
inline CLogBuilder* GetSingleton_CLogBuilder()
{
    if (!g_pLogBuilder)
        BSAssertFail();
    return g_pLogBuilder;
}

// ---------------------------------------------------------------------------------------------
// Provided by GS19 / GS20 (CGObj): the position fields read by FormatPosition.


inline const Vector3* CGObj::GetPos()
{
    return &m_WorldContext.m_vPos;
}

// ---------------------------------------------------------------------------------------------
// The calls of FillCharLog / FillItemLog into the game objects. Defined by GS34 / GS36 (CGObj,
// CGObjChar, CGObjPC, CGObjCOS); the owners turn them into the class's virtuals.

class CReferenceData;

struct RefSiegeFortress;

// slot 59 (+0xEC)
inline const char* CGObj::GetName()
{
    return GObj_Cast(this)->GetCharName();
}


// sub_466D70 (storage in eax; FillItemLog, sub_4E73D0): +0x14 is set and +0x18 is not -1.
class CGStorage;

// ---------------------------------------------------------------------------------------------
// Provided by GS21 / GS34 / GS36 / GS80 (CGItem, CGObjPC): the calls of FillItemLog. The
// operations 100 .. 127 and 169 / 170 pass other objects as the item / parameter; their slots
// are declared as item slots here.

// Item fields: two 64-bit values (+0x160 / +0x168), a string (+0x170) and a WORD (+0x194).
// CGItem::ReadID64 / GetSerial64 / GetDropper (GItem.h), GetMaxDurability (GItemEquip.cpp).


// The player fields of the logs (the chest gold +0x1CA8, the guild chest gold +0x2000, the three
// DWORDs +0x2188, the tokens +0x22A4) are members of CGObjPC (GObjPC.h).
// The tokens of a player (+0x22A4): by token kind (6 brass .. 10 medal), 12-byte entries: the
// inventory slot, the item and its count (CGObjPC::GetTokens, GObjPC_Token.h).
struct GOBJPC_TOKEN
{
    int     nSlot;  // +0
    CGItem* pItem;  // +4
    int     nCount; // +8
};

typedef std::map<DWORD, std::vector<GOBJPC_TOKEN> > GObjPCTokenMap;
