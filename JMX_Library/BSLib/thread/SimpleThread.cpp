#include "SimpleThread.h"

#include <process.h>

#include "BSLib/BSDebug.h"

CSimpleThread::CSimpleThread()
{
    m_hThread = NULL;
    m_dwThreadID = 0;
    m_bSuspended = TRUE;
    // The original starts the thread through a thunk written into the object (heap memory, which
    // faults under DEP); here StartProc gets the object and the argument instead, the thunk
    // bytes stay unused.
#ifndef _WIN64
    InitThunk((DWORD_PTR)ThunkProc, this);
#endif
}

namespace
{

struct SIMPLE_THREAD_START
{
    CSimpleThread*  pThis;
    void*           pArg;
};

} // namespace

unsigned __stdcall CSimpleThread::StartProc(void* pParam)
{
    SIMPLE_THREAD_START start = *(SIMPLE_THREAD_START*)pParam;
    delete (SIMPLE_THREAD_START*)pParam;
    return ThunkProc(start.pThis, start.pArg);
}

CSimpleThread::~CSimpleThread()
{
    Close();
}

void __stdcall CSimpleThread::Run(void*)
{
}

BOOL CSimpleThread::Create(void* pArg, unsigned nStackSize, int nPriority)
{
    if (m_hThread)
        return TRUE;

    SIMPLE_THREAD_START* pStart = new SIMPLE_THREAD_START;
    pStart->pThis = this;
    pStart->pArg = pArg;
    m_hThread = (HANDLE)_beginthreadex(NULL, nStackSize, StartProc, pStart, CREATE_SUSPENDED,
                                       &m_dwThreadID);
    if (!m_hThread)
    {
        delete pStart;
        return FALSE;
    }

    SetThreadPriority(m_hThread, nPriority);
    return TRUE;
}

// Leaves the thread with a suspend count of exactly one.
BOOL CSimpleThread::Suspend()
{
    if (m_hThread && !m_bSuspended)
    {
        DWORD dwCount = SuspendThread(m_hThread);
        if (dwCount == (DWORD)-1)
        {
            m_bSuspended = FALSE;
            return FALSE;
        }
        for (DWORD i = dwCount; i > 0; --i)
            ResumeThread(m_hThread);
        m_bSuspended = TRUE;
    }
    return TRUE;
}

// Drops the suspend count to zero.
BOOL CSimpleThread::Resume()
{
    if (m_hThread && m_bSuspended == TRUE)
    {
        DWORD dwCount = ResumeThread(m_hThread);
        if (dwCount == (DWORD)-1)
            return FALSE;
        if (dwCount > 1)
        {
            for (DWORD i = dwCount - 1; i > 0; --i)
                ResumeThread(m_hThread);
        }
        m_bSuspended = FALSE;
    }
    return TRUE;
}
