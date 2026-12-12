#include "SR_GameServer/Quest/QNO_WC_ARMOR_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_WC_ARMOR_1.cpp: the quest objects of this .obj.

// sub_897D40 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_ARMOR_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_ARMOR_1, g_QNO_WC_ARMOR_1, "QNO_WC_ARMOR_1")

// vf55 (0x897DB0; C141). The stores in the binary's order.
int CQNO_WC_ARMOR_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 38;
    m_pCondition->m_nMinLevel = 28;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_WC_ARMOR";
    m_vecNPC2.push_back(std::string("NPC_WC_ARMOR"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 40.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_afDropRatio[1] = 20.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_WC_ARMOR";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_ARMOR_1";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_OA_REDSCORPION";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_OA_REDSCORPION_CLON";
    pGather->m_nItemNeed = 20;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_WC_ARMOR_1";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_WC_ARMOR_QS";
    m_pszTalkProgress = "SN_TALK_QNO_WC_ARMOR_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_WC_ARMOR_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_WC_ARMOR_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_WC_ARMOR_1_04";
    m_pszTalkReward = "SN_TALK_QNO_WC_ARMOR_1_05";
    m_pszChatComplete = "SN_TALK_QNO_WC_ARMOR_1_06";
    return LoadReward(m_dwID, 0) != 0;
}
