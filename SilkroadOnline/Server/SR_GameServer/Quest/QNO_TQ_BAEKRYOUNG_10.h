#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered

// QNO_TQ_BAEKRYOUNG_10.h: the quest QNO_TQ_BAEKRYOUNG_11, a CBasicQuest with a vftable of its own.
// Its own slots come with later chunks.

BASIC_QUEST_CLASS(CQNO_TQ_BAEKRYOUNG_11)

// The global object (0xD54578; dynamic initializer sub_8E46A0, template Q001).
extern CQNO_TQ_BAEKRYOUNG_11 g_QNO_TQ_BAEKRYOUNG_11;

BASIC_QUEST_CLASS(CQNO_TQ_BAEKRYOUNG_9)

// The global object (0xD53A88; dynamic initializer sub_8E2C80, template Q001).
extern CQNO_TQ_BAEKRYOUNG_9 g_QNO_TQ_BAEKRYOUNG_9;

// The quest QNO_TQ_BAEKRYOUNG_10 (C133): after QNO_TQ_BAEKRYOUNG_9 (level 88, party level 98) at
// NPC_CH_GENARAL_SP; a dialog mission at NPC_CH_SINMU; an instance quest
// (INS_QNO_TQ_BAEKRYEONG_10, 45 s).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_10)
    // 22 (vf22 0x8E4000): the talk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (sub_8FA980, folded): QuestScript::ResetDialogQuest without an item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded; this .obj): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8E4480, group Q044): QuestScript::CreateInstanceUnchecked (45 s).
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD54000; dynamic initializer sub_8E3BE0, template Q001).
extern CQNO_TQ_BAEKRYOUNG_10 g_QNO_TQ_BAEKRYOUNG_10;

// The event handlers of the quest scripts of QNO_TQ_BAEKRYEOUNG_10 (RTTI namespace QNO_TQ_BAEKRYEOUNG_10).
namespace QNO_TQ_BAEKRYEOUNG_10
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676BC the instance world of the quest (set by its SetupConfig).
// QNO_TQ_BAEKRYEOUNG_10::OnInstanceInvitaionAnswered (vftable 0xb38f08): slot 1 0x8E3070.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82734 the quest ID of QNO_TQ_BAEKRYEOUNG_10 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYEOUNG_10::OnLeaveWorld (vftable 0xb38f20): slot 1 0x8E33C0. C138: new'd with 0x28
// bytes by the OnEnterWorld; its constructor leaves +24 unwritten (not read).
QUEST_EVENT_HANDLER_1(OnLeaveWorld, DWORD, m_dw24)
// QNO_TQ_BAEKRYEOUNG_10::OnEnterWorld (C138): slot 1 0x8E3470 (QUEST_ON_ENTER_WORLD_SCRIPT); new'd
// by the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYEOUNG_10::OnUpdate (C138): the layer handler of event 19; slot 1 0x8E30D0.
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYEOUNG_10::OnEventZoneEntered (vftable 0xb38efc): slot 1 ReturnConst_3 0x8DBAA0
// (folded: COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
// QNO_TQ_BAEKRYEOUNG_10::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C138: slot 1
// 0x8E38F0, QUEST_ON_SETUP_INSTANCE_NAMED).
QUEST_EVENT_HANDLER(OnSetupQuest)
}  // namespace QNO_TQ_BAEKRYEOUNG_10
