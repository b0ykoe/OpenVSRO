#include "SR_GameServer/GItemEquip.h"

#include <map>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/GItem.h"
#include <math.h>
#include <stdlib.h>
#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"    // IBindingOptionOP
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef

namespace
{

const char s_szGItemEquipFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GItemEquip.cpp";

// The codes of the magic parameters (RefMagicOpt +4) used here.
enum
{
    MAGPARAM_ER         = 0x6572,       // 'er'   ER +n%
    MAGPARAM_HR         = 0x6872,       // 'hr'   HR +n%
    MAGPARAM_DURA       = 0x64757261,   // 'dura' durability -n%
    MAGPARAM_DURU       = 0x64757275,   // 'duru' durability +n%
    MAGPARAM_NREP       = 0x6E726570,   // 'nrep' durability +(the row's value)% / not repairable
    MAGPARAM_REP        = 0x726570,     // 'rep'  repair count
};

// The CLAMP() log of the original (sub_96CDB0 is NetEngineLog).
void ClampLog(double dMin, double dMax, int nLine)
{
    NetEngineLog(0x2000001, "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                 dMin, dMax, s_szGItemEquipFile, nLine);
}

// ---------------------------------------------------------------------------------------------
// The bonuses of the plus and the item abilities


typedef std::map<WORD, RefMagicOptLevel*> MagicOptLevelMap;

}  // namespace

void CGItem::SetItemLock(int nValue)
{
    m_dwItemLock = nValue;
}

CChunkAllocatorST<CGItemEquip> CGItemEquip::s_Pool(NULL, 0, 500, "CGItemEquip");

// sub_4959F0 (CGObjFactory::NewObject, TypeID 3-1)
CGObj* GObjPool_New3_1()
{
    return GObjPool_New(CGItemEquip::s_Pool);
}

// sub_4959D0
BOOL CGObjPC::IsInFreeBattleTeam()
{
    BYTE byTeam = m_byFreeBattleTeam;
    return byTeam && byTeam <= 5;
}

// sub_496C20: TypeID 3-1 (asserted otherwise). Clothes, light and heavy armor (TypeID3 1 .. 3,
// 9 .. 11) by TypeID4: 1 -> 0, 2 -> 2, 3 -> 1, 4 -> 4, 5 -> 3, 6 -> 5; the shield (4, TypeID4 1
// or 2) and the TypeID2 3 items of TypeID3 4: 7; the weapons (6): 6; TypeID3 7: 8; the
// accessories (5, 12): 1 -> 9, 2 -> 10, 3 -> 11 (an unknown one is asserted and gives 8).
int CGItem::GetEquipSlot()
{
    CInstanceObj* pRecord = m_pRecord;
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    WORD wTypeID = pRecord->m_pRefObj->TypeID;
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0xC)
        BSAssertFail();

    unsigned int nTID2 = ((BYTE)wTypeID >> 5) & 3;
    unsigned int nTID4 = wTypeID >> 11;
    if (nTID2 == 1)
    {
        switch ((wTypeID >> 7) & 0xF)
        {
        case 1:
        case 2:
        case 3:
        case 9:
        case 10:
        case 11:
            switch (nTID4)
            {
            case 1:
                return 0;
            case 2:
                return 2;
            case 3:
                return 1;
            case 4:
                return 4;
            case 5:
                return 3;
            case 6:
                return 5;
            default:
                BSAssertFail();
                // falls into the shield case
                if (nTID4 - 1 <= 1)
                    return 7;
                BSAssertFail();
                BSAssertFail();
                return -1;
            }
        case 4:
            if (nTID4 - 1 <= 1)
                return 7;
            BSAssertFail();
            BSAssertFail();
            return -1;
        case 5:
        case 12:
            switch (nTID4)
            {
            case 1:
                return 9;
            case 2:
                return 10;
            case 3:
                return 11;
            default:
                BSAssertFail();
                return 8;
            }
        case 6:
            return 6;
        case 7:
            return 8;
        default:
            BSAssertFail();
            return -1;
        }
    }
    if (nTID2 == 3)
    {
        if ((wTypeID & 0x780) == 0x200)
            return 7;
        BSAssertFail();
    }
    BSAssertFail();
    return -1;
}

// CGItemEquip::vf00 (0x495B40): CGItem's reset (sub_48F8A0), then no owner, the durability and
// the stats 0, +0x1E0 3.
void CGItemEquip::Reset()
{
    CGItem::Reset();
    m_fPD = 0.0f;
    m_fER = 0.0f;
    m_pOwner = NULL;
    m_fPAR = 0.0f;
    m_bBroken = FALSE;
    m_fBR = 0.0f;
    m_nMaxDurability = 0;
    m_fMD = 0.0f;
    m_dwRentState = 3;
    m_fMAR = 0.0f;
    m_fPDStr = 0.0f;
    m_fMDInt = 0.0f;
    m_fPAttackMin = 0.0f;
    m_fPAttackMax = 0.0f;
    m_fMAttackMin = 0.0f;
    m_fMAttackMax = 0.0f;
    m_fPAStrMin = 0.0f;
    m_fPAStrMax = 0.0f;
    m_fMAIntMin = 0.0f;
    m_fMAIntMax = 0.0f;
    m_fHR = 0.0f;
    m_fCHR = 0.0f;
}

// CGItemEquip::vf213 (0x495A30)
void CGItemEquip::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGItemEquip");
}

// CGItemEquip::vf214 (0x495BE0)
void CGItemEquip::Release()
{
    CGItem::Release();
    m_dwRentState = 3;
}

// CGItemEquip::vf212 (0x495C00): CGItem's part; a slot-260 item is never broken and has the
// maximum durability 1, any other gets the broken flag (durability 0, not for accessories) and
// its stats.
BOOL CGItemEquip::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                             DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGItem::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    if (IsJobEquip())
    {
        SetBroken(FALSE);
        m_nMaxDurability = 1;
    }
    else
    {
        if (IsAccessory())
            SetBroken(FALSE);
        else
            SetBroken(GetRecord()->Data == 0);
        UpdateStats(0);
    }
    m_dwRentState = GetRentState();
    return TRUE;
}

// sub_495980
void CGItemEquip::SetBroken(BOOL bBroken)
{
    if (IsAccessory() || IsAvatarItem() || IsDevilSpirit())
        m_bBroken = FALSE;
    else
        m_bBroken = bBroken;
}

