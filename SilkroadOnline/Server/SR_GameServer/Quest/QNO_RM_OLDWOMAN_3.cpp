#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_RM_OLDWOMAN_3.cpp: the quest objects of this .obj.

// sub_89ECA0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_3, g_QNO_RM_OLDWOMAN_3, "QNO_RM_OLDWOMAN_3")

// vf55 (0x89ED10; C141). The stores in the binary's order.
int CQNO_RM_OLDWOMAN_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 89;
    m_pCondition->m_nMinLevel = 79;
    m_pCondition->m_dwFlags |= 0x1000;
    m_pCondition->m_byJob = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_VILLAGECHIEF";
    m_pNPCList->m_apszNPC[1] = "NPC_KT_MINISTER";
    m_vecMissionNPC.push_back(std::string("NPC_KT_MINISTER"));
    m_vecNPC2.push_back(std::string("NPC_RM_VILLAGECHIEF"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_KT_MINISTER";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_3_01";
    pDialog->m_by1D = 2;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_05";
    pDialog->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_10";
    pDialog->m_adw1E[2] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_07";
    pDialog->m_adw1E[3] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_09";
    pDialog->m_adw1E[10] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_06";
    pDialog->m_adw1E[11] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_3_08";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_VILLAGECHIEF_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_KT_MINISTER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_3_03";
    m_pszChatDeliver = "SN_TALK_QNO_RM_OLDWOMAN_3_12";
    m_pszTalkCannot = "SN_TALK_QNO_RM_OLDWOMAN_3_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_OLDWOMAN_3_11";
    m_pszChatComplete = "SN_TALK_QNO_RM_OLDWOMAN_3_13";
    return LoadReward(m_dwID, 0) != 0;
}
