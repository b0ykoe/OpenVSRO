#include "SR_GameServer/AIState.h"

#include <math.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSNet/IBSNet.h"                  // IBSNet::ReleaseMsg
#include "ServerCommon/ReferenceData.h"         // RefTacticsRow
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/GameAI.h"                  // CGObj::GetPlaceDistance
#include "EngineCommon/EngineMath.h"                // RegionID::GetOffsetXZ, RegionID::IsNear
#include "SR_GameServer/GameServerExtern.h"        // CGame::FindObjectByID
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace
#include "SR_GameServer/GCharAutoCommandActor.h"   // sAutoCommand
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjCOS.h"

#include <stdlib.h>
#include "SR_GameServer/GItem.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/SkillData.h"          // Skill::sSkillPreEngageData

// AIState.cpp: the slots of CAIState (0x558B30 .. 0x559BB0), what every state does unless its
// kind overrides it (AIStates.cpp).

// The AI states (0x53DB90 .. 0x53E980 constructors, 0x559C00 .. 0x55B090 slots).

extern IBSNet* g_pBSNet;

namespace
{

// The actions of the tactics (+E8) as the states call them.
inline int AI_Act(AI::CTactics* pTactics, int nAction, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    return (pTactics->*pTactics->m_apfnAction[nAction])(dwParam1, dwParam2);
}

// The target of the target block of an auto command, 0 without a block.
inline DWORD AutoCmd_TargetID(const sAutoCommand* pCmd)
{
    return pCmd->m_pTarget ? pCmd->m_pTarget->dwTargetID : 0;
}

}  // namespace

CAIState::CAIState()
{
    m_pTactics = NULL;
    m_dw0C = 0;
    m_dwStartTime = 0;
    m_dwNextState = AI_STATE_IDLE;
}

CAIState::CAIState(AI::CTactics* pTactics)
{
    m_pTactics = pTactics;
    m_dw0C = 0;
    m_dwStartTime = 0;
    m_dwNextState = AI_STATE_IDLE;
}

int CAIState::Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    m_dwStartTime = g_dwAITick;
    m_dwDuration = 0;
    return 0;
}

int CAIState::Update()
{
    DWORD dwDuration = m_dwDuration;
    if (dwDuration && g_dwAITick - m_dwStartTime > dwDuration)
        return -1;
    return 0;
}

int CAIState::OnEvent(int nEvent, DWORD_PTR dwParam1, DWORD dwParam2)
{
    switch (nEvent)
    {
    case 0:  return OnCSNM00(dwParam1, dwParam2);
    case 2:  return OnCSNM02(dwParam1, dwParam2);
    case 4:  return OnCSNM04(dwParam1, dwParam2);
    case 5:  return OnCSNM05(dwParam1, dwParam2);
    case 6:  return OnCSNM06(dwParam1, dwParam2);
    case 8:  return OnCSNM08(dwParam1, dwParam2);
    case 9:  return OnCSNM09(dwParam1, dwParam2);
    case 10: return OnCSNM10(dwParam1, dwParam2);
    case 11: return OnCSNM11(dwParam1, dwParam2);
    case 12: return OnCSNM12(dwParam1, dwParam2);
    case 13: return OnCSNM13(dwParam1, dwParam2);
    case 14: return OnCSNM14(dwParam1, dwParam2);
    case 15: return OnCSNM15(dwParam1, dwParam2);
    case 16: return OnCSNM16(dwParam1, dwParam2);
    case 17: return OnCSNM17(dwParam1, dwParam2);
    case 18: return OnCSNM18(dwParam1, dwParam2);
    case 19: return OnCSNM19(dwParam1, dwParam2);
    case 20: return OnCSNM20(dwParam1, dwParam2);
    case 21: return OnCSNM21(dwParam1, dwParam2);
    case 22: return OnCSNM22(dwParam1, dwParam2);
    case 23: return OnCSNM23(dwParam1, dwParam2);
    case 24: return OnCSNM24(dwParam1, dwParam2);
    case 25: return OnCSNM25(dwParam1, dwParam2);
    case 26: return OnCSNM26(dwParam1, dwParam2);
    case 27: return OnCSNM27(dwParam1, dwParam2);
    case 28: return OnCSNM28(dwParam1, dwParam2);
    case 29: return OnCSNM29(dwParam1, dwParam2);
    case 30: return OnCSNM30(dwParam1, dwParam2);
    case 31: return OnCSNM31(dwParam1, dwParam2);
    default:
        BSAssertFail();
        return 0;
    }
}