// CGItemEquip::vf300 (0x495910)
BOOL CGItemEquip::HasMagParam()
{
    BYTE byNum = GetRecord()->MagParamNum;
    if (byNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
        BSAssertFail();
    }
    return byNum != 0;
}

// CGItemEquip::vf323 (0x495960)
BOOL CGItemEquip::IsSetItem()
{
    return ((const RefObjItem*)m_pRecord->m_pRefObj)->SetID != 0;
}

// sub_495CA0
void CGItemEquip::UpdateStats(BYTE byExtra)
{
    CalcBaseStats(byExtra);
    ApplyMagParams();
    WORD wTypeID;
    if ((*GetTID(&wTypeID) & 0x780) != 0x700)
    {
        CInstanceItem* pRecord = GetRecord();
        if ((unsigned int)m_nMaxDurability < (unsigned int)pRecord->Data)
            pRecord->SetColumn(&InstanceItemData::Data, m_nMaxDurability);
    }
}

// sub_495D10: the TypeID the original passes along is not used.
float CGItemEquip::GetVariance(unsigned int nIndex)
{
    if (nIndex >= 12)
        BSAssertFail();
    __int64 nVariance = GetRecord()->Variance;
    float fValue = (float)((double)(WORD)((nVariance >> (5 * nIndex)) & 0x1F) / 31.0);
    return fValue;
}

float CGItemEquip::CalcStat(const RefObjItemRange& range, float fInc, float fOptLevel,
                            unsigned int nVariance)
{
    float fPlus = fInc * fOptLevel;
    float fL = range.L;
    float fU = range.U;
    if (fL > fU)
        BSAssertFail();
    WORD wTypeID;
    GetTID(&wTypeID);
    float fRoll = (fU - fL) * GetVariance(nVariance) + fPlus;
    return fL + fRoll;
}

// sub_495D60: armor (slot 39), weapon (34), shield (35) and accessory (36); any other item must
// be a slot-277 or slot-284 item (asserted). The durability is truncated to an integer.
void CGItemEquip::CalcBaseStats(BYTE byExtra)
{
    BYTE byOptLevel = GetOptLevel(TRUE, byExtra);
    if (IsArmor() == TRUE)
    {
        const RefObjItem* pRef = (const RefObjItem*)m_pRecord->m_pRefObj;
        float fOpt = (float)(int)byOptLevel;
        m_nMaxDurability = (int)(__int64)CalcStat(pRef->Dur, pRef->Dur.Inc, fOpt, 0);
        m_fPDStr = CalcStat(pRef->PDStr, pRef->PDStr.Inc, fOpt, 1);
        m_fMDInt = CalcStat(pRef->MDInt, pRef->MDInt.Inc, fOpt, 2);
        m_fPD = CalcStat(pRef->PD, pRef->PD.Inc, fOpt, 3);
        m_fMD = CalcStat(pRef->MD, pRef->MD.Inc, fOpt, 4);
        m_fER = CalcStat(pRef->ER, pRef->ER.Inc, fOpt, 5);
    }
    else if (IsWeapon() == TRUE)
    {
        const RefObjItem* pRef = (const RefObjItem*)m_pRecord->m_pRefObj;
        float fOpt = (float)(int)byOptLevel;
        m_nMaxDurability = (int)(__int64)CalcStat(pRef->Dur, pRef->Dur.Inc, fOpt, 0);
        // The minimum and the maximum of a pair grow by the Inc of the maximum.
        m_fPAStrMin = CalcStat(pRef->PAStrMin, pRef->PAStrMax.Inc, fOpt, 1);
        m_fPAStrMax = CalcStat(pRef->PAStrMax, pRef->PAStrMax.Inc, fOpt, 1);
        m_fMAIntMin = CalcStat(pRef->MAIntMin, pRef->MAIntMax.Inc, fOpt, 2);
        m_fMAIntMax = CalcStat(pRef->MAIntMax, pRef->MAIntMax.Inc, fOpt, 2);
        m_fHR = CalcStat(pRef->HR, pRef->HR.Inc, fOpt, 3);
        m_fPAttackMin = CalcStat(pRef->PAttackMin, pRef->PAttackMax.Inc, fOpt, 4);
        m_fPAttackMax = CalcStat(pRef->PAttackMax, pRef->PAttackMax.Inc, fOpt, 4);
        m_fMAttackMin = CalcStat(pRef->MAttackMin, pRef->MAttackMax.Inc, fOpt, 5);
        m_fMAttackMax = CalcStat(pRef->MAttackMax, pRef->MAttackMax.Inc, fOpt, 5);
        m_fCHR = CalcStat(pRef->CHR, pRef->CHR.Inc, fOpt, 6);
    }
    else if (IsShield() == TRUE)
    {
        const RefObjItem* pRef = (const RefObjItem*)m_pRecord->m_pRefObj;
        float fOpt = (float)(int)byOptLevel;
        m_nMaxDurability = (int)(__int64)CalcStat(pRef->Dur, pRef->Dur.Inc, fOpt, 0);
        m_fPDStr = CalcStat(pRef->PDStr, pRef->PDStr.Inc, fOpt, 1);
        m_fMDInt = CalcStat(pRef->MDInt, pRef->MDInt.Inc, fOpt, 2);
        m_fBR = CalcStat(pRef->BR, pRef->BR.Inc, fOpt, 3);
        m_fPD = CalcStat(pRef->PD, pRef->PD.Inc, fOpt, 4);
        m_fMD = CalcStat(pRef->MD, pRef->MD.Inc, fOpt, 5);
    }
    else if (IsAccessory() == TRUE)
    {
        const RefObjItem* pRef = (const RefObjItem*)m_pRecord->m_pRefObj;
        float fOpt = (float)(int)byOptLevel;
        m_fPAR = CalcStat(pRef->PAR, pRef->PAR.Inc, fOpt, 0);
        m_fMAR = CalcStat(pRef->MAR, pRef->MAR.Inc, fOpt, 1);
    }
    else if (IsAvatarItem() != TRUE && IsDevilSpirit() != TRUE)
    {
        BSAssertFail();
    }
}

