#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_WC_POTION_3.h: the quest QNO_WC_POTION_3, a CBasicQuest with a vftable of its own.

// The quest QNO_WC_POTION_3 (C134): after QNO_WC_POTION_2 (level 22, party level 32) at
// NPC_WC_POTION; the accept gives ITEM_QNO_WC_POTION_3_01 / _02 (one each), which are
// delivered to NPC_CH_ACCESSORY (kind 3); the delivery closes the quest at once (one
// achievement, status 4, CloseQuest). A dropped quest may start again. Own slots 103 / 104.
BASIC_QUEST_CLASS_BEGIN(CQNO_WC_POTION_3)
    // 22 (sub_8E6440, folded; QNO_TQ_BAEKRYOUNG_16.cpp): QuestScript::TwoNPCTalk (103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 103 (vf103 0x8960A0): the talk of NPC_WC_POTION (the offer and the accept).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x896360): the talk of NPC_CH_ACCESSORY (the delivery).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD33B30; dynamic initializer sub_895DD0, template Q001).
extern CQNO_WC_POTION_3 g_QNO_WC_POTION_3;
