#include "SR_GameServer/AIState.h"
#include "SR_GameServer/AIState_BATTLE.h"

#include <math.h>
#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/ReferenceData.h"         // RefTacticsRow
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/GameAI.h"                  // CGObj::GetPlaceDistance
#include "EngineCommon/EngineMath.h"                // RegionID::GetOffsetChecked, Vector3::Normalize
#include "SR_GameServer/GameServerExtern.h"        // CGame::FindObjectByID
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjPC.h"                 // CGObjPC::m_COSManager

// The AI states (0x53DB90 .. 0x53E980 constructors, 0x559C00 .. 0x55B090 slots).

// sub_545B70 (AITacticsState.cpp): a random time in ms for the kind.
int AI_GetRandomDelay(int nKind);

namespace
{

// The actions of the tactics (+E8) as the states call them.
inline int AI_Act(AI::CTactics* pTactics, int nAction, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    return (pTactics->*pTactics->m_apfnAction[nAction])(dwParam1, dwParam2);
}

// The current target (NULL without one).
inline CGObjChar* AI_FindTarget(AI::CTactics* pTactics)
{
    if (!pTactics->m_aTarget[0].dwID)
        return NULL;
    return CGame::FindObjectByID(pTactics->m_aTarget[0].dwID);
}

}  // namespace

