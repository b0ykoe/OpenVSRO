#include "SR_GameServer/AISkill.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/ReferenceData.h"         // RefAISkill
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AITactics.h"               // AI::CTactics, g_dwAITick
#include "SR_GameServer/GameAI.h"                  // CGObj::GetPlaceDistance
#include "SR_GameServer/GCharAbnormalStatusMgr.h"  // GObjChar_Slot304
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjMob.h"                 // CGObjMob::GetSummonedValue
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/SkillData.h"               // Skill::sSkillPreEngageData

// AISkill.cpp: AI::CAIExecConditioner and AI::CAISkill with its kinds (0x5610B0 .. 0x562DE0).

// ---------------------------------------------------------------------------------------------
// Provided by the skill part (GS62 / GS65)

// sub_59B480 is CGCharSkillBlock::PreEngage (GCharSkillBlock.h).

// 0xC82624: 1 while the dead skill of a seal stone is logged.
DWORD g_bLogDeadSkill = 0;

using AI::CTactics;

namespace
{

// The fields of a skill (RefSkill) the AI reads.
inline DWORD Skill_GetID(const RefSkill* p)                  // +04
{
    return (DWORD)p->ID;
}
inline DWORD Skill_GetDelay(const RefSkill* p)               // +7C
{
    return (DWORD)p->Action_ReuseDelay;
}
inline WORD Skill_GetRange(const RefSkill* p)                // +92
{
    return (WORD)p->Action_Range;
}
inline BYTE Skill_HasTarget(const RefSkill* p)               // +9C
{
    return p->TargetGroup_Enemy_P;
}
inline WORD Skill_GetWeight(const RefSkill* p)               // +164
{
    return (WORD)p->AI_AttackChance;
}
inline BYTE Skill_GetAIType(const RefSkill* p)               // +166 'D', 'S', 'X', 'Y'
{
    return p->AI_SkillType;
}
inline DWORD Skill_GetSummon(const RefSkill* p)              // +354
{
    return p->ParamValueAt(0x354) != NULL;
}
inline DWORD Skill_Get4A4(const RefSkill* p)                 // +4A4
{
    return p->ParamValueAt(0x4A4) != NULL;
}
inline DWORD Skill_GetWait(const RefSkill* p)                // +578
{
    return p->ParamValueAt(0x578) != NULL;
}

inline const RefSkill* ToSkill(DWORD_PTR dwSkill)
{
    return (const RefSkill*)dwSkill;
}

// The code name of the reference object of an object (the record +0x34, its reference +0x18,
// the std::string +0x10).
inline const char* GObj_RefCodeName(CGObjChar* pObj)
{
    return ((const CInstanceObj*)pObj->m_pRecord)->m_pRefObj->CodeName128.c_str();
}

// The attack range of a skill against the target from the owner's battle radius (+158): the
// skill range + the target's BC radius + the tactics' BC radius less the distance.
inline float Skill_RangeLeft(const RefSkill* pSkill, CTactics* pTactics, CGObjChar* pTarget,
                             float fDist)
{
    float fBCRadius = pTactics->m_fBCRadius;
    int nTargetBC = (int)pTarget->GetBCRadius();
    float fReach = (float)((double)nTargetBC + ((double)Skill_GetRange(pSkill) + fBCRadius));
    return (float)(fReach - fDist);
}

// The skill vector of a summoned value of C (5 'X', 6 'Y').
template <class T>
inline T* SummonC_Select(CGObjChar* pOwner, T* pX, T* pY, T* pDefault)
{
    BYTE byValue = ((CGObjMob*)pOwner)->GetSummonedValue();
    if (byValue == 5)
        return pX;
    if (byValue == 6)
        return pY;
    return pDefault;
}

// One weighted entry of CAISkill_Basic::ChooseSkill.
struct AI_SKILL_WEIGHT
{
    const RefSkill*   pSkill;
    DWORD               dwSum;
};

} // namespace

// ---------------------------------------------------------------------------------------------
// AI::CAIExecConditioner

float AI::AI_GetOwnerHPPercent(CTactics* pTactics)
{
    if (!pTactics->m_pOwner)
        return 0.0f;
    float fCur = (float)((double)pTactics->m_pOwner->GetCurHP() * 100.0);
    return (float)(fCur / (double)pTactics->m_pOwner->GetMaxHP());
}

