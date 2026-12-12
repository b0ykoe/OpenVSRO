#include "SR_GameServer/Quest/QNO_EU_WITCH_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem

// QNO_EU_WITCH_1.cpp: the quest objects of this .obj and CQNO_EU_WITCH_1's slots (C138).

// sub_8BFA20 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_WITCH_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_WITCH_1, g_QNO_EU_WITCH_1, "QNO_EU_WITCH_1")

namespace
{
const char* const s_pszWitchItem = "ITEM_QNO_EU_WITCH_1_01";
const char* const s_pszWitchUseItem = "ITEM_QNO_EU_WITCH_1_02";
const char* const s_pszGeneral5Item = "ITEM_QNO_EU_GENERAL_5_01";
}  // namespace

// vf55 (0x8BFA90). The stores in the binary's order: the change mission (kind 10: 60 _WITCH_1_01
// from _GENERAL_5_01), the NPC mission (kind 4, bit 1: 60 _GENERAL_5_01 at NPC_EU_WITCH), the
// gather mission (kind 1, bit 2: MOB_AM_WOLF drops _WITCH_1_02 at 50, item need 5000, not all
// taken), the texts and the reward (slot 95 with 1).
int CQNO_EU_WITCH_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_GENERAL_5"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 25;
    m_pCondition->m_nMinLevel = 14;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 3;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_WITCH_1";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszGeneral5Item;
    pChange->m_dw19 = 60;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszWitchItem;
    m_vecMission.push_back(pChange);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_WITCH_1";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszGeneral5Item;
    pBring->m_adw19[1] = 60;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 50.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 2;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_WITCH";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_WITCH_1";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_AM_WOLF";
    pGather->m_nItemNeed = 5000;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszWitchUseItem;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_WITCH_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_WITCH_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_WITCH_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_WITCH_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_WITCH_1_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_WITCH_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_WITCH_1_08";
    return LoadReward(m_dwID, 1) != 0;
}

// sub_8BFE40 (player in esi, the quest pushed). With quest data (no status test): no free slot
// "_10" and 0; 60 _WITCH_1_01 or more: 0. Else one _GENERAL_5_01 of its first stack deleted as a
// test (DelItem_EXT with 1), one _WITCH_1_01 given, then the _GENERAL_5_01 deleted (the same
// slot); slot 69 (0, 0) and 1. A failed test or deletion asserts (0); a failed give returns 0.
// One result DWORD serves the slot search and the three calls (as the binary).
int CQNO_EU_WITCH_1::ExchangeItem(IGObj* pPlayer)
{
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    DWORD dwResult = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_WITCH_1_10", 1, 0);
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszWitchItem, 2, (DWORD)-1) >= 60)
        return 0;
    int nSlot = QuestScript::InquireItem(pPlayer, s_pszGeneral5Item, 0, (DWORD)-1);
    pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 1);
    if ((WORD)dwResult != 1)
    {
        BSAssertFail();
        return 0;
    }
    pPlayer->AddItem_EXT(0, s_pszWitchItem, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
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

// vf01 (0x8BFF70; player, item). Another item than _WITCH_1_02, no quest data or a status other
// than 7 / 1: 0. No free slot: "_10" and 0. Else an even rand() exchanges (ExchangeItem, its
// result not used), an odd one says "_09"; 1.
int CQNO_EU_WITCH_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszWitchUseItem, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1))
        return 0;
    DWORD dwSlot = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_WITCH_1_10", 1, 0);
        return 0;
    }
    if (rand() % 2 == 0)
        ExchangeItem(pPlayer);
    else
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_WITCH_1_09", 1, 0);
    return 1;
}
