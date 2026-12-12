#pragma once

#include <string>
#include "SR_GameServer/GObj.h"
#include <winsock2.h>
#include <windows.h>
#include "ServerFramework/OverlapJob.h"

class CGObjPC;

// The database jobs of the game server (AQ_*): the main process fills a job from its pool,
// posts it to an overlap task (CMainProcess::PostJobToTask calls OnPost first), the task runs
// Prepare and Execute on the database and the main process calls OnComplete or OnFail with the
// answer before the job goes back to its pool.
//
//     AQ_X* pJob = AQ_X::Alloc();
//     if (pJob->Init(...)) GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask);
//
// Every class declares AQ_JOB_PARTS(AQ_X), which supplies the per-class pool, ReturnToPool
// (vf03) and Prepare (the shared return-true stub 0x455eb0).

// The kind of a job (AQ_Base +0x20) as the constructors set it.
enum
{
    AQ_TYPE_NONE                = -1,
    AQ_TYPE_CHAR_DATA_LOADER    = 0,
    AQ_TYPE_ITEM_XCHANGER       = 2,
    AQ_TYPE_CHAR_DATA_SAVER     = 3,
    AQ_TYPE_SKILL_MANAGER       = 4, // set by Init, not by the constructor
    AQ_TYPE_COS_MANIPULATOR     = 5,
    AQ_TYPE_BRUTAL_QUERY        = 6,
    AQ_TYPE_QUEST_DATA_MANAGER  = 7,
    AQ_TYPE_GDB_SELECTOR        = 9,
    AQ_TYPE_TIMED_JOB           = 10, // also AQ_TimedJobForPet
    AQ_TYPE_GUILD_QUERY         = 11,
    AQ_TYPE_GAME_WORLD          = 12,
    AQ_TYPE_TRIJOB              = 13,
    AQ_TYPE_MUTATED_ITEM        = 14,
    AQ_TYPE_SIEGE               = 19,
    AQ_TYPE_TRAINING_CAMP_QUERY = 21,
    AQ_TYPE_WHISPER_BLOCKING    = 25,
    AQ_TYPE_AVATAR_SPECIAL      = 26,
    AQ_TYPE_ITEM_QUOTATION      = 27, // set by Init, not by the constructor
    AQ_TYPE_BIND_OPTION_WITH_ITEM = 29, // set by Init, not by the constructor
    AQ_TYPE_OPEN_MARKET         = 30,
    AQ_TYPE_COLLECTION_BOOK     = 31,
};

// The pool of a job class: AQ_JOB_POOL_DECL after the class in its header, AQ_JOB_POOL in its
// .cpp (the dynamic initializer names the pool after the class, e.g. 0x4396b0 / 0x439990
// "AQ_AvatarSpecial"; the exit function frees it).
// The DECL macros only declare a dummy name (the pool is a static member of the class);
// AQ_JOB_POOL in the .cpp defines the pool.
#define AQ_JOB_POOL_DECL(T) \
    extern int g_nAQJobPoolDecl_##T

