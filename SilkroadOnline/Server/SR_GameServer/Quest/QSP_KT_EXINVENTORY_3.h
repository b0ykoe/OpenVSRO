#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QSP_KT_EXINVENTORY_3.h: the quest QSP_KT_EXINVENTORY_3, a CBasicQuest with a vftable of its own
// (C139 porter: its slots). One gather mission (30 ITEM_QSP_KT_EXINVENTORY_3_01 from
// MOB_KK_GWHITESPIDER) at NPC_KT_ACCESSORY after QSP_WC_EXINVENTORY_2 or QSP_CA_EXINVENTORY_2;
// the reward costs 10000 gold.
BASIC_QUEST_CLASS_BEGIN(CQSP_KT_EXINVENTORY_3)
    // 22 (vf22 0x8CF8F0): the talk (CBasicQuest::OnEvent01 without a script, with the gold).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD4D818; dynamic initializer sub_8CF5A0).
extern CQSP_KT_EXINVENTORY_3 g_QSP_KT_EXINVENTORY_3;
