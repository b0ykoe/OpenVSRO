#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_EASTEU_4.h: the quest QNO_EU_EASTEU_4 (C137): level 2 (party level 12) at
// NPC_EU_WITCH: one gather mission (kind 1) of 35 ITEM_QNO_EU_EASTEU_4_01 from
// MOB_EU_KYKLOPES_CLON2 (25 %). The offer starts with an intro page ("_01").
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_4)
    // 22 (vf22 0x8AB930): the talk of NPC_EU_WITCH.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD3E200; dynamic initializer sub_8AB6A0, template Q001).
extern CQNO_EU_EASTEU_4 g_QNO_EU_EASTEU_4;
