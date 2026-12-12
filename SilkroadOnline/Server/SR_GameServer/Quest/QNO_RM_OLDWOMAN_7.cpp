#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_7.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_RM_OLDWOMAN_7.cpp: the quest objects of this .obj.

// sub_8A44C0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_7", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_7, g_QNO_RM_OLDWOMAN_7, "QNO_RM_OLDWOMAN_7")

// vf55 (0x8A4530; C141). The stores in the binary's order.
int CQNO_RM_OLDWOMAN_7::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_6"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 89;
    m_pCondition->m_nMinLevel = 79;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_SLAVE2";
    m_pNPCList->m_apszNPC[1] = "NPC_RM_OLDWOMAN";
    m_vecMissionNPC.push_back(std::string("NPC_RM_OLDWOMAN"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_RM_OLDWOMAN";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_7";
    pDeliver->m_by110 = 1;
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_RM_OLDWOMAN_7_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_7_10";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_7_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_7_08";
    pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_7_08";
    pDeliver->m_byBF = 1;
    pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_7_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_RM_OLDWOMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_7_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_7_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_7_03";
    m_pszTalkFail = "SN_TALK_QNO_RM_OLDWOMAN_7_05";
    m_pszTalkCannot = "SN_TALK_QNO_RM_OLDWOMAN_7_04";
    m_pszChatDeliver = "SN_TALK_QNO_RM_OLDWOMAN_7_09";
    return LoadReward(m_dwID, 0) != 0;
}
