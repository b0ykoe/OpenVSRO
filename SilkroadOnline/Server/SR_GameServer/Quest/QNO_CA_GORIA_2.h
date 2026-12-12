#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"   // BASIC_QUEST_CLASS_BEGIN

class IGObj;

// QNO_CA_GORIA_2.h: the quest QNO_CA_GORIA_2 (C138): after QNO_CA_GORIA_1 (level 29, party level
// 39) at NPC_CA_HUNTER: every counted kill of MOB_CA_GOLEM_CLON (kind 2) gives one
// ITEM_QNO_CA_GORIA_2_02 for one ITEM_QNO_CA_GORIA_2_01 (70 needed, kind 10); the NPC takes 70
// _01 (kind 4).
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_GORIA_2)
    // 24 (vf24 0x8C0980; player, event, kind, the monster): the kill missions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24

    // sub_8C0860 (the quest in edi, the player in esi): the item exchange of a counted kill.
    int ExchangeKillItem(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD46540; dynamic initializer sub_8C0470, template Q001).
extern CQNO_CA_GORIA_2 g_QNO_CA_GORIA_2;
