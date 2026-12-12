#include "SR_GameServer/Quest/QTUTORIAL2_CH_3.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GameServerExtern.h"        // Util_StrCmpNoCase
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

#include "SR_GameServer/Quest/QTutorial2Step3.inl"

// The texts of the quest (sQTutorial2Step3Text).
const sQTutorial2Step3Text CQTUTORIAL2_CH_3::s_Text =
{
    "QTUTORIAL2_CH_3",
    "QTUTORIAL2_CH_2",
    "QTUTORIAL2_CH_4",
    "ITEM_CH_NECKLACE_01_A",
    "SN_CON_QTUTORIAL2_CH_3",
    "NPC_CH_ACCESSORY",
    "NPC_CH_SOLDIER_SO1",
    "SN_NPC_CH_ACCESSORY_QS",
    "SN_NPC_CH_SOLDIER_SO1_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_3_01",
        "SN_TALK_QTUTORIAL2_CH_3_02",
        "SN_TALK_QTUTORIAL2_CH_3_03",
        "SN_TALK_QTUTORIAL2_CH_3_04",
        NULL,
        "SN_TALK_QTUTORIAL2_CH_3_06",
        "SN_TALK_QTUTORIAL2_CH_3_07",
        "SN_TALK_QTUTORIAL2_CH_3_08",
        "SN_TALK_QTUTORIAL2_CH_3_09",
    },
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_4_01",
        "SN_TALK_QTUTORIAL2_CH_4_02",
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_CH_4_08",
        NULL,
        "SN_TALK_QTUTORIAL2_CH_4_10",
    },
    0,
};

// The slots of the template (QTutorial2Step3.inl) for this quest.
template class CQTutorial2Step3<CQTUTORIAL2_CH_3>;

// vf67 of CQTUTORIAL2_CH_3 (0x87EFF0) / EU_3 (0x8857C0) / CH_4 (0x880BF0) / EU_4
// (0x886F00): one copy per quest that differs only in the armour piece call (pfnGiveArmor).
// Without a reward 1. The slot items are given only in the pay step 1 (a WORD result
// other than 1 ends the slot with 0); kind 1 gives entry 0 of the slot, kind 2 the entry of
// the equipped weapon type.
int QTutorial2::GiveReward(CBasicQuest* pQuest, IGObj* pPlayer, IGObj* pNPC,
                           PFN_GIVE_ARMOR pfnGiveArmor)
{
    sBasicQuestData* pData = TutorialQuestData(pPlayer, pQuest->m_dwID);
    DWORD dwResult = 0;
    sQuestReward* pReward = pQuest->GetReward(pPlayer);
    if (!pReward)
        return 1;
    for (int nSlot = 0; nSlot < 10; ++nSlot)
    {
        int nCount = (int)pReward->m_adw38B[nSlot];
        if (nCount <= 0 || pData->m_byPayStep != 1)
            continue;
        DWORD dwKind = pReward->m_adw3B3[nSlot];
        if (dwKind == 1)
        {
            pPlayer->AddItem_EXT(0, RewardSlotItem(pReward, nSlot, 0), nCount, &dwResult, 0, 0, 0, 0,
                                 0, 1, 0, 0);
        }
        else if (dwKind == 2)
        {
            BYTE abWeapon[4];
            int nIndex = 0;
            pPlayer->GetEquipedWeaponType((DWORD_PTR)abWeapon, (DWORD_PTR)&nIndex);
            pPlayer->AddItem_EXT(0, RewardSlotItem(pReward, nSlot, nIndex), nCount, &dwResult, 0, 0,
                                 0, 0, 0, 1, 0, 0);
        }
        else
        {
            continue;
        }
        if ((WORD)dwResult != 1)
            return 0;
    }
    if (!pfnGiveArmor(&dwResult, pPlayer))
        return 0;
    pData->m_byPayStep = 2;
    if (pReward->m_nExp > 0 || pReward->m_nSPExp > 0)
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)pReward->m_nExp, pReward->m_nExp >> 31,
                                pReward->m_nSPExp, pReward->m_nSPExp >> 31, 0);
    pData->m_byPayStep = 3;
    int nGold = pReward->m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        pReward->m_nGold = nGold;
        pPlayer->OffsetGold((__int64)nGold, 1, 1, 1);
    }
    pData->m_byPayStep = 4;
    if (pReward->m_by3DB)
        pPlayer->ExpandInventory2(pReward->m_by3DB);
    pData->m_byPayStep = 8;
    pPlayer->BackupData(128, 0);
    g_pEventGameServer->LogChar(pPlayer, 204, pQuest->m_dwID, 0, 0);
    return 1;
}

