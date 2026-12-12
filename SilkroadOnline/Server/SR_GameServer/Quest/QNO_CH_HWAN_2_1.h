#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QHwan141.h"
#include "SR_GameServer/Quest/QHwan16.h"

namespace Quest { class CGameServer; }

// QNO_CH_HWAN_2_1.h: the quests of this .obj.

// The quest QNO_EU_HWAN_1_6 (C135; CQHwan16<TQuest>, QHwan16.h): after QNO_EU_HWAN_1_5 (level and
// party level 95) NPC_EU_WITCH gives it, NPC_EU_GENERAL takes ITEM_QNO_CH_HWAN_1_5_02 (a deliver
// mission with two talk pages; slot 103 pays the quest).
class CQNO_EU_HWAN_1_6 : public CQHwan16<CQNO_EU_HWAN_1_6>
{
public:
    explicit CQNO_EU_HWAN_1_6(const char* pszCodeName)
        : CQHwan16<CQNO_EU_HWAN_1_6>(pszCodeName)
    {
    }

    static const sQHwan16Text s_Text;
};

// The global object (0xD5BDC8; dynamic initializer sub_8FF9F0, template Q001).
extern CQNO_EU_HWAN_1_6 g_QNO_EU_HWAN_1_6;

// The quest QNO_EU_HWAN_1_5 (C133): QNO_CH_HWAN_1_5 after QNO_EU_HWAN_1_4_1 at NPC_EU_WITCH,
// INS_QNO_EU_HWAN_1_5, ITEM_QNO_EU_HWAN_1_5_01 and the EU texts (the CH ghost and pay item
// ITEM_QNO_CH_HWAN_1_5_02 kept).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_HWAN_1_5)
    // 22 (vf22 0x8FF280, group Q028): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8F7E70, folded): QuestScript::HwanKillMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_9055D0, folded): QuestScript::CountDownInWorld (tick text).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8FF6F0, group Q029): QuestScript::CreateJobInstance without the job test.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD5B850; dynamic initializer sub_8FEE50, template Q001).
extern CQNO_EU_HWAN_1_5 g_QNO_EU_HWAN_1_5;

// The quest QNO_CH_HWAN_2_1 (C128): after QNO_CH_HWAN_1_6 (level and party level 100) at
// NPC_CH_GENARAL; an instance quest (INS_QNO_CH_HWAN_2_1, 15 minutes, for job state 4). One
// kill of MOB_QT_CH_SOLDIER_02_1 (kind 2) and a catch-style mission (kind 8: 50 x
// ITEM_QNO_CH_WHAN_2_1_01). Killing MOB_QT_CH_SOLDIER_02_1 / _02_2 (event 29) wakes the
// soldier of the world layer (QNO_CH_HWAN_2_1_SOLDIER / _SOLDIER_DOCTOR) with an
// OnTimer_Second handler.
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_HWAN_2_1)
    // 1 (vf01 0x902480, group Q106).
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x901DA0, group Q104): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (vf29 0x9023F0, group Q105).
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther);   // 29
    // 32 (vf32 0x902640): event 14 in the instance world: the mission mask and the seconds
    // counted down (each saved).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 41 (vf41 0x9024D0): event 29: a soldier of the layer woken (QuestScript::WakeLayerSoldier).
    virtual INT_PTR OnEvent29(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob);  // 41
    // 42 (sub_908350, folded; QNO_EU_HWAN_2_1.cpp): QuestScript::ResendInstanceTime. C132
    // class fix (the slot was missing).
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value. C132 class fix (the slot was
    // missing).
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x902230, group Q026): QuestScript::CreateJobInstance.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded with the other Hwan quests; defined here by address):
    // QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD5C340; dynamic initializer sub_901940, template Q001).
extern CQNO_CH_HWAN_2_1 g_QNO_CH_HWAN_2_1;

// The event handlers of the quest scripts of QNO_EU_HWAN_1_4_1 (RTTI namespace QNO_EU_HWAN_1_4_1).
namespace QNO_EU_HWAN_1_4_1
{
// QNO_EU_HWAN_1_4_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C139
// porter: slot 1 0x8FC950, QUEST_ON_SETUP_PRE_USE_ITEM).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_HWAN_1_4_1::OnAbortQuest (new'd with 0x24 bytes by the setup, event 18; C139
// porter: slot 1 0x8FCB30, template Q097, QUEST_ON_ABORT_PRE_USE_ITEM3).
QUEST_EVENT_HANDLER(OnAbortQuest)
// QNO_EU_HWAN_1_4_1::OnPreUseItem (C139 porter: slot 1 0x8FC850, template Q096,
// QUEST_ON_PRE_USE_ITEM_SLOT).
QUEST_EVENT_HANDLER(OnPreUseItem)
// 0xC82760: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
extern DWORD g_dwQuestID; // 0xC82764 the quest ID of QNO_EU_HWAN_1_4_1 (0 until a handler of the quest looks it up; C139).
}  // namespace QNO_EU_HWAN_1_4_1

