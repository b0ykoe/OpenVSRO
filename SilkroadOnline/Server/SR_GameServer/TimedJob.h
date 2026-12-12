#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <string>

// TimedJob.h: CTimedJob (vftable 0xB04EEC, 15 slots, 0x14 bytes), the base of the timed jobs of
// a player or a pet (CTJ_CharParamKeeper, CTJ_CoolTimeKeeper, CTJ_NoneSkillExpDateJob, ...).
// The IDA function 0x650970 holds the destructor and the bodies of slots 6, 7 and 9.

class CMsg;

class CGObjChar;

class AQ_TimedJob;

class CTimedJobManager;

struct ITimedJobCommonData;

class CTimedJob
{
public:
    // sub_650930 (job in eax; the constructors of the CTJ_* jobs)
    CTimedJob();
    // 0x650970 (scalar deleting 0x650950): the vftable, then the body of slot 9 (0x650BA0).
    virtual ~CTimedJob();                                                   // 0

    // Slot 1 (0x650C90): the string is cleared; a record with an ID gets its update statement
    // (CDBRecord::BuildUpdate, -1). eax: that result, the record's ID 0 or the clear result.
    virtual INT_PTR BuildSaveQuery(std::string* pstrQuery);                 // 1
    // Slot 2 (0x650C20): the record (asserted, and asserted to have no ID yet) gets the ID.
    virtual void SetRecordID(int nID);                                      // 2
    // Slot 3 (0x650C50; CTimedJobManager::Init): the manager, the owner and the record are set
    // (the record asserted unset before), then slot 13. Returns 1.
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int nArg4);                                      // 3
    // Slots 4 / 5 (0x6500A0 / 0x6500B0): the record's TimeToKeep / Data1.
    virtual int GetTimeToKeep();                                            // 4
    virtual int GetData1();                                                 // 5
    // Slot 6 (0x650980): "{?=CALL _ADDTIMEDJOB (...)}" of the record into the string. FALSE
    // (asserted) for an owner that is no player or a failed format.
    virtual BOOL BuildInsertQuery(std::string* pstrQuery);                  // 6
    // Slot 7 (0x650AF0): "DELETE _TIMEDJOB WHERE ID = %d" of the record into the string. FALSE
    // (the first asserted) for an owner that is no player or a record without an ID.
    virtual BOOL BuildDeleteQuery(std::string* pstrQuery);                  // 7
    // Slot 8: the job runs fElapsed seconds; nonzero while it goes on.
    virtual int Update(float fElapsed) = 0;                                 // 8
    // Slot 9 (0x650BA0): the record goes back to its table (with a shard DB; a record without a
    // table is logged), the job leaves the kind vectors of its manager, the owner and the tick
    // are cleared: the cleanup of the destructor and of every ReturnToPool (slot 10).
    virtual void Clear();                                                   // 9
    // Slot 10 (__stdcall: the job pushed): the job goes back to the pool of its class.
    virtual void __stdcall ReturnToPool() = 0;                              // 10
    // Slot 11 (ReturnConst_0_6 0x559C70, shared code): 0.
    virtual int Slot11();                                                   // 11
    // Slot 12 (pure): starts the job. FALSE when it could not start (CTimedJobManager::AddJob
    // then gives the job back; CTimedJobManager::Start ignores it).
    virtual INT_PTR Start() = 0;                                               // 12
    // Slot 13 (nullsub_1 0x66B100): empty; the last step of Initialize (slot 3), after the
    // manager, the owner and the record are set (CTJ_PenaltyKeeper registers its PK state job).
    virtual void OnInitialized();                                           // 13
    // Slot 14 (empty in the base, 0x9371F0): a state of the owner changed (kind, value;
    // CTimedJobManagerForPC::OnPKStateChanged passes kind 7).
    virtual void OnOwnerStateChanged(int nKind, int nValue);                // 14

public:
    void*   m_pOwner;       // +04 the object whose slot 7 slot 6 calls
    void*   m_pRecord;      // +08 the record (ITimedJobCommonData*, CTimedJob::GetRecord)
    float   m_f0C;          // +0C
    CTimedJobManager* m_pPeer; // +10 the manager (its slot 7 allocates, slot 8 sends)

public:
    // Former free functions (R4b2, CTimedJob placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    ITimedJobCommonData* GetRecord();                       // rewrite helper
    // sub_655640 (__thiscall on the time to keep, now pushed; TJ_CharParamKeeper.cpp): the
    // seconds from now to the time to keep (a CTimeSpan of the difference, copied out).
    static int GetRemainSeconds(int nTimeToKeep, int nNow); // 0x655640
    // sub_650C00 (job in eax; formerly TimedJob_GetRecordID): slot 24 (GetID) of the record, 0
    // without a record.
    int GetRecordID();                                      // 0x650C00

    // sub_65FC60 (job in ecx, string in ebx; slot 6 of the pet jobs, CBuffCharacterStatusForPet
    // slot 5; TJ_SkillKeeperForPet.cpp): "{?=CALL _ADDTIMEDJOBFORPET (...)}" of the record (CharID,
    // category, job ID, TimeToKeep, Data1 .. Data8, Serial64) into the string. FALSE (asserted)
    // for no job, an owner that is no pet or a failed format.
    static BOOL BuildPetInsertQuery(CTimedJob* pJob, std::string* pstrQuery); // 0x65FC60
    // DB_Delete_TIMEDJOBFORPET (0x65FDC0; job in esi, string pushed; slot 7 of the pet jobs
    // through 0x660100): "DELETE _TIMEDJOBFORPET WHERE ID = %d" of the record ID into the
    // string. FALSE (asserted) for no job, an owner that is no pet or a failed format; FALSE
    // without a record ID.
    static BOOL BuildPetDeleteQuery(CTimedJob* pJob, std::string* pstrQuery); // 0x65FDC0
};

C_ASSERT(sizeof(CTimedJob) == 0x14);

// The record of a timed job (+8). R4b2: formerly TimedJob_GetRecord (AsyncQuery_TimedJob.h).
inline ITimedJobCommonData* CTimedJob::GetRecord()
{
    return (ITimedJobCommonData*)m_pRecord;
}

const int TIMED_JOB_KIND_COUNT = 17;

typedef std::list<std::string> TimedJobQueryList;
