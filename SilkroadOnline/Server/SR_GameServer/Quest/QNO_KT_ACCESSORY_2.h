#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_KT_ACCESSORY_2.h: the quest QNO_KT_ACCESSORY_2 (C137): after three runs of
// QNO_KT_ACCESSORY_1, while QNO_KT_SMITH_2 / _3 are not finished (level 55, party level 68) at
// NPC_KT_ACCESSORY: one gather mission (kind 1) of 100 ITEM_QNO_KT_SMITH_2_01 from
// MOB_TK_DEVILEYE_CLON / MOB_TK_DEVILEYE (20 %).
BASIC_QUEST_CLASS_BEGIN(CQNO_KT_ACCESSORY_2)
    // 22 (sub_8A5CA0, folded with CQNO_KT_ACCESSORY_3 / CQNO_KT_SMITH_3): QuestScript::PlainTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD39AE8; dynamic initializer sub_8A58F0, template Q001).
extern CQNO_KT_ACCESSORY_2 g_QNO_KT_ACCESSORY_2;
