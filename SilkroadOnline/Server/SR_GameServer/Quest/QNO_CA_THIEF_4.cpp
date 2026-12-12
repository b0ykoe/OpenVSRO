#include "SR_GameServer/Quest/QNO_CA_THIEF_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CA_THIEF_4.cpp: the quest objects of this .obj.

// sub_8C5AA0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_THIEF_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_THIEF_4, g_QNO_CA_THIEF_4, "QNO_CA_THIEF_4")

// vf55 (0x8C5B10; C141). The stores in the binary's order.
int CQNO_CA_THIEF_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_THIEF_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 32;
    m_pCondition->m_nMinLevel = 21;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    m_pNPCList->m_apszNPC[1] = "NPC_CA_SPECIAL";
    m_vecMissionNPC.push_back(std::string("NPC_CA_SPECIAL"));
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CA_SPECIAL";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_THIEF_4";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CA_THIEF_2_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_byBF = 3;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_06";
    pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_08";
    pDeliver->m_adwC0[4] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_10";
    pDeliver->m_adwC0[5] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_12";
    pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_07";
    pDeliver->m_adwC0[11] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_09";
    pDeliver->m_adwC0[12] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_4_11";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_HUNTER_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_SPECIAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_THIEF_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_THIEF_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_THIEF_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_THIEF_4_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_THIEF_4_05";
    m_pszChatDeliver = "SN_TALK_QNO_CA_THIEF_4_13";
    return LoadReward(m_dwID, 0) != 0;
}
