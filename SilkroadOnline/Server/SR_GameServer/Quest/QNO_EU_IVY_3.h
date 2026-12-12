#pragma once

#include <string>

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class CGObjPC;

// QNO_EU_IVY_3.h: the quests QNO_EU_IVY_2 and QNO_EU_IVY_3.

// CQNO_EU_IVY_2 (C131): the repeatable time bar item quest after QNO_EU_IVY_1 (level 20, party
// level 30) at NPC_EU_ADVENTURER: 500 ITEM_QNO_EU_IVY_2_03 from MOB_AM_SOLDIER (25 %, paid at
// NPC_CA_HORSE), each used within 600 of the place (region 25950, 253 / 85 / 449) starts a
// 10-second time bar; then at least 50 of rand() % 101 gives one ITEM_QNO_EU_IVY_2_02 (14 from
// ITEM_QNO_EU_IVY_2_01, change-item mission kind 10). After a run the NPC gives five _01 again
// once a game day (the WORD m_w0C); the pay takes _01 .. _03.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_IVY_2)
    // 1 (vf01 0x8BB6C0; player, item): the use of _03 while running (1 / 7), no time bar,
    // at the place, below 20 _02, with a free slot: the time bar of 10 (data +4). TRUE when it
    // started.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, folded): QuestScript::ResumeWithoutTimeBar.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8BAF60): the talk of NPC_EU_ADVENTURER.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 37 (sub_8C8770, folded): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8BB5F0): QuestScript::TimeBarItemRoll (at least 50, "_10").
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 103 (vf103 0x8BB5A0): five _01 given; a failed AddItem_EXT asserts. TRUE when given.
    virtual int GiveSourceItems(IGObj* pPlayer);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD44F60; dynamic initializer sub_8BABE0, template Q001).
extern CQNO_EU_IVY_2 g_QNO_EU_IVY_2;

// The quest QNO_EU_IVY_3 (C127): after QNO_EU_IVY_1 (level 20, party level 30) at NPC_EU_GENERAL;
// a party instance quest (INS_QNO_EU_IVY_3, 21 minutes). Five gather missions (kind 1): the
// item ITEM_QNO_EU_IVY_3_08 of MOB_QT_01_IVY and _02 .. _05 of MOB_QT_01_SOLDIER_CLON,
// MOB_QT_03_PUNISHER_CLON, MOB_QT_01_PUNISHER (100 %) and MOB_AM_PUNISHER (5 %), then 5 x _01
// at the NPC (kind 4). Raising _01 near one of three places spawns the monster of the place
// (an OnTimer and an OnDeadForEventMonster handler at it); _05 turns _02 .. _04 into _06;
// raising _06 near the gate (party leader) creates the instance world.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_IVY_3)
    // 1 (vf01 0x8BEF10; player, item): the raise of _01 / _05 / _06.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8BE530): the talk of NPC_EU_GENERAL.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded; QNO_EU_EASTEU_21.cpp): QuestScript::StampDayThenEvent05.
    // C131 class fix (the slot was missing).
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8BE2B0): the first gather mission that counts the kill; MOB_QT_01_IVY turns
    // _01 / _06 into _08.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 26 (vf26 0x8BE090): the gather missions of MOB_AM_PUNISHER only.
    virtual INT_PTR OnEvent06(IGObj* pMob, int nEvent, int nKind, IGObj* pPlayer); // 26
    // 29 (vf29 0x8BEC10): _06 removed, then CBasicQuest::OnEvent08.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, folded; QNO_TQ_BAEKRYOUNG_10.cpp): QuestScript::KeepEvent26Value.
    // C131 class fix (the slot was missing).
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8BEC40, group Q042): QuestScript::CreatePartyInstance.
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD454D8; dynamic initializer sub_8BDB30, template Q001).
extern CQNO_EU_IVY_3 g_QNO_EU_IVY_3;

// The event handlers of the quest scripts of QNO_EU_IVY_3 (RTTI namespace QNO_EU_IVY_3).
namespace QNO_EU_IVY_3
{
// QNO_EU_IVY_3::OnAfterActivated (vftable 0xb34624): slot 1 0x8BBA20.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676A8 the instance world of the quest (set by its SetupConfig).
// QNO_EU_IVY_3::OnInstanceInvitaionAnswered (vftable 0xb34618): slot 1 0x8BB900.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC8271C the quest ID of QNO_EU_IVY_3 (0 until a handler of the quest looks it up).
// QNO_EU_IVY_3::OnLeaveWorld (vftable 0xb3466c): slot 1 0x8BD160.
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the timer handler
// QNO_EU_IVY_3::OnEnterWorld (C137): slot 1 0x8BD250 (QUEST_ON_ENTER_WORLD_INSTANCE); new'd by the
// OnSetupQuest (kind 0, event 3 of the player).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_IVY_3::OnUpdate (C137): the layer handler of event 19 (new'd by the OnEnterWorld); slot 1
// 0x8BC5C0 (C138: QUEST_ON_UPDATE_INSTANCE).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_IVY_3::OnDead (C137): kind 0, event 2 of the unique monster (new'd by the OnUpdate); slot 1
// 0x8BBF10 (QUEST_ON_DEAD_TELEPORT).
QUEST_EVENT_HANDLER(OnDead)
// QNO_EU_IVY_3::OnPartyStatusChanged (C137): kind 1, event 22 (new'd by the OnEnterWorld, held by
// the OnLeaveWorld); slot 1 sub_8BBB40 (folded; QUEST_ON_PARTY_STATUS_CHANGED).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
// QNO_EU_IVY_3::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; constructor inlined;
// slot 1 0x8BD840: QUEST_ON_SETUP_INSTANCE, C137).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_IVY_3::OnTimer (new'd with 0x24 bytes by CheckRaise: kind 1, event 20 of the spawned
// monster, fires once after 300000 ms; constructor inlined; slot 1 sub_8BBBE0, C137).
QUEST_EVENT_HANDLER(OnTimer)
// QNO_EU_IVY_3::OnDeadForEventMonster (0x40 bytes; constructor 0x8BF7F0: kind 0, event 2 of the
// spawned monster; C137).
class OnDeadForEventMonster : public CEVENTHandler
{
public:
    // 0x8BF7F0 (C137): CEVENTHandler, the vftable, the string empty.
    OnDeadForEventMonster();

    // 1 (0x8BBC40, C137): the item of the place dropped for the party members near the monster.
    virtual int Handle(CGameEventArg* pArg);

    std::string m_strItem;      // +24 the item code name of the place (_04 / _03 / _02)
};
C_ASSERT(sizeof(OnDeadForEventMonster) == 0x40);
}  // namespace QNO_EU_IVY_3

// The event handler of the quest scripts of QNO_CA_TREASURE_5 (RTTI namespace QNO_CA_TREASURE_5;
// C136 porter, chunk 135).
namespace QNO_CA_TREASURE_5
{
// QNO_CA_TREASURE_5::OnTimer (vftable 0xb358fc; new'd with 0x24 bytes by
// CQNO_CA_TREASURE_5::CheckRaise, constructor 0x8C7C80 inlined: kind 1, event 20 of the spawned
// monster, once after 300000 ms). Its slot 1 is sub_8BBBE0 (folded with the other quest
// OnTimers; C137, QNO_EU_IVY_3.cpp).
QUEST_EVENT_HANDLER(OnTimer)
}  // namespace QNO_CA_TREASURE_5
