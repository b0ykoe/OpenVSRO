#include "SR_GameServer/AITimeManager.h"

#include <stdlib.h>

#include "SR_GameServer/AITactics.h"
#include <string.h>
#include <map>
#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/RefDataObj.h"            // RefObjChar
#include "ServerCommon/ReferenceData.h"         // RefTacticsRow, RefNestRow, RefObjCharExtraSkill
#include "SR_GameServer/AIStateManager.h"
#include "SR_GameServer/GameAI.h"
#include "SR_GameServer/GameExtern.h"              // GetSingleton_CGameAI
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GObjChar.h"

// ---------------------------------------------------------------------------------------------
// CAITimeManager

// ---------------------------------------------------------------------------------------------
// Provided by the skill part (RefSkill) and GS104 (the reference tactics).

// ---------------------------------------------------------------------------------------------
// AI::CAIMsg

void* AI::CAIMsg::Read(void* pDest, WORD wSize)
{
    int nEnd = m_nReadPos + wSize;
    if (nEnd > m_nSize)
        throw (int)0;
    if (!m_bReading)
        return memset(pDest, 0, wSize);
    void* pResult = memcpy(pDest, m_abData + m_nReadPos, wSize);
    m_nReadPos = nEnd;
    return pResult;
}

CAITimeManager::CAITimeManager()
{
    m_nCount = 0;
    m_pCurrent = NULL;
}

CAITimeManager::~CAITimeManager()
{
    Reset();
}

void CAITimeManager::Initialize()
{
    m_nCount = 9;
    m_vecTimer.resize(9);
    for (BYTE i = 0; i < 9; ++i)
        m_vecTimer[i].byID = i;

    // The fill value: ID 0, not due, times 0 (its high WORD is the stack's in the original).
    AI_TIMER timer;
    timer.byID = 0;
    timer.bFirst = 0;
    timer.w02 = 0;
    timer.dwTime = 0;
    timer.dwInterval = 0;
    m_vecTimer2.resize(3, timer);
    for (BYTE i = 1; i < 3; ++i)
        m_vecTimer2[i].byID = (BYTE)(i + (BYTE)m_nCount);
}

void CAITimeManager::Reset()
{
    m_pCurrent = NULL;
    m_vecTimer.erase(m_vecTimer.begin(), m_vecTimer.end());
    m_vecTimer2.erase(m_vecTimer2.begin(), m_vecTimer2.end());
}

AI_TIMER* CAITimeManager::GetTimer(int nID)
{
    if (nID <= m_nCount)
        return &m_vecTimer[nID];
    return &m_vecTimer2[nID - m_nCount];
}

int CAITimeManager::SetTimer(UINT nInterval, INT_PTR nID, UINT dwRandom, DWORD dwNow, BYTE bCurrent)
{
    int nResult;
    AI_TIMER* pTimer;
    if (nID > m_nCount)
    {
        pTimer = &m_vecTimer2[nID - m_nCount];
        if (dwRandom)
            nInterval += (UINT)abs(rand()) % dwRandom + 1;
        if (nInterval <= 1)
            nInterval = 1;
        UINT nRand = (UINT)rand();
        nResult = (int)(nRand / nInterval);
        pTimer->dwTime = dwNow + nRand % nInterval;
    }
    else
    {
        pTimer = &m_vecTimer[nID];
        if (dwRandom)
            nInterval += (UINT)abs(rand()) % dwRandom + 1;
        if (nInterval <= 1)
            nInterval = 1;
        nResult = rand();
        pTimer->dwTime = 0;
        pTimer->bFirst = 1;
    }
    pTimer->dwInterval = nInterval;
    if (bCurrent == 1)
        m_pCurrent = pTimer;
    return nResult;
}

BOOL CAITimeManager::CheckTimer(int nID, DWORD dwNow)
{
    if (m_pCurrent)
    {
        if (m_pCurrent->bFirst != 1 && dwNow - m_pCurrent->dwInterval < m_pCurrent->dwTime)
            return FALSE;
        m_pCurrent->bFirst = 0;
        m_pCurrent->dwTime = dwNow;
        m_pCurrent = NULL;
    }
    AI_TIMER* pTimer = GetTimer(nID);
    if (pTimer->bFirst != 1 && dwNow - pTimer->dwInterval < pTimer->dwTime)
        return FALSE;
    pTimer->dwTime = dwNow;
    pTimer->bFirst = 0;
    return TRUE;
}
