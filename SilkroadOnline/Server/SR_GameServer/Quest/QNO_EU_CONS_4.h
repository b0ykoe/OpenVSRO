#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_CONS_4.h: the quest QNO_EU_CONS_4 (C137): a party quest (level 1, party level 5) at
// NPC_EU_SPECIAL: one dialog mission (kind 6) at the same NPC; the talk pays at once (the
// reward window right after the accept talk when the party condition holds).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_CONS_4)
    // 22 (vf22 0x8A8DB0): the talk of NPC_EU_SPECIAL.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD3C130; dynamic initializer sub_8A8B10).
extern CQNO_EU_CONS_4 g_QNO_EU_CONS_4;
