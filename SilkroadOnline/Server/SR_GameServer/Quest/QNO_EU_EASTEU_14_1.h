#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;
namespace Quest { class CGameServer; }

// QNO_EU_EASTEU_14_1.h: the quest QNO_EU_EASTEU_14_1 (C127): after QNO_EU_EASTEU_14 (level 6,
// party level 17) at NPC_EU_WITCH; a catch-style mission (kind 8) without a COS: killing
// MOB_EU_LION_CLON (event 29) with a free slot and no timer running gives a chance (50 % less 3 %
// per level the monster is above the player) of ITEM_QNO_EU_EASTEU_14_1_02 and 20 seconds to
// bring it (m_w0A 10; event 14 removes it at 0, event 25 hands it in). The fetch item
// ITEM_QNO_EU_EASTEU_14_02 once a game day (m_w0C). The handlers OnSetupQuest (17) and
// OnAbortQuest (18) are registered by the setup. Slots 23 (sub_8AEC40) and 42 (sub_8BA940) are
// folded bodies (QNO_EU_EASTEU_12.cpp / QNO_EU_IVY_1.cpp by address).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_14_1)
    // 1 (vf01 0x8B05B0, group Q078; player, item): the fetch item used: without a free slot _10,
    // holding the made item _18. Always 0.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8AFCE0): the talk of NPC_EU_WITCH.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded): the game day saved, then CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8AFB00): event 14: the 20 seconds counted down; at 0 the item removed (_15).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8AFC00, group Q041): QuestScript::HandInTimedItem (_11).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 41 (vf41 0x8B03D0, group Q077): event 29 (MOB_EU_LION_CLON killed): the chance of the item.
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 41
    // 42 (sub_8BA940, folded): QuestScript::ResendCatchTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD40DC0; dynamic initializer sub_8AF770, template Q001).
extern CQNO_EU_EASTEU_14_1 g_QNO_EU_EASTEU_14_1;

// The event handlers of the quest scripts of QNO_EU_EASTEU_14_1 (RTTI namespace
// QNO_EU_EASTEU_14_1). Their slots 1 come with chunk 137 (C137: 0x8AF4E0
// OnSetupQuest, 0x8AF6C0 OnAbortQuest, 0x8AF3C0 OnPreUseItem).
namespace QNO_EU_EASTEU_14_1
{
// QNO_EU_EASTEU_14_1::OnSetupQuest (vftable 0xb33000): new'd (0x24 bytes) by the setup, event 17.
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_EASTEU_14_1::OnAbortQuest (vftable 0xb3300c): new'd (0x24 bytes) by the setup, event 18.
QUEST_EVENT_HANDLER(OnAbortQuest)
// QNO_EU_EASTEU_14_1::OnPreUseItem (vftable 0xb32ff4).
QUEST_EVENT_HANDLER(OnPreUseItem)
// 0xC82700: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
// 0xC82704: the quest ID of QNO_EU_EASTEU_14_1 (0 until a handler of the quest looks it up; C137).
extern DWORD g_dwQuestID;
}  // namespace QNO_EU_EASTEU_14_1
