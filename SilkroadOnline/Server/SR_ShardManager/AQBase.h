#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "BSLib/DB/DBQuery.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/OverlapJob.h"

// Admin query jobs (AQ_*): requests of the service manager console (SMC) that the main process
// reads from a relayed message, runs on the overlap task and answers with a massive message
// (opcode 0x80xx) through the main process.
//
//     job = AQ_X::Alloc();
//     if (!job->ReadRequest(pMsg, dwRelayID)) job->OnInitFailed(opcode);   // answers the error
//     else main process: SendOverlapJob(job)                               // Execute, OnComplete
//
// Every AQ class declares AQ_JOB_PARTS(AQ_X), which supplies the parts that only differ by the
// class: the object pool, ReturnToPool (the per-class vf03) and Prepare.

enum
{
    AQ_RESULT_OK                = 1,
    AQ_RESULT_FAILED            = 2,    // default; no shard DB
    AQ_RESULT_NOT_FOUND         = 4,
    AQ_RESULT_INJECTION         = 5,
    AQ_RESULT_NO_CHAR           = 6,    // no character of the name
    AQ_RESULT_NO_ROW            = 7,
    AQ_RESULT_NO_SESSION        = 8,
    AQ_RESULT_NO_RELAY          = 9,
    AQ_RESULT_UNKNOWN_LOG       = 10,
    AQ_RESULT_UNKNOWN_TARGET    = 11,
    AQ_RESULT_UNKNOWN_ITEM_TARGET = 12,
};

// AQ_Base (vftable 0x780754, 0x50 bytes).
class AQ_Base : public ServerFramework::COverlapJob_Local
{
public:
    AQ_Base();                                                          // 0x401000
    virtual ~AQ_Base();                                                 // 0 (0x401080, 0x401110)

    // 0x4865d0: releases the ID and resets the request (result 2, no session, no response).
    virtual void ReleaseId();                                           // 2
    // Slot 5 is pure in AQ_Base; see AQ_JOB_PARTS (Prepare).
    // 0x4866e0: sends the response to the console through the main process.
    virtual bool OnComplete();                                          // 7
    // 0x486730: appends {BYTE 2, BYTE result} and sends the response.
    virtual bool OnFail();                                              // 8
    // 0x486600: owner task, session, relay ID, request ID and operator text of the request.
    virtual bool ReadRequest(CMsg* pMsg, DWORD dwRelayID);              // 9
    // 0x4867a0: answers "Failed to Init" with opcode wOpcode.
    virtual bool OnInitFailed(WORD wOpcode);                            // 10

    // 0x4866b0: a new response with opcode wOpcode (asserts that there is none yet).
    void BeginResponse(WORD wOpcode);

public:
    BYTE                            m_byResult;     // +20  AQ_RESULT_*
    DWORD                           m_dwSessionID;  // +24
    DWORD                           m_dwRelayID;    // +28
    DWORD                           m_dwRequestID;  // +2C
    std::string                     m_strOperator;  // +30
    ServerFramework::CMassiveMsg*   m_pResponse;    // +4C
};

C_ASSERT(FIELD_OFFSET(AQ_Base, m_byResult) == 0x20);
C_ASSERT(FIELD_OFFSET(AQ_Base, m_dwRequestID) == 0x2C);
C_ASSERT(FIELD_OFFSET(AQ_Base, m_strOperator) == 0x30);
C_ASSERT(FIELD_OFFSET(AQ_Base, m_pResponse) == 0x4C);
C_ASSERT(sizeof(AQ_Base) == 0x50);

// The strings of the responses go as {WORD length, chars} through CMassiveMsg::WriteString (the
// inlined writer, also CASChat_Helper_40B650 for a std::string).

