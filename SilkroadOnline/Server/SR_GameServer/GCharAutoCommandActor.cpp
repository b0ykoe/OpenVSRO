#include "SR_GameServer/GCharAutoCommandActor.h"

#include <math.h>
#include <stdexcept>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GObjChar.h"            // Provided by GS25 (branch wt/gs25)
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GSkillObject.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/SkillData.h"
#include "SR_GameServer/skill/SkillGlobal.h"     // SKILLPTR_att
#include "SR_GameServer/ZoeZoeRnd.h"

#include <string.h>
#include "SR_GameServer/GObjMoverByCmd.h"          // Provided by GS20b (branch wt/gs20b)
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/EventArg.h"

namespace
{

// The skill data of the reference map (+0x888): the _RefSkill row, then the parsed parameters.
inline const RefSkill* SkillRow(const RefSkill* pSkill)
{
    return pSkill;
}

// A parameter pointer (RefSkill::m_apParamValue, SKILLPTR_* place nOffset) as a DWORD.
inline DWORD_PTR SkillExt(const RefSkill* pSkill, int nOffset)
{
    return (DWORD_PTR)SkillRow(pSkill)->ParamValueAt(nOffset);
}

// +0x250 / +0x4E8 / +0x50C: a pointer to a DWORD (a parameter ID or a range bonus), NULL without.
inline const DWORD* SkillExtPtr(const RefSkill* pSkill, int nOffset)
{
    return SkillRow(pSkill)->ParamValueAt(nOffset);
}

// sub_404CA0 + sub_46C1F0: the skill of the reference data, NULL for an unknown ID.
const RefSkill* FindRefSkill(DWORD dwSkillID)
{
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator it = skills.find(dwSkillID);
    return it == skills.end() ? NULL : it->second;
}

inline CGCharSkillBlock* SkillBlockOf(CGObjChar* pChar)
{
    return &pChar->m_SkillBlock;
}

// The range of a skill (inlined four times): the skill range (or the default range of the
// character, with the bonus +0x250 when bWithExtra), the parameters +0x50C / +0x4E8, reduced by
// parameter 183 (percent), then added to the minimum / maximum range of the command.
void AddSkillRange(sAutoCommand* pCmd, CGObjChar* pOwner, const RefSkill* pSkill,
                   BOOL bWithExtra)
{
    float fRange;
    WORD wRange = (WORD)SkillRow(pSkill)->Action_Range;
    if (wRange)
    {
        fRange = (float)wRange;
    }
    else
    {
        fRange = (float)pOwner->GetDefaultRange();
        if (bWithExtra)
        {
            const DWORD* pExtra = SkillExtPtr(pSkill, 0x250);
            if (pExtra)
                fRange = (float)*pExtra + fRange;
        }
    }
    const DWORD* pParam = SkillExtPtr(pSkill, 0x50C);
    if (pParam)
    {
        const DWORD* pEntry = SkillBlockOf(pOwner)->FindParam(*pParam);
        if (pEntry)
            fRange = (float)pEntry[1] + fRange;
    }
    pParam = SkillExtPtr(pSkill, 0x4E8);
    if (pParam)
    {
        const DWORD* pEntry = SkillBlockOf(pOwner)->FindParam(*pParam);
        if (pEntry)
            fRange = (float)pEntry[1] + fRange;
    }
    fRange = (float)((1.0 - pOwner->GetRefParam(183) / 100.0) * fRange);

    // BUG(GS-511): a range of exactly 10 adds nothing.
    if (fRange <= 4.0f)
    {
        pCmd->m_fMinRange = fRange + pCmd->m_fMinRange;
        pCmd->m_fMaxRange = fRange + pCmd->m_fMaxRange;
    }
    else if (fRange > 2.0f && fRange < 10.0f)
    {
        pCmd->m_fMinRange = (float)(fRange - 2.0 + pCmd->m_fMinRange);
        pCmd->m_fMaxRange = fRange + pCmd->m_fMaxRange;
    }
    else if (fRange > 10.0f)
    {
        pCmd->m_fMinRange = (float)((double)0.7f * fRange + pCmd->m_fMinRange);
        pCmd->m_fMaxRange = fRange + pCmd->m_fMaxRange;
    }
}

// The radius sum of the owner and the target (slot 344 of each).
inline int RadiusSum(CGObjChar* pFirst, CGObjChar* pSecond)
{
    int n = pFirst->GetBCRadius();
    return n + pSecond->GetBCRadius();
}

// ---------------------------------------------------------------------------------------------
// CGCharAutoCommandActor: the handlers


// Pushes the 0x7070 cast of the target block to the command source of the owner.
BOOL PushCast(CGObjChar* pOwner, Skill::sSkillPreEngageData* pTarget)
{
    CMsg* pMsg = pOwner->m_pCmdSource->AllocCmdMsg(0x7070);
    ((Skill::sSkillPreEngageData*)pTarget)->Write(pMsg);
    if (!pOwner->m_pCmdSource->PushCmd(pMsg))
    {
        pMsg->SkipRemaining();
        pOwner->m_pCmdSource->ReleaseCmdMsg(pMsg);
        return FALSE;
    }
    return TRUE;
}

// +0xC44 of a character (the skill block +0x214): set while a cast keeps the character in place.
inline BOOL CastLock(CGObjChar* pChar)
{
    return pChar->m_SkillBlock.m_pStoneBuff != NULL;
}

// +0x1D18 of a player: the vehicle it rides (+8 its game ID).
inline CGObj* RiddenCOS(CGObjChar* pPC)
{
    return GObj_Cast(((const CGObjPC*)pPC)->m_COSManager.m_pRide);
}

// Queues the move to the destination: 0x70C5 (the vehicle and 1) for a player on a vehicle
// (slot 336), 0x7021 otherwise. bAssertCOS: the vehicle is asserted (the step back only).
CMsg* AllocMoveCmd(CGObjChar* pOwner, BOOL bAssertCOS)
{
    CMsg* pMsg;
    if (pOwner->IsPC() && pOwner->IsRiding())
    {
        pMsg = pOwner->m_pCmdSource->AllocCmdMsg(0x70C5);
        if (bAssertCOS && !RiddenCOS(pOwner))
            BSAssertFail();
        DWORD dwCOSID = RiddenCOS(pOwner)->m_dwGameID;
        pMsg->WriteBytes(&dwCOSID, 4);
        BYTE byOne = 1;
        pMsg->WriteBytes(&byOne, 1);
    }
    else
    {
        pMsg = pOwner->m_pCmdSource->AllocCmdMsg(0x7021);
    }
    return pMsg;
}

// The command of a move by destination (type 1; the speed mode and the angle are not written).
void FillMove(GOBJ_MOVE_INFO* pMove, WORD wRegionID, const Vector3* pPos)
{
    memset(pMove, 0, sizeof(*pMove));
    pMove->byType = GOBJ_MOVE_BY_DEST;
    pMove->wRegionID = wRegionID;
    pMove->x = (int)pPos->x;
    pMove->y = (int)pPos->y;
    pMove->z = (int)pPos->z;
}

}  // namespace

CChunkAllocatorST<sAutoCommand> g_AutoCommandPool;

// ---------------------------------------------------------------------------------------------
// sAutoCommand