// The quest QNO_EU_HWAN_1_4_1 (C133): the slots 1 / 22 / 41 / 55 / 70 are the template
// CQHwan141 (QHwan141.h), shared with QNO_CH_HWAN_1_4_1.
class CQNO_EU_HWAN_1_4_1 : public CQHwan141<CQNO_EU_HWAN_1_4_1>
{
public:
    explicit CQNO_EU_HWAN_1_4_1(const char* pszCodeName)
        : CQHwan141<CQNO_EU_HWAN_1_4_1>(pszCodeName)
    {
    }

    typedef QNO_EU_HWAN_1_4_1::OnSetupQuest CSetupHandler;
    typedef QNO_EU_HWAN_1_4_1::OnAbortQuest CAbortHandler;
    static Quest::CGameServer*& QuestServer()
    {
        return QNO_EU_HWAN_1_4_1::g_pQuestServer;
    }

    // The texts of the quest (sQHwan141Text; QNO_CH_HWAN_2_1.cpp).
    static const sQHwan141Text s_Text;
};

// The global object (0xD5B2D8; dynamic initializer sub_8FCBF0, template Q001).
extern CQNO_EU_HWAN_1_4_1 g_QNO_EU_HWAN_1_4_1;

// The event handlers of the quest scripts of QNO_EU_HWAN_1_5 (RTTI namespace QNO_EU_HWAN_1_5).
namespace QNO_EU_HWAN_1_5
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676DC the instance world of the quest (set by its SetupConfig).
// QNO_EU_HWAN_1_5::OnInstanceInvitaionAnswered (vftable 0xb3b698): slot 1 0x8FDD10.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82768 the quest ID of QNO_EU_HWAN_1_5 (0 until a handler of the quest looks it up).
// QNO_EU_HWAN_1_5::OnLeaveWorld (vftable 0xb3b6bc): slot 1 0x8FE610.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_EU_HWAN_1_5::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C139 porter:
// slot 1 0x8FEB30, QUEST_ON_SETUP_INSTANCE_TIME).
QUEST_EVENT_HANDLER(OnSetupQuest)
// C139 porter: the rest of the ghost instance handler set.
// QNO_EU_HWAN_1_5::OnEnterWorld (vftable 0xb3b6c8): slot 1 0x8FE6C0 (QUEST_ON_ENTER_WORLD_HWAN); new'd by
// the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_HWAN_1_5::OnUpdate (vftable 0xb3b6b0): the layer handler of event 19; slot 1 0x8FDFA0
// (QUEST_ON_UPDATE_HWAN_GHOST).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_HWAN_1_5::OnDeadForGhost (vftable 0xb3b6a4): kind 0, event 2 of the ghost; slot 1 0x8FDD70
// (template Q027, QUEST_ON_DEAD_FOR_GHOST).
QUEST_EVENT_HANDLER(OnDeadForGhost)
// QNO_EU_HWAN_1_5::OnEventZoneEntered (vftable 0xb3b68c): slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_EU_HWAN_1_5

// The event handlers of the quest scripts of QNO_CH_HWAN_2_1 (RTTI namespace QNO_CH_HWAN_2_1).
namespace QNO_CH_HWAN_2_1
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676E0 the instance world of the quest (set by its SetupConfig).
// QNO_CH_HWAN_2_1::OnInstanceInvitaionAnswered (vftable 0xb3ba3c): slot 1 0x900200.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC8276C the quest ID of QNO_CH_HWAN_2_1 (0 until a handler of the quest looks it up).
// QNO_CH_HWAN_2_1::OnLeaveWorld (vftable 0xb3ba78): slot 1 0x9010A0.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_CH_HWAN_2_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; slot 1 0x901600
// comes with chunk 139).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_CH_HWAN_2_1::OnTimer_Second (new'd with 0x24 bytes by slot 41: kind 1, event 31 of the
// woken soldier, once after 10000 ms; slot 1 0x900470, C139 porter: template Q103,
// QUEST_ON_TIMER_WAKE_SOLDIER).
QUEST_EVENT_HANDLER(OnTimer_Second)
// QNO_CH_HWAN_2_1::OnDeadForSoldier_2_1 (C139 porter): kind 0, event 2 of MOB_QT_CH_SOLDIER_02_1 (new'd by the OnUpdate);
// slot 1 0x900260 (template Q025, QUEST_ON_DEAD_FOR_SOLDIER).
QUEST_EVENT_HANDLER(OnDeadForSoldier_2_1)
// QNO_CH_HWAN_2_1::OnDeadForSoldier_2_2 (C139 porter): kind 0, event 2 of MOB_QT_CH_SOLDIER_02_2 (new'd by the OnUpdate);
// slot 1 0x9003D0 (template Q102, QUEST_ON_DEAD_FOR_SOLDIER_RESPAWN).
QUEST_EVENT_HANDLER(OnDeadForSoldier_2_2)
// QNO_CH_HWAN_2_1::OnEnterWorld (C140 porter): slot 1 0x901150 (QUEST_ON_ENTER_WORLD_SOLDIER); new'd by the
// OnSetupQuest (kind 0, event 3; slot 1 0x901600, QUEST_ON_SETUP_INSTANCE_TIME_WORLD).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_CH_HWAN_2_1::OnUpdate (C140 porter): the layer handler of event 19; slot 1 0x900510
// (QUEST_ON_UPDATE_HWAN_SOLDIER).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_CH_HWAN_2_1::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_CH_HWAN_2_1
