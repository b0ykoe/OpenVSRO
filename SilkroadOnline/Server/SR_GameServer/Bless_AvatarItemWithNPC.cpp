#include "SR_GameServer/Bless_AvatarItemWithNPC.h"

#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/Enchant_EnchantAvatarItem.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Transaction.h"

namespace
{

enum
{
    MAGPARAM_ATHA   = 0x61746861,   // 'atha'
    MAGPARAM_LUCK   = 0x6C75636B,   // 'luck'
    MAGPARAM_SOLI   = 0x736F6C69,   // 'soli'
    MAGPARAM_ASTR   = 0x61737472,   // 'astr'
    MAGPARAM_REP    = 0x726570,     // 'rep'
};

const BYTE LOG_ITEM_BLESS_AVATAR = 0x94;

const DWORD BLESS_MAX_PARAM_VALUE = 1700;

inline RefMagicOptTables& GameRef_GetMagicOpt()
{
    return GetSingleton_CGameReferenceData()->m_MagicOpt;
}

// sub_508170 (list in eax): the twelve parameter codes the 0x94 log writes by their index.
void FillAvatarParamCodes(DWORD* pdwCode)
{
    pdwCode[0] = 0x73747261;
    pdwCode[1] = 0x696E7461;
    pdwCode[2] = 0x00687261;
    pdwCode[3] = 0x00657261;
    pdwCode[4] = 0x00687061;
    pdwCode[5] = 0x006D7061;
    pdwCode[6] = 0x64727561;
    pdwCode[7] = 0x64617261;
    pdwCode[8] = 0x6D646961;
    pdwCode[9] = 0x68707267;
    pdwCode[10] = 0x6D707267;
    pdwCode[11] = 0x6C756361;
}

}  // namespace

CBless_AvatarItemWithNPC::CBless_AvatarItemWithNPC(CGObjPC* pPC)
{
    m_pPC = pPC;
    m_dwSlot = 0;
    m_pItem = NULL;
}

WORD CBless_AvatarItemWithNPC::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    int nRatio = GetSuccessRatio();
    if (nRatio < 5)
        nRatio = 5;
    else if (nRatio >= 100)
        nRatio = 100;
    if (rand() % 100 > nRatio)
    {
        // Unreachable (slot 8 is 100); the text is passed as the format.
        LogPrintf(0x2000001,
                  "Avatar Item is 100% rate success. Because _GetTotalSuccessRatio() funcion was "
                  "return 100L");
        BSAssertFail();
        return BLESS_AVATAR_ERR_ROLL;
    }
    WORD wResult = BlessItem(pdwFlags);
    if (wResult != 1)
        return wResult;
    CGItem* pItem = m_pItem;
    if (!pItem)
        return BLESS_AVATAR_ERR_ROLL;
    static_cast<CGItemEquip*>(pItem)->UpdateStats(0);
    std::string strQuery;
    pItem->GetRecord()->BuildUpdate(strQuery, -1);                      // sub_9742D0
    if (strQuery.size())
        AQ_BrutalQuery::Post(strQuery);
    *pdwFlags = 1;
    return 1;
}

WORD CBless_AvatarItemWithNPC::Init(DWORD_PTR dwSlot, CGItem* pItem, std::string strText)
{
    if (!pItem)
        return BLESS_AVATAR_ERR_FAILED;
    if (pItem->GetRentType() && pItem->GetRentState() != 1)
        return BLESS_AVATAR_ERR_NO_ITEM;
    SetSlot((DWORD)dwSlot);
    SetItem(pItem);
    SetText(strText);
    return 1;
}

void CBless_AvatarItemWithNPC::SetText(std::string strText)
{
    m_strText.assign(strText, 0, std::string::npos);
}

std::string CBless_AvatarItemWithNPC::GetText()
{
    if (!m_strText.size())
        BSAssertFail();
    std::string str;
    str.assign(m_strText, 0, std::string::npos);
    return str;
}

void CBless_AvatarItemWithNPC::SetSlot(DWORD dwSlot)
{
    m_dwSlot = dwSlot;
}

DWORD CBless_AvatarItemWithNPC::GetSlot()
{
    return m_dwSlot;
}

