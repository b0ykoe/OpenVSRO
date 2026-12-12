#include "SR_GameServer/Quest/QNO_EU_CONS_6.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_CONS_6.cpp: the quest object of QNO_EU_CONS_6.

// sub_8A9220 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class.
CQNO_EU_CONS_6 g_QNO_EU_CONS_6("QNO_EU_CONS_6");

// vf55 (0x8A9290; C141). The stores in the binary's order.
int CQNO_EU_CONS_6::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 7;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_SPECIAL";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_UNION1";
    m_vecMissionNPC.push_back(std::string("NPC_EU_UNION1"));
    m_vecNPC2.push_back(std::string("NPC_EU_SPECIAL"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_EU_UNION1";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_CONS_6";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_6_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_SPECIAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_UNION1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_CONS_6_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_CONS_6_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_CONS_6_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_CONS_6_04";
    m_pszChatDeliver = "SN_TALK_QNO_EU_CONS_6_06";
    return LoadReward(m_dwID, 0) != 0;
}