BYTE AI::CAIExecConditioner::Check(CTactics* pTactics)
{
    if (!m_bEnabled)
        return 0;
    if (!m_pSkill)
    {
        BSAssertFail();
    }
    else if (m_pAISkill)
    {
        BYTE byType = m_pAISkill->b20;
        if (!byType)
            return CheckHP(pTactics);
        if (byType == 1)
        {
            if (!m_dwTime)
            {
                m_dwTime = g_dwAITick;
                return 0;
            }
            if (!m_bSynced)
            {
                DWORD dwNow = g_dwAITick;
                DWORD dwPhase = (dwNow - m_dwTime) % m_pAISkill->dw24;
                m_bSynced = 1;
                m_dwTime = dwNow - dwPhase;
            }
            if ((!(m_pAISkill->dw28 & 1) || m_dwTime)
                && g_dwAITick - m_pAISkill->dw24 < m_dwTime)
                return 0;
            m_dwTime = g_dwAITick;
            return 1;
        }
        BSAssertFail();
        return 0;
    }
    if (m_pAISkill)
        return 0;
    BSAssertFail();
    return 0;
}

BYTE AI::CAIExecConditioner::CheckHP(CTactics* pTactics)
{
    float fHP = AI_GetOwnerHPPercent(pTactics);
    if ((double)m_pAISkill->dw24 < fHP)
        return 0;
    m_bEnabled = 0;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// AI::CAISkill

AI::CAISkill::~CAISkill()
{
    // The vftable is the base's here: slot 2 is CAISkill::Clear.
    CAISkill::Reset();
}

void AI::CAISkill::Reset()
{
    Clear();
    m_vecCond.erase(m_vecCond.begin(), m_vecCond.end());
    m_vecSkill.erase(m_vecSkill.begin(), m_vecSkill.end());
    m_vecSelfSkill.erase(m_vecSelfSkill.begin(), m_vecSelfSkill.end());
    m_vecDeadSkill.erase(m_vecDeadSkill.begin(), m_vecDeadSkill.end());
}

int AI::CAISkill::Clear()
{
    m_dwTarget = 0;
    m_dw48 = 0;
    m_b4C = 0;
    return 0;
}

void AI::CAISkill::AddCondSkill(CondVector* pVec, const RefSkill* pSkill,
                                const RefAISkill* pAISkill)
{
    // The count is computed in 16 bits (signed) by the original.
    WORD wCount = (WORD)((short)(WORD)(pVec->size() * sizeof(CAIExecConditioner)) / 24);
    pVec->resize(wCount + 1, CAIExecConditioner());
    pVec->at(wCount).Set(pSkill, pAISkill);
}

void AI::CAISkill::AddSkill(const RefSkill* pSkill, const RefAISkill* pAISkill)
{
    if (pAISkill)
    {
        AddCondSkill(&m_vecCond, pSkill, pAISkill);
        return;
    }
    BYTE byType = Skill_GetAIType(pSkill);
    if (byType == 'D')
        m_vecDeadSkill.push_back(pSkill);
    else if (byType == 'S')
        m_vecSelfSkill.push_back(pSkill);
    else
        m_vecSkill.push_back(pSkill);
}

int AI::CAISkill::Slot11()
{
    for (CondVector::iterator it = m_vecCond.begin(); it != m_vecCond.end(); ++it)
        it->Unsync();
    // The original leaves the end of the vector in eax (0 here for an empty one).
    return m_vecCond.empty() ? 0 : 1;
}

void AI::CAISkill::SendSkillCmds(CTactics* pTactics)
{
    for (SkillVector::iterator it = m_vecSelfSkill.begin(); it != m_vecSelfSkill.end(); ++it)
    {
        const RefSkill* pSkill = *it;
        CMsg* pMsg = pTactics->AllocCmdMsg(0x7070);
        BYTE byZero = 0;
        pMsg->WriteBytes(&pSkill->ID, 4);
        pMsg->WriteBytes(&byZero, 1);
        pTactics->PushCmd(pMsg);
    }
}

void AI::CAISkill::UseDeadSkill(CGObjChar* pOwner)
{
    if (CompareStringA(0x400, 0, GObj_RefCodeName(pOwner), 16, "MOB_RM_SEALSTONE", 16) == 2)
    {
        DWORD dwAttacker = pOwner->m_dwLastAttackerID;
        g_bLogDeadSkill = 1;
        LogPrintf(0x3000000, "EngagedDeadSkill [target:%s][skillcount:%d][attacker:%d]",
                  GObj_RefCodeName(pOwner), (int)m_vecDeadSkill.size(), dwAttacker);
    }
    if (pOwner->m_dwLastAttackerID)
    {
        float fRandom = (float)((double)rand() / 32767.0);
        float fTarget = (float)(fRandom * 100.0 + 0.0);
        float fSum = 0.0f;
        for (SkillVector::iterator it = m_vecDeadSkill.begin(); it != m_vecDeadSkill.end();
             ++it)
        {
            const RefSkill* pSkill = *it;
            WORD wWeight = Skill_GetWeight(pSkill);
            fSum = (float)(fSum + (double)wWeight);
            if (wWeight && fSum < fTarget)
                continue;
            Skill::sSkillPreEngageData* pBlock = Skill::sSkillPreEngageData::New();
            DWORD dwTargetID;
            BYTE bTarget;
            if (Skill_HasTarget(pSkill))
            {
                dwTargetID = pOwner->m_dwLastAttackerID;
                bTarget = 1;
            }
            else
            {
                dwTargetID = 0;
                bTarget = 0;
            }
            pBlock->Init(Skill_GetID(pSkill), dwTargetID, bTarget);
            if (g_bLogDeadSkill)
            {
                LogPrintf(0x3000000,
                          "EngagedDeadSkill->PreEngage [target:%s][skillid:%d][attacker:%d]",
                          GObj_RefCodeName(pOwner), Skill_GetID(pSkill),
                          pOwner->m_dwLastAttackerID);
            }
            pOwner->m_SkillBlock.PreEngage(pBlock);
            break;
        }
    }
    if (g_bLogDeadSkill)
        g_bLogDeadSkill = 0;
}

bool AI::CAISkill::SetCurrentSkill(const RefSkill* pSkill)
{
    bool bWait = Skill_GetWait(pSkill) != 0;
    m_b4C = bWait;
    return bWait;
}

// ---------------------------------------------------------------------------------------------
// AI::CAISkill_Basic

AI::CAISkill_Basic::CAISkill_Basic()
{
    m_apfnCheck[0] = &CAISkill_Basic::CheckRange;
    m_apfnCheck[1] = &CAISkill_Basic::CheckAhead;
}

AI::CAISkill_Basic::~CAISkill_Basic()
{
    m_apfnCheck[0] = NULL;
    m_apfnCheck[1] = NULL;
}

int AI::CAISkill_Basic::Clear()
{
    CAISkill::Clear();
    return Slot09(0);
}

void AI::CAISkill_Basic::SetSkill(DWORD_PTR dwSkill)
{
    if (!dwSkill)
        return;
    DWORD dwLast = m_dw48;
    m_dwTarget = dwSkill;
    DWORD dwRandom = 2 * dwLast / 10;
    if (dwRandom >= 500)
    {
        if (dwRandom >= 2000)
            dwRandom = 2000;
    }
    else
    {
        dwRandom = 500;
    }
    m_dw48 = rand() % (dwRandom + 1) + Skill_GetDelay(ToSkill(m_dwTarget));
}

int AI::CAISkill_Basic::Slot06(CTactics* pTactics)
{
    m_dwTarget = 0;
    return 0;
}

int AI::CAISkill_Basic::Slot09(int nParam)
{
    m_bPathMode = (BYTE)nParam;
    return (BYTE)nParam;
}

BYTE AI::CAISkill_Basic::Slot10()
{
    return m_bPathMode;
}

BYTE AI::CAISkill_Basic::ChooseCondSkill(CTactics* pTactics, CGObjChar* pTarget,
                                         DWORD_PTR* pdwSkill)
{
    if (m_vecCond.empty())
        return 0;
    for (CondVector::iterator it = m_vecCond.begin(); it != m_vecCond.end(); ++it)
    {
        if (it->Check(pTactics) == 1)
        {
            *pdwSkill = (DWORD_PTR)it->m_pSkill;
            SetSkill((DWORD_PTR)it->m_pSkill);
            return 1;
        }
    }
    return 0;
}

BYTE AI::CAISkill_Basic::ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill)
{
    if (!pTactics || !pTarget)
        return 0;
    if (m_vecSkill.empty() && m_vecCond.empty())
        return 0;
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        return 0;
    *pdwSkill = 0;
    BYTE byResult = ChooseCondSkill(pTactics, pTarget, pdwSkill);
    if (byResult == 1)
        return byResult;

    float fDist = ((CGObj*)pOwner)->GetPlaceDistance((CGObj*)pTarget);
    DWORD dwCount = (DWORD)m_vecSkill.size();
    AI_SKILL_WEIGHT zero = { NULL, 0 };
    std::vector<AI_SKILL_WEIGHT> vecWeight(dwCount, zero);
    DWORD dwUsed = 0;
    DWORD dwSum = 0;
    for (DWORD i = 0; i < dwCount; ++i)
    {
        const RefSkill* pSkill = m_vecSkill.at(i);
        if (!pSkill || !Skill_GetWeight(pSkill))
            continue;
        DWORD dwWeight = Skill_GetWeight(pSkill);
        float fLeft = Skill_RangeLeft(pSkill, pTactics, pTarget, fDist);
        // A skill that reaches the target weighs half of the range left more.
        if (fLeft > 0.0)
            dwWeight += (int)(fLeft * 5.0 / 10.0);
        dwSum += dwWeight;
        vecWeight.at(dwUsed).dwSum = dwSum;
        vecWeight.at(dwUsed).pSkill = pSkill;
        ++dwUsed;
    }
    DWORD dwPick = (DWORD)abs(rand()) % (dwSum + 1);
    for (DWORD i = 0; i < dwUsed; ++i)
    {
        if (vecWeight.at(i).dwSum >= dwPick)
        {
            *pdwSkill = (DWORD_PTR)vecWeight.at(i).pSkill;
            break;
        }
    }
    SetSkill(*pdwSkill);
    return m_dwTarget != 0;
}

