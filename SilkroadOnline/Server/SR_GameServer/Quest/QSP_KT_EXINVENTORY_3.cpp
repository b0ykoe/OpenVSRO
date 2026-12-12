#include "SR_GameServer/Quest/QSP_KT_EXINVENTORY_3.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu

// QSP_KT_EXINVENTORY_3.cpp: the quest object of QSP_KT_EXINVENTORY_3.

// sub_8CF5A0 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class. The binary registers no destructor for the object.
CQSP_KT_EXINVENTORY_3 g_QSP_KT_EXINVENTORY_3("QSP_KT_EXINVENTORY_3");

// vf55 (0x8CF610; C139 porter). The stores in the binary's order: one of the two earlier
// extra-inventory quests achieved, level 60 (party level 60), the country 3, the NPC, the gather
// mission (drop ratio 10), the texts, then the reward (slot 95 with 0).
int CQSP_KT_EXINVENTORY_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecAnyPreQuest.push_back(std::string("QSP_WC_EXINVENTORY_2"));
    m_vecAnyPreQuest.push_back(std::string("QSP_CA_EXINVENTORY_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 60;
    m_pCondition->m_nMinLevel = 60;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 3;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_KT_ACCESSORY";
    m_vecNPC2.push_back(std::string("NPC_KT_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 10.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_KT_ACCESSORY";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QSP_KT_EXINVENTORY_3";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_KK_GWHITESPIDER";
    pGather->m_nItemNeed = 30;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QSP_KT_EXINVENTORY_3_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_KT_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QSP_KT_EXINVENTORY_3_01";
    m_pszTalkAccept = "SN_TALK_QSP_KT_EXINVENTORY_3_02";
    m_pszTalkNoReward = "SN_TALK_QSP_KT_EXINVENTORY_3_03";
    m_pszTalkCannot = "SN_TALK_QSP_KT_EXINVENTORY_3_04";
    m_pszTalkReward = "SN_TALK_QSP_KT_EXINVENTORY_3_06";
    m_pszChatComplete = "SN_TALK_QSP_KT_EXINVENTORY_3_07";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8CF8F0; C139 porter, from the asm: IDA lost the arguments). CBasicQuest::OnEvent01
// without the script, the NPC index (handler 0 always) and the daily-count test, plus the gold:
// running (1 / 7 / 8) with a reward, a player with less than 10000 gold (slot 90 below 0) gets
// "_05" (page 0) before the pay step is set; a paid reward (page 3, slot 65) takes 10000 gold
// (slot 91 with -10000, 1, 1, 1) and backs the data up (slot 157 with 128). Pages 0 and 2 close
// the menu and update the spots twice (the case body, then the common tail). The quest data
// read at the start is not NULL-checked (as in the binary). The binary returns void: eax is the
// last call's result here (0 where it ends on a test).
INT_PTR CQSP_KT_EXINVENTORY_3::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (pMenu->m_dwPage == 1)
            {
                DWORD dwResponse = pMenu->m_dwResponse;
                pMenu->m_dwPage = 2;
                if (dwResponse != 5)
                    return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward,
                                                 &m_apszAnswer[0], 1, dwHandler);
                BYTE byKinds = GetMissionKinds(pPlayer);
                BYTE byDeliver = byKinds & 1;
                if ((byKinds & 1) || (byKinds & 0xA))
                {
                    BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds);
                    if (byResult == 1)
                    {
                        if (byDeliver && m_pszChatDeliver)
                            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
                    }
                    else if (byResult == 2)
                    {
                        return 0;
                    }
                }
                if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                    return 0;
                StartQuest(pPlayer);
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                             dwHandler);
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
        case 2:
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            break;
        case 3:
        {
            sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
            if (!pPayData)
            {
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                break;
            }
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
            {
                bPaid = TRUE;
                pPlayer->OffsetGold(-10000, 1, 1, 1);
                pPlayer->BackupData(128, 0);
            }
            else
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            break;
        }
        default:
            break;
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2,
                                         dwHandler);
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                     dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (pPlayer->CompareGold(10000) < 0)
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QSP_KT_EXINVENTORY_3_05",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!CanPayQuest(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
}
