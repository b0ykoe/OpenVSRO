#include "SR_GameServer/Quest/QNO_CA_GORIA_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem

// QNO_CA_GORIA_2.cpp: the quest objects of this .obj and CQNO_CA_GORIA_2's slots (C138).

// sub_8C0470 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_GORIA_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_GORIA_2, g_QNO_CA_GORIA_2, "QNO_CA_GORIA_2")

namespace
{
const char* const s_pszGoria2Item1 = "ITEM_QNO_CA_GORIA_2_01";
const char* const s_pszGoria2Item2 = "ITEM_QNO_CA_GORIA_2_02";
}  // namespace

// vf55 (0x8C04E0). The stores in the binary's order: the change mission (kind 10: 70 _02 from
// _01), the NPC mission (kind 4, bit 1: 70 _01 at NPC_CA_HUNTER), the kill mission (kind 2, bit
// 2: MOB_CA_GOLEM_CLON, +149 100), the texts and the reward (slot 95 with 1).
int CQNO_CA_GORIA_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_GORIA_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 39;
    m_pCondition->m_nMinLevel = 29;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 3;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_2";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszGoria2Item1;
    pChange->m_dw19 = 70;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszGoria2Item2;
    m_vecMission.push_back(pChange);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_2";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_CA_HUNTER";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszGoria2Item1;
    pBring->m_adw19[1] = 70;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 2;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_2";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_CA_GOLEM_CLON";
    pKill->m_dw149 = 100;
    pKill->m_dw14E = 0;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_HUNTER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_GORIA_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_GORIA_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_GORIA_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_GORIA_2_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_GORIA_2_05";
    m_pszTalkReward = "SN_TALK_QNO_CA_GORIA_2_06";
    m_pszChatComplete = "SN_TALK_QNO_CA_GORIA_2_07";
    return LoadReward(m_dwID, 1) != 0;
}

// sub_8C0860 (the quest in edi, the player in esi). With quest data and status 7 / 8: no free
// slot "_08" and 0; 100 _02 or more: 0. Else one _02 given (a failure: 0), then one _01 of its
// first stack deleted (no test deletion first); slot 69 (0, 0) and 1, a failed deletion asserts
// (0).
int CQNO_CA_GORIA_2::ExchangeKillItem(IGObj* pPlayer)
{
    if (!pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8))
        return 0;
    DWORD dwResult = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_GORIA_2_08", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszGoria2Item2, 2, (DWORD)-1) >= 100)
        return 0;
    pPlayer->AddItem_EXT(0, s_pszGoria2Item2, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult != 1)
        return 0;
    int nSlot = QuestScript::InquireItem(pPlayer, s_pszGoria2Item1, 0, (DWORD)-1);
    pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    CheckComplete(pPlayer, 0, 0, NULL, 0);
    return 1;
}

// vf24 (0x8C0980; player, event, kind, the monster). No party test, no event result reset:
// every kill mission (kind 2) whose handler counts the kill runs the item exchange (0 ends the
// slot with 0; no mission result). eax: the handler vector (the loop's end test).
INT_PTR CQNO_CA_GORIA_2::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        if (!(*it)->OnEvent(m_vecMission.at(nMission), pPlayer, nEvent, nKind, pMob))
            continue;
        if (!ExchangeKillItem(pPlayer))
            return 0;
    }
    return (INT_PTR)&m_vecMissionHandler;
}
