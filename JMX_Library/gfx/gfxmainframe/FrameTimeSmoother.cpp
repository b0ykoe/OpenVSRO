#include "gfx/gfxmainframe/FrameTimeSmoother.h"

// 0xBA9C90
SFrameTimeSmoother::SFrameTimeSmoother()
{
    Init(0, 100);
}

// 0xBA9C50
void SFrameTimeSmoother::Init(DWORD_PTR dwWindow, DWORD_PTR dwMaxCarry)
{
    m_dwWindow = dwWindow;
    m_dwMaxCarry = dwMaxCarry;
    m_dwCarry = 0;
    m_dwStep = 0;
    m_dwSum = 0;
    m_dwCount = 0;
    m_listStep.clear();
}

// 0xBA9D20. The sum first gets the new step, then is recomputed from the list (checked
// iterators); the oldest steps are erased one by one (erase returns the next).
DWORD SFrameTimeSmoother::Smooth(DWORD dwStep)
{
    m_dwSum += dwStep;
    ++m_dwCount;
    m_listStep.push_back(dwStep);

    m_dwSum = 0;
    for (LList<DWORD>::Type::iterator it = m_listStep.begin(); it != m_listStep.end(); ++it)
        m_dwSum += *it;

    DWORD dwAverage = m_dwSum / m_dwCount;
    LList<DWORD>::Type::iterator it = m_listStep.begin();
    while (it != m_listStep.end() && m_dwSum >= 2000)
    {
        m_dwSum -= *it;
        --m_dwCount;
        it = m_listStep.erase(it);
    }

    m_dwCarry += dwStep;
    DWORD dwCarry = m_dwCarry;
    if (dwCarry <= dwAverage)
    {
        m_dwCarry = 0;
        return dwCarry;
    }
    DWORD dwApply = dwAverage + (dwCarry - dwAverage) / 20;
    m_dwCarry = dwCarry - dwApply;
    if (m_dwCarry > m_dwMaxCarry)
    {
        DWORD dwExcess = m_dwCarry - m_dwMaxCarry;
        m_dwCarry = m_dwMaxCarry;
        dwApply += dwExcess;
    }
    return dwApply;
}
