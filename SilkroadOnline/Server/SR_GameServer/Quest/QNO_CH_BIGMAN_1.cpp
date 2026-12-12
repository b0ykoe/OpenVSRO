#include "SR_GameServer/Quest/QNO_CH_BIGMAN_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, InquireItem, DeleteItem

// QNO_CH_BIGMAN_1.cpp: the quest objects of this .obj and CQNO_CH_BIGMAN_1's slots (C130).

// sub_8933F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_BIGMAN_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_BIGMAN_1, g_QNO_CH_BIGMAN_1, "QNO_CH_BIGMAN_1")

namespace
{
const char* const s_pszBigmanFerry = "ITEM_QNO_WC_FERRY4_1_01";
const char* const s_pszBigmanPrize = "ITEM_QNO_CH_BIGMAN_1_01";
const char* const s_pszBigmanLottery = "QNO_CH_LOTTERY_2";

// The success tail of the pages 1 and 3 (inlined twice in vf22): "_33", the quest closed when
// SaveClearQuestNow succeeds (the achievement counted, saved, slot 62), then QNO_CH_LOTTERY_2's
// quest data gets the reward key 1 (a missing one asserts and the store goes to address 3),
// its contents string, the status 8 and the save.
void CompleteLotteryStep(CQNO_CH_BIGMAN_1* pQuest, IGObj* pPlayer)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CH_BIGMAN_1_33", 1, 0);
    if (pPlayer->SaveClearQuestNow(pQuest->m_dwID))
    {
        pPlayer->AddQuestAchievementCount(pQuest->m_dwID);
        pPlayer->SaveQuestNow(pQuest->m_dwID);
        pQuest->CloseQuest(pPlayer);
    }
    DWORD dwLottery = g_pEventGameServer->GetQuestIDByCodeName(s_pszBigmanLottery);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, dwLottery);
    if (!pData)
    {
        BSAssertFail();    // without the lottery quest data its update is skipped
        return;
    }
    pData->m_byRewardKey = 1;
    pPlayer->UpdateQuestContentsString(dwLottery, 1, (DWORD_PTR)"SN_CON_QNO_CH_LOTTERY_2", 0, 0,
                                       0, 0, 1, 0);
    pPlayer->UpdateQuestStatus(dwLottery, 8, 1, 1);
    pPlayer->SaveQuestNow(dwLottery);
}
}  // namespace

// vf55 (0x893460). The stores in the binary's order.
int CQNO_CH_BIGMAN_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecRunningQuest.push_back(std::string(s_pszBigmanLottery));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 35;
    m_pCondition->m_nMinLevel = 25;
    m_pCondition->m_dwFlags |= 4;
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_POTION_5_04"));
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_POTION_5_05"));
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_POTION_5_06"));
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_EUROPE_3_04"));
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_EUROPE_3_05"));
    m_pCondition->m_vecAnyItem.push_back(std::string("ITEM_QNO_CH_EUROPE_3_06"));
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_BIGMAN";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_BIGMAN_QS";
    return LoadReward(m_dwID, 0) != 0;
}

// vf103 (0x8937A0). Each lottery item the player holds (InquireSameItem 2, 0) adds its answer
// text and value. eax: the last InquireSameItem's result, or with bContinue the count before
// "_15" was added.
int CQNO_CH_BIGMAN_1::BuildBetAnswers(IGObj* pPlayer, BYTE bContinue)
{
    static const struct
    {
        const char* pszItem;
        const char* pszAnswer;
        int         nValue;
    } s_aBet[6] = {
        { "ITEM_QNO_CH_EUROPE_3_04", "SN_TALK_QNO_CH_BIGMAN_1_02", 10 },
        { "ITEM_QNO_CH_EUROPE_3_05", "SN_TALK_QNO_CH_BIGMAN_1_03", 20 },
        { "ITEM_QNO_CH_EUROPE_3_06", "SN_TALK_QNO_CH_BIGMAN_1_04", 40 },
        { "ITEM_QNO_CH_POTION_5_04", "SN_TALK_QNO_CH_BIGMAN_1_05", 30 },
        { "ITEM_QNO_CH_POTION_5_05", "SN_TALK_QNO_CH_BIGMAN_1_06", 50 },
        { "ITEM_QNO_CH_POTION_5_06", "SN_TALK_QNO_CH_BIGMAN_1_07", 60 },
    };
    m_nBetAnswerCount = 0;
    if (!bContinue)
    {
        m_nBetSum = 0;
        m_nBetTarget = 10 * (rand() % 6 + 15);
    }
    int nResult = 0;
    for (int i = 0; i < 6; ++i)
    {
        nResult = QuestScript::InquireItem(pPlayer, s_aBet[i].pszItem, 2, 0);
        if (nResult)
        {
            m_apszBetAnswer[m_nBetAnswerCount] = s_aBet[i].pszAnswer;
            m_anBetValue[m_nBetAnswerCount++] = s_aBet[i].nValue;
        }
    }
    if (bContinue)
    {
        nResult = m_nBetAnswerCount;
        m_apszBetAnswer[nResult] = "SN_TALK_QNO_CH_BIGMAN_1_15";
        ++m_nBetAnswerCount;
    }
    return nResult;
}

