#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_5.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TwoNPCTalk, GetMenuContext

// QNO_TQ_BAEKRYOUNG_5.cpp: the quest objects of this .obj and the slots of CQNO_TQ_BAEKRYOUNG_5
// (C135).

// sub_8E16A0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_5, g_QNO_TQ_BAEKRYOUNG_5, "QNO_TQ_BAEKRYOUNG_5")

// The item of the quest (the texts and the item are spelled BAEKRYEONG in the binary).
static const char* const s_pszBaek5Item = "ITEM_QNO_TQ_BAEKRYEONG_5_01";

// vf55 (0x8E1710). The stores in the binary's order; the deliver mission (kind 3): the item
// taken at NPC_CH_BEGGARBOY and given back once (both lists one item), the reward window flag.
int CQNO_TQ_BAEKRYOUNG_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_POTION";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_BEGGARBOY";
    m_vecMissionNPC.push_back(std::string("NPC_CH_BEGGARBOY"));
    m_vecNPC2.push_back(std::string("NPC_CH_POTION"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_BEGGARBOY";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_5_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)s_pszBaek5Item;
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)s_pszBaek5Item;
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_BEGGARBOY_QS";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_5_02";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8E6440 (slot 22, folded; the body is in QNO_TQ_BAEKRYOUNG_16.cpp's .obj).
INT_PTR CQNO_TQ_BAEKRYOUNG_5::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::TwoNPCTalk(this, pNPC, nEvent, nKind, pPlayer);
}

// vf103 (0x8E19A0; pNPC, event, the answer kind, player). Handler 0. Kind 0: status 4 the offer
// "_01" with ACCEPT / DENY (page 1); running: the first talk only marks the data started (menu
// closed, spots), later "_04" with OK (page 0); another status is read once more, nothing
// shown. Kind 1: the spots. Kind 2, status 4: page 1 (page 2) with the answer 5 needs a free
// inventory slot ("_05" without one), gives the item (AddItem_EXT), prepares the quest data and
// starts the quest with "_02"; another answer "_03"; page 2 closes. Kind 2 otherwise: page 2
// sends the chat "_09", then page 0 or 2 closes the menu and updates the spots. The binary
// returns void: eax is the last call's result here (0 on the paths that end on a test).
INT_PTR CQNO_TQ_BAEKRYOUNG_5::OnFirstNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_01",
                                         &m_apszAnswer[1], 2, m_adwNPCHandler01[0]);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7 &&
            pPlayer->GetQuestStatus(m_dwID) != 8)
            return pPlayer->GetQuestStatus(m_dwID);     // eax: the status (its low byte)
        if (pData->m_bStarted != 1)
        {
            pData->m_bStarted = 1;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        pMenu->m_dwPage = 0;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_04",
                                     &m_apszAnswer[0], 1, m_adwNPCHandler01[0]);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 4)
    {
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage)
        {
            if (dwPage != 2)
                return 0;
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_5_09", 1,
                                           0);
        }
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
    int nAnswer = (int)pMenu->m_dwResponse - 5;
    pMenu->m_dwPage = 2;
    if (nAnswer)
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_03",
                                     &m_apszAnswer[0], 1, m_adwNPCHandler01[0]);
    DWORD dwResult = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_05",
                                     &m_apszAnswer[0], 1, m_adwNPCHandler01[0]);
    INT_PTR nResult = pPlayer->AddItem_EXT(0, s_pszBaek5Item, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        return nResult;
    nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
    if (nResult != 1)
        return nResult;
    StartQuest(pPlayer);
    return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_02",
                                 &m_apszAnswer[0], 1, m_adwNPCHandler01[0]);
}

// vf104 (0x8E1C30; pNPC, event, the answer kind, player). Handler 1. Kind 0: a started quest
// with the item shows "_06" with the answer "_07" (page 1). Kind 1: the spots. Kind 2: page 1
// the reward window "_08" (page 3); page 3 sets the reward key 1 and the pay step 1 (the quest
// data is not NULL-checked; saved) and pays (slot 65 with 1; else the pay log); then the menu
// closes, COMMON_END after a pay (m_dw48C) and the spots. The binary returns void: eax is the
// last call's result here.
INT_PTR CQNO_TQ_BAEKRYOUNG_5::OnSecondNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind,
                                              IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (nKind == 0)
    {
        int nItems = pPlayer->InquireSameItem(0, (DWORD_PTR)s_pszBaek5Item, 2, (DWORD)-1, 1);
        if (pData->m_bStarted != 1 || !nItems)
            return nItems;
        pMenu->m_dwPage = 1;
        const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_5_07";
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_5_06", &pszAnswer,
                                     1, m_adwNPCHandler01[1]);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pMenu->m_dwPage == 1)
    {
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4,
                                         (DWORD_PTR)"SN_TALK_QNO_TQ_BAEKRYEONG_5_08",
                                         m_adwNPCHandler01[1]);
    }
    BOOL bPaid = FALSE;
    if (pMenu->m_dwPage == 3)
    {
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        pPayData->m_byRewardKey = 1;
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
            bPaid = TRUE;
        else
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}
