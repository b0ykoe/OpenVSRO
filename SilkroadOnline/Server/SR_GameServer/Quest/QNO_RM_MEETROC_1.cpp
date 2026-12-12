#include "SR_GameServer/Quest/QNO_RM_MEETROC_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_RM_MEETROC_1.cpp: the quest object of this .obj (0x90B8D0 .. 0x90BDA0) and its SetupConfig
// (C141).

// sub_90B920 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_MEETROC_1",
// then the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_MEETROC_1, g_QNO_RM_MEETROC_1, "QNO_RM_MEETROC_1")

// vf55 (0x90B990; C141). The stores in the binary's order.
int CQNO_RM_MEETROC_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_pCondition->m_dwFlags |= 1;
    m_by2D = 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 80;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_VILLAGECHIEF";
    m_pNPCList->m_apszNPC[1] = "NPC_RM_SLAVE1";
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE1"));
    m_vecNPC2.push_back(std::string("NPC_RM_VILLAGECHIEF"));
    m_dw484 = 3;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_RM_VILLAGECHIEF";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_1_01";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_RM_FEATHERMASK_01";
    pGather->m_nItemNeed = 1;
    pGather->m_byPayKind = 0;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_RM_MEETROC_1_01";
    m_vecMission.push_back(pGather);
    pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_RM_VILLAGECHIEF";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_1_02";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_RM_ROCKY_CLON_01";
    pGather->m_nItemNeed = 1;
    pGather->m_byPayKind = 0;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_RM_MEETROC_1_02";
    m_vecMission.push_back(pGather);
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 2;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE1";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_1_03";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_RM_MEETROC_1_03";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_RM_MEETROC_1_05";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_RM_MEETROC_1_06";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_RM_MEETROC_1_07";
    m_vecMission.push_back(pDeliver);
    m_byRewardIndexCount = 0;
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_VILLAGECHIEF_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_RM_SLAVE1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_MEETROC_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_MEETROC_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_MEETROC_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_MEETROC_1_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_MEETROC_1_08";
    m_pszChatComplete = "SN_TALK_QNO_RM_MEETROC_1_09";
    return LoadReward(m_dwID, 0) != 0;
}
