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

inline WORD GetTypeID(CGItem* pItem)
{
    WORD wTypeID;
    return *((CGObj*)pItem)->GetTID(&wTypeID);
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

}  // namespace

// ---------------------------------------------------------------------------------------------
// CEnchant

CEnchant::CEnchant(CGObjPC* pPC)
{
    for (int i = 4; i >= 0; --i)
    {
        m_aEntry[i].dwSlot = 0xFF;
        m_aEntry[i].dw4 = 0;
        m_aEntry[i].dw8 = 0;
    }
    m_pPC = pPC;
}

PC_MAKESTUFF_ENTRY* CEnchant::GetEntries()
{
    return &m_pPC->m_MakeStuff.aEntry[0];
}

PC_MAKESTUFF_ENTRY* CEnchant::GetEntry(int nIndex)
{
    return &m_pPC->m_MakeStuff.aEntry[nIndex];
}

CGItem* CEnchant::GetTarget()
{
    return (CGItem*)GetEntry(0)->dw4;
}

CGItem* CEnchant::GetStone()
{
    return (CGItem*)GetEntry(1)->dw4;
}

WORD CEnchant::InsertItem(DWORD dwSlot, CGItem* pItem)
{
    if (!pItem)
        return 2;
    if (pItem->GetRentType() && pItem->GetRentState() != 1)
        return ENCHANT_ERR_WRONG_ITEM;
    return SetItem(dwSlot, pItem);
}

void CEnchant::ConsumeItems(BOOL bWithTarget)
{
    int nResult = 0;
    for (int i = 0; i < 5; ++i)
    {
        PC_MAKESTUFF_ENTRY* pEntry = GetEntry(i);
        CGItem* pItem = (CGItem*)pEntry->dw4;
        if (!pItem || (i == 0 && !bWithTarget))
            continue;
        if (InstanceItem_IsTypeID(GetTypeID(pItem), 2, 3, 1))
            m_pPC->DelItem_EXT(6, (BYTE)pEntry->dwSlot, pEntry->dw8, (DWORD_PTR)&nResult, 4, 0);
        else
            m_pPC->DelItem_EXT(0, (BYTE)pEntry->dwSlot, pEntry->dw8, (DWORD_PTR)&nResult, 4, 0);
    }
}

BYTE CEnchant::GetOptLevel(CGItem* pItem)
{
    if (!pItem)
        return 0;
    return pItem->GetRecord()->OptLevel;
}

WORD CEnchant::CheckItems()
{
    if (!GetTarget())
        return ENCHANT_ERR_NO_TARGET;
    if (!GetStone())
        return ENCHANT_ERR_NO_STONE;
    return GetTarget()->IsEquip() ? 1 : ENCHANT_ERR_NOT_EQUIP;
}

BYTE CEnchant::GetAttrCount(CGItem* pItem)
{
    if (!pItem)
        return 0;
    if (!pItem->IsEquip())
        return 0;
    if (pItem->IsWeapon())
        return 7;
    if (pItem->IsArmor() || pItem->IsShield())
        return 6;
    if (pItem->IsAccessory())
        return 2;
    BSAssertFail();
    return 0;
}

WORD CEnchant::SetEnchantAttrToAttrAssim(CGItem* pItem, BYTE byAttr)
{
    if (!pItem)
    {
        LogPrintf(0x2000001, "CEnchant::SetEnchantAttrToAttrAssim() pItem is NULL [bOptSlot : %d]!",
                  byAttr);
        return 2;
    }
    int nValue = RollAttrVariance(pItem);
    if (nValue < 0)
    {
        LogPrintf(0x2000001,
                  "CEnchant::SetEnchantAttrToAttrAssim() bOptSlot[%d] and iValue[%d] is minus!",
                  byAttr, nValue);
        return 2;
    }
    int nBefore = GetAttrValue(byAttr);
    static_cast<CGItemEquip*>(pItem)->SetVariance(byAttr, nValue);
    int nAfter = GetAttrValue(byAttr);
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ENCHANT_ATTR_ASSIM,
                                        (BYTE)GetEntry(0)->dwSlot, byAttr, nBefore,
                                        (__int64)(DWORD)nAfter, NULL, NULL, 0);
    return 1;
}

