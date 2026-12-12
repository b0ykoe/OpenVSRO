#include "SR_GameServer/Quest/QNO_TQ_FINDTHIEF_1.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_TQ_FINDTHIEF_1.cpp: the quest object of QNO_TQ_FINDTHIEF_1.

// sub_8D08E0 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class. The binary registers no destructor for the object.
CQNO_TQ_FINDTHIEF_1 g_QNO_TQ_FINDTHIEF_1("QNO_TQ_FINDTHIEF_1");

// vf55 (0x8D0950; C141). The stores in the binary's order.
int CQNO_TQ_FINDTHIEF_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 85;
    m_pCondition->m_nMinLevel = 75;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_DOCTOR";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_SHAMAN";
    m_vecMissionNPC.push_back(std::string("NPC_CH_SHAMAN"));
    m_vecNPC2.push_back(std::string("NPC_CH_DOCTOR"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_SHAMAN";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_FINDTHIEF_1_01";
    pDeliver->m_by19 = 0;
    pDeliver->m_adw1A[0] = 0;
    pDeliver->m_adw42[0] = 0;
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_TQ_FINDTHIEF_1_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_TQ_FINDTHIEF_1_05";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_TQ_FINDTHIEF_1_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_TQ_FINDTHIEF_1_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_DOCTOR_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_FINDTHIEF_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_FINDTHIEF_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_FINDTHIEF_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_FINDTHIEF_1_04";
    m_pszChatDeliver = "SN_TALK_QNO_TQ_FINDTHIEF_1_09";
    m_pszTalkReward = "SN_TALK_QNO_TQ_FINDTHIEF_1_08";
    m_pszChatComplete = "SN_TALK_QNO_TQ_FINDTHIEF_1_10";
    return LoadReward(m_dwID, 0) != 0;
}
