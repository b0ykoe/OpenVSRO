// QTutorial2Step4.inl (C134): the members of CQTutorial2Step4<TQuest> (QTutorial2Step4.h),
// included by QTUTORIAL2_CH_4.cpp and QTUTORIAL2_EU_4.cpp, which instantiate it for their class.
// The addresses: CH_4 / EU_4 slot 22 0x880EC0 / 0x8871D0, 55 0x880900 / 0x886C10 (diffed: only
// the texts, the NPCs, the monster and the country differ). The step 3 helpers
// (TutorialQuestData, ShowTutorialMenu) come with QTutorial2Step3.inl.

#include "SR_GameServer/Quest/QTutorial2Step3.inl"

// vf22 (pNPC, event, the answer kind, player; checked in the asm: IDA lost the menu arguments
// and the armour type call). Differences to CBasicQuest::OnEvent01: no script function, no
// repeat flag test; a running quest needs an equipped armour (GetCurArmorType) for the reward
// page ("_10" else); the accepted page (status 4, page 3) prepares the next step and raises
// its event 5; a paid quest shows the next step's "_01" page (page 3). eax: the last call's
// result (0 where the binary ends on a test).
template <class TQuest>
INT_PTR CQTutorial2Step4<TQuest>::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    int nNPC = 0;
    for (; nNPC < m_pNPCList->m_nCount; ++nNPC)
    {
        const char* pszName = m_pNPCList->m_apszNPC[nNPC];
        const char* pszCode = pNPC->GetCodeName();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, lstrlenA(pszCode),
                           pszName, lstrlenA(pszName)) == CSTR_EQUAL)
            break;
    }
    DWORD_PTR dwHandler = m_adwNPCHandler01[nNPC];
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = TutorialQuestData(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            switch (pMenu->m_dwPage)
            {
            case 1:
            {
                DWORD dwResponse = pMenu->m_dwResponse;
                pMenu->m_dwPage = 2;
                if (dwResponse != 5)
                    return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                            dwHandler);
                // the binary keeps the slot count and both item results in one stack slot
                DWORD dwResult = 0;
                if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult) < 2)
                    return ShowTutorialMenu(pPlayer, m_dwID, Text().apszTalk[8], &m_apszAnswer[0], 1,
                                            dwHandler);
                pPlayer->AddItem_EXT(0, "ITEM_ETC_HP_POTION_01", 20, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
                pPlayer->AddItem_EXT(0, "ITEM_ETC_MP_POTION_01", 20, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
                int nPrepared = pPlayer->PrepareQuestData(m_dwID, 0, 0);
                if (nPrepared != 1)
                    return nPrepared;
                StartQuest(pPlayer);
                return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                        dwHandler);
            }
            case 3:
            {
                DWORD dwNext = g_pEventGameServer->GetQuestIDByCodeName(Text().pszNextQuest);
                if (pPlayer->PrepareQuestData(dwNext, 0, 0) == 1)
                    pPlayer->RaiseEvent(dwNext, 5, 0, (DWORD_PTR)pPlayer);
                pMenu->m_dwPage = 4;
                return ShowTutorialMenu(pPlayer, m_dwID, Text().apszNextTalk[2], &m_apszAnswer[0], 1,
                                        dwHandler);
            }
            case 2:
            case 4:
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            default:
                return 0;
            }
        }
        switch (pMenu->m_dwPage)
        {
        case 3:
        {
            sBasicQuestData* pPayData = TutorialQuestData(pPlayer, m_dwID);
            if (pPayData)
            {
                pPayData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (PayQuest(pPlayer, pNPC, 1))
                {
                    pMenu->m_dwPage = 3;
                    ShowTutorialMenu(pPlayer, m_dwID, Text().apszNextTalk[1], &m_apszAnswer[1], 1,
                                     dwHandler);
                    if (m_dw48C)
                        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                    return UpdateSpots(pPlayer, pNPC);
                }
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            else
            {
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        case 2:
            if (m_pszChatDeliver)
                pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
            // fall through
        case 0:
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            // fall through
        default:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
        return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
        pPlayer->GetQuestStatus(m_dwID) == 8)
    {
        if (!HasReward(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!CanPayQuest(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        if (!pPlayer->GetCurArmorType(0))
        {
            pMenu->m_dwPage = 0;
            return ShowTutorialMenu(pPlayer, m_dwID, Text().apszTalk[10], &m_apszAnswer[0], 1,
                                    dwHandler);
        }
        int nResult = ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1,
                                       dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// vf55 (CH_4 0x880900 / EU_4 0x886C10).
template <class TQuest>
int CQTutorial2Step4<TQuest>::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(Text().pszPreQuest));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = Text().byCountry;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = Text().pszNPC;
    m_vecNPC2.push_back(std::string(Text().pszNPC2));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)Text().pszContents;
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)Text().pszMonster;
    pKill->m_dw149 = 20;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)Text().pszTitle;
    m_pszTalkProgress = Text().apszTalk[1];
    m_pszTalkAccept = Text().apszTalk[2];
    m_pszTalkNoReward = Text().apszTalk[3];
    m_pszTalkCannot = Text().apszTalk[7];
    m_pszTalkFail = Text().apszTalk[9];
    m_pszTalkReward = Text().apszTalk[4];
    m_pszChatComplete = Text().apszTalk[6];
    m_pszChatDeliver = Text().apszTalk[5];
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 800;
    pReward->m_adw3B3[0] = 1;
    pReward->m_aadwSlotItem[0][0] = (DWORD_PTR)"ITEM_ETC_HP_POTION_02";
    pReward->m_adw38B[0] = 20;
    pReward->m_adw3B3[1] = 1;
    pReward->m_aadwSlotItem[1][0] = (DWORD_PTR)"ITEM_ETC_MP_POTION_02";
    pReward->m_adw38B[1] = 20;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}
