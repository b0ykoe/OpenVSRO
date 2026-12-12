#include "SR_GameServer/Quest/QNO_CH_POTION_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_POTION_4.cpp: the quest objects of this .obj.

// sub_890430 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_POTION_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_POTION_4, g_QNO_CH_POTION_4, "QNO_CH_POTION_4")

// vf55 (0x8904A0; C140 porter). The stores in the binary's order: after QNO_CH_POTION_2, level
// 7, party level 17; NPC_CH_POTION gives it, two deliver missions (kind 3; the loop over
// m_dw484, another index asserts and pushes the record unset): ITEM_QNO_CH_POTION_4_01 at
// NPC_CH_FERRY2 (_06 / _07, m_adwC0[18] _13) and _02 at NPC_CH_FERRY (_08 / _09, _12).
int CQNO_CH_POTION_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CH_POTION_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 17;
    m_pCondition->m_nMinLevel = 7;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_POTION";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_FERRY2";
    m_pNPCList->m_apszNPC[2] = "NPC_CH_FERRY";
    m_vecMissionNPC.push_back(std::string("NPC_CH_FERRY2"));
    m_vecMissionNPC.push_back(std::string("NPC_CH_FERRY"));
    m_vecNPC2.push_back(std::string("NPC_CH_POTION"));
    m_dw484 = 2;
    int i = 0;
    do
    {
        sQuestMission3* pDeliver = new sQuestMission3;
        pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pDeliver->m_dw04 = m_dwID;
        pDeliver->m_by08 = (BYTE)i;
        pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
        if (i == 0)
        {
            pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_FERRY2";
            pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_POTION_4_01";
            pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CH_POTION_4_01";
            pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_06";
            pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_07";
            pDeliver->m_adwC0[18] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_13";
        }
        else if (i == 1)
        {
            pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_FERRY";
            pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_POTION_4_02";
            pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CH_POTION_4_02";
            pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_08";
            pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_09";
            pDeliver->m_adwC0[18] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_4_12";
        }
        else
        {
            BSAssertFail();
            m_vecMission.push_back(pDeliver);
            ++i;
            continue;
        }
        pDeliver->m_adw1A[0] = 1;
        pDeliver->m_by19 = 1;
        m_vecMission.push_back(pDeliver);
        ++i;
    } while (i < (int)m_dw484);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_FERRY2_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_CH_FERRY_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_POTION_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_CH_POTION_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_POTION_4_03";
    m_pszTalkFail = "SN_TALK_QNO_CH_POTION_4_05";
    m_pszTalkCannot = "SN_TALK_QNO_CH_POTION_4_04";
    m_pszTalkReward = "SN_TALK_QNO_CH_POTION_4_10";
    m_pszChatComplete = "SN_TALK_QNO_CH_POTION_4_11";
    return LoadReward(m_dwID, 0) != 0;
}