// sub_496A70: per magic parameter 'er' / 'hr' raise ER / HR by n%, 'duru' / 'nrep' and 'dura'
// add to / take from the durability percentage, which scales the maximum durability (at least
// 1 when it ends at 0).
void CGItemEquip::ApplyMagParams()
{
    int nDurPercent = 0;
    for (int i = 0;; ++i)
    {
        BYTE byNum = GetRecord()->MagParamNum;
        if (byNum > 12)
        {
            LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
            BSAssertFail();
        }
        if (i >= byNum)
            break;

        WORD wHigh = 0;
        int nValue = 0;
        const mfunc_desc* pParam =
            GetMagParamDesc(i, &wHigh, (DWORD*)&nValue, NULL);
        if (!pParam)
            continue;
        switch (pParam->m_dwCode)
        {
        case MAGPARAM_DURU:
            nDurPercent += nValue;
            break;
        case MAGPARAM_NREP:
            nDurPercent += (int)static_cast<const mfunc_single_value*>(pParam)->m_dwValue;
            break;
        case MAGPARAM_ER:
            m_fER = (float)((double)(DWORD)nValue / 100.0 * m_fER + m_fER);
            break;
        case MAGPARAM_HR:
            m_fHR = (float)((double)(DWORD)nValue / 100.0 * m_fHR + m_fHR);
            break;
        case MAGPARAM_DURA:
            if (nValue)
                nDurPercent -= nValue;
            break;
        }
    }

    if (nDurPercent)
    {
        DWORD dwMax = (DWORD)m_nMaxDurability;
        int nAdd = (int)(__int64)((double)nDurPercent / 100.0 * (double)dwMax);
        m_nMaxDurability = nAdd + (int)dwMax;
        if ((DWORD)m_nMaxDurability < 1)
            m_nMaxDurability = 1;
    }
}

// sub_496D90: accessories always 1. The new durability is asserted non-negative, clamped to
// 0 .. maximum (CLAMP log when the maximum is negative) and stored; 0 makes the item broken.
int CGItemEquip::ChangeDurability(int nDelta)
{
    if (IsAccessory())
        return 1;
    int nDur = GetRecord()->Data + nDelta;
    if (nDur < 0)
        BSAssertFail();

    int nMax = m_nMaxDurability;
    if (nMax < 0)
    {
        ClampLog(0.0, (double)nMax, 925);
        nDur = 0;
    }
    else if (nDur < 0)
    {
        nDur = 0;
        SetBroken(TRUE);
        GetRecord()->SetColumn(&InstanceItemData::Data, nDur);
        return nDur;
    }
    if (nDur >= m_nMaxDurability)
        nDur = m_nMaxDurability;
    SetBroken(nDur <= 0);
    GetRecord()->SetColumn(&InstanceItemData::Data, nDur);
    return nDur;
}

// sub_496E60: nothing for no gold (0x1C07) or full durability (0x1C09). The price per point is
// the repair cost of the reference item / the maximum durability (1 .. 1e38); the points are
// what the gold buys (0 .. 100000) up to the missing durability, the price at most 100000000. A
// broken item gets one point more (1 .. maximum).
DWORD CGItemEquip::CalcRepair(__int64 nGold, int* pnRepair, WORD* pwResult)
{
    if (nGold <= 0)
    {
        *pwResult = 0x1C07;
        return 0;
    }

    CInstanceItem* pRecord = GetRecord();
    int nDur = pRecord->Data;
    BOOL bBroken = FALSE;
    if (nDur == 0)
    {
        nDur = 1;
        bBroken = TRUE;
    }
    int nMissing = m_nMaxDurability - nDur;
    if (nMissing <= 0)
    {
        *pnRepair = 0;
        *pwResult = 0x1C09;
        return 0;
    }

    if (!pRecord->m_pRefObj)
        BSAssertFail();
    float fRate = (float)((double)(DWORD)pRecord->m_pRefObj->CostRepair /
                          (double)(DWORD)m_nMaxDurability);
    if (fRate < 1.0f)
        fRate = 1.0f;
    else if (fRate >= 9.9999997e37f)
        fRate = 9.9999997e37f;

    __int64 nPoints = (__int64)((double)nGold / fRate);
    if (nPoints < 0)
        nPoints = 0;
    else if (nPoints >= 100000)
        nPoints = 100000;
    int nRepair = ((__int64)nMissing > nPoints) ? (int)nPoints : nMissing;
    *pnRepair = nRepair;

    DWORD dwPrice = (DWORD)(__int64)(fRate * (double)nRepair);
    if (dwPrice >= 100000000)
        dwPrice = 100000000;

    if (bBroken == TRUE)
    {
        if (nDur != 1)
            BSAssertFail();
        ++*pnRepair;
        int nMax = m_nMaxDurability;
        if (nMax < 1)
        {
            ClampLog(1.0, (double)nMax, 991);
            *pnRepair = 1;
            if (*pnRepair >= m_nMaxDurability)
                *pnRepair = m_nMaxDurability;
        }
        else if (*pnRepair < 1)
        {
            *pnRepair = 1;
        }
        else if (*pnRepair >= m_nMaxDurability)
        {
            *pnRepair = m_nMaxDurability;
        }
    }
    *pwResult = 1;
    return dwPrice;
}

// CGItemEquip::vf317 (0x497070)
WORD CGItemEquip::CheckEquipSlot(CGObjPC* pPC, BYTE bySlot)
{
    if (!pPC)
        BSAssertFail();
    CGObj* pPlayer = GObj_Cast(pPC);
    if (pPlayer->IsPC() != TRUE)
        BSAssertFail();
    if (bySlot == 0xFF || bySlot >= 13)
        return 0x1806;
    if (GetRentState() != 1)
        return 0x183C;

    const RefObjItem* pRef = (const RefObjItem*)m_pRecord->m_pRefObj;
    BYTE byGender = pRef->ReqGender;
    if (byGender != pPlayer->GetGender() &&
        ((const RefObjItem*)m_pRecord->m_pRefObj)->ReqGender != 2)
    {
        return 0x1816;
    }
    if (!IsAccessory() && m_bBroken == TRUE)
        return 0x1837;

    WORD wResult;
    if (!CheckReqLevel((CGObjChar*)pPC, &wResult))
        return wResult;

    int nReqStr = ((const RefObjItem*)m_pRecord->m_pRefObj)->ReqStr;
    if ((DWORD)nReqStr > (DWORD)(__int64)pPlayer->GetParam(1))
        return 0x1830;
    int nReqInt = ((const RefObjItem*)m_pRecord->m_pRefObj)->ReqInt;
    if ((DWORD)nReqInt > (DWORD)(__int64)pPlayer->GetParam(2))
        return 0x1831;

    BYTE byCountry = m_pRecord->m_pRefObj->Country;
    if (byCountry != pPlayer->m_pRecord->m_pRefObj->Country && byCountry != 3)
        return 0x182F;

    if (IsJobSuit() == TRUE)
        return bySlot != 8 ? 0x180E : 1;
    if (IsAvatarItem() == TRUE || IsDevilSpirit() == TRUE)
        return 1;

    int nSlot = GetEquipSlot();
    if (nSlot == -1)
        return 0x180E;
    if (nSlot == 11)
    {
        if (bySlot == 11 || bySlot == 12)
            return 1;
        return 0x180E;
    }
    return nSlot != bySlot ? 0x180E : 1;
}

