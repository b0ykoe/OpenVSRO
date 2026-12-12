#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;
namespace Quest { class CGameServer; }

// QNO_EU_IVY_1.h: the quest QNO_EU_IVY_1 (C127): after QNO_CA_HUNTER_1 (level 20, party level
// 30) at NPC_EU_GENERAL (NPC_EU_ADVENTURER as the second name, count 1); a catch-style mission
// (kind 8, made item ITEM_QNO_EU_IVY_1_02, 30) and 15 kills of MOB_QT_02_PUNISHER_CLON (kind 2).
// Killing MOB_QT_01_PUNISHER_CLON (event 29) gives a chance of ITEM_QNO_EU_IVY_1_01 and 30
// seconds (m_w0A 10); while they run every second in a battle-field region spawns a
// MOB_QT_02_PUNISHER_CLON near the player (event 14). The handlers OnSetupQuest (17) and
// OnAbortQuest (18) are registered by the setup. Slot 42 is sub_8BA940 (folded, in this .obj).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_IVY_1)
    // 22 (vf22 0x8BA080): the talk of NPC_EU_GENERAL.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 32 (vf32 0x8B9B60): event 14: a punisher spawned in a battle field, the 30 seconds counted
    // down; at 0 one item ITEM_QNO_EU_IVY_1_01 deleted (_10).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8B9FA0, group Q041): QuestScript::HandInTimedItem (_10).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 41 (vf41 0x8BA700): QuestScript::TryTimedItemDrop (30 seconds, the hit text _07).
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 41
    // 42 (sub_8BA940, folded): QuestScript::ResendCatchTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 63 (vf63 0x8BA8F0): slot 103, then CBasicQuest::DropQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
    // 103 (vf103 0x8BA920, group Q080; this is not read): every ITEM_QNO_EU_IVY_1_01 removed
    // (QuestScript_RemoveItems); 1.
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD449E8; dynamic initializer sub_8B9750, template Q001).
extern CQNO_EU_IVY_1 g_QNO_EU_IVY_1;

// The event handlers of the quest scripts of QNO_EU_IVY_1 (RTTI namespace QNO_EU_IVY_1). Their
// slots 1: C137 (0x8B94C0 OnSetupQuest, 0x8B96A0
// OnAbortQuest, 0x8B93A0 OnPreUseItem).
namespace QNO_EU_IVY_1
{
// QNO_EU_IVY_1::OnSetupQuest (vftable 0xb342b0): new'd (0x24 bytes) by the setup, event 17.
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_IVY_1::OnAbortQuest (vftable 0xb342bc): new'd (0x24 bytes) by the setup, event 18.
QUEST_EVENT_HANDLER(OnAbortQuest)
// QNO_EU_IVY_1::OnPreUseItem (vftable 0xb342a4).
QUEST_EVENT_HANDLER(OnPreUseItem)
// 0xC82714: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
// 0xC82718: the quest ID of QNO_EU_IVY_1 (0 until a handler of the quest looks it up; C137).
extern DWORD g_dwQuestID;
}  // namespace QNO_EU_IVY_1

// The event handler of the quest scripts of QNO_EU_GENERAL_2 (RTTI namespace QNO_EU_GENERAL_2;
// C136 porter, chunk 135).
namespace QNO_EU_GENERAL_2
{
// QNO_EU_GENERAL_2::OnTimer (vftable 0xb340f4; new'd with 0x24 bytes by CQNO_EU_GENERAL_2::
// CheckRaise, constructor inlined: kind 1, event 20 of the spawned monster, once after 300000
// ms). Its slot 1 is sub_8BBBE0 (folded with the other quest OnTimers;
// C137, QNO_EU_IVY_3.cpp).
QUEST_EVENT_HANDLER(OnTimer)
}  // namespace QNO_EU_GENERAL_2
