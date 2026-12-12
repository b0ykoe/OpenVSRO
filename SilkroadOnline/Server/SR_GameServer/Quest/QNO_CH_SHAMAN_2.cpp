#include "SR_GameServer/Quest/QNO_CH_SHAMAN_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_SHAMAN_2.cpp: the quest objects of this .obj.

// sub_892150 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_SHAMAN_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_SHAMAN_2, g_QNO_CH_SHAMAN_2, "QNO_CH_SHAMAN_2")

// vf55 (0x8921C0; C141). The stores in the binary's order.
int CQNO_CH_SHAMAN_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_SHAMAN_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 10;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_INDIA";
    m_vecMissionNPC.push_back(std::string("NPC_CH_INDIA"));
    m_vecNPC2.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_INDIA";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_SHAMAN_2";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CH_SHAMAN_1";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_CH_SHAMAN_2_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CH_SHAMAN_2_07";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CH_SHAMAN_2_08";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_INDIA_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_SHAMAN_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_SHAMAN_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_SHAMAN_2_03";
    m_pszTalkFail = "SN_TALK_QNO_CH_SHAMAN_2_05";
    m_pszTalkCannot = "SN_TALK_QNO_CH_SHAMAN_2_04";
    m_pszTalkReward = "SN_TALK_QNO_CH_SHAMAN_2_09";
    m_pszChatComplete = "SN_TALK_QNO_CH_SHAMAN_2_11";
    return LoadReward(m_dwID, 0) != 0;
}
