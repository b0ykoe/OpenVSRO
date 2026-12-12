#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_EASTEU_3.h: the quest QNO_EU_EASTEU_3 (C137): a repeatable quest (m_bRepeatable)
// after QNO_EU_EASTEU_2 while QNO_EU_EASTEU_1 runs (level 1, party level 11) at NPC_EU_UNION2:
// one gather mission (kind 1) of 20 ITEM_QNO_EU_EASTEU_3_01 from MOB_EU_DOWB_CLON (20 %). After
// the first run the NPC gives ten ITEM_QNO_EU_EASTEU_3_02 once a game day (page 20; the WORD
// m_w06 of the quest data).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_3)
    // 22 (vf22 0x8AB070): the talk of NPC_EU_UNION2.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD3DC88; dynamic initializer sub_8AAD20, template Q001).
extern CQNO_EU_EASTEU_3 g_QNO_EU_EASTEU_3;