sAutoCommand::sAutoCommand()
{
    m_pSkill = NULL;
    m_dwBuffArg = 0;
    m_pTarget = NULL;
    m_pChainSkill = NULL;
    m_dwChainTime = 500;
    m_dwChainWait = 0;
    m_dwChainExtra = 0;
}

void sAutoCommand::ResetFields()
{
    m_pSkill = NULL;
    m_dwBuffArg = 0;
    m_pChainSkill = NULL;
    m_dwChainTime = 500;
    m_dwChainWait = 0;
    m_dwChainExtra = 0;
}

void sAutoCommand::Release()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "sAutoCommand");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    if (m_pTarget)
        Skill::sSkillPreEngageData::Delete(&m_pTarget);
    ResetFields();
    g_AutoCommandPool.Free(this);
}

// sub_4AC910
sAutoCommand* sAutoCommand::New()
{
    sAutoCommand* pCmd = g_AutoCommandPool.Alloc();
    pCmd->m_bInUse = 1;
    return pCmd;
}

// sub_4AC920
void sAutoCommand::Delete(sAutoCommand** ppCmd)
{
    sAutoCommand* pCmd = *ppCmd;
    if (!pCmd)
        return;
    if (pCmd->m_bInUse)
    {
        pCmd->m_bInUse = 0;
        if (pCmd->m_pTarget)
            Skill::sSkillPreEngageData::Delete(&pCmd->m_pTarget);
        pCmd->ResetFields();
        g_AutoCommandPool.Free(pCmd);
    }
    *ppCmd = NULL;
}

void sAutoCommand::SetState(int nState)
{
    m_nState = nState;
    m_dwStateTime = GetTickCount();
}

// ---------------------------------------------------------------------------------------------
// CGCharAutoCommandActor: construction and the queue

CGCharAutoCommandActor::CGCharAutoCommandActor()
{
    m_pOwner = NULL;
    m_dwLastUpdate = 0;
    m_dwRequestTime = GetTickCount();
    m_apfnHandler[5] = NULL;
    m_apfnHandler[AUTO_CMD_ATTACK - 1] = &CGCharAutoCommandActor::HandleAttack;
    m_apfnHandler[AUTO_CMD_PICKUP - 1] = &CGCharAutoCommandActor::HandlePickup;
    m_apfnHandler[AUTO_CMD_TRACE - 1] = &CGCharAutoCommandActor::HandleTrace;
    m_apfnHandler[AUTO_CMD_SKILL - 1] = &CGCharAutoCommandActor::HandleSkill;
    m_apfnHandler[AUTO_CMD_CANCEL_BUFF - 1] = &CGCharAutoCommandActor::HandleCancelBuff;
}

CGCharAutoCommandActor::~CGCharAutoCommandActor()
{
    Release();
}

BOOL CGCharAutoCommandActor::Init(CGObjChar* pOwner)
{
    m_pOwner = pOwner;
    m_dwRequestTime = GetTickCount();
    return TRUE;
}

void CGCharAutoCommandActor::Release()
{
    ClearCommands();
    m_dwLastUpdate = 0;
}

CGCharAutoCommandActor::PFN_HANDLER& CGCharAutoCommandActor::HandlerAt(BYTE byType)
{
    return m_apfnHandler[byType - 1];
}

void CGCharAutoCommandActor::ClearCommands()
{
    for (CommandList::iterator it = m_listCmd.begin(); it != m_listCmd.end(); ++it)
        sAutoCommand::Delete(&*it);
    m_listCmd.clear();
}

void CGCharAutoCommandActor::PopFront()
{
    if (!(m_listCmd.size() > 0))
        BSAssertFail();
    sAutoCommand* pCmd = m_listCmd.front();
    m_listCmd.erase(m_listCmd.begin());
    sAutoCommand::Delete(&pCmd);
}

void CGCharAutoCommandActor::PopBack()
{
    if (!(m_listCmd.size() > 0))
        BSAssertFail();
    sAutoCommand* pCmd = m_listCmd.back();
    m_listCmd.erase(--m_listCmd.end());
    sAutoCommand::Delete(&pCmd);
}

BOOL CGCharAutoCommandActor::IsChainRunning()
{
    if (!m_listCmd.size())
        return FALSE;
    return m_listCmd.front()->m_pChainSkill != NULL;
}

void CGCharAutoCommandActor::SendResult(BYTE byResult, WORD wError)
{
    if (!m_pOwner->IsPC())
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0xB074);
    BYTE byCount = (BYTE)m_listCmd.size();
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byCount, 1);
    if (byResult == 3)
        pMsg->WriteBytes(&wError, 2);
    m_pOwner->SendMsgToPeer(pMsg);
}

void CGCharAutoCommandActor::StopNavigator(BOOL bStopMove)
{
    m_pOwner->m_AutoNavigator.Stop(bStopMove);
}

void CGCharAutoCommandActor::EndFirst()
{
    if (!m_listCmd.size())
        return;
    PopFront();
    StopNavigator(TRUE);
    if (m_pOwner->IsPC() == 1)
        SendResult(2, 0);
}

void CGCharAutoCommandActor::Stop(BOOL bStopMove)
{
    if (m_listCmd.size())
    {
        ClearCommands();
        if (m_pOwner && m_pOwner->IsPC() == 1)
            SendResult(2, 0);
    }
    if (m_pOwner && m_pOwner->m_pCmdSource)
    {
        m_pOwner->m_pCmdSource->OnEvent(0x10, 0, 0);
        if (bStopMove)
            m_pOwner->m_AutoNavigator.Stop(TRUE);
    }
}

void CGCharAutoCommandActor::OnMotionChange(BYTE byMotion)
{
    if (byMotion == 4 && m_listCmd.size())
        Stop(TRUE);
}

int CGCharAutoCommandActor::Update(WORD* pwError)
{
    if (!m_listCmd.size())
        return 0;
    if (GetTickCount() - m_dwLastUpdate < 30)
        return 1;
    m_dwLastUpdate = GetTickCount();
    if (m_pOwner->GetMotionState() == 11)
        return 1;

    sAutoCommand* pCmd = m_listCmd.front();
    if (pCmd->m_nState == AUTO_CMD_STATE_NEW)
    {
        pCmd->m_nState = AUTO_CMD_STATE_INIT;
        if (!pCmd->m_pTarget || pCmd->m_byType < 1 || pCmd->m_byType > 6
            || !HandlerAt(pCmd->m_byType))
        {
            EndFirst();
            return 0;
        }
        if (!(this->*HandlerAt(pCmd->m_byType))(pCmd, pwError))
        {
            EndFirst();
            return 2;
        }
    }
    if (!pCmd->m_pTarget || pCmd->m_byType > 5)
    {
        EndFirst();
        return 0;
    }
    // BUG(GS-510): kind 0 passes the 0x7074 check and calls the bits of m_dwRequestTime (+0x18)
    // as its handler.
    if (!(this->*HandlerAt(pCmd->m_byType))(pCmd, pwError))
    {
        EndFirst();
        return 2;
    }
    return 1;
}

BOOL CGCharAutoCommandActor::RunInstant(sAutoCommand* pCmd, WORD* pwError)
{
    if (pCmd->m_byType != AUTO_CMD_SKILL)
        return FALSE;
    if (!pCmd->m_pSkill)
    {
        *pwError = 0x4002;
        return TRUE;
    }
    if (SkillRow(pCmd->m_pSkill)->Basic_Activity == 2)
        return FALSE;
    pCmd->SetState(AUTO_CMD_STATE_INIT);
    if (!(this->*HandlerAt(pCmd->m_byType))(pCmd, pwError))
    {
        *pwError = 0x4004;
        return TRUE;
    }
    pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
    (this->*HandlerAt(pCmd->m_byType))(pCmd, pwError);
    return TRUE;
}

