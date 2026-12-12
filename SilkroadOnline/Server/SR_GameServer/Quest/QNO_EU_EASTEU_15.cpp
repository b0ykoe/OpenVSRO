#include "SR_GameServer/Quest/QNO_EU_EASTEU_15.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_15.cpp: the quest objects of this .obj.

// sub_8B0880 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_15", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_15, g_QNO_EU_EASTEU_15, "QNO_EU_EASTEU_15")

// vf55 (0x8B08F0; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_15::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 17;
    m_pCondition->m_nMinLevel = 7;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_GENERAL";
    m_vecMissionNPC.push_back(std::string("NPC_EU_GENERAL"));
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_EU_GENERAL";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_15";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_15_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_15_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_15_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_15_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_15_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_15_05";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_15_06";
    return LoadReward(m_dwID, 0) != 0;
}
