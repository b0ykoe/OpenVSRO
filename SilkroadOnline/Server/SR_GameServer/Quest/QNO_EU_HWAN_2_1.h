#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QHwan2x.h"
#include "SR_GameServer/Quest/QHwan16.h"

// QNO_EU_HWAN_2_1.h: the quest QNO_CH_HWAN_2_6 (C140 porter; CQHwan16<TQuest>, QHwan16.h):
// after QNO_CH_HWAN_2_5 (level and party level 100) NPC_CH_SHAMAN gives it, NPC_CH_GENARAL
// takes ITEM_QNO_CH_HWAN_2_5_02 (a deliver mission with two talk pages; slot 103 pays the
// quest and updates the Hwan level with 2).
class CQNO_CH_HWAN_2_6 : public CQHwan16<CQNO_CH_HWAN_2_6>
{
public:
    explicit CQNO_CH_HWAN_2_6(const char* pszCodeName)
        : CQHwan16<CQNO_CH_HWAN_2_6>(pszCodeName)
    {
    }

    static const sQHwan16Text s_Text;
};

// The global object (0xD5DE98; dynamic initializer sub_9057B0, template Q001).
extern CQNO_CH_HWAN_2_6 g_QNO_CH_HWAN_2_6;

// The quest QNO_CH_HWAN_2_5 (C134): CQNO_EU_HWAN_1_5's shape (diffed) after QNO_CH_HWAN_2_4
// (level and party level 100) at NPC_CH_SHAMAN: INS_QNO_CH_HWAN_2_5 (12 minutes), one kill of
// MOB_QT_CH_CHARGHOST_02 (kind 2; the kill mission's +109 / +10D are not set), then
// ITEM_QNO_CH_HWAN_2_5_01 brought back (kind 4); the pay removes ITEM_QNO_CH_HWAN_2_5_02.
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_HWAN_2_5)
    // 22 (vf22 0x904FA0, group Q028): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8F7E70, folded): QuestScript::HwanKillMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_9055D0, folded): QuestScript::CountDownInWorld (tick text).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x905410, group Q029): QuestScript::CreateJobInstance without the job test.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD5D920; dynamic initializer sub_904B80, template Q001).
extern CQNO_CH_HWAN_2_5 g_QNO_CH_HWAN_2_5;

// The quest QNO_EU_HWAN_2_1 (C132): CQNO_CH_HWAN_2_1 with the Europe texts (diffed): after
// QNO_EU_HWAN_1_6 (level and party level 100) at NPC_EU_GENERAL; an instance quest
// (INS_QNO_EU_HWAN_2_1, 15 minutes, job state 4). One kill of MOB_QT_EU_SOLDIER_02_1 (kind 2)
// and the catch-style mission (kind 8: 50 x ITEM_QNO_EU_WHAN_2_1_01; its NPC and contents are
// the CH ones, as in the binary). Killing MOB_QT_EU_SOLDIER_02_1 / _02_2 wakes the soldier of
// the world layer.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_HWAN_2_1)
    // 1 (vf01 0x908190, group Q106).
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x907B40, group Q104): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (vf29 0x908100, group Q105).
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);   // 29
    // 32 (sub_90B300, folded; QNO_EU_HWAN_2_5.cpp): QuestScript::CountDownInWorld.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 41 (vf41 0x9081E0): QuestScript::WakeLayerSoldier.
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob);  // 41
    // 42 (sub_908350, folded; defined here by address): QuestScript::ResendInstanceTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x907FD0, group Q026): QuestScript::CreateJobInstance.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD5E410; dynamic initializer sub_9076E0, template Q001).
extern CQNO_EU_HWAN_2_1 g_QNO_EU_HWAN_2_1;

// The quest QNO_CH_HWAN_2_4 (C136; CQHwan24<TQuest>, QHwan2x.h): after QNO_CH_HWAN_2_3, level 100, at
// NPC_CH_SHAMAN (the CH items).
class CQNO_CH_HWAN_2_4 : public CQHwan24<CQNO_CH_HWAN_2_4>
{
public:
    explicit CQNO_CH_HWAN_2_4(const char* pszCodeName)
        : CQHwan24<CQNO_CH_HWAN_2_4>(pszCodeName)
    {
    }

    static const sQHwan2xText s_Text;
};