BYTE AI::CAISkill_Basic::CanUseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill)
{
    if (dwSkill && (Skill_GetSummon(ToSkill(dwSkill)) || Skill_Get4A4(ToSkill(dwSkill))))
        return 1;
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        BSAssertFail();
    BYTE byCheck = 1;
    BOOL bTargetMoves = pTarget->IsMoving();
    BOOL bOwnerMoves = pOwner->IsMoving();
    if (!m_bPathMode || bTargetMoves == 1 || (!bTargetMoves && !bOwnerMoves))
        byCheck = 0;
    return (this->*m_apfnCheck[byCheck])(pTactics, pTarget, dwSkill);
}

BYTE AI::CAISkill_Basic::CheckRange(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill)
{
    int nDist = (int)((CGObj*)pTactics->m_pOwner)->GetPlaceDistance((CGObj*)pTarget);
    return nDist <= (int)pTactics->m_fBattleRange;
}

BYTE AI::CAISkill_Basic::CheckAhead(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill)
{
    GOBJ_PLACE place;
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = 0;
    if (!pTactics->m_pOwner->IsMoving())
        return 0;
    // The move target of the owner (CGObjChar +156 the region, +158 .. +160 the integer
    // position).
    const BYTE* pOwner = (const BYTE*)pTactics->m_pOwner;
    place.wRegionID = ((const CGObjPC*)pOwner)->m_Move.wRegionID;
    place.x = (float)((const CGObjPC*)pOwner)->m_Move.x;
    place.y = (float)((const CGObjPC*)pOwner)->m_Move.y;
    place.z = (float)((const CGObjPC*)pOwner)->m_Move.z;
    return pTactics->IsAhead(&place);
}

