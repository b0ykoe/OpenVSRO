#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_RM_SLAVE2_2.h: the quest QNO_RM_SLAVE2_2, a CBasicQuest with a vftable of its own.

// The quest QNO_RM_SLAVE2_2 (C134): after QNO_RM_SLAVE1_4 (level 75, party level 85; event 5
// resets the quest block) at NPC_RM_SLAVE2; ten MOB_QT_01_WINGTRIBE killed (kind 2), paid at
// NPC_RM_SLAVE1. The event 24 timer (m_byTimerKind 2) spawns the monster near the player in a
// battle-field region every 60 ticks (slot 38). Own slots 103 / 104.
BASIC_QUEST_CLASS_BEGIN(CQNO_RM_SLAVE2_2)
    // 22 (sub_8E6440, folded; QNO_TQ_BAEKRYOUNG_16.cpp): QuestScript::TwoNPCTalk (103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 38 (vf38 0x8A5000, event 24): the monster spawn timer.
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 103 (vf103 0x8A5340): the talk of NPC_RM_SLAVE2 (the offer and the accept).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x8A55A0): the talk of NPC_RM_SLAVE1 (the reward and the pay).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD39570; dynamic initializer sub_8A4D20, template Q001).
extern CQNO_RM_SLAVE2_2 g_QNO_RM_SLAVE2_2;
