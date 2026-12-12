#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered

class IGObj;

class CGObjPC;

// QNO_TQ_ORNAMENT_4.h: the quests QNO_TQ_ORNAMENT_3 and QNO_TQ_ORNAMENT_4.

// CQNO_TQ_ORNAMENT_3 (C131): the time bar item quest after QNO_TQ_ORNAMENT_2 (level 84, party
// level 94) at NPC_CH_ACCESSORY: the accept gives 30 ITEM_QNO_TQ_ORNAMENT_3_01 (once a game day
// again, page 10); each used within 300 of one of four places (region 0x8005) starts a
// 10-second time bar, then a 50 % chance of one _02 (10 needed, change-item mission kind 10).
// The pay takes _01 and _02.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_ORNAMENT_3)
    // 1 (vf01 0x8D6BE0; player, item): the use of _01 while running (7 / 1), never achieved,
    // below 10 _02, near a place, with a free slot: the time bar of 10 (data +4). TRUE when it
    // started.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, folded): QuestScript::ResumeWithoutTimeBar.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8D6510): the talk of NPC_CH_ACCESSORY.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (vf29 0x8D6F20, template Q012): _01 / _02 taken at the drop.
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29
    // 37 (sub_8C8770, folded): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8D6B10, group Q073): QuestScript::TimeBarItemRoll (50 %, "_13").
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
BASIC_QUEST_CLASS_END()

// The global object (0xD50950; dynamic initializer sub_8D6240, template Q001).
extern CQNO_TQ_ORNAMENT_3 g_QNO_TQ_ORNAMENT_3;

// CQNO_TQ_ORNAMENT_4 (C131): the tomb instance quest of CQNO_TQ_STONEBOARD_4 again (diffed;
// the shared bodies are QuestScript::TombTalk / TombKill / TombDropReset) after
// QNO_TQ_ORNAMENT_3 (level 84, party level 95) at NPC_CH_ACCESSORY: the party leader at the
// snake place (region 0x8005, 184 / 72 / 157, range 2000, same region) uses
// ITEM_QNO_TQ_ORNAMENT_4_04 (holding _01 too) to open the world INS_QNO_TQ_ORNAMENT_4 (31
// minutes) for the members in his region; one kill of MOB_QT_TQ_SNAKEGENERAL4 turns _01 / _04
// into _02 (taken by the pay). The accept gives _01 and _04 (no page 30). The OnSetupQuest
// handler (17) is registered by the setup.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_ORNAMENT_4)
    // 1 (vf01 0x8DAD20; player, item): the use of _04: at the snake place and in a shared party
    // the leader opens the instance (slot 103); _22 for a member, _21 without a shared party,
    // _23 out of range or region. Always 0.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8DA2A0): the talk of NPC_CH_ACCESSORY (QuestScript::TombTalk).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded; QNO_EU_EASTEU_21.cpp): QuestScript::StampDayThenEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8DA060, group Q083): QuestScript::TombKill.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 29 (vf29 0x8DAFE0, group Q084): QuestScript::TombDropReset (_01, _04, _02).
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded; QNO_TQ_BAEKRYOUNG_10.cpp): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8DA980): the party instance (QuestScript::CreatePartyInstance, 31 minutes,
    // the members in the leader's region).
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD50EC8; dynamic initializer sub_8D9C70, template Q001).
extern CQNO_TQ_ORNAMENT_4 g_QNO_TQ_ORNAMENT_4;

// The event handlers of the quest scripts of QNO_TQ_ORNAMENT_4 (RTTI namespace QNO_TQ_ORNAMENT_4).
namespace QNO_TQ_ORNAMENT_4
{
// QNO_TQ_ORNAMENT_4::OnSetupQuest (vftable 0xb37fa0): slot 1 0x8D9980 (C138: QUEST_ON_SETUP_INSTANCE);
// new'd (0x24 bytes) by CQNO_TQ_ORNAMENT_4::SetupConfig (C131), event 17.
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_TQ_ORNAMENT_4::OnDeadForGeneral1 (vftable 0xb37f4c): slot 1 0x8D7310.
QUEST_EVENT_HANDLER(OnDeadForGeneral1)
// QNO_TQ_ORNAMENT_4::OnDeadForGeneral2 (vftable 0xb37f58): slot 1 0x8D7470.
QUEST_EVENT_HANDLER(OnDeadForGeneral2)
// QNO_TQ_ORNAMENT_4::OnDeadForGeneral3 (vftable 0xb37f64): slot 1 0x8D75D0.
QUEST_EVENT_HANDLER(OnDeadForGeneral3)
// QNO_TQ_ORNAMENT_4::OnAfterActivated (vftable 0xb37f34): slot 1 0x8D7150.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676B4 the instance world of the quest (set by its SetupConfig).
// QNO_TQ_ORNAMENT_4::OnInstanceInvitaionAnswered (vftable 0xb37f28): slot 1 0x8D7030.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
// C138: the rest of the instance handler set.
extern DWORD g_dwQuestID; // 0xC8272C the quest ID of QNO_TQ_ORNAMENT_4 (0 until a handler of the quest looks it up).
// QNO_TQ_ORNAMENT_4::OnEnterWorld: slot 1 0x8D9230 (C138: QUEST_ON_ENTER_WORLD_INSTANCE_TQ); new'd by the
// OnSetupQuest (kind 0, event 3 of the player).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_ORNAMENT_4::OnLeaveWorld (0x28 bytes): slot 1 0x8D9190 (C138: QUEST_ON_LEAVE_WORLD_TIMER_TQ).
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the OnPartyStatusChanged
// QNO_TQ_ORNAMENT_4::OnPartyStatusChanged: slot 1 sub_8D7270 (folded; QUEST_ON_PARTY_STATUS_CHANGED with
// QUEST_PARTY_LEAVE_BAN).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
// QNO_TQ_ORNAMENT_4::OnEventZoneEntered: its own vftable, slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
// QNO_TQ_ORNAMENT_4::OnUpdate: the layer handler of event 19 (new'd by the OnEnterWorld); slot 1 0x8D7E20
// (C139 porter: QUEST_ON_UPDATE_TQ).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_ORNAMENT_4::OnDeadForGeneral4: the fourth general's death; slot 1 0x8D7730 (C139 porter:
// QUEST_ON_DEAD_FOR_GENERAL4).
QUEST_EVENT_HANDLER(OnDeadForGeneral4)
}  // namespace QNO_TQ_ORNAMENT_4
