#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;
namespace Quest { class CGameServer; }

// QNO_EU_GENERAL_1.h: the quest QNO_EU_GENERAL_2, a CBasicQuest with a vftable of its own.

// The quest QNO_EU_GENERAL_2 (C136 porter, chunk 135): after QNO_EU_GENERAL_1, level 13 (party
// level 23, the party condition) at NPC_EU_GENERAL. Two gather missions (kind 1): one
// ITEM_QNO_EU_GENERAL_2_03 from MOB_QT_01_ROGUE (100 %) and one ITEM_QNO_EU_GENERAL_2_01 from
// MOB_AM_ROGUE (25 %, not all taken). The item _01 used near the spot spawns MOB_QT_01_ROGUE and
// four MOB_QT_01_ROGUE_CLON around the player (each with an OnTimer, 300000 ms).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_GENERAL_2)
    // 1 (vf01 0x8B8C40; player, item; from the asm): the item _01 used.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 24 (sub_8B73B0, folded with CQNO_EU_FERRY2_1): QuestScript::PartyGatherMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 27 (vf27 0x8B91C0; event 9, player, item): the deleted _01 sends _07, _03 sends _11; then
    // the base.
    virtual INT_PTR OnEvent09(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem); // 27
BASIC_QUEST_CLASS_END()

// The global object (0xD44470; dynamic initializer sub_8B88F0, template Q001).
extern CQNO_EU_GENERAL_2 g_QNO_EU_GENERAL_2;

// The quest QNO_EU_GENERAL_1 (C132): CQNO_EU_EASTEU_14_1's timed item quest at NPC_EU_GENERAL
// (level 13, party level 23): five ITEM_QNO_EU_GENERAL_1_01 (catch mission, kind 8) fetched,
// MOB_AM_ROGUE drops ITEM_QNO_EU_GENERAL_1_02 (20 seconds to bring it). The pay removes _01 and
// _02.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_GENERAL_1)
    // 22 (vf22 0x8B7E30): the talk of NPC_EU_GENERAL (CQNO_EU_EASTEU_14_1's shape).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded; QNO_EU_EASTEU_12.cpp): the game day saved, then
    // CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8B7C40, group Q079): QuestScript::TimedItemTick.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8B7D50): QuestScript::HandInTimedItem (_13).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 41 (vf41 0x8B8520): QuestScript::TryTimedItemDrop without the running test.
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 41
    // 42 (sub_8BA940, folded; QNO_EU_IVY_1.cpp): QuestScript::ResendCatchTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD43EF8; dynamic initializer sub_8B7920, template Q001).
extern CQNO_EU_GENERAL_1 g_QNO_EU_GENERAL_1;

// The event handlers of the quest scripts of QNO_EU_GENERAL_1 (RTTI namespace QNO_EU_GENERAL_1;
// Provided by chunk 137: slots 1 0x8B7690 OnSetupQuest, 0x8B7870 OnAbortQuest, 0x8B7570
// OnPreUseItem).
namespace QNO_EU_GENERAL_1
{
// QNO_EU_GENERAL_1::OnSetupQuest (vftable 0xb33f38): new'd (0x24 bytes) by the setup, event 17.
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_GENERAL_1::OnAbortQuest (vftable 0xb33f44): new'd (0x24 bytes) by the setup, event 18.
QUEST_EVENT_HANDLER(OnAbortQuest)
// QNO_EU_GENERAL_1::OnPreUseItem (vftable 0xb33f2c).
QUEST_EVENT_HANDLER(OnPreUseItem)
// 0xC8270C: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
// 0xC82710: the quest ID of QNO_EU_GENERAL_1 (0 until a handler of the quest looks it up; C137).
extern DWORD g_dwQuestID;
}  // namespace QNO_EU_GENERAL_1
