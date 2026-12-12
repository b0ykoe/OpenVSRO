#pragma once

#include "SR_GameServer/Quest/NormalEvent.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QEV_CH_EVENT_KISAENG_070919.h: the event QEV_CH_EVENT_KISAENG_070919 (ID 10077; C133 porter), a
// CNormalEvent with a vftable of its own: ten ITEM_ETC_E070919_TROPHY handed in at
// NPC_CH_EVENT_KISAENG1 give one of 16 pay items drawn by the ratios (ten of the items 13 .. 15).
class CQEV_CH_EVENT_KISAENG_070919 : public CNormalEvent
{
public:
    explicit CQEV_CH_EVENT_KISAENG_070919(const char* pszCodeName)
        : CNormalEvent(pszCodeName)
    {
    }

    // 21 (vf21 0x875F30): the ID, the pay items and ratios, the NPC, the drop item, the texts. 1.
    virtual int SetupConfig();                                              // 21
    // 25 (vf25 0x876240): a pay item drawn and given, then ten trophies taken.
    virtual int GiveEventItems(IGObj* pObj);                                // 25
    // 30 (vf30 0x8760F0): the talk of the NPC.
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 30
    // 36 (sub_877A00, folded with the CQEV_CHINS_* boxes and KISAENG_081201; this .obj): slot 30.
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 36
};

// The global object (0xD23CB0; dynamic initializer sub_875EC0, template Q010).
extern CQEV_CH_EVENT_KISAENG_070919 g_QEV_CH_EVENT_KISAENG_070919;
