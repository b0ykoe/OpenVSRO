#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, GetMenuContext

// QNO_RM_OLDWOMAN_4.cpp: the quest objects of this .obj.

// sub_89F060 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_4, g_QNO_RM_OLDWOMAN_4, "QNO_RM_OLDWOMAN_4")

// ---------------------------------------------------------------------------------------------
// CQNO_RM_OLDWOMAN_4's slots (C134).

namespace
{
const char* const s_pszOldwoman4OK = "SN_TALK_COMMON_OK";
}  // namespace

// vf55 (0x89F0D0). The stores in the binary's order; the three dialog missions in a loop over
// m_dw484 (3).
int CQNO_RM_OLDWOMAN_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 89;
    m_pCondition->m_nMinLevel = 79;
    m_pCondition->m_dwFlags |= 0x1000;
    m_pCondition->m_byJob = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 4;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_VILLAGECHIEF";
    m_pNPCList->m_apszNPC[1] = "NPC_RM_SLAVE2";
    m_pNPCList->m_apszNPC[2] = "NPC_RM_SLAVE1";
    m_pNPCList->m_apszNPC[3] = "NPC_RM_SLAVE3";
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE2"));
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE1"));
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE3"));
    m_dw484 = 3;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission6* pDialog = new sQuestMission6;
        pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pDialog->m_by08 = (BYTE)i;
        pDialog->m_dw04 = m_dwID;
        pDialog->m_dw09 = QUEST_MISSION_DIALOG;
        if (i == 0)
        {
            pDialog->m_by6A = 1;
            pDialog->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE2";
            pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_4_09";
            pDialog->m_dw6B = 1;
        }
        else if (i == 1)
        {
            pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_4_05";
            pDialog->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_4_06";
            pDialog->m_dw6B = 0;
            pDialog->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE1";
        }
        else
        {
            pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_4_07";
            pDialog->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_4_08";
            pDialog->m_dw6B = 0;
            pDialog->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE3";
        }
        pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_4";
        m_vecMission.push_back(pDialog);
    }
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_VILLAGECHIEF_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_RM_SLAVE1_QS";
    m_adwTalkMenuTitle[3] = (DWORD_PTR)"SN_NPC_RM_SLAVE3_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_OLDWOMAN_4_04";
    m_pszChatDeliver = "SN_TALK_QNO_RM_OLDWOMAN_4_10";
    return LoadReward(m_dwID, 1) != 0;
}

// vf22 (0x89F470; pNPC, event, the answer kind, player). CBasicQuest::OnEvent01 without the
// script talk and without the real-time repeat test (0x100000): the NPC's index (the count
// when none matches, CompareStringA 0x400 / 0x10001) picks the handler; the mission talks
// (slot 85) first. Kind 0: status 4 the repeat text (page 2) when the repeat count is used up,
// the progress (or counted accept) text with ACCEPT / DENY (page 1) when the party condition
// holds, else the party text (page 2); running: with a reward the pay step 1, saved, and the
// reward text as a menu with REWARD (page 3) when CanPayQuest passes, else the fail text (page
// 0); without one the "cannot" text (page 0); status 2 the reward menu (page 3). Kind 1: the
// spots. Kind 2: as CBasicQuest. The binary returns void: eax is the last call's result here
// (0 on the paths that end on a test).
INT_PTR CQNO_RM_OLDWOMAN_4::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    int nNPC = 0;
    if (m_pNPCList->m_nCount > 0)
        nNPC = FindNPCIndex(pNPC);
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[nNPC];
    if (nKind == 0)
    {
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
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1],
                                             2, dwHandler);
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
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nResult = QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5],
                                                1, dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1,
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
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
        BYTE byKinds = GetMissionKinds(pPlayer);
        BYTE byDeliver = byKinds & 1;
        if ((byKinds & 1) || (byKinds & 0xA))
        {
            BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0],
                                             byKinds);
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
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                     dwHandler);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 2:
        if (m_pszChatDeliver)
            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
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

