#include "SR_GameServer/Enchant_EnchantAvatarItem.h"

#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Transaction.h"

namespace
{

// The magic parameter codes (RefMagicOpt Param1 / mfunc_desc::m_dwCode) tested here.
enum
{
    MAGPARAM_ATHA   = 0x61746861,   // 'atha'
    MAGPARAM_LUCK   = 0x6C75636B,   // 'luck'
    MAGPARAM_SOLI   = 0x736F6C69,   // 'soli'
    MAGPARAM_ASTR   = 0x61737472,   // 'astr'
    MAGPARAM_DURA   = 0x64757261,   // 'dura'
    MAGPARAM_REP    = 0x726570,     // 'rep'
    MAGPARAM_APE    = 0x617065,     // 'ape'
};

// The operations of the _LogItem rows written here.
enum
{
    LOG_ENCHANT_MAGIC_STONE         = 0x82,
    LOG_ENCHANT_MAGIC_STONE_FAIL    = 0x83,
    LOG_ENCHANT_MAGIC_ASSIM         = 0x84,
    LOG_ENCHANT_ATTR_STONE          = 0x85,
    LOG_ENCHANT_ATTR_STONE_FAIL     = 0x86,
    LOG_ENCHANT_ATTR_ASSIM          = 0x87,
};

// The value of a parameter can be raised to at most 1700.
const DWORD ENCHANT_MAX_PARAM_VALUE = 1700;

inline const RefObjItem* GetRefItem(CGItem* pItem)
{
    return static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
}

// Params[n].Desc of the reference item; NULL without a reference object (the std::string
// built from it then fails like the original's).
inline const char* GetRefParamDesc(const RefObjItem* pRef, int nIndex)
{
    return pRef ? pRef->Params[nIndex].Desc.c_str() : NULL;
}

inline int GetRefParam(const RefObjItem* pRef, int nIndex)
{
    return pRef ? pRef->Params[nIndex].Param : 0;
}

inline RefMagicOptTables& GameRef_GetMagicOpt()
{
    return GetSingleton_CGameReferenceData()->m_MagicOpt;
}

inline WORD GetTypeID(CGItem* pItem)
{
    WORD wTypeID;
    return *((CGObj*)pItem)->GetTID(&wTypeID);
}

// CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE) == CSTR_EQUAL, the length of the
// second string taken first.
inline BOOL StrEqualNoCase(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0x10001, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

// sub_501EA0 (item in ecx; CEnchant slot 10, CEnchant_EnchantAttrStone slot 9): a new
// variance (0 .. 31) for an attribute of the equipment. The lowest of four rolls (five for a
// sealed 3-1 item) picks the tier, starting from the magic parameter capacity of the item;
// -1 (asserted) when the code name has no reference object, 0 for NULL.
int RollAttrVariance(CGItem* pItem)
{
    if (!pItem)
        return 0;
    int nTier = pItem->GetMagParamCapacity();
    std::string strCodeName(pItem->GetCodeName());
    const RefObjCommon* pRef = reinterpret_cast<const RefObjCommon*>(
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName));
    if (!pRef)
    {
        BSAssertFail();
        return -1;
    }
    int anTier[6] = { 0, 23, 43, 63, 83, 100 };
    int nRolls = (InstanceItem_IsTypeID(pRef->TypeID, 1) && pRef->Rarity == 2) ? 5 : 4;
    for (int i = nRolls; i > 0; --i)
    {
        int nRoll = rand() % 6;
        if (nTier > nRoll)
            nTier = nRoll;
    }
    return 31 * anTier[nTier] / 100;
}

// sub_503EE0 (CEnchant_EnchantMagicStone / CEnchant_EnchantAvatarItem slot 0): an equipment
// goes to entry 0, a 3-3-11-1 or 3-3-11-7 item to entry 1.
WORD SetEquipOrMagicStone(CEnchant* pEnchant, DWORD dwSlot, CGItem* pItem)
{
    if (!pItem)
        return 2;
    int nIndex;
    if (pItem->IsEquip())
    {
        nIndex = 0;
    }
    else
    {
        if (!InstanceItem_IsTypeID(GetTypeID(pItem), 3, 11, 1) &&
            !RefTID_Is_3_3_11_7(GetTypeID(pItem)))
        {
            return ENCHANT_ERR_WRONG_ITEM;
        }
        nIndex = 1;
    }
    PC_MAKESTUFF_ENTRY* pEntry = pEnchant->GetEntries() + nIndex;
    if (pEntry->dw4)
        return ENCHANT_ERR_ENTRY_USED;
    pEntry->dwSlot = dwSlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = 1;
    return 1;
}

// The attribute codes of an equipment kind (sub_502C80).
const char* const s_apszArmorAttr[] =
{
    "NATTR_DUR", "NATTR_PDSTR", "NATTR_MDINT", "NATTR_PD", "NATTR_MD", "NATTR_ER",
};

const char* const s_apszWeaponAttr[] =
{
    "NATTR_DUR", "NATTR_PASTR", "NATTR_MAINT", "NATTR_HR", "NATTR_PA", "NATTR_MA",
    "NATTR_CRITICAL",
};

const char* const s_apszShieldAttr[] =
{
    "NATTR_DUR", "NATTR_PDSTR", "NATTR_MDINT", "NATTR_BR", "NATTR_PD", "NATTR_MD",
};

const char* const s_apszAccessoryAttr[] =
{
    "NATTR_PAR", "NATTR_MAR",
};

template <size_t N>
void AppendAttrNames(std::vector<std::string>& vec, const char* const (&apsz)[N])
{
    for (size_t i = 0; i < N; ++i)
        vec.push_back(std::string(apsz[i]));
}

}  // namespace

