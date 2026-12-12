#include "SR_GameServer/Quest/QNO_WC_PRIEST1_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_WC_PRIEST1_1.cpp: the quest objects of this .obj.

// sub_898050 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_PRIEST1_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_PRIEST1_1, g_QNO_WC_PRIEST1_1, "QNO_WC_PRIEST1_1")

// vf55 (0x8980C0; C141). The stores in the binary's order.
int CQNO_WC_PRIEST1_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 21;
    m_pCondition->m_nMinLevel = 11;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_PRIEST1";
    m_vecNPC2.push_back(std::string("NPC_WC_PRIEST1"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_PRIEST1_1";
    pKill->m_nMonsterCount = 2;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_WC_HYUNGNO";
    pKill->m_adwMonster[1] = (DWORD_PTR)"MOB_WC_HYUNGNO_CLON";
    pKill->m_dw149 = 30;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_WC_PRIEST1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_WC_PRIEST1_2";
    m_pszTalkAccept = "SN_TALK_QNO_WC_PRIEST1_3";
    m_pszTalkNoReward = "SN_TALK_QNO_WC_PRIEST1_4";
    m_pszTalkCannot = "SN_TALK_QNO_WC_PRIEST1_5";
    m_pszTalkReward = "SN_TALK_QNO_WC_PRIEST1_6";
    m_pszChatComplete = "SN_TALK_QNO_WC_PRIEST1_7";
    return LoadReward(m_dwID, 0) != 0;
}