// vf104 (0x8939A0): the slot of a stack of the item of the value (InquireSameItem 0, -1) loses
// one piece.
BOOL CQNO_CH_BIGMAN_1::TakeBetItem(IGObj* pPlayer, int nValue)
{
    const char* pszItem;
    switch (nValue)
    {
    case 10: pszItem = "ITEM_QNO_CH_EUROPE_3_04"; break;
    case 20: pszItem = "ITEM_QNO_CH_EUROPE_3_05"; break;
    case 30: pszItem = "ITEM_QNO_CH_POTION_5_04"; break;
    case 40: pszItem = "ITEM_QNO_CH_EUROPE_3_06"; break;
    case 50: pszItem = "ITEM_QNO_CH_POTION_5_05"; break;
    case 60: pszItem = "ITEM_QNO_CH_POTION_5_06"; break;
    default:
        BSAssertFail();
        return TRUE;
    }
    int nSlot = QuestScript::InquireItem(pPlayer, pszItem, 0, (DWORD)-1);
    return QuestScript::DeleteItem(pPlayer, nSlot, 1, 0) == 1;
}

// vf105 (0x893B20): per item the total (InquireSameItem 2, -1), then while it is above 0 the
// count of a stack (1) and its slot (0) deleted; no stack left ends the item.
BOOL CQNO_CH_BIGMAN_1::TakeAllBetItems(IGObj* pPlayer)
{
    const char* apszItem[6] = {
        "ITEM_QNO_CH_EUROPE_3_04", "ITEM_QNO_CH_EUROPE_3_05", "ITEM_QNO_CH_EUROPE_3_06",
        "ITEM_QNO_CH_POTION_5_04", "ITEM_QNO_CH_POTION_5_05", "ITEM_QNO_CH_POTION_5_06",
    };
    for (int i = 0; i < 6; ++i)
    {
        const char* pszItem = apszItem[i];
        for (int nTotal = QuestScript::InquireItem(pPlayer, pszItem, 2, (DWORD)-1); nTotal > 0; )
        {
            int nCount = QuestScript::InquireItem(pPlayer, pszItem, 1, (DWORD)-1);
            if (!nCount)
                break;
            int nSlot = QuestScript::InquireItem(pPlayer, pszItem, 0, (DWORD)-1);
            if (QuestScript::DeleteItem(pPlayer, nSlot, nCount, 0) != 1)
                return FALSE;
            nTotal -= nCount;
        }
    }
    return TRUE;
}

