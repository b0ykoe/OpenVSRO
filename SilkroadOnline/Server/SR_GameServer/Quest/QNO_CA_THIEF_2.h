#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

namespace Quest { class CGameServer; }

// QNO_CA_THIEF_2.h: the quest QNO_CA_GORIA_7, a CBasicQuest with a vftable of its own.

// The quest QNO_CA_GORIA_7 (C132): after QNO_CA_GORIA_6 (level 29, party level 40) at
// NPC_CA_HUNTER; a party instance quest (INS_QNO_CA_GORIA_7, 21 minutes; the shared party and
// the leader raise ITEM_QNO_CA_GORIA_7_03 at the gate). One kill of MOB_QT_01_HUNLANCER (kind
// 2) and the key _03 brought back (kind 4); CQNO_EU_EASTEU_21's shape with its own talk.
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_GORIA_7)
    // 1 (vf01 0x8C47E0; player, item): the raise of _03 at the gate.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8C3F20): the talk of NPC_CA_HUNTER.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded; QNO_EU_EASTEU_21.cpp): QuestScript::StampDayThenEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8C3DA0): the kill missions; a counted kill removes _03.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8C4510, group Q042): QuestScript::CreatePartyInstance.
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD475A8; dynamic initializer sub_8C3960, template Q001).
extern CQNO_CA_GORIA_7 g_QNO_CA_GORIA_7;

// The quest QNO_CA_GORIA_6 (C132): CQNO_EU_EASTEU_14_1's timed item quest at NPC_CA_HUNTER after
// QNO_CA_GORIA_5 (level 29, party level 40): five ITEM_QNO_CA_GORIA_6_01 fetched (kind 8),
// MOB_QT_01_HUNARCHER_CLON drops ITEM_QNO_CA_GORIA_6_02 (20 seconds to bring it).
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_GORIA_6)
    // 22 (vf22 0x8C1410): the talk of NPC_CA_HUNTER.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded; QNO_EU_EASTEU_12.cpp): the game day saved, then
    // CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8C1220, group Q079): QuestScript::TimedItemTick.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8C1330, group Q041): QuestScript::HandInTimedItem (m_w0A 0, 5 seconds).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 41 (vf41 0x8C19E0, group Q077): QuestScript::TryTimedItemDrop.
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 41
    // 42 (sub_8BA940, folded; QNO_EU_IVY_1.cpp): QuestScript::ResendCatchTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD47030; dynamic initializer sub_8C0E90, template Q001).
extern CQNO_CA_GORIA_6 g_QNO_CA_GORIA_6;

// CQNO_CA_THIEF_2 (C131 rest): after QNO_CA_THIEF_1 (level 21, party level 31) at
// NPC_CA_HUNTER; five dialog missions (kind 6) in order at NPC_CA_WAREHOUSE, _SMITH, _ARMOR,
// _POTION and _MERCHANT (the dialog count m_w0C picks the texts; the fifth gives
// ITEM_QNO_CA_THIEF_2_01), then the item paid at the hunter.
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_THIEF_2)
    // 22 (vf22 0x8C5480): QuestScript::DialogChainTalk with the proof item _01.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (vf29 0x8C59A0, group Q069): QuestScript::ResetDialogQuest with _01.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 85 (vf85 0x8C50F0): the dialog missions of the five NPCs in order; the fifth gives _01.
    // 1 when no dialog mission of the NPC exists (or no quest data), else 0.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
    // 103 (vf103 0x8C5980, group Q080; retn 4, this is not read): _01 removed. 1.
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD47B20; dynamic initializer sub_8C4B70, template Q001).
extern CQNO_CA_THIEF_2 g_QNO_CA_THIEF_2;

// The event handlers of the quest scripts of QNO_CA_GORIA_7 (RTTI namespace QNO_CA_GORIA_7).
namespace QNO_CA_GORIA_7
{
// QNO_CA_GORIA_7::OnAfterActivated (vftable 0xb35074): slot 1 0x8C1DD0.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676AC the instance world of the quest (set by its SetupConfig).
extern DWORD g_dwQuestID; // 0xC82724 the quest ID of QNO_CA_GORIA_7 (0 until a handler of the quest looks it up).
// QNO_CA_GORIA_7::OnLeaveWorld (vftable 0xb350a4): slot 1 0x8C30A0.
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the timer handler
// QNO_CA_GORIA_7::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; slot 1 0x8C3780:
// QUEST_ON_SETUP_INSTANCE_NO_INVITATION, C137).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_CA_GORIA_7::OnEnterWorld (C137): slot 1 0x8C3190 (QUEST_ON_ENTER_WORLD_INSTANCE).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_CA_GORIA_7::OnUpdate (C137): the layer handler of event 19; slot 1 0x8C25B0 (C138:
// QUEST_ON_UPDATE_INSTANCE).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_CA_GORIA_7::OnDead (C137): slot 1 0x8C1EF0 (QUEST_ON_DEAD_TELEPORT).
QUEST_EVENT_HANDLER(OnDead)
// QNO_CA_GORIA_7::OnPartyStatusChanged (C137): slot 1 sub_8BBB40 (folded;
// QUEST_ON_PARTY_STATUS_CHANGED).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
}  // namespace QNO_CA_GORIA_7

// The event handlers of the quest scripts of QNO_CA_GORIA_6 (RTTI namespace QNO_CA_GORIA_6). Both
// keep CEVENTHandler's slot 1 (0x63CCA0; their vftables have no slot of their own).
namespace QNO_CA_GORIA_6
{
// QNO_CA_GORIA_6::OnSetupQuest (vftable 0xb34ebc): new'd (0x24 bytes) by the setup, event 17.
class OnSetupQuest : public CEVENTHandler
{
};
// QNO_CA_GORIA_6::OnAbortQuest (vftable 0xb34ec8): new'd (0x24 bytes) by the setup, event 18.
class OnAbortQuest : public CEVENTHandler
{
};
// 0xC82720: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
}  // namespace QNO_CA_GORIA_6
