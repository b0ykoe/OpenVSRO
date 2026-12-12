#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/skill/SkillGlobal.h"     // SKILLPTR_*

#include <math.h>
#include <stdlib.h>

#include "BSNet/NetEngineLog.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjMob.h"               // CGObjMob::m_byRarity
#include "SR_GameServer/Party.h"


// 0xCC3F8C
CFormulae g_Formulae;

namespace
{

const char* const FORMULAE_SOURCE_FILE =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\Formulae.cpp";
const char* const FORMULAE_CLAMP_LOG =
    "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d";
const char* const FORMULAE_LOW_DAMAGE_MSG = "ResultDamage is under PhyAttackPoint's 5%%";

const DWORD FORMULAE_CLAMP_LOG_FLAGS = 0x2000001;

// The value of the parameter whose ID the skill field points to; NULL without the field or the
// parameter.
const GOBJ_PARAM_VALUE* FindSkillParam(CGObjChar* pChar, const RefSkill* pSkill,
                                       DWORD dwOffset)
{
    const DWORD* pdwID = pSkill->ParamValueAt((int)dwOffset);
    if (!pdwID)
        return NULL;
    return (const GOBJ_PARAM_VALUE*)pChar->m_SkillBlock.FindParam(*pdwID);
}

// value x (1 + parameter / 100) for the parameter the skill field points to.
float ApplySkillParamRate(float fValue, CGObjChar* pChar, const RefSkill* pSkill,
                          DWORD dwOffset)
{
    const GOBJ_PARAM_VALUE* pValue = FindSkillParam(pChar, pSkill, dwOffset);
    if (pValue)
        fValue = (float)(((double)pValue->dwValue / 100.0 + 1.0) * fValue);
    return fValue;
}

// rand() / 32767 as the binary stores it.
float RandomRate()
{
    return (float)(rand() / 32767.0);
}

// The end of every damage formula: 0 .. 16777215, truncated.
int ClampDamage(float fDamage)
{
    if (fDamage < 0.0)
        fDamage = 0.0f;
    else if (!(fDamage < 16777215.0))
        fDamage = 16777215.0f;
    return (int)fDamage;
}

// The attack points end with 0 .. 999999.
float ClampAttackPoint(float fPoint)
{
    if (fPoint < 0.0)
        return 0.0f;
    if (!(fPoint < 999999.0))
        return 999999.0f;
    return fPoint;
}

// The minimum damage of the float formulas (40E450, 40F1B0): 1 .. 10% of the attack power.
float LowDamageFloat(float fPower)
{
    float fMax = (float)(fPower * 10.0 / 100.0);
    if (!(0.0 < fMax))
        fMax = 1.0f;
    float fRate = RandomRate();
    return (float)((fMax - 1.0) * fRate + 1.0);
}

// The minimum damage of the integer formulas (40E830, 40EBE0, 40F3D0).
float LowDamageInt(float fPower)
{
    int nMax = (int)(fPower * 10.0 / 100.0);
    if (nMax <= 0)
        nMax = 1;
    float fRate = RandomRate();
    return (float)(fRate * (double)(nMax - 1) + 1.0);
}

void SendLowDamageMessage(CGObjChar* pChar)
{
    if (g_bFormulaDebugMessage)
        GObj_Cast(pChar)->OutputChatMsg(FORMULAE_LOW_DAMAGE_MSG);
}

// The random spread of the attack power: the smallest of three random values 0 .. 100.
float RandomSpread()
{
    float fSpread = 100.0f;
    for (int i = 0; i < 3; ++i)
    {
        float fRandom = RandomRate();
        fRandom = (float)(fRandom * 100.0 + 0.0);
        if (fRandom < fSpread)
            fSpread = fRandom;
    }
    return fSpread;
}

// The attack rate moved down or up by the spread.
float SpreadRate(float fRate, float fSpread)
{
    switch (abs(rand()) % 2 + 1)
    {
    case 1:
        fRate = (float)(fRate - fSpread);
        break;
    case 2:
        fRate = (float)(fSpread + fRate);
        break;
    }
    return fRate;
}

float ClampPercent(float fRate)
{
    if (fRate < 0.0)
        fRate = 0.0f;
    else if (!(fRate < 100.0))
        fRate = 100.0f;
    return fRate;
}

// The parameter of the character's table as a multiplier (0 leaves the value).
float ApplyParamFactor(float fValue, CGObjChar* pChar, int nParam)
{
    float fFactor = GObj_Cast(pChar)->GetParam((WORD)nParam);
    if (fFactor != 0.0)
        fValue = (float)(fFactor * fValue);
    return fValue;
}

float ApplyCritical(float fValue, CGObjChar* pAttacker, BYTE byFlags, BOOL bDouble)
{
    float fCritical = 1.0f;
    if (byFlags & 0x04)
        fCritical = (float)(GObj_Cast(pAttacker)->GetParam((WORD)0xBD) + 2.0);
    if (bDouble && (byFlags & 0x02))
        fCritical = (float)(fCritical + fCritical);
    return (float)(fCritical * fValue);
}

// The CLAMP(fValue, 0, fMax) of the experience formulas (with the log of the macro).
float ClampToMaxHP(float fValue, float fMax, int nLine)
{
    if (0.0 > fMax)
    {
        NetEngineLog(FORMULAE_CLAMP_LOG_FLAGS, FORMULAE_CLAMP_LOG, 0.0, (double)fMax,
                     FORMULAE_SOURCE_FILE, nLine);
        fValue = 0.0f;
    }
    else if (0.0 > fValue)
    {
        return 0.0f;
    }
    if (!(fValue < fMax))
        fValue = fMax;
    return fValue;
}

float ClampDamageShare(float fShare)
{
    if (fShare < 0.000001f)
        fShare = 0.000001f;
    else if (!(1.0 > fShare))
        fShare = 1.0f;
    return fShare;
}

// The level rate cost of one level: floor((grade / 10 + 1) x base + 0.5).
int LevelCost(int nGrade, double dBase)
{
    return (int)floor(((double)nGrade / 10.0 + 1.0) * dBase + 0.5);
}

// The grade of a skill level: the mastery level of its first required mastery (unchanged
// without one).
void GetSkillGrade(const RefSkill* pSkill, int* pnGrade)
{
    if (pSkill->ReqCommon_Mastery1)
        *pnGrade = pSkill->ReqCommon_MasteryLevel1;
    else if (pSkill->ReqCommon_Mastery2)
        *pnGrade = pSkill->ReqCommon_MasteryLevel2;
}

} // namespace

