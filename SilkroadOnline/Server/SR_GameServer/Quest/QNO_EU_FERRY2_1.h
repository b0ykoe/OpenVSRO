#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_FERRY2_1.h: the quest QNO_EU_FERRY2_1, a CBasicQuest with a vftable of its own.

// The quest QNO_EU_FERRY2_1 (C135): level 11 (party level 21, the party condition) at
// NPC_EU_FERRY2; one ITEM_QNO_EU_FERRY2_1_01 gathered from MOB_QT_01_CRAB_CLON (kind 1, 50 %);
// the pay gives _02 or _03 by the answer of the reward window.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_FERRY2_1)
    // 22 (vf22 0x8B6E70): the talk of NPC_EU_FERRY2.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8B73B0, folded with CQNO_EU_GENERAL_2; QNO_EU_GENERAL_1.cpp by address):
    // QuestScript::PartyGatherMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
BASIC_QUEST_CLASS_END()

// The global object (0xD43980; dynamic initializer sub_8B6BC0, template Q001).
extern CQNO_EU_FERRY2_1 g_QNO_EU_FERRY2_1;
