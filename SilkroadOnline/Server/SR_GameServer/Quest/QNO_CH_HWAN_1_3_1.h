#pragma once

#include "SR_GameServer/Quest/QHwan131.h"

// QNO_CH_HWAN_1_3_1.h: the quest QNO_CH_HWAN_1_3_1, a CBasicQuest with a vftable of its own.

// The quest QNO_CH_HWAN_1_3_1 (C132): after QNO_CH_HWAN_1_3 (level and party level 95), taken
// at NPC_CH_PRIEST, paid at NPC_CH_SHAMAN. The accept gives the bell ITEM_QNO_CH_HWAN_1_3_02;
// rung at the tomb it spawns MOB_QT_CH_TOMBSTONE_01, whose kill swaps the bell for
// ITEM_QNO_CH_HWAN_1_3_03 (the gather mission, kind 1).
// C133: the slots 1 / 22 / 24 / 55 / 70 are the template CQHwan131 (QHwan131.h), shared with
// QNO_EU_HWAN_1_3_1.
class CQNO_CH_HWAN_1_3_1 : public CQHwan131<CQNO_CH_HWAN_1_3_1>
{
public:
    explicit CQNO_CH_HWAN_1_3_1(const char* pszCodeName)
        : CQHwan131<CQNO_CH_HWAN_1_3_1>(pszCodeName)
    {
    }

    // 29 (sub_8F45A0, template Q012; one body for both quests).
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29

    // The texts of the quest (QNO_CH_HWAN_1_3_1.cpp).
    static const sQHwan131Text s_Text;
};

// The global object (0xD57C28; dynamic initializer sub_8F3930, template Q001).
extern CQNO_CH_HWAN_1_3_1 g_QNO_CH_HWAN_1_3_1;
