#include "SR_GameServer/Quest/QNO_CH_LOTTERY_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu / GetMenuContext

// QNO_CH_LOTTERY_1.cpp: the quest objects of this .obj and CQNO_CH_LOTTERY_1's slots (C137).

// sub_892500 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_LOTTERY_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_LOTTERY_1, g_QNO_CH_LOTTERY_1, "QNO_CH_LOTTERY_1")

// vf55 (0x892570). The stores in the binary's order; no NPC in m_vecNPC2, no mission, no
// reward. 1.
int CQNO_CH_LOTTERY_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_FERRY4_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 35;
    m_pCondition->m_nMinLevel = 25;
    m_pCondition->m_dwFlags |= 4;
    m_pCondition->m_vecAllItem.push_back(std::string("ITEM_QNO_WC_FERRY4_1_01"));
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_LOTTERY";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_LOTTERY_QS";
    return 1;
}

// vf22 (0x8926E0; pNPC, event, the answer kind, player). One NPC (handler 0). Kind 0: status 4
// page 10 "_01" (the answer "_02"); status 2 page 3 "_06" (the answer m_apszAnswer[5]). Kind 1:
// the menu closed and the spots. Kind 2, status 4: page 10 -> 20 "_03" (the answer "_04"); 20 ->
// 1 "_05" (accept / deny); page 1 (page 2 first): a deny gives page 11 "_07"; the accept closes
// the quest (SaveClearQuestNow, then the achievement, saved and slot 62) and shows "_06"; page 2
// "_08" as an event message, then closed and the spots; page 11 closed and the spots. The
// quest data is asked and not read. The binary returns void: eax is the last call's result
// here (0 otherwise).
INT_PTR CQNO_CH_LOTTERY_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_CH_LOTTERY_1_02";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_01", &pszAnswer, 1,
                                         dwHandler);
        }
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 2)
            return byStatus;
        pMenu->m_dwPage = 3;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_06", &m_apszAnswer[5], 1,
                                     dwHandler);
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
    switch (pMenu->m_dwPage)
    {
    case 1:
    {
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
        {
            pMenu->m_dwPage = 11;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_07", &m_apszAnswer[0],
                                         1, dwHandler);
        }
        if (pPlayer->SaveClearQuestNow(m_dwID))
        {
            pPlayer->AddQuestAchievementCount(m_dwID);
            pPlayer->SaveQuestNow(m_dwID);
            CloseQuest(pPlayer);
        }
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_06", &m_apszAnswer[0], 1,
                                     dwHandler);
    }
    case 2:
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CH_LOTTERY_1_08", 1, 0);
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 10:
    {
        pMenu->m_dwPage = 20;
        const char* pszAnswer = "SN_TALK_QNO_CH_LOTTERY_1_04";
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_03", &pszAnswer, 1,
                                     dwHandler);
    }
    case 11:
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 20:
        pMenu->m_dwPage = 1;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_1_05", &m_apszAnswer[1], 2,
                                     dwHandler);
    default:
        return 0;
    }
}