// CGItemEquip::vf318 (0x4972C0): two armor pieces must both be robes or both not.
BOOL CGItemEquip::IsCompatibleWith(CGItem* pOther)
{
    return !IsArmor() || !pOther->IsArmor() || (IsRobe() == TRUE && pOther->IsRobe() == TRUE) ||
           (!IsRobe() && !pOther->IsRobe());
}

// CGItemEquip::vf54 (0x497340): equipment that is not an accessory or a slot-260 item and that
// CGObj allows; not with the magic parameter 'nrep', and with 'rep' only while its count is
// above 1.
int CGItemEquip::CanRepair()
{
    if (!IsEquip() || IsAccessory() || IsJobEquip() || !CGObj::CanRepair())
        return FALSE;
    WORD wOut;
    DWORD dwCount = 0;
    WORD wOutEdi = 0;
    if (FindMagParam(MAGPARAM_NREP, &wOut, &dwCount, NULL, &wOutEdi) != -1)
        return FALSE;
    if (FindMagParam(MAGPARAM_REP, &wOut, &dwCount, NULL, &wOutEdi) == -1)
        return TRUE;
    return dwCount > 1;
}

// sub_4973F0: nIndex 0 .. 12 and nValue up to 31 (asserted otherwise); the record's Variance
// gets the 5 bits, the stats are rebuilt and the dirty groups of the record are written by an
// AQ_BrutalQuery.
BOOL CGItemEquip::SetVariance(unsigned int nIndex, int nValue)
{
    if ((int)nIndex < 0 || nIndex > 12 || nValue > 31)
    {
        BSAssertFail();
        return FALSE;
    }
    int nShift = 5 * nIndex;
    unsigned __int64 nMask = ~((unsigned __int64)0x1F << nShift);
    unsigned __int64 nBits = (unsigned __int64)(__int64)(nValue & 0x1F) << nShift;
    CInstanceItem* pRecord = GetRecord();
    pRecord->SetColumn(&InstanceItemData::Variance,
                       (__int64)(((unsigned __int64)pRecord->Variance & nMask) | nBits));
    UpdateStats(0);
    std::string strQuery;
    GetRecord()->BuildUpdate(strQuery, -1);
    if (strQuery.size())
        AQ_BrutalQuery::Post(strQuery);
    return TRUE;
}

// CGItemEquip::vf301 (0x497510): FALSE with the error when the owner is not a player or, for a
// slot-261 item, in one of the states that block it.
BOOL CGItemEquip::CheckUnequip(WORD* pwResult)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
    {
        *pwResult = 2;
        return FALSE;
    }
    if (IsJobSuit() == TRUE)
    {
        CGObjPC* pPC = (CGObjPC*)m_pOwner;
        CGObj* pPlayer = GObj_Cast(pPC);
        if (pPlayer->m_pLifeState[6] == 7)
        {
            *pwResult = 0x18CD;
            return FALSE;
        }
        if (pPC->IsRiding())
        {
            *pwResult = 0x18CA;
            return FALSE;
        }
        if (pPlayer->m_pLifeState[0x0D])
        {
            *pwResult = 0x1848;
            return FALSE;
        }
        if (pPlayer->IHaveCart() == TRUE)
        {
            *pwResult = 0x185A;
            return FALSE;
        }
        if (pPC->m_dw2178 > 0)
        {
            *pwResult = 0x1847;
            return FALSE;
        }
        if (static_cast<CGObjPC*>(pPlayer)->GetPartyID() || pPC->m_dwPartyMatchingID)
        {
            *pwResult = 0x18A0;
            return FALSE;
        }
        if (pPlayer->m_pRegion->m_pRef->IsBattleField)
        {
            *pwResult = 0x18A2;
            return FALSE;
        }
    }
    *pwResult = 1;
    return TRUE;
}

// CGItemEquip::vf302 (0x497630): as slot 301 with the job (slot 71 4), the free battle team,
// the trijob, gender, country, level and trijob level requirements.
BOOL CGItemEquip::CheckEquip(WORD* pwResult)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
    {
        *pwResult = 2;
        return FALSE;
    }
    if (GetRentState() != 1)
    {
        *pwResult = 0x183C;
        return FALSE;
    }
    if (IsJobSuit() == TRUE)
    {
        CGObjPC* pPC = (CGObjPC*)m_pOwner;
        CGObj* pPlayer = GObj_Cast(pPC);
        if (pPlayer->m_pLifeState[6] == 7)
        {
            *pwResult = 0x18CD;
            return FALSE;
        }
        if (pPC->IsRiding())
        {
            *pwResult = 0x18CA;
            return FALSE;
        }
        if (pPlayer->GetJobState() != 4)
        {
            *pwResult = 0x1847;
            return FALSE;
        }
        if (pPC->IsInFreeBattleTeam() == TRUE)
        {
            *pwResult = 0x18A3;
            return FALSE;
        }
        BYTE byKind;
        if (IsTraderSuit() == TRUE)
            byKind = 1;
        else
            byKind = (BYTE)((IsJobSuitType2() != TRUE) + 2);
        *pwResult = pPC->CheckTrijobEquip(byKind);
        if (*pwResult != 1)
            return FALSE;

        BYTE byGender = ((const RefObjItem*)m_pRecord->m_pRefObj)->ReqGender;
        if (byGender != pPlayer->GetGender() &&
            ((const RefObjItem*)m_pRecord->m_pRefObj)->ReqGender != 2)
        {
            *pwResult = 0x1816;
            return FALSE;
        }
        BYTE byCountry = m_pRecord->m_pRefObj->Country;
        if (byCountry != pPlayer->m_pRecord->m_pRefObj->Country && byCountry != 3)
        {
            *pwResult = 0x182F;
            return FALSE;
        }
        BYTE byLevel = pPlayer->GetLevel();
        if (GetReqLevel(0) > byLevel)
        {
            *pwResult = 0x1810;
            return FALSE;
        }
        const RefObjCommon* pRef = m_pRecord->m_pRefObj;
        BYTE byTrijobLevel = pRef->ReqLevel[1].Type >= 0 ? pRef->ReqLevel[1].Level : 0;
        if (byTrijobLevel > pPC->m_Trijob.GetLevel())
        {
            *pwResult = 0x18A3;
            return FALSE;
        }
    }
    *pwResult = 1;
    return TRUE;
}

