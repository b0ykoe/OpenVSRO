#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_WC_SMITH_3.h: the quest QNO_WC_SMITH_3, a CBasicQuest with a vftable of its own.

// The quest QNO_WC_SMITH_3 (C134): after QNO_WC_SMITH_2 (level 30, party level 40) at
// NPC_WC_SMITH; the accept gives 50 x ITEM_QNO_WC_SMITH_3_01, delivered to NPC_WC_FERRY3 (kind
// 3), where the quest is paid. Own slots 103 / 104.
BASIC_QUEST_CLASS_BEGIN(CQNO_WC_SMITH_3)
    // 22 (sub_8E6440, folded; QNO_TQ_BAEKRYOUNG_16.cpp): QuestScript::TwoNPCTalk (103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 103 (vf103 0x896840): the talk of NPC_WC_SMITH (the offer and the accept).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x896AA0): the talk of NPC_WC_FERRY3 (the delivery and the pay).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD340A8; dynamic initializer sub_896580, template Q001).
extern CQNO_WC_SMITH_3 g_QNO_WC_SMITH_3;
