#pragma once

#include "SR_GameServer/Quest/QHwan131.h"

// QNO_EU_HWAN_1_3_1.h: the quest QNO_EU_HWAN_1_3_1, a CBasicQuest with a vftable of its own.

// The quest QNO_EU_HWAN_1_3_1 (C133; vftable 0xB3B184): QNO_CH_HWAN_1_3_1 after QNO_EU_HWAN_1_3,
// paid at NPC_EU_WITCH, with the QNO_EU_HWAN_1_3_1 texts (the CH items, monster, tomb and
// NPC_CH_PRIEST kept). Its own addresses: 1 0x8FBFA0, 22 0x8FBA30, 24 0x8FC370, 55 0x8FB770;
// 29 / 70 point at the CH bodies.
// C133: the slots 1 / 22 / 24 / 55 / 70 are the template CQHwan131 (QHwan131.h), shared with
// QNO_CH_HWAN_1_3_1.
class CQNO_EU_HWAN_1_3_1 : public CQHwan131<CQNO_EU_HWAN_1_3_1>
{
public:
    explicit CQNO_EU_HWAN_1_3_1(const char* pszCodeName)
        : CQHwan131<CQNO_EU_HWAN_1_3_1>(pszCodeName)
    {
    }

    // 29 (sub_8F45A0, template Q012; one body for both quests).
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29

    // The texts of the quest (QNO_EU_HWAN_1_3_1.cpp).
    static const sQHwan131Text s_Text;
};

// The global object (0xD5A7E8; dynamic initializer sub_8FB700, template Q001).
extern CQNO_EU_HWAN_1_3_1 g_QNO_EU_HWAN_1_3_1;