WORD CGCharAutoCommandActor::Push(sAutoCommand* pCmd)
{
    if (!pCmd)
        BSAssertFail();
    WORD wError = 0;
    if (RunInstant(pCmd, &wError))
    {
        sAutoCommand::Delete(&pCmd);
        return wError;
    }
    if (!m_listCmd.size())
    {
        m_listCmd.push_back(pCmd);
        return 0;
    }
    sAutoCommand* pFirst = m_listCmd.front();
    if (pFirst->m_byType == AUTO_CMD_TRACE)
    {
        m_pOwner->m_AutoNavigator.Stop(TRUE);
        ClearCommands();
        m_listCmd.push_back(pCmd);
        return 0;
    }
    switch (pFirst->m_nState)
    {
    case AUTO_CMD_STATE_NEW:
    case AUTO_CMD_STATE_APPROACH:
        ClearCommands();
        m_listCmd.push_back(pCmd);
        return 0;
    case AUTO_CMD_STATE_EXECUTE:
    case AUTO_CMD_STATE_WAIT:
        if (m_listCmd.size() == 2)
            PopBack();
        m_listCmd.push_back(pCmd);
        return 0;
    default:
        return 1;
    }
}

void CGCharAutoCommandActor::OnRequest(CMsg* pMsg, BOOL bReject)
{
    if (bReject)
    {
        pMsg->SkipRemaining();
        SendResult(3, 0x4004);
        return;
    }

    BYTE byOp;
    pMsg->Read(byOp);
    if (byOp == 2)
    {
        DWORD dwCount = (DWORD)m_listCmd.size();
        if (dwCount)
        {
            if (dwCount != 1)
            {
                PopBack();
                SendResult(2, 0);
                return;
            }
            sAutoCommand* pFirst = m_listCmd.front();
            if (pFirst->m_byType == AUTO_CMD_SKILL
                && (pFirst->m_nState == AUTO_CMD_STATE_WAIT || pFirst->m_pChainSkill))
            {
                SendResult(3, 0x4004);
                return;
            }
        }
        Stop(TRUE);
        SendResult(2, 0);
        return;
    }
    if (byOp == 3)
        Stop(FALSE);

    BYTE byType;
    pMsg->Read(byType);
    if (byType > 5)
    {
        BSAssertFail();
        pMsg->SkipRemaining();
        SendResult(3, 0x4004);
        return;
    }
    if ((byType == AUTO_CMD_ATTACK || byType == AUTO_CMD_SKILL) && m_pOwner->IsRiding())
    {
        pMsg->SkipRemaining();
        SendResult(3, 0x4004);
        return;
    }

    sAutoCommand* pCmd = sAutoCommand::New();
    pCmd->m_byType = byType;
    m_dwRequestTime = GetTickCount();
    DWORD dwSkillID = 0;
    const RefSkill* pSkill = NULL;
    if (pCmd->m_byType == AUTO_CMD_SKILL || pCmd->m_byType == AUTO_CMD_CANCEL_BUFF)
    {
        pMsg->Read(dwSkillID);
        if (pCmd->m_byType == AUTO_CMD_SKILL)
        {
            pSkill = SkillBlockOf(m_pOwner)->FindUsableSkill(dwSkillID);
        }
        else
        {
            if (pCmd->m_byType != AUTO_CMD_CANCEL_BUFF)
                goto Fail;
            pSkill = FindRefSkill(dwSkillID);
            if (!pSkill)
                goto Fail;
            if (SkillExt(pSkill, 0x370))
                pMsg->Read(pCmd->m_dwBuffArg);
        }
        if (!pSkill)
            goto Fail;
        pCmd->m_pSkill = pSkill;
    }

    pCmd->m_pTarget = Skill::sSkillPreEngageData::New();
    pCmd->m_pTarget->Read(pMsg, 1);
    if ((pCmd->m_pTarget->byFlag & 1) && pCmd->m_pTarget->vecTargets.size() > 1)
        BSAssertFail();
    pCmd->SetState(AUTO_CMD_STATE_NEW);
    if (m_pOwner->GetBodyMode() == 6)
        pCmd->m_pTarget->byFlag |= 0x10;

    if (pCmd->m_byType == AUTO_CMD_SKILL)
    {
        if (!SkillExt(pSkill, 0x284))
        {
            WORD wError = CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x37, pSkill);
            if (wError)
            {
                SkillBlockOf(m_pOwner)->SendError(wError);
                goto Fail;
            }
        }
        if (m_listCmd.size())
        {
            sAutoCommand* pFirst = m_listCmd.front();
            if (pFirst->m_byType == AUTO_CMD_SKILL
                && SkillRow(pFirst->m_pSkill)->ID == SkillRow(pSkill)->ID)
            {
                int nState = pFirst->m_nState;
                if (nState == AUTO_CMD_STATE_NEW || nState == AUTO_CMD_STATE_APPROACH
                    || nState == AUTO_CMD_STATE_EXECUTE || nState == AUTO_CMD_STATE_WAIT)
                    goto Fail;
            }
        }
    }
    else if (pCmd->m_byType == AUTO_CMD_PICKUP && m_listCmd.size())
    {
        sAutoCommand* pFirst = m_listCmd.front();
        if (pFirst->m_byType == AUTO_CMD_PICKUP
            && pFirst->m_pTarget->dwTargetID == pCmd->m_pTarget->dwTargetID)
        {
            sAutoCommand::Delete(&pCmd);
            if (m_pOwner->IsPC() == 1)
                SendResult(3, 0x4004);
            return;
        }
    }

    {
        WORD wError = Push(pCmd);
        if (wError)
        {
            sAutoCommand::Delete(&pCmd);
            SendResult(3, wError);
            return;
        }
    }
    if (m_pOwner->IsPC() == 1)
        SendResult(1, 0);
    return;

Fail:
    sAutoCommand::Delete(&pCmd);
    SendResult(3, 0x4004);
}

// ---------------------------------------------------------------------------------------------
// CGCharAutoCommandActor: the checks

