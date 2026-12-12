#include "SR_GameServer/Quest/QNO_CH_SHAMAN_1.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_SHAMAN_1.cpp: the quest object of QNO_CH_SHAMAN_1.

// sub_894930 (the dynamic initializer, chunk 60): CBasicQuest::ctor with the code name, then the
// vftable of the class. Its atexit destructor (the stub before it) is the CBasicQuest one.
CQNO_CH_SHAMAN_1 g_QNO_CH_SHAMAN_1("QNO_CH_SHAMAN_1");

// vf55 (0x8949A0; C141). The stores in the binary's order.
int CQNO_CH_SHAMAN_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 8;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_SHAMAN";
    m_vecNPC2.push_back(std::string("NPC_CH_SHAMAN"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 70.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_afDropRatio[1] = 70.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_SHAMAN";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_SHAMAN_1";
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CH_YEOHA";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_CH_YEOHA_CLON";
    pGather->m_nItemNeed = 30;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CH_SHAMAN_1";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_SHAMAN_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_SHAMAN_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_SHAMAN_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_SHAMAN_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_CH_SHAMAN_1_04";
    m_pszTalkReward = "SN_TALK_QNO_CH_SHAMAN_1_05";
    m_pszChatComplete = "SN_TALK_QNO_CH_SHAMAN_1_06";
    m_pszTalkFail = "SN_TALK_QNO_CH_POTION_3_05";
    return LoadReward(m_dwID, 0) != 0;
}
