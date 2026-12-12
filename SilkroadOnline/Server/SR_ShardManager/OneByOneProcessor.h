#pragma once

#include <winsock2.h>
#include <windows.h>
#include <deque>
#include <map>

#include "BSLib/ChunkAllocator.h"
#include "ServerFramework/ServerProcess.h"
#include "BSLib/SingletonT.h"

// One-by-one processor (runtime class of 0x41c860, 0x40100 bytes): serialises the silk (cash)
// history requests of the game servers. 0x791F registers a job per 8-byte key; the jobs are
// started one at a time (0x631A relayed to the GlobalManager) and completed by the answer
// 0xB91F, a cancel (0xFF) or a 60 s timeout.

// Silk history request (GM_SILK_HISTORY_REQ) kept as job parameter (RTTI
// _HISTORY_FOR_BUYING_SILK_DATA, vftable 0x783518, 0x14 bytes, pooled).
#pragma pack(push, 4)
struct _HISTORY_FOR_BUYING_SILK_DATA
{
    // Inlined in the pool's AllocItemBlock (0x41e7c0); the in-use byte is left as it is.
    _HISTORY_FOR_BUYING_SILK_DATA()
    {
        dwJID = 0;
        qwKey = 0;
        by10 = 0;
        by11 = 0;
    }

    // _HISTORY_FOR_BUYING_SILK_DATA::vf00 (0x41c8d0): back to the pool ("why do you about to
    // delete already deleted !!!" when it is not taken).
    virtual void Release();                                                 // 0

    // The reset of Release / SilkHistoryDataPool_Free (0x41c8a0).
    void ResetForPool()
    {
        dwJID = 0;
        qwKey = 0;
        by10 = 0;
        by11 = 0;
    }

    DWORD               dwJID;          // +04
    unsigned __int64    qwKey;          // +08
    BYTE                by10;           // +10
    BYTE                by11;           // +11
    BYTE                m_bInUse;       // +12 taken from the pool

    // sSilkHistoryData_Write (0x41fbf0; OneByOneProcessor.cpp): the JID, the key (two DWORDs)
    // and the two BYTEs.
    void Write(CMsg* pMsg) const;

    // SilkHistoryDataPool_Alloc (0x41c870) / _Free (0x41c8a0)
    static CChunkAllocatorST<_HISTORY_FOR_BUYING_SILK_DATA> s_Pool;
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(_HISTORY_FOR_BUYING_SILK_DATA, qwKey) == 8);
C_ASSERT(FIELD_OFFSET(_HISTORY_FOR_BUYING_SILK_DATA, by11) == 0x11);
C_ASSERT(FIELD_OFFSET(_HISTORY_FOR_BUYING_SILK_DATA, m_bInUse) == 0x12);
C_ASSERT(sizeof(_HISTORY_FOR_BUYING_SILK_DATA) == 0x14);


enum
{
    ONE_BY_ONE_JOB_SILK_HISTORY = 1,
    ONE_BY_ONE_JOB_TYPE_COUNT   = 2,
    ONE_BY_ONE_JOB_TIMEOUT      = 60000,    // ms
};

// _JOB_DATA (vftable 0x7834ac, 0x28 bytes, pooled).
struct _JOB_DATA
{
public:
    // _JOB_DATA::ctor (0x41c790): type 1, the key, the parameter and the QPC time in ms. The
    // in-use byte is not set: RegisterJob copies the whole temporary over the pooled job, so
    // its in-use byte becomes the uninitialized one of the temporary.
    _JOB_DATA(const unsigned __int64& qwKey, _HISTORY_FOR_BUYING_SILK_DATA* pParam);
    // Inlined in the pool's AllocItemBlock (0x41eae0); +08 and +20 are left as they are.
    _JOB_DATA()
    {
        m_qwKey = 0;
        m_nType = 0;
        m_dw18 = 0;
        m_pParam = NULL;
    }

    // _JOB_DATA::vf00 (0x41c950): back to the pool ("why do you about to delete already
    // deleted !!!" when it is not taken).
    virtual void Release();                                                 // 0

    // The reset of Release / JobDataPool_Free (0x41c920): only the low DWORD of the key.
    void ResetForPool()
    {
        m_nType = 0;
        *(DWORD*)&m_qwKey = 0;
        m_dw18 = 0;
        m_pParam = NULL;
    }

public:
    BYTE                m_bInUse;       // +08 taken from the pool
    int                 m_nType;        // +0C
    unsigned __int64    m_qwKey;        // +10
    DWORD               m_dw18;         // +18
    _HISTORY_FOR_BUYING_SILK_DATA*   m_pParam;       // +1C
    unsigned __int64    m_qwStartMs;    // +20

    // OneByOneProcessor_PoolAlloc_41C910 / JobDataPool_Free (0x41c920)
    static CChunkAllocatorST<_JOB_DATA> s_Pool;
};

