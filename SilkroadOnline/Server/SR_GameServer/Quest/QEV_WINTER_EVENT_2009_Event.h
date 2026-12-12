#pragma once

#include "SR_GameServer/Quest/NormalEvent.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QEV_WINTER_EVENT_2009_Event.h: the event QEV_WINTER_EVENT_2009 (ID 20000; C133 porter), a
// CNormalEvent with a vftable of its own: MOB_EV_WINTER_SNOWMAN kills are noticed and drop
// ITEM_ETC_E091216_SNOWFLAKE (50 %); at NPC_CH_EVENT_KISAENG1 one ITEM_ETC_E091216_PINE and ten
// snowflakes buy a pay item (35, drawn by the ratios), as often as the items last.
class CQEV_WINTER_EVENT_2009 : public CNormalEvent
{
public:
    // The dynamic initializer (template Q010) runs only CNormalEvent::ctor and sets the vftable:
    // the members below are those of a zeroed global until slot 21.
    explicit CQEV_WINTER_EVENT_2009(const char* pszCodeName)
        : CNormalEvent(pszCodeName)
    {
    }

    // 21 (vf21 0x876DF0): the ID, the 35 pay items (count 1) and ratios, the drop items, the
    // NPC, the texts, the snowman. 1; 0 (asserted) without the snowman object.
    virtual int SetupConfig();                                              // 21
    // 25 (vf25 0x877C50): the exchange while the player has ten snowflakes and a pine.
    virtual int GiveEventItems(IGObj* pObj);                                // 25
    // 30 (vf30 0x877A10): the talk of the NPC.
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 30
    // 36 (sub_877A00, folded; QEV_WINTER_EVENT_2009.cpp): slot 30.
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 36
    // 37 (vf37 0x877950): a snowman killed: its drop handler (event 6) and the server event
    // notice.
    virtual INT_PTR OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 37
    // 38 (vf38 0x877870): a snowman's drop: a snowflake by m_afDropRatio[0].
    virtual INT_PTR OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 38

    DWORD   m_dwSnowmanRefObjID;    // +8E4 the ID of MOB_EV_WINTER_SNOWMAN
    DWORD   m_dwFlakesPerItem;      // +8E8 10: the snowflakes one exchange takes
    BYTE    m_byServerEventSystem;  // +8EC the shard's bServerEventSystem (the notices)
};

C_ASSERT(FIELD_OFFSET(CQEV_WINTER_EVENT_2009, m_dwSnowmanRefObjID) == 0x8E4);
C_ASSERT(FIELD_OFFSET(CQEV_WINTER_EVENT_2009, m_byServerEventSystem) == 0x8EC);

// The global object (0xD24E90; dynamic initializer sub_876D80, template Q010).
extern CQEV_WINTER_EVENT_2009 g_QEV_WINTER_EVENT_2009;
