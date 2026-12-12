#include "SR_GameServer/Quest/QNO_EU_CONS_3_1.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_CONS_3_1.cpp: the quest object of QNO_EU_CONS_3_1.

// sub_8A8750 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class.
CQNO_EU_CONS_3_1 g_QNO_EU_CONS_3_1("QNO_EU_CONS_3_1");

// vf55 (0x8A87C0; C141). The stores in the binary's order.
int CQNO_EU_CONS_3_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_CONS_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 4;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_MERCHANT";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_SPECIAL";
    m_vecMissionNPC.push_back(std::string("NPC_EU_SPECIAL"));
    m_vecNPC2.push_back(std::string("NPC_EU_MERCHANT"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_EU_SPECIAL";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_CONS_3_1";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_EU_CONS_3_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_byBF = 1;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_3_1_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_3_1_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_3_1_06";
    pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_3_1_08";
    pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_QNO_EU_CONS_3_1_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_MERCHANT_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_SPECIAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_CONS_3_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_CONS_3_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_CONS_3_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_CONS_3_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_CONS_3_1_05";
    m_pszChatDeliver = "SN_TALK_QNO_EU_CONS_3_1_09";
    return LoadReward(m_dwID, 0) != 0;
}