// CGItemEquip::vf306 (0x497F20): the use of an avatar item (TypeID3 14) by its owner: TypeID4 1
// runs slot 325, another TypeID4 is asserted and logged. *pnCount becomes 1; 2 (asserted)
// without a player owner.
WORD CGItemEquip::DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR nArg3)
{
    if (!m_pOwner || !GObj_Cast(m_pOwner)->IsPC())
    {
        BSAssertFail();
        return 2;
    }
    WORD wResult = 0x183E;
    WORD wTypeID;
    if ((*GetTID(&wTypeID) & 0x780) == 0x700)
    {
        if ((*GetTID(&wTypeID) >> 11) != 1)
        {
            BSAssertFail();
            LogPrintf(0x1000000, "##Unregister TID4(%d) is used!!## %s %s %d",
                      *GetTID(&wTypeID) >> 11, s_szGItemEquipFile, "CGItemEquip::DoJob", 2024);
            *pnCount = 1;
            return wResult;
        }
        ActivateAvatarItem((DWORD_PTR)pMsg, &wResult, nArg3);
    }
    *pnCount = 1;
    return wResult;
}

// CGItemEquip::vf325 (0x498060): an unused avatar item of a player in state 0x11 == 1 gets its
// end time (now + the first parameter of the reference item in seconds) in Data, written by an
// AQ_AvatarSpecial job (0x1811 when it cannot be filled or posted).
void CGItemEquip::ActivateAvatarItem(DWORD_PTR nArg1, WORD* pwResult, DWORD_PTR nArg3)
{
    *pwResult = 2;
    CGObjPC* pPC = (CGObjPC*)m_pOwner;
    if (!pPC)
        return;
    CGObj* pPlayer = GObj_Cast(pPC);
    if (pPlayer->m_pLifeState[0x11] != 1)
    {
        *pwResult = 0x186B;
        return;
    }
    CInstanceItem* pRecord = GetRecord();
    if (pRecord->Data)
    {
        *pwResult = 2;
        return;
    }

    CTimeSpan span(0, 0, 0, ((const RefObjItem*)pRecord->m_pRefObj)->Params[0].Param);
    CDateTime timeEnd = CDateTime::GetCurrent();
    timeEnd += span;
    pRecord->SetColumn(&InstanceItemData::Data, (int)timeEnd.m_time);

    AQ_AvatarSpecial* pJob = AQ_AvatarSpecial::Alloc();
    if (!pJob->Init(pPlayer->GetJID(), pRecord, 2, this))
    {
        pJob->ReturnToPool();
        *pwResult = 0x1811;
        return;
    }
    *pwResult = GameDBJob_Post(pJob, 1) ? 1 : 0x1811;
}

// sub_498020
void CGItemEquip::AttachOptLevelBonus(WORD* pwResult)
{
    *pwResult = AttachAbilityByItemOptLevel();
    if (*pwResult == 1)
        *pwResult = AttachMagicOptByItemOptLevel();
}

// NoOp_2 (0x498050)
void CGItemEquip::DetachOptLevelBonus(WORD* pwResult)
{
    *pwResult = DetachMagicOptByItemOptLevel();
}

// sub_498160: the option of a row is found by its ID in the magic option levels (0x60B010,
// named ShardMap_LowerBound in the database, is a find: it compares the key).
WORD CGItemEquip::AttachAbilityByItemOptLevel()
{
    CInstanceItem* pRecord = GetRecord();
    if (!pRecord)
        return 0x1811;

    CReferenceData::RefItemOptLevelVector vecRow;
    if (!g_pGameReferenceData)
        BSAssertFail();
    if (!g_pGameReferenceData->FindItemOptLevelRows134(pRecord->OptLevel, pRecord->RefItemID, vecRow))
    {
        LogPrintf(0x2000000, "Invalid find key inserted! [RefItemID:%d / OptLevel:%d]",
                  pRecord->RefItemID, pRecord->OptLevel);
        return 0x1811;
    }

    for (size_t i = 0; i < vecRow.size(); ++i)
    {
        const RefMagicOptByItemOptLevel* pRow =
            static_cast<const RefMagicOptByItemOptLevel*>(vecRow[i]);
        if (!g_pGameReferenceData)
            BSAssertFail();
        WORD wID = pRow->MagicOptID;
        MagicOptLevelMap& map = g_pGameReferenceData->m_MagicOpt.m_mapMagicOptLevel;
        MagicOptLevelMap::iterator it = map.find(wID);
        mfunc_desc* pDesc = it != map.end() ? it->second->pDesc : NULL;
        if (!pDesc)
        {
            BSAssertFail();
            return 0x1811;
        }
        if (!g_pGameReferenceData)
            BSAssertFail();
        RefMagicOptLevel* pLevel =
            g_pGameReferenceData->m_MagicOpt.FindMagicOptLevelEntry(pRow->MagicOptID);
        if (!pLevel)
        {
            BSAssertFail();
            return 0x1811;
        }
        ApplyMagicOptParam(pDesc->m_dwCode, (int)pRow->Value, 
                                      pLevel->MLevel, NULL);
    }
    return 1;
}