// The global object (0xD5D3A8; dynamic initializer sub_9033A0, template Q001).
extern CQNO_CH_HWAN_2_4 g_QNO_CH_HWAN_2_4;

// The event handlers of the quest scripts of QNO_CH_HWAN_2_5 (RTTI namespace QNO_CH_HWAN_2_5).
namespace QNO_CH_HWAN_2_5
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676E4 the instance world of the quest (set by its SetupConfig).
// QNO_CH_HWAN_2_5::OnInstanceInvitaionAnswered (vftable 0xb3c130): slot 1 0x903A40.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82770 the quest ID of QNO_CH_HWAN_2_5 (0 until a handler of the quest looks it up).
// QNO_CH_HWAN_2_5::OnLeaveWorld (vftable 0xb3c154): slot 1 0x904340.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_CH_HWAN_2_5::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C139 porter:
// slot 1 0x904860, QUEST_ON_SETUP_INSTANCE_TIME).
QUEST_EVENT_HANDLER(OnSetupQuest)
// C139 porter: the rest of the ghost instance handler set.
// QNO_CH_HWAN_2_5::OnEnterWorld (vftable 0xb3c160): slot 1 0x9043F0 (QUEST_ON_ENTER_WORLD_HWAN); new'd by
// the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_CH_HWAN_2_5::OnUpdate (vftable 0xb3c148): the layer handler of event 19; slot 1 0x903CD0
// (QUEST_ON_UPDATE_HWAN_GHOST).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_CH_HWAN_2_5::OnDeadForGhost (vftable 0xb3c13c): kind 0, event 2 of the ghost; slot 1 0x903AA0
// (template Q027, QUEST_ON_DEAD_FOR_GHOST).
QUEST_EVENT_HANDLER(OnDeadForGhost)
// QNO_CH_HWAN_2_5::OnEventZoneEntered (vftable 0xb3c124): slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_CH_HWAN_2_5

// The event handlers of the quest scripts of QNO_EU_HWAN_2_1 (RTTI namespace QNO_EU_HWAN_2_1).
namespace QNO_EU_HWAN_2_1
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676E8 the instance world of the quest (set by its SetupConfig).
// QNO_EU_HWAN_2_1::OnInstanceInvitaionAnswered (vftable 0xb3c4d4): slot 1 0x905FC0.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82774 the quest ID of QNO_EU_HWAN_2_1 (0 until a handler of the quest looks it up).
// QNO_EU_HWAN_2_1::OnLeaveWorld (vftable 0xb3c510): slot 1 0x906E60.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_EU_HWAN_2_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; Provided by chunk
// 140: slot 1 0x9073C0).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_HWAN_2_1::OnTimer_Second (new'd with 0x24 bytes by slot 41: kind 1, event 31 of the
// woken soldier, once after 10000 ms; C139 porter: slot 1 0x906230, template Q103,
// QUEST_ON_TIMER_WAKE_SOLDIER).
QUEST_EVENT_HANDLER(OnTimer_Second)
// QNO_EU_HWAN_2_1::OnDeadForSoldier_2_1 (C139 porter): kind 0, event 2 of MOB_QT_EU_SOLDIER_02_1
// (new'd by the OnUpdate); slot 1 0x906020 (template Q025, QUEST_ON_DEAD_FOR_SOLDIER).
QUEST_EVENT_HANDLER(OnDeadForSoldier_2_1)
// QNO_EU_HWAN_2_1::OnDeadForSoldier_2_2 (C139 porter): kind 0, event 2 of MOB_QT_EU_SOLDIER_02_2
// (new'd by the OnUpdate); slot 1 0x906190 (template Q102, QUEST_ON_DEAD_FOR_SOLDIER_RESPAWN).
QUEST_EVENT_HANDLER(OnDeadForSoldier_2_2)
// QNO_EU_HWAN_2_1::OnEnterWorld (C140 porter): slot 1 0x906F10 (QUEST_ON_ENTER_WORLD_SOLDIER); new'd by the
// OnSetupQuest (kind 0, event 3; slot 1 0x9073C0, QUEST_ON_SETUP_INSTANCE_TIME_WORLD).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_HWAN_2_1::OnUpdate (C140 porter): the layer handler of event 19; slot 1 0x9062D0
// (QUEST_ON_UPDATE_HWAN_SOLDIER).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_HWAN_2_1::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_EU_HWAN_2_1