// sub_55A8B0: Update of IDLE and EMOTION (one function in the binary).
int CAIState::UpdateIdle()
{
    if (this->CAIState::Update() < 0)
    {
        OnAIEvent(37, 0, 0);
        return 0;
    }
    if (AI_Act(m_pTactics, 4, 0, 0) != 2 || OnAIEvent(34, 0, 0) != 2)
    {
        BYTE byValue = 0xFF;
        if (AI_Act(m_pTactics, 8, 0, (DWORD_PTR)&byValue) == 2)
            OnAIEvent(43, byValue, 0);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// IDLE / EMOTION

int CAIState_IDLE::Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    CAIState::Enter(dwParam1, dwParam2);
    m_dwDuration = AI_GetRandomDelay(GetStateID());
    m_pTactics->SetTarget(0, 0);
    CGObjChar* pOwner = m_pTactics->m_pOwner;
    if (0.0f < pOwner->m_fRunSpeed && !m_pTactics->IsInHomeRadius(&pOwner->GetPlace()))
        OnAIEvent(38, 0, 0);
    return 0;
}

int CAIState_IDLE::Update()
{
    return this->UpdateIdle();
}

int CAIState_IDLE::OnAIEvent37(DWORD dwParam1, DWORD dwParam2)
{
    int nLimit = 25;
    CGObjChar* pOwner = m_pTactics->m_pOwner;
    if (pOwner->IsMercenary() == 1)
        nLimit = 101;
    WORD wTypeID;
    WORD wTID = *m_pTactics->m_pOwner->GetTID(&wTypeID);
    if ((wTID & 2) && (wTID & 0x1C) == 4 && (wTID & 0x60) == 0x40 && (wTID & 0x780) == 0x180
        && (wTID & 0xF800) == 0x4000)
    {
        nLimit = 101;
    }
    if (m_pTactics->m_pOwner->IsAttackableCOS())
    {
        CGObjChar* pPC = static_cast<CGObjCOS*>(m_pTactics->m_pOwner)->m_pOwner;
        if (pPC && static_cast<CGObjPC*>(pPC)->m_COSManager.GetRide())
            nLimit = 101;
    }
    if (m_pTactics->m_pOwner->IsSiegeObjectType4())
        nLimit = 101;
    int nRandom = rand();
    AI::CTactics* pTactics = m_pTactics;
    if (abs(nRandom) % 100 + 1 >= nLimit)
        pTactics->ChangeState(AI_STATE_WANDER, 0, 0);
    else
        pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState_EMOTION::Update()
{
    return this->UpdateIdle();
}

// ---------------------------------------------------------------------------------------------
// WANDER

int CAIState_WANDER::Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    CGObjChar* pOwner = m_pTactics->m_pOwner;
    if (!(0.0f < pOwner->m_fRunSpeed))
        return -1;
    if (pOwner->IsCOS() == 1 && !m_pTactics->m_pOwner->IsMercenary())
        return -1;
    CAIState::Enter(dwParam1, dwParam2);
    m_pTactics->SetTarget(0, 0);
    DWORD dwDuration = 1000;
    Vector3 vDir;
    float fDist;
    if (m_pTactics->GetWanderDirection(&vDir, &fDist) == 1)
    {
        dwDuration = AI_GetRandomDelay(2);
        m_pTactics->UpdateRunMode(0.0f);
        m_pTactics->MoveTo(&vDir, fDist);
    }
    m_dwDuration = dwDuration;
    return 0;
}

int CAIState_WANDER::Update()
{
    if ((CAIState::Update() >= 0 || OnAIEvent(37, 2, 0) != 2)
        && (AI_Act(m_pTactics, 4, 0, 0) != 2 || OnAIEvent(34, 0, 0) != 2))
    {
        BYTE byValue = 0xFF;
        if ((AI_Act(m_pTactics, 8, 0, (DWORD_PTR)&byValue) != 2
             || OnAIEvent(43, byValue, 0) != 2)
            && 0.0f < m_pTactics->m_pOwner->m_fRunSpeed
            && !m_pTactics->IsInHomeRadius(&m_pTactics->m_pOwner->GetPlace()))
        {
            OnAIEvent(38, 0, 0);
        }
    }
    return 0;
}

int CAIState_WANDER::OnCSNM08(DWORD_PTR dwParam1, DWORD dwParam2)
{
    int nResult = CAIState::OnCSNM08(dwParam1, dwParam2);
    if (nResult)
        return nResult;
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// BATTLE

int CAIState_BATTLE::Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    CAIState::Enter(dwParam1, dwParam2);
    m_pTactics->SetTimer(3, 100, 0, g_dwAITick, 0);
    m_pTactics->SetTimer(4, 100, 0, g_dwAITick, 0);
    AI::CTactics* pTactics = m_pTactics;
    // The parameters serve as the two ranges; timer 5 waits the second one.
    DWORD dwRange;
    DWORD dwDefault;
    pTactics->GetSkillRanges(&dwRange, &dwDefault);
    pTactics->SetTimer(5, dwDefault, 0, g_dwAITick, 0);
    m_pTactics->m_nTurnSign = (rand() % 2 != 0) ? 1 : -1;
    m_pTactics->UpdateRunMode(0.0f);
    CGObjChar* pTarget = AI_FindTarget(m_pTactics);
    m_pTactics->CollectNearMonsters(pTarget);
    m_pTactics->m_dwB8 = g_dwAITick;
    m_pTactics->SkillSlot11();
    return 0;
}

int CAIState_BATTLE::Update()
{
    if (CAIState::Update() < 0 || !m_pTactics->CheckSkillWait())
        return 0;
    CGObjChar* pTarget = AI_FindTarget(m_pTactics);
    BYTE abResult[4];
    if (!m_pTactics->CheckValidTarget(pTarget) || !m_pTactics->m_pSquad
        || !m_pTactics->m_pOwner->CheckAttackable((INT_PTR)pTarget, 0,
                                                  (INT_PTR)abResult))
    {
        if (OnAIEvent(35, 0, 0) == 2)
            return 0;
    }
    AI_Act(m_pTactics, 9, 0, 0);
    BYTE bySkill;                       // not initialised, like the original's
    if (AI_Act(m_pTactics, 8, 0, (DWORD_PTR)&bySkill))
    {
        if (OnAIEvent(43, bySkill, 0) == 2)
            return 0;
    }
    BYTE byAct = (BYTE)AI_Act(m_pTactics, 6, (DWORD_PTR)pTarget, 0);
    if (byAct)
    {
        if (byAct == 1)
            OnAIEvent(39, 0, 0);
        return 0;
    }
    BYTE byValue = 0;
    if ((AI_Act(m_pTactics, 7, (DWORD_PTR)pTarget, (DWORD_PTR)&byValue) != 2
         || OnAIEvent(42, byValue, 0) != 2)
        && AI_Act(m_pTactics, 0, (DWORD_PTR)pTarget, 0) == 1)
    {
        if (m_pTactics->m_pRef->b79 == 2)
        {
            m_pTactics->SendWarpCmd(pTarget->GetPlace());
            return 0;
        }
        int nResult = AI_Act(m_pTactics, 11, (DWORD_PTR)pTarget, 0);
        if (nResult)
            OnAIEvent(41, nResult, 0);
    }
    return 0;
}

int CAIState_BATTLE::Leave()
{
    m_pTactics->ResetSquad();
    return 0;
}

int CAIState_BATTLE::OnCSNM02(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (AI_Act(m_pTactics, 5, dwParam1, 0))
        m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 0;
}

int CAIState_BATTLE::OnCSNM14(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (AI_Act(m_pTactics, 1, dwParam1, 0))
        m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 0;
}

int CAIState_BATTLE::OnCSNM25(DWORD_PTR dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    if (pTactics->m_aTarget[0].dwID == dwParam1)
        return 0;
    pTactics->SetTarget(dwParam1, 0);
    return 1;
}

int CAIState_BATTLE::OnCSNM20(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (m_pTactics->m_pOwner->GetMonsterClass())
        return 1;
    if (dwParam1 == 9)
    {
        AI::CTactics* pTactics = m_pTactics;
        if (dwParam2 != pTactics->m_aTarget[0].dwID)
            return 0;
        pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
        return 1;
    }
    if (dwParam1 != 16)
    {
        BSAssertFail();
        return 0;
    }
    m_pTactics->Slot21(16, dwParam2);
    if (m_pTactics->m_aTarget[0].dwID)
    {
        CGObjChar* pTarget = CGame::FindObjectByID(m_pTactics->m_aTarget[0].dwID);
        if (pTarget && pTarget->IsPC() != 1 && pTarget->IsCOS() != 1)
            return 0;
    }
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 1;
}

int CAIState_BATTLE::OnAIEvent40(DWORD dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    if (pTactics->m_pRef->b79 == 2)
    {
        CGObjChar* pTarget = CGame::FindObjectByID(pTactics->m_aTarget[0].dwID);
        if (pTarget)
            m_pTactics->SendWarpCmd(pTarget->GetPlace());
    }
    return 2;
}