// sub_498370: the owner's parameter block is tested as owner + 0xA30 against NULL (never NULL
// for an owner).
WORD CGItemEquip::AttachMagicOptByItemOptLevel()
{
    CInstanceItem* pRecord = GetRecord();
    if (!pRecord)
        return 0x1811;
    CReferenceData::RefItemOptLevelVector vecRow;
    if (!g_pGameReferenceData)
        BSAssertFail();
    if (!g_pGameReferenceData->FindItemOptLevelRows128(pRecord->OptLevel, pRecord->RefItemID, vecRow))
    {
        LogPrintf(0x2000000, "Invalid find key inserted! [RefItemID:%d / OptLevel:%d]",
                  pRecord->RefItemID, pRecord->OptLevel);
        return 2;
    }
    CGCharSkillBlock* pBlock = &static_cast<CGObjChar*>(m_pOwner)->m_SkillBlock;
    if (!pBlock)
        return 0x1811;
    for (size_t i = 0; i < vecRow.size(); ++i)
        pBlock->AddGrantedSkill(static_cast<const RefSkillByItemOptLevel*>(vecRow[i])->SkillID);
    return 1;
}

// sub_4984C0
WORD CGItemEquip::DetachMagicOptByItemOptLevel()
{
    CInstanceItem* pRecord = GetRecord();
    if (!pRecord)
        return 0x1811;
    CReferenceData::RefItemOptLevelVector vecRow;
    if (!g_pGameReferenceData)
        BSAssertFail();
    if (!g_pGameReferenceData->FindItemOptLevelRows128(pRecord->OptLevel, pRecord->RefItemID, vecRow))
    {
        LogPrintf(0x2000000, "Invalid find key inserted! [RefItemID:%d / OptLevel:%d]",
                  pRecord->RefItemID, pRecord->OptLevel);
        return 2;
    }
    CGCharSkillBlock* pBlock = &static_cast<CGObjChar*>(m_pOwner)->m_SkillBlock;
    if (!pBlock)
        return 0x1811;
    for (size_t i = 0; i < vecRow.size(); ++i)
        pBlock->RemoveSkill(static_cast<const RefSkillByItemOptLevel*>(vecRow[i])->SkillID);
    return 1;
}

// sub_498610: TypeID 3-1-14 (not bionic): FALSE once the end time (Data) is before now.
BOOL CGItem::IsAvatarPeriodValid()
{
    WORD wBuffer;
    WORD wTypeID = *GetTID(&wBuffer);
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0xC || (wTypeID & 0x60) != 0x20 ||
        (wTypeID & 0x780) != 0x700)
    {
        return TRUE;
    }
    CDateTime timeEnd;
    timeEnd.m_time = GetRecord()->Data;
    CDateTime now = CDateTime::GetCurrent();
    return !(timeEnd.m_time < now.m_time);
}

