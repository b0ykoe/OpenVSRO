// QPotion5.inl: the members of CQPotion5<TQuest> (QPotion5.h), included by QNO_CH_POTION_5.cpp
// and QNO_CH_EUROPE_3.cpp, which instantiate it for their class (C134). The addresses: CH / EU
// slot 22 0x890C60 / 0x891A80, 55 0x890930 / 0x891750, 103 0x891190 / 0x891F50, 104 0x891260 /
// 0x892020.

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, GetMenuContext

// vf55 (group Q064). The stores in the binary's order; the three gather missions in a loop over
// m_dw484 (3).
template <class TQuest>
int CQPotion5<TQuest>::SetupConfig()
{
    const sQPotion5Text& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_bRepeatable = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 35;
    m_pCondition->m_nMinLevel = 25;
    m_vecPreQuest.push_back(std::string("QNO_CH_LOTTERY_1"));
    m_vecNoAchievementQuest.push_back(std::string("QNO_CH_LOTTERY_2"));
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = t.pszNPC;
    m_vecNPC2.push_back(std::string(t.pszNPC));
    m_dw484 = 3;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_by08 = (BYTE)i;
        pGather->m_dw04 = m_dwID;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        pGather->m_dwNPCCodeName = (DWORD_PTR)t.pszNPC;
        pGather->m_dw0D = (DWORD_PTR)t.apszContents[i];
        pGather->m_adwMonster[0] = (DWORD_PTR)t.apszMonster[i];
        pGather->m_dwItemCodeName = (DWORD_PTR)t.apszItem[i];
        pGather->m_afDropRatio[0] = (i == 2) ? 100.0f : 50.0f;
        pGather->m_nMonsterCount = 1;
        pGather->m_nItemNeed = 100;
        m_vecMission.push_back(pGather);
    }
    m_dwTalkMenuTitle = (DWORD_PTR)t.pszTitle;
    m_pszTalkAccept = t.pszAccept;
    m_pszChatComplete = t.pszComplete;
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (pNPC, event, the answer kind, player; checked in the asm). One NPC (handler 0).
// Kind 0: status 4 without an achievement the offer (CH: page 10 with the answer "_02", EU:
// page 1 with ACCEPT / DENY); with one, page 2 and once a game day (the quest data's WORD m_w06,
// not NULL-checked, against GetGameDay) the daily items (slot 103 tests them, the "given" text
// first, then slot 104 gives them (a failure asserts), the day stored and saved); otherwise the
// "same day" / "no slot" texts. Running: the first talk only marks the data started (closes the
// menu, the spots); then without the reward the "no reward" text (page 0), else saved and the
// reward window (page 3) when CanPayQuest passes or there is no fail text, else the "cannot
// pay" text (page 0). Status 2: the reward window (page 3). Kind 1: the menu closed, the spots.
// Kind 2, status 4: page 1 accepts (answer 5: the quest started, the accept text; else the
// "no accept" text; page 2 both), page 2 closes, page 10 (CH) shows the intro (page 1).
// Otherwise page 0 closes, page 3 pays (pay step 1, the day stored, saved, slot 65 with 0);
// then the menu closed, COMMON_END after a pay (m_dw48C) and the spots. The binary returns void:
// eax is the last call's result here (0 on the paths that end on a test).
template <class TQuest>
INT_PTR CQPotion5<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    const sQPotion5Text& t = Text();
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (!pPlayer->GetQuestAchievementCount(m_dwID))
            {
                if (t.pszFirstAnswer)
                {
                    pMenu->m_dwPage = 10;
                    const char* pszAnswer = t.pszFirstAnswer;
                    return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszFirst, &pszAnswer, 1,
                                                 dwHandler);
                }
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszFirst, &m_apszAnswer[1], 2,
                                             dwHandler);
            }
            pMenu->m_dwPage = 2;
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (wDay == pData->m_w06)
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszSameDay, &m_apszAnswer[0], 1,
                                             dwHandler);
            if (!CanGiveDailyItems(pPlayer))
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszNoSlot, &m_apszAnswer[0], 1,
                                             dwHandler);
            QuestScript::ShowMenu(pPlayer, m_dwID, t.pszGiven, &m_apszAnswer[0], 1, dwHandler);
            if (!GiveDailyItems(pPlayer))
                BSAssertFail();
            pData->m_w06 = wDay;
            return pPlayer->SaveQuestNow(m_dwID);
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
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszNoReward, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer) && m_pszTalkFail)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszCannotPay, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)t.pszReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        if (t.bPageBeforeReward2)
            pMenu->m_dwPage = 3;
        int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)t.pszReward2,
                                                dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    if (nKind == 1)
    {
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszNoAccept, &m_apszAnswer[0], 1,
                                             dwHandler);
            int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszAccept, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (pMenu->m_dwPage == 2)
        {
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        if (pMenu->m_dwPage == 10 && t.pszIntro)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, t.pszIntro, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        return 0;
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
            pPayData->m_w06 = (WORD)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 0))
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
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (group Q065): three of each daily item in test runs (AddItem_EXT test flag 1; the WORD
// result must be 1), then at least three free slots (the count written into the same DWORD).
template <class TQuest>
BOOL CQPotion5<TQuest>::CanGiveDailyItems(IGObj* pPlayer)
{
    const sQPotion5Text& t = Text();
    DWORD dwResult = 0;
    for (int i = 0; i < 3; ++i)
    {
        pPlayer->AddItem_EXT(0, t.apszGift[i], 3, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return FALSE;
    }
    return pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) >= 3;
}

// vf104 (group Q066): three of each daily item given; FALSE at the first failed AddItem_EXT.
template <class TQuest>
BOOL CQPotion5<TQuest>::GiveDailyItems(IGObj* pPlayer)
{
    const sQPotion5Text& t = Text();
    DWORD dwResult = 0;
    for (int i = 0; i < 3; ++i)
    {
        pPlayer->AddItem_EXT(0, t.apszGift[i], 3, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return FALSE;
    }
    return TRUE;
}
