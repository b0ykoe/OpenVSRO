#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QNO_TQ_BAEKRYOUNG_2.h: the quest QNO_TQ_BAEKRYOUNG_2, a CBasicQuest with a vftable of its own
// (C139 porter: its slots). After QNO_TQ_BAEKRYOUNG_1 (level 88, party level 98): a dialog
// mission at NPC_CH_MOONSHADOW, started at NPC_CH_POTION.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_2)
    // 22 (vf22 0x8DFFD0): the talk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD524A8; dynamic initializer sub_8DFCC0, template Q001).
extern CQNO_TQ_BAEKRYOUNG_2 g_QNO_TQ_BAEKRYOUNG_2;
