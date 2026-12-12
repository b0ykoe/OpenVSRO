#include "SR_GameServer/Quest/QNO_CH_PRIEST_1.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_PRIEST_1.cpp: the quest object of QNO_CH_PRIEST_1.

// sub_894520 (the dynamic initializer, chunk 60): CBasicQuest::ctor with the code name, then the
// vftable of the class. Its atexit destructor (the stub before it) is the CBasicQuest one.
CQNO_CH_PRIEST_1 g_QNO_CH_PRIEST_1("QNO_CH_PRIEST_1");

// vf55 (0x894590; C141). The stores in the binary's order; the eight gather missions are built in
// a loop over m_dw484 (a switch of eight cases sets the contents, the item and the NPC).
int CQNO_CH_PRIEST_1::SetupConfig()
{
    static const char* const s_apszContents[8] =
    {
        "SN_CON_QNO_CH_PRIEST_1_01", "SN_CON_QNO_CH_PRIEST_1_02", "SN_CON_QNO_CH_PRIEST_1_03",
        "SN_CON_QNO_CH_PRIEST_1_04", "SN_CON_QNO_CH_PRIEST_1_05", "SN_CON_QNO_CH_PRIEST_1_06",
        "SN_CON_QNO_CH_PRIEST_1_07", "SN_CON_QNO_CH_PRIEST_1_08"
    };
    static const char* const s_apszItem[8] =
    {
        "ITEM_QNO_CH_PRIEST_1_01", "ITEM_QNO_CH_PRIEST_1_02", "ITEM_QNO_CH_PRIEST_1_03",
        "ITEM_QNO_CH_PRIEST_1_04", "ITEM_QNO_CH_PRIEST_1_05", "ITEM_QNO_CH_PRIEST_1_06",
        "ITEM_QNO_CH_PRIEST_1_07", "ITEM_QNO_CH_PRIEST_1_08"
    };
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 7;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_PRIEST";
    m_vecNPC2.push_back(std::string("NPC_CH_PRIEST"));
    m_bOneKillPerEvent = 2;
    m_dw484 = 8;
    int i = 0;
    do
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_dw04 = m_dwID;
        pGather->m_by08 = (BYTE)i;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        if ((unsigned int)i <= 7)
        {
            pGather->m_dw0D = (DWORD_PTR)s_apszContents[i];
            pGather->m_dwItemCodeName = (DWORD_PTR)s_apszItem[i];
            pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CH_PRIEST";
        }
        pGather->m_nMonsterCount = 2;
        pGather->m_afDropRatio[0] = 3.0f;
        pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CH_TOMBSTONE";
        pGather->m_afDropRatio[1] = 3.0f;
        pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_CH_TOMBSTONE_CLON";
        pGather->m_byPayKind = 1;
        pGather->m_nItemNeed = 1;
        pGather->m_nGoldPerItem = 125;
        pGather->m_nExpPerItem = 100;
        m_vecMission.push_back(pGather);
        ++i;
    }
    while (i < (int)m_dw484);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_PRIEST_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_PRIEST_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_PRIEST_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_PRIEST_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_CH_PRIEST_1_04";
    m_pszTalkReward = "SN_TALK_QNO_CH_PRIEST_1_07";
    m_pszTalkFail = "SN_TALK_QNO_CH_PRIEST_1_05";
    m_pszTalkGiveAgain = "SN_TALK_QNO_CH_PRIEST_1_06";
    m_pszChatComplete = "SN_TALK_QNO_CH_PRIEST_1_08";
    return LoadReward(m_dwID, 0) != 0;
}
