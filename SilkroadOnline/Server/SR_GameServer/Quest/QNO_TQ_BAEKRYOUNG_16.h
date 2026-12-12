#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QuestBase.h"         // COnEventZoneEntered

// QNO_TQ_BAEKRYOUNG_16.h: the quest QNO_CH_HWAN_1_2, a CBasicQuest with a vftable of its own.
// Its own slots come with later chunks.

BASIC_QUEST_CLASS(CQNO_CH_HWAN_1_2)

// The global object (0xD57138; dynamic initializer sub_8F2E10, template Q001).
extern CQNO_CH_HWAN_1_2 g_QNO_CH_HWAN_1_2;

// The quest QNO_TQ_BAEKRYOUNG_12 (C138): after QNO_TQ_BAEKRYOUNG_11 (level 89, party level 99)
// at NPC_CH_GENARAL_SP: every counted kill of MOB_TQ_SNAKEMAN (kind 2) turns one
// ITEM_QNO_TQ_BAEKRYEONG_11_03 into one ITEM_QNO_TQ_BAEKRYEONG_12_01 (100 needed, kind 10); the
// NPC takes 100 _11_03 (kind 4).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_12)
    // 24 (vf24 0x8E4FC0; player, event, kind, the monster): the kill missions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24

    // sub_8E4E70 (player in esi, the quest pushed): the item exchange of a counted kill
    // (CQNO_RM_FLYSHIP2_2::ExchangeKillItem's code, diffed).
    int ExchangeKillItem(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD54AF0; dynamic initializer sub_8E4A80, template Q001).
extern CQNO_TQ_BAEKRYOUNG_12 g_QNO_TQ_BAEKRYOUNG_12;

// The quest QNO_TQ_BAEKRYOUNG_13 (C133 porter): after QNO_TQ_BAEKRYOUNG_12 (level 89, party
// level 99) at NPC_CH_GENARAL_SP, the second NPC NPC_CH_QT_FLAMEMASTER in the instance
// INS_QNO_TQ_BAEKRYEONG_13 (one minute); the accept gives ITEM_QNO_TQ_BAEKRYEONG_13_01, the
// item delivered to the flame master (kind 3) and paid there. The event 24 timer (m_byTimerKind
// 2). Own slots 103 .. 106.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_13)
    // 22 (sub_8E6440, folded; this .obj): QuestScript::TwoNPCTalk (slots 103 / 104).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 28 (vf28 0x8E6C40, group Q087; __stdcall, this is not read): "_09" to the object.
    virtual int OnEvent07(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);   // 28
    // 29 (sub_8FA980, folded; QNO_EU_HWAN_1_1.cpp): QuestScript::ResetDialogQuest without an item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8E64C0): the talk of NPC_CH_GENARAL_SP (accept, enter the instance).
    virtual INT_PTR OnFirstNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 103
    // 104 (vf104 0x8E6900): the talk of NPC_CH_QT_FLAMEMASTER (the reward and the pay).
    virtual INT_PTR OnSecondNPCTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 104
    // 105 (vf105 0x8E6AD0, group Q044): QuestScript::CreateInstanceUnchecked, one minute.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 105
    // 106 (vf106 0x8E6BB0, group Q086): QuestScript::RaiseInstance (slot 105).
    virtual int EnterInstance(IGObj* pPlayer);                              // 106
BASIC_QUEST_CLASS_END()

// The global object (0xD55068; dynamic initializer sub_8E60A0, template Q001).
extern CQNO_TQ_BAEKRYOUNG_13 g_QNO_TQ_BAEKRYOUNG_13;

// The quest QNO_TQ_BAEKRYOUNG_14 (C141): after QNO_TQ_BAEKRYOUNG_13 (level 89, party level 99) at
// NPC_CH_GENARAL_SP; the catch mission (kind 8, 30) of NPC_CH_QT_FLAMEMASTER_COS (15) in the
// instance INS_QNO_TQ_BAEKRYEONG_14 (32 minutes); the event 17 handler OnSetupQuest. The shape of
// CQNO_TQ_BAEKRYOUNG_16 (slots 32 / 39 / 42 / 104 are the same bodies by identical code folding;
// slots 22 / 23 / 29 / 103 are one copy per quest of the QuestScript helpers).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_14)
    // 22 (vf22 0x8E8890): QuestScript::InstanceRewardTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (vf23 0x8E8C80): QuestScript::RestartThenEvent05 (not started again after the base).
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 28 (vf28 0x8E8C60, group Q087; __stdcall, this is not read): "_09" to the object.
    virtual int OnEvent07(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);   // 28
    // 29 (vf29 0x8E8B80): QuestScript::ResetInstancePair with QNO_TQ_BAEKRYOUNG_13.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_8EC2B0, folded with BAEKRYOUNG_16): QuestScript::InstanceCatchTick.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (sub_8EC3E0, folded with BAEKRYOUNG_16): QuestScript::InstanceCatchLost.
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8EC4C0, folded with BAEKRYOUNG_16): QuestScript::InstanceCatchRespawn.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8E87B0, group Q044): QuestScript::CreateInstanceUnchecked, 32 minutes.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_8EBDB0, folded with BAEKRYOUNG_16): QuestScript::RaiseInstance without the
    // world test.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD555E0; dynamic initializer sub_8E8440, template Q001).