// sub_40DA20
float CFormulae::GetMobAttackRate(CGObjChar* pChar) const
{
    float fRate = 1.0f;
    switch (GObj_Cast(pChar)->GetMonsterType())
    {
    case 0:
        break;
    case 1:
        fRate = 1.2f;
        break;
    default:
        BSAssertFail();
        break;
    }
    if ((static_cast<CGObjMob*>(pChar)->m_byRarity & 0x0F) == 6)
        fRate = (float)(fRate * 1.5);
    return fRate;
}

// sub_40DB50
float CFormulae::GetPhyAttackPoint(CGObjChar* pChar, BOOL bMax, const RefSkill* pSkill) const
{
    float fPoint = GObj_Cast(pChar)->GetParam((WORD)(bMax != 0) + 13);
    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    if (pAttack && (pAttack->dwFlags & SKILL_ATTACK_PHYSICAL))
        fPoint = (float)((double)(bMax ? pAttack->dwMax : pAttack->dwMin) + fPoint);
    if (pChar->IsMob())
        fPoint = (float)(GetMobAttackRate(pChar) * fPoint);
    return ClampAttackPoint(fPoint);
}

// sub_40DC10. Without a magical attack block the parameter is dropped (the point is 0); the
// physical version keeps it.
float CFormulae::GetMagAttackPoint(CGObjChar* pChar, BOOL bMax, const RefSkill* pSkill) const
{
    float fParam = GObj_Cast(pChar)->GetParam((WORD)(bMax != 0) + 15);
    float fPoint = 0.0f;
    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    if (pAttack && (pAttack->dwFlags & SKILL_ATTACK_MAGICAL))
        fPoint = (float)((double)(bMax ? pAttack->dwMax : pAttack->dwMin) + fParam + 0.0);
    if (pChar->IsMob())
        fPoint = (float)(GetMobAttackRate(pChar) * fPoint);
    return ClampAttackPoint(fPoint);
}

// sub_40DCE0
float CFormulae::CalcPhyAttackPower(const RefSkill* pSkill, CGObjChar* pAttacker,
                                    CGObjChar* pTarget, BYTE byBonus) const
{
    float fMin = GetPhyAttackPoint(pAttacker, FALSE, pSkill);
    double dBonus = (double)byBonus / 100.0 + 1.0;
    fMin = (float)(dBonus * fMin);
    float fMax = (float)(GetPhyAttackPoint(pAttacker, TRUE, pSkill) * dBonus);
    if (!(fMin <= fMax))
        BSAssertFail();

    float fRate = GetAttackRate(pTarget, pAttacker);
    float fSpread = RandomSpread();
    fRate = SpreadRate(fRate, fSpread);

    // One of the two rate parameters, 0x520 first.
    const GOBJ_PARAM_VALUE* pValue = NULL;
    if (pSkill->ParamValueAt(0x520))
        pValue = FindSkillParam(pAttacker, pSkill, 0x520);
    else if (pSkill->ParamValueAt(0x4E0))
        pValue = FindSkillParam(pAttacker, pSkill, 0x4E0);
    if (pValue)
        fRate = (float)((double)pValue->dwValue + fRate);
    fRate = ClampPercent(fRate);

    float fPower = (float)(fMin + (fMax - fMin) * fRate / 100.0);

    // The first of the power parameters the skill has.
    static const DWORD s_adwPowerParams[] = { 0x51C, 0x510, 0x4D4, 0x4D8, 0x4DC };
    for (int i = 0; i < _countof(s_adwPowerParams); ++i)
    {
        if (pSkill->ParamValueAt(s_adwPowerParams[i]))
            return ApplySkillParamRate(fPower, pAttacker, pSkill, s_adwPowerParams[i]);
    }
    return fPower;
}

// sub_40DFF0
float CFormulae::CalcMagAttackPower(const RefSkill* pSkill, CGObjChar* pAttacker,
                                    CGObjChar* pTarget, BYTE byBonus) const
{
    float fMin = GetMagAttackPoint(pAttacker, FALSE, pSkill);
    double dBonus = (double)byBonus / 100.0 + 1.0;
    fMin = (float)(dBonus * fMin);
    float fMax = (float)(GetMagAttackPoint(pAttacker, TRUE, pSkill) * dBonus);
    if (!(fMin <= fMax))
        BSAssertFail();

    float fRate = GetAttackRate(pTarget, pAttacker);
    float fSpread = RandomSpread();
    fRate = SpreadRate(fRate, fSpread);

    // Both rate parameters.
    const GOBJ_PARAM_VALUE* pValue = FindSkillParam(pAttacker, pSkill, 0x520);
    if (pValue)
        fRate = (float)((double)pValue->dwValue + fRate);
    pValue = FindSkillParam(pAttacker, pSkill, 0x4E0);
    if (pValue)
        fRate = (float)((double)pValue->dwValue + fRate);
    fRate = ClampPercent(fRate);

    float fPower = (float)(fMin + (fMax - fMin) * fRate / 100.0);

    // Every power parameter the skill has.
    static const DWORD s_adwPowerParams[] =
        { 0x4EC, 0x4F0, 0x4F4, 0x4F8, 0x528, 0x530, 0x540, 0x560 };
    for (int i = 0; i < _countof(s_adwPowerParams); ++i)
        fPower = ApplySkillParamRate(fPower, pAttacker, pSkill, s_adwPowerParams[i]);
    return fPower;
}

// sub_40E450
int CFormulae::CalcPhyDamage(const RefSkill* pSkill, CGObjChar* pTarget, BYTE byFlags,
                             CGObjChar* pAttacker, BYTE byBonus,
                             const RefSkill* pTargetSkill) const
{
    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    if (!pAttack || GObj_Cast(pAttacker)->GetLifeState() != 1 || GObj_Cast(pTarget)->GetLifeState() != 1
        || !(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags & SKILL_ATTACK_PHYSICAL))
        return 0;

    float fPower = CalcPhyAttackPower(pSkill, pAttacker, pTarget, byBonus);
    if (pSkill->ParamValueAt(0x524) && (byFlags & 0x08))
    {
        const GOBJ_PARAM_VALUE* pValue = FindSkillParam(pAttacker, pSkill, 0x524);
        if (pValue)
            fPower = (float)((double)pValue->dwValue + fPower);
    }

    float fDamage;
    if (byFlags & 0x20)
    {
        fDamage = fPower;
    }
    else
    {
        float fDefence = GObj_Cast(pTarget)->GetParam((WORD)5);
        float fPowerCopy = fPower;
        float fDefenceRate = (float)(GObj_Cast(pTarget)->GetParam((WORD)7) / 100.0);
        fDamage = (float)(fPowerCopy / (fDefenceRate + 1.0) - fDefence);
    }
    if (fDamage < 0.0)
        fDamage = 0.0f;

    pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    float fParamRate = 0.0f;
    fDamage = (float)((double)pAttack->dwPercent * fDamage / 100.0);
    if (pAttack->dwFlags & SKILL_ATTACK_RATE_A)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x80);
    else if (pAttack->dwFlags & SKILL_ATTACK_RATE_B)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x81);

    float fUnique = 0.0f;
    if (pTarget->IsMob() && pTarget->GetMobRarity() == 3)
        fUnique = (float)(GObj_Cast(pAttacker)->GetParam((WORD)0x103) / 100.0 * fDamage);

    float fResist = GetResistRate(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags,
                                  ((const SKILL_ATTACK*)pTargetSkill->ParamValueAt(SKILLPTR_att))->dwFlags, pTarget);
    fDamage = (float)((fParamRate / 100.0 + 1.0) * fDamage);
    fDamage = (float)(fDamage + fUnique);
    if (fResist != 0.0)
        fDamage = (float)(fResist * fDamage);

    fDamage = ApplyCritical(fDamage, pAttacker, byFlags, TRUE);

    BYTE byAttackerLevel = GObj_Cast(pAttacker)->GetLevel();
    if (byAttackerLevel > GObj_Cast(pTarget)->GetLevel())
        fDamage = (float)((GetLevelAdvantage(pAttacker, pTarget) + 1.0) * fDamage);

    float fStrRate = GetStrRate(pAttacker);
    GetStrRate(pTarget);
    fDamage = (float)(fStrRate * fDamage);

    if (fPower * (double)0.05f > fDamage)
        fDamage = LowDamageFloat(fPower);

    fDamage = ApplyParamFactor(fDamage, pAttacker, 0xB2);
    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB4);
    return ClampDamage(fDamage);
}

