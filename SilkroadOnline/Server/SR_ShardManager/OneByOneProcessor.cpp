#include "SR_ShardManager/OneByOneProcessor.h"

#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/QueMT.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerFramework.h"
#include "ServerCommon/PoolObject.h"
#include "SR_ShardManager/ShardExtern.h"

using ServerFramework::CServerProcessBase;

enum
{
    ONE_BY_ONE_MSG_REQUEST      = 0x791F,
    ONE_BY_ONE_MSG_RESULT       = 0xB91F,
    SILK_HISTORY_QUERY          = 0x631A,

    CASH_OP_REGISTER            = 0,
    CASH_OP_CANCEL              = 0xFF,

    SILK_QUERY_RELAY_FAILED     = 0xA1,
};

CChunkAllocatorST<_JOB_DATA> _JOB_DATA::s_Pool;
CChunkAllocatorST<_HISTORY_FOR_BUYING_SILK_DATA> _HISTORY_FOR_BUYING_SILK_DATA::s_Pool;

void _HISTORY_FOR_BUYING_SILK_DATA::Release()
{
    PoolObject_Release(this, "_HISTORY_FOR_BUYING_SILK_DATA");
}

// sSilkHistoryData_Write
void _HISTORY_FOR_BUYING_SILK_DATA::Write(CMsg* pMsg) const
{
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteBytes(&qwKey, 8);
    pMsg->WriteBytes(&by10, 1);
    pMsg->WriteBytes(&by11, 1);
}

unsigned __int64 OneByOne_GetPerfMs()
{
    static LARGE_INTEGER s_liFrequency;
    static bool s_bFrequency = false;
    if (!s_bFrequency)
    {
        s_bFrequency = true;
        QueryPerformanceFrequency(&s_liFrequency);
    }
    LARGE_INTEGER liCount;
    QueryPerformanceCounter(&liCount);
    return (unsigned __int64)((double)liCount.QuadPart / (double)s_liFrequency.QuadPart * 1000.0);
}

_JOB_DATA::_JOB_DATA(const unsigned __int64& qwKey, _HISTORY_FOR_BUYING_SILK_DATA* pParam)
{
    m_qwKey = 0;
    m_nType = ONE_BY_ONE_JOB_SILK_HISTORY;
    m_qwKey = qwKey;
    m_dw18 = 0;
    m_pParam = pParam;
    m_qwStartMs = OneByOne_GetPerfMs();
}

void _JOB_DATA::Release()
{
    PoolObject_Release(this, "_JOB_DATA");
}

// -------------------------------------------------------------------------------------------

COneByOneProcessor::~COneByOneProcessor()
{
}

void COneByOneProcessor::OnMsg_791F(CMsg* pMsg, DWORD, DWORD_PTR, ServerFramework::CMassiveMsg*)
{
    DWORD dwType;
    *pMsg >> dwType;
    if (dwType == 1)
        OnCashRequest(pMsg);
}

void COneByOneProcessor::OnCashRequest(CMsg* pMsg)
{
    BYTE byOperation = 0;
    DWORD dwJID = 0;
    unsigned __int64 qwKey = 0;
    BYTE by10 = 0;
    BYTE by11 = 0;
    *pMsg >> byOperation;
    // CMsg::Read_GM_SILK_HISTORY_REQ
    *pMsg >> dwJID >> qwKey >> by10 >> by11;

    if (byOperation == CASH_OP_REGISTER)
    {
        _HISTORY_FOR_BUYING_SILK_DATA* pData = PoolObject_Alloc<_HISTORY_FOR_BUYING_SILK_DATA>();
        pData->dwJID = dwJID;
        pData->by10 = by10;
        pData->qwKey = qwKey;
        pData->by11 = by11;
        unsigned __int64 qwJobKey = qwKey;
        RegisterJob(qwJobKey, pData);
    }
    else if (byOperation == CASH_OP_CANCEL)
    {
        unsigned __int64 qwJobKey = qwKey;
        CompleteJob(qwJobKey);
    }
    else
    {
        LogPrintf(0x2000000, "UnRegistered Operation was detected!! (%d)", byOperation);
    }
}

