#pragma once

#include "SR_GameServer/Quest/NormalEvent.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QEV_CH_EVENT_KISAENG_081201.h: the event QEV_CH_EVENT_KISAENG_081201 (ID 10145; C134), a
// CNormalEvent with a vftable of its own: ten ITEM_ETC_E080723_ICETROPHY handed in at
// NPC_CH_EVENT_KISAENG1 give one of 15 pay items drawn by the ratios (the counts from the
// count vector: ten of the items 12 .. 14). The texts are KISAENG_070919's. Slot 36 is the
// folded sub_877A00 (QEV_CH_EVENT_KISAENG_070919.h: the event 1 to slot 30).
class CQEV_CH_EVENT_KISAENG_081201 : public CNormalEvent
{
public:
    explicit CQEV_CH_EVENT_KISAENG_081201(const char* pszCodeName)
        : CNormalEvent(pszCodeName)
    {
    }

    // 21 (vf21 0x876530): the ID, the pay items with counts and ratios, the NPC, the drop item,
    // the texts. 1.
    virtual int SetupConfig();                                              // 21
    // 25 (vf25 0x876AE0): ten trophies taken, then a pay item drawn and given.
    virtual int GiveEventItems(IGObj* pObj);                                // 25
    // 30 (vf30 0x8769A0): the talk of the NPC.
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 30
    // 36 (sub_877A00, folded; QEV_WINTER_EVENT_2009.cpp): slot 30.
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)  // 36
    {
        return OnEvent30(pObj, nEvent, nKind, pPlayer);
    }
};

// The global object (0xD245A0; dynamic initializer sub_8764C0, template Q010).
extern CQEV_CH_EVENT_KISAENG_081201 g_QEV_CH_EVENT_KISAENG_081201;