WORD CEnchant::SetEnchantMagicToAttrAssim(CGItem* pItem, BYTE byOptSlot)
{
    if (!pItem)
    {
        LogPrintf(0x2000001,
                  "CEnchant::SetEnchantMagicToAttrAssim() pItem is NULL [bOptSlot : %d]!",
                  byOptSlot);
        return 2;
    }
    BYTE byMagOptCount = pItem->GetRecord()->MagParamNum;
    if (byMagOptCount > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byMagOptCount);
        BSAssertFail();
    }
    // BUG(GS-774): an item whose parameters fill its capacity is refused, although the update
    // only replaces an existing parameter.
    if (byMagOptCount >= pItem->GetMagParamCapacity())
    {
        LogPrintf(0x2000001,
                  "CEnchant::SetEnchantMagicToAttrAssim() MagOptCount is Max! [bOptSlot : %d] "
                  "[bMagOptCount : %d]!",
                  byOptSlot, byMagOptCount);
        return 2;
    }
    if (byOptSlot + 1 > byMagOptCount)
    {
        LogPrintf(0x2000001,
                  "CEnchant::SetEnchantMagicToAttrAssim() bOptSlot is Max! [bOptSlot : %d] "
                  "[bMagOptCount : %d]!",
                  byOptSlot, byMagOptCount);
        return 2;
    }
    WORD wID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    mfunc_desc* pDesc = pItem->GetMagParamAt(byOptSlot, &wID, &wHigh, &dwValue);
    if (!pDesc)
    {
        LogPrintf(0x2000001,
                  "CEnchant::SetEnchantMagicToAttrAssim() bOptSlot is not MagOpt! [bOptSlot : %d]!",
                  byOptSlot);
        return 2;
    }
    DWORD dwCode = pDesc->m_dwCode;
    if (dwCode == MAGPARAM_ATHA || dwCode == MAGPARAM_LUCK || dwCode == MAGPARAM_SOLI ||
        dwCode == MAGPARAM_ASTR || dwCode == MAGPARAM_DURA || dwCode == MAGPARAM_REP)
    {
        return 1;
    }
    DWORD dwNew = pDesc->Random();
    if (dwNew < 1)
        dwNew = 1;
    else if (dwNew >= ENCHANT_MAX_PARAM_VALUE)
        dwNew = ENCHANT_MAX_PARAM_VALUE;
    BOOL bResult = pItem->SetMagParam(byOptSlot, wID, dwNew);
    if (bResult == 1)
    {
        WORD wLogValue = MAKEWORD((BYTE)dwNew, (BYTE)dwValue);
        MagParamCodeList codes;
        DWORD dwLog = wLogValue | ((DWORD)codes.IndexOf(pDesc->m_dwCode) << 16);
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ENCHANT_MAGIC_ASSIM,
                                            (BYTE)GetEntry(0)->dwSlot, 0xFF, dwLog, 0, NULL,
                                            NULL, 0);
        return (bResult != 1) + 1;
    }
    LogPrintf(0x2000001,
              "CEnchant::SetEnchantMagicToAttrAssim() Why fail Update MagicOptValue! "
              "[bOptSlot : %d]!",
              byOptSlot);
    return (bResult != 1) + 1;
}

int CEnchant::GetAttrValue(BYTE byAttr)
{
    CGItemEquip* pItem = static_cast<CGItemEquip*>(GetTarget());
    if (!pItem)
        return 0;
    if (pItem->IsArmor())
    {
        switch (byAttr)
        {
        case 0: return pItem->m_nMaxDurability;
        case 1: return (int)(pItem->m_fPDStr * 100.0);
        case 2: return (int)(pItem->m_fMDInt * 100.0);
        case 3: return (int)pItem->m_fPD;
        case 4: return (int)pItem->m_fMD;
        case 5: return (int)pItem->m_fER;
        }
        BSAssertFail();
        return 0;
    }
    if (pItem->IsWeapon())
    {
        switch (byAttr)
        {
        case 0:
            return pItem->m_nMaxDurability;
        case 1:
            return (WORD)(int)(100.0 * pItem->m_fPAStrMin) |
                   ((WORD)(int)(pItem->m_fPAStrMax * 100.0) << 16);
        case 2:
            return (WORD)(int)(100.0 * pItem->m_fMAIntMin) |
                   ((WORD)(int)(pItem->m_fMAIntMax * 100.0) << 16);
        case 3:
            return (int)pItem->m_fHR;
        case 4:
            return (WORD)(int)pItem->m_fPAttackMin | ((WORD)(int)pItem->m_fPAttackMax << 16);
        case 5:
            return (WORD)(int)pItem->m_fMAttackMin | ((WORD)(int)pItem->m_fMAttackMax << 16);
        case 6:
            return (int)pItem->m_fCHR;
        }
        BSAssertFail();
        return 0;
    }
    if (!pItem->IsShield())
    {
        if (!pItem->IsAccessory())
            return 0;
        if (byAttr == 0)
            return (int)pItem->m_fPAR;
        if (byAttr == 1)
            return (int)pItem->m_fMAR;
        BSAssertFail();
        return 0;
    }
    switch (byAttr)
    {
    case 0: return pItem->m_nMaxDurability;
    // BUG(GS-773): the shield's PDStr / MDInt are cut to integers before the scaling by 100.
    case 1: return 100 * (int)pItem->m_fPDStr;
    case 2: return 100 * (int)pItem->m_fMDInt;
    case 3: return (int)pItem->m_fBR;
    case 4: return (int)pItem->m_fPD;
    case 5: return (int)pItem->m_fMD;
    }
    BSAssertFail();
    return 0;
}

WORD CEnchant::ExecuteStoneEnchant(DWORD* pdwFlags, BYTE byFailOp, BOOL bAvatar)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult != 1)
        return wResult;
    int nRatio = SumSuccessRatio();
    if (nRatio < 5)
        nRatio = 5;
    else if (nRatio >= 100)
        nRatio = 100;
    if (rand() % 100 <= nRatio)
    {
        wResult = BlessItem(pdwFlags);
        if (wResult != 1)
            return wResult;
        CGItem* pTarget = GetTarget();
        static_cast<CGItemEquip*>(pTarget)->UpdateStats(0);
        std::string strQuery;
        pTarget->GetRecord()->BuildUpdate(strQuery, -1);                // sub_9742D0
        if (strQuery.size())
            AQ_BrutalQuery::Post(strQuery);
        *pdwFlags = 1;
        return 1;
    }
    if (bAvatar)
    {
        // The roll cannot fail for an avatar item (slot 6 is 100); the text is a format string.
        LogPrintf(0x2000001,
                  "Avatar Item is 100% rate success. Because _SumSuccessRatio() funcion was "
                  "return 100L");
        BSAssertFail();
    }
    CGItem* pStone = GetStone();
    if (!pStone)
        return 2;
    DWORD dwRefObjID = pStone->GetRefObjID();
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, byFailOp, (BYTE)GetEntry(0)->dwSlot, 0xFF,
                                        dwRefObjID, 0, NULL, NULL, 0);
    ConsumeItems(FALSE);
    return ENCHANT_ERR_FAILED;
}
