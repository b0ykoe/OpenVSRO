#include "SR_GameServer/Quest/QSP_RM_EXINVENTORY_4.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QSP_RM_EXINVENTORY_4.cpp: the quest object of QSP_RM_EXINVENTORY_4.

// sub_8CFF10 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class. The binary registers no destructor for the object.
CQSP_RM_EXINVENTORY_4 g_QSP_RM_EXINVENTORY_4("QSP_RM_EXINVENTORY_4");

// vf55 (0x8CFF80; C141). The stores in the binary's order.
int CQSP_RM_EXINVENTORY_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QSP_KT_EXINVENTORY_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 90;
    m_pCondition->m_nMinLevel = 90;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 3;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_YOUNGWOMAN2";
    m_vecNPC2.push_back(std::string("NPC_RM_YOUNGWOMAN2"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 10.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_RM_YOUNGWOMAN2";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QSP_RM_EXINVENTORY_4";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_ROCKY";
    pGather->m_nItemNeed = 50;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QSP_RM_EXINVENTORY_4_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_YOUNGWOMAN2_QS";
    m_pszTalkProgress = "SN_TALK_QSP_RM_EXINVENTORY_4_01";
    m_pszTalkAccept = "SN_TALK_QSP_RM_EXINVENTORY_4_02";
    m_pszTalkNoReward = "SN_TALK_QSP_RM_EXINVENTORY_4_03";
    m_pszTalkCannot = "SN_TALK_QSP_RM_EXINVENTORY_4_04";
    m_pszTalkReward = "SN_TALK_QSP_RM_EXINVENTORY_4_05";
    m_pszChatComplete = "SN_TALK_QSP_RM_EXINVENTORY_4_06";
    return LoadReward(m_dwID, 0) != 0;
}
