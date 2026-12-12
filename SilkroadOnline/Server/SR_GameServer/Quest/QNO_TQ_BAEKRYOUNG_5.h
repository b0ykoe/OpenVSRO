#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_TQ_BAEKRYOUNG_5.h: the quest QNO_TQ_BAEKRYOUNG_5, a CBasicQuest with a vftable of its own.

// The quest QNO_TQ_BAEKRYOUNG_5 (C135): after QNO_TQ_BAEKRYOUNG_4 (level 88, party level 98) at
// NPC_CH_POTION; the accept gives ITEM_QNO_TQ_BAEKRYEONG_5_01, delivered to NPC_CH_BEGGARBOY
// (kind 3), where the quest is paid. Own slots 103 / 104.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_5)
    // 22 (sub_8E6440, folded; QNO_TQ_BAEKRYOUNG_16.cpp): QuestScript::TwoNPCTalk (103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 103 (vf103 0x8E19A0): the talk of NPC_CH_POTION (the offer and the accept).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x8E1C30): the talk of NPC_CH_BEGGARBOY (the reward window and the pay).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD52F98; dynamic initializer sub_8E16A0, template Q001).
extern CQNO_TQ_BAEKRYOUNG_5 g_QNO_TQ_BAEKRYOUNG_5;
