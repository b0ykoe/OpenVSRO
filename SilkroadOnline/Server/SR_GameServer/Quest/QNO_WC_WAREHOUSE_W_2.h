#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_WC_WAREHOUSE_W_2.h: the quest QNO_WC_WAREHOUSE_W_2, a CBasicQuest with a vftable of its own.

// The quest QNO_WC_WAREHOUSE_W_2 (C134): a repeatable quest (m_by2D 2) after
// QNO_WC_WAREHOUSE_W_1 (level 18, party level 29) at NPC_WC_WAREHOUSE_W: ITEM_QNO_WC_WAREHOUSE_W_2_01
// dropped by MOB_WC_EARTHKING / _CLON (50 %, kind 1), changed by the item use (slot 1) into
// _02 (70 needed, kind 10) or _03. The pay stores the game day in the quest data.
BASIC_QUEST_CLASS_BEGIN(CQNO_WC_WAREHOUSE_W_2)
    // 1 (vf01 0x895BC0; player, item): the use of ITEM_QNO_WC_WAREHOUSE_W_2_01.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x895740): the talk of NPC_WC_WAREHOUSE_W.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
BASIC_QUEST_CLASS_END()

// The global object (0xD335B8; dynamic initializer sub_8953B0).
extern CQNO_WC_WAREHOUSE_W_2 g_QNO_WC_WAREHOUSE_W_2;