BOOL CGCharAutoCommandActor::CheckTarget(sAutoCommand* pCmd)
{
    Skill::sSkillPreEngageData* pTarget = pCmd->m_pTarget;
    if (!pTarget)
        return FALSE;

    switch (pCmd->m_byType)
    {
    case AUTO_CMD_ATTACK:
    {
        DWORD dwSkillID = m_pOwner->m_SkillBlock.GetBasicAttackSkillID();
        pCmd->m_pTarget->dwSkillID = dwSkillID;
        WORD wError = Skill_CheckTargets(m_pOwner, pCmd->m_pTarget, FindRefSkill(dwSkillID));
        if (!wError)
            return TRUE;
        if (!pCmd->m_nState)
            SkillBlockOf(m_pOwner)->SendError(wError);
        return FALSE;
    }
    case AUTO_CMD_SKILL:
    {
        pCmd->m_pTarget->dwSkillID = SkillRow(pCmd->m_pSkill)->ID;
        WORD wError = Skill_CheckTargets(m_pOwner, pCmd->m_pTarget, pCmd->m_pSkill);
        if (!wError)
            return TRUE;
        if (!pCmd->m_nState)
            SkillBlockOf(m_pOwner)->SendError(wError);
        return FALSE;
    }
    case AUTO_CMD_PICKUP:
    {
        if (!pTarget->vecTargets.size())
            return FALSE;
        CGObj* pObj = (CGObj*)CGame::FindObjectByID(pTarget->vecTargets.at(0).dwGameID);
        // +0x14C of an item: its owner (being picked up).
        if (!pObj || !pObj->IsItem() || ((const CGItem*)pObj)->m_pOwner)
            return FALSE;
        WORD wObjRegion;
        WORD wOwnerRegion;
        const WORD* pObjRegion = pObj->GetRegionID(&wObjRegion);
        const WORD* pOwnerRegion = m_pOwner->GetRegionID(&wOwnerRegion);
        return RegionID::IsNear(pOwnerRegion, pObjRegion) ? TRUE : FALSE;
    }
    case AUTO_CMD_TRACE:
    {
        if (!pTarget->vecTargets.size())
            return FALSE;
        CGObj* pObj = (CGObj*)CGame::FindObjectByID(pTarget->vecTargets.at(0).dwGameID);
        if (!pObj || !pObj->IsPC())
            return FALSE;
        if (pObj->GetLifeState() == 3 || pObj->GetLifeState() == 2)
            return FALSE;
        WORD wObjRegion;
        WORD wOwnerRegion;
        const WORD* pObjRegion = pObj->GetRegionID(&wObjRegion);
        const WORD* pOwnerRegion = m_pOwner->GetRegionID(&wOwnerRegion);
        return RegionID::IsNear(pOwnerRegion, pObjRegion) ? TRUE : FALSE;
    }
    default:
        return TRUE;
    }
}

BOOL CGCharAutoCommandActor::HasSkill(sAutoCommand* pCmd)
{
    return pCmd->m_byType != AUTO_CMD_SKILL || !pCmd->m_pSkill
        || SkillBlockOf(m_pOwner)->FindLearnedSkill(SkillRow(pCmd->m_pSkill)->ID)
               != NULL;
}

float CGCharAutoCommandActor::GetDistanceTo(CGObj* pTarget)
{
    if (!pTarget)
    {
        BSAssertFail();
        return 0.0f;
    }
    Vector3 vTo;
    vTo.x = pTarget->GetPlace().x;
    vTo.y = pTarget->GetPlace().y;
    vTo.z = pTarget->GetPlace().z;
    CGObjChar* pOwner = m_pOwner;
    Vector3 vFrom;
    vFrom.x = pOwner->GetPlace().x;
    vFrom.y = pOwner->GetPlace().y;
    vFrom.z = pOwner->GetPlace().z;
    WORD wTargetRegion;
    WORD wOwnerRegion;
    const WORD* pTargetRegion = pTarget->GetRegionID(&wTargetRegion);
    const WORD* pOwnerRegion = pOwner->GetRegionID(&wOwnerRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pOwnerRegion, pTargetRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                  + vOffset.z * vOffset.z;
    return (float)sqrt((double)fSquare);
}

BOOL CGCharAutoCommandActor::IsInRange(DWORD dwTargetID, int nRange)
{
    CGObj* pObj = (CGObj*)CGame::FindObjectByID(dwTargetID);
    if (!pObj || !pObj->IsChar())
        return FALSE;
    WORD wObjRegion;
    WORD wOwnerRegion;
    const WORD* pObjRegion = pObj->GetRegionID(&wObjRegion);
    if (!RegionID::IsNear(m_pOwner->GetRegionID(&wOwnerRegion), pObjRegion))
        return FALSE;

    Vector3 vOffset;
    if (pObj->IsSiegeStruct() && m_pOwner->IsPC())
    {
        // A structure is reached from the place +0x2284 of the player.
        Vector3 vFrom;
        vFrom.x = m_pOwner->GetPlace().x;
        vFrom.y = m_pOwner->GetPlace().y;
        vFrom.z = m_pOwner->GetPlace().z;
        GOBJ_PLACE placePos;
        GOBJ_PLACE placeRegion;
        static_cast<CGObjPC*>(m_pOwner)->CopyPlace2284(&placePos);
        static_cast<CGObjPC*>(m_pOwner)->CopyPlace2284(&placeRegion);
        const WORD* pOwnerRegion = m_pOwner->GetRegionID(&wOwnerRegion);
        RegionID::GetOffset(&vOffset, &placePos.pos, &vFrom, pOwnerRegion, &placeRegion.wRegionID);
    }
    else
    {
        Vector3 vTo;
        vTo.x = pObj->GetPlace().x;
        vTo.y = pObj->GetPlace().y;
        vTo.z = pObj->GetPlace().z;
        Vector3 vFrom;
        vFrom.x = m_pOwner->GetPlace().x;
        vFrom.y = m_pOwner->GetPlace().y;
        vFrom.z = m_pOwner->GetPlace().z;
        pObjRegion = pObj->GetRegionID(&wObjRegion);
        const WORD* pOwnerRegion = m_pOwner->GetRegionID(&wOwnerRegion);
        RegionID::GetOffset(&vOffset, &vTo, &vFrom, pOwnerRegion, pObjRegion);
    }
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                  + vOffset.z * vOffset.z;
    int nDist = (int)sqrt((double)fSquare);
    return nDist <= nRange + 2;
}

void CGCharAutoCommandActor::SetWeaponRange(sAutoCommand* pCmd)
{
    if (!pCmd)
        return;
    WORD wTypeID;
    switch (*m_pOwner->GetWeaponTypeID(&wTypeID) >> 11)
    {
    case 6:
    case 12:
        pCmd->m_fMinRange = 91.0f;
        pCmd->m_fMaxRange = 130.0f;
        break;
    case 10:
    case 11:
    case 14:
    case 15:
        pCmd->m_fMinRange = 70.0f;
        pCmd->m_fMaxRange = 100.0f;
        break;
    }
}

void CGCharAutoCommandActor::ScaleWeaponRange(sAutoCommand* pCmd)
{
    WORD wTypeID;
    int nKind = *m_pOwner->GetWeaponTypeID(&wTypeID) >> 11;
    if (nKind == 12)
    {
        pCmd->m_fMinRange = (float)(pCmd->m_fMinRange * (double)0.6f);
        pCmd->m_fMaxRange = (float)((double)0.6f * pCmd->m_fMaxRange);
    }
    else if (nKind == 6)
    {
        pCmd->m_fMinRange = (float)(pCmd->m_fMinRange * (double)0.7f);
        pCmd->m_fMaxRange = (float)((double)0.7f * pCmd->m_fMaxRange);
    }
}

BOOL CGCharAutoCommandActor::HandleAttack(sAutoCommand* pCmd, WORD* pwError)
{
    if (!m_pOwner->IsPC())
    {
        BSAssertFail();
        return FALSE;
    }

    switch (pCmd->m_nState)
    {
    case AUTO_CMD_STATE_INIT:
    {
        if (m_pOwner->IsCasting())
            return FALSE;
        if (!CheckTarget(pCmd))
            return FALSE;
        if (m_pOwner->GetMotionState() == 15)
            return FALSE;
        pCmd->m_pTarget->dwSkillID = m_pOwner->m_SkillBlock.GetBasicAttackSkillID();
        const RefSkill* pSkill = FindRefSkill(pCmd->m_pTarget->dwSkillID);
        if (!pSkill)
        {
            SkillBlockOf(m_pOwner)->SendError(0x3003);
            return FALSE;
        }
        WORD wError = CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 100, NULL);
        if (wError)
        {
            SkillBlockOf(m_pOwner)->SendError(wError);
            return FALSE;
        }
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget)
            return FALSE;
        if (pTarget->IsSiegeStruct())
        {
            pCmd->m_fMinRange = 0.0f;
            pCmd->m_fMaxRange = 0.0f;
            if (!m_pOwner->CanUseStructure(((CGObjSiegeStruct*)pTarget)->GetRefEventStructID()))
                return FALSE;
        }
        else
        {
            pCmd->m_fMinRange = (float)RadiusSum(m_pOwner, pTarget);
            pCmd->m_fMaxRange = (float)RadiusSum(m_pOwner, pTarget);
        }
        AddSkillRange(pCmd, m_pOwner, pSkill, FALSE);
        if (pTarget->IsSiegeStruct() == 1)
            SetWeaponRange(pCmd);
        pCmd->SetState(AUTO_CMD_STATE_APPROACH);
        return TRUE;
    }

    case AUTO_CMD_STATE_APPROACH:
    {
        if (m_listCmd.size() == 2 && m_listCmd.back()->m_byType == AUTO_CMD_SKILL)
            return FALSE;
        if (!CheckTarget(pCmd))
        {
            EndFirst();
            return FALSE;
        }
        WORD wError = CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x24, NULL);
        if (wError)
        {
            SkillBlockOf(m_pOwner)->SendError(wError);
            return FALSE;
        }
        if (IsInRange(pCmd->m_pTarget->dwTargetID, (int)pCmd->m_fMaxRange))
        {
            StopNavigator(FALSE);
            if (!CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x81, NULL))
                pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
            return TRUE;
        }
        DWORD dwTargetID = pCmd->m_pTarget->dwTargetID;
        if (m_pOwner->m_AutoNavigator.m_dwTargetID != dwTargetID)
        {
            m_pOwner->m_AutoNavigator.SetTarget(dwTargetID, (WORD)pCmd->m_fMinRange,
                                                (WORD)pCmd->m_fMaxRange);
        }
        return TRUE;
    }

    case AUTO_CMD_STATE_EXECUTE:
    {
        // The summon of the skill block (its hawk block keeps the time and the target).
        Skill::sSkillActor* pSummon = m_pOwner->m_SkillBlock.m_pSummonAction;
        if (pSummon)
        {
            Skill::sHawkAttackData* pHawk = pSummon->pData->pHawkAttack;
            pHawk->dwStartTick = GetTickCount();
            pHawk->dwTargetID = pCmd->m_pTarget->dwTargetID;
        }
        if (!PushCast(m_pOwner, pCmd->m_pTarget))
            return FALSE;
        pCmd->SetState(AUTO_CMD_STATE_WAIT);
        return TRUE;
    }

    case AUTO_CMD_STATE_WAIT:
    {
        if (!pCmd->m_pTarget)
            return FALSE;
        const RefSkill* pSkill =
            SkillBlockOf(m_pOwner)->FindUsableSkill(pCmd->m_pTarget->dwSkillID);
        if (!pSkill)
        {
            DWORD dwBasicID = m_pOwner->m_SkillBlock.GetBasicAttackSkillID();
            DWORD dwSkillID = pCmd->m_pTarget->dwSkillID;
            LogPrintf(0x2000001, "[HANDLE_ATTACK-KeepUp] Name:%s,SkilID:%d,DeafultID:%d",
                      m_pOwner->GetCharName(), dwSkillID, dwBasicID);
            return FALSE;
        }
        if (CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 1, NULL))
            return TRUE;
        if (m_listCmd.size() == 2)
            return FALSE;
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget || !pTarget->IsChar())
            return FALSE;
        pCmd->m_fMinRange = (float)RadiusSum(pTarget, m_pOwner);
        pCmd->m_fMaxRange = (float)RadiusSum(pTarget, m_pOwner);
        AddSkillRange(pCmd, m_pOwner, pSkill, FALSE);
        if (pTarget->IsSiegeStruct() == 1)
            SetWeaponRange(pCmd);
        if (pCmd->m_pTarget->byFlag & 0x10)
            pCmd->m_pTarget->byFlag ^= 0x10;
        pCmd->SetState(AUTO_CMD_STATE_APPROACH);
        return TRUE;
    }

    default:
        BSAssertFail();
        return FALSE;
    }
}