// ---------------------------------------------------------------------------------------------
// AI::CAISkill_Unique_Summon_A / B: Clear (0x562520) and Slot06 (0x562540) are one code each.

namespace
{

inline void Summon_OnClear(DWORD* pdwSummonTime)
{
    *pdwSummonTime = 0;
}

inline INT_PTR Summon_Slot06(DWORD_PTR* pdwTarget, DWORD* pdwSummonTime, CTactics* pTactics)
{
    INT_PTR nResult = (INT_PTR)*pdwTarget;
    if (nResult)
    {
        if (Skill_GetSummon(ToSkill(*pdwTarget)))
        {
            *pdwSummonTime = g_dwAITick;
            nResult = (INT_PTR)pTactics;
            pTactics->m_dwB0 = 0;
        }
        *pdwTarget = 0;
    }
    return nResult;
}

// The HP grade share of the damage +B0 (percent of the owner's maximum HP; 1 at least).
inline double Summon_DamagePercent(CTactics* pTactics, CGObjChar* pOwner)
{
    int nMaxHP = pOwner->GetMaxHP();
    if (!nMaxHP)
        BSAssertFail();
    if (nMaxHP <= 1)
        nMaxHP = 1;
    return (double)pTactics->m_dwB0 / (double)nMaxHP * 100.0;
}

} // namespace

