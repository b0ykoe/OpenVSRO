#include "SR_GameServer/Quest/QNO_CA_WAREHOUSE_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CA_WAREHOUSE_4.cpp: the quest objects of this .obj.

// sub_8CAB00 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_WAREHOUSE_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_WAREHOUSE_4, g_QNO_CA_WAREHOUSE_4, "QNO_CA_WAREHOUSE_4")

// vf55 (0x8CAB70; C141). The stores in the binary's order.
int CQNO_CA_WAREHOUSE_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 3;
    m_vecPreQuest.push_back(std::string("QNO_CA_WAREHOUSE_3"));
    m_abPreQuestCount[0] = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 36;
    m_pCondition->m_nMinLevel = 25;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_by1D = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_WAREHOUSE";
    m_vecNPC2.push_back(std::string("NPC_CA_WAREHOUSE"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 10.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_WAREHOUSE";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_WAREHOUSE_4";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CA_HUNLANCER_CLON";
    pGather->m_nItemNeed = 14;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CA_WAREHOUSE_4_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_WAREHOUSE_4_01";
    m_pszTalkStarted = "SN_TALK_QNO_CA_WAREHOUSE_4_02";
    m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_4_03";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_WAREHOUSE_4_04";
    m_pszTalkCannot = "SN_TALK_QNO_CA_WAREHOUSE_4_05";
    m_pszTalkReward = "SN_TALK_QNO_CA_WAREHOUSE_4_06";
    m_pszChatComplete = "SN_TALK_QNO_CA_WAREHOUSE_4_07";
    return LoadReward(m_dwID, 0) != 0;
}
