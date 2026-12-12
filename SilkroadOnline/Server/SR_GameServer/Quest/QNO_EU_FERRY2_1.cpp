#include "SR_GameServer/Quest/QNO_EU_FERRY2_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::PartyGatherMissions, ShowMenu

// QNO_EU_FERRY2_1.cpp: the quest objects of this .obj and the slots of CQNO_EU_FERRY2_1 (C135).

// sub_8B6BC0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_FERRY2_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_FERRY2_1, g_QNO_EU_FERRY2_1, "QNO_EU_FERRY2_1")

// vf55 (0x8B6C30). The stores in the binary's order; the gather mission (kind 1): the item from
// the crab clone (50 %), one needed, paid at NPC_EU_FERRY2.
int CQNO_EU_FERRY2_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 21;
    m_pCondition->m_nMinLevel = 11;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_FERRY2";
    m_vecNPC2.push_back(std::string("NPC_EU_FERRY2"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_nItemNeed = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_FERRY2";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_FERRY2_1";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_CRAB_CLON";
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_EU_FERRY2_1_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_FERRY2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_FERRY2_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_FERRY2_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_FERRY2_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_FERRY2_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_FERRY2_1_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_FERRY2_1_06";
    m_pszChatComplete = "SN_TALK_QNO_EU_FERRY2_1_09";
    m_pszTalkParty = "SN_TALK_QNO_EU_FERRY2_1_11";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8B6E70; pNPC, event, the answer kind, player). Handler 0. Kind 0: status 4: with the
// party condition the progress page 1 (two answers), else the party text (page 2); running:
// with the missions done the pay step 1 (saved), then with a free inventory slot the reward
// window (page 3), else the fail text (page 0); missions open the "cannot" text (page 0);
// status 2 the reward window (page 3). Kind 1: the spots. Kind 2, status 4: page 1 (page 2)
// with the answer 5 prepares the quest data and starts the quest with the accept text, another
// answer the no-reward text; page 2 closes and updates the spots. Kind 2 otherwise, by page:
// 0 / 2 close the menu and update the spots twice; 3 pays (step 1, slot 65 with 1; the logs as
// in the item quests) and gives the item of the reward answer (5: _02, 6: _03;
// another answer is not paid) with "_10" and COMMON_EXIT (page 2; else the give log), the menu
// stays; 4 closes, updates the spots, sends COMMON_END, then closes and updates again; another
// page (and a failed pay) closes and updates. The binary returns void: eax is the last call's
// result here.
INT_PTR CQNO_EU_FERRY2_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax not set
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1],
                                             2, m_adwNPCHandler01[0]);
            }
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                         m_adwNPCHandler01[0]);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             m_adwNPCHandler01[0]);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            DWORD dwSlot;
            if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
            {
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                        m_adwNPCHandler01[0]);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         m_adwNPCHandler01[0]);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;       // eax: the status (its low byte)
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                         m_adwNPCHandler01[0]);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;           // eax: nKind - 2
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            int nAnswer = (int)pMenu->m_dwResponse - 5;
            pMenu->m_dwPage = 2;
            if (nAnswer)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0],
                                             1, m_adwNPCHandler01[0]);
            int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                         m_adwNPCHandler01[0]);
        }
        if (pMenu->m_dwPage != 2)
            return 0;       // eax: the page - 2
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    switch (pMenu->m_dwPage)
    {
    case 0:
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
    {
        if (!pData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        // Only the two reward answers (5: _02, 6: _03) are paid; another answer closes the menu.
        DWORD dwResponse = pMenu->m_dwResponse;
        if (dwResponse != 5 && dwResponse != 6)
            break;
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!PayQuest(pPlayer, pNPC, 1))
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        const char* pszItem = dwResponse == 5 ? "ITEM_QNO_EU_FERRY2_1_02"
                                              : "ITEM_QNO_EU_FERRY2_1_03";
        DWORD dwResult = 0;
        const char* pszExit = "SN_TALK_COMMON_EXIT";
        INT_PTR nResult = pPlayer->AddItem_EXT(0, pszItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult == 1)
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_FERRY2_1_10", &pszExit, 1,
                                         m_adwNPCHandler01[0]);
        }
        nResult = g_pEventGameServer->Log(0x2000000,
                                          "fail pay quest. because fail give item : %s[%d] - >%s",
                                          m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        return nResult;
    }
    case 4:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        break;
    default:
        break;
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}

// sub_8B73B0 (slot 24, folded with CQNO_EU_GENERAL_2).
INT_PTR CQNO_EU_FERRY2_1::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::PartyGatherMissions(this, pPlayer, nEvent, nKind, pMob);
}
