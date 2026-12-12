#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CH_LOTTERY_1.h: the quest QNO_CH_LOTTERY_1 (C137): the lottery talk at NPC_CH_LOTTERY
// after QNO_WC_FERRY4_1 (level 25, party level 35, holding ITEM_QNO_WC_FERRY4_1_01). No
// missions and no reward: the talk itself closes the quest (achievement, saved, slot 62).
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_LOTTERY_1)
    // 22 (vf22 0x8926E0): the talk of NPC_CH_LOTTERY.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD30F30; dynamic initializer sub_892500, template Q001).
extern CQNO_CH_LOTTERY_1 g_QNO_CH_LOTTERY_1;
