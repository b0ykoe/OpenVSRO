#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

// AITimeManager.cpp: CAITimeManager, the timers of the AI of a monster (a member of
// AI::CTactics). Timer IDs up to m_nCount index the first list (0 .. 8), the IDs above it the
// second list (index ID - m_nCount; IDs 10 and 11). One timer can be the current one: it is
// checked (and closed) before any other.

// A timer (12 bytes).
struct AI_TIMER
{
    BYTE    byID;           // +00
    BYTE    bFirst;         // +01 due at the next check
    WORD    w02;            // +02
    DWORD   dwTime;         // +04 the time of the last check (or the first due time)
    DWORD   dwInterval;     // +08
};

C_ASSERT(sizeof(AI_TIMER) == 12);

// ---------------------------------------------------------------------------------------------
// CAITimeManager (vftable 0xAF86C8, 1 slot, 0x2C bytes)

class CAITimeManager
{
public:
    // sub_53D3B0 (__stdcall)
    CAITimeManager();
    // CAITimeManager::dtor (0x53D420, deleting CAITimeManager::vf00 0x53D780): Reset, then the
    // lists.
    virtual ~CAITimeManager();                                                  // 0

    // sub_53D4B0 (__stdcall): nine timers 0 .. 8 and three more (IDs 0, 10, 11).
    void Initialize();
    // sub_53D590 (in esi): no current timer, both lists emptied.
    void Reset();
    // sub_53D600 (interval in eax, timer ID in ecx, in ebx): the interval plus a random part up
    // to dwRandom (at least 1); a timer of the first list is due at once, one of the second
    // list after a random part of the interval from dwNow. bCurrent 1: it becomes the current
    // timer. Returns what the last rand() leaves in eax (the quotient for the second list).
    int SetTimer(UINT nInterval, INT_PTR nID, UINT dwRandom, DWORD dwNow, BYTE bCurrent);
    // sub_53D6E0 (in eax, timer ID in ecx, now in edi): the current timer must be due first
    // (then it is closed); TRUE when the timer is due (its time becomes dwNow).
    BOOL CheckTimer(int nID, DWORD dwNow);

protected:
    AI_TIMER* GetTimer(int nID);

public:
    int                     m_nCount;       // +04 the size of the first list
    std::vector<AI_TIMER>   m_vecTimer;     // +08
    std::vector<AI_TIMER>   m_vecTimer2;    // +18
    AI_TIMER*               m_pCurrent;     // +28
};

C_ASSERT(sizeof(CAITimeManager) == 0x2C);
