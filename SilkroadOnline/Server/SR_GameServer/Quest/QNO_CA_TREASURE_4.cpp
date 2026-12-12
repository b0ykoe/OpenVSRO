#include "SR_GameServer/Quest/QNO_CA_TREASURE_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CA_TREASURE_4.cpp: the quest objects of this .obj.

// sub_8C6A30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_TREASURE_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_TREASURE_4, g_QNO_CA_TREASURE_4, "QNO_CA_TREASURE_4")

// vf55 (0x8C6AA0; C141). The stores in the binary's order; the two gather missions in a loop of
// two (the drop ratio 100 / 10 is a local double stored as float).
int CQNO_CA_TREASURE_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_TREASURE_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 34;
    m_pCondition->m_nMinLevel = 23;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_SMITH";
    m_pNPCList->m_apszNPC[1] = "NPC_CA_POTION";
    m_vecMissionNPC.push_back(std::string("NPC_CA_POTION"));
    m_vecNPC2.push_back(std::string("NPC_CA_SMITH"));
    m_dw484 = 3;
    for (int i = 0; i < 2; ++i)
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_dw04 = m_dwID;
        pGather->m_by08 = (BYTE)i;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_SMITH";
        double dRatio;
        if (i)
        {
            dRatio = 10.0;
            pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_TREASURE_4_02";
            pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CA_ONG";
            pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CA_TREASURE_4_02";
        }
        else
        {
            dRatio = 100.0;
            pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_TREASURE_4_01";
            pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_ONG_CLON";
            pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CA_TREASURE_4_01";
        }
        pGather->m_afDropRatio[0] = (float)dRatio;
        pGather->m_nItemNeed = 1;
        pGather->m_nMonsterCount = 1;
        m_vecMission.push_back(pGather);
    }
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 2;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CA_POTION";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_TREASURE_4_03";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_CA_TREASURE_4_03";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_4_07";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_4_09";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_4_08";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_SMITH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_POTION_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_TREASURE_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_TREASURE_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_TREASURE_4_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_TREASURE_4_04";
    m_pszTalkReward = "SN_TALK_QNO_CA_TREASURE_4_05";
    m_pszChatComplete = "SN_TALK_QNO_CA_TREASURE_4_06";
    return LoadReward(m_dwID, 0) != 0;
}