// sub_503D30: slot 7 of the three stone / avatar classes (one function after identical-code
// folding).
#define ENCHANT_DEFINE_SUM_SUCCESS_RATIO(Class)                                     \
    int Class::SumSuccessRatio()                                                    \
    {                                                                               \
        int nRatio = GetSuccessRatio();                                             \
        return nRatio + (int)m_pPC->GetParam(172);                                  \
    }

// 0x506380 (also CAIState_IDLE slot 1, CEnchant_SocketMaker / SocketStoneEraser slot 5).
#define ENCHANT_DEFINE_SLOT05(Class)                                                \
    WORD Class::Slot05()                                                            \
    {                                                                               \
        return 1;                                                                   \
    }

// ---------------------------------------------------------------------------------------------
// CEnchant_EnchantAttrStone

CEnchant_EnchantAttrStone::CEnchant_EnchantAttrStone(CGObjPC* pPC)
    : CEnchant(pPC)
{
}

WORD CEnchant_EnchantAttrStone::SetItem(DWORD dwSlot, CGItem* pItem)
{
    if (!pItem)
        return 2;
    int nIndex = -1;
    if (pItem->IsEquip())
        nIndex = 0;
    else if (InstanceItem_IsTypeID(GetTypeID(pItem), 3, 11, 2))
        nIndex = 1;
    else
        return ENCHANT_ERR_WRONG_ITEM;          // as the magic stone and the avatar item
    PC_MAKESTUFF_ENTRY* pEntry = GetEntries() + nIndex;
    if (pEntry->dw4)
        return ENCHANT_ERR_ENTRY_USED;
    pEntry->dwSlot = dwSlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = 1;
    return 1;
}

WORD CEnchant_EnchantAttrStone::Execute(DWORD* pdwFlags)
{
    return ExecuteStoneEnchant(pdwFlags, LOG_ENCHANT_ATTR_STONE_FAIL, FALSE);
}

