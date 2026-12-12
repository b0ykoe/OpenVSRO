#include "SR_GameServer/Quest/QNO_WC_SMITH_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TwoNPCTalk, ShowMenu

// QNO_WC_SMITH_3.cpp: the quest objects of this .obj.

// sub_896580 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_SMITH_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_SMITH_3, g_QNO_WC_SMITH_3, "QNO_WC_SMITH_3")

// ---------------------------------------------------------------------------------------------
// CQNO_WC_SMITH_3's slots (C134).

// vf55 (0x8965F0). The stores in the binary's order.
int CQNO_WC_SMITH_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_SMITH_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 40;
    m_pCondition->m_nMinLevel = 30;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_SMITH";
    m_pNPCList->m_apszNPC[1] = "NPC_WC_FERRY3";
    m_vecMissionNPC.push_back(std::string("NPC_WC_FERRY3"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_WC_FERRY3";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_SMITH_3";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 50;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_WC_SMITH_3_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_WC_SMITH_3_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_WC_SMITH_3_04";
    pDeliver->m_by110 = 1;
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_WC_SMITH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_WC_FERRY3_QS";
    m_pszTalkAccept = "SN_TALK_QNO_WC_SMITH_3_02";
    m_pszTalkFail = "SN_TALK_QNO_WC_SMITH_3_05";
    m_pszChatDeliver = "SN_TALK_QNO_WC_SMITH_3_07";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8E6440 (slot 22, folded; the body is in QNO_TQ_BAEKRYOUNG_16.cpp's .obj).
INT_PTR CQNO_WC_SMITH_3::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::TwoNPCTalk(this, pNPC, nEvent, nKind, pPlayer);
}

// vf103 (0x896840; pNPC, event, the answer kind, player). Handler 0. The achievement count is
// asked and not read. Kind 0: status 4 the offer "_01" with ACCEPT / DENY (page 1); running:
// the first talk only marks the data started (menu closed, spots), later "_04" with OK (page
// 0); status 2 "_04" with REWARD (page 0). Kind 1: the spots (the menu stays). Kind 2 (status 4
// only; else page 0 closes): page 1 (page 0) with the answer 5 gives the deliver items (slot
// 83, handler 0, kinds 1: given -> the deliver chat, 2 -> page 2 and the end), then the quest
// started and "_02"; another answer "_03" (page 2); page 2 closes. The binary returns void:
// eax is the last call's result here (0 on the paths that end on a test).
INT_PTR CQNO_WC_SMITH_3::OnFirstNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SMITH_3_01",
                                         &m_apszAnswer[1], 2, dwHandler);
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
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SMITH_3_04", ppszAnswer, 1,
                                     dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 4)
    {
        if (pMenu->m_dwPage)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (pMenu->m_dwPage != 1)
    {
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    DWORD dwResponse = pMenu->m_dwResponse;
    pMenu->m_dwPage = 0;
    if (dwResponse != 5)
    {
        pMenu->m_dwPage = 2;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SMITH_3_03",
                                     &m_apszAnswer[0], 1, dwHandler);
    }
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
    return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_SMITH_3_02", &m_apszAnswer[0],
                                 1, dwHandler);
}

// vf104 (0x896AA0; pNPC, event, the answer kind, player). Every deliver mission (kind 3;
// vector::at checks) gets the handler of its NPC (m_adwNPCHandler01[m_by08 + 1] into +0BB) and
// the event. Counted and paying (m_by110 1): the pay step 1 (the quest data is not
// NULL-checked), saved, slot 65 with 1 (paid: COMMON_END, the menu closed, the spots; else
// logged). Not counted: the menu closed and the spots unless the page is 9 or 10 (then the
// end). The loop goes on after each mission. The binary returns void: eax is the last call's
// result here (0 where it ends on a test).
INT_PTR CQNO_WC_SMITH_3::OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    INT_PTR nResult = 0;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DELIVER_ITEM)
            continue;
        sQuestMission3* pMission = (sQuestMission3*)m_vecMission.at(nMission);
        pMission->m_adw93[10] = m_adwNPCHandler01[pMission->m_by08 + 1];    // +0BB the handler
        if ((*it)->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer))
        {
            if (pMission->m_by110 != 1)
                continue;
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
            {
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                pPlayer->TerminateMenu();
                nResult = UpdateSpots(pPlayer, pNPC);
            }
            else
            {
                nResult = g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                                  m_strCodeName.c_str(), m_dwID,
                                                  pPlayer->GetCharName());
            }
        }
        else
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 10 || dwPage == 9)
                return 0;
            pPlayer->TerminateMenu();
            nResult = UpdateSpots(pPlayer, pNPC);
        }
    }
    return nResult;
}
