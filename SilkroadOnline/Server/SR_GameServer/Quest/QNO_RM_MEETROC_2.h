#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_RM_MEETROC_2.h: the quest QNO_RM_MEETROC_2 (C140 porter), a CBasicQuest with a vftable of its
// own (0xb3d104): after QNO_RM_MEETROC_1 (any of: m_vecAnyPreQuest; level 80, party level 100)
// at NPC_RM_VILLAGECHIEF; two gather missions (kind 1): five ITEM_QNO_RM_MEETROC_2_01 from the
// wing tribe (20 % each) and seven _02 from the wing tribe spearmen (15 % each).
BASIC_QUEST_CLASS_BEGIN(CQNO_RM_MEETROC_2)
    // 29 (vf29 0x90C1C0): the quest dropped; QNO_RM_MEETROC_1 is reset too.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
BASIC_QUEST_CLASS_END()

// The global object (0xD60A58; dynamic initializer sub_90BDF0, template Q001).
extern CQNO_RM_MEETROC_2 g_QNO_RM_MEETROC_2;