int CAIState::OnCSNM02(DWORD_PTR dwParam1, DWORD dwParam2)
{
    int* pnAttack = (int*)dwParam1;
    int nAggro = pnAttack[2];
    AI_Act(m_pTactics, 2, dwParam1, 0);
    // The aggro read before action 2, times the double of 1.15f.
    pnAttack[2] = (int)((double)nAggro * 1.149999976158142);
    if (AI_Act(m_pTactics, 1, dwParam1, 0) || !m_pTactics->SetTarget((DWORD)pnAttack[0], 1))
        return 0;
    m_pTactics->ChangeState(AI_STATE_BATTLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM00(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (dwParam2 >= 2 && m_pTactics->m_pNest)
        m_pTactics->m_pNest->m_dw30 = 1;
    AI::CTactics* pTactics = m_pTactics;
    if (!pTactics->m_pOwner)
    {
        pTactics->Reset();
        return 1;
    }
    pTactics->ChangeState(AI_STATE_DEAD, 0, 0);
    return 1;
}

int CAIState::OnCSNM04(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if ((DWORD)dwParam1 == (DWORD)-1)
    {
        // Timer 5 of the first list is due at the next check (checked index, throws).
        m_pTactics->m_TimeManager.m_vecTimer.at(5).dwTime = 0;
        m_pTactics->SkillSlot06();
        return 1;
    }
    m_pTactics->m_b148 = 0;
    m_pTactics->SetTimer(10, (UINT)dwParam1, 0, g_dwAITick, 1);
    m_pTactics->SkillSlot06();
    return 1;
}

int CAIState::OnCSNM08(DWORD_PTR dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    GOBJ_PLACE ownerPlace = pTactics->m_pOwner->GetPlace();
    GOBJ_PLACE lastPlace = pTactics->m_Place19C;
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &lastPlace.pos, &ownerPlace.pos, &lastPlace.wRegionID,
                       &ownerPlace.wRegionID);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                  + vOffset.z * vOffset.z;
    if (sqrt((double)fSquare) < 20.0 && ++pTactics->m_b148 >= 10
        && OnAIEvent(40, 0, 0) == 2)
    {
        return 1;
    }
    return 0;
}

int CAIState::OnCSNM09(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (m_pTactics->m_pRef->dw90 & 4)
        BSAssertFail();
    m_pTactics->ResetSquad();
    if (!m_pTactics->m_pOwner->IsAttackableCOS())
        m_pTactics->m_bStarted = 0;
    return 1;
}

int CAIState::OnCSNM10(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->m_bStarted = 1;
    return 1;
}

int CAIState::OnCSNM11(DWORD_PTR dwParam1, DWORD dwParam2)
{
    const BYTE* pArg = (const BYTE*)dwParam1;
    if (!pArg)
        BSAssertFail();
    BYTE byKind = pArg[0];
    CGObjChar* pLeader = CGame::FindObjectByID(*(const DWORD*)(pArg + 4));
    if (!pLeader || pLeader->GetLifeState() != 1)
        return 0;
    m_pTactics->m_dw14C = pLeader->m_dwGameID;
    if (byKind == 1)
    {
        m_pTactics->Slot18();
    }
    else if (byKind == 2)
    {
        m_pTactics->Slot19();
    }
    else if (byKind == 3)
    {
        m_pTactics->Slot20();
        m_pTactics->ReleaseNest();
    }
    else
    {
        BSAssertFail();
    }
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM12(DWORD_PTR dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    if (dwParam1 != pTactics->m_dw14C)
        return 0;
    pTactics->m_dw14C = 0;
    m_pTactics->SetupActions();
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM13(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (dwParam1)
        m_pTactics->CallMonstersAround((CMsgBlock*)dwParam1);
    return 0;
}

int CAIState::OnCSNM15(DWORD_PTR dwParam1, DWORD dwParam2)
{
    const RefTacticsRow* pRef = m_pTactics->m_pRef;
    DWORD dwTacticsID = 0;
    DWORD dwRefObjID = 0;
    if (pRef)
    {
        dwTacticsID = pRef->TacticsID;
        dwRefObjID = pRef->dw04;
    }
    LogPrintf(0x2000001,
              "CAIState::OnCSNM_Activate_AI( param : %d, param2 : %d, TacticsID : %d, "
              "AIStateID : %d, RefObjID : %d, pRefTactics : 0x%X )",
              dwParam1, dwParam2, dwTacticsID, (DWORD)m_wStateID, dwRefObjID, pRef);
    return 0;
}

int CAIState::OnCSNM16(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_dwDuration = g_dwAITick - m_dwStartTime + 3000;
    const sAutoCommand* pCmd = (const sAutoCommand*)dwParam1;
    if (!pCmd)
        return 0;
    if (m_pTactics->m_pOwner->IsPet() != 1)
        return 1;
    CGObjChar* pPC = static_cast<CGObjCOS*>(m_pTactics->m_pOwner)->m_pOwner;
    BYTE byError = (BYTE)dwParam2;
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0C5);
    if (pCmd->m_byType != 2)
    {
        BSAssertFail();
        pMsg->SkipRemaining();
        g_pBSNet->ReleaseMsg(pMsg);
        return 0;
    }
    DWORD dwTarget = AutoCmd_TargetID(pCmd);
    DWORD dwGameID = m_pTactics->m_pOwner->m_dwGameID;
    BYTE byResult = 2;
    BYTE byKind = 8;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byError, 1);
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&dwTarget, 4);
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

int CAIState::OnCSNM17(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_dwDuration = g_dwAITick - m_dwStartTime + 3000;
    return 0;
}

int CAIState::OnCSNM18(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (!m_pTactics->m_pOwner->IsGoldPet() || !m_pTactics->SetTarget(dwParam1, 0))
        return 0;
    m_pTactics->ChangeState(AI_STATE_BATTLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM19(DWORD_PTR dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    if (!pTactics->m_aTarget[0].dwID)
        return 0;
    pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM22(DWORD_PTR dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    const GOBJ_PLACE* pPlace = (const GOBJ_PLACE*)dwParam1;
    if (!RegionID::IsNear(&pTactics->m_pOwner->GetPlace().wRegionID, &pPlace->wRegionID))
        return 0;
    pTactics->m_Place16C = *pPlace;
    m_pTactics->ChangeState(AI_STATE_MOVING, 0, 0);
    return 1;
}

int CAIState::OnCSNM23(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_FOLLOW, 0, 0);
    return 1;
}

int CAIState::OnCSNM24(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_WATCHOUT, 0, 0);
    return 1;
}

int CAIState::OnCSNM25(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (!m_pTactics->SetTarget(dwParam1, 1))
        return 0;
    m_pTactics->ChangeState(AI_STATE_BATTLE, 0, 0);
    return 1;
}

int CAIState::OnCSNM26(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_HOLDON, 0, 0);
    return 0;
}

int CAIState::OnCSNM27(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->m_Place16C = *(const GOBJ_PLACE*)dwParam1;
    m_pTactics->ChangeState(AI_STATE_PATROL, 0, 0);
    return 1;
}

int CAIState::OnCSNM28(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_PICKITEM, dwParam1, dwParam2);
    return 1;
}

