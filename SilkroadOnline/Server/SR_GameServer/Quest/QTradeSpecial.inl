// QTradeSpecial.inl: the members of CQTradeSpecial<TQuest> (QTradeSpecial.h), included by the five
// QNO_TRADE_*_SPECIAL*_1.cpp files, which instantiate it for their class (C135). The addresses
// are in QTradeSpecial.h.

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::GetMenuContext, GetQuestData

// vf55. The stores in the binary's order: level, job 1 (equal), two NPCs, the deliver mission
// (kind 3: ITEM_01 to the second NPC, ITEM_02 given, the talks _09 .. _11) and 20 kills of the
// monster (kind 2, mission index 1); two reward choices.
template <class TQuest>
int CQTradeSpecial<TQuest>::SetupConfig()
{
    const sQTradeSpecialText& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_nMinLevel = t.nMinLevel;
    m_pCondition->m_dwFlags |= 0x1000;
    m_pCondition->m_byJob = 1;
    m_pCondition->m_bJobEqual = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = t.pszFirstNPC;
    m_pNPCList->m_apszNPC[1] = t.pszSecondNPC;
    m_vecMissionNPC.push_back(std::string(t.pszSecondNPC));
    m_vecNPC2.push_back(std::string(t.pszFirstNPC));
    m_dw484 = 2;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)t.pszSecondNPC;
    pDeliver->m_dw0D = (DWORD_PTR)t.apszContents[0];
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)t.apszItem[0];
    pDeliver->m_by6A = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)t.apszItem[1];
    pDeliver->m_adwC0[0] = (DWORD_PTR)t.apszTalk[9];
    pDeliver->m_adwC0[1] = (DWORD_PTR)t.apszTalk[10];
    pDeliver->m_adwC0[2] = (DWORD_PTR)t.apszTalk[11];
    m_vecMission.push_back(pDeliver);
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 1;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)t.apszContents[1];
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)t.pszMob;
    pKill->m_dw149 = 20;
    m_vecMission.push_back(pKill);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)t.pszFirstTitle;
    if (t.bAM)
        m_dwTalkMenuTitle = (DWORD_PTR)t.pszFirstTitle;
    m_adwTalkMenuTitle[1] = (DWORD_PTR)t.pszSecondTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[3];
    m_pszTalkCannot = t.apszTalk[4];
    m_pszTalkFail = t.apszTalk[7];
    m_pszTalkReward = t.apszTalk[12];
    m_pszChatComplete = t.apszTalk[13];
    return LoadReward(m_dwID, 0) != 0;
}

// vf70 (from the asm: IDA lost the register arguments; player, NPC). CBasicQuest::UpdateSpots'
// shape: status 4 (read once): the start conditions (CanStart with 1, the level grade of
// m_nMinLevel, not 4) or the quest's spots are removed; the first NPC gets mark 1 (not by
// level); another NPC (not NULL) gets 3 with a reward. Running (1, 7, 8; each status read by
// its own call) without an NPC: the spots removed. At the first NPC: 3 with a reward, else 2;
// at the second NPC the spot of m_apNPC[1] (not NULL-checked, as in the binary): 1 while the
// player holds ITEM_01, else 2; another NPC nothing. Dropped (6) without m_bRetryAfterDrop:
// status 4 (1, 1), saved, then mark 1 at the first NPC when the start conditions hold, else the
// spots removed. Not ready: eax is not set (0 here). eax: the last call's, the first NPC when
// pNPC is NULL or the first NPC, HasReward's 0, or CompareText's result at another NPC.
template <class TQuest>
INT_PTR CQTradeSpecial<TQuest>::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;   // eax not set
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_nMinLevel);
        if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4)
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        IGObj* pFirst = m_apNPC[0];
        if (pFirst && pFirst == pNPC)
            return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, 1, 1);
        if (!pNPC || pFirst == pNPC)
            return (INT_PTR)pFirst;
        if (!HasReward(pPlayer))
            return 0;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7 &&
        pPlayer->GetQuestStatus(m_dwID) != 8)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
        {
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(m_dwID);
            int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                           (BYTE)m_pCondition->m_nMinLevel);
            if (CanStart(pPlayer, pNPC, 1) && nGrade != 4 && m_apNPC[0])
            {
                IGObj* pFirst = m_apNPC[0];
                return pPlayer->RegisterSpot_Object(m_dwID, pFirst->GetGameID(), 1, 1, 1);
            }
        }
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    }
    if (!pNPC)
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    if (HasReward(pPlayer))
    {
        if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
            return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    else if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
    {
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
    }
    int nResult = g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[1]);
    if (nResult)
        return nResult;
    // The first argument is CompareText's 0 (eax, pushed by the binary).
    int nItems = pPlayer->InquireSameItem(0, (DWORD_PTR)Text().apszItem[0], 2, (DWORD)-1, 1);
    IGObj* pSecond = m_apNPC[1];
    return pPlayer->RegisterSpot_Object(m_dwID, pSecond->GetGameID(), 1,
                                        (unsigned int)nItems > 0 ? 1 : 2, 1);
}