#define AQ_JOB_POOL(T) \
    CChunkAllocatorST<T> T::s_Pool(NULL, 0, 500, #T)

// The same for a job class derived from another job class B.
#define AQ_JOB_POOL_DECL_EX(T, B) \
    extern int g_nAQJobPoolDecl_##T

#define AQ_JOB_POOL_EX(T, B) \
    CChunkAllocatorST<T> T::s_Pool(NULL, 0, 500, #T)

// The return-true stub 0x455eb0 in the OnComplete / OnFail slots of the jobs without an answer.
#define AQ_JOB_RETURN_TRUE(name) \
    virtual bool name() { return true; }

// AQ_Base (vftable 0xAE1110, 0x28 bytes).
class AQ_Base : public ServerFramework::COverlapJob_Local
{
public:
    // AQ_Base::ctor (0x439280)
    AQ_Base()
    {
        m_nType = AQ_TYPE_NONE;
    }
    // sub_439350 (deleting destructor vf00 0x4392e0): only the base destructors.
    virtual ~AQ_Base() {}                                                   // 0

    // Slot 9: before the job goes to an overlap task (CMainProcess::PostJobToTask); the jobs
    // of a player mark it busy (CGObjChar slot 342 with 1).
    virtual void OnPost() = 0;                                              // 9
    // Slot 10: the counterpart of OnPost (slot 342 with 0).
    virtual void OnUnpost() = 0;                                            // 10
    // Slot 11 (nullsub_4 0x9bf500, retn 4): the player of a job is set again
    // (AQ_StorageUpdater::vf11 0x45d940 overrides it).
    virtual void SetPlayer(CGObjPC* pPC) {}                                 // 11

    // The inlined start of every Init: the main task of the main process (sub_4393A0) owns
    // the job.
    void InitOwner();

public:
    int     m_nType;        // +20 AQ_TYPE_*
    DWORD   m_dw24;         // +24 not set by the constructors of this part
};

C_ASSERT(FIELD_OFFSET(AQ_Base, m_nType) == 0x20);

C_ASSERT(sizeof(AQ_Base) == 0x28);

// The per-class part of a job, declared in each job class (the originals have no class between
// a job and its base: the RTTI base list of AQ_AvatarSpecial is AQ_Base, COverlapJob_Local,
// COverlapJob; AQ_TimedJobForPet derives from AQ_TimedJob and has a pool of its own).
// - vf03 of every AQ class (AQ_AvatarSpecial::vf03 0x4393e0 and the others): a job with an ID
//   releases it (virtual ReleaseId) and goes back to the class pool.
// - vf05 ReturnConst_1 (0x455eb0): nothing to prepare.
// - Alloc: the pool object with an overlap job ID (sub_43D100: pool Alloc, then AcquireId).
// - s_Pool: CChunkAllocatorST_AQ_<class> (500 jobs per block, named after the class).
#define AQ_JOB_PARTS(T)                                                                     \
public:                                                                                     \
    virtual void ReturnToPool()  /* 3 */                                                    \
    {                                                                                       \
        if (this->m_dwID)                                                                   \
        {                                                                                   \
            this->ReleaseId();                                                              \
            s_Pool.Free(this);                                                              \
        }                                                                                   \
    }                                                                                       \
                                                                                            \
    virtual bool Prepare()  /* 5 */                                                         \
    {                                                                                       \
        return true;                                                                        \
    }                                                                                       \
                                                                                            \
    static T* Alloc()                                                                       \
    {                                                                                       \
        T* p = s_Pool.Alloc();                                                              \
        p->AcquireId();                                                                     \
        return p;                                                                           \
    }                                                                                       \
                                                                                            \
    static CChunkAllocatorST<T> s_Pool;

// The log records of the game server (RTTI _LogData and its five classes). Each one makes the
// statement of its log (vf00) and names the connection of the log session it runs on (+4, the
// kind). The member names are neutral where only the copy and reset code is known. Each
// constructor builds the strings and resets the record. None has a destructor of its own.
struct _LogData
{
public:
    // sub_43A940 (record in eax)
    _LogData()
    {
        m_nKind = -1;
    }

    // vf00 (pure in _LogData 0xAE12B8): the statement into *pstrQuery.
    virtual void MakeQuery(std::string* pstrQuery) = 0;                     // 0

public:
    int     m_nKind;        // +04 connection of the log session (-1 asserts)
};

// _LogChar (vftable 0xAE12C0, 0x50 bytes), kind 0.
struct _LogChar : public _LogData
{
public:
    // _LogChar::ctor (0x43a2d0, record on the stack)
    _LogChar();
    // _LogChar::vf00 (0x43a350): _ADDLOGCHAR.
    virtual void MakeQuery(std::string* pstrQuery);

    // sub_43A950 (record in esi)
    void Reset();
    // sub_43AED0 (source in eax, record in esi)
    void Assign(const _LogChar& src);

public:
    DWORD           m_dwCharID;     // +08 (0: Init fails)
    BYTE            m_byOperation;  // +0C
    DWORD_PTR       m_dwData1;      // +10
    DWORD_PTR       m_dwData2;      // +14
    std::string     m_strPos;       // +18
    std::string     m_strDesc;      // +34
};

C_ASSERT(sizeof(_LogChar) == 0x50);

// _LogItem (vftable 0xAE12D0, 0x80 bytes), kind 1.
struct _LogItem : public _LogData
{
public:
    // _LogItem::ctor (0x43a510, record on the stack)
    _LogItem();
    // _LogItem::vf00 (0x43a590): _ADDLOGITEM; +10/+14 and +20/+24 are its two %I64d values.
    virtual void MakeQuery(std::string* pstrQuery);

    // sub_43A9A0 (record in esi): +70 is not reset.
    void Reset();
    // sub_43AF80 (source in edi, record in esi)
    void Assign(const _LogItem& src);

public:
    DWORD           m_dwCharID;     // +08 (0: Init fails)
    DWORD           m_dwRefItemID;  // +0C
    DWORD           m_dwSerialLow;  // +10
    DWORD           m_dwSerialHigh; // +14
    DWORD_PTR       m_dwData;       // +18
    BYTE            m_abyStorageOpFromTo[4]; // +1C
    DWORD           m_dwGoldLow;    // +20
    DWORD           m_dwGoldHigh;   // +24
    std::string     m_strPos;       // +28
    std::string     m_strDesc;      // +44
    DWORD           m_dwOwnerCharID; // +60
    DWORD           m_dw64;         // +64
    __int64         m_n68;          // +68
    __int64         m_n70;          // +70
    DWORD           m_dw78;         // +78 0xFF after Reset
};

C_ASSERT(FIELD_OFFSET(_LogItem, m_strPos) == 0x28);

C_ASSERT(FIELD_OFFSET(_LogItem, m_dwOwnerCharID) == 0x60);

C_ASSERT(FIELD_OFFSET(_LogItem, m_dw78) == 0x78);

C_ASSERT(sizeof(_LogItem) == 0x80);

// _LogSiegeFortress (vftable 0xAE12C8, 0x38 bytes), kind 4.
struct _LogSiegeFortress : public _LogData
{
public:
    // _LogSiegeFortress::ctor (0x43a400, record on the stack)
    _LogSiegeFortress();
    // _LogSiegeFortress::vf00 (0x43a470): _ADDLOGSIEGEFORTRESS.
    virtual void MakeQuery(std::string* pstrQuery);

    // j_STL_string_clear (0x43A980, record in eax)
    void Reset();

public:
    DWORD           m_dwFortressID; // +08 (0: Init fails)
    BYTE            m_byOperation;  // +0C
    DWORD           m_dw10;         // +10
    DWORD           m_dw14;         // +14
    DWORD           m_dw18;         // +18
    std::string     m_strDesc;      // +1C
};

C_ASSERT(sizeof(_LogSiegeFortress) == 0x38);

// _LogServerEvent (vftable 0xAE12D8, 0x2C bytes), kind 5.
struct _LogServerEvent : public _LogData
{
public:
    // _LogServerEvent::ctor (0x43a660, record on the stack)
    _LogServerEvent();
    // _LogServerEvent::vf00 (0x43a6d0): _AddLogServerEvent.
    virtual void MakeQuery(std::string* pstrQuery);

    // j_STL_string_clear_2 (0x43AA00, record in eax)
    void Reset();

public:
    DWORD           m_dwEventID;    // +08 (0: Init fails)
    BYTE            m_byType;       // +0C
    std::string     m_strDesc;      // +10
};

C_ASSERT(sizeof(_LogServerEvent) == 0x2C);

// _LogSchedule (vftable 0xAE12E0, 0x64 bytes), kind 6.
struct _LogSchedule : public _LogData
{
public:
    // _LogSchedule::ctor (0x43a760, record on the stack)
    _LogSchedule();
    // _LogSchedule::vf00 (0x43a7f0): _AddLogSchedule with the current local time.
    virtual void MakeQuery(std::string* pstrQuery);

    // sub_43AA20 (record in esi)
    void Reset();
    // sub_43B190 (source in eax, record in esi)
    void Assign(const _LogSchedule& src);

public:
    std::string     m_strModule;    // +08
    DWORD           m_dwServerID;   // +24
    std::string     m_strDefine;    // +28
    DWORD           m_dwScheduleID; // +44
    std::string     m_strState;     // +48
};

C_ASSERT(sizeof(_LogSchedule) == 0x64);

// AQ_LogWriter (vftable 0xAE12E8, 0x1C8 bytes): writes one log record to the log database.
// The constructor leaves the kind of the job at -1.
class AQ_LogWriter : public AQ_Base
{
    AQ_JOB_PARTS(AQ_LogWriter)
public:
    // AQ_LogWriter::ctor (0x43aa60)
    AQ_LogWriter();
    // sub_43ADD0 (deleting vf00 0x43ba80)
    virtual ~AQ_LogWriter() {}                                              // 0

    // AQ_LogWriter::vf02 (0x43b1e0): the fortress and schedule records are not reset.
    virtual void ReleaseId();                                               // 2
    // AQ_LogWriter::vf06 (0x43b220): the statement of the record on the connection of its
    // kind of the log session.
    virtual bool Execute();                                                 // 6
    AQ_JOB_RETURN_TRUE(OnComplete)                                          // 7
    AQ_JOB_RETURN_TRUE(OnFail)                                              // 8
    // nullsub_1 (0x66b100)
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // sub_43AE70 (job in edi), sub_43AF20 (job in ebx, source in edi), sub_43B020 (source in
    // eax, job in ebx), sub_43B0B0 (the same), sub_43B130 (job in edi): the owner task and a
    // copy of the record, which becomes the one to write; false when its ID (+8) is 0 (the
    // schedule always succeeds).
    bool InitChar(const _LogChar& log);
    bool InitItem(const _LogItem& log);
    bool InitSiegeFortress(const _LogSiegeFortress& log);
    bool InitServerEvent(const _LogServerEvent& log);
    bool InitSchedule(const _LogSchedule& log);

public:
    _LogChar            m_LogChar;          // +028
    _LogItem            m_LogItem;          // +078
    _LogSiegeFortress   m_LogFortress;      // +0F8
    _LogServerEvent     m_LogServerEvent;   // +130
    _LogSchedule        m_LogSchedule;      // +15C
    _LogData*           m_pLog;             // +1C0 the record to write
};

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_LogChar) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_LogItem) == 0x78);

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_LogFortress) == 0xF8);

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_LogServerEvent) == 0x130);

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_LogSchedule) == 0x15C);