int CAIState::OnCSNM29(DWORD_PTR dwParam1, DWORD dwParam2)
{
    CMsg* pMsg = m_pTactics->AllocCmdMsg(0x3091);
    BYTE byValue = 1;
    pMsg->WriteBytes(&byValue, 1);
    m_pTactics->PushCmd(pMsg);
    return 1;
}

int CAIState::OnCSNM14(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (!AI_Act(m_pTactics, 1, dwParam1, 0))
    {
        if (!m_pTactics->SetTarget(*(const DWORD*)dwParam1, 1))
            return 1;
        m_pTactics->ChangeState(AI_STATE_BATTLE, 0, 0);
    }
    return 0;
}

int CAIState::SetTarget(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->SetTarget(dwParam1, 0);
    return 0;
}

int CAIState::OnCSNM20(DWORD_PTR dwParam1, DWORD dwParam2)
{
    if (m_pTactics->m_pOwner->GetMonsterClass())
        return 1;
    if (dwParam1 == 9)
        return 0;
    if (dwParam1 != 16)
    {
        BSAssertFail();
        return 0;
    }
    m_pTactics->Slot21(16, dwParam2);
    return 0;
}

int CAIState::OnCSNM21(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->SetupActions();
    return 0;
}

int CAIState::OnCSNM30(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->m_bStarted = 1;
    return 0;
}

int CAIState::OnCSNM31(DWORD_PTR dwParam1, DWORD dwParam2)
{
    m_pTactics->m_bStarted = 0;
    return 0;
}

