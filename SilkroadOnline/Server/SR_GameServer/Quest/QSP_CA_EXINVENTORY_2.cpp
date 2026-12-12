#include "SR_GameServer/Quest/QSP_CA_EXINVENTORY_2.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QSP_CA_EXINVENTORY_2.cpp: the quest object of QSP_CA_EXINVENTORY_2.

// sub_8D0580 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class. The binary registers no destructor for the object.
CQSP_CA_EXINVENTORY_2 g_QSP_CA_EXINVENTORY_2("QSP_CA_EXINVENTORY_2");

// vf55 (0x8D05F0; C141). The stores in the binary's order.
int CQSP_CA_EXINVENTORY_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QSP_EU_EXINVENTORY_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 30;
    m_pCondition->m_nMinLevel = 30;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_ACCESSORY";
    m_vecNPC2.push_back(std::string("NPC_CA_ACCESSORY"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_ACCESSORY";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QSP_CA_EXINVENTORY_2";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_AM_PUNISHER";
    pGather->m_nItemNeed = 20;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QSP_CA_EXINVENTORY_2_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_ACCESSORY_QS";
    m_pszTalkProgress = "SN_TALK_QSP_CA_EXINVENTORY_2_01";
    m_pszTalkAccept = "SN_TALK_QSP_CA_EXINVENTORY_2_02";
    m_pszTalkNoReward = "SN_TALK_QSP_CA_EXINVENTORY_2_03";
    m_pszTalkCannot = "SN_TALK_QSP_CA_EXINVENTORY_2_04";
    m_pszTalkReward = "SN_TALK_QSP_CA_EXINVENTORY_2_05";
    m_pszChatComplete = "SN_TALK_QSP_CA_EXINVENTORY_2_06";
    return LoadReward(m_dwID, 0) != 0;
}
