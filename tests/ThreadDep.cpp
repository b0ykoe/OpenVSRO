// ThreadDep.cpp: the threads of BSLib with data execution prevention on.
//
// Turns DEP on for the process for good (what /NXCOMPAT does for the servers; the x86 exes of
// other builds may run without), checks that code in heap memory faults, then starts threads
// through CSimpleThread - the originals started them through a code thunk inside the object
// (docs/original-bugs THREAD-001) - and lets each run and end.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BSLib/thread/SimpleThread.h"

namespace
{

volatile LONG g_nRun;

class CTestThread : public CSimpleThread
{
public:
    virtual void __stdcall Run(void* pArg)
    {
        InterlockedExchangeAdd(&g_nRun, (LONG)(LONG_PTR)pArg);
    }
};

// A "ret" in heap memory: an access violation with DEP.
BOOL HeapCodeFaults()
{
    BYTE* pCode = (BYTE*)malloc(16);
    memset(pCode, 0xC3, 16);
    BOOL bFault = FALSE;
    __try
    {
        ((void (*)())pCode)();
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                              : EXCEPTION_CONTINUE_SEARCH)
    {
        bFault = TRUE;
    }
    free(pCode);
    return bFault;
}

} // namespace

int main()
{
    typedef BOOL (WINAPI* PFN_SET)(DWORD);
    typedef BOOL (WINAPI* PFN_GET)(HANDLE, DWORD*, BOOL*);
    HMODULE hKernel = GetModuleHandleA("kernel32.dll");
    PFN_SET pfnSet = (PFN_SET)GetProcAddress(hKernel, "SetProcessDEPPolicy");
    PFN_GET pfnGet = (PFN_GET)GetProcAddress(hKernel, "GetProcessDEPPolicy");
    DWORD dwFlags = 0;
    BOOL bPermanent = FALSE;
    if (pfnGet && pfnGet(GetCurrentProcess(), &dwFlags, &bPermanent))
        printf("ThreadDep: DEP at the start %lu, permanent %d\n", dwFlags, bPermanent);
#if _MSC_VER >= 1900 && defined(_M_IX86)
    if (!(dwFlags & 1))
    {
        printf("ThreadDep: FAILED, the exe is not linked with /NXCOMPAT\n");
        return 1;
    }
#endif
    if (pfnSet)
        pfnSet(1);          // fails when it is on for good already
    if (!HeapCodeFaults())
    {
        printf("ThreadDep: FAILED, code in heap memory runs: DEP is off\n");
        return 1;
    }
    const int COUNT = 64;
    CTestThread* apThread[COUNT];
    LONG nSum = 0;
    for (int i = 0; i < COUNT; ++i)
    {
        apThread[i] = new CTestThread;
        nSum += i + 1;
        if (!apThread[i]->Create((void*)(LONG_PTR)(i + 1), 0, THREAD_PRIORITY_NORMAL) || !apThread[i]->Resume())
        {
            printf("ThreadDep: FAILED to start thread %d\n", i);
            return 1;
        }
    }
    for (int i = 0; i < COUNT; ++i)
    {
        DWORD dwExit = 0;
        if (WaitForSingleObject(apThread[i]->m_hThread, 10000) != WAIT_OBJECT_0
            || !GetExitCodeThread(apThread[i]->m_hThread, &dwExit) || dwExit == STILL_ACTIVE || dwExit >= 0xC0000000)
        {
            printf("ThreadDep: FAILED, thread %d ended with %lu\n", i, dwExit);
            return 1;
        }
        delete apThread[i];
    }
    if (g_nRun != nSum)
    {
        printf("ThreadDep: FAILED, the threads added %ld instead of %ld\n", g_nRun, nSum);
        return 1;
    }
    printf("ThreadDep: %d threads ran with DEP on\n", COUNT);
    return 0;
}
