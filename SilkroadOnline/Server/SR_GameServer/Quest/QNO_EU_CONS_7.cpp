#include "SR_GameServer/Quest/QNO_EU_CONS_7.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu / GetMenuContext

// QNO_EU_CONS_7.cpp: the quest object of QNO_EU_CONS_7 and its slots (C137).

// sub_8A9540 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class.
CQNO_EU_CONS_7 g_QNO_EU_CONS_7("QNO_EU_CONS_7");

// vf55 (0x8A95B0). The stores in the binary's order; the reward (slot 95 with 0).
int CQNO_EU_CONS_7::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_CONS_6"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 7;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_UNION1";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_WITCH";
    m_vecMissionNPC.push_back(std::string("NPC_EU_WITCH"));
    m_vecNPC2.push_back(std::string("NPC_EU_UNION1"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_CONS_7";
    pMission->m_by1D = 2;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_06";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_16";
    pMission->m_adw1E[2] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_08";
    pMission->m_adw1E[3] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_10";
    pMission->m_adw1E[10] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_07";
    pMission->m_adw1E[11] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_7_09";
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_UNION1_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_CONS_7_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_CONS_7_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_CONS_7_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_CONS_7_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_CONS_7_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_CONS_7_13";
    m_pszChatDeliver = "SN_TALK_QNO_EU_CONS_7_14";
    m_pszChatComplete = "SN_TALK_QNO_EU_CONS_7_15";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8A9890, from the asm; pNPC, event, the answer kind, player). The mission talk (slot
// 85) first: 0 ends the slot. Handler 0 for every menu. Kind 0: status 4 m_pszTalkProgress with
// accept / deny (page 1; the binary tests m_pCondition->m_by1D and shows the same menu either
// way); running (1 / 7 / 8): without a reward (slot 59) m_pszTalkCannot (page 0), else the
// confirmation "_11" (the answer "_12", page 10); status 2: the reward window m_pszTalkReward
// (page 3). Kind 1: the spots (the menu stays). Kind 2, status 4: page 1 (page 2 first): the deny
// shows m_pszTalkNoReward, the accept starts the quest when PrepareQuestData gives 1 (slot 61,
// m_pszTalkAccept); page 2 closes the menu and updates the spots. Kind 2, another status: page 0
// closes the menu and updates the spots; page 2 sends m_pszChatDeliver, then the same; page 3
// pays (pay step 1, saved, slot 65 with 1; the logs of QuestScript::PayAndTakeItems); page 10:
// pay step 1, saved, then (slot 66) the reward window (page 3, the slot ends) or m_pszTalkFail
// (page 0, the slot ends); then the menu closed, COMMON_END after a pay (m_dw48C) and the
// spots. The binary keeps the pay flag in the player argument's slot. It returns void: eax is
// the last call's result here (0 otherwise).
INT_PTR CQNO_EU_CONS_7::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    int nMission = OnMissionTalk(pNPC, nEvent, nKind, pPlayer);
    if (!nMission)
        return 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_EU_CONS_7_12";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_CONS_7_11", &pszAnswer, 1,
                                         dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                             dwHandler);
            int nPrepared = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nPrepared != 1)
                return nPrepared;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 2:
        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
    {
        sBasicQuestData* pPay = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPay)
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        pPay->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
            bPaid = TRUE;
        else
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", m_strCodeName.c_str(),
                                    m_dwID, pPlayer->GetCharName());
        break;
    }
    case 10:
    {
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!CanPayQuest(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}
