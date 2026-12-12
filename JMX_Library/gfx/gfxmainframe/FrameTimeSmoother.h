#pragma once

// FrameTimeSmoother.h: SFrameTimeSmoother, the frame step smoother embedded in CETime (+0x40,
// ETime.h; switched on by CETime::EnableSmoothing). It keeps the frame steps of about the last two
// seconds and lets a long step through only as the average plus 1/20 of the excess, carrying the
// rest over (up to a limit). The same idea as the client's CSimpleTimer (client/SimpleTimer.h)
// but a different body: no vftable, no RTTI, the 2000 ms window is a constant. Struct, method
// and member names ours. Code in the ETime.cpp obj (0xBA9C50..0xBA9E70).

#include <windows.h>

#include "BSLib/PoolStl.h"          // LList

// SFrameTimeSmoother (no vftable), size 0x24.
struct SFrameTimeSmoother
{
    // 0xBA9C90: the list, then Init(0, 100).
    SFrameTimeSmoother();

    // 0xBA9C50: stores both values, clears the counters and the step list.
    void Init(DWORD_PTR dwWindow, DWORD_PTR dwMaxCarry);
    // 0xBA9D20: adds the step, drops the oldest steps while their sum is at least 2000 ms, and
    // returns the step to apply: the carried time when it is not above the average, else the
    // average plus 1/20 of the excess (the carry above m_dwMaxCarry is applied at once). All
    // arithmetic unsigned.
    DWORD Smooth(DWORD dwStep);

    DWORD               m_dwWindow;     // +00 stored by Init (Smooth uses the constant 2000)
    DWORD               m_dwCarry;      // +04 time not applied yet
    DWORD               m_dwStep;       // +08 cleared by Init, not used otherwise
    DWORD               m_dwMaxCarry;   // +0C 100 by default
    DWORD               m_dwSum;        // +10 sum of the kept steps
    DWORD               m_dwCount;      // +14 number of kept steps (counted separately)
    LList<DWORD>::Type  m_listStep;     // +18 the kept frame steps (ms)
};

C_ASSERT(FIELD_OFFSET(SFrameTimeSmoother, m_listStep) == 0x18);
C_ASSERT(sizeof(SFrameTimeSmoother) == 0x24);