// sub_40E830
int CFormulae::CalcMagDamage(const RefSkill* pSkill, CGObjChar* pTarget, BYTE byFlags,
                             CGObjChar* pAttacker, BYTE byBonus,
                             const RefSkill* pTargetSkill) const
{
    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    if (!pAttack || GObj_Cast(pAttacker)->GetLifeState() != 1 || GObj_Cast(pTarget)->GetLifeState() != 1
        || !(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags & SKILL_ATTACK_MAGICAL))
        return 0;

    float fPower = CalcMagAttackPower(pSkill, pAttacker, pTarget, byBonus);

    float fDamage;
    if (byFlags & 0x20)
    {
        fDamage = fPower;
    }
    else
    {
        float fDefence = GObj_Cast(pTarget)->GetParam((WORD)6);
        float fPowerCopy = fPower;
        float fDefenceRate = (float)(GObj_Cast(pTarget)->GetParam((WORD)8) / 100.0);
        fDamage = (float)(fPowerCopy / (fDefenceRate + 1.0) - fDefence);
    }
    if (fDamage < 0.0)
        fDamage = 0.0f;

    pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    float fParamRate = 0.0f;
    fDamage = (float)((double)pAttack->dwPercent * fDamage / 100.0);
    if (pAttack->dwFlags & SKILL_ATTACK_RATE_A)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x82);
    else if (pAttack->dwFlags & SKILL_ATTACK_RATE_B)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x83);

    float fUnique = 0.0f;
    if (pTarget->IsMob() && pTarget->GetMobRarity() == 3)
        fUnique = (float)(GObj_Cast(pAttacker)->GetParam((WORD)0x103) / 100.0 * fDamage);

    float fResist = GetResistRate(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags,
                                  ((const SKILL_ATTACK*)pTargetSkill->ParamValueAt(SKILLPTR_att))->dwFlags, pTarget);
    fDamage = (float)((fParamRate / 100.0 + 1.0) * fDamage);
    fDamage = (float)(fDamage + fUnique);
    if (fResist != 0.0)
        fDamage = (float)(fResist * fDamage);

    fDamage = ApplyCritical(fDamage, pAttacker, byFlags, FALSE);

    BYTE byAttackerLevel = GObj_Cast(pAttacker)->GetLevel();
    if (byAttackerLevel > GObj_Cast(pTarget)->GetLevel())
        fDamage = (float)((GetLevelAdvantage(pAttacker, pTarget) + 1.0) * fDamage);

    float fIntRate = GetIntRate(pAttacker);
    GetIntRate(pTarget);
    fDamage = (float)(fIntRate * fDamage);

    if (fPower * (double)0.05f > fDamage)
    {
        fDamage = LowDamageInt(fPower);
        SendLowDamageMessage(pAttacker);
    }

    fDamage = ApplyParamFactor(fDamage, pAttacker, 0xB3);
    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB5);
    return ClampDamage(fDamage);
}

// sub_40EBE0
int CFormulae::CalcPhyDamageToObject(const RefSkill* pSkill, CGObjChar* pAttacker,
                                     CGObjChar* pTarget, DWORD dwFlags, BYTE byBonus,
                                     const FORMULA_DEFENCE* pDefence) const
{
    BYTE byFlags = (BYTE)dwFlags;
    if (!((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att)) || GObj_Cast(pAttacker)->GetLifeState() != 1
        || GObj_Cast(pTarget)->GetLifeState() != 1
        || !(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags & SKILL_ATTACK_PHYSICAL)
        || !(pDefence->dwFlags & SKILL_ATTACK_PHYSICAL))
        return 0;

    float fPower = CalcPhyAttackPower(pSkill, pAttacker, pTarget, byBonus);
    if (pSkill->ParamValueAt(0x524) && (byFlags & 0x08))
    {
        const GOBJ_PARAM_VALUE* pValue = FindSkillParam(pAttacker, pSkill, 0x524);
        if (pValue)
            fPower = (float)((double)pValue->dwValue + fPower);
    }

    float fDamage;
    if (byFlags & 0x20)
    {
        fDamage = fPower;
    }
    else
    {
        float fDefenceRate = (float)((double)pDefence->dwDefenceRate / 100.0);
        fDamage = (float)(fPower / (fDefenceRate + 1.0) - (double)pDefence->dwDefence);
    }
    if (fDamage < 0.0)
        fDamage = 0.0f;

    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    float fParamRate = 0.0f;
    fDamage = (float)((double)pAttack->dwPercent * fDamage / 100.0);
    if (pAttack->dwFlags & SKILL_ATTACK_RATE_A)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x80);
    else if (pAttack->dwFlags & SKILL_ATTACK_RATE_B)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x81);
    fDamage = (float)((fParamRate / 100.0 + 1.0) * fDamage);

    fDamage = (float)(GetStrRate(pAttacker) * fDamage);

    if (fPower * (double)0.05f > fDamage)
    {
        fDamage = LowDamageInt(fPower);
        SendLowDamageMessage(pAttacker);
    }

    fDamage = ApplyCritical(fDamage, pAttacker, byFlags, FALSE);
    fDamage = ApplyParamFactor(fDamage, pAttacker, 0xB2);
    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB4);
    return ClampDamage(fDamage);
}