extern CQNO_TQ_BAEKRYOUNG_14 g_QNO_TQ_BAEKRYOUNG_14;

// The quest QNO_TQ_BAEKRYOUNG_15 (C135): after QNO_TQ_BAEKRYOUNG_14 (level 88, party level 98) at
// NPC_CH_GENARAL_SP; an instance quest (INS_QNO_TQ_BAEKRYEONG_15, 5 minutes): a dialog mission
// (kind 6) at NPC_CH_SINMU; the event 17 handler OnSetupQuest.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_15)
    // 22 (vf22 0x8E9F20; from the asm): the talk of NPC_CH_GENARAL_SP.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (sub_8FA980, folded; QNO_EU_HWAN_1_1.cpp): QuestScript::ResetDialogQuest without an
    // item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8EA390, group Q044): QuestScript::CreateInstanceUnchecked, 5 minutes.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD55B58; dynamic initializer sub_8E9B40, template Q001).
extern CQNO_TQ_BAEKRYOUNG_15 g_QNO_TQ_BAEKRYOUNG_15;

// The quest QNO_TQ_BAEKRYOUNG_16 (C133 porter): after QNO_TQ_BAEKRYOUNG_15 (level 89, party
// level 99) at NPC_CH_MOONSHADOW (second NPC NPC_CH_GENARAL_SP); the catch mission (kind 8,
// 30) of NPC_CH_QT_MOONSHADOW_COS (15) in the instance INS_QNO_TQ_BAEKRYEONG_16_1 (35 minutes).
// The shape of CQNO_TQ_BAEKRYOUNG_14 (its slots 32 / 39 / 42 / 104 are the same bodies by
// identical code folding; the shared bodies are QuestScript helpers). Own slot 103.
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_16)
    // 22 (vf22 0x8EBE30): QuestScript::InstanceRewardTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (vf23 0x8EC220): QuestScript::RestartThenEvent05 (started again after the base).
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 28 (vf28 0x8EC200, group Q087; __stdcall, this is not read): "_09" to the object.
    virtual int OnEvent07(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);   // 28
    // 29 (vf29 0x8EC120): QuestScript::ResetInstancePair with QNO_TQ_BAEKRYOUNG_15.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_8EC2B0, folded with BAEKRYOUNG_14): QuestScript::InstanceCatchTick.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (sub_8EC3E0, folded with BAEKRYOUNG_14): QuestScript::InstanceCatchLost.
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8EC4C0, folded with BAEKRYOUNG_14): QuestScript::InstanceCatchRespawn.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8EBCD0, group Q044): QuestScript::CreateInstanceUnchecked, 35 minutes.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_8EBDB0, folded with BAEKRYOUNG_14): QuestScript::RaiseInstance without the
    // world test.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD560D0; dynamic initializer sub_8EB940, template Q001).
extern CQNO_TQ_BAEKRYOUNG_16 g_QNO_TQ_BAEKRYOUNG_16;

// The quest QNO_TQ_BAEKRYOUNG_17 (C128): after QNO_TQ_BAEKRYOUNG_16 (level 90, party level 100)
// at NPC_CH_MOONSHADOW; a party instance quest over three instance worlds
// (INS_QNO_TQ_BAEKRYEONG_17_1 .. 3, g_aBaekryoung17WorldLayer; 23 minutes). One kill of
// MOB_QT_TQ_WHITESNAKE (kind 2) turns ITEM_QNO_TQ_BAEKRYEONG_17_01 into _02; the pay gives exp
// and a ring with two magic options (slot 105).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_17)
    // 22 (vf22 0x8EFE00): the talk of NPC_CH_MOONSHADOW.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded; QNO_EU_EASTEU_21.cpp): QuestScript::StampDayThenEvent05.
    // C131 class fix (the slot was missing).
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8EFBD0): the kill mission; _01 turns into _02.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 29 (vf29 0x8F0AF0): the quest dropped (m_bStarted 1, as the binary).
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded; QNO_TQ_BAEKRYOUNG_10.cpp): QuestScript::KeepEvent26Value.
    // C131 class fix (the slot was missing).
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8F0680): QuestScript::CreatePartyInstance with world 0 of the table.
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
    // 104 (vf104 0x8F0970, group Q081): QuestScript::LeaderRaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
    // 105 (vf105 0x8F0B90): GiveRing.
    virtual int PayRing(IGObj* pPlayer);                                    // 105

    // sub_8F0BA0 (player in esi): the ring of the player's country with MATTR_LUCK and
    // MATTR_ATHANASIA (value 3, set). 1 when it was added.
    static int GiveRing(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD56648; dynamic initializer sub_8EF710, template Q001).