C_ASSERT(FIELD_OFFSET(AQ_LogWriter, m_pLog) == 0x1C0);

C_ASSERT(sizeof(AQ_LogWriter) == 0x1C8);

AQ_JOB_POOL_DECL(AQ_LogWriter);

class CDBRecord;

class CGItem;

// AQ_AvatarSpecial (vftable 0xAE1144, 0x54 bytes): writes the changed columns of a record of a
// player's item (CGItemEquip slot 325, CGItemExpendable slot 309) as one UPDATE statement.
class AQ_AvatarSpecial : public AQ_Base
{
    AQ_JOB_PARTS(AQ_AvatarSpecial)
public:
    // AQ_AvatarSpecial::ctor (0x439400)
    AQ_AvatarSpecial();
    // AQ_AvatarSpecial::dtor (0x439480, deleting vf00 0x439df0)
    virtual ~AQ_AvatarSpecial();                                            // 0

    // AQ_AvatarSpecial::vf02 (0x439500)
    virtual void ReleaseId();                                               // 2
    // sub_4395C0 (shared with AQ_MutatedItem slot 6): runs the statement on the shard
    // database.
    virtual bool Execute();                                                 // 6
    // sub_44E310 / sub_44E340 (shared with AQ_WhisperBlockingJob): the player of the JID gets
    // the answer (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // AQ_AvatarSpecial::vf09 (0x439640): the player is busy (slot 342 with 1).
    virtual void OnPost();                                                  // 9
    // sub_44E390 (shared with AQ_TimedJob, AQ_TimedJobForPet, AQ_WhisperBlockingJob): the
    // player of the JID is free again (slot 342 with 0).
    virtual void OnUnpost();                                                // 10

