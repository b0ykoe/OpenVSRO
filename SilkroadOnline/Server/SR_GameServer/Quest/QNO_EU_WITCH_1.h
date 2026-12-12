#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"   // BASIC_QUEST_CLASS_BEGIN

class IGObj;

// QNO_EU_WITCH_1.h: the quest QNO_EU_WITCH_1 (C138): after QNO_EU_GENERAL_5 (level 14, party
// level 25) at NPC_EU_WITCH: using ITEM_QNO_EU_WITCH_1_02 (dropped by MOB_AM_WOLF, kind 1) turns,
// one time in two, one ITEM_QNO_EU_GENERAL_5_01 into one ITEM_QNO_EU_WITCH_1_01 (60 needed,
// kind 10); the NPC takes 60 _GENERAL_5_01 (kind 4).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_WITCH_1)
    // 1 (vf01 0x8BFF70; player, item): the item use.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1

    // sub_8BFE40 (player in esi, the quest pushed): the item exchange of a use.
    int ExchangeItem(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD45A50; dynamic initializer sub_8BFA20, template Q001).
extern CQNO_EU_WITCH_1 g_QNO_EU_WITCH_1;