// CH sub_8CB8A0 (player, NPC, the answer kind; the quest in esi). The quest data is read once.
// Kind 0: status 4 the progress page 1 (two answers); running: a quest not started yet is
// marked started, the menu closed and the spots updated; else with the missions done the pay
// step 1 is saved and, when the quest can pay, the reward window (page 3), or "_08" (page 0);
// missions open: "_04" / "_05" / "_06" by the reward key bits 1 / 2 (page 0); status 2 the
// reward window (page 3). Kind 1: the spots. Kind 2, status 4: page 1 with the answer 5 (AM:
// a free inventory slot first, else "_11") gives the mission items (1), prepares the quest
// data and starts it with the accept text; another answer the no-reward text; page 2 closes
// and updates the spots. Kind 2 otherwise: page 3 pays (step 1, slot 65 with 1; the logs as in
// the item quests); then the menu closes, COMMON_END after a pay (m_dw48C) and the
// spots. The binary returns int: eax is the last call's result (the status / kind / page
// values it leaves otherwise, with comments).
template <class TQuest>
INT_PTR CQTradeSpecial<TQuest>::TalkFirstNPC(IGObj* pPlayer, IGObj* pNPC, int nKind)
{
    const sQTradeSpecialText& t = Text();
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pContext->m_dwPage = 1;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                                     (DWORD_PTR)&m_apszAnswer[1], 2, m_adwNPCHandler01[0], 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (HasReward(pPlayer))
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                            m_adwNPCHandler01[0]);
                    pContext->m_dwPage = 3;
                    return nResult;
                }
                pContext->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)t.apszTalk[8],
                                         (DWORD_PTR)&m_apszAnswer[0], 1, m_adwNPCHandler01[0], 0, 0);
            }
            const char* pszText;
            if (pData->m_byRewardKey & 1)
                pszText = t.apszTalk[4];
            else if (pData->m_byRewardKey & 2)
                pszText = t.apszTalk[5];
            else
                pszText = t.apszTalk[6];
            pContext->m_dwPage = 0;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)pszText,
                                     (DWORD_PTR)&m_apszAnswer[0], 1, m_adwNPCHandler01[0], 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;       // eax: the status (its low byte)
        pContext->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                         m_adwNPCHandler01[0]);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return nKind - 2;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pContext->m_dwPage == 1)
        {
            int nAnswer = (int)pContext->m_dwResponse - 5;
            pContext->m_dwPage = 2;
            if (nAnswer)
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkNoReward,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, m_adwNPCHandler01[0],
                                         0, 0);
            if (t.bAM)
            {
                DWORD dwSlot = 0;
                if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
                    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)t.apszTalk[11],
                                             (DWORD_PTR)&m_apszAnswer[0], 1,
                                             m_adwNPCHandler01[0], 0, 0);
            }
            BYTE byGiven = GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0], 1);
            if (byGiven != 1)
                return byGiven;     // eax: GiveMissionItems' (its low byte)
            int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            StartQuest(pPlayer);
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                                     (DWORD_PTR)&m_apszAnswer[0], 1, m_adwNPCHandler01[0], 0, 0);
        }
        if (pContext->m_dwPage != 2)
            return (int)pContext->m_dwPage - 2;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    BOOL bPaid = FALSE;
    if (pContext->m_dwPage == 3)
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
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}