AI::CAISkill_Unique_Summon_A::CAISkill_Unique_Summon_A()
{
    m_dwSummonTime = 0;
    m_vecSummonSkill.resize(4);
}

int AI::CAISkill_Unique_Summon_A::Clear()
{
    int nResult = CAISkill_Basic::Clear();
    Summon_OnClear(&m_dwSummonTime);
    return nResult;
}

void AI::CAISkill_Unique_Summon_A::AddSkill(const RefSkill* pSkill,
                                            const RefAISkill* pAISkill)
{
    if (pAISkill)
    {
        AddCondSkill(&m_vecCond, pSkill, pAISkill);
        return;
    }
    if (!Skill_GetSummon(pSkill))
    {
        m_vecSkill.push_back(pSkill);
        return;
    }
    float fRatio = (float)((double)Skill_GetWeight(pSkill) / 100.0);
    BYTE byGrade;
    if (fRatio < 0.2)
        byGrade = 3;
    else if (fRatio < 0.4)
        byGrade = 3;
    else if (fRatio < 0.6)
        byGrade = 2;
    else if (fRatio < 0.8)
        byGrade = 1;
    else
        byGrade = 0;
    if (!m_vecSummonSkill.at(byGrade))
        m_vecSummonSkill.at(byGrade) = pSkill;
}

int AI::CAISkill_Unique_Summon_A::Slot06(CTactics* pTactics)
{
    return (int)Summon_Slot06(&m_dwTarget, &m_dwSummonTime, pTactics);
}

BYTE AI::CAISkill_Unique_Summon_A::ChooseSkill(CTactics* pTactics, CGObjChar* pTarget,
                                               DWORD_PTR* pdwSkill)
{
    if (!pTactics || !pTarget || m_vecSkill.empty())
        return 0;
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        return 0;
    if (Summon_DamagePercent(pTactics, pOwner) < 10.0)
        return CAISkill_Basic::ChooseSkill(pTactics, pTarget, pdwSkill);
    switch (pTactics->GetHPGrade())
    {
    case 0:
    case 1:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(3);
        break;
    case 2:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(2);
        break;
    case 3:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(1);
        break;
    case 4:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(0);
        break;
    default:
        BSAssertFail();
        break;
    }
    if (!*pdwSkill)
        return CAISkill_Basic::ChooseSkill(pTactics, pTarget, pdwSkill);
    SetSkill(*pdwSkill);
    return 1;
}

AI::CAISkill_Unique_Summon_B::CAISkill_Unique_Summon_B()
{
    m_dwSummonTime = 0;
}

int AI::CAISkill_Unique_Summon_B::Clear()
{
    int nResult = CAISkill_Basic::Clear();
    Summon_OnClear(&m_dwSummonTime);
    return nResult;
}

void AI::CAISkill_Unique_Summon_B::AddSkill(const RefSkill* pSkill,
                                            const RefAISkill* pAISkill)
{
    if (pAISkill)
    {
        AddCondSkill(&m_vecCond, pSkill, pAISkill);
        return;
    }
    if (Skill_GetSummon(pSkill))
        m_vecSummonSkill.push_back(pSkill);
    else
        m_vecSkill.push_back(pSkill);
}

int AI::CAISkill_Unique_Summon_B::Slot06(CTactics* pTactics)
{
    return (int)Summon_Slot06(&m_dwTarget, &m_dwSummonTime, pTactics);
}