// sub_40EEF0
int CFormulae::CalcMagDamageToObject(const RefSkill* pSkill, CGObjChar* pAttacker,
                                     CGObjChar* pTarget, DWORD dwFlags, BYTE byBonus,
                                     const FORMULA_DEFENCE* pDefence) const
{
    BYTE byFlags = (BYTE)dwFlags;
    if (!((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att)) || GObj_Cast(pAttacker)->GetLifeState() != 1
        || GObj_Cast(pTarget)->GetLifeState() != 1
        || !(((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att))->dwFlags & SKILL_ATTACK_MAGICAL)
        || !(pDefence->dwFlags & SKILL_ATTACK_MAGICAL))
        return 0;

    float fPower = CalcMagAttackPower(pSkill, pAttacker, pTarget, byBonus);

    float fDamage;
    if (byFlags & 0x20)
    {
        fDamage = fPower;
    }
    else
    {
        float fDefenceRate = (float)((double)pDefence->dwDefenceRate / 100.0);
        fDamage = (float)(fPower / (fDefenceRate + 1.0) - (double)pDefence->dwDefence);
    }
    if (fDamage < 0.0)
        fDamage = 0.0f;

    const SKILL_ATTACK* pAttack = ((const SKILL_ATTACK*)pSkill->ParamValueAt(SKILLPTR_att));
    float fParamRate = 0.0f;
    fDamage = (float)((double)pAttack->dwPercent * fDamage / 100.0);
    if (pAttack->dwFlags & SKILL_ATTACK_RATE_A)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x82);
    else if (pAttack->dwFlags & SKILL_ATTACK_RATE_B)
        fParamRate = GObj_Cast(pAttacker)->GetParam((WORD)0x83);
    fDamage = (float)((fParamRate / 100.0 + 1.0) * fDamage);

    fDamage = (float)(GetIntRate(pAttacker) * fDamage);

    if (fPower * (double)0.05f > fDamage)
    {
        // This one draws an integer 1 .. 10% of the power.
        int nMax = (int)(fPower * 10.0 / 100.0);
        if (nMax <= 0)
            nMax = 1;
        fDamage = (float)(abs(rand()) % nMax + 1);
        SendLowDamageMessage(pAttacker);
    }

    fDamage = ApplyCritical(fDamage, pAttacker, byFlags, FALSE);
    fDamage = ApplyParamFactor(fDamage, pAttacker, 0xB3);
    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB5);
    return ClampDamage(fDamage);
}

// sub_40F1B0
int CFormulae::CalcPhyFixedDamage(CGObjChar* pTarget, CGObjChar* pAttacker,
                                  const FORMULA_FIXED_DAMAGE* pDamage, BYTE byBonus) const
{
    if (!pDamage->dwPhysical || GObj_Cast(pAttacker)->GetLifeState() != 1
        || GObj_Cast(pTarget)->GetLifeState() != 1)
        return 0;

    float fPower = (float)(((double)byBonus / 100.0 + 1.0) * (double)pDamage->dwPhysical);
    float fDefence = GObj_Cast(pTarget)->GetParam((WORD)5);
    double dPower = fPower;
    float fDefenceRate = (float)(GObj_Cast(pTarget)->GetParam((WORD)7) / 100.0);
    float fDamage = (float)(dPower / (fDefenceRate + 1.0) - fDefence);
    if (0.0 > fDamage)
        fDamage = 0.0f;

    float fResist = GetResistRate(SKILL_ATTACK_PHYSICAL | SKILL_ATTACK_RATE_A,
                                  SKILL_ATTACK_PHYSICAL | SKILL_ATTACK_RATE_A, pTarget);
    if (fResist != 0.0)
        fDamage = (float)(fResist * fDamage);

    // The strength rate is computed and not used.
    GetStrRate(pTarget);

    if (fPower * (double)0.05f > fDamage)
    {
        fDamage = LowDamageFloat(fPower);
        SendLowDamageMessage(pAttacker);
    }

    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB4);
    return ClampDamage(fDamage);
}

// sub_40F3D0
int CFormulae::CalcMagFixedDamage(CGObjChar* pTarget, CGObjChar* pAttacker,
                                  const FORMULA_FIXED_DAMAGE* pDamage, BYTE byBonus) const
{
    if (!pDamage->dwMagical || GObj_Cast(pAttacker)->GetLifeState() != 1
        || GObj_Cast(pTarget)->GetLifeState() != 1)
        return 0;

    float fPower = (float)(((double)byBonus / 100.0 + 1.0) * (double)pDamage->dwMagical);
    float fDefence = GObj_Cast(pTarget)->GetParam((WORD)6);
    double dPower = fPower;
    float fDefenceRate = (float)(GObj_Cast(pTarget)->GetParam((WORD)8) / 100.0);
    float fDamage = (float)(dPower / (fDefenceRate + 1.0) - fDefence);
    if (0.0 > fDamage)
        fDamage = 0.0f;

    float fResist = GetResistRate(SKILL_ATTACK_MAGICAL | SKILL_ATTACK_RATE_A,
                                  SKILL_ATTACK_MAGICAL | SKILL_ATTACK_RATE_A, pTarget);
    if (fResist != 0.0)
        fDamage = (float)(fResist * fDamage);

    // The intelligence rate is computed and not used.
    GetIntRate(pTarget);

    if (fPower * (double)0.05f > fDamage)
    {
        fDamage = LowDamageInt(fPower);
        SendLowDamageMessage(pAttacker);
    }

    fDamage = ApplyParamFactor(fDamage, pTarget, 0xB5);
    return ClampDamage(fDamage);
}

// sub_40F5F0 (CLAMP at line 1078 of the original file)
int CFormulae::CalcLevelReducedValue(const DWORD* pdwParamID, CGObjChar* pTarget,
                                     const int* pnBase, CGObjChar* pAttacker) const
{
    int nValue = *pnBase;
    if (pdwParamID)
    {
        const GOBJ_PARAM_VALUE* pValue = (const GOBJ_PARAM_VALUE*)pAttacker->m_SkillBlock.FindParam(*pdwParamID);
        if (pValue)
            nValue += pValue->dwValue;
    }

    int nAttackerLevel = GObj_Cast(pAttacker)->GetLevel();
    int nDiff = GObj_Cast(pTarget)->GetLevel() - nAttackerLevel;
    if (nDiff <= 0)
        return nValue;

    float fValue = (float)nValue;
    int nResult = (int)((1.0 - nDiff * 2.5 / 100.0) * fValue);
    int nMin = 10 * nValue / 100;
    if (nMin > nValue)
    {
        NetEngineLog(FORMULAE_CLAMP_LOG_FLAGS, FORMULAE_CLAMP_LOG, fValue * 10.0 / 100.0,
                     (double)fValue, FORMULAE_SOURCE_FILE, 1078);
        nResult = nMin;
    }
    if (nResult < nMin)
        return nMin;
    if (nResult < nValue)
        return nResult;
    return nValue;
}

