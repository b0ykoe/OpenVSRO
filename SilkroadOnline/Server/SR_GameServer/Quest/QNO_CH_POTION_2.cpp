#include "SR_GameServer/Quest/QNO_CH_POTION_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_CH_POTION_2.cpp: the quest objects of this .obj.

// sub_891390 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CH_POTION_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CH_POTION_2, g_QNO_CH_POTION_2, "QNO_CH_POTION_2")

// vf55 (0x891400; C140 porter). The stores in the binary's order: level 7, party level 17;
// NPC_CH_POTION gives it, the deliver mission (kind 3) takes ITEM_QNO_CH_POTION_2_01 at
// NPC_CH_FERRY2 (one page: _08 / _09).
int CQNO_CH_POTION_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 17;
    m_pCondition->m_nMinLevel = 7;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_POTION";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_FERRY2";
    m_vecMissionNPC.push_back(std::string("NPC_CH_FERRY2"));
    m_vecNPC2.push_back(std::string("NPC_CH_POTION"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_FERRY2";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CH_POTION_2";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)"ITEM_QNO_CH_POTION_2_01";
    pDeliver->m_adwC0[0] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_2_08";
    pDeliver->m_adwC0[1] = (DWORD_PTR)"SN_TALK_QNO_CH_POTION_2_09";
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_FERRY2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CH_POTION_2_02";
    m_pszTalkAccept = "SN_TALK_QNO_CH_POTION_2_03";
    m_pszTalkNoReward = "SN_TALK_QNO_CH_POTION_2_04";
    m_pszTalkFail = "SN_TALK_QNO_CH_POTION_2_05";
    m_pszTalkCannot = "SN_TALK_QNO_CH_POTION_2_06";
    m_pszTalkReward = "SN_TALK_QNO_CH_POTION_2_10";
    m_pszChatComplete = "SN_TALK_QNO_CH_POTION_2_11";
    return LoadReward(m_dwID, 0) != 0;
}
