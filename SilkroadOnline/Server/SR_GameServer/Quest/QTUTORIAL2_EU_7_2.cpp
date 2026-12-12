#include "SR_GameServer/Quest/QTUTORIAL2_EU_7_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"

// QTUTORIAL2_EU_7_2.cpp: the quest objects of this .obj and CQTUTORIAL2_EU_7's slots (C137).

// sub_888320 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_EU_7", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_EU_7, g_QTUTORIAL2_EU_7, "QTUTORIAL2_EU_7")

// vf55 (0x888390; diffed with CQTUTORIAL2_CH_7's 0x8823F0): the previous step QTUTORIAL2_EU_6,
// country 1, level 1, the three NPCs (only the first in m_vecNPC2), the dialog mission at
// NPC_EU_ADVICE3 with the EU_1 texts, the menu titles per NPC, the progress text and a reward
// without exp. The stores are in the binary's order.
int CQTUTORIAL2_EU_7::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QTUTORIAL2_EU_6"));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_ADVICE";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_ADVICE2";
    m_pNPCList->m_apszNPC[2] = "NPC_EU_ADVICE3";
    m_vecNPC2.push_back(std::string("NPC_EU_ADVICE"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QTUTORIAL2_EU_1";
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_ADVICE3";
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_EU_1_05";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_EU_1_06";
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_ADVICE_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_ADVICE2_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_EU_ADVICE3_QS";
    m_pszTalkProgress = "SN_TALK_QTUTORIAL2_EU_7_01";
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 0;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}

// vf71 (0x888640; diffed with CQTUTORIAL2_EU_1's 0x882C10: one more NPC test).
int CQTUTORIAL2_EU_7::CanStart(IGObj* pPlayer, IGObj* pNPC, int bTimerFree)
{
    return CanStartTutorial2(pPlayer, pNPC, bTimerFree, 3);
}
