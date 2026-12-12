#include "SR_GameServer/Quest/QNO_WC_SOLDIER_EA2_3.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_WC_SOLDIER_EA2_3.cpp: the quest object of QNO_WC_SOLDIER_EA2_3.

// sub_894C40 (the dynamic initializer, chunk 60): CBasicQuest::ctor with the code name, then the
// vftable of the class. Its atexit destructor (the stub before it) is the CBasicQuest one.
CQNO_WC_SOLDIER_EA2_3 g_QNO_WC_SOLDIER_EA2_3("QNO_WC_SOLDIER_EA2_3");

// vf55 (0x894CB0; C141). The stores in the binary's order.
int CQNO_WC_SOLDIER_EA2_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_SOLDIER_EA2_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 24;
    m_pCondition->m_nMinLevel = 13;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_SOLDIER_EA2";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_GENARAL";
    m_vecMissionNPC.push_back(std::string("NPC_CH_GENARAL"));
    m_vecNPC2.push_back(std::string("NPC_WC_SOLDIER_EA2"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_GENARAL";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_SOLDIER_EA2_3";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 2;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_WC_SOLDIER_EA2_3_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_EA2_3_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_WC_SOLDIER_EA2_3_10";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_WC_SOLDIER_EA2_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_WC_SOLDIER_EA2_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_WC_SOLDIER_EA2_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_WC_SOLDIER_EA2_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_WC_SOLDIER_EA2_3_04";
    m_pszTalkFail = "SN_TALK_QNO_WC_SOLDIER_EA2_3_05";
    m_pszTalkReward = "SN_TALK_QNO_WC_SOLDIER_EA2_3_07";
    m_pszChatDeliver = "SN_TALK_QNO_WC_SOLDIER_EA2_3_08";
    m_pszChatComplete = "SN_TALK_QNO_WC_SOLDIER_EA2_3_09";
    return LoadReward(m_dwID, 0) != 0;
}
