#include "SR_GameServer/Quest/QNO_EU_EASTEU_17.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include <string>
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_EU_EASTEU_17.cpp: the quest objects of this .obj.

// sub_8B0BA0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_17", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_17, g_QNO_EU_EASTEU_17, "QNO_EU_EASTEU_17")

// vf55 (0x8B0C10; C141). The stores in the binary's order.
int CQNO_EU_EASTEU_17::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_16"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 17;
    m_pCondition->m_nMinLevel = 7;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_WITCH";
    m_vecMissionNPC.push_back(std::string("NPC_EU_WITCH"));
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_17";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_EU_EASTEU_16_01";
    pDeliver->m_by110 = 1;
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_17_06";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_17_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_17_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_17_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_17_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_17_05";
    m_pszChatDeliver = "SN_TALK_QNO_EU_EASTEU_17_07";
    return LoadReward(m_dwID, 0) != 0;
}