void COneByOneProcessor::OnCashResult_B91F(CMsg* pMsg)
{
    BYTE byResult;
    unsigned __int64 qwKey = 0;
    *pMsg >> byResult;
    *pMsg >> qwKey;
    CompleteJob(qwKey);
    m_bBusy = FALSE;
}

void COneByOneProcessor::CheckJobTimeouts()
{
    std::map<unsigned __int64, _JOB_DATA*>::iterator it = m_mapJob.begin();
    while (it != m_mapJob.end())
    {
        _JOB_DATA* pJob = it->second;
        unsigned __int64 qwAge = OneByOne_GetPerfMs() - pJob->m_qwStartMs;
        // CompleteJob erases the job's node: the loop steps on first (the original steps from
        // the erased node).
        ++it;
        if (qwAge > ONE_BY_ONE_JOB_TIMEOUT)
            CompleteJob(pJob->m_qwKey);
    }
}

void COneByOneProcessor::RegisterJob(const unsigned __int64& qwKey, _HISTORY_FOR_BUYING_SILK_DATA* pParam)
{
    if (m_mapJob.find(qwKey) != m_mapJob.end())
    {
        // The parameter of a repeated key goes back to its pool (the original keeps it).
        PoolObject_FreePtr(pParam);
        return;
    }
    _JOB_DATA* pJob = PoolObject_Alloc<_JOB_DATA>();
    *pJob = _JOB_DATA(qwKey, pParam);
    m_mapJob.insert(std::map<unsigned __int64, _JOB_DATA*>::value_type(qwKey, pJob));
    m_deqPending.push_back(qwKey);
}

void COneByOneProcessor::DispatchJob(const unsigned __int64& qwKey)
{
    // An unknown key dereferences end() (the checked iterator throws).
    _JOB_DATA* pJob = m_mapJob.find(qwKey)->second;
    (this->*m_aStart[pJob->m_nType])(pJob);
}

void COneByOneProcessor::CompleteJob(const unsigned __int64& qwKey)
{
    std::map<unsigned __int64, _JOB_DATA*>::iterator it = m_mapJob.find(qwKey);
    if (it == m_mapJob.end())
        return;
    _JOB_DATA* pJob = it->second;
    if (pJob->m_nType)
    {
        (this->*m_aComplete[pJob->m_nType])(pJob);
    }
    PoolObject_FreePtr(pJob);
    m_mapJob.erase(qwKey);
}

unsigned __int64* COneByOneProcessor::PopPendingKey()
{
    unsigned __int64* pKey = &m_deqPending.front();
    m_deqPending.pop_front();
    return pKey;
}

void COneByOneProcessor::StartSilkQuery_631A(_JOB_DATA* pJob)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(SILK_HISTORY_QUERY);
    DWORD dwOne = 1;
    pMsg->WriteBytes(&dwOne, 4);
    // The body ID of this server (the first WORD of g_pSelfBody 0x8588B4; the GlobalManager
    // answers to that body).
    pMsg->WriteBytes(&g_pSelfBody->wID, 2);
    pJob->m_pParam->Write(pMsg);

    // BUG(SM-305): in the divisions of group 3 the request is neither sent nor released.
    if (SelfDivision_IsInGroup3() == 1)
        return;

    if (!g_pMainProcess)
        BSAssertFail();
    if (ServerFramework::RelayMsgToBody_6008(g_pMainProcess, pMsg,
                                             g_pSelfBody->pDivision->wGlobalManagerID, 0, 0,
                                             (DWORD_PTR)pJob))
    {
        return;
    }

    CMsg* pResult = g_pBSNet->AllocMsg(FALSE);
    pResult->SetOpcode(ONE_BY_ONE_MSG_RESULT);
    DWORD dwType = 1;
    BYTE byResult = SILK_QUERY_RELAY_FAILED;
    pResult->WriteBytes(&dwType, 4);
    pResult->WriteBytes(&byResult, 1);
    pResult->WriteBytes(&pJob->m_qwKey, 8);
    CTask* pTask = (CTask*)GetOwner();
    pTask->m_pQueue->Push(pResult);
}

void COneByOneProcessor::FreeJobParam(_JOB_DATA* pJob)
{
    if (!pJob || !pJob->m_pParam)
        return;
    _HISTORY_FOR_BUYING_SILK_DATA* pParam = pJob->m_pParam;
    PoolObject_FreePtr(pParam);
}
