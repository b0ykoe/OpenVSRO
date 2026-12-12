#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QNO_CH_HWAN_1_3.h: the quest QNO_CH_HWAN_1_3, a CBasicQuest with a vftable of its own (C135):
// after QNO_CH_HWAN_1_2, level 95; NPC_CH_SHAMAN gives it, NPC_CH_PRIEST takes
// ITEM_QNO_CH_HWAN_1_3_01 (gathered from the three tomb stone ghosts, 50 % each).
class CQNO_CH_HWAN_1_3 : public CBasicQuest
{
public:
    explicit CQNO_CH_HWAN_1_3(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (vf22 0x8F3460): the talk of both NPCs.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 55 (vf55 0x8F31A0): the configuration.
    virtual int SetupConfig();                                              // 55
    // 70 (sub_8F4770, folded with the 1_3_1 / 1_4_1 and EU quests; QNO_CH_HWAN_1_4.cpp).
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC)                   // 70
    {
        return UpdateHwanSpots(pPlayer, pNPC);
    }
};

// The global object (0xD576B0; dynamic initializer sub_8F3130, template Q001).
extern CQNO_CH_HWAN_1_3 g_QNO_CH_HWAN_1_3;
