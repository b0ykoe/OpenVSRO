#include "SR_GameServer/Quest/QNO_CA_GORIA_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CA_GORIA_3.cpp: the quest objects of this .obj.

// sub_8C0B00 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_GORIA_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_GORIA_3, g_QNO_CA_GORIA_3, "QNO_CA_GORIA_3")

// vf55 (0x8C0B70; C141). The stores in the binary's order.
int CQNO_CA_GORIA_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_GORIA_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 40;
    m_pCondition->m_nMinLevel = 29;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    m_pNPCList->m_apszNPC[1] = "NPC_CA_SOLDIER_EA1";
    m_vecMissionNPC.push_back(std::string("NPC_CA_SOLDIER_EA1"));
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_CA_SOLDIER_EA1";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_3";
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_CA_GORIA_3_05";
    pDialog->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_CA_GORIA_3_06";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_HUNTER_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_SOLDIER_EA1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_GORIA_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_GORIA_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_GORIA_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_GORIA_3_04";
    m_pszTalkReward = "SN_TALK_QNO_CA_GORIA_3_07";
    m_pszChatDeliver = "SN_TALK_QNO_CA_GORIA_3_08";
    m_pszChatComplete = "SN_TALK_QNO_CA_GORIA_3_09";
    return LoadReward(m_dwID, 0) != 0;
}
