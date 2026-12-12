#include "SR_GameServer/Quest/QNO_RM_SLAVE1_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "BSLib/BSDebug.h"

// QNO_RM_SLAVE1_3.cpp: the quest objects of this .obj.

// sub_8A4830 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_SLAVE1_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_SLAVE1_3, g_QNO_RM_SLAVE1_3, "QNO_RM_SLAVE1_3")

// vf55 (0x8A48A0; C141). The stores in the binary's order; the two deliver missions are built in a
// loop over m_dw484 (2). A third index (never reached) would assert and push a mission with the
// head only.
int CQNO_RM_SLAVE1_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_SLAVE1_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 85;
    m_pCondition->m_nMinLevel = 75;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_SLAVE1";
    m_pNPCList->m_apszNPC[1] = "NPC_RM_SLAVE2";
    m_pNPCList->m_apszNPC[2] = "NPC_RM_SLAVE3";
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE2"));
    m_vecMissionNPC.push_back(std::string("NPC_RM_SLAVE3"));
    m_vecNPC2.push_back(std::string("NPC_RM_SLAVE1"));
    m_dw484 = 2;
    int i = 0;
    do
    {
        sQuestMission3* pDeliver = new sQuestMission3;
        pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pDeliver->m_dw04 = m_dwID;
        pDeliver->m_by08 = (BYTE)i;
        pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
        if (i == 0 || i == 1)
        {
            if (i == 1)
            {
                pDeliver->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE3";
                pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_SLAVE1_3_03";
                pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_RM_SLAVE1_3_04";
                pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_RM_SLAVE1_3_03";
                pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_10";
                pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_18";
                pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_12";
                pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_11";
                pDeliver->m_adwC0[18] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_15";
            }
            else
            {
                pDeliver->m_dw15 = (DWORD_PTR)"NPC_RM_SLAVE2";
                pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_SLAVE1_3_02";
                pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_RM_SLAVE1_3_01";
                pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_RM_SLAVE1_3_02";
                pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_06";
                pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_17";
                pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_09";
                pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_08";
                pDeliver->m_adwC0[18] = (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE1_3_14";
            }
            pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_COMMON_NEXT";
            pDeliver->m_byBF = 1;
            pDeliver->m_adw6B[0] = 1;
            pDeliver->m_by6A = 1;
            pDeliver->m_adw1A[0] = 1;
            pDeliver->m_by19 = 1;
        }
        else
        {
            BSAssertFail();
        }
        m_vecMission.push_back(pDeliver);
        ++i;
    }
    while (i < (int)m_dw484);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_SLAVE1_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_RM_SLAVE3_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_SLAVE1_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_SLAVE1_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_SLAVE1_3_03";
    m_pszTalkFail = "SN_TALK_QNO_RM_SLAVE1_3_09";
    m_pszTalkCannot = "SN_TALK_QNO_RM_SLAVE1_3_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_SLAVE1_3_13";
    m_pszChatComplete = "SN_TALK_QNO_RM_SLAVE1_3_16";
    m_pszChatDeliver = "SN_TALK_QNO_RM_SLAVE1_3_14";
    return LoadReward(m_dwID, 0) != 0;
}
