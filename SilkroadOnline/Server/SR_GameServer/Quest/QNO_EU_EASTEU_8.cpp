#include "SR_GameServer/Quest/QNO_EU_EASTEU_8.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_8.cpp: the quest objects of this .obj.

// sub_8ACF40 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_8", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_8, g_QNO_EU_EASTEU_8, "QNO_EU_EASTEU_8")

// vf55 (0x8ACFB0; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_8::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_7"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 14;
    m_pCondition->m_nMinLevel = 4;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_SMITH";
    m_vecMissionNPC.push_back(std::string("NPC_EU_SMITH"));
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw6B[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_EU_SMITH";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_8";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_EU_EASTEU_7_01";
    pDeliver->m_by6A = 1;
    pDeliver->m_adw93[0] = (DWORD_PTR)"ITEM_QNO_EU_EASTEU_8_01";
    pDeliver->m_byBF = 1;
    pDeliver->m_adwC0[10] = (DWORD_PTR)"SN_TALK_COMMON_NEXT";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_8_06";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_8_08";
    pDeliver->m_adwC0[2] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_8_09";
    pDeliver->m_adwC0[3] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_8_07";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_SMITH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_8_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_8_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_8_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_8_05";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_8_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_8_10";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_8_12";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_8_11";
    return LoadReward(m_dwID, 0) != 0;
}
