#include "SR_GameServer/Quest/QNO_RM_FLYSHIP2_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem

// QNO_RM_FLYSHIP2_2.cpp: the quest objects of this .obj and CQNO_RM_FLYSHIP2_2's slots (C137).

// sub_89D5E0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_FLYSHIP2_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_FLYSHIP2_2, g_QNO_RM_FLYSHIP2_2, "QNO_RM_FLYSHIP2_2")

namespace
{
const char* const s_pszFlyship1Item = "ITEM_QNO_RM_FLYSHIP2_1_01";
const char* const s_pszFlyship2Item = "ITEM_QNO_RM_FLYSHIP2_2_01";
}  // namespace

// vf55 (0x89D650). The stores in the binary's order: the change mission (kind 10: 100 _2_01
// from _1_01), the NPC mission (kind 4, bit 1: 100 _1_01 at NPC_RM_FLYSHIP2), the kill mission
// (kind 2, bit 2: MOB_RM_WINGTRIBE, +149 100), the texts and the reward (slot 95 with 1).
int CQNO_RM_FLYSHIP2_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_FLYSHIP2_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 80;
    m_pCondition->m_nMinLevel = 70;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_FLYSHIP2";
    m_vecNPC2.push_back(std::string("NPC_RM_FLYSHIP2"));
    m_dw484 = 3;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_FLYSHIP2_2";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszFlyship1Item;
    pChange->m_dw19 = 100;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszFlyship2Item;
    m_vecMission.push_back(pChange);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_FLYSHIP2_2";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_RM_FLYSHIP2";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszFlyship1Item;
    pBring->m_adw19[1] = 100;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 2;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_FLYSHIP2_2";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_WINGTRIBE";
    pKill->m_dw109 = 1;
    pKill->m_ab10D[0] = 1;
    pKill->m_dw149 = 100;
    pKill->m_dw14E = 0;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_FLYSHIP2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_FLYSHIP2_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_FLYSHIP2_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_FLYSHIP2_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_FLYSHIP2_2_04";
    m_pszTalkFail = "SN_TALK_QNO_RM_FLYSHIP2_2_05";
    m_pszTalkParty = "SN_TALK_QNO_RM_FLYSHIP2_2_06";
    m_pszTalkReward = "SN_TALK_QNO_RM_FLYSHIP2_2_07";
    m_pszChatComplete = "SN_TALK_QNO_RM_FLYSHIP2_2_08";
    return LoadReward(m_dwID, 1) != 0;
}

// sub_89D9F0 (player in esi, the quest pushed). With quest data and status 7 / 8, below 100 _2_01
// and holding _1_01: one _1_01 of its first stack deleted as a test (DelItem_EXT with 1), one
// _2_01 given, then the _1_01 deleted (the same slot); slot 69 (0, 0) and 1. A failed test or
// deletion asserts (0); a failed give returns 0 (the test deletion stays a test). One result
// DWORD (0 once) serves the three calls.
int CQNO_RM_FLYSHIP2_2::ExchangeKillItem(IGObj* pPlayer)
{
    if (!pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8))
        return 0;
    DWORD dwResult = 0;
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszFlyship2Item, 2, (DWORD)-1) >= 100 ||
        !QuestScript::InquireItem(pPlayer, s_pszFlyship1Item, 2, (DWORD)-1))
        return 0;
    int nSlot = QuestScript::InquireItem(pPlayer, s_pszFlyship1Item, 0, (DWORD)-1);
    pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 1);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    pPlayer->AddItem_EXT(0, s_pszFlyship2Item, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        return 0;
    pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    CheckComplete(pPlayer, 0, 0, NULL, 0);
    return 1;
}

// vf24 (0x89DB40; player, event, kind, the monster). The event result info reset (no quest data
// test), the party condition (slot 90; 0 when it fails); then every kill mission (kind 2) whose
// handler counts the kill: the item exchange (0 ends the slot with 0) and the mission result
// (slot 88: 4, the bit, 1). eax: the handler vector (the loop's end test).
INT_PTR CQNO_RM_FLYSHIP2_2::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMissionHead* pMission = m_vecMission.at(nMission);
        if (!(*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            continue;
        if (!ExchangeKillItem(pPlayer))
            return 0;
        UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
    }
    return (INT_PTR)&m_vecMissionHandler;
}
