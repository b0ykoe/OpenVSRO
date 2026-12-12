#include "SR_GameServer/Quest/QNO_WC_POTION_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TwoNPCTalk, ShowMenu

// QNO_WC_POTION_3.cpp: the quest objects of this .obj.

// sub_895DD0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_POTION_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_POTION_3, g_QNO_WC_POTION_3, "QNO_WC_POTION_3")

// ---------------------------------------------------------------------------------------------
// CQNO_WC_POTION_3's slots (C134).

// vf55 (0x895E40). The stores in the binary's order.
int CQNO_WC_POTION_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_POTION_2"));
    m_abPreQuestCount[0] = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 32;
    m_pCondition->m_nMinLevel = 22;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_POTION";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_ACCESSORY";
    m_bRetryAfterDrop = 1;
    m_vecMissionNPC.push_back(std::string("NPC_CH_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw1A[1] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_ACCESSORY";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_POTION_3";
    pDeliver->m_by19 = 2;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_WC_POTION_3_01";
    pDeliver->m_adw42[1] = (DWORD_PTR)"ITEM_QNO_WC_POTION_3_02";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_WC_POTION_3_15";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_WC_ACCESSORY_3_10";
    pDeliver->m_by110 = 1;
    pDeliver->m_dw111 = 0;
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_WC_POTION_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_ACCESSORY_QS";
    m_pszTalkAccept = "SN_TALK_QNO_WC_POTION_3_03";
    m_pszTalkFail = "SN_TALK_QNO_WC_POTION_3_06";
    m_pszChatDeliver = "SN_TALK_QNO_WC_POTION_3_07";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8E6440 (slot 22, folded; the body is in QNO_TQ_BAEKRYOUNG_16.cpp's .obj).
INT_PTR CQNO_WC_POTION_3::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::TwoNPCTalk(this, pNPC, nEvent, nKind, pPlayer);
}

// vf103 (0x8960A0; pNPC, event, the answer kind, player). Handler 0. The achievement count is
// asked and not read. Kind 0: status 4 the offer "_01" with NEXT (page 10); running: the first
// talk only marks the data started (menu closed, spots), later "_05" with OK (page 0); status 2
// "_05" with REWARD (page 0). Kind 1: the menu closed, the spots. Kind 2 (status 4 only; else
// page 0 closes): page 10 the offer "_02" with ACCEPT / DENY (page 1); page 1 with the answer 5
// gives the deliver items (slot 83, handler 0, kinds 1: given -> the deliver chat, 2 -> page 2
// and the end), then the quest started and "_03"; another answer "_04" (page 2); page 2
// closes, the spots and slot 69. The binary returns void: eax is the last call's result here
// (0 on the paths that end on a test).
INT_PTR CQNO_WC_POTION_3::OnFirstNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    pPlayer->GetQuestAchievementCount(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 10;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_3_01",
                                         &m_apszAnswer[4], 1, dwHandler);
        }
        const char** ppszAnswer;
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            ppszAnswer = &m_apszAnswer[0];
        }
        else
        {
            if (pPlayer->GetQuestStatus(m_dwID) != 2)
                return 0;
            ppszAnswer = &m_apszAnswer[5];
        }
        pMenu->m_dwPage = 0;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_3_05", ppszAnswer, 1,
                                     dwHandler);
    }
    if (nKind == 1)
    {
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 4)
    {
        if (pMenu->m_dwPage)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    switch (pMenu->m_dwPage)
    {
    case 1:
    {
        if (pMenu->m_dwResponse != 5)
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_3_04",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 0;
        BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)dwHandler, 1);
        if (byResult == 1)
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        }
        else if (byResult == 2)
        {
            pMenu->m_dwPage = 2;
            return 0;
        }
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_3_03",
                                     &m_apszAnswer[0], 1, dwHandler);
    }
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        return CheckComplete(pPlayer, 0, 0, NULL, 0);
    case 10:
        pMenu->m_dwPage = 1;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_3_02",
                                     &m_apszAnswer[1], 2, dwHandler);
    default:
        return 0;
    }
}

// vf104 (0x896360; pNPC, event, the answer kind, player). The menu context and the quest data
// are asked and not read. The first deliver mission (kind 3; vector::at checks) gets the
// handler of its NPC (m_adwNPCHandler01[m_by08 + 1] into +0BB) and the event; a delivery that
// pays (m_by110 1) sends "_16", counts one achievement, sets status 4 (1, 1), saves, closes the
// quest (slot 62), the menu and updates the spots. The binary returns void: eax is the last
// call's result here (0 where it ends on a test).
INT_PTR CQNO_WC_POTION_3::OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
    int nMission = 0;
    std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
    for (; it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 == QUEST_MISSION_DELIVER_ITEM)
            break;
    }
    if (it == m_vecMissionHandler.end())
        return 0;
    sQuestMission3* pMission = (sQuestMission3*)m_vecMission.at(nMission);
    pMission->m_adw93[10] = m_adwNPCHandler01[pMission->m_by08 + 1];    // +0BB the NPC's handler
    if (!(*it)->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer))
        return 0;
    if (pMission->m_by110 != 1)
        return 0;
    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_POTION_3_16", 1, 0);
    pPlayer->AddQuestAchievementCount(m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    CloseQuest(pPlayer);
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}