// sub_87F2C0 (slot 66 of CQTUTORIAL2_CH_3 / EU_3 / CH_4 / EU_4): the dry run of the slot items (AddItem_EXT with the test flag 1; every slot with
// a count counts one stack, a failing one ends with 0), then the free slots against the
// stacks plus the armour piece.
int QTutorial2::CanPayReward(CBasicQuest* pQuest, IGObj* pPlayer)
{
    pPlayer->GetQuestData(pQuest->m_dwID);
    DWORD dwResult = 0;
    int nStacks = 0;
    sQuestReward* pReward = pQuest->GetReward(pPlayer);
    if (!pReward)
        return 0;
    for (int nSlot = 0; nSlot < 10; ++nSlot)
    {
        int nCount = (int)pReward->m_adw38B[nSlot];
        if (nCount <= 0)
            continue;
        DWORD dwKind = pReward->m_adw3B3[nSlot];
        if (dwKind == 1)
        {
            pPlayer->AddItem_EXT(0, RewardSlotItem(pReward, nSlot, 0), nCount, &dwResult, 0, 0, 1, 0,
                                 0, 1, 0, 0);
        }
        else if (dwKind == 2)
        {
            BYTE abWeapon[4];
            int nIndex = 0;
            pPlayer->GetEquipedWeaponType((DWORD_PTR)abWeapon, (DWORD_PTR)&nIndex);
            pPlayer->AddItem_EXT(0, RewardSlotItem(pReward, nSlot, nIndex), nCount, &dwResult, 0, 0,
                                 1, 0, 0, 1, 0, 0);
        }
        else
        {
            ++nStacks;
            continue;
        }
        if ((WORD)dwResult != 1)
            return 0;
        ++nStacks;
    }
    return pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) >= nStacks + 1;
}

// sub_87F200
BOOL CQTUTORIAL2_CH_3::GiveHelmet(DWORD* pdwResult, IGObj* pPlayer)
{
    BYTE byArmor = pPlayer->GetCurArmorType(0);
    const char* pszHelmet = NULL;
    if (pPlayer->GetGender())
    {
        if (pPlayer->GetGender() == 1)
        {
            if (byArmor == 1)
                pszHelmet = "ITEM_CH_M_CLOTHES_01_HA_A";
            else if (byArmor == 2)
                pszHelmet = "ITEM_CH_M_LIGHT_01_HA_A";
            else
                pszHelmet = "ITEM_CH_M_HEAVY_01_HA_A";
        }
    }
    else if (byArmor == 1)
    {
        pszHelmet = "ITEM_CH_W_CLOTHES_02_HA_A";
    }
    else if (byArmor == 2)
    {
        pszHelmet = "ITEM_CH_W_LIGHT_01_HA_A";
    }
    else
    {
        pszHelmet = "ITEM_CH_W_HEAVY_01_HA_A";
    }
    if (pszHelmet)
        pPlayer->AddItem_EXT(0, pszHelmet, 1, pdwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    return (WORD)*pdwResult == 1;
}

// sub_87ECC0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_3, g_QTUTORIAL2_CH_3, "QTUTORIAL2_CH_3")

// sub_87F5D0 (C125; slot 70 of CQTUTORIAL2_CH_2 / CH_3 / EU_2 / EU_3): CBasicQuest::UpdateSpots
// with other in-progress marks: at the first NPC the progress mark (2), at the second one the
// reward mark (3) with a reward, else 2; no marks at the other NPCs. eax: the last call's (a
// running quest without NPC: GetQuestStatus's, here the status; the status 4 path without NPC
// or at the first NPC: that NPC).
INT_PTR CBasicQuest::UpdateTutorialSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4)
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        IGObj* pFirst = m_apNPC[0];
        if (pFirst && pFirst == pNPC)
        {
            DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
            return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, dwKind, 1);
        }
        if (!pNPC || pFirst == pNPC)
            return (INT_PTR)pFirst;
        if (!HasReward(pPlayer))
            return 0;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 1)
    {
        byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 7)
            byStatus = pPlayer->GetQuestStatus(m_dwID);
    }
    if (byStatus == 1 || byStatus == 7 || byStatus == 8)
    {
        if (!pNPC)
            return byStatus;
        BOOL bReward = HasReward(pPlayer);
        if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
            return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
        int nResult = g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[1]);
        if (nResult)
            return nResult;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, bReward ? 3 : 2, 1);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
    {
        pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pPlayer->SaveQuestNow(m_dwID);
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (CanStart(pPlayer, pNPC, 1) && nGrade != 4 && m_apNPC[0])
        {
            IGObj* pFirst = m_apNPC[0];
            DWORD dwKind = (int)pPlayer->GetLevel() >= (int)m_pCondition->m_dwPartyLevel ? 1 : 4;
            return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, dwKind, 1);
        }
    }
    return pPlayer->UnregisterSpotByQuest(m_dwID);
}
