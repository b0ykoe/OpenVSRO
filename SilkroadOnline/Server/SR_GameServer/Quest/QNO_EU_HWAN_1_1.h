#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QHwan141.h"
#include "SR_GameServer/Quest/QHwan16.h"

namespace Quest { class CGameServer; }

// QNO_EU_HWAN_1_1.h: the quest QNO_EU_HWAN_1_2, a CBasicQuest with a vftable of its own.
// Its own slots come with later chunks.

BASIC_QUEST_CLASS(CQNO_EU_HWAN_1_2)

// The global object (0xD59CF8; dynamic initializer sub_8FABE0, template Q001).
extern CQNO_EU_HWAN_1_2 g_QNO_EU_HWAN_1_2;

// The quest QNO_CH_HWAN_1_5 (C132): after QNO_CH_HWAN_1_4_1 (level and party level 95) at
// NPC_CH_SHAMAN; an instance quest (INS_QNO_CH_HWAN_1_5, 12 minutes): one kill of
// MOB_QT_CH_CHARGHOST_01 (kind 2) in body mode 1 and ITEM_QNO_CH_HWAN_1_5_01 brought back (kind
// 4).
BASIC_QUEST_CLASS_BEGIN(CQNO_CH_HWAN_1_5)
    // 22 (vf22 0x8F7A00, group Q028): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8F7E70, folded; defined here by address): QuestScript::HwanKillMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_9055D0, folded; QNO_EU_HWAN_2_1.cpp): QuestScript::CountDownInWorld (tick text).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8F8010, group Q029): QuestScript::CreateJobInstance without the job test.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD58C90; dynamic initializer sub_8F75D0, template Q001).
extern CQNO_CH_HWAN_1_5 g_QNO_CH_HWAN_1_5;

// The quest QNO_CH_HWAN_1_6 (C135; CQHwan16<TQuest>, QHwan16.h): after QNO_CH_HWAN_1_5 (level and
// party level 95) NPC_CH_SHAMAN gives it, NPC_CH_GENARAL takes ITEM_QNO_CH_HWAN_1_5_02 (a deliver
// mission with two talk pages; slot 103 pays the quest).
class CQNO_CH_HWAN_1_6 : public CQHwan16<CQNO_CH_HWAN_1_6>
{
public:
    explicit CQNO_CH_HWAN_1_6(const char* pszCodeName)
        : CQHwan16<CQNO_CH_HWAN_1_6>(pszCodeName)
    {
    }

    static const sQHwan16Text s_Text;
};

// The global object (0xD59208; dynamic initializer sub_8F8310, template Q001).
extern CQNO_CH_HWAN_1_6 g_QNO_CH_HWAN_1_6;

// The quest QNO_EU_HWAN_1_1 (C133): QNO_CH_HWAN_1_1 with the EU texts, NPC_EU_GENERAL,
// INS_QNO_EU_HWAN_1_1, MOB_QT_EU_SOLDIER_01_1 and the country 1.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_HWAN_1_1)
    // 22 (vf22 0x8FA490, group Q088): QuestScript::HwanItemTalk without an item.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 29 (sub_8FA980, folded): QuestScript::ResetDialogQuest without an item.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (vf32 0x8FAA00): QuestScript::CountDownInWorld (tick text "", no 5 s tick).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 42 (sub_908350, folded): QuestScript::ResendInstanceTime.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8FA850, group Q026): QuestScript::CreateJobInstance (12 minutes).
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD59780; dynamic initializer sub_8FA120, template Q001).
extern CQNO_EU_HWAN_1_1 g_QNO_EU_HWAN_1_1;

// The event handlers of the quest scripts of QNO_CH_HWAN_1_4_1 (RTTI namespace QNO_CH_HWAN_1_4_1).
namespace QNO_CH_HWAN_1_4_1
{
// QNO_CH_HWAN_1_4_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C139
// porter: slot 1 0x8F50D0, QUEST_ON_SETUP_PRE_USE_ITEM).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_CH_HWAN_1_4_1::OnAbortQuest (new'd with 0x24 bytes by the setup, event 18; C139
// porter: slot 1 0x8F52B0, template Q097, QUEST_ON_ABORT_PRE_USE_ITEM3).
QUEST_EVENT_HANDLER(OnAbortQuest)
// QNO_CH_HWAN_1_4_1::OnPreUseItem (C139 porter: slot 1 0x8F4FD0, template Q096,
// QUEST_ON_PRE_USE_ITEM_SLOT).
QUEST_EVENT_HANDLER(OnPreUseItem)
// 0xC82750: the quest game server of the handlers (g_pEventGameServer, copied by the setup).
extern Quest::CGameServer* g_pQuestServer;
extern DWORD g_dwQuestID; // 0xC82754 the quest ID of QNO_CH_HWAN_1_4_1 (0 until a handler of the quest looks it up; C139).
}  // namespace QNO_CH_HWAN_1_4_1

