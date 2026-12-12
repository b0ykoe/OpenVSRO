#include "SR_GameServer/Quest/QNO_EU_EASTEU_9.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_9.cpp: the quest objects of this .obj.

// sub_8AD320 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_9", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_9, g_QNO_EU_EASTEU_9, "QNO_EU_EASTEU_9")

// vf55 (0x8AD390; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_9::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 15;
    m_pCondition->m_nMinLevel = 5;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_HUNTER";
    m_vecMissionNPC.push_back(std::string("NPC_EU_HUNTER"));
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission6* pDialog = new sQuestMission6;
    pDialog->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDialog->m_dw04 = m_dwID;
    pDialog->m_by08 = 0;
    pDialog->m_dw09 = QUEST_MISSION_DIALOG;
    pDialog->m_dw15 = (DWORD_PTR)"NPC_EU_HUNTER";
    pDialog->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_9";
    pDialog->m_by6A = 1;
    pDialog->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_9_05";
    m_vecMission.push_back(pDialog);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_HUNTER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_9_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_9_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_9_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_9_04";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_9_06";
    return LoadReward(m_dwID, 0) != 0;
}