BOOL CGCharAutoCommandActor::HandlePickup(sAutoCommand* pCmd, WORD* pwError)
{
    switch (pCmd->m_nState)
    {
    case AUTO_CMD_STATE_INIT:
    {
        WORD wResult = m_pOwner->CheckPickItem(pCmd->m_pTarget->dwTargetID);
        *pwError = wResult;
        if (wResult != 1 && wResult != 4)
        {
            m_pOwner->m_pCmdSource->OnEvent(0x10, (DWORD_PTR)pCmd, wResult);
            if (m_pOwner->IsPC() == 1)
            {
                ((CGObjPC*)m_pOwner)->SendError(0xB034, *pwError);
                return FALSE;
            }
        }
        pCmd->m_fMinRange = 2.0f;
        pCmd->m_fMaxRange = 10.0f;
        pCmd->SetState(AUTO_CMD_STATE_APPROACH);
        return TRUE;
    }

    case AUTO_CMD_STATE_APPROACH:
    {
        CGObj* pItem = (CGObj*)CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pItem)
        {
            *pwError = 3;
            return FALSE;
        }
        // +0x14C of an item: its owner (being picked up).
        if (((const CGItem*)pItem)->m_pOwner)
        {
            *pwError = 0x1812;
            return FALSE;
        }
        float fDist = GetDistanceTo(pItem);
        if (!(fDist > 10.0f))
        {
            StopNavigator(TRUE);
            pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
            return TRUE;
        }
        if (!m_pOwner->m_AutoNavigator.m_dwTargetID)
        {
            m_pOwner->m_AutoNavigator.SetTarget(pCmd->m_pTarget->dwTargetID,
                                                (WORD)pCmd->m_fMinRange,
                                                (WORD)pCmd->m_fMaxRange);
        }
        return TRUE;
    }

    case AUTO_CMD_STATE_EXECUTE:
    {
        if (!CheckTarget(pCmd))
        {
            *pwError = 3;
            return FALSE;
        }
        CMsg* pMsg = m_pOwner->m_pCmdSource->AllocCmdMsg(0x7034);
        BYTE byKind;
        if (m_pOwner->IsPC() == 1)
        {
            byKind = 6;
            pMsg->WriteBytes(&byKind, 1);
        }
        else
        {
            if (m_pOwner->IsSilkPet() != 1)
                BSAssertFail();
            DWORD dwGameID = m_pOwner->m_dwGameID;
            byKind = 0x11;
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&dwGameID, 4);
        }
        pMsg->WriteBytes(&pCmd->m_pTarget->dwTargetID, 4);
        if (!m_pOwner->m_pCmdSource->PushCmd(pMsg))
        {
            *pwError = 2;
            pMsg->SkipRemaining();
            m_pOwner->m_pCmdSource->ReleaseCmdMsg(pMsg);
            return FALSE;
        }
        m_pOwner->m_pCmdSource->OnEvent(0x11, (DWORD_PTR)&pCmd, 0);
        pCmd->SetState(AUTO_CMD_STATE_WAIT);
        return TRUE;
    }

    case AUTO_CMD_STATE_WAIT:
        return FALSE;

    default:
        BSAssertFail();
        return FALSE;
    }
}