// sub_40F6F0
int CFormulae::GetMaxHPPercent(CGObjChar* pChar, const DWORD* pdwPercent) const
{
    return (int)((double)GObj_Cast(pChar)->GetMaxHP() * ((double)*pdwPercent / 100.0));
}

// sub_40F750
int CFormulae::CalcAbsorb(const RefSkill* pSkill, CGObjChar* pTarget, CGObjChar* pAttacker,
                          BYTE byPercent) const
{
    int nValue = (int)*pSkill->ParamValueAt(0x400);
    const GOBJ_PARAM_VALUE* pValue = FindSkillParam(pAttacker, pSkill, 0x534);
    if (pValue)
        nValue += pValue->dwValue;
    const DWORD* pdwWeapon = pSkill->ParamValueAt(0x404);
    if (pdwWeapon)
        nValue += CalcWeaponMagValue(pAttacker, *pdwWeapon);

    int nAttackerLevel = GObj_Cast(pAttacker)->GetLevel();
    int nDiff = GObj_Cast(pTarget)->GetLevel() - nAttackerLevel;
    int nReduced = nValue;
    if (nDiff > 0)
        nReduced = (int)((1.0 - nDiff * 2.5 / 100.0) * nValue);
    int nMin = (int)(nValue * (double)0.1f);

    int nResult;
    if (nReduced > pTarget->GetHP() || nMin > pTarget->GetHP())
    {
        nResult = pTarget->GetHP();
    }
    else
    {
        if (nReduced < nMin)
            nReduced = nMin;
        nResult = (int)((double)(byPercent * nReduced) / 100.0);
    }
    pAttacker->Recover(nResult, 0, (WORD)0x40);
    return nResult;
}

// sub_40F890
int CFormulae::RandomByLevel(CGObjChar* pChar) const
{
    int nMin = 5 * GObj_Cast(pChar)->GetLevel();
    int nMax = 10 * GObj_Cast(pChar)->GetLevel();
    return rand() % (nMax - nMin) + nMin;
}

// sub_40F8D0
int CFormulae::RandomParamRangeA(CGObjChar* pChar) const
{
    int nMin = (int)GObj_Cast(pChar)->GetParam((WORD)0xBF);
    int nRange = (int)GObj_Cast(pChar)->GetParam((WORD)0xBE) - nMin;
    // BUG(GS-040): an empty range (maximum = minimum) gives 0 instead of the minimum.
    if (nRange <= 0)
        return 0;
    return rand() % (nRange + 1) + nMin;
}

// sub_40F930
int CFormulae::RandomParamRangeB(CGObjChar* pChar) const
{
    int nMin = (int)GObj_Cast(pChar)->GetParam((WORD)0xC1);
    int nRange = (int)GObj_Cast(pChar)->GetParam((WORD)0xC0) - nMin;
    // BUG(GS-040): the same for the second range.
    if (nRange <= 0)
        return 0;
    return rand() % (nRange + 1) + nMin;
}

// sub_40F990
int CFormulae::CalcValueByType(CGObjChar* pChar, WORD wType) const
{
    float fValue = 1.0f;
    float fStep;
    switch (wType)
    {
    case 2:
        fValue = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.3f);
        break;
    case 3:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.9f);
        fValue = (float)(fStep * 0.3f);
        break;
    case 4:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.9f);
        fValue = (float)(fStep * 0.58f);
        break;
    case 5:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.9f);
        fStep = (float)(0.9f * fStep);
        fValue = (float)(fStep * 0.58f);
        break;
    case 6:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.3f);
        fValue = (float)(fStep * 0.42f);
        break;
    case 7:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.66f);
        fValue = (float)(0.66f * fStep);
        break;
    case 8:
        fValue = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.66f);
        break;
    case 9:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.66f);
        fValue = (float)(fStep * 0.38f);
        break;
    case 10:
    case 11:
    case 15:
        fStep = (float)((double)(DWORD)RandomParamRangeB(pChar) * 0.5);
        fStep = (float)(0.5 * fStep);
        fValue = (float)(fStep * 0.83f);
        break;
    case 12:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.47f);
        fValue = (float)(fStep * 0.3f);
        break;
    case 13:
        fStep = (float)((double)(DWORD)RandomParamRangeA(pChar) * 0.66f);
        fValue = (float)(fStep * 0.25);
        break;
    case 14:
        fStep = (float)((double)(DWORD)RandomParamRangeB(pChar) * 0.5);
        fValue = (float)(0.5 * fStep);
        break;
    case 16:
        fValue = (float)(double)(DWORD)RandomParamRangeA(pChar);
        break;
    }
    return (int)fValue;
}

// sub_40FCB0
BYTE CFormulae::CalcLevelShareRate(CGObjChar* pChar, DWORD dwA, DWORD dwB) const
{
    double dTwice = (double)dwA + (double)dwA;
    DWORD dwSum = GObj_Cast(pChar)->GetLevel() + dwA;
    float fRate = (float)(dTwice / (double)dwSum * (double)dwB);
    if (fRate < 0.0)
        fRate = 0.0f;
    else if (!(fRate < 75.0f))
        fRate = 75.0f;
    return (BYTE)(int)fRate;
}

// sub_40FD60
float CFormulae::GetLevelAdvantage(CGObjChar* pA, CGObjChar* pB) const
{
    int nA = GObj_Cast(pA)->GetLevel();
    float fAdvantage = (float)((nA - GObj_Cast(pB)->GetLevel()) * (double)0.03f);
    if (fAdvantage < 0.0)
        return 0.0f;
    if (fAdvantage < 0.3f)
        return fAdvantage;
    return 0.3f;
}

// sub_40FDD0
float CFormulae::GetAttackRate(CGObjChar* pTarget, CGObjChar* pAttacker) const
{
    double dHit = GObj_Cast(pAttacker)->GetParam((WORD)11);
    float fRate = (float)(dHit / GObj_Cast(pTarget)->GetParam((WORD)9) * 0.5);
    fRate = (float)(GetLevelAdvantage(pAttacker, pTarget) + fRate);
    fRate = (float)(fRate * 100.0);
    if (fRate < 10.0f)
        return 10.0f;
    if (fRate < 90.0f)
        return fRate;
    return 90.0f;
}

// sub_40FE60
int CFormulae::GetLevelBand(BYTE byA, BYTE byB)
{
    int nDiff = byA - byB;
    if (nDiff < -3)
        return 2;
    if (nDiff > 10)
        return 1;
    return 0;
}

