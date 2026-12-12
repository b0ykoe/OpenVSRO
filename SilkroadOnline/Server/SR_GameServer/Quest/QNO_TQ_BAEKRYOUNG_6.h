#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

// QNO_TQ_BAEKRYOUNG_6.h: the quest QNO_TQ_BAEKRYOUNG_6, a CBasicQuest with a vftable of its own.

// CQNO_TQ_BAEKRYOUNG_6 (C131 rest, chunk 133 rows): after QNO_TQ_BAEKRYOUNG_5 (level 88, party
// level 98) at NPC_CH_BEGGARBOY; six dialog missions (kind 6) in order at NPC_CH_KISAENG1 .. 6
// (the dialog count m_w0C picks the texts), paid at the beggar boy after the sixth.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_6)
    // 22 (vf22 0x8E2740): QuestScript::DialogChainTalk without an item (the count 6).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (sub_8FA980, folded): QuestScript::ResetDialogQuest without an item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 85 (vf85 0x8E2470): the dialog missions of the six NPCs in order. 1 when no dialog
    // mission of the NPC exists (or no quest data), else 0.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
BASIC_QUEST_CLASS_END()

// The global object (0xD53510; dynamic initializer sub_8E1E70, template Q001).
extern CQNO_TQ_BAEKRYOUNG_6 g_QNO_TQ_BAEKRYOUNG_6;
