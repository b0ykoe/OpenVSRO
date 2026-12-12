#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_WC_POTION_4.h: the quest QNO_WC_POTION_4, a CBasicQuest with a vftable of its own.

// The quest QNO_WC_POTION_4 (C134): after QNO_WC_POTION_3 (level 22, party level 32; the items
// ITEM_QNO_WC_POTION_3_01 / _02 needed) at NPC_CH_ACCESSORY: _01 / _02 are exchanged for
// ITEM_QNO_WC_POTION_3_03 (a deliver mission, kind 3), which NPC_WC_SPECIAL takes for the pay.
// A dropped quest may start again. Own slots 103 / 104.
BASIC_QUEST_CLASS_BEGIN(CQNO_WC_POTION_4)
    // 22 (sub_8E6440, folded; QNO_TQ_BAEKRYOUNG_16.cpp): QuestScript::TwoNPCTalk (103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 103 (vf103 0x897680): the talk of NPC_CH_ACCESSORY (the offer and the accept).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x897A40): the talk of NPC_WC_SPECIAL (the item taken and the pay).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD34B98; dynamic initializer sub_897310, template Q001).
extern CQNO_WC_POTION_4 g_QNO_WC_POTION_4;
