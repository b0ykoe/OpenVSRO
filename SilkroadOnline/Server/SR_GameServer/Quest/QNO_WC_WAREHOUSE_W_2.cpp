#include "SR_GameServer/Quest/QNO_WC_WAREHOUSE_W_2.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, InquireItem

// QNO_WC_WAREHOUSE_W_2.cpp: the quest object of QNO_WC_WAREHOUSE_W_2.

// sub_8953B0 (the dynamic initializer, chunk 60): CBasicQuest::ctor with the code name, then the
// vftable of the class. Its atexit destructor (the stub before it) is the CBasicQuest one.
CQNO_WC_WAREHOUSE_W_2 g_QNO_WC_WAREHOUSE_W_2("QNO_WC_WAREHOUSE_W_2");

// ---------------------------------------------------------------------------------------------
// CQNO_WC_WAREHOUSE_W_2's slots (C134).

namespace
{
const char* const s_pszWarehouseW2Item01 = "ITEM_QNO_WC_WAREHOUSE_W_2_01";
const char* const s_pszWarehouseW2Item02 = "ITEM_QNO_WC_WAREHOUSE_W_2_02";
const char* const s_pszWarehouseW2Item03 = "ITEM_QNO_WC_WAREHOUSE_W_2_03";
}  // namespace

// vf55 (0x895420). The stores in the binary's order (the minimum level is stored twice: 29,
// then 18).
int CQNO_WC_WAREHOUSE_W_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 2;
    m_vecPreQuest.push_back(std::string("QNO_WC_WAREHOUSE_W_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_nMinLevel = 29;
    m_pCondition->m_dwPartyLevel = 29;
    m_pCondition->m_nMinLevel = 18;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_WAREHOUSE_W";
    m_vecNPC2.push_back(std::string("NPC_WC_WAREHOUSE_W"));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_WAREHOUSE_W_2_01";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszWarehouseW2Item01;
    pChange->m_dw19 = 70;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszWarehouseW2Item02;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_afDropRatio[1] = 50.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_WC_WAREHOUSE_W";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_WAREHOUSE_W_2_01";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_WC_EARTHKING";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_WC_EARTHKING_CLON";
    pGather->m_nItemNeed = 10000;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszWarehouseW2Item01;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_WC_WAREHOUSE_W_QS";
    m_pszTalkProgress = "SN_TALK_QNO_WC_WAREHOUSE_W_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_WC_WAREHOUSE_W_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_WC_WAREHOUSE_W_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_WC_WAREHOUSE_W_2_04";
    m_pszTalkReward = "SN_TALK_QNO_WC_WAREHOUSE_W_2_06";
    m_pszChatComplete = "SN_TALK_QNO_WC_WAREHOUSE_W_2_10";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x895740; pNPC, event, the answer kind, player; from the asm: IDA lost the quest data
// local). Handler 0; the achievement count (a WORD) picks the texts. Kind 0: status 4 page 1:
// counted "_07" with OK, else "_01" with ACCEPT / DENY; running: the first talk only marks the
// data started (menu closed, spots), then with a reward the reward window "_06" (page 3), else
// "_04" (page 0); status 2 the reward window (page 3). Kind 1: the spots (the menu stays). Kind
// 2, status 4: page 1 (page 2) accepts with the answer 5 (the quest started; counted "_08",
// else "_02"), else "_03"; page 2 closes. Otherwise page 0 closes, page 3 pays (slot 65 with
// 1); then the menu closed; after a pay with m_dw48C COMMON_END and the game day into the quest
// data's m_w06 (saved); the spots. The binary returns void: eax is the last call's result here
// (0 on the paths that end on a test).
INT_PTR CQNO_WC_WAREHOUSE_W_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            if (wCount)
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_WAREHOUSE_W_2_07",
                                             &m_apszAnswer[0], 1, dwHandler);
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_WAREHOUSE_W_2_01",
                                         &m_apszAnswer[1], 2, dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_WAREHOUSE_W_2_04",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(
                m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_WC_WAREHOUSE_W_2_06", dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4,
                                         (DWORD_PTR)"SN_TALK_QNO_WC_WAREHOUSE_W_2_06",
                                         dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage != 1)
        {
            if (pMenu->m_dwPage != 2)
                return 0;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_WAREHOUSE_W_2_03",
                                         &m_apszAnswer[0], 1, dwHandler);
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID,
                                     wCount ? "SN_TALK_QNO_WC_WAREHOUSE_W_2_08"
                                            : "SN_TALK_QNO_WC_WAREHOUSE_W_2_02",
                                     &m_apszAnswer[0], 1, dwHandler);
    }
    BOOL bPaid = FALSE;
    if (pMenu->m_dwPage == 0)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (pMenu->m_dwPage == 3)
    {
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (pPayData)
        {
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        pData->m_w06 = (WORD)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(m_dwID);
    }
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x895BC0; player, item). Only ITEM_QNO_WC_WAREHOUSE_W_2_01 (CompareText), with quest
// data and status 7 / 8. Below 70 x _02 (InquireSameItem 2, -1): by rand() % 2 one _02 (given
// with status 7: slot 69, 1) or one _03 (given with status 7: 1); else 0. (Another rand value
// would assert: unreachable.)
int CQNO_WC_WAREHOUSE_W_2::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszWarehouseW2Item01, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8))
        return 0;
    DWORD dwResult = 0;
    int nRand = rand() % 2;
    if (nRand == 0)
    {
        if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWarehouseW2Item02, 2, (DWORD)-1) >=
            70)
            return 0;
        pPlayer->AddItem_EXT(0, s_pszWarehouseW2Item02, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1 || pPlayer->GetQuestStatus(m_dwID) != 7)
            return 0;
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        return 1;
    }
    if (nRand != 1)
    {
        BSAssertFail();
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWarehouseW2Item02, 2, (DWORD)-1) >= 70)
        return 0;
    pPlayer->AddItem_EXT(0, s_pszWarehouseW2Item03, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    return (WORD)dwResult == 1 && pPlayer->GetQuestStatus(m_dwID) == 7;
}