BYTE AI::CAISkill_Unique_Summon_B::ChooseSkill(CTactics* pTactics, CGObjChar* pTarget,
                                               DWORD_PTR* pdwSkill)
{
    if (!pTactics || !pTarget || m_vecSkill.empty())
        return 0;
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        return 0;
    if (Summon_DamagePercent(pTactics, pOwner) < 10.0)
        return CAISkill_Basic::ChooseSkill(pTactics, pTarget, pdwSkill);
    DWORD dwBase = rand() % 1000 < 500 ? 0 : 4;
    switch (pTactics->GetHPGrade())
    {
    case 0:
    case 1:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(dwBase + 2);
        break;
    case 2:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(dwBase + 1);
        break;
    case 3:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(dwBase);
        break;
    case 4:
        *pdwSkill = (DWORD_PTR)m_vecSummonSkill.at(3);
        break;
    default:
        BSAssertFail();
        break;
    }
    SetSkill(*pdwSkill);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// AI::CAISkill_Unique_Summon_C

AI::CAISkill_Unique_Summon_C::CAISkill_Unique_Summon_C()
{
}

void AI::CAISkill_Unique_Summon_C::AddSkill(const RefSkill* pSkill,
                                            const RefAISkill* pAISkill)
{
    BYTE byType = Skill_GetAIType(pSkill);
    if (pAISkill)
    {
        CondVector* pVec;
        if (byType == 'X')
            pVec = &m_vecCondX;
        else if (byType == 'Y')
            pVec = &m_vecCondY;
        else
            pVec = &m_vecCond;
        AddCondSkill(pVec, pSkill, pAISkill);
        return;
    }
    switch (byType)
    {
    case 'D':
        m_vecDeadSkill.push_back(pSkill);
        break;
    case 'S':
        m_vecSelfSkill.push_back(pSkill);
        break;
    case 'X':
        m_vecSkillX.push_back(pSkill);
        break;
    case 'Y':
        m_vecSkillY.push_back(pSkill);
        break;
    default:
        m_vecSkill.push_back(pSkill);
        break;
    }
}

BYTE AI::CAISkill_Unique_Summon_C::ChooseCondSkill(CTactics* pTactics, CGObjChar* pTarget,
                                                   DWORD_PTR* pdwSkill)
{
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        return 0;
    CondVector* pVec = SummonC_Select(pOwner, &m_vecCondX, &m_vecCondY, &m_vecCond);
    if (pVec->empty())
        return 0;
    for (CondVector::iterator it = pVec->begin(); it != pVec->end(); ++it)
    {
        if (it->Check(pTactics) == 1)
        {
            *pdwSkill = (DWORD_PTR)it->m_pSkill;
            SetSkill((DWORD_PTR)it->m_pSkill);
            return 1;
        }
    }
    return 0;
}

BYTE AI::CAISkill_Unique_Summon_C::ChooseSkill(CTactics* pTactics, CGObjChar* pTarget,
                                               DWORD_PTR* pdwSkill)
{
    if (!pTactics || !pTarget || m_vecSkill.empty())
        return 0;
    CGObjChar* pOwner = pTactics->m_pOwner;
    if (!pOwner)
        return 0;
    *pdwSkill = 0;
    BYTE byResult = ChooseCondSkill(pTactics, pTarget, pdwSkill);
    if (byResult == 1)
        return byResult;
    SkillVector* pVec = SummonC_Select(pOwner, &m_vecSkillX, &m_vecSkillY, &m_vecSkill);
    SkillVector vecReach;
    DWORD dwCount = (DWORD)pVec->size();
    float fDist = ((CGObj*)pOwner)->GetPlaceDistance((CGObj*)pTarget);
    for (DWORD i = 0; i < dwCount; ++i)
    {
        const RefSkill* pSkill = pVec->at(i);
        if (pSkill && Skill_GetWeight(pSkill)
            && Skill_RangeLeft(pSkill, pTactics, pTarget, fDist) > 0.0)
            vecReach.push_back(pSkill);
    }
    if (!vecReach.empty())
    {
        DWORD dwPick = (DWORD)abs(rand()) % (DWORD)vecReach.size();
        const RefSkill* pSkill = vecReach.at(dwPick);
        *pdwSkill = (DWORD_PTR)pSkill;
        SetSkill((DWORD_PTR)pSkill);
    }
    return m_dwTarget != 0;
}

BYTE AI::CAISkill_Unique_Summon_C::CanUseSkill(CTactics* pTactics, CGObjChar* pTarget,
                                               DWORD_PTR dwSkill)
{
    if (m_dwTarget && (Skill_GetSummon(ToSkill(m_dwTarget)) || Skill_Get4A4(ToSkill(m_dwTarget))))
        return 1;
    return CAISkill_Basic::CanUseSkill(pTactics, pTarget, dwSkill);
}
