#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CA_TREASURE_5.h: the quest QNO_CA_TREASURE_5, a CBasicQuest with a vftable of its own.

// The quest QNO_CA_TREASURE_5 (C136 porter, chunk 135): after QNO_CA_TREASURE_4, level 23
// (party level 34) at NPC_CA_SMITH. Accepting gives five ITEM_QNO_CA_TREASURE_5_01; one used
// near the treasure spot spawns MOB_QT_01_ONG (with an OnTimer), which drops
// ITEM_QNO_CA_TREASURE_5_02 (gather mission, kind 1, 100 %). A kind 4 mission (the five _01,
// m_by08 1) is the second mission. The talk can give _01 again and has a three-page story
// before the reward.
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_TREASURE_5)
    // 1 (vf01 0x8C7910; player, item; from the asm): the item _01 used at the spot.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8C7260; from the asm): the talk of NPC_CA_SMITH.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD49100; dynamic initializer sub_8C6ED0, template Q001).
extern CQNO_CA_TREASURE_5 g_QNO_CA_TREASURE_5;
