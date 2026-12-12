#include "SR_GameServer/Quest/QNO_EU_EASTEU_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_2.cpp: the quest objects of this .obj.

// sub_8AA990 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_2, g_QNO_EU_EASTEU_2, "QNO_EU_EASTEU_2")

// vf55 (0x8AAA00; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecRunningQuest.push_back(std::string("QNO_EU_EASTEU_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 11;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_PRIEST";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_UNION2";
    m_vecMissionNPC.push_back(std::string("NPC_EU_UNION2"));
    m_vecNPC2.push_back(std::string("NPC_EU_PRIEST"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_EU_UNION2";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_2";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_EU_EASTEU_2_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_2_06";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_PRIEST_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_UNION2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_2_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_2_05";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_2_07";
    return LoadReward(m_dwID, 0) != 0;
}
