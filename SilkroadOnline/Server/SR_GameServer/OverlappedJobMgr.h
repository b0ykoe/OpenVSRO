#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"

#include "BSLib/BSDebug.h"
#include "BSLib/SingletonT.h"

class CMsg;
struct transaction;

// The running transactions of the game server (COverlappedJobMgr, vftable 0xAE64D4, CGame +0xE4,
// pointer 0xD6A950): a job is registered under the ID of its owner when it starts (one job per
// owner), gets the answer of the shard manager (0xB866 / 0xB8F7 / 0xBB06 / 0xBC14 / 0xBC80,
// CGame::OnUnhandledMsg) and is deleted after it. The 1-second timer of the game times the jobs
// out (Update).
class COverlappedJobMgr : public CSingletonT<COverlappedJobMgr>
{
public:
    typedef stdext::hash_map<DWORD, transaction*> JobMap;

    // COverlappedJobMgr::ctor (0x46EFD0): asserts that there is no other manager and becomes
    // g_pOverlappedJobMgr.
    COverlappedJobMgr();
    // sub_46F0C0 (deleting vf00 0x46F050): every job deleted, the pointer cleared.
    virtual ~COverlappedJobMgr();                                               // 0

    // sub_46F1E0 (manager in edi; CGame::OnTimer_1s): the seconds since the last call are
    // added to every linked transaction; a job past its timeout gets OnTimeout and Unlock and
    // is removed (deleted with a log and Dump when it was not registered).
    void Update();
    // sub_46F2D0 (job ID in eax, packet in edi; CGame::OnUnhandledMsg): the answer of the
    // shard manager (result byte 1: OnSuccess, else the error WORD to OnFailure), then Unlock
    // and the job deleted. FALSE (the packet marked read) for an unknown job.
    BOOL OnJobResult(DWORD dwJobID, CMsg* pMsg);
    // sub_46F390 (manager in eax): the job of the ID, NULL without one; bErase 1 erases it from
    // the map (the job is not deleted).
    transaction* Find(DWORD dwID, int bErase);
    // sub_46F420 (manager in eax, job in esi): FALSE when the owner has a job.
    BOOL Register(transaction* pJob);
    // sub_46F470 (manager in eax, job in ecx): registers the job and sends its request; Lock
    // when Request answered 1. Returns 0 when the job was not registered, else the answer of
    // Request (a job whose request failed stays registered).
    int Start(transaction* pJob);
    // sub_46F4A0 (manager in eax): the job of the ID deleted and erased; FALSE without one.
    BOOL Remove(DWORD dwID);

private:
    // sub_46F130 (manager in ebx): every job deleted, the map cleared.
    void DestroyAllJobs();

public:
    DWORD   m_dwLastTick;   // +04 GetTickCount of the last Update
    JobMap  m_mapJob;       // +08
};

C_ASSERT(FIELD_OFFSET(COverlappedJobMgr, m_mapJob) == 0x08);
C_ASSERT(sizeof(COverlappedJobMgr) == 0x30);

// 0xD6A950
#define g_pOverlappedJobMgr (CSingletonT<COverlappedJobMgr>::ms_pInstance)

// sub_41BC80
inline COverlappedJobMgr* GetSingleton_COverlappedJobMgr()
{
    if (!g_pOverlappedJobMgr)
        BSAssertFail();
    return g_pOverlappedJobMgr;
}
