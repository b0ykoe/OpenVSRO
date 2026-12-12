#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QNO_WC_WAREHOUSE_W_3.h: the quest QNO_WC_WAREHOUSE_W_3 (C137): QNO_WC_WAREHOUSE_W_2 once more
// after two runs of it (level 18, party level 29; diffed): 130 ITEM_QNO_WC_WAREHOUSE_W_2_02 from
// the item use of _01 (kind 10), _01 dropped by MOB_WC_EARTHKING / _CLON (50 %, kind 1). The
// talk is CBasicQuest's.
BASIC_QUEST_CLASS_BEGIN(CQNO_WC_WAREHOUSE_W_3)
    // 1 (vf01 0x8970F0; player, item): CQNO_WC_WAREHOUSE_W_2's (0x895BC0) with 130.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
BASIC_QUEST_CLASS_END()

// The global object (0xD34620; dynamic initializer sub_896D60, template Q001).
extern CQNO_WC_WAREHOUSE_W_3 g_QNO_WC_WAREHOUSE_W_3;