void CBless_AvatarItemWithNPC::SetItem(CGItem* pItem)
{
    if (!pItem)
        BSAssertFail();
    m_pItem = pItem;
}

CGItem* CBless_AvatarItemWithNPC::GetItem()
{
    return m_pItem;
}

int CBless_AvatarItemWithNPC::GetSuccessRatio()
{
    return 100;
}

WORD CBless_AvatarItemWithNPC::BlessItem(DWORD* /*pdwFlags*/)
{
    CGItem* pItem = m_pItem;
    if (!pItem)
        return BLESS_AVATAR_ERR_NO_ITEM;
    BYTE byMagParamNum = pItem->GetRecord()->MagParamNum;
    if (byMagParamNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byMagParamNum);
        BSAssertFail();
    }
    if (byMagParamNum > pItem->GetMagParamCapacity())
        return BLESS_AVATAR_ERR_MAX;
    std::string strName;
    strName.assign(m_strText, 0, std::string::npos);
    if (!strName.size())
        return BLESS_AVATAR_ERR_NO_OPTION;
    RefMagicOptGroupByName* pGroup = GameRef_GetMagicOpt().FindMagicOptByCodeName(strName);
    if (!pGroup)
    {
        LogPrintf(0x2000001,
                  "CBless_AvatarItemWithNPC::_BlessItem() Can't find Magic [%s] option from Ref "
                  "Table!",
                  strName.c_str());
        return BLESS_AVATAR_ERR_NO_OPTION;
    }
    int nDegree = pItem->GetDegree();
    if (!GameRef_GetMagicOpt().IsApplicableByName(strName,
                                                  pItem->GetRecord()->m_pRefObj))
    {
        return BLESS_AVATAR_ERR_NO_OPTION;
    }
    RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, nDegree);
    if (!pLevel)
        return BLESS_AVATAR_ERR_NO_LEVEL;

    // Unlike the avatar enchantment there is no 'rep' / 'astr' test here.
    WORD wFoundID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    int nIndex = pItem->FindMagParamByCode(&wFoundID, pLevel->pDesc->m_dwCode, pLevel->ID,
                                          &wHigh, &dwValue);
    WORD wID = nIndex == -1 ? pLevel->ID : wFoundID;
    DWORD dwCode = pLevel->pDesc->m_dwCode;
    DWORD dwNew;
    if (dwCode == MAGPARAM_ATHA || dwCode == MAGPARAM_LUCK || dwCode == MAGPARAM_SOLI ||
        dwCode == MAGPARAM_ASTR)
    {
        dwNew = dwValue + 1;
        if (dwNew > 6)
            return BLESS_AVATAR_ERR_MAX;
    }
    else if (dwCode == MAGPARAM_REP)
    {
        dwNew = dwValue + 1;
        if (dwNew > 7)
            return BLESS_AVATAR_ERR_MAX;
    }
    else
    {
        dwNew = pLevel->pDesc->Random();
    }
    if (dwNew < 1)
        dwNew = 1;
    else if (dwNew >= BLESS_MAX_PARAM_VALUE)
        dwNew = BLESS_MAX_PARAM_VALUE;

    BOOL bResult = 0;
    if (nIndex != -1)
        bResult = pItem->SetMagParam(nIndex, wID, dwNew);
    else if (byMagParamNum < pItem->GetMagParamCapacity())
        bResult = pItem->AddMagParam(wID, dwNew);
    else
        return (bResult != 1) + 1;
    if (bResult == 1)
    {
        WORD wLogValue = MAKEWORD((BYTE)dwNew, (BYTE)dwValue);
        DWORD adwCode[12];
        FillAvatarParamCodes(adwCode);
        BYTE byIndex = 0;
        while (adwCode[byIndex] != pLevel->pDesc->m_dwCode)
        {
            if (++byIndex >= 12)
            {
                BSAssertFail();
                byIndex = 0;
                break;
            }
        }
        DWORD dwLog = wLogValue | ((DWORD)byIndex << 16);
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_BLESS_AVATAR, (BYTE)m_dwSlot,
                                            0xFF, dwLog, 0, NULL, NULL, 0);
    }
    return (bResult != 1) + 1;
}
