#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class CGObjPC;
class IGObj;

// QNO_EU_EASTEU_21.h: the quests QNO_CA_HORSE_3 (a CBasicQuest with a vftable of its own; its
// own slots come with later chunks), QNO_EU_EASTEU_21 and QNO_EU_EASTEU_19.

BASIC_QUEST_CLASS(CQNO_CA_HORSE_3)

// The global object (0xD42E90; dynamic initializer sub_8B6130, template Q001).
extern CQNO_CA_HORSE_3 g_QNO_CA_HORSE_3;

// CQNO_EU_EASTEU_21 (C131): the party instance quest after QNO_EU_EASTEU_20 (level 9, party
// level 20) at NPC_EU_WITCH: the party leader near the gate (region 24902, 886 / 854 / 8, range
// 600) uses ITEM_QNO_EU_EASTEU_21_01 to open the world INS_QNO_EU_EASTEU_21 (21 minutes); one
// kill of MOB_QT_01_KERBEROS (kind 2) removes _01; then the NPC (kind 4, one _01). The talk is
// the tomb quest shape (QuestScript::TombTalk with the mission accept and the key deleted by
// the pay). The OnSetupQuest handler (17) is registered by the setup.
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_21)
    // 1 (vf01 0x8B5D40; player, item): the use of _01 at the gate in a shared party: the
    // leader opens the instance (slot 103); _09 for a member, _08 without a shared party, _10
    // out of range. Always 0.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8B53D0): the talk of NPC_EU_WITCH (QuestScript::TombTalk).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8B5F90, folded): QuestScript::StampDayThenEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8B5220): the kill missions; a counted kill removes _01.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 43 (sub_8E3FB0, folded; QNO_TQ_BAEKRYOUNG_10.cpp): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x8B5A70, group Q042): QuestScript::CreatePartyInstance (21 minutes).
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD42918; dynamic initializer sub_8B4DD0, template Q001).
extern CQNO_EU_EASTEU_21 g_QNO_EU_EASTEU_21;

// CQNO_EU_EASTEU_19 (C131): the time bar item quest (level 9, party level 19) at NPC_EU_WITCH:
// the accept gives 30 ITEM_QNO_EU_EASTEU_19_03 (once a game day again, page 10, the WORD
// m_w0C); _03 used within 400 of the place (region 25420, 126 / -41 / 1863) starts a 10-second
// time bar that always gives one _01 (slot 38); _01 used there spawns MOB_QT_01_LADON around
// the player (the gather mission of _02, 50 %); then the NPC (kind 4, 30 _03). The pay takes
// _01 .. _03 (slot 103).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_19)
    // 1 (vf01 0x8B2AB0; player, item): the use of _03 (the time bar) or _01 (the spawn).
    // TRUE when the time bar started or the monster was spawned.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, folded): QuestScript::ResumeWithoutTimeBar.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8B2420): the talk of NPC_EU_WITCH.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded; QNO_EU_EASTEU_12.cpp).
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 37 (sub_8C8770, folded): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8B2A10): QuestScript::TimeBarItemRoll without a roll (_01 always).
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 103 (vf103 0x8B29E0): _01, _02 and _03 removed (QuestScript_RemoveItems); 1.
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD423A0; dynamic initializer sub_8B20C0, template Q001).
extern CQNO_EU_EASTEU_19 g_QNO_EU_EASTEU_19;

// The event handlers of the quest scripts of QNO_EU_EASTEU_21 (RTTI namespace QNO_EU_EASTEU_21).
namespace QNO_EU_EASTEU_21
{
// QNO_EU_EASTEU_21::OnSetupQuest (vftable 0xb33894): slot 1 0x8B4AE0 (C137: QUEST_ON_SETUP_INSTANCE);
// new'd (0x24 bytes) by CQNO_EU_EASTEU_21::SetupConfig (C131), event 17.
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_EASTEU_21::OnAfterActivated (vftable 0xb3384c): slot 1 0x8B3160.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676A4 the instance world of the quest (set by its SetupConfig).
// QNO_EU_EASTEU_21::OnInstanceInvitaionAnswered (vftable 0xb33840): slot 1 0x8B3040.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82708 the quest ID of QNO_EU_EASTEU_21 (0 until a handler of the quest looks it up).
// QNO_EU_EASTEU_21::OnLeaveWorld (vftable 0xb3387c): slot 1 0x8B4400.
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the timer handler
// QNO_EU_EASTEU_21::OnEnterWorld (C137): slot 1 0x8B44F0 (QUEST_ON_ENTER_WORLD_INSTANCE); new'd by the
// OnSetupQuest (kind 0, event 3 of the player).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_EASTEU_21::OnUpdate (C137): the layer handler of event 19 (new'd by the OnEnterWorld); slot 1
// 0x8B3910 (C138: QUEST_ON_UPDATE_INSTANCE).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_EASTEU_21::OnDead (C137): kind 0, event 2 of the unique monster (new'd by the OnUpdate); slot 1
// 0x8B3280 (QUEST_ON_DEAD_TELEPORT).
QUEST_EVENT_HANDLER(OnDead)
// QNO_EU_EASTEU_21::OnPartyStatusChanged (C137): kind 1, event 22 (new'd by the OnEnterWorld, held by
// the OnLeaveWorld); slot 1 sub_8BBB40 (folded; QUEST_ON_PARTY_STATUS_CHANGED).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
}  // namespace QNO_EU_EASTEU_21
