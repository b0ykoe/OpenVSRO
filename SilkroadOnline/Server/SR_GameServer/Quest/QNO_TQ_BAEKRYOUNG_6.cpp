#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_6.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::DialogChainTalk / ResetDialogQuest

// QNO_TQ_BAEKRYOUNG_6.cpp: the quest objects of this .obj.

// sub_8E1E70 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_6, g_QNO_TQ_BAEKRYOUNG_6, "QNO_TQ_BAEKRYOUNG_6")

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_BAEKRYOUNG_6's slots (C131 rest; chunk 133 rows). The texts are
// SN_TALK_QNO_TQ_BAEKRYEONG_6_* (sic, as in the binary).

// vf55 (0x8E1EE0). The stores in the binary's order; the six dialog missions (sub_872110,
// kind 6) by the binary's switch on the index (mission 1 has its own second text).
int CQNO_TQ_BAEKRYOUNG_6::SetupConfig()
{
    static const char* const s_apszNPC[6] =
    {
        "NPC_CH_KISAENG1", "NPC_CH_KISAENG2", "NPC_CH_KISAENG3", "NPC_CH_KISAENG4",
        "NPC_CH_KISAENG5", "NPC_CH_KISAENG6"
    };
    static const char* const s_apszContents[6] =
    {
        "SN_CON_QNO_TQ_BAEKRYOUNG_6_01", "SN_CON_QNO_TQ_BAEKRYOUNG_6_02",
        "SN_CON_QNO_TQ_BAEKRYOUNG_6_03", "SN_CON_QNO_TQ_BAEKRYOUNG_6_04",
        "SN_CON_QNO_TQ_BAEKRYOUNG_6_05", "SN_CON_QNO_TQ_BAEKRYOUNG_6_06"
    };
    static const char* const s_apszTalk[6] =
    {
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_05", "SN_TALK_QNO_TQ_BAEKRYEONG_6_09",
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_13", "SN_TALK_QNO_TQ_BAEKRYEONG_6_15",
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_17", "SN_TALK_QNO_TQ_BAEKRYEONG_6_19"
    };
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_5"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 7;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_BEGGARBOY";
    for (int n = 0; n < 6; ++n)
        m_pNPCList->m_apszNPC[n + 1] = s_apszNPC[n];
    for (int n = 0; n < 6; ++n)
        m_vecMissionNPC.push_back(std::string(s_apszNPC[n]));
    m_vecNPC2.push_back(std::string("NPC_CH_BEGGARBOY"));
    m_dw484 = 6;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission6* pMission = new sQuestMission6;
        pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pMission->m_dw04 = m_dwID;
        pMission->m_by08 = (BYTE)i;
        pMission->m_dw09 = QUEST_MISSION_DIALOG;
        if (i < 6)
        {
            pMission->m_dw15 = (DWORD_PTR)s_apszNPC[i];
            pMission->m_dw0D = (DWORD_PTR)s_apszContents[i];
            pMission->m_adw1E[0] = (DWORD_PTR)s_apszTalk[i];
            pMission->m_adw1E[1] = (DWORD_PTR)(i == 1 ? "SN_TALK_QNO_TQ_BAEKRYEONG_6_11"
                                                             : "SN_TALK_QNO_TQ_BAEKRYEONG_6_07");
        }
        m_vecMission.push_back(pMission);
    }
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_BEGGARBOY_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_KISAENG1_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_CH_KISAENG2_QS";
    m_adwTalkMenuTitle[3] = (DWORD_PTR)"SN_NPC_CH_KISAENG3_QS";
    m_adwTalkMenuTitle[4] = (DWORD_PTR)"SN_NPC_CH_KISAENG4_QS";
    m_adwTalkMenuTitle[5] = (DWORD_PTR)"SN_NPC_CH_KISAENG5_QS";
    m_adwTalkMenuTitle[6] = (DWORD_PTR)"SN_NPC_CH_KISAENG6_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_6_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_6_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_6_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_BAEKRYEONG_6_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_BAEKRYEONG_6_21";
    m_pszChatComplete = "SN_TALK_QNO_TQ_BAEKRYEONG_6_22";
    return LoadReward(m_dwID, 0) != 0;
}

// vf85 (0x8E2470; pNPC, event, kind, player): CQNO_CA_THIEF_2::OnMissionTalk's search and call
// with other text swaps (count 5: the first talk from the table; count 6: the second talk
// "_12" at mission 1, else "_08") and no item: counted, the count + 1, started, saved, the menu
// closed, the spots and slot 69 every time. 0 then; 1 when no dialog mission of the NPC exists
// (or no quest data).
int CQNO_TQ_BAEKRYOUNG_6::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 1;
    const char* apszNext[6] =
    {
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_06", "SN_TALK_QNO_TQ_BAEKRYEONG_6_10",
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_14", "SN_TALK_QNO_TQ_BAEKRYEONG_6_16",
        "SN_TALK_QNO_TQ_BAEKRYEONG_6_18", "SN_TALK_QNO_TQ_BAEKRYEONG_6_20"
    };
    unsigned int nMission = 0;
    std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
    sQuestMission6* pMission = NULL;
    for (;; ++it, ++nMission)
    {
        if (it == m_vecMissionHandler.end())
            return 1;
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DIALOG)
            continue;
        pMission = (sQuestMission6*)m_vecMission.at(nMission);
        if (!g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                             pNPC->GetCodeName()))
            break;
    }
    CMissionBase* pHandler = *it;
    if (pMenu->m_dwPage == 150)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    DWORD_PTR dwOldTalk = 0;
    DWORD_PTR dwOldSecond = 0;
    if (pData->m_w0C == 5)
    {
        dwOldTalk = pMission->m_adw1E[0];
        pMission->m_adw1E[0] = (DWORD_PTR)apszNext[pMission->m_by08];
    }
    else if (pData->m_w0C == 6)
    {
        dwOldSecond = pMission->m_adw1E[1];
        pMission->m_adw1E[1] = (DWORD_PTR)(pMission->m_by08 == 1
                                                      ? "SN_TALK_QNO_TQ_BAEKRYEONG_6_12"
                                                      : "SN_TALK_QNO_TQ_BAEKRYEONG_6_08");
    }
    pMission->m_dw19 = m_adwNPCHandler01[pMission->m_by08 + 1];
    int nDone = pHandler->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer);
    if (dwOldTalk)
        pMission->m_adw1E[0] = dwOldTalk;
    if (dwOldSecond)
        pMission->m_adw1E[1] = dwOldSecond;
    if (nDone)
    {
        ++pData->m_w0C;
        pData->m_bStarted = 1;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        return 0;
    }
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage != 10 && dwPage != 9 && dwPage != 40)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    return 0;
}

// vf22 (0x8E2740; pNPC, event, the answer kind, player): the proof is the dialog count 6.
INT_PTR CQNO_TQ_BAEKRYOUNG_6::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::DialogChainTalk(this, pNPC, nEvent, nKind, pPlayer, NULL, 6);
}

// sub_8FA980 (slot 29, folded; QNO_EU_HWAN_1_1.cpp by address).
INT_PTR CQNO_TQ_BAEKRYOUNG_6::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                        IGObj* /*pOther*/)
{
    return QuestScript::ResetDialogQuest(this, pPlayer, NULL);
}
