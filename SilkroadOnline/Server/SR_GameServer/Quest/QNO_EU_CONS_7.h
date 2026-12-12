#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_CONS_7.h: the quest QNO_EU_CONS_7 (C137): after QNO_EU_CONS_6 (level 1, party level 7)
// at NPC_EU_UNION1: one dialog mission (kind 6) at NPC_EU_WITCH (two talk pairs); the pay goes
// through a confirmation page (10).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_CONS_7)
    // 22 (vf22 0x8A9890): the talk of the two NPCs (the mission talk, slot 85, first).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD3CC20; dynamic initializer sub_8A9540).
extern CQNO_EU_CONS_7 g_QNO_EU_CONS_7;