// The quest QNO_CH_HWAN_1_4_1 (C133): the slots 1 / 22 / 41 / 55 / 70 are the template
// CQHwan141 (QHwan141.h), shared with QNO_EU_HWAN_1_4_1.
class CQNO_CH_HWAN_1_4_1 : public CQHwan141<CQNO_CH_HWAN_1_4_1>
{
public:
    explicit CQNO_CH_HWAN_1_4_1(const char* pszCodeName)
        : CQHwan141<CQNO_CH_HWAN_1_4_1>(pszCodeName)
    {
    }

    typedef QNO_CH_HWAN_1_4_1::OnSetupQuest CSetupHandler;
    typedef QNO_CH_HWAN_1_4_1::OnAbortQuest CAbortHandler;
    static Quest::CGameServer*& QuestServer()
    {
        return QNO_CH_HWAN_1_4_1::g_pQuestServer;
    }

    // The texts of the quest (sQHwan141Text; QNO_EU_HWAN_1_1.cpp).
    static const sQHwan141Text s_Text;
};

// The global object (0xD58718; dynamic initializer sub_8F5370, template Q001).
extern CQNO_CH_HWAN_1_4_1 g_QNO_CH_HWAN_1_4_1;

// The event handlers of the quest scripts of QNO_CH_HWAN_1_5 (RTTI namespace QNO_CH_HWAN_1_5).
namespace QNO_CH_HWAN_1_5
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676D4 the instance world of the quest (set by its SetupConfig).
// QNO_CH_HWAN_1_5::OnInstanceInvitaionAnswered (vftable 0xb3a8b0): slot 1 0x8F6490.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82758 the quest ID of QNO_CH_HWAN_1_5 (0 until a handler of the quest looks it up).
// QNO_CH_HWAN_1_5::OnLeaveWorld (vftable 0xb3a8d4): slot 1 0x8F6D90.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_CH_HWAN_1_5::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; C139 porter:
// slot 1 0x8F72B0, QUEST_ON_SETUP_INSTANCE_TIME).
QUEST_EVENT_HANDLER(OnSetupQuest)
// C139 porter: the rest of the ghost instance handler set.
// QNO_CH_HWAN_1_5::OnEnterWorld (vftable 0xb3a8e0): slot 1 0x8F6E40 (QUEST_ON_ENTER_WORLD_HWAN); new'd by
// the OnSetupQuest (kind 0, event 3).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_CH_HWAN_1_5::OnUpdate (vftable 0xb3a8c8): the layer handler of event 19; slot 1 0x8F6720
// (QUEST_ON_UPDATE_HWAN_GHOST).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_CH_HWAN_1_5::OnDeadForGhost (vftable 0xb3a8bc): kind 0, event 2 of the ghost; slot 1 0x8F64F0
// (template Q027, QUEST_ON_DEAD_FOR_GHOST).
QUEST_EVENT_HANDLER(OnDeadForGhost)
// QNO_CH_HWAN_1_5::OnEventZoneEntered (vftable 0xb3a8a4): slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_CH_HWAN_1_5

// The event handlers of the quest scripts of QNO_EU_HWAN_1_1 (RTTI namespace QNO_EU_HWAN_1_1).
namespace QNO_EU_HWAN_1_1
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676D8 the instance world of the quest (set by its SetupConfig).
// QNO_EU_HWAN_1_1::OnInstanceInvitaionAnswered (vftable 0xb3ac54): slot 1 0x8F8C10.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC8275C the quest ID of QNO_EU_HWAN_1_1 (0 until a handler of the quest looks it up).
// QNO_EU_HWAN_1_1::OnLeaveWorld (vftable 0xb3ac78): slot 1 0x8F9880.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_EU_HWAN_1_1::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; Provided by chunk
// 139: slot 1 0x8F9DE0).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_HWAN_1_1::OnDeadForSoldier_1_1 (C139 porter): kind 0, event 2 of MOB_QT_EU_SOLDIER_01_1 (new'd by the OnUpdate);
// slot 1 0x8F8C70 (template Q025, QUEST_ON_DEAD_FOR_SOLDIER).
QUEST_EVENT_HANDLER(OnDeadForSoldier_1_1)
// QNO_EU_HWAN_1_1::OnEnterWorld (C140 porter): slot 1 0x8F9930 (QUEST_ON_ENTER_WORLD_SOLDIER); new'd by the
// OnSetupQuest (kind 0, event 3; slot 1 0x8F9DE0, QUEST_ON_SETUP_INSTANCE_TIME_WORLD).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_HWAN_1_1::OnUpdate (C140 porter): the layer handler of event 19; slot 1 0x8F8DE0
// (QUEST_ON_UPDATE_HWAN_SOLDIER).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_HWAN_1_1::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_EU_HWAN_1_1