WORD CEnchant_EnchantAttrStone::CheckItems()
{
    WORD wResult = CEnchant::CheckItems();
    if (wResult != 1)
        return wResult;
    CGItem* pTarget = GetTarget();
    int nDegree = pTarget->GetDegree();
    if (nDegree != GetRefParam(GetRefItem(GetStone()), 0))
        return ENCHANT_ERR_ATTR_MISMATCH;
    std::string strKind(GetRefParamDesc(GetRefItem(GetStone()), 3));
    if (!strKind.size())
        return 2;
    BOOL bMatch;
    if (StrEqualNoCase(strKind.c_str(), "weapon"))
        bMatch = pTarget->IsWeapon();
    else if (!Util_StrCmpNoCase(strKind.c_str(), "armor"))
        bMatch = pTarget->IsArmor();
    else if (!Util_StrCmpNoCase(strKind.c_str(), "accessory"))
        bMatch = pTarget->IsAccessory();
    else if (!Util_StrCmpNoCase(strKind.c_str(), "shield"))
        bMatch = pTarget->IsShield();
    else if (!Util_StrCmpNoCase(strKind.c_str(), "armor,shield"))
        bMatch = pTarget->IsShield() || pTarget->IsArmor();
    else
        bMatch = TRUE;
    return bMatch ? 1 : ENCHANT_ERR_ATTR_MISMATCH;
}

ENCHANT_DEFINE_SLOT05(CEnchant_EnchantAttrStone)

int CEnchant_EnchantAttrStone::GetSuccessRatio()
{
    CGItem* pStone = GetStone();
    if (!pStone)
        return 0;
    const RefObjItem* pRef = GetRefItem(pStone);
    if (!pRef)
        return 0;
    return pRef->Params[3].Param;
}

ENCHANT_DEFINE_SUM_SUCCESS_RATIO(CEnchant_EnchantAttrStone)

int CEnchant_EnchantAttrStone::GetStoneAttrIndex()
{
    CGItem* pTarget = GetTarget();
    if (!pTarget)
        return -1;
    CGItem* pStone = GetStone();
    if (!pStone)
        return -1;
    std::string strName(GetRefParamDesc(GetRefItem(pStone), 0));
    if (!strName.size())
        return -1;
    std::vector<std::string> vecAttr;
    if (pTarget->IsArmor())
        AppendAttrNames(vecAttr, s_apszArmorAttr);
    else if (pTarget->IsWeapon())
        AppendAttrNames(vecAttr, s_apszWeaponAttr);
    else if (pTarget->IsShield())
        AppendAttrNames(vecAttr, s_apszShieldAttr);
    else if (pTarget->IsAccessory())
        AppendAttrNames(vecAttr, s_apszAccessoryAttr);
    for (size_t i = 0; i < vecAttr.size(); ++i)
    {
        if (StrEqualNoCase(strName.c_str(), vecAttr[i].c_str()))
            return (int)i;
    }
    return -1;
}

WORD CEnchant_EnchantAttrStone::BlessItem(DWORD* /*pdwFlags*/)
{
    CGItem* pTarget = GetTarget();
    if (!pTarget)
        return 2;
    int nValue = RollAttrVariance(pTarget);
    int nAttr = GetStoneAttrIndex();
    if (nAttr < 0 || nValue < 0)
        return 2;
    int nBefore = GetAttrValue((BYTE)nAttr);
    static_cast<CGItemEquip*>(pTarget)->SetVariance(nAttr, nValue);
    int nAfter = GetAttrValue((BYTE)nAttr);
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ENCHANT_ATTR_STONE,
                                        (BYTE)GetEntry(0)->dwSlot, (BYTE)nAttr, nBefore,
                                        (__int64)(DWORD)nAfter, NULL, NULL, 0);
    CGItem* pStone = GetStone();
    if (!pStone)
        return 2;
    int nRoll = rand() % 101;
    if (GetOptLevel(pStone) <= nRoll)
        return 1;

    // The assimilation: an 'ape' parameter is used up first; otherwise one attribute (not the
    // one just set) or one magic parameter gets a new value.
    WORD wID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    mfunc_desc* pDesc;
    int nIndex = pTarget->FindMagParam(MAGPARAM_APE, &wHigh, &dwValue, &pDesc, &wID);
    if (nIndex == -1)
    {
        BYTE byMagParamNum = pTarget->GetMagParamNum();
        int nAttrCount = GetAttrCount(pTarget);
        int nPick = rand() % (byMagParamNum + nAttrCount);
        if (nPick < nAttrCount)
        {
            if (nAttr != nPick)
                SetEnchantAttrToAttrAssim(pTarget, (BYTE)nPick);
        }
        else if (byMagParamNum)
        {
            SetEnchantMagicToAttrAssim(pTarget, (BYTE)(nPick - nAttrCount));
        }
        return 1;
    }
    if (dwValue <= 1)
        pTarget->RemoveMagParam(nIndex);
    else
        pTarget->SetMagParam(nIndex, wID, dwValue - 1);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CEnchant_EnchantMagicStone