int CAIState::OnAIEvent(WORD wEvent, DWORD dwParam1, DWORD dwParam2)
{
    switch (wEvent)
    {
    case 33: return OnAIEvent33(dwParam1, dwParam2);
    case 34: return OnAIEvent34(dwParam1, dwParam2);
    case 35: return OnAIEvent35(dwParam1, dwParam2);
    case 36: return OnAIEvent36(dwParam1, dwParam2);
    case 37: return OnAIEvent37(dwParam1, dwParam2);
    case 38: return OnAIEvent38(dwParam1, dwParam2);
    case 39: return OnAIEvent39(dwParam1, dwParam2);
    case 40: return OnAIEvent40(dwParam1, dwParam2);
    case 41: return OnAIEvent41(dwParam1, dwParam2);
    case 42: return OnAIEvent42(dwParam1, dwParam2);
    case 43: return OnAIEvent43(dwParam1, dwParam2);
    default:
        BSAssertFail();
        return 0;
    }
}

// The five slots share 0x5599A0.
int CAIState::OnAIEvent33(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent35(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent36(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent37(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent39(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent34(DWORD dwParam1, DWORD dwParam2)
{
    CGObjChar* pTarget = NULL;
    if (m_pTactics->m_aTarget[0].dwID)
        pTarget = CGame::FindObjectByID(m_pTactics->m_aTarget[0].dwID);
    pTarget = m_pTactics->CheckValidTarget(pTarget);
    if (!pTarget)
        return 0;
    AI::CTactics* pTactics = m_pTactics;
    float fDist = pTactics->m_pOwner->GetPlaceDistance(pTarget);
    if (!pTactics->IsInPursuitRange(fDist))
        return 0;
    m_pTactics->ChangeState(AI_STATE_BATTLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent38(DWORD dwParam1, DWORD dwParam2)
{
    m_pTactics->ChangeState(AI_STATE_HOMING, 0, 0);
    return 2;
}

int CAIState::OnAIEvent40(DWORD dwParam1, DWORD dwParam2)
{
    if (m_pTactics->m_pOwner->IsPet() == 1 || m_pTactics->m_pOwner->IsMercenary() == 1)
    {
        CGObjChar* pLeader = CGame::FindObjectByID(m_pTactics->m_dw14C);
        if (pLeader)
            m_pTactics->SendWarpCmd(pLeader->GetPlace());
    }
    else
    {
        m_pTactics->ReleaseNest();
    }
    m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
    return 2;
}

int CAIState::OnAIEvent41(DWORD dwParam1, DWORD dwParam2)
{
    AI::CTactics* pTactics = m_pTactics;
    if (!(0.0f < pTactics->m_pOwner->m_fRunSpeed))
        pTactics->ClearSkillTarget();
    if (m_pTactics->m_pOwner->IsPet() == 1)
        m_pTactics->SetTarget(0, 0);
    return 2;
}

int CAIState::OnAIEvent42(DWORD dwParam1, DWORD dwParam2)
{
    BYTE byMode = (BYTE)dwParam1;
    if (byMode == 1)
    {
        m_pTactics->ChangeState(AI_STATE_IDLE, 0, 0);
        return 2;
    }
    // The owner walks (motion 2): it runs (3); it runs: it walks.
    if (byMode == 2)
    {
        if (m_pTactics->m_pOwner->GetMotionState() != 2)
            return 0;
        CMsg* pMsg = m_pTactics->AllocCmdMsg(0x704F);
        byMode = 3;
        pMsg->WriteBytes(&byMode, 1);
        m_pTactics->PushCmd(pMsg);
        return 0;
    }
    if (byMode != 3 || m_pTactics->m_pOwner->GetMotionState() != 3)
        return 0;
    CMsg* pMsg = m_pTactics->AllocCmdMsg(0x704F);
    byMode = 2;
    pMsg->WriteBytes(&byMode, 1);
    m_pTactics->PushCmd(pMsg);
    return 0;
}

int CAIState::OnAIEvent43(DWORD dwParam1, DWORD dwParam2)
{
    if (!(BYTE)dwParam1)
        m_pTactics->ChangeState(AI_STATE_FOLLOW, 0, 0);
    return 2;
}

// ---------------------------------------------------------------------------------------------
// SPAWN / CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN

int CAIState_SPAWN::Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
    const RefTacticsRow* pRef = m_pTactics->m_pRef;
    if (!pRef || (pRef->dw90 & 8))
        return -1;
    CAIState::Enter(dwParam1, dwParam2);
    m_pTactics->SendSkillCmds();
    return 0;
}

int CAIState_SPAWN::Update()
{
    if (g_dwAITick - m_dwStartTime > 3000)
        OnAIEvent(33, 0, 0);
    return 0;
}
