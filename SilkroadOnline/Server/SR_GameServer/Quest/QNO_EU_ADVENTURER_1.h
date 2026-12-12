#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QNO_EU_ADVENTURER_1.h: the quest QNO_EU_ADVENTURER_1 (C137): three runs (m_by2D 3; level 16,
// party level 26) at NPC_EU_ADVENTURER: five ITEM_QNO_EU_ADVENTURER_1_01 from MOB_AM_ARCHER_CLON
// (50 %), each used within 420 of the beach (region 26714, 986 / 20 / 340) spawns
// MOB_QT_01_CRAB near the player; five _02 from the crabs (50 %).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_ADVENTURER_1)
    // 1 (vf01 0x8B6840; player, item): the use of _01.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
BASIC_QUEST_CLASS_END()

// The global object (0xD43408; dynamic initializer sub_8B64D0, template Q001).
extern CQNO_EU_ADVENTURER_1 g_QNO_EU_ADVENTURER_1;
