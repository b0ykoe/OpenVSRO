#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_RM_FLYSHIP2_2.h: the quest QNO_RM_FLYSHIP2_2 (C137): after QNO_RM_FLYSHIP2_1 (level 70,
// party level 80, a party quest) at NPC_RM_FLYSHIP2: every counted kill of MOB_RM_WINGTRIBE
// (kind 2) turns one ITEM_QNO_RM_FLYSHIP2_1_01 into one ITEM_QNO_RM_FLYSHIP2_2_01 (100 needed,
// kind 10); the NPC takes 100 _1_01 (kind 4).
BASIC_QUEST_CLASS_BEGIN(CQNO_RM_FLYSHIP2_2)
    // 24 (vf24 0x89DB40; player, event, kind, the monster): the kill missions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24

    // sub_89D9F0 (player in esi, the quest pushed): the item exchange of a counted kill.
    int ExchangeKillItem(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD369B0; dynamic initializer sub_89D5E0, template Q001).
extern CQNO_RM_FLYSHIP2_2 g_QNO_RM_FLYSHIP2_2;