// sub_40FE90
int CFormulae::GetLevelGrade(BYTE byA, BYTE byB)
{
    int nDiff = byA - byB;
    if (nDiff >= 4)
        return 0;
    if (nDiff >= 1)
        return 1;
    if (nDiff >= -3)
        return 2;
    return (nDiff < -6) + 3;
}

// sub_40FED0
float CFormulae::GetExpLevelRate(CGObjChar* pReceiver, CGObjChar* pSource) const
{
    int nReceiver = GObj_Cast(pReceiver)->GetLevel();
    int nSource = GObj_Cast(pSource)->GetLevel();
    float fRate = 1.0f;
    switch (GetLevelBand((BYTE)nSource, (BYTE)nReceiver))
    {
    case 0:
        fRate = 1.0f;
        break;
    case 1:
        if (nSource <= nReceiver + 10)
            BSAssertFail();
        fRate = (float)(1.0 - (float)((nSource - nReceiver - 10) * (double)0.02f));
        break;
    case 2:
        if (nSource >= nReceiver - 3)
            BSAssertFail();
        if (nSource - nReceiver > -7)
            fRate = 0.9f;
        else
            fRate = (float)(1.0 - (float)((nReceiver - nSource - 3) * (double)0.15f));
        break;
    default:
        BSAssertFail();
        break;
    }
    if (fRate < 0.1f)
        return 0.1f;
    if (fRate < 1.0)
        return fRate;
    return 1.0f;
}

// sub_40FFE0
float CFormulae::GetExpBonusRate(CGObjChar* pSource, CGObjChar* pReceiver) const
{
    int nReceiver = GObj_Cast(pReceiver)->GetLevel();
    int nSource = GObj_Cast(pSource)->GetLevel();
    float fBonus = 0.0f;
    if (GObj_Cast(pReceiver)->IsPC())
    {
        const BYTE* pObject = static_cast<CGObjPC*>(pReceiver)->GetParty();
        if (pObject && (((const CParty*)pObject)->m_byType & 1))
        {
            int nDiff = nSource - nReceiver;
            if (pReceiver->m_pRecord->m_pRefObj->Country == 1)   // the larger bonus table
            {
                if (nDiff >= 9)
                    fBonus = 0.9f;
                else if (nDiff >= 7)
                    fBonus = 0.6f;
                else if (nDiff >= 5)
                    fBonus = 0.3f;
            }
            else
            {
                if (nDiff >= 9)
                    fBonus = 0.45f;
                else if (nDiff >= 7)
                    fBonus = 0.3f;
                else if (nDiff >= 5)
                    fBonus = 0.15f;
            }
        }
    }

    fBonus = (float)(fBonus + 1.0);
    if (nSource + 3 <= nReceiver)
        return 1.0f;
    int nSteps = nSource - nReceiver + 3;
    if (nSteps > 13)
        nSteps = 13;
    fBonus = (float)(nSteps * (double)0.03f + fBonus);
    if (fBonus < 1.0f)
        return 1.0f;
    if (fBonus < 4.0f)
        return fBonus;
    return 4.0f;
}

// sub_410110 (CLAMP at line 1479 of the original file)
unsigned __int64 CFormulae::CalcExp(CGObjChar* pSource, float* pfFull, CGObjChar* pReceiver,
                                    float fDamage) const
{
    if (0.0 == fDamage)
        return 0;
    if (!GObj_Cast(pReceiver)->IsPC() && !GObj_Cast(pReceiver)->IsGoldPet())
        return 0;

    float fMaxHP = (float)GObj_Cast(pSource)->GetMaxHP();
    fDamage = ClampToMaxHP(fDamage, fMaxHP, 1479);

    double dExp;
    if (GObj_Cast(pReceiver)->IsPC() == 1)
    {
        float fBase = (float)(double)(DWORD)pSource->GetRefObjDword250();
        float fFull = (float)(pSource->vf359() * fBase);
        fDamage = (float)(fDamage / fMaxHP);
        float fLevelRate = GetExpLevelRate(pReceiver, pSource);
        float fExpRate = static_cast<CGObjPC*>(pReceiver)->m_fExpRate;
        float fBonus = GetExpBonusRate(pSource, pReceiver);
        fDamage = ClampDamageShare(fDamage);
        if (pfFull)
            *pfFull = fFull;
        dExp = (double)fFull * fDamage * fLevelRate * fExpRate * fBonus;
    }
    else if (GObj_Cast(pReceiver)->IsGoldPet() == 1)
    {
        float fBase = (float)(double)(DWORD)pSource->GetRefObjDword250();
        float fFull = (float)(pSource->vf359() * fBase);
        fDamage = (float)(fDamage / fMaxHP);
        float fLevelRate = GetExpLevelRate(pReceiver, pSource);
        float fBonus = GetExpBonusRate(pSource, pReceiver);
        fDamage = ClampDamageShare(fDamage);
        if (pfFull)
            *pfFull = fFull;
        dExp = (double)fFull * fDamage * fLevelRate * fBonus;
    }
    else
    {
        return 1;
    }

    __int64 nExp = (__int64)dExp;
    if (nExp > 0)
        return (unsigned __int64)nExp;
    return 1;
}

// sub_410370
int CFormulae::GetPCLevelValue(CGObjChar* pChar) const
{
    if (!GObj_Cast(pChar)->IsPC())
        return 0;
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    int nLevel = GObj_Cast(pChar)->GetLevel();
    return 3 * GetLevelValue(pRef, nLevel);
}

// sub_4103E0
int CFormulae::CalcLevelValueRate(CGObjChar* pA, CGObjChar* pB) const
{
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    int nLevelB = GObj_Cast(pB)->GetLevel();
    int nValueB = GetLevelValue(pRef, nLevelB);
    pRef = GetSingleton_CGameReferenceData();
    int nLevelA = GObj_Cast(pA)->GetLevel();
    float fValueB = (float)nValueB;
    int nValueA = GetLevelValue(pRef, nLevelA);

    float fRate = (float)(fValueB / (double)nValueA);
    if (fRate < 0.5f)
        fRate = 0.5f;
    else if (!(fRate < 1.5f))
        fRate = 1.5f;

    float fValue = (float)(fValueB * fRate);
    if (GObj_Cast(pA)->GetJobState() == 1)
        fValue = (float)(fValue * 0.5);
    if (!(0.0 < fValue))
        fValue = 1.0f;
    return (int)fValue;
}

// sub_410520
int CFormulae::CalcValueByKind(CGObjChar* pChar, __int64 nValue) const
{
    float fRate;
    switch (GObj_Cast(pChar)->GetJobState())
    {
    case 1:
        fRate = (float)(pChar->Sub5237A0(1) == 1 ? 0.8 : 0.5);
        break;
    case 2:
        fRate = 0.4f;
        break;
    case 3:
        fRate = 1.0f;
        break;
    default:
        return 0;
    }

    float fResult = (float)((double)nValue * fRate);
    if (!(0.0 < fResult))
        fResult = 1.0f;
    int nResult = (int)fResult;
    if (nResult >= 0x7FFFFFFF)
        BSAssertFail();
    return nResult;
}