BOOL CGCharAutoCommandActor::HandleTrace(sAutoCommand* pCmd, WORD* pwError)
{
    switch (pCmd->m_nState)
    {
    case AUTO_CMD_STATE_INIT:
    {
        if (!CheckTarget(pCmd))
            return FALSE;
        // CheckTarget tested the first entry of the target list, not the ID +0x10.
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget)
            return FALSE;
        pCmd->m_fMinRange = (float)((double)RadiusSum(m_pOwner, pTarget) + 50.0);
        pCmd->m_fMaxRange = (float)((double)RadiusSum(pTarget, m_pOwner) + 80.0);
        pCmd->SetState(AUTO_CMD_STATE_APPROACH);
        return TRUE;
    }

    case AUTO_CMD_STATE_APPROACH:
        if (!CheckTarget(pCmd))
            return FALSE;
        if (m_pOwner->m_AutoNavigator.m_dwTargetID)
            return TRUE;
        return m_pOwner->m_AutoNavigator.SetTarget(pCmd->m_pTarget->dwTargetID,
                                                   (WORD)pCmd->m_fMinRange,
                                                   (WORD)pCmd->m_fMaxRange) ? TRUE : FALSE;

    default:
        BSAssertFail();
        return FALSE;
    }
}

BOOL CGCharAutoCommandActor::HandleCancelBuff(sAutoCommand* pCmd, WORD* pwError)
{
    if (!m_pOwner->IsPC() || pCmd->m_nState)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!pCmd->m_pSkill)
    {
        SkillBlockOf(m_pOwner)->SendError(0x3003);
        return FALSE;
    }
    Skill::sSkillActor* pBuff = SkillBlockOf(m_pOwner)->FindBuff(SkillRow(pCmd->m_pSkill)->ID,
                                                    pCmd->m_dwBuffArg);
    if (pBuff)
        pBuff->End(0);
    return FALSE;
}

BOOL CGCharAutoCommandActor::HandleSkill(sAutoCommand* pCmd, WORD* pwError)
{
    if (!m_pOwner->IsPC())
    {
        BSAssertFail();
        return FALSE;
    }

    switch (pCmd->m_nState)
    {
    case AUTO_CMD_STATE_INIT:
    {
        const RefSkill* pSkill = pCmd->m_pSkill;
        if (!pSkill)
        {
            SkillBlockOf(m_pOwner)->SendError(0x3003);
            return FALSE;
        }
        BYTE* pBlock = (BYTE*)SkillBlockOf(m_pOwner);
        if (((CGCharSkillBlock*)pBlock)->Sub49A1B0() == 1)
        {
            ((CGCharSkillBlock*)pBlock)->SendError(0x3030);
            return FALSE;
        }
        if (SkillExt(pSkill, 0x284))
        {
            // A toggled buff of the skill (its data +0x20 is 1) ends instead.
            Skill::sSkillActor* pBuff = ((CGCharSkillBlock*)pBlock)->FindBuff(SkillRow(pSkill)->ID, 0);
            if (pBuff && pBuff->pData->byHolder == Skill::SKILL_HOLDER_CASTER)
            {
                pBuff->End(0);
                return FALSE;
            }
        }
        if (!pCmd->m_pTarget)
            return FALSE;
        if (m_pOwner->GetMotionState() == 15)
            return FALSE;
        if (!SkillExt(pSkill, 0x594) && m_pOwner->GetMotionState() == 0x13)
            return FALSE;
        pCmd->m_pTarget->dwSkillID = SkillRow(pSkill)->ID;
        pCmd->m_dwChainExtra = 0;
        WORD wError = CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x17, pSkill);
        if (wError)
        {
            SkillBlockOf(m_pOwner)->SendError(wError);
            return FALSE;
        }
        if (SkillRow(pSkill)->Basic_Activity != 2)
            return TRUE;
        if (!SkillRow(pSkill)->Target_Required)
        {
            pCmd->m_pTarget->byFlag = 0;
            if (pCmd->m_pTarget->vecTargets.size() > 0)
            {
                pCmd->m_pTarget->vecTargets.clear();    // sub_48DC30
            }
        }
        if (!CheckTarget(pCmd))
            return FALSE;
        if (!HasSkill(pCmd))
            return FALSE;
        BYTE byRequired = SkillRow(pSkill)->Target_Required;
        if (!byRequired || (byRequired == 1 && SkillRow(pSkill)->TargetType_Land == 1))
        {
            pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
            return TRUE;
        }
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget)
            return FALSE;
        const DWORD* pFlags = SkillExtPtr(pSkill, 0x39C);
        if (pFlags && (*(const BYTE*)pFlags & 1))
        {
            pCmd->m_fMinRange = 0.0f;
            pCmd->m_fMaxRange = (float)RadiusSum(pTarget, m_pOwner);
            pCmd->SetState(AUTO_CMD_STATE_APPROACH);
            return TRUE;
        }
        pCmd->m_fMinRange = (float)RadiusSum(pTarget, m_pOwner);
        pCmd->m_fMaxRange = (float)RadiusSum(pTarget, m_pOwner);
        AddSkillRange(pCmd, m_pOwner, pSkill, TRUE);
        if (pTarget->IsMonsterType1())
        {
            GOBJ_POSITION pos;
            DWORD dwWorldLayer = *(DWORD*)m_pOwner->GetWorldID(&pos);
            if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(dwWorldLayer) == 1)
                ScaleWeaponRange(pCmd);
        }
        pCmd->SetState(AUTO_CMD_STATE_APPROACH);
        return TRUE;
    }

    case AUTO_CMD_STATE_APPROACH:
    {
        if (!CheckTarget(pCmd) || !HasSkill(pCmd))
            return FALSE;
        if (CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x91, NULL))
            return FALSE;
        if (IsInRange(pCmd->m_pTarget->dwTargetID, (int)pCmd->m_fMaxRange))
        {
            StopNavigator(FALSE);
            pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
            return TRUE;
        }
        DWORD dwTargetID = pCmd->m_pTarget->dwTargetID;
        if (m_pOwner->m_AutoNavigator.m_dwTargetID != dwTargetID)
        {
            m_pOwner->m_AutoNavigator.SetTarget(dwTargetID, (WORD)pCmd->m_fMinRange,
                                                (WORD)pCmd->m_fMaxRange);
        }
        return TRUE;
    }

    case AUTO_CMD_STATE_EXECUTE:
    {
        if (!CheckTarget(pCmd))
            return FALSE;
        if (!pCmd->m_pChainSkill && !HasSkill(pCmd))
            return FALSE;
        if (CheckSkillPreEngageCondition_2(m_pOwner, pCmd->m_pTarget, 0x91, NULL))
            return FALSE;
        const RefSkill* pSkill;
        if (pCmd->m_pChainSkill)
        {
            pSkill = FindRefSkill(SkillRow(pCmd->m_pSkill)->ID);
            if (!pSkill)
                return FALSE;
        }
        else
        {
            pSkill = SkillBlockOf(m_pOwner)->FindUsableSkill(SkillRow(pCmd->m_pSkill)->ID);
            if (!pSkill)                        // no longer usable: the command ends
                return FALSE;
        }
        Skill::sSkillActor* pSummon = m_pOwner->m_SkillBlock.m_pSummonAction;
        if (pSummon && pSkill->ParamValueAt(SKILLPTR_att))
        {
            Skill::sHawkAttackData* pHawk = pSummon->pData->pHawkAttack;
            if (!pHawk)
            {
                m_pOwner->m_SkillBlock.m_pSummonAction = NULL;
            }
            else
            {
                pHawk->dwStartTick = GetTickCount();
                pHawk->dwTargetID = pCmd->m_pTarget->dwTargetID;
            }
        }
        if (!PushCast(m_pOwner, pCmd->m_pTarget))
            return FALSE;
        pCmd->SetState(AUTO_CMD_STATE_WAIT);
        if ((DWORD)SkillRow(pSkill)->Basic_ChainCode > 0)
        {
            pCmd->m_pChainSkill = pSkill;
            pCmd->m_dwChainWait = (DWORD)SkillRow(pSkill)->Action_ActionDuration;
            if (pCmd->m_dwChainTime > 0)
            {
                if (pCmd->m_dwChainWait > pCmd->m_dwChainTime)
                {
                    pCmd->m_dwChainWait -= pCmd->m_dwChainTime;
                    pCmd->m_dwChainExtra += pCmd->m_dwChainTime;
                    pCmd->m_dwChainTime = 0;
                }
                else
                {
                    pCmd->m_dwChainTime -= pCmd->m_dwChainWait;
                    pCmd->m_dwChainWait = 0;
                }
            }
            return TRUE;
        }
        pCmd->m_pChainSkill = NULL;
        return TRUE;
    }

    case AUTO_CMD_STATE_WAIT:
    {
        const RefSkill* pSkill = pCmd->m_pSkill;
        if (!pSkill)
            return FALSE;
        DWORD dwWait;
        if (pCmd->m_pChainSkill)
        {
            dwWait = pCmd->m_dwChainWait;
        }
        else
        {
            dwWait = (DWORD)SkillRow(pSkill)->Action_ActionDuration
                   + (DWORD)SkillRow(pSkill)->Action_CastingTime;
            if (SkillRow(pSkill)->Action_AutoAttackType && m_listCmd.size() == 1)
                dwWait += pCmd->m_dwChainExtra;
        }
        if (m_pOwner->m_SkillBlock.m_pCasting && !SkillExt(pSkill, 0x284))
            return TRUE;
        if (GetTickCount() - pCmd->m_dwStateTime <= dwWait)
            return TRUE;
        if (pCmd->m_pChainSkill)
        {
            pCmd->m_pSkill = FindRefSkill((DWORD)SkillRow(pCmd->m_pChainSkill)->Basic_ChainCode);
            pCmd->SetState(AUTO_CMD_STATE_EXECUTE);
            return TRUE;
        }
        if (SkillRow(pSkill)->Action_AutoAttackType != 1)
            return FALSE;
        // The auto attack after the skill: a living target that is not in motion 8. The size
        // is tested twice as the original does.
        if (!pCmd->m_pTarget->vecTargets.size())
            return FALSE;
        if (pCmd->m_pTarget->vecTargets.size() >= 1 && pCmd->m_pTarget->vecTargets.size() >= 1)
        {
            CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->vecTargets.at(0).dwGameID);
            if (!pTarget)
                return FALSE;
            if (pTarget->GetLifeState() != 1)
                return FALSE;
            if (pTarget->IsChar() && pTarget->GetMotionState() == 8)
                return FALSE;
        }
        if (m_listCmd.size() != 1)
            return FALSE;
        sAutoCommand* pAttack = sAutoCommand::New();
        pAttack->m_byType = AUTO_CMD_ATTACK;
        pAttack->m_pTarget = pCmd->m_pTarget;
        pAttack->SetState(AUTO_CMD_STATE_NEW);
        pCmd->m_pTarget = NULL;
        if (Push(pAttack))
            sAutoCommand::Delete(&pAttack);
        return FALSE;
    }

    default:
        BSAssertFail();
        return FALSE;
    }
}