// vf22 (0x893C20; pNPC, event, the answer kind, player; from the asm). One NPC (handler 0).
// Kind 0 (status 4, or 2 after an assert): a new round (slot 103 with 0), page 10 with the bet
// answers. Kind 1: the menu closed and the spots. Kind 2 with status 4, by the page:
//   10: the answer's value bet (slot 104); page 20 and the answers again ("_08"), or page 2
//       "_32" when the item could not be taken.
//   20: the last answer ("_15", stop): the sum on the target gives page 1 ("_25", with the
//       ferry item) or page 3 ("_28", buy for 50000 gold), else page 2 "_16". Another answer
//       bets its value: below the target page 20 with the item's text ("_36" .. "_41"), on it
//       page 20 "_17", above it (or the item not taken) page 2 "_32".
//   1: the answer 5 mutates the ferry item into the prize (a failure is logged; the menu closed,
//      the spots), "_42" after the success tail and slot 105; else "_34", closed, the spots.
//   3: the answer 5 buys the prize ("_30" without the gold, "_35" when the item is not given),
//      "_42" after the success tail and slot 105 (a failure asserts); else as page 1.
//   2: "_34", closed, the spots. 11: closed, the spots.
// The binary returns void: eax is the last call's result here (0 / the status otherwise).
// C4700 is off for this function on purpose: page 3 reads nSlot (var_C) without a write on its
// path, as the binary does (0x893EFA cmp word ptr [esp+var_C], 1; var_C is only written on the
// page 1 path 0x893CDB and the lottery path 0x893DB8): the value is whatever the stack holds
// (GS-3813).
#pragma warning(push)
#pragma warning(disable: 4700)
INT_PTR CQNO_CH_BIGMAN_1::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) != 4)
        {
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 2)
                return byStatus;
            BSAssertFail();
        }
        pMenu->m_dwPage = 10;
        BuildBetAnswers(pPlayer, 0);
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_01", m_apszBetAnswer,
                                     m_nBetAnswerCount, dwHandler);
    }
    if (nKind == 1)
    {
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 2)
        return 0;
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 4)
        return byStatus;
    // var_C of the binary: the ferry item's slot of page 1; page 3 reads it as the AddItem_EXT
    // result (GS-3813).
    int nSlot;
    switch (pMenu->m_dwPage)
    {
    case 1:
    {
        if (pMenu->m_dwResponse != 5)
            break;
        nSlot = QuestScript::InquireItem(pPlayer, s_pszBigmanFerry, 0, 0);
        if (!pPlayer->MutateItemAt((DWORD)nSlot, (DWORD_PTR)s_pszBigmanPrize))
        {
            g_pEventGameServer->Log(0x2000001, "Item Mutate fail : %s, %s[%d] -> %s",
                                    pPlayer->GetCharName(), s_pszBigmanFerry, nSlot,
                                    s_pszBigmanPrize);
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        CompleteLotteryStep(this, pPlayer);
        pMenu->m_dwPage = 11;
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_42", &m_apszAnswer[0], 1,
                              dwHandler);
        int nResult = TakeAllBetItems(pPlayer);
        if (!nResult)
            return BSAssertFail();
        return nResult;
    }
    case 2:
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CH_BIGMAN_1_34", 1, 0);
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 3:
    {
        if (pMenu->m_dwResponse != 5)
            break;
        pMenu->m_dwPage = 11;
        if (pPlayer->CompareGold(50000) < 0)
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_30",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        DWORD dwResult = 0;
        pPlayer->AddItem_EXT(0, s_pszBigmanPrize, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        // BUG(GS-3813): the result test reads var_C (the page 1 slot, not written on this
        // path), not dwResult: whether the gold is taken depends on a stale stack value.
        if ((WORD)nSlot != 1)
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_35",
                                         &m_apszAnswer[0], 1, dwHandler);
        pPlayer->OffsetGold(-50000, 1, 1, 1);
        pPlayer->BackupData(128, 0);
        CompleteLotteryStep(this, pPlayer);
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_42", &m_apszAnswer[0], 1,
                              dwHandler);
        int nResult = TakeAllBetItems(pPlayer);
        if (!nResult)
            return BSAssertFail();
        return nResult;
    }
    case 10:
    {
        // An answer outside the six bet values is ignored, here and on page 20 (the answer
        // count is not used: it is shared by every player of the quest object).
        int nAnswer = (int)pMenu->m_dwResponse - 5;
        if (nAnswer < 0 || nAnswer >= 6)
            break;
        int nValue = m_anBetValue[nAnswer];
        m_nBetSum += nValue;
        if (!TakeBetItem(pPlayer, nValue))
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_32",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        BuildBetAnswers(pPlayer, 1);
        pMenu->m_dwPage = 20;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_08", m_apszBetAnswer,
                                     m_nBetAnswerCount, dwHandler);
    }
    case 11:
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 20:
    {
        int nIndex = (int)pMenu->m_dwResponse - 5;
        if (nIndex == m_nBetAnswerCount - 1)
        {
            if (m_nBetTarget != m_nBetSum)
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_16",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            const char* apszAnswer[2];
            if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszBigmanFerry, 2, (DWORD)-1) > 0)
            {
                pMenu->m_dwPage = 1;
                apszAnswer[0] = "SN_TALK_QNO_CH_BIGMAN_1_26";
                apszAnswer[1] = "SN_TALK_QNO_CH_BIGMAN_1_27";
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_25",
                                             apszAnswer, 2, dwHandler);
            }
            pMenu->m_dwPage = 3;
            apszAnswer[0] = "SN_TALK_QNO_CH_BIGMAN_1_29";
            apszAnswer[1] = "SN_TALK_QNO_CH_BIGMAN_1_31";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_28", apszAnswer,
                                         2, dwHandler);
        }
        if (nIndex < 0 || nIndex >= 6)
            break;
        m_nBetSum += m_anBetValue[nIndex];
        if (!TakeBetItem(pPlayer, m_anBetValue[nIndex]) || m_nBetSum > m_nBetTarget)
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_BIGMAN_1_32",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 20;
        BuildBetAnswers(pPlayer, 1);
        const char* pszText;
        if (m_nBetSum == m_nBetTarget)
        {
            pszText = "SN_TALK_QNO_CH_BIGMAN_1_17";
        }
        else
        {
            static const char* const s_apszBetText[6] = {
                "SN_TALK_QNO_CH_BIGMAN_1_36", "SN_TALK_QNO_CH_BIGMAN_1_37",
                "SN_TALK_QNO_CH_BIGMAN_1_38", "SN_TALK_QNO_CH_BIGMAN_1_39",
                "SN_TALK_QNO_CH_BIGMAN_1_40", "SN_TALK_QNO_CH_BIGMAN_1_41",
            };
            pszText = (unsigned int)nIndex <= 5 ? s_apszBetText[nIndex] : "SN_TALK_QNO_CH_BIGMAN_1_08";
        }
        return QuestScript::ShowMenu(pPlayer, m_dwID, pszText, m_apszBetAnswer, m_nBetAnswerCount,
                                     dwHandler);
    }
    default:
        return 0;
    }
    // Pages 1 / 3 without the answer 5, pages 10 / 20 with an answer outside the bet values.
    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CH_BIGMAN_1_34", 1, 0);
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}
#pragma warning(pop)
