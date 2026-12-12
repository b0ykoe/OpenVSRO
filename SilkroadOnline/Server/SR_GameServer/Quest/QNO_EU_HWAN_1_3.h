#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QNO_EU_HWAN_1_3.h: the quest QNO_EU_HWAN_1_3, a CBasicQuest with a vftable of its own (C140
// porter): after QNO_EU_HWAN_1_2, level 95; NPC_EU_WITCH gives it, NPC_CH_PRIEST takes
// ITEM_QNO_CH_HWAN_1_3_01 (gathered from the three tomb stone ghosts, 50 % each); the shape of
// CQNO_CH_HWAN_1_3 (QuestTemplates.h Q090 / Q091).

BASIC_QUEST_CLASS_BEGIN(CQNO_EU_HWAN_1_3)
    // 22 (vf22 0x8FB230, Q091): the talk of both NPCs.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 70 (sub_8F4770, folded; C135, QNO_CH_HWAN_1_4.cpp): CBasicQuest::UpdateHwanSpots.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC)                   // 70
    {
        return UpdateHwanSpots(pPlayer, pNPC);
    }
BASIC_QUEST_CLASS_END()

// The global object (0xD5A270; dynamic initializer sub_8FAF00, template Q001).
extern CQNO_EU_HWAN_1_3 g_QNO_EU_HWAN_1_3;
