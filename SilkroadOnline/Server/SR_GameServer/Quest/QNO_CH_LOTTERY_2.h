#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CH_LOTTERY_2.h: the quest QNO_CH_LOTTERY_2 (C137): at NPC_CH_LOTTERY after
// QNO_CH_POTION_5 or QNO_CH_EUROPE_3 (level 25, party level 35, holding one of six items): one
// mission of kind 9 (clear QNO_CH_BIGMAN_1); the pay takes every ITEM_QNO_CH_BIGMAN_1_01.
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_LOTTERY_2)
    // 22 (vf22 0x892EB0): the talk of NPC_CH_LOTTERY.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD314A8; dynamic initializer sub_8929B0, template Q001).
extern CQNO_CH_LOTTERY_2 g_QNO_CH_LOTTERY_2;