// sub_4105D0
int CFormulae::CalcPCExp(CGObjChar* pA, CGObjChar* pB) const
{
    if (!GObj_Cast(pA)->IsPC() || !GObj_Cast(pB)->IsPC())
        return 0;

    int nLevel = GObj_Cast(pA)->GetLevel();
    int nLevelB = GObj_Cast(pB)->GetLevel();
    if (nLevel > nLevelB)
        nLevel = nLevelB;
    const BYTE* pLevelData = GetSingleton_CGameReferenceData()->GetLevelData(nLevel);
    if (!pLevelData)
        return 0;

    float fExp = (float)(double)(DWORD)((const RefLevelData*)pLevelData)->GUST_Mob_Exp;
    float fLevelRate = GetExpLevelRate(pB, pA);
    float fExpRate = static_cast<CGObjPC*>(pB)->m_fExpRate;
    float fBonus = GetExpBonusRate(pA, pB);
    float fResult = (float)((double)fLevelRate * fExp * fExpRate * fBonus);
    if (0.0 == fResult)
        fResult = 1.0f;
    return (int)fResult;
}

// sub_4106B0 (CLAMP at line 1690 of the original file)
int CFormulae::CalcSkillExp(CGObjChar* pReceiver, CGObjChar* pSource, float fDamage) const
{
    if (0.0 == fDamage)
        return 0;
    if (!GObj_Cast(pReceiver)->IsPC())
        return 0;

    float fMaxHP = (float)GObj_Cast(pSource)->GetMaxHP();
    fDamage = ClampToMaxHP(fDamage, fMaxHP, 1690);
    fDamage = (float)(fDamage / fMaxHP);
    float fLevelRate = GetExpLevelRate(pReceiver, pSource);
    float fSpRate = static_cast<CGObjPC*>(pReceiver)->m_fSpRate;
    float fBonus = GetExpBonusRate(pSource, pReceiver);
    fDamage = ClampDamageShare(fDamage);

    // The level data is used without the NULL check of CalcPCExp.
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    const BYTE* pLevelData = pRef->GetLevelData(GObj_Cast(pReceiver)->GetLevel());
    float fRate = (float)(pSource->vf359() * 100.0);
    float fResult = (float)((double)(DWORD)pSource->GetRefObjDword250() * fRate
                            / (double)(DWORD)((const RefLevelData*)pLevelData)->GUST_Mob_Exp
                            * fDamage * fLevelRate * fSpRate * fBonus);
    if (!(fResult < 1.0))
        return (int)fResult;
    return (int)1.0f;
}

// sub_410880
WORD CFormulae::CalcLevelWeight(CGObjChar* pA, CGObjChar* pB, DWORD* pdwKind) const
{
    if (pdwKind)
        *pdwKind = 1;
    float fWeight = 8.0f;
    GetSingleton_CFormulae();

    BYTE byA = GObj_Cast(pA)->GetLevel();
    if (GetLevelBand(byA, GObj_Cast(pB)->GetLevel()) == 2)
    {
        int nB = GObj_Cast(pB)->GetLevel();
        int nDiff = nB - GObj_Cast(pA)->GetLevel() - 5;
        fWeight = (float)(8.0 - nDiff * 0.25);
        if (fWeight < 0.25f)
            fWeight = 0.25f;
        else if (!(fWeight < 8.0f))
            fWeight = 8.0f;
    }

    int nWeight = (int)(fWeight * 100.0);
    if (pA->IsMob())
    {
        switch (pA->GetMobRarity())
        {
        case 3:
        case 8:
            if (pdwKind)
                *pdwKind = 5;
            nWeight = 10000000;
            break;
        case 4:
            nWeight *= 5;
            break;
        case 6:
            nWeight *= 2;
            break;
        }
    }

    int nParam = (int)GObj_Cast(pB)->GetParam((WORD)0xB8);
    if (nParam)
        return (WORD)(nParam * nWeight / 100);
    return (WORD)nWeight;
}

// sub_410A00
float CFormulae::GetStrRate(CGObjChar* pChar) const
{
    if (!GObj_Cast(pChar)->IsPC())
        return 1.0f;
    float fLevel = (float)GObj_Cast(pChar)->GetMaxLevel();
    double dLevel = fLevel - 1.0;
    double dStr = GObj_Cast(pChar)->GetParam((WORD)1) + 16.0;
    float fRate = (float)((dStr + (dLevel + dLevel))
                          / ((dLevel * 7.0 + 56.0) * (double)0.85714287f));
    if (fRate < 0.0)
        return 0.0f;
    if (fRate < 1.2f)
        return fRate;
    return 1.2f;
}

// sub_410AB0
float CFormulae::GetIntRate(CGObjChar* pChar) const
{
    if (!GObj_Cast(pChar)->IsPC())
        return 1.0f;
    float fLevel = (float)GObj_Cast(pChar)->GetMaxLevel();
    double dInt = GObj_Cast(pChar)->GetParam((WORD)2);
    float fRate = (float)(dInt / (((fLevel - 1.0) * 5.0 + 40.0) * (double)0.8f));
    if (fRate < 0.0)
        return 0.0f;
    if (fRate < 1.2f)
        return fRate;
    return 1.2f;
}

// sub_410B40
int CFormulae::GetCountCost(BYTE byType, WORD wCount)
{
    switch (byType)
    {
    case 0:
        return 97 * wCount;
    case 1:
        return 250 * wCount;
    case 2:
    case 5:
        return 750 * wCount;
    case 3:
        return 500 * wCount;
    case 4:
        return 1000 * wCount;
    default:
        BSAssertFail();
        return 0;
    }
}

// sub_410BB0
float CFormulae::GetResistRate(DWORD dwAttackFlags, DWORD dwTargetFlags, CGObjChar* pTarget) const
{
    if (dwAttackFlags || dwTargetFlags)
    {
        if (dwAttackFlags & SKILL_ATTACK_PHYSICAL)
        {
            if (dwTargetFlags & SKILL_ATTACK_RATE_A)
                return pTarget->GetRefParam(0xAE);
            if (dwTargetFlags & SKILL_ATTACK_RATE_B)
                return pTarget->GetRefParam(0xAF);
        }
        else if (dwAttackFlags & SKILL_ATTACK_MAGICAL)
        {
            if (dwTargetFlags & SKILL_ATTACK_RATE_A)
                return pTarget->GetRefParam(0xB0);
            if (dwTargetFlags & SKILL_ATTACK_RATE_B)
                return pTarget->GetRefParam(0xB1);
        }
    }
    return 0.0f;
}