// sub_498690: the codes are the four-character option codes of mfunc_desc (shown big-endian).
// The values go to the keeper as an unsigned int; "str" / "int" with 0 take the signed MLevel,
// "bri" / "brna" / "cri" add the BR / CHR of the item (0 when broken), "stra" / "inta" / "luca" /
// "mdia" add the base modifier of their entry. The listed no-op codes return, the rest assert.
void CGItemEquip::ApplyMagicOptParam(DWORD dwCode, int nValue, DWORD dwMLevel, void* pTarget)
{
    CParamKeeper* pKeeper = &static_cast<CGObjChar*>(m_pOwner)->m_Param;
    CGCharSkillBlock* pBlock = &static_cast<CGObjChar*>(m_pOwner)->m_SkillBlock;
    if (!pKeeper || !pBlock)
    {
        BSAssertFail();
        return;
    }

    float fValue;
    switch (dwCode)
    {
    // no-op codes
    case 0x6572:        // "er"
    case 0x6872:        // "hr"
    case 0x617065:      // "ape"
    case 0x726570:      // "rep"
    case 0x61737472:    // "astr"
    case 0x61746861:    // "atha"
    case 0x64757261:    // "dura"
    case 0x64757275:    // "duru"
    case 0x6C75636B:    // "luck"
    case 0x6E726570:    // "nrep"
    case 0x7265696E:    // "rein"
    case 0x736F6C69:    // "soli"
        return;

    // the elemental entries 27 .. 32 (27 and 28 for "fz")
    case 0x667A:        // "fz"
    case 0x6275:        // "bu"
    case 0x6573:        // "es"
    case 0x7073:        // "ps"
    case 0x7A62:        // "zb"
    {
        int nSecond = -1;
        int nID;
        if (dwCode > 0x667A)
            nID = dwCode == 0x7073 ? 31 : 32;
        else if (dwCode == 0x667A)
        {
            nID = 27;
            nSecond = 28;
        }
        else if (dwCode == 0x6275)
            nID = 30;
        else
            nID = 29;
        fValue = (float)(DWORD)nValue;
        pKeeper->Set(nID, 0, (DWORD_PTR)this, fValue);
        if (nSecond != -1)
            pKeeper->Set(nSecond, 0, (DWORD_PTR)this, fValue);
        return;
    }

    case 0x6870:        // "hp"
    case 0x687061:      // "hpa"
        pKeeper->Set(3, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6D70:        // "mp"
    case 0x6D7061:      // "mpa"
        pKeeper->Set(4, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x627269:      // "bri"
    case 0x62726E61:    // "brna"
    {
        int nBR = (int)(__int64)(m_bBroken == TRUE ? 0.0f : m_fBR);
        pKeeper->Set(10, 0, (DWORD_PTR)this, (float)(DWORD)(nBR + nValue));
        return;
    }
    case 0x637269:      // "cri"
    {
        int nCHR = (int)(__int64)(m_bBroken == TRUE ? 0.0f : m_fCHR);
        pKeeper->Set(12, 0, (DWORD_PTR)this, (float)(DWORD)(nCHR + nValue));
        return;
    }
    case 0x657261:      // "era"
        pKeeper->Set(9, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x687261:      // "hra"
        pKeeper->Set(11, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6576626C:    // "evbl"
        pKeeper->Set(56, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x65766372:    // "evcr"
        pKeeper->Set(57, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x68706E61:    // "hpna"
        pKeeper->Set(52, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6D706E61:    // "mpna"
        pKeeper->Set(53, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x68707267:    // "hprg"
        pKeeper->Set(25, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6D707267:    // "mprg"
        pKeeper->Set(26, 1, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x68706D70:    // "hpmp"
        fValue = (float)(DWORD)nValue;
        pKeeper->Set(25, 1, (DWORD_PTR)this, fValue);
        pKeeper->Set(26, 1, (DWORD_PTR)this, fValue);
        return;
    case 0x64727561:    // "drua": entries 128 .. 131
        fValue = (float)(DWORD)nValue;
        pKeeper->Set(128, 0, (DWORD_PTR)this, fValue);
        pKeeper->Set(129, 0, (DWORD_PTR)this, fValue);
        pKeeper->Set(130, 0, (DWORD_PTR)this, fValue);
        pKeeper->Set(131, 0, (DWORD_PTR)this, fValue);
        return;
    case 0x64617261:    // "dara": entries 174 .. 177, negative, mode 2
        fValue = -(float)(DWORD)nValue;
        pKeeper->Set(174, 2, (DWORD_PTR)this, fValue);
        pKeeper->Set(175, 2, (DWORD_PTR)this, fValue);
        pKeeper->Set(176, 2, (DWORD_PTR)this, fValue);
        pKeeper->Set(177, 2, (DWORD_PTR)this, fValue);
        return;

    // strength (entry 1) and intellect (entry 2)
    case 0x737472:      // "str"
        fValue = nValue ? (float)(DWORD)nValue : (float)(int)dwMLevel;
        pKeeper->Set(1, 0, (DWORD_PTR)this, fValue);
        return;
    case 0x7374726A:    // "strj"
    case 0x73747276:    // "strv"
        pKeeper->Set(1, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x73747261:    // "stra"
        nValue += (int)(__int64)pKeeper->GetBaseModifier(1, (DWORD_PTR)this);
        pKeeper->Set(1, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x696E74:      // "int"
        fValue = nValue ? (float)(DWORD)nValue : (float)(int)dwMLevel;
        pKeeper->Set(2, 0, (DWORD_PTR)this, fValue);
        return;
    case 0x696E746A:    // "intj"
    case 0x696E7476:    // "intv"
        pKeeper->Set(2, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x696E7461:    // "inta"
        nValue += (int)(__int64)pKeeper->GetBaseModifier(2, (DWORD_PTR)this);
        pKeeper->Set(2, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6C756361:    // "luca"
        nValue += (int)(__int64)pKeeper->GetBaseModifier(173, (DWORD_PTR)this);
        pKeeper->Set(173, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x6D646961:    // "mdia"
        nValue += (int)(__int64)pKeeper->GetBaseModifier(188, (DWORD_PTR)this);
        pKeeper->Set(188, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;
    case 0x756D6475:    // "umdu"
        pKeeper->Set(259, 0, (DWORD_PTR)this, (float)(DWORD)nValue);
        return;

    // the lists of the parameter block (source: the item)
    case 0x72736C69:    // "rsli"
        ((CGCharSkillBlock*)pBlock)->AddItemResist(0, (DWORD)nValue, this);
        return;
    case 0x72666569:    // "rfei"
        ((CGCharSkillBlock*)pBlock)->AddItemResist(3, (DWORD)nValue, this);
        return;
    case 0x72737469:    // "rsti"
        ((CGCharSkillBlock*)pBlock)->AddItemResist(7, (DWORD)nValue, this);
        return;
    case 0x72646969:    // "rdii"
        ((CGCharSkillBlock*)pBlock)->AddItemResist(8, (DWORD)nValue, this);
        return;
    case 0x72637369:    // "rcsi"
        ((CGCharSkillBlock*)pBlock)->AddItemResist(15, (DWORD)nValue, this);
        return;

    // the elemental entries and lists with the target as the source (nothing without one)
    case 0x72616C73:    // "rals"
        if (pTarget)
        {
            fValue = (float)(DWORD)nValue;
            pKeeper->Set(27, 0, (DWORD_PTR)pTarget, fValue);
            pKeeper->Set(28, 0, (DWORD_PTR)pTarget, fValue);
            pKeeper->Set(29, 0, (DWORD_PTR)pTarget, fValue);
            pKeeper->Set(30, 0, (DWORD_PTR)pTarget, fValue);
            pKeeper->Set(31, 0, (DWORD_PTR)pTarget, fValue);
            pKeeper->Set(32, 0, (DWORD_PTR)pTarget, fValue);
            ((CGCharSkillBlock*)pBlock)->AddItemResist(15, (DWORD)nValue, pTarget);
            ((CGCharSkillBlock*)pBlock)->AddItemResist(8, (DWORD)nValue, pTarget);
            ((CGCharSkillBlock*)pBlock)->AddItemResist(0, (DWORD)nValue, pTarget);
            ((CGCharSkillBlock*)pBlock)->AddItemResist(3, (DWORD)nValue, pTarget);
        }
        return;
    // "reis": the set item option level on the owner's inventory group (nothing without a
    // target); the slot register is the code with the value in its low byte (only al is set).
    case 0x72656973:    // "reis"
        if (pTarget)
            ((CGObjChar*)m_pOwner)->ApplySetItemOptLevel2ThisGroup((int)((dwCode & 0xFFFFFF00) | (BYTE)nValue),
                pTarget);
        return;

    default:
        BSAssertFail();
        return;
    }
}

// sub_4991B0: the ID is found in the magic option levels (0x60B010 is a find).
int CGItem::FindMagParamByCode(WORD* pwID, DWORD dwCode, WORD wID, WORD* pwHigh, DWORD* pdwValue)
{
    for (int i = 0;; ++i)
    {
        BYTE byNum = GetRecord()->MagParamNum;
        if (byNum > 12)
        {
            LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
            BSAssertFail();
        }
        if (i >= byNum)
            break;
        __int64 nParam = GetRecord()->MagParam[i];
        *pdwValue = (DWORD)(nParam >> 32);
        *pwID = (WORD)nParam;
        *pwHigh = (WORD)((DWORD)nParam >> 16);
        if (!g_pGameReferenceData)
            BSAssertFail();
        MagicOptLevelMap& map = g_pGameReferenceData->m_MagicOpt.m_mapMagicOptLevel;
        MagicOptLevelMap::iterator it = map.find(*pwID);
        if (it != map.end())
        {
            mfunc_desc* pDesc = it->second->pDesc;
            if (pDesc && pDesc->m_dwCode == dwCode && wID == *pwID)
                return i;
        }
    }
    *pwID = 0;
    *pwHigh = 0;
    *pdwValue = 0;
    return -1;
}

// RemoveParamKeeperItemEntry (0x497830): the common stats (ID 5 .. 16, 190 .. 193, 11), then by
// kind: a weapon its range and the percentages 33 .. 37 (TypeID4 14: entry 4 = 50 in mode 1), an
// armor piece the defence percentages 37 + TypeID4 / 43 + TypeID4 and the set bonus (23, 24 and
// 141 by the set type), a shield 58 / 59; last the critical (12).
BOOL RemoveParamKeeperItemEntry(CGItemEquip* pItem, CGObjPC* pPC)
{
    if (!pItem->IsEquip() || !pItem->m_pOwner || pItem->m_bBroken == TRUE)
        return FALSE;

    CParamKeeper* pKeeper = &pPC->m_Param;
#define EQUIP_STAT(member) (pItem->m_bBroken == TRUE ? 0.0f : pItem->member)
    pKeeper->Set(5, 0, (DWORD_PTR)pItem, pItem->m_fPD);
    pKeeper->Set(6, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMD));
    pKeeper->Set(7, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fPAR));
    pKeeper->Set(8, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMAR));
    pKeeper->Set(9, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fER));
    pKeeper->Set(10, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fBR));
    pKeeper->Set(13, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fPAttackMin));
    pKeeper->Set(14, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fPAttackMax));
    pKeeper->Set(191, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fPAttackMin));
    pKeeper->Set(190, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fPAttackMax));
    pKeeper->Set(193, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMAttackMin));
    pKeeper->Set(192, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMAttackMax));
    pKeeper->Set(15, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMAttackMin));
    pKeeper->Set(16, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fMAttackMax));
    pKeeper->Set(11, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fHR));

    WORD wTypeID;
    if (pItem->IsWeapon())
    {
        DWORD dwRange = pItem->m_bBroken == TRUE
                            ? 0
                            : ((const RefObjItem*)pItem->m_pRecord->m_pRefObj)->Range;
        pKeeper->Set(33, 0, 0, (float)(int)dwRange);
        pKeeper->Set(34, 0, 0, (float)(EQUIP_STAT(m_fPAStrMin) * 100.0));
        pKeeper->Set(35, 0, 0, (float)(EQUIP_STAT(m_fMAIntMin) * 100.0));
        pKeeper->Set(36, 0, 0, (float)(EQUIP_STAT(m_fPAStrMax) * 100.0));
        pKeeper->Set(37, 0, 0, (float)(EQUIP_STAT(m_fMAIntMax) * 100.0));
        if ((*pItem->GetTID(&wTypeID) & 0xF800) == 0x7000)
            pKeeper->Set(4, 1, (DWORD_PTR)pItem, 50.0f);
    }
    else if (pItem->IsArmor())
    {
        float fValue = (float)(EQUIP_STAT(m_fPDStr) * 100.0);
        pKeeper->Set((WORD)((*pItem->GetTID(&wTypeID) >> 11) + 37), 0, 0, fValue);
        fValue = (float)(EQUIP_STAT(m_fMDInt) * 100.0);
        pKeeper->Set((WORD)((*pItem->GetTID(&wTypeID) >> 11) + 43), 0, 0, fValue);

        // The set bonus by the set type of the player.
        BYTE bySetType = 0;
        float fBonus = 0.0f;
        float fRest = 100.0f;
        if (((CGObjPC*)pItem->m_pOwner)->GetEquipSetType(&bySetType))
        {
            switch (bySetType)
            {
            case 3:
            case 11:
                break;
            case 2:
            case 10:
                fBonus = 10.0f;
                fRest = 90.0f;
                break;
            case 1:
            case 9:
                fBonus = 20.0f;
                fRest = 80.0f;
                break;
            default:
                BSAssertFail();
                LogPrintf(0x2000000,
                          "RemoveParamKeeperItemEntry() - What the hell this equip set type? -_-; "
                          "(btType: %d)", bySetType);
                break;
            }
        }
        pKeeper->Set(23, 2, 0, fBonus);
        pKeeper->Set(24, 2, 0, fBonus);
        pKeeper->Set(141, 0, 0, fRest);
    }
    else if (pItem->IsShield())
    {
        pKeeper->Set(58, 0, 0, (float)(EQUIP_STAT(m_fPDStr) * 100.0));
        pKeeper->Set(59, 0, 0, (float)(EQUIP_STAT(m_fMDInt) * 100.0));
    }
    pKeeper->Set(12, 0, (DWORD_PTR)pItem, EQUIP_STAT(m_fCHR));
#undef EQUIP_STAT
    return TRUE;
}

// sub_4992E0
WORD CGItemEquip::ApplyItemAbility(void* pAbilityMgr, int nType, int nOp)
{
    IBindingOptionOP* pHandler = ((CGObjChar*)pAbilityMgr)->GetBindingOptionOP(nType);
    if (!pHandler)
        return 2;
    switch (nType)
    {
    case 1:
        return pHandler->Apply((CGObjPC*)m_pOwner, this);
    case 2:
        if (IsSetItem() == TRUE)
            return pHandler->Apply((CGObjPC*)m_pOwner, this);
        return 1;
    case 3:
        if (nOp == 1)
            pHandler->PutOnTheBindingItem((CGObjPC*)m_pOwner, this);
        else if (nOp == 2)
            pHandler->PutoutTheBindingItem((CGObjPC*)m_pOwner, this);
        return 1;
    default:
        BSAssertFail();
        return 2;
    }
}

// ---------------------------------------------------------------------------------------------
// CGItem rewrite helpers that read CGItemEquip fields (the callers pass equipment; formerly
// GItem_* free functions of GObjExtern.h / Transaction.h reading +0x194 / +0x1B8 .. +0x1C4).

// The WORD +0x194 of an item: the low WORD of CGItemEquip::m_nMaxDurability.
WORD CGItem::GetMaxDurability()
{
    return (WORD)static_cast<CGItemEquip*>(this)->m_nMaxDurability;
}

// The attack ranges of a weapon.
float CGItem::GetPhyAttackMin() const
{
    return static_cast<const CGItemEquip*>(this)->m_fPAttackMin;
}

float CGItem::GetPhyAttackMax() const
{
    return static_cast<const CGItemEquip*>(this)->m_fPAttackMax;
}

float CGItem::GetMagAttackMin() const
{
    return static_cast<const CGItemEquip*>(this)->m_fMAttackMin;
}

float CGItem::GetMagAttackMax() const
{
    return static_cast<const CGItemEquip*>(this)->m_fMAttackMax;
}
