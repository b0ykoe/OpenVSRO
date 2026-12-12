#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerFramework/ServerProcess.h"
#include "BSNet/ScheduledCallbacker.h"
#include "BSLib/SingletonT.h"

// A temporarily deleted character waiting for its permanent deletion (0x48 bytes).
class DeletedChar
{
public:
    DeletedChar()                  // 0x430bc0
    {
        pRecord = NULL;
    }
    ~DeletedChar();                // 0x430a80

    // DeletedCharEntry_SetRecord (0x430c20): asserts pRec, keeps it and its deletion time.
    void SetRecord(CInstanceDeletedChar* pRec);
    // DeletedCharEntry_ReleaseRecord (0x430c60): the record goes back to its table.
    void ReleaseRecord();
    // DeletedChar_GetKey18 (0x430cc0) / DeletedChar_GetField1C (0x430cb0): 0 without record.
    int GetCharID() const   { return pRecord ? pRecord->CharID : 0; }
    int GetJID() const      { return pRecord ? pRecord->UserJID : 0; }

    CInstanceDeletedChar*   pRecord;        // +00
    CDateTime               dtDeleted;      // +04
    std::string             strCharName;    // +2C  set by DeleteCharPermanently
};

C_ASSERT(FIELD_OFFSET(DeletedChar, strCharName) == 0x2C);
C_ASSERT(sizeof(DeletedChar) == 0x48);

enum
{
    SHARD_MAINTAINER_MSG    = 0x380E,

    DELETE_BUCKET_HOUR      = 0,    // due within the hour, checked every minute
    DELETE_BUCKET_DAY       = 1,    // due within the day, checked every hour
    DELETE_BUCKET_LATER     = 2,    // checked every day
    DELETE_BUCKET_COUNT     = 3,
};

typedef std::map<int, DeletedChar*> DeletedCharMap;

// Shard maintainer (runtime class 0x781b60, 0x40184 bytes): deletes temporarily deleted
// characters permanently 7 days after their deletion and restores them on request.
class CShardMaintainer : public ServerFramework::CServerProcessBase,
                         public CSingletonT<CShardMaintainer>
{
    BS_DECLARE_DYNCREATE(CShardMaintainer)                              // 0 (0x430d30, 0x430cd0)

public:
    CShardMaintainer();                                                 // 0x430d40
    virtual ~CShardMaintainer();                                        // 1 (0x430e80, 0x430e10)

    // 0x430fa0: handles the queue and drives the schedule until the stop flag is set.
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);               // 3
    // 0x430f50: the framework handlers and 0x380E.
    virtual void InitMsgHandlers();                                     // 6
    // 0x430f70: logs "CShardMaintainer::Unhandled Msg: 0x%x" with the opcode.
    virtual void OnUnhandledMsg(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                                ServerFramework::CMassiveMsg* pMassive);  // 9

    // 0x4310d0 (from CShardManager::vf11): loads _DeletedChar, deletes what is due and starts
    // the schedule.
    void LoadDeletedChars();

    // 0x4313e0: -1 due, otherwise the DELETE_BUCKET_* of the entry.
    int ClassifyRemainTime(DeletedChar* pEntry);
    // 0x431440 (every minute): deletes the due entries of the hour bucket.
    void ProcessExpiredBucket();
    // 0x431570 (every hour): moves day entries due within the hour to the hour bucket.
    void RebucketDayMap();
    // 0x431670 (every day): moves later entries due within the day to the day bucket.
    void RebucketHourMap();
    // 0x431770: deletes every entry of the delete list and frees it.
    void FlushDeleteList();
    // 0x431850: 0x380E {WORD 1, JID, CharID, error code, name} to the main process.
    void SendCharDeletedNotify(DeletedChar* pEntry, int nErrorCode);
    // 0x4319c0: _DeleteCharPermanently; 1 when it succeeded.
    int DeleteCharPermanently(int* pnErrorCode, DeletedChar* pEntry);

    // 0x431bf0: subtype 2 revive, 4 temporarily deleted.
    void OnMsg_380E(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                    ServerFramework::CMassiveMsg* pMassive);
    // 0x431c30: _ReviveChar and 0x380E {WORD 3, JID, CharID, BYTE 1 | BYTE 2 WORD code}.
    void OnReviveChar(CMsg* pMsg);
    // 0x431e10: takes the character out of the bucket that holds it.
    void RemoveFromDeleteBuckets(int nCharID);
    // 0x431ef0: a new entry for the record in the message (later bucket).
    void OnCharDeletedTemp(CMsg* pMsg);

private:
    DeletedChar* AllocEntry();
    void FreeEntry(DeletedChar* pEntry);

public:
    // +400B8 / +400B9: the CSingletonT base
    CChunkAllocatorST<DeletedChar>     m_EntryPool;        // +400BC
    CDateTime                               m_dtNow;            // +40118
    DeletedCharMap                          m_aBucket[DELETE_BUCKET_COUNT]; // +40140
    std::list<DeletedChar*>            m_listDelete;       // +40164
    CScheduledCallbacker<CShardMaintainer, DWORD> m_Schedule;        // +40170

public:
    // Former free functions (R4b, CShardMaintainer placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CShardMaintainer.
    // CShardMaintainer::GetRemainUntilPermanentDelete (0x430b00): time left until 7 days after
    // dtDeleted, 0 once that is past.
    // 0x430B00
    static CTimeSpan GetRemainUntilPermanentDelete(const CDateTime& dtNow,
                                                   const CDateTime& dtDeleted);
};

C_ASSERT(FIELD_OFFSET(CShardMaintainer, m_EntryPool) == BS_LAYOUT(0x400BC, 0x400B8));
C_ASSERT(FIELD_OFFSET(CShardMaintainer, m_dtNow) == BS_LAYOUT(0x40118, 0x40114));
C_ASSERT(FIELD_OFFSET(CShardMaintainer, m_aBucket) == BS_LAYOUT(0x40140, 0x4013C));
C_ASSERT(FIELD_OFFSET(CShardMaintainer, m_listDelete) == BS_LAYOUT(0x40164, 0x40160));
C_ASSERT(FIELD_OFFSET(CShardMaintainer, m_Schedule) == BS_LAYOUT(0x40170, 0x4016C));
C_ASSERT(sizeof(CShardMaintainer) == BS_LAYOUT(0x40184, 0x40180));

// 0x8A8914
#define g_pShardMaintainer (CSingletonT<CShardMaintainer>::ms_pInstance)

// The 8-byte member pointer of CShardMaintainer makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CShardMaintainer, DWORD> CShardMaintainerScheduler;
C_ASSERT(sizeof(CShardMaintainerScheduler::SCHEDULE) == 0x18);