// sub_410C20
float CFormulae::GetAttackTypeRate(DWORD dwFlags, CGObjChar* pChar) const
{
    if (dwFlags)
    {
        if (dwFlags & SKILL_ATTACK_PHYSICAL)
        {
            if (dwFlags & SKILL_ATTACK_RATE_A)
                return pChar->GetRefParam(0x88);
            if (dwFlags & SKILL_ATTACK_RATE_B)
                return pChar->GetRefParam(0x89);
        }
        else if (dwFlags & SKILL_ATTACK_MAGICAL)
        {
            if (dwFlags & SKILL_ATTACK_RATE_A)
                return pChar->GetRefParam(0x8A);
            if (dwFlags & SKILL_ATTACK_RATE_B)
                return pChar->GetRefParam(0x8B);
        }
    }
    return 0.0f;
}

// sub_410C80: the cost of the levels of the skill above byLevel (every level when byLevel is
// 0); 0 when the chain ends before byLevel.
int CFormulae::SumSkillLevelCost(const RefSkill* pSkill, BYTE byLevel, CGObjChar* pChar) const
{
    int nSum = 0;
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    int nValue = ((CReferenceData*)pRef)->m_MagicOpt.GetDropGoldMin(GObj_Cast(pChar)->GetMaxLevel());
    // BUG(GS-041): a level without a grade (both DWORDs at +0xA0 zero) uses the grade of the
    // previous level, or an uninitialised one for the first.
    int nGrade;
    if (byLevel > 0)
    {
        for (const RefSkill* p = pSkill; p; p = p->m_pPrevLevel)
        {
            if (p->Basic_Level <= byLevel)
                return nSum;
            GetSkillGrade(p, &nGrade);
            nSum += LevelCost(nGrade, (double)nValue / 0.8 * 80.0);
        }
        return 0;
    }
    if (pSkill)
    {
        float fBase = (float)((double)nValue / 0.8 * 80.0);
        for (const RefSkill* p = pSkill; p; p = p->m_pPrevLevel)
        {
            GetSkillGrade(p, &nGrade);
            nSum += LevelCost(nGrade, fBase);
        }
    }
    return nSum;
}

// sub_410DF0: the cost of the levels byTo .. byFrom - 1.
int CFormulae::SumLevelCost(CGObjChar* pChar, BYTE byFrom, BYTE byTo) const
{
    int nSum = 0;
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    int nValue = ((CReferenceData*)pRef)->m_MagicOpt.GetDropGoldMin(GObj_Cast(pChar)->GetMaxLevel());
    if (byFrom > byTo)
    {
        float fBase = (float)((double)nValue / 0.8 * 80.0);
        int nLevel = byFrom - 1;
        int nCount = byFrom - byTo;
        do
        {
            nSum += LevelCost(nLevel, fBase);
            --nLevel;
        }
        while (--nCount);
    }
    return nSum;
}

// sub_410EA0: the DWORD +0xC0 of the levels of the skill above byLevel (every level when
// byLevel is 0; 0 when the chain ends before byLevel); 80% without bFull.
int CFormulae::SumSkillLevelValue(const RefSkill* pSkill, BYTE byLevel, BOOL bFull) const
{
    int nSum = 0;
    if (byLevel > 0)
    {
        if (!pSkill)
            return 0;
        const RefSkill* p = pSkill;
        for (;;)
        {
            if (p->Basic_Level <= byLevel)
                break;
            nSum += p->ReqLearn_SP;
            p = p->m_pPrevLevel;
            if (!p)
                return 0;
        }
    }
    else
    {
        for (const RefSkill* p = pSkill; p; p = p->m_pPrevLevel)
            nSum += p->ReqLearn_SP;
    }
    if (!bFull)
        nSum += -20 * nSum / 100;
    return nSum;
}

// sub_410F10: the DWORD +0x10 of the level data of the levels byTo .. byFrom - 1 (from level 1
// on); 80% without bFull.
int __stdcall CFormulae::SumLevelDataValue(BYTE byFrom, BYTE byTo, BOOL bFull)
{
    int nSum = 0;
    int nLevel = byFrom;
    if (nLevel > byTo)
    {
        CReferenceData* pRef = g_pGameReferenceData;
        do
        {
            if (nLevel <= 1)
                break;
            if (!pRef)
            {
                BSAssertFail();
                pRef = g_pGameReferenceData;
            }
            // A level beyond the level table has no record and adds nothing (the original reads
            // address 0x10).
            const BYTE* pLevelData = pRef->GetLevelData(nLevel - 1);
            if (pLevelData)
                nSum += (DWORD)((const RefLevelData*)pLevelData)->Exp_M;
            --nLevel;
        }
        while (nLevel > byTo);
    }
    if (!bFull)
        nSum += -20 * nSum / 100;
    return nSum;
}

// sub_410FD0
float CFormulae::GetReachedRate(int nA, int nB)
{
    if (nA >= nB)
        return 1.0f;
    return 0.5f;
}

// sub_411000
int CFormulae::CalcWeaponPhyValue(CGObjChar* pChar, DWORD dwPercent) const
{
    CGItem* pItem = pChar->GetInventoryItem(6);
    if (!pItem)
        return 0;
    float fRate = GetStrRate(pChar);
    float fAverage = (float)((pItem->GetPhyAttackMax() + (double)pItem->GetPhyAttackMin())
                             * 0.5);
    return (int)((double)fAverage * fRate * ((double)dwPercent / 100.0));
}

// sub_411080
int CFormulae::CalcWeaponMagValue(CGObjChar* pChar, DWORD dwPercent) const
{
    CGItem* pItem = pChar->GetInventoryItem(6);
    if (!pItem)
        return 0;
    float fRate = GetIntRate(pChar);
    float fAverage = (float)((pItem->GetMagAttackMax() + (double)pItem->GetMagAttackMin())
                             * 0.5);
    return (int)((double)fAverage * fRate * ((double)dwPercent / 100.0));
}

// sub_4111F0
int CFormulae::GetLevelValue(CReferenceData* pRef, int nLevel)
{
    int nValue = ((CReferenceData*)pRef)->m_MagicOpt.GetDropGoldMin(nLevel);
    return (int)((double)(10 * nValue) * 0.125);
}

// j_STL_vector_Xran_12 (0x411130): the level record of the level (m_vecLevel, index level - 1);
// NULL for a level below 1, an empty vector or an index past the end.
const BYTE* CReferenceData::GetLevelData(int nLevel)
{
    const CReferenceData::RefLevelVector& vecLevel = m_vecLevel;
    int nIndex = nLevel - 1;
    if (nIndex < 0 || vecLevel.empty() || nIndex >= (int)vecLevel.size())
        return NULL;
    return (const BYTE*)vecLevel[nIndex];
}