// The per-class part of an admin query job. TBase is AQ_Base, or COverlapJob_Local for the
// jobs without a console response (AQ_CharDataEditor2).
// The name of the class pool (CChunkAllocatorST_AQ_<class>::InitTypeName, e.g. 0x401f10 /
// 0x465a30): the class name.
template <class T> struct AQPoolName;
#define AQ_POOL_NAME(T)                                                     \
    class T;                                                                \
    template <> struct AQPoolName<T>                                        \
    {                                                                       \
        static const char* Get() { return #T; }                             \
    };
AQ_POOL_NAME(AQ_SiegeDataUpdater)
AQ_POOL_NAME(AQ_AssociationReputation)
AQ_POOL_NAME(AQ_CharDataEditor)
AQ_POOL_NAME(AQ_CharDataEditor2)
AQ_POOL_NAME(AQ_CharDataSelector)
AQ_POOL_NAME(AQ_LogSelector)
AQ_POOL_NAME(AQ_ScheduleInit)
AQ_POOL_NAME(AQ_ScheduleDefine)
AQ_POOL_NAME(AQ_ScheduleChange)
AQ_POOL_NAME(AQ_ScheduleLog)
AQ_POOL_NAME(AQ_ScheduleInsertLog)
AQ_POOL_NAME(AQ_StandardShardScheduleInfo)
AQ_POOL_NAME(AQ_ScheduleChangeStandardShard)
AQ_POOL_NAME(AQ_ServerEvent)
AQ_POOL_NAME(AQ_ServerEventLog)
AQ_POOL_NAME(AQ_SiegeDataSelector)
AQ_POOL_NAME(AQ_SiegeLogSelector)
AQ_POOL_NAME(AQ_Statistics)
AQ_POOL_NAME(AQ_TrijobRanking)
AQ_POOL_NAME(AQ_UserDataSelector)
#undef AQ_POOL_NAME

// The pool of a job class: CChunkAllocatorST_AQ_<class> (500 jobs per block, named after the
// class), one per class (a static object of each instance of this holder).
template <class T>
struct AQPool
{
    static CChunkAllocatorST<T> s_Pool;
};

template <class T>
CChunkAllocatorST<T> AQPool<T>::s_Pool(NULL, 0, 500, AQPoolName<T>::Get());

// The per-class part of a job, declared in each job class (the originals have no class between
// a job and its base: the RTTI base list of e.g. AQ_CharDataSelector is AQ_Base,
// COverlapJob_Local, COverlapJob).
// - vf03 of every AQ class: jobs with an ID release it (virtual ReleaseId) and go back to the
//   class pool.
// - vf05 0x69bb10 (shared by the AQ classes): nothing to prepare.
// - Alloc: the pool object with an overlap job ID.
#define AQ_JOB_PARTS(T)                                                                     \
public:                                                                                     \
    virtual void ReturnToPool()  /* 3 */                                                    \
    {                                                                                       \
        if (this->m_dwID)                                                                   \
        {                                                                                   \
            this->ReleaseId();                                                              \
            AQPool<T>::s_Pool.Free(static_cast<T*>(this));                                  \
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
        T* p = AQPool<T>::s_Pool.Alloc();                                                   \
        p->AcquireId();                                                                     \
        return p;                                                                           \
    }

// The CDBQuery of the August 2011 build is 0x2828 bytes: the statement jobs keep the row
// buffer at +0x2818 / +0x281C (m_dwParam / m_pUserData of CDBQuery), the connection index at
// +0x2820 and a "no row yet" flag at +0x2824 that their row trigger clears on the first row.
struct AQ_DBQuery : public CDBQuery
{
    DWORD   m_bNoRow;       // +2824

    // The inlined setup of the statement jobs: memset 0x2828, session of the shard DB, the
    // trigger, connection nSession, the row buffer and m_bNoRow = 1.
    void Setup(ServerFramework::CTrigger* pTrigger, int nSession);
    void SetRow(void* pRow, int nRowSize)
    {
        m_dwParam = (DWORD_PTR)pRow;
        m_pUserData = (void*)(INT_PTR)nRowSize;
    }

    // The part of every row trigger before a row is fetched: the row buffer is cleared.
    void ResetRowBuffer()
    {
        INT_PTR nSize = (INT_PTR)m_pUserData;
        BYTE* pRow = (BYTE*)m_dwParam;
        m_pBuffer = pRow;
        m_nRowSize = (int)nSize;
        m_nBufferSize = (int)nSize;
        memset(pRow, 0, nSize);
    }
};

C_ASSERT(sizeof(AQ_DBQuery) == 0x2828);

// Row trigger of the statement jobs (AQ_Statistics_TriggerWriteRow and the like): each row
// goes to pMsg as {BYTE 1, row bytes}; before the first row pJob->WriteRowHeader(pMsg) runs.
// Always 1 (keep reading).
template <class T>
int AQ_WriteQueryRow(T* pJob, ServerFramework::CMassiveMsg* pMsg, DWORD_PTR dwQuery)
{
    AQ_DBQuery* pQuery = (AQ_DBQuery*)dwQuery;
    BYTE byRow = 1;
    if (pQuery->m_bRowFetched)
    {
        pMsg->Write(&byRow, 1);
        pMsg->Write(pQuery->m_pBuffer, (int)(INT_PTR)pQuery->m_pUserData);
        return 1;
    }
    if (pQuery->m_bNoRow)
    {
        pQuery->m_bNoRow = 0;
        pJob->WriteRowHeader(pMsg);
    }
    pQuery->ResetRowBuffer();
    return 1;
}