extern CQNO_TQ_BAEKRYOUNG_17 g_QNO_TQ_BAEKRYOUNG_17;

// The quest QNO_CH_HWAN_1_1 (C132): level and party level 95, the country flag (country 0) at
// NPC_CH_GENARAL; an instance quest (INS_QNO_CH_HWAN_1_1, 12 minutes, job state 4) with one
// kill of MOB_QT_CH_SOLDIER_01_1 (kind 2).
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_HWAN_1_1)
    // 22 (vf22 0x8F27E0, group Q088): QuestScript::HwanItemTalk without an item.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (sub_8FA980, folded): QuestScript::ResetDialogQuest without an item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_90B300, folded): QuestScript::CountDownInWorld.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 42 (sub_908350, folded): QuestScript::ResendInstanceTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8F2BA0, group Q026): QuestScript::CreateJobInstance (12 minutes).
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD56BC0; dynamic initializer sub_8F2470, template Q001).
extern CQNO_CH_HWAN_1_1 g_QNO_CH_HWAN_1_1;

// The event handlers of the quest scripts of QNO_TQ_BAEKRYEOUNG_13 (RTTI namespace QNO_TQ_BAEKRYEOUNG_13).
namespace QNO_TQ_BAEKRYEOUNG_13
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676C0 the instance world of the quest (set by its SetupConfig).
// QNO_TQ_BAEKRYEOUNG_13::OnInstanceInvitaionAnswered (vftable 0xb39438): slot 1 0x8E5140.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82738 the quest ID of QNO_TQ_BAEKRYEOUNG_13 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYEOUNG_13::OnLeaveWorld (vftable 0xb39474): slot 1 0x8E5770. C138: new'd with 0x28
// bytes by the OnEnterWorld; its constructor leaves +24 unwritten (not read).
QUEST_EVENT_HANDLER_1(OnLeaveWorld, DWORD, m_dw24)
// QNO_TQ_BAEKRYEOUNG_13::OnEnterWorld (C138): slot 1 0x8E5820 (QUEST_ON_ENTER_WORLD_SCRIPT); new'd
// by the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYEOUNG_13::OnUpdate (C138): the layer handler of event 19; slot 1 0x8E51A0 (C139
// porter).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYEOUNG_13::OnScriptStarted (vftable 0xb39450; C139 porter): slot 1 ReturnConst_0_4
// 0x537ED0 (folded: COnInstanceInvitaionAnswered::Handle, 0); kind 1, event 26 (new'd by the
// OnUpdate).
class OnScriptStarted : public COnInstanceInvitaionAnswered
{
};
// QNO_TQ_BAEKRYEOUNG_13::OnBodyModeChanged (vftable 0xb3945c; C139 porter): slot 1
// ReturnConst_0_4 (folded, 0); kind 1, event 27 (new'd by the OnUpdate).
class OnBodyModeChanged : public COnInstanceInvitaionAnswered
{
};
// QNO_TQ_BAEKRYEOUNG_13::OnAfterActivated (vftable 0xb39444): slot 1 ReturnConst_0_4 0x537ED0
// (folded: COnInstanceInvitaionAnswered::Handle, 0); kind 1, event 23.
class OnAfterActivated : public COnInstanceInvitaionAnswered
{
};
// QNO_TQ_BAEKRYEOUNG_13::OnEventZoneEntered (vftable 0xb3942c): slot 1 ReturnConst_3 0x8DBAA0
// (folded: COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
// QNO_TQ_BAEKRYEOUNG_13::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C138: slot 1
// 0x8E5DB0, QUEST_ON_SETUP_INSTANCE_NAMED).
QUEST_EVENT_HANDLER(OnSetupQuest)
}  // namespace QNO_TQ_BAEKRYEOUNG_13

