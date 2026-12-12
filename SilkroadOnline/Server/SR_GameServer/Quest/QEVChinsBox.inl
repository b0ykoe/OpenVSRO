#pragma once

// QEVChinsBox.inl (C134): the bodies of CQEVChinsBoxT<TBox> (QEVChinsBox.h), included by the
// .cpp of each box (QEV_CHINS_COURAGE_BOX.cpp, QEV_CHINS_TRIAL_BOX.cpp; C136:
// QEV_CHINS_HERO_BOX.cpp for CQEV_CHINS_CHALLENGE_BOX).

#include <stdlib.h>
#include <list>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/BasicQuest.h"        // sQuestParam
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEVChinsBox.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem

// vf21 (COURAGE 0x913680, TRIAL 0x913CC0, CHALLENGE 0x9145C0): the binary stores the values one by one (the ratios
// and pay items interleaved); the same values here.
template <class TBox>
int CQEVChinsBoxT<TBox>::SetupConfig()
{
    const sChinsBoxConfig& cfg = TBox::s_Config;
    m_nPayItemCount = 9;
    m_nRatioCount = 9;
    for (int i = 0; i < 9; ++i)
    {
        m_afRatio[i] = cfg.afRatio[i];
        m_apszPayItem[i] = "ITEM_ETC_HP_SPOTION_01";
    }
    m_dwID = cfg.dwID;
    m_dwTalkMenuItem = (DWORD_PTR)cfg.pszTalkMenuItem;
    m_byGlobalEvent = 1;
    m_apszNPCCodeName[0] = cfg.pszNPC;
    m_apszDropItem[0] = cfg.pszKey;
    m_afDropRatio[0] = cfg.fKeyDropRatio;
    m_adw878[0] = (DWORD_PTR)"SN_TALK_QEV_CH_EVENT_KISAENG_070214_B";
    m_adw878[1] = (DWORD_PTR)"SN_TALK_COMMON_EXIT";
    m_dwTalkMenuTitle = (DWORD_PTR)cfg.pszTitle;
    m_psz854 = "SN_TALK_QET_TQ_TREASUREBOX_04";
    m_psz858 = "SN_TALK_QET_TQ_TREASUREBOX_05";
    return 1;
}

// vf25 (COURAGE 0x9139A0, TRIAL 0x9141E0, CHALLENGE 0x914B70; checked in the asm, the two differ only in the
// constants). The draw of 0 .. 100 against the summed ratios of the m_nRatioCount rewards (the
// first sum not below the draw; index 0 when none is): 0 HurtPlayer, 1 SpawnGuards, 2 the gold
// (OffsetGold reason 1, then BackupData(128, 0)), 3 the potions, 4 one recipe, 5 .. 8 the
// equipment. A reward that does not give 1 ends with its result; else one key is deleted (a
// failed deletion asserts and is logged: 0). 1.
template <class TBox>
int CQEVChinsBoxT<TBox>::GiveEventItems(IGObj* pObj)
{
    const sChinsBoxReward& reward = TBox::s_Reward;
    // One DWORD takes every call's result.
    DWORD dwResult = 0;
    // BUG(GS-3892): the key is checked only when FindEmptySlotNum gives more than 1; at 0 (no
    // free slot) or 1 the box opens without a key (the reward is given, the key deletion then
    // fails: logged, 0). Slot 30 tests the key before it calls this slot.
    if (pObj->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) > 1 &&
        !QuestScript::InquireItem(pObj, m_apszDropItem[0], 2, (DWORD)-1))
        return 0;
    int nIndex = 0;
    float fDraw = (float)(rand() / 32767.0);
    float fRoll = (float)(fDraw * 100.0 + 0.0);
    float fSum = 0.0f;
    for (int i = 0; i < m_nRatioCount; ++i)
    {
        fSum = (float)(fSum + m_afRatio[i]);
        if (fSum >= fRoll)
        {
            nIndex = i;
            break;
        }
    }
    int nResult = 0;
    switch (nIndex)
    {
    case 0:
        nResult = HurtPlayer(pObj, reward.fHurtPercent);
        break;
    case 1:
        nResult = TBox::SpawnRewardGuards(pObj);
        break;
    case 2:
        pObj->OffsetGold(reward.dwGold, 1, 1, 1);
        pObj->BackupData(128, 0);
        nResult = 1;
        break;
    case 3:
        nResult = GiveItemCount(pObj, reward.pszPotion, reward.nPotionCount);
        break;
    case 4:
        nResult = GiveItemCount(pObj, reward.pszRecipe, 1);
        break;
    case 5:
    case 6:
    case 7:
    case 8:
    {
        const sChinsBoxEquip& equip = reward.aEquip[nIndex - 5];
        nResult = GiveEquipment(pObj, equip.bRepairable, equip.nArg8, equip.byKind);
        break;
    }
    default:
        return nResult;
    }
    if (nResult != 1)
        return nResult;
    // The slot is the low byte of a stack DWORD that held the event pointer (the binary keeps
    // this there); DelItem_EXT gets the whole DWORD.
    BYTE bySlot = (BYTE)QuestScript::InquireItem(pObj, m_apszDropItem[0], 0, 0);
    DWORD dwSlot = ((DWORD_PTR)this & ~0xFFu) | bySlot;
    pObj->DelItem_EXT(0, dwSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x1000000, " don`t have EventItem! CharName[%s] QuestID[%d] code[%d]",
                                pObj->GetCharName(), m_dwID, (WORD)dwResult);
        return 0;
    }
    return nResult;
}

// sub_9137A0 (COURAGE) / sub_913EF0 (TRIAL) / sub_9147F0 (CHALLENGE), identical (checked in the asm; player in esi,
// the flag, AddItem_EXT's eighth argument and the kind pushed). The option list is built only
// after the slot test; GetRandomRowNameByKind's empty name ends without an assert.
template <class TBox>
int CQEVChinsBoxT<TBox>::GiveEquipment(IGObj* pPlayer, BOOL bRepairable, int nArg8, BYTE byKind)
{
    DWORD dwResult = 0;
    if (!pPlayer->IsPC() || !pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        return 0;
    sQuestParam param;
    std::list<sQuestParam> listOpt;
    if (!bRepairable)
    {
        param.m_strName.assign(std::string("MATTR_NOT_REPARABLE"), 0, std::string::npos);
        param.m_dwValue = 1;
        listOpt.push_back(param);
    }
    std::string strItem = g_pEventGameServer->GetRandomRowNameByKind(9, byKind);
    if (strItem.size() == 0)
        return 0;
    pPlayer->AddItem_EXT(0, strItem.c_str(), 1, &dwResult, 0, 0, 0, nArg8,
                         (INT_PTR)&listOpt, 1, 0, 0);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    return 1;
}