C_ASSERT(FIELD_OFFSET(_JOB_DATA, m_nType) == 0xC);
C_ASSERT(FIELD_OFFSET(_JOB_DATA, m_qwKey) == 0x10);
C_ASSERT(FIELD_OFFSET(_JOB_DATA, m_pParam) == 0x1C);
C_ASSERT(sizeof(_JOB_DATA) == 0x28);

// Milliseconds of QueryPerformanceCounter (Util_GetPerfFrequency 0x41fc50 keeps the frequency).
unsigned __int64 OneByOne_GetPerfMs();

class COneByOneProcessor : public ServerFramework::CServerProcessBase,
                           public CSingletonT<COneByOneProcessor>
{
    BS_DECLARE_DYNCREATE(COneByOneProcessor)                            // 0

public:
    // 8 bytes (function, this adjustment): the class has two bases.
    typedef void (COneByOneProcessor::*PFN_JOB)(_JOB_DATA* pJob);

    // OneByOneProcessorMain.cpp: ctor 0x41c990, Run 0x41cbf0, InitMsgHandlers 0x41cbc0,
    // OnMsg_B91F 0x41cdd0, vf09 0x41cd60.
    COneByOneProcessor();
    virtual ~COneByOneProcessor();                                      // 1 (0x41cb40)
    virtual DWORD Run(volatile LONG* pbStop, INT_PTR nIndex);               // 3
    virtual void InitMsgHandlers();                                     // 6
    // vf09 (0x41cd60): logs the opcode.
    virtual void OnUnhandledMsg(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                                ServerFramework::CMassiveMsg* pMassive);        // 9

    // 0x41cdd0: DWORD 1 -> OnCashResult_B91F.
    void OnMsg_B91F(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                    ServerFramework::CMassiveMsg* pMassive);

    // 0x41cd90: DWORD 1 -> OnCashRequest.
    void OnMsg_791F(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR dwContext,
                    ServerFramework::CMassiveMsg* pMassive);
    // 0x41ce10: {BYTE operation, request}: 0 registers, 0xFF cancels.
    void OnCashRequest(CMsg* pMsg);
    // 0x41cf10: {BYTE result, QWORD key}: completes the job and frees the processor.
    void OnCashResult_B91F(CMsg* pMsg);
    // 0x41cf90: completes the jobs older than 60 s.
    void CheckJobTimeouts();
    // 0x41d050: a job for a new key (queued); an existing key is ignored.
    void RegisterJob(const unsigned __int64& qwKey, _HISTORY_FOR_BUYING_SILK_DATA* pParam);
    // 0x41d0f0: runs the start handler of the job.
    void DispatchJob(const unsigned __int64& qwKey);
    // 0x41d160: runs the completion handler, frees the job and forgets the key.
    void CompleteJob(const unsigned __int64& qwKey);
    // 0x41d1f0: takes the next queued key (the pointer stays in the deque block).
    unsigned __int64* PopPendingKey();
    // 0x41d280: start handler of type 1: 0x631A to the GlobalManager, 0xB91F {1, 0xA1, key}
    // to the own queue when the relay fails.
    void StartSilkQuery_631A(_JOB_DATA* pJob);
    // 0x41d3b0: completion handler of type 1: the parameter goes back to its pool.
    void FreeJobParam(_JOB_DATA* pJob);

public:
    // +400B8 / +400B9: the CSingletonT base
    BOOL                                        m_bBusy;            // +400BC
    PFN_JOB                                     m_aStart[ONE_BY_ONE_JOB_TYPE_COUNT];    // +400C0
    PFN_JOB                                     m_aComplete[ONE_BY_ONE_JOB_TYPE_COUNT]; // +400D0
    std::map<unsigned __int64, _JOB_DATA*>       m_mapJob;           // +400E0
    std::deque<unsigned __int64>                m_deqPending;       // +400EC

public:
    // Former free functions (R4b, COneByOneProcessor placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no COneByOneProcessor.
    // CGlobalManager::PostToSlave (0x413e90, the code of the GlobalManager helper): pMsg into the
    // queue of the processor's task (the processor asserted, nothing without task).
    static void __stdcall PostMsg(CMsg* pMsg);              // 0x413E90
};

C_ASSERT(FIELD_OFFSET(COneByOneProcessor, m_bBusy) == BS_LAYOUT(0x400BC, 0x400B8));
C_ASSERT(FIELD_OFFSET(COneByOneProcessor, m_aStart) == 0x400C0);
C_ASSERT(FIELD_OFFSET(COneByOneProcessor, m_aComplete) == 0x400D0);
C_ASSERT(FIELD_OFFSET(COneByOneProcessor, m_mapJob) == 0x400E0);
C_ASSERT(FIELD_OFFSET(COneByOneProcessor, m_deqPending) == 0x400EC);
C_ASSERT(sizeof(COneByOneProcessor) == 0x40100);

// 0x8A890C
#define g_pOneByOneProcessor (CSingletonT<COneByOneProcessor>::ms_pInstance)

