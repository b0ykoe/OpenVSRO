#include "SR_GameServer/Quest/QNO_CH_HWAN_2_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_HWAN_2_2.cpp: the quest objects of this .obj.

// sub_9028D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_HWAN_2_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_HWAN_2_2, g_QNO_CH_HWAN_2_2, "QNO_CH_HWAN_2_2")

// vf55 (0x902940; C141). The stores in the binary's order.
int CQNO_CH_HWAN_2_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_HWAN_2_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_SHAMAN";
    m_vecMissionNPC.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_CH_SHAMAN";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_HWAN_2_2";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_CH_HWAN_2_2_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_HWAN_2_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_HWAN_2_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_HWAN_2_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_CH_HWAN_2_2_04";
    m_pszChatDeliver = "SN_TALK_QNO_CH_HWAN_2_2_06";
    return LoadReward(m_dwID, 0) != 0;
}