    // sub_439520 (job in eax, __stdcall): the owner task, the UPDATE of the record (all dirty
    // groups), the values; FALSE (only the owner set) when there is nothing to update.
    BOOL Init(DWORD dwJID, CDBRecord* pRecord, DWORD dw2C, CGItem* pItem);
    // sub_439670 (job in eax; DB_Insert_Skill): slot 1 of the item, 0 without one.
    DWORD GetItemRefObjID();
    // sub_439690 (job in eax; sub_468F00): slot 319 of the item, 0 without one.
    __int64 GetItemSerial();

private:
    // sub_439590 (job in edi): the UPDATE text of the record; FALSE when it cannot be built or
    // is empty.
    BOOL BuildQuery(CDBRecord* pRecord);

public:
    BYTE            m_byOp;         // +28 0x10 after Init
    BYTE            m_ab29[3];      // +29
    DWORD           m_dw2C;         // +2C
    DWORD           m_dwJID;        // +30 the player
    std::string     m_strQuery;     // +34
    CGItem*         m_pItem;        // +50
};

C_ASSERT(FIELD_OFFSET(AQ_AvatarSpecial, m_byOp) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_AvatarSpecial, m_dwJID) == 0x30);

C_ASSERT(FIELD_OFFSET(AQ_AvatarSpecial, m_strQuery) == 0x34);

C_ASSERT(FIELD_OFFSET(AQ_AvatarSpecial, m_pItem) == 0x50);

C_ASSERT(sizeof(AQ_AvatarSpecial) == 0x54);

AQ_JOB_POOL_DECL(AQ_AvatarSpecial);

// ---------------------------------------------------------------------------------------------
// Provided by the item part (CGItem): the virtual slots the job calls.

