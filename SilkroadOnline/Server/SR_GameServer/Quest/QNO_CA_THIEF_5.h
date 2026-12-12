#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_CA_THIEF_5.h: the quest QNO_CA_THIEF_5, a CBasicQuest with a vftable of its own.

// The quest QNO_CA_THIEF_5 (C136 porter, chunk 135): after QNO_CA_THIEF_4, level 21 (party
// level 32) at NPC_CA_SPECIAL; one gather mission (kind 1): ten ITEM_QNO_CA_THIEF_5_01 from
// MOB_CA_PERYTON (10 %). The offer has two choices (_02 / _04): the answer 5 opens the quest
// with "_03" and reopens QNO_CA_THIEF_6_2, the other one with "_05" and QNO_CA_THIEF_6_1 (the
// choice is kept in the quest data's m_w0C: 1 / 2). The drop moves the chosen follow-up quest
// back to status 4.
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_THIEF_5)
    // 22 (vf22 0x8C6180; from the asm): the talk of NPC_CA_SPECIAL.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 63 (vf63 0x8C6640): the drop: the gather items taken, the follow-up quest of the choice
    // back to status 4, this one to status 6, logged 202.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
BASIC_QUEST_CLASS_END()

// The global object (0xD48610; dynamic initializer sub_8C5E90, template Q001).
extern CQNO_CA_THIEF_5 g_QNO_CA_THIEF_5;
