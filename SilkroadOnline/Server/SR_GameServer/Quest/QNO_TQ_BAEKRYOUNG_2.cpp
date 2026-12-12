#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu

// QNO_TQ_BAEKRYOUNG_2.cpp: the quest objects of this .obj.

// sub_8DFCC0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_2, g_QNO_TQ_BAEKRYOUNG_2, "QNO_TQ_BAEKRYOUNG_2")

// vf55 (0x8DFD30; C139 porter). The stores in the binary's order (the texts are spelt
// BAEKRYEONG): the earlier quest, level 88 (party level 98), the two NPCs (the potion
// merchant offers, the mission is at NPC_CH_MOONSHADOW), one dialog mission, the menu titles
// and texts, then the reward (slot 95 with 0).
int CQNO_TQ_BAEKRYOUNG_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_POTION";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_MOONSHADOW";
    m_vecMissionNPC.push_back(std::string("NPC_CH_MOONSHADOW"));
    m_vecNPC2.push_back(std::string("NPC_CH_POTION"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw15 = (DWORD_PTR)"NPC_CH_MOONSHADOW";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_2_01";
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_2_07";
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_MOONSHADOW_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_2_04";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_2_05";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_BAEKRYEONG_2_06";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_BAEKRYEONG_2_08";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8DFFD0; C139 porter, from the asm). Handler 0 for every page; the mission talks
// (slot 85) first. Kind 0: status 4 the progress text with the one answer "_02" (page 10);
// running (1 / 7 / 8) without a reward "the cannot" text (page 0), else the pay step 1 (saved)
// and, like status 2, the reward window (page 3; no CanPayQuest test). Kind 1: the spots.
// Kind 2, status 4: page 10 the offer "_03" with accept / deny (page 1); page 1 accepts
// (answer 5: prepared, started, the accept text; another answer the no-reward text; page 2);
// page 2 closes. Kind 2 otherwise: page 2 sends the deliver chat; pages 0 / 2 close the menu
// and update the spots twice, another page once (no pay page). The quest data read at the
// start is not NULL-checked (as in the binary). The binary returns void: eax is the last
// call's result here (0 where it ends on a test).
INT_PTR CQNO_TQ_BAEKRYOUNG_2::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_2_02";
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &pszAnswer, 1,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
        }
        else if (pPlayer->GetQuestStatus(m_dwID) != 2)
        {
            return 0;
        }
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        switch (pMenu->m_dwPage)
        {
        case 1:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0],
                                             1, dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 10:
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_2_03",
                                         &m_apszAnswer[1], 2, dwHandler);
        default:
            return 0;
        }
    }
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0 || dwPage == 2)
    {
        if (dwPage == 2)
            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}
