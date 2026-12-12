#include "SR_GameServer/Quest/QNO_CH_LOTTERY_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu / GetMenuContext

// QNO_CH_LOTTERY_2.cpp: the quest objects of this .obj and CQNO_CH_LOTTERY_2's slots (C137).

// sub_8929B0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_LOTTERY_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_LOTTERY_2, g_QNO_CH_LOTTERY_2, "QNO_CH_LOTTERY_2")

namespace
{
const char* const s_pszLottery2Ticket = "ITEM_QNO_CH_BIGMAN_1_01";
}

// vf55 (0x892A20). The stores in the binary's order; the reward (slot 95 with 0).
int CQNO_CH_LOTTERY_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecAnyPreQuest.push_back(std::string("QNO_CH_POTION_5"));
    m_vecAnyPreQuest.push_back(std::string("QNO_CH_EUROPE_3"));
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
    m_pNPCList->m_apszNPC[0] = "NPC_CH_LOTTERY";
    m_vecNPC2.push_back(std::string("NPC_CH_LOTTERY"));
    m_dw484 = 1;
    sQuestMission9* pMission = new sQuestMission9;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw15 = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIFFERENT_QUEST_CLEAR;
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_LOTTERY_2";
    pMission->m_pszQuestCodeName = "QNO_CH_BIGMAN_1";
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_LOTTERY_QS";
    m_pszTalkAccept = "SN_TALK_QNO_CH_LOTTERY_2_02";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x892EB0, from the asm; pNPC, event, the answer kind, player). One NPC (handler 0).
// Kind 0: status 4 page 1 "_01" (accept / deny); running (1 / 7 / 8): the first talk only sets
// the data +0 to 1, closes the menu and updates the spots; later, holding a ticket: pay step 1,
// saved, then the reward window "_06" (page 3), or page 0 "_05" when slot 66 fails and
// m_pszTalkFail is set; without a ticket page 0 "_04"; status 2: the reward window "_06" (page
// 3). Kind 1: the spots (the menu stays). Kind 2, status 4: page 1 (page 2 first): the accept
// starts the quest when PrepareQuestData gives 1 (slot 61, "_02"; another result returns), the
// deny shows "_03"; page 2 closes the menu and updates the spots. Kind 2, another status: page
// 0 closes the menu and updates the spots; page 3 pays (pay step 1, saved, slot 65 with 1; the
// logs of QuestScript::PayAndTakeItems) and deletes every ticket stack (a failed deletion
// asserts and returns); then the menu closed, COMMON_END after a pay (m_dw48C) and the spots.
// The binary keeps the pay flag in the kind argument's slot and the deletion result in the
// player argument's slot (0 once before the loop). It returns void: eax is the last call's
// result here (0 otherwise).
INT_PTR CQNO_CH_LOTTERY_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_2_01", &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (!QuestScript::InquireItem(pPlayer, s_pszLottery2Ticket, 2, 0))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_2_04",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer) && m_pszTalkFail)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_2_05",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                    (DWORD_PTR)"SN_TALK_QNO_CH_LOTTERY_2_06",
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CH_LOTTERY_2_06",
                                         dwHandler);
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
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_2_03",
                                             &m_apszAnswer[0], 1, dwHandler);
            int nPrepared = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nPrepared != 1)
                return nPrepared;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CH_LOTTERY_2_02", &m_apszAnswer[0],
                                         1, dwHandler);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 3)
    {
        sBasicQuestData* pPay = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPay)
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            pPay->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!PayQuest(pPlayer, pNPC, 1))
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", m_strCodeName.c_str(),
                                        m_dwID, pPlayer->GetCharName());
            }
            else
            {
                bPaid = TRUE;
                DWORD dwResult = 0;
                for (int nTotal = QuestScript::InquireItem(pPlayer, s_pszLottery2Ticket, 2, (DWORD)-1);
                     nTotal > 0; )
                {
                    int nCount = QuestScript::InquireItem(pPlayer, s_pszLottery2Ticket, 1, (DWORD)-1);
                    if (!nCount)
                        break;
                    int nSlot = QuestScript::InquireItem(pPlayer, s_pszLottery2Ticket, 0, (DWORD)-1);
                    pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult, 0,
                                         0);
                    if ((WORD)dwResult != 1)
                    {
                        BSAssertFail();
                        return 0;   // eax: BSAssertFail's
                    }
                    nTotal -= nCount;
                }
            }
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}