// The event handlers of the quest scripts of QNO_TQ_BAEKRYEOUNG_14 (RTTI namespace QNO_TQ_BAEKRYEOUNG_14).
namespace QNO_TQ_BAEKRYEOUNG_14
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676C4 the instance world of the quest (set by its SetupConfig).
// QNO_TQ_BAEKRYEOUNG_14::OnInstanceInvitaionAnswered (vftable 0xb39658): slot 1 0x8E6DA0.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
// C138: the rest of the handler set (CQNO_TQ_BAEKRYOUNG_14::SetupConfig, a later chunk, registers
// the OnSetupQuest).
extern DWORD g_dwQuestID; // 0xC8273C the quest ID of QNO_TQ_BAEKRYOUNG_14 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYEOUNG_14::OnSetupQuest: slot 1 0x8E8110 (C138).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_TQ_BAEKRYEOUNG_14::OnEnterWorld: slot 1 0x8E7C60 (C138: QUEST_ON_ENTER_WORLD_SCRIPT_B14).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYEOUNG_14::OnLeaveWorld (new'd with 0x28 bytes, +24 unwritten): slot 1 0x8E7BC0
// (C138).
QUEST_EVENT_HANDLER_1(OnLeaveWorld, DWORD, m_dw24)
// QNO_TQ_BAEKRYEOUNG_14::OnUpdate: the layer handler of event 19; slot 1 0x8E6E00 (C139
// porter).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYEOUNG_14::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_TQ_BAEKRYEOUNG_14

// The event handlers of the quest scripts of QNO_TQ_BAEKRYOUNG_15 (RTTI namespace QNO_TQ_BAEKRYOUNG_15).
namespace QNO_TQ_BAEKRYOUNG_15
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676C8 the instance world of the quest (set by its SetupConfig).
// QNO_TQ_BAEKRYOUNG_15::OnInstanceInvitaionAnswered (vftable 0xb39848): slot 1 0x8E8E40.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82740 the quest ID of QNO_TQ_BAEKRYOUNG_15 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYOUNG_15::OnLeaveWorld (vftable 0xb3986c): slot 1 0x8E9210.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_TQ_BAEKRYOUNG_15::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; slot 1
// 0x8E9850, QUEST_ON_SETUP_INSTANCE (C140 porter)).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_TQ_BAEKRYOUNG_15::OnEnterWorld (vftable 0xb39878; C140 porter): slot 1 0x8E92C0
// (QUEST_ON_ENTER_WORLD_SCRIPT with OnAfterActivated); new'd by the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYOUNG_15::OnUpdate (vftable 0xb39860; C140 porter): the layer handler of event 19;
// slot 1 0x8E8EA0.
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYOUNG_15::OnAfterActivated (vftable 0xb39854): slot 1 ReturnConst_0_4 0x537ED0
// (folded: COnInstanceInvitaionAnswered::Handle, 0); kind 1, event 23.
class OnAfterActivated : public COnInstanceInvitaionAnswered
{
};
// QNO_TQ_BAEKRYOUNG_15::OnEventZoneEntered (vftable 0xb3983c): slot 1 ReturnConst_3 0x8DBAA0
// (folded: COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_TQ_BAEKRYOUNG_15

// The event handlers of the quest scripts of QNO_TQ_BAEKRYEOUNG_16 (RTTI namespace QNO_TQ_BAEKRYEOUNG_16).
namespace QNO_TQ_BAEKRYEOUNG_16
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676CC the instance world of the quest (set by its SetupConfig).
// QNO_TQ_BAEKRYEOUNG_16::OnInstanceInvitaionAnswered (vftable 0xb39a48): slot 1 0x8EA5B0.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82744 the quest ID of QNO_TQ_BAEKRYEOUNG_16 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYEOUNG_16::OnLeaveWorld (vftable 0xb39a60): slot 1 0x8EB0B0.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_TQ_BAEKRYEOUNG_16::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; slot 1
// 0x8EB610, QUEST_ON_SETUP_INSTANCE_STATUS (C140 porter)).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_TQ_BAEKRYEOUNG_16::OnEnterWorld (vftable 0xb39a6c; C140 porter): slot 1 0x8EB160
// (QUEST_ON_ENTER_WORLD_SCRIPT_B14); new'd by the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYEOUNG_16::OnUpdate (vftable 0xb39a54; C140 porter): the layer handler of event
// 19; slot 1 0x8EA610.
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYEOUNG_16::OnEventZoneEntered (vftable 0xb39a3c): slot 1 ReturnConst_3 0x8DBAA0
// (folded: COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_TQ_BAEKRYEOUNG_16

