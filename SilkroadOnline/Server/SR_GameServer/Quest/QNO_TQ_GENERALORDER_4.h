#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered

// QNO_TQ_GENERALORDER_4.h: the quest QNO_TQ_ORNAMENT_2, a CBasicQuest with a vftable of its own.
// Its own slots come with later chunks.

BASIC_QUEST_CLASS(CQNO_TQ_ORNAMENT_2)

// The global object (0xD503D8; dynamic initializer sub_8D5E70, template Q001).
extern CQNO_TQ_ORNAMENT_2 g_QNO_TQ_ORNAMENT_2;

BASIC_QUEST_CLASS(CQNO_TQ_GENERALORDER_1)

// The global object (0xD4F8E8; dynamic initializer sub_8D1E20, template Q001).
extern CQNO_TQ_GENERALORDER_1 g_QNO_TQ_GENERALORDER_1;

// The quest QNO_TQ_GENERALORDER_4 (C132): after QNO_TQ_GENERALORDER_3 (level 88, party level 90)
// at NPC_CH_GENARAL; a party instance quest (INS_QNO_TQ_GENERALORDER_4, 31 minutes) with one
// kill of MOB_QT_TQ_EASTGUARDIAN; the party leader opens it from the talk (page 20).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_GENERALORDER_4)
    // 22 (vf22 0x8D52F0): the talk of NPC_CH_GENARAL.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded; QNO_EU_EASTEU_21.cpp): QuestScript::StampDayThenEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8D5150): the kill missions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8D5920): QuestScript::CreatePartyInstance.
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
    // 104 (vf104 0x8D5BB0, group Q081): QuestScript::LeaderRaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD4FE60; dynamic initializer sub_8D4D80, template Q001).
extern CQNO_TQ_GENERALORDER_4 g_QNO_TQ_GENERALORDER_4;

// The event handlers of the quest scripts of QNO_TQ_GENERALORDER_4 (RTTI namespace QNO_TQ_GENERALORDER_4).
namespace QNO_TQ_GENERALORDER_4
{
// QNO_TQ_GENERALORDER_4::OnDeadForGeneral1 (vftable 0xb379d4): slot 1 0x8D23C0.
QUEST_EVENT_HANDLER(OnDeadForGeneral1)
// QNO_TQ_GENERALORDER_4::OnDeadForGeneral2 (vftable 0xb379e0): slot 1 0x8D2520.
QUEST_EVENT_HANDLER(OnDeadForGeneral2)
// QNO_TQ_GENERALORDER_4::OnDeadForGeneral3 (vftable 0xb379ec): slot 1 0x8D2680.
QUEST_EVENT_HANDLER(OnDeadForGeneral3)
// QNO_TQ_GENERALORDER_4::OnAfterActivated (vftable 0xb379bc): slot 1 0x8D22A0.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676B0 the instance world of the quest (set by its SetupConfig).
// QNO_TQ_GENERALORDER_4::OnInstanceInvitaionAnswered (vftable 0xb379b0): slot 1 0x8D2180.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
// QNO_TQ_GENERALORDER_4::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C138: slot 1
// 0x8D4A90, QUEST_ON_SETUP_INSTANCE).
QUEST_EVENT_HANDLER(OnSetupQuest)
// C138: the rest of the instance handler set.
extern DWORD g_dwQuestID; // 0xC82728 the quest ID of QNO_TQ_GENERALORDER_4 (0 until a handler of the quest looks it up).
// QNO_TQ_GENERALORDER_4::OnEnterWorld: slot 1 0x8D4340 (C138: QUEST_ON_ENTER_WORLD_INSTANCE_TQ); new'd by the
// OnSetupQuest (kind 0, event 3 of the player).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_GENERALORDER_4::OnLeaveWorld (0x28 bytes): slot 1 0x8D42A0 (C138: QUEST_ON_LEAVE_WORLD_TIMER_TQ).
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the OnPartyStatusChanged
// QNO_TQ_GENERALORDER_4::OnPartyStatusChanged: slot 1 sub_8D7270 (folded; QUEST_ON_PARTY_STATUS_CHANGED with
// QUEST_PARTY_LEAVE_BAN).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
// QNO_TQ_GENERALORDER_4::OnEventZoneEntered: its own vftable, slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
// QNO_TQ_GENERALORDER_4::OnUpdate: the layer handler of event 19 (new'd by the OnEnterWorld); slot 1 0x8D2F00
// (C139 porter: QUEST_ON_UPDATE_TQ).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_GENERALORDER_4::OnDeadForGeneral4: the fourth general's death; slot 1 0x8D27E0 (C139 porter:
// QUEST_ON_DEAD_FOR_GENERAL4).
QUEST_EVENT_HANDLER(OnDeadForGeneral4)
}  // namespace QNO_TQ_GENERALORDER_4
