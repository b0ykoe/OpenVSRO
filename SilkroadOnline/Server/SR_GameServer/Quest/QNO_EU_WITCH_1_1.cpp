#include "SR_GameServer/Quest/QNO_EU_WITCH_1_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_WITCH_1_1.cpp: the quest objects of this .obj.

// sub_8C00D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_WITCH_1_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_WITCH_1_1, g_QNO_EU_WITCH_1_1, "QNO_EU_WITCH_1_1")

// vf55 (0x8C0140; C141). The stores in the binary's order.
int CQNO_EU_WITCH_1_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_WITCH_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 25;
    m_pCondition->m_nMinLevel = 14;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_GENERAL";
    m_vecMissionNPC.push_back(std::string("NPC_EU_GENERAL"));
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_EU_GENERAL";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_WITCH_1_1";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 60;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_EU_WITCH_1_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_EU_WITCH_1_1_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_WITCH_1_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_WITCH_1_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_WITCH_1_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_WITCH_1_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_WITCH_1_1_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_WITCH_1_1_07";
    m_pszChatDeliver = "SN_TALK_QNO_EU_WITCH_1_1_08";
    return LoadReward(m_dwID, 0) != 0;
}