// The event handlers of the quest scripts of QNO_CH_HWAN_1_1 (RTTI namespace QNO_CH_HWAN_1_1).
namespace QNO_CH_HWAN_1_1
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676D0 the instance world of the quest (set by its SetupConfig).
// QNO_CH_HWAN_1_1::OnInstanceInvitaionAnswered (vftable 0xb39e6c): slot 1 0x8F0F60.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC8274C the quest ID of QNO_CH_HWAN_1_1 (0 until a handler of the quest looks it up).
// QNO_CH_HWAN_1_1::OnLeaveWorld (vftable 0xb39e90): slot 1 0x8F1BD0.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_CH_HWAN_1_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; Provided by chunk
// 139: slot 1 0x8F2130).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_CH_HWAN_1_1::OnDeadForSoldier_1_1 (C139 porter): kind 0, event 2 of MOB_QT_CH_SOLDIER_01_1 (new'd by the OnUpdate);
// slot 1 0x8F0FC0 (template Q025, QUEST_ON_DEAD_FOR_SOLDIER).
QUEST_EVENT_HANDLER(OnDeadForSoldier_1_1)
// QNO_CH_HWAN_1_1::OnEnterWorld (C140 porter): slot 1 0x8F1C80 (QUEST_ON_ENTER_WORLD_SOLDIER); new'd by the
// OnSetupQuest (kind 0, event 3; slot 1 0x8F2130, QUEST_ON_SETUP_INSTANCE_TIME_WORLD).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_CH_HWAN_1_1::OnUpdate (C140 porter): the layer handler of event 19; slot 1 0x8F1130
// (QUEST_ON_UPDATE_HWAN_SOLDIER).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_CH_HWAN_1_1::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_CH_HWAN_1_1

// The event handlers of the quest scripts of QNO_TQ_BAEKRYOUNG_17 (RTTI namespace QNO_TQ_BAEKRYOUNG_17).
namespace QNO_TQ_BAEKRYOUNG_17
{
// QNO_TQ_BAEKRYOUNG_17::OnAfterActivated (vftable 0xb39c44): slot 1 0x8EC8D0.
QUEST_EVENT_HANDLER(OnAfterActivated)
// QNO_TQ_BAEKRYOUNG_17::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; slot 1
// 0x8EF420 (C140 porter)).
QUEST_EVENT_HANDLER(OnSetupQuest)
// C140 porter: the rest of the handler set. The quest's worlds are g_aBaekryoung17WorldLayer;
// the world of a player is entry m_bStarted - 1 of its quest data (m_bStarted is the dungeon
// stage 1 .. 3 here).
extern DWORD g_dwQuestID; // 0xC82748 the quest ID of QNO_TQ_BAEKRYOUNG_17 (0 until a handler of the quest looks it up).
// QNO_TQ_BAEKRYOUNG_17::OnInstanceInvitaionAnswered (vftable 0xb39c38): slot 1 0x8EC790.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
// QNO_TQ_BAEKRYOUNG_17::OnEnterWorld (vftable 0xb39c98): slot 1 0x8EEC70.
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_TQ_BAEKRYOUNG_17::OnLeaveWorld (vftable 0xb39c8c, 0x28 bytes): slot 1 0x8EEBB0.
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the OnPartyStatusChanged
// QNO_TQ_BAEKRYOUNG_17::OnPartyStatusChanged (vftable 0xb39c50): slot 1 sub_8D7270 (folded;
// QUEST_ON_PARTY_STATUS_CHANGED with BanToDefaultWorld).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
// QNO_TQ_BAEKRYOUNG_17::OnEventZoneEntered (vftable 0xb39c2c): slot 1 ReturnConst_3 0x8DBAA0
// (folded: COnEventZoneEntered::Handle).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
// QNO_TQ_BAEKRYOUNG_17::OnUpdate (vftable 0xb39c80): the layer handler of event 19; slot 1
// 0x8ED660.
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_TQ_BAEKRYOUNG_17::OnDeadForFlameMaster / OnDeadForBlackSnake / OnDeadForWhiteSnake
// (vftables 0xb39c5c / 0xb39c68 / 0xb39c74): kind 0, event 2 of the three uniques (new'd by
// the OnUpdate); slot 1 0x8EC9F0 / 0x8ECC50 / 0x8ECEB0.
QUEST_EVENT_HANDLER(OnDeadForFlameMaster)
QUEST_EVENT_HANDLER(OnDeadForBlackSnake)
QUEST_EVENT_HANDLER(OnDeadForWhiteSnake)
}  // namespace QNO_TQ_BAEKRYOUNG_17
