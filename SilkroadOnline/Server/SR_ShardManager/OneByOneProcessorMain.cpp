// COneByOneProcessor: the construction, the thread loop and the message handlers (the jobs are
// in OneByOneProcessor.cpp).

#include "SR_ShardManager/OneByOneProcessor.h"

#include "BSLib/BSDebug.h"
#include "BSLib/thread/Task.h"
#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerDataExtern.h"

using ServerFramework::CServerProcessBase;
using ServerFramework::CMassiveMsg;

extern IBSNet* g_pBSNet;

enum
{
    ONE_BY_ONE_MSG_REQUEST  = 0x791F,
    ONE_BY_ONE_MSG_RESULT   = 0xB91F,
};

// COneByOneProcessor::CreateObject (0x41c800) / GetRuntimeClass (0x41c860)
BS_IMPLEMENT_DYNCREATE(COneByOneProcessor, &CServerProcessBase::classCServerProcessBase)

COneByOneProcessor::COneByOneProcessor()
{
    m_bBusy = FALSE;
    m_mapJob.clear();
    m_aStart[ONE_BY_ONE_JOB_SILK_HISTORY] = &COneByOneProcessor::StartSilkQuery_631A;
    m_aComplete[ONE_BY_ONE_JOB_SILK_HISTORY] = &COneByOneProcessor::FreeJobParam;
}

// vf03: the queued messages, the job timeouts and the next pending job every 10 ms; a failing
// queue ends the thread.
DWORD COneByOneProcessor::Run(volatile LONG* pbStop, INT_PTR nIndex)
{
    if (*pbStop)
        return 0;
    GetTickCount();
    if (!*pbStop)
    {
        BOOL bQuit;
        do
        {
            CTask* pTask = (CTask*)m_pOwner;
            CMsg* pMsg = NULL;
            bQuit = FALSE;
            if (!pTask->m_pQueue)
                BSAssertFail();
            LONG nCount = pTask->m_pQueue->GetSize();
            if (nCount)
            {
                LONG i = 0;
                for (;;)
                {
                    if (pTask->m_pQueue->Pop(&pMsg, 1, FALSE) != 1)
                    {
                        bQuit = TRUE;
                        break;
                    }
                    if (pMsg)
                    {
                        if (!nIndex)
                            BSAssertFail();
                        pMsg->m_pOwner = (void*)nIndex;
                        Dispatch(pMsg, 0, 0, NULL);
                        ServerFramework::CheckMsgFullyConsumed(pMsg);
                        g_pBSNet->ReleaseMsg(pMsg);
                    }
                    if (++i >= nCount)
                        break;
                }
            }
            CheckJobTimeouts();
            if (!m_bBusy && m_deqPending.size())
            {
                m_bBusy = TRUE;
                unsigned __int64 qwKey = *PopPendingKey();
                DispatchJob(qwKey);
            }
            Sleep(10);
        }
        while (bQuit != TRUE && !*pbStop);
    }
    LogPrintf(0x2000001, "One By One Processor Thread Closed!");
    return 0;
}

// vf06: only the two requests of the processor (no framework handlers).
void COneByOneProcessor::InitMsgHandlers()
{
    RegisterHandler(ONE_BY_ONE_MSG_REQUEST, &COneByOneProcessor::OnMsg_791F);
    RegisterHandler(ONE_BY_ONE_MSG_RESULT, &COneByOneProcessor::OnMsg_B91F);
}

void COneByOneProcessor::OnUnhandledMsg(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    LogPrintf(0x2000000, "COneByOneProcessor detect Unhandled Msg (0x%x)", pMsg->GetOpcode());
}

void COneByOneProcessor::OnMsg_B91F(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwType = 0;
    pMsg->Read(dwType);
    if (dwType == 1)
        OnCashResult_B91F(pMsg);
}

void __stdcall COneByOneProcessor::PostMsg(CMsg* pMsg)
{
    if (!g_pOneByOneProcessor)
        BSAssertFail();
    CTask* pTask = (CTask*)g_pOneByOneProcessor->GetOwner();
    if (pTask)
        pTask->m_pQueue->Push(pMsg);
}