CEnchant_EnchantMagicStone::CEnchant_EnchantMagicStone(CGObjPC* pPC)
    : CEnchant(pPC)
{
}

WORD CEnchant_EnchantMagicStone::SetItem(DWORD dwSlot, CGItem* pItem)
{
    return SetEquipOrMagicStone(this, dwSlot, pItem);
}

WORD CEnchant_EnchantMagicStone::Execute(DWORD* pdwFlags)
{
    return ExecuteStoneEnchant(pdwFlags, LOG_ENCHANT_MAGIC_STONE_FAIL, FALSE);
}

ENCHANT_DEFINE_SLOT05(CEnchant_EnchantMagicStone)

int CEnchant_EnchantMagicStone::GetSuccessRatio()
{
    CGItem* pStone = GetStone();
    if (!pStone)
        return 0;
    const RefObjItem* pRef = GetRefItem(pStone);
    if (!pRef)
        return 0;
    return pRef->Params[3].Param;
}

ENCHANT_DEFINE_SUM_SUCCESS_RATIO(CEnchant_EnchantMagicStone)

WORD CEnchant_EnchantMagicStone::BlessItem(DWORD* /*pdwFlags*/)
{
    CGItem* pTarget = GetTarget();
    if (!pTarget)
        return 2;
    BYTE byMagParamNum = pTarget->GetRecord()->MagParamNum;
    if (byMagParamNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byMagParamNum);
        BSAssertFail();
    }
    if (byMagParamNum > pTarget->GetMagParamCapacity())
        return 2;
    PC_MAKESTUFF_ENTRY* pStoneEntry = GetEntry(1);
    std::string strName(GetRefParamDesc(GetRefItem((CGItem*)pStoneEntry->dw4), 0));
    if (!strName.size())
        return 2;
    RefMagicOptGroupByName* pGroup = GameRef_GetMagicOpt().FindMagicOptByCodeName(strName);
    if (!pGroup)
    {
        LogPrintf(0x2000001,
                  "CEnchant_EnchantMagicStone::_BlessItem() Can't find Magic [%s] option from "
                  "Ref Table!",
                  strName.c_str());
        return 2;
    }
    int nDegree = GetRefParam(GetRefItem((CGItem*)pStoneEntry->dw4), 0);
    if (pTarget->GetDegree() != nDegree)
        return ENCHANT_ERR_MAGIC_DEGREE;
    if (!GameRef_GetMagicOpt().IsApplicableByName(strName,
                                                  pTarget->GetRecord()->m_pRefObj))
    {
        return ENCHANT_ERR_MAGOPT_UNAVAILABLE;
    }
    RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, nDegree);
    if (!pLevel)
        return 2;

    WORD wID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    int nIndex = pTarget->FindMagParam(pLevel->pDesc->m_dwCode, &wHigh, &dwValue, NULL,
                                    &wID);
    if (nIndex == -1)
        wID = pLevel->ID;
    DWORD dwCode = pLevel->pDesc->m_dwCode;
    if (dwCode == MAGPARAM_REP && nIndex == -1)
        return ENCHANT_ERR_NO_REP;
    if (dwCode == MAGPARAM_ASTR)
    {
        WORD wAthaID = 0;
        DWORD dwAtha = 0;
        WORD wAthaHigh;
        if (pTarget->FindMagParam(MAGPARAM_ATHA, &wAthaHigh, &dwAtha, NULL, &wAthaID) ==
                -1 ||
            dwAtha <= dwValue)
        {
            return ENCHANT_ERR_ASTR_ABOVE_ATHA;
        }
    }
    DWORD dwNew;
    dwCode = pLevel->pDesc->m_dwCode;
    if (dwCode == MAGPARAM_ATHA || dwCode == MAGPARAM_LUCK || dwCode == MAGPARAM_SOLI ||
        dwCode == MAGPARAM_ASTR || dwCode == MAGPARAM_APE)
    {
        dwNew = dwValue + 1;
        if (dwNew > 6)
            return ENCHANT_ERR_MAX_VALUE;
    }
    else if (dwCode == MAGPARAM_REP)
    {
        dwNew = dwValue + 1;
        if (dwNew > 7)
            return ENCHANT_ERR_MAX_VALUE;
    }
    else
    {
        dwNew = pLevel->pDesc->Random();
    }
    if (dwNew < 1)
        dwNew = 1;
    else if (dwNew >= ENCHANT_MAX_PARAM_VALUE)
        dwNew = ENCHANT_MAX_PARAM_VALUE;

    BOOL bResult = 0;
    if (nIndex == -1)
    {
        if (byMagParamNum < pTarget->GetMagParamCapacity())
            bResult = pTarget->AddMagParam(wID, dwNew);
    }
    else
    {
        bResult = pTarget->SetMagParam(nIndex, wID, dwNew);
    }
    if (bResult == 1)
    {
        WORD wLogValue = MAKEWORD((BYTE)dwNew, (BYTE)dwValue);
        MagParamCodeList codes;
        DWORD dwLog = wLogValue | ((DWORD)codes.IndexOf(pLevel->pDesc->m_dwCode) << 16);
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ENCHANT_MAGIC_STONE,
                                            (BYTE)GetEntry(0)->dwSlot, 0xFF, dwLog, 0, NULL,
                                            NULL, 0);
    }

    CGItem* pStone = (CGItem*)pStoneEntry->dw4;
    if (!pStone)
        return 2;
    int nRoll = rand() % 101;
    if (GetOptLevel(pStone) > nRoll)
    {
        WORD wApeID = 0;
        DWORD dwApe = 0;
        WORD wApeHigh;
        mfunc_desc* pApeDesc;
        int nApe = pTarget->FindMagParam(MAGPARAM_APE, &wApeHigh, &dwApe, &pApeDesc,
                                      &wApeID);
        if (nApe != -1)
        {
            if (dwApe <= 1)
                pTarget->RemoveMagParam(nApe);
            else
                pTarget->SetMagParam(nApe, wApeID, dwApe - 1);
            return (bResult != 1) + 1;
        }
        int nAttrCount = GetAttrCount(pTarget);
        int nTotal = nAttrCount + pTarget->GetMagParamNum();
        int nPick = rand() % nTotal;
        // BUG(GS-771): the magic assimilation always takes parameter 0, not nPick - nAttrCount.
        // BUG(GS-772): the pick counts the parameters after the bless, the test the count
        // before it: a first parameter just added sends nPick == nAttrCount to the attributes.
        if (nPick >= nAttrCount && byMagParamNum > 0)
            SetEnchantMagicToAttrAssim(pTarget, 0);
        else
            SetEnchantAttrToAttrAssim(pTarget, (BYTE)nPick);
    }
    return (bResult != 1) + 1;
}