// vf85 (0x89FA50; pNPC, event, kind, player). 0 when the NPC is none of the quest's (the
// CompareStringA 0x400 / 0x10001 loop). The first dialog mission (kind 6; vector::at checks)
// of the NPC (CompareText) gets the NPC's handler (m_adwNPCHandler01[m_by08 + 1] into m_dw19)
// and slot 103. Not done: the menu closed and the spots unless the page is 9, 10 or 40. Done:
// the paying mission (m_by6A 1) sets the pay step 1, saves and pays (slot 65 with 1; COMMON_END,
// the menu closed, the spots; a failure is logged); another marks the data started (1), saves,
// closes the menu, the spots and slot 69 (0, 1). 0 after a dialog mission, 1 when none of the
// NPC was found. The quest data is not NULL-checked.
int CQNO_RM_OLDWOMAN_4::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (m_pNPCList->m_nCount <= 0 || FindNPCIndex(pNPC) >= m_pNPCList->m_nCount)
        return 0;
    int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DIALOG)
            continue;
        sQuestMission6* pMission = (sQuestMission6*)m_vecMission.at(nMission);
        if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                            pNPC->GetCodeName()))
            continue;
        pMission->m_dw19 = m_adwNPCHandler01[pMission->m_by08 + 1];
        if (!OnDialogMission(pMission, pNPC, nEvent, nKind, pPlayer))
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage != 10 && dwPage != 9 && dwPage != 40)
            {
                pPlayer->TerminateMenu();
                UpdateSpots(pPlayer, pNPC);
            }
            return 0;
        }
        if (pMission->m_by6A == 1)
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
            {
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                pPlayer->TerminateMenu();
                UpdateSpots(pPlayer, pNPC);
                return 0;
            }
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            return 0;
        }
        pData->m_bStarted = 1;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        return 0;
    }
    return 1;
}

// vf103 (0x89FDA0; the mission, pNPC, event, kind, player). Closed (status 4), without quest
// data or at another NPC (CompareText with m_dw15): 0. Kind 0: the mission's bit not set the
// not-ready text m_adw1E[1] with OK (page 9); set: page 10 and the first page m_adw1E[0] as a
// menu (pages m_by1D: page 40, the page counter 1, the answers from m_adw1E[10]) or, without
// pages, the reward window of this quest's ID. Kind 2: page 40 the next page (the last one,
// m_adw1E[1 + n] with OK, sets page 10; a counter beyond m_by1D asserts); page 10 the mission
// done: page 20, the data marked 2, the bit cleared, saved, and for mission 0 slot 69; 1.
// Another page: 21. 0 otherwise.
int CQNO_RM_OLDWOMAN_4::OnDialogMission(sQuestMission6* pMission, IGObj* pNPC, int /*nEvent*/,
                                        int nKind, IGObj* pPlayer)
{
    if (pPlayer->GetQuestStatus(pMission->m_dw04) == 4)
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, pMission->m_dw04);
    if (!pData)
        return 0;
    if (pMission->GetServer()->CompareText(pNPC->GetCodeName(),
                                           (const char*)pMission->m_dw15))
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    BYTE byBit = (BYTE)(1 << pMission->m_by08);
    if (nKind == 0)
    {
        if (!(byBit & pData->m_byMissionMask))
        {
            pMenu->m_dwPage = 9;
            const char* pszOK = s_pszOldwoman4OK;
            pPlayer->ShowMenu(pMission->m_dw04, 4, pMission->m_adw1E[1], (DWORD_PTR)&pszOK,
                              1, pMission->m_dw19, 0, 0);
            return 0;
        }
        pMenu->m_dwPage = 10;
        if (pMission->m_by1D)
        {
            pMenu->m_dwPage = 40;
            pMenu->m_by00 = 1;
            pPlayer->ShowMenu(0, 4, pMission->m_adw1E[0], (DWORD_PTR)&pMission->m_adw1E[10],
                              1, pMission->m_dw19, 0, 0);
        }
        else
        {
            pPlayer->ShowRewardWindow(m_dwID, 4, pMission->m_adw1E[0], pMission->m_dw19);
        }
        return 0;
    }
    if (nKind != 2)
        return 0;
    if (pMenu->m_dwPage == 40)
    {
        BYTE byPage = pMenu->m_by00;
        if (byPage == pMission->m_by1D)
        {
            pMenu->m_dwPage = 10;
            const char* pszOK = s_pszOldwoman4OK;
            pPlayer->ShowMenu(0, 4, pMission->m_adw1E[1 + byPage], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
        if (byPage >= pMission->m_by1D)
        {
            BSAssertFail();
            return 0;
        }
        ++byPage;
        pMenu->m_by00 = byPage;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(0, 4, pMission->m_adw1E[byPage],
                          (DWORD_PTR)&pMission->m_adw1E[9 + byPage], 1, pMission->m_dw19,
                          0, 0);
        return 0;
    }
    if (pMenu->m_dwPage != 10)
    {
        pMenu->m_dwPage = 21;
        return 0;
    }
    pMenu->m_dwPage = 20;
    pData->m_bStarted = 2;
    pData->m_byMissionMask &= (BYTE)~(1 << pMission->m_by08);
    pPlayer->SaveQuestNow(pMission->m_dw04);
    if (!pMission->m_by08)
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    return 1;
}