// ---------------------------------------------------------------------------------------------
// CGCharAutoCommandActor: the range refresh

void CGCharAutoCommandActor::RefreshRange()
{
    if (!m_listCmd.size())
        return;
    sAutoCommand* pCmd = m_listCmd.front();

    if (pCmd->m_byType == AUTO_CMD_ATTACK && pCmd->m_nState != AUTO_CMD_STATE_NEW)
    {
        pCmd->m_pTarget->dwSkillID = m_pOwner->m_SkillBlock.GetBasicAttackSkillID();
        const RefSkill* pSkill = FindRefSkill(pCmd->m_pTarget->dwSkillID);
        if (!pSkill)
            return;
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget || !pTarget->IsChar())
            return;
        pCmd->m_fMinRange = (float)RadiusSum(pTarget, m_pOwner);
        pCmd->m_fMaxRange = (float)RadiusSum(m_pOwner, pTarget);
        AddSkillRange(pCmd, m_pOwner, pSkill, FALSE);
    }
    else if (pCmd->m_byType == AUTO_CMD_SKILL && pCmd->m_nState != AUTO_CMD_STATE_NEW)
    {
        const RefSkill* pSkill = pCmd->m_pSkill;
        if (!pSkill)
            return;
        CGObjChar* pTarget = CGame::FindObjectByID(pCmd->m_pTarget->dwTargetID);
        if (!pTarget || !pTarget->IsChar())
            return;
        const DWORD* pFlags = SkillExtPtr(pSkill, 0x39C);
        if (pFlags && (*(const BYTE*)pFlags & 1))
        {
            pCmd->m_fMinRange = 0.0f;
            pCmd->m_fMaxRange = (float)RadiusSum(pTarget, m_pOwner);
        }
        else
        {
            pCmd->m_fMinRange = (float)RadiusSum(m_pOwner, pTarget);
            pCmd->m_fMaxRange = (float)RadiusSum(m_pOwner, pTarget);
            AddSkillRange(pCmd, m_pOwner, pSkill, TRUE);
        }
    }
    else
    {
        return;
    }

    CGCharAutoNavigator& nav = m_pOwner->m_AutoNavigator;
    if (nav.m_dwTargetID == pCmd->m_pTarget->dwTargetID)
        nav.SetRange((WORD)pCmd->m_fMinRange, (WORD)pCmd->m_fMaxRange);
}

// ---------------------------------------------------------------------------------------------
// Helpers

WORD CGObjChar::GetDefaultRange()
{
    return (WORD)(int)GetRefParam(33);
}

GOBJ_PLACE* CGObjPC::CopyPlace2284(GOBJ_PLACE* pOut)
{
    CGObjChar* pPC = this;
    const GOBJ_PLACE& place = static_cast<CGObjPC*>(pPC)->m_Place2284;
    pOut->dw00 = place.dw00;
    pOut->dw04 = place.dw04;
    pOut->wRegionID = place.wRegionID;
    pOut->x = place.x;
    pOut->y = place.y;
    pOut->z = place.z;
    return pOut;
}

CGCharAutoNavigator::CGCharAutoNavigator()
{
    m_pOwner = NULL;
    m_dwTargetID = 0;
    m_dwChaserID = 0;
}