// ---------------------------------------------------------------------------------------------
// CEnchant_EnchantAvatarItem

CEnchant_EnchantAvatarItem::CEnchant_EnchantAvatarItem(CGObjPC* pPC)
    : CEnchant(pPC)
{
}

WORD CEnchant_EnchantAvatarItem::SetItem(DWORD dwSlot, CGItem* pItem)
{
    return SetEquipOrMagicStone(this, dwSlot, pItem);
}

WORD CEnchant_EnchantAvatarItem::Execute(DWORD* pdwFlags)
{
    return ExecuteStoneEnchant(pdwFlags, LOG_ENCHANT_MAGIC_STONE_FAIL, TRUE);
}

WORD CEnchant_EnchantAvatarItem::CheckItems()
{
    WORD wResult = CEnchant::CheckItems();
    if (wResult == 1 || wResult == ENCHANT_ERR_NO_STONE)
        return 1;
    return wResult;
}

ENCHANT_DEFINE_SLOT05(CEnchant_EnchantAvatarItem)

int CEnchant_EnchantAvatarItem::GetSuccessRatio()
{
    BSAssertFail();
    return 100;
}

ENCHANT_DEFINE_SUM_SUCCESS_RATIO(CEnchant_EnchantAvatarItem)

WORD CEnchant_EnchantAvatarItem::BlessItem(DWORD* /*pdwFlags*/)
{
    CGItem* pTarget = GetTarget();
    if (!pTarget->IsAvatarItem() && !pTarget->IsEquip())
        return 2;
    BYTE byMagParamNum = pTarget->GetRecord()->MagParamNum;
    if (byMagParamNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byMagParamNum);
        BSAssertFail();
    }
    if (byMagParamNum > pTarget->GetMagParamCapacity())
        return 2;
    std::string strName;
    strName.assign(m_strText, 0, std::string::npos);
    if (!strName.size())
        return 2;
    RefMagicOptGroupByName* pGroup = GameRef_GetMagicOpt().FindMagicOptByCodeName(strName);
    if (!pGroup)
    {
        LogPrintf(0x2000001,
                  "CEnchant_EnchantAvatarItem::_BlessItem() Can't find Magic [%s] option from "
                  "Ref Table!",
                  strName.c_str());
        return 2;
    }
    int nDegree = pTarget->GetDegree();
    if (!GameRef_GetMagicOpt().IsApplicableByName(strName,
                                                  pTarget->GetRecord()->m_pRefObj))
    {
        return ENCHANT_ERR_MAGOPT_UNAVAILABLE;
    }
    RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, nDegree);
    if (!pLevel)
        return 2;

    // Only a parameter with the ID of this level counts as present.
    WORD wID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    int nIndex = pTarget->FindMagParamByCode(&wID, pLevel->pDesc->m_dwCode, pLevel->ID,
                                          &wHigh, &dwValue);
    if (nIndex == -1)
        wID = pLevel->ID;
    DWORD dwCode = pLevel->pDesc->m_dwCode;
    if (dwCode == MAGPARAM_REP && nIndex == -1)
        return ENCHANT_ERR_NO_REP;
    if (dwCode == MAGPARAM_ASTR)
    {
        WORD wAthaID = 0;
        DWORD dwAtha = 0;
        WORD wAthaHigh;
        if (pTarget->FindMagParam(MAGPARAM_ATHA, &wAthaHigh, &dwAtha, NULL, &wAthaID) ==
                -1 ||
            dwAtha <= dwValue)
        {
            return ENCHANT_ERR_ASTR_ABOVE_ATHA;
        }
    }
    DWORD dwNew;
    dwCode = pLevel->pDesc->m_dwCode;
    if (dwCode == MAGPARAM_ATHA || dwCode == MAGPARAM_LUCK || dwCode == MAGPARAM_SOLI ||
        dwCode == MAGPARAM_ASTR)
    {
        dwNew = dwValue + 1;
        if (dwNew > 6)
            return ENCHANT_ERR_MAX_VALUE;
    }
    else if (dwCode == MAGPARAM_REP)
    {
        dwNew = dwValue + 1;
        if (dwNew > 7)
            return ENCHANT_ERR_MAX_VALUE;
    }
    else
    {
        dwNew = pLevel->pDesc->Random();
    }
    if (dwNew < 1)
        dwNew = 1;
    else if (dwNew >= ENCHANT_MAX_PARAM_VALUE)
        dwNew = ENCHANT_MAX_PARAM_VALUE;

    BOOL bResult = 0;
    if (nIndex != -1)
        bResult = pTarget->SetMagParam(nIndex, wID, dwNew);
    else if (byMagParamNum < pTarget->GetMagParamCapacity())
        bResult = pTarget->AddMagParam(wID, dwNew);
    return (bResult != 1) + 1;
}

void CEnchant_EnchantAvatarItem::SetText(std::string str)
{
    m_strText.assign(str, 0, std::string::npos);
}

std::string CEnchant_EnchantAvatarItem::GetText()
{
    std::string str;
    str.assign(m_strText, 0, std::string::npos);
    return str;
}