CGCharAutoNavigator::~CGCharAutoNavigator()
{
    Release();
}

BOOL CGCharAutoNavigator::SetOwner(CGObjChar* pOwner)
{
    m_pOwner = pOwner;
    return TRUE;
}

void CGCharAutoNavigator::Release()
{
    m_pOwner = NULL;
    m_dwTargetID = 0;
    m_wMinRange = 0;
    m_wMaxRange = 0;
    m_by10 = 0;
    m_dwLastUpdate = 0;
    m_dwChaserID = 0;
}

void CGCharAutoNavigator::SetRange(WORD wMinRange, WORD wMaxRange)
{
    m_wMinRange = wMinRange;
    m_wMaxRange = wMaxRange;
}

BOOL CGCharAutoNavigator::HasTarget()
{
    return CGame::FindObjectByID(m_dwTargetID) != NULL;
}

void CGCharAutoNavigator::ClearTarget()
{
    if (!m_dwTargetID)
        return;
    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTargetID);
    if (pTarget && pTarget->IsChar())
        pTarget->m_AutoNavigator.m_dwChaserID = 0;
    m_dwTargetID = 0;
}

BOOL CGCharAutoNavigator::SetTarget(DWORD dwTargetID, WORD wMinRange, WORD wMaxRange)
{
    if (CastLock(m_pOwner))
        return FALSE;
    CGObjChar* pTarget = CGame::FindObjectByID(dwTargetID);
    if (!pTarget)
        return FALSE;
    ClearTarget();
    pTarget->IsPC();
    if (pTarget->IsPC())
        pTarget->m_AutoNavigator.m_dwChaserID = m_pOwner->m_dwGameID;
    m_dwTargetID = dwTargetID;
    m_wMinRange = wMinRange;
    m_wMaxRange = wMaxRange;
    if (wMaxRange == wMinRange && wMinRange < 10)
        m_wMaxRange = wMaxRange + 2;
    m_dwLastUpdate = 0;
    return TRUE;
}

void CGCharAutoNavigator::Stop(BOOL bStopMove)
{
    if (m_pOwner->IsMoving())
        m_pOwner->StopMove(m_pOwner->GetMoveAngle(), bStopMove);
    if (m_pOwner)
        m_pOwner->GetLifeState();
    ClearTarget();
}

void CGCharAutoNavigator::Update()
{
    if (!m_dwTargetID)
        return;
    if (!HasTarget())
    {
        Stop(TRUE);
        return;
    }
    if (GetTickCount() - m_dwLastUpdate < 100)
        return;
    if (m_pOwner->GetLifeState() == 2)
    {
        Stop(TRUE);
        return;
    }
    m_dwLastUpdate = GetTickCount();

    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTargetID);
    if (!pTarget)
        BSAssertFail();

    // A structure is approached at the place +0x2284 of the player.
    GOBJ_PLACE dest;
    if (pTarget->IsSiegeStruct() && m_pOwner->IsPC())
    {
        GOBJ_PLACE place;
        dest = *static_cast<CGObjPC*>(m_pOwner)->CopyPlace2284(&place);
    }
    else
    {
        dest = pTarget->GetPlace();
    }
    Vector3 vFrom;
    vFrom.x = m_pOwner->GetPlace().x;
    vFrom.y = m_pOwner->GetPlace().y;
    vFrom.z = m_pOwner->GetPlace().z;
    WORD wOwnerRegion;
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &dest.pos, &vFrom, m_pOwner->GetRegionID(&wOwnerRegion),
                     &dest.wRegionID);
    float fDist = vOffset.Length();
    if (fDist > 1000.0)
    {
        Stop(TRUE);
        return;
    }

    int nRadius = m_pOwner->GetBCRadius();
    if (pTarget->IsChar())
        nRadius += pTarget->GetBCRadius();

    GOBJ_POSITION pos;
    GOBJ_MOVE_INFO move;
    if ((float)(nRadius - 4) > fDist && nRadius < m_wMinRange)
    {
        // Too close: one radius back, away from the target (Y left as it is).
        vOffset.Normalize();
        float fStep = (float)nRadius;
        Vector3 vPos;
        vPos.x = m_pOwner->GetPlace().x - vOffset.x * fStep;
        vPos.y = (float)(m_pOwner->GetPlace().y - 0.0 * fStep);
        vPos.z = m_pOwner->GetPlace().z - fStep * vOffset.z;
        WORD wRegionID = *m_pOwner->GetRegionID(&wOwnerRegion);
        RegionID::Normalize(&vPos, &wRegionID);
        FillMove(&move, wRegionID, &vPos);
        GetSingleton_CMap();
        if (!CMap::FindRegion((DWORD*)m_pOwner->GetWorldID(&pos), wRegionID))
        {
            Stop(TRUE);
            return;
        }
        CMsg* pMsg = AllocMoveCmd(m_pOwner, TRUE);
        if (!pMsg)
            BSAssertFail();
        move.Write(pMsg, FALSE);
        if (!m_pOwner->m_pCmdSource->PushCmd(pMsg))
        {
            pMsg->SkipRemaining();
            m_pOwner->m_pCmdSource->ReleaseCmdMsg(pMsg);
        }
        return;
    }

    if (!((float)m_wMaxRange < fDist))
        return;

    // Too far: towards the target until the minimum range.
    vOffset.Normalize();
    if (m_pOwner->IsMoving())
    {
        // Already heading there (15 degrees at most).
        float fDot = (float)(vOffset.x * m_pOwner->m_vDir.x + m_pOwner->m_vDir.y * 0.0
                             + m_pOwner->m_vDir.z * vOffset.z);
        if (acos(fDot) < 0.2617994f)
            return;
    }
    float fStep = fDist > (float)m_wMinRange ? fDist - (float)m_wMinRange : fDist;
    Vector3 vPos;
    vPos.x = m_pOwner->GetPlace().x + vOffset.x * fStep;
    vPos.y = (float)(m_pOwner->GetPlace().y + 0.0 * fStep);
    vPos.z = m_pOwner->GetPlace().z + fStep * vOffset.z;
    WORD wRegionID = *m_pOwner->GetRegionID(&wOwnerRegion);
    RegionID::Normalize(&vPos, &wRegionID);
    GetSingleton_CMap();
    if (!CMap::FindRegion((DWORD*)m_pOwner->GetWorldID(&pos), wRegionID))
    {
        Stop(TRUE);
        return;
    }
    FillMove(&move, wRegionID, &vPos);
    CMsg* pMsg = AllocMoveCmd(m_pOwner, FALSE);
    if (!pMsg)
        BSAssertFail();
    move.Write(pMsg, FALSE);
    if (!m_pOwner->m_pCmdSource->PushCmd(pMsg))
    {
        pMsg->SkipRemaining();
        m_pOwner->m_pCmdSource->ReleaseCmdMsg(pMsg);
        return;
    }
    if (m_pOwner->GetMotionState() == 3)
        return;
    // Running (motion 3).
    pMsg = m_pOwner->m_pCmdSource->AllocCmdMsg(0x704F);
    BYTE byMotion = 3;
    pMsg->WriteBytes(&byMotion, 1);
    if (!m_pOwner->m_pCmdSource->PushCmd(pMsg))
    {
        pMsg->SkipRemaining();
        m_pOwner->m_pCmdSource->ReleaseCmdMsg(pMsg);
    }
}
