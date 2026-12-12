#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QHwan2x.h"
#include "SR_GameServer/Quest/QHwan16.h"           // CQHwan16 (CQNO_EU_HWAN_2_6, C141)

// QNO_EU_HWAN_2_5.h: the quest QNO_EU_HWAN_2_5, a CBasicQuest with a vftable of its own.
// Its own slots come with later chunks.

// The quest QNO_EU_HWAN_2_5 (C134): CQNO_CH_HWAN_2_5 (diffed) after QNO_EU_HWAN_2_4 at
// NPC_EU_WITCH with INS_QNO_EU_HWAN_2_5, ITEM_QNO_EU_HWAN_2_5_01 and the EU texts (the CH ghost,
// the CH pay item ITEM_QNO_CH_HWAN_2_5_02 and the CH "no job" text kept, as the binary).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_HWAN_2_5)
    // 22 (vf22 0x90ACD0, group Q028): QuestScript::HwanItemTalk.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (sub_8F7E70, folded): QuestScript::HwanKillMissions.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    virtual INT_PTR OnEvent08(IGObj* pObj, int nEvent, int nKind, IGObj* pOther); // 29
    // 32 (sub_90B300, folded; this .obj): QuestScript::CountDownInWorld (no tick text).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 43 (sub_8E3FB0, folded): QuestScript::KeepEvent26Value.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 103 (vf103 0x90B140, group Q029): QuestScript::CreateJobInstance without the job test.
    virtual BOOL CreateInstance(IGObj* pPlayer);                            // 103
    // 104 (sub_902360, folded): QuestScript::RaiseInstance.
    virtual int EnterInstance(IGObj* pPlayer);                              // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD5F9F0; dynamic initializer sub_90A8B0, template Q001).
extern CQNO_EU_HWAN_2_5 g_QNO_EU_HWAN_2_5;

// The quest QNO_EU_HWAN_2_4 (C136; CQHwan24<TQuest>, QHwan2x.h): after QNO_EU_HWAN_2_3, level 100, at
// NPC_EU_WITCH (the CH items).
class CQNO_EU_HWAN_2_4 : public CQHwan24<CQNO_EU_HWAN_2_4>
{
public:
    explicit CQNO_EU_HWAN_2_4(const char* pszCodeName)
        : CQHwan24<CQNO_EU_HWAN_2_4>(pszCodeName)
    {
    }

    static const sQHwan2xText s_Text;
};

// The global object (0xD5F478; dynamic initializer sub_9090D0, template Q001).
extern CQNO_EU_HWAN_2_4 g_QNO_EU_HWAN_2_4;

// The quest QNO_EU_HWAN_2_6 (C141; CQHwan16<TQuest>, QHwan16.h): CQNO_CH_HWAN_2_6 with the Europe
// texts (vf55 0x90B530 diffed: only the strings): after QNO_EU_HWAN_2_5 (level and party level
// 100) NPC_EU_WITCH gives it, NPC_EU_GENERAL takes ITEM_QNO_CH_HWAN_2_5_02 (the CH item, as the
// binary). Slot 22 sub_90B7C0 (QuestScript::DeliverTalkAt), slot 103 sub_905AB0 (folded with
// CQNO_CH_HWAN_2_6). The vftable 0xB3CDBC.
class CQNO_EU_HWAN_2_6 : public CQHwan16<CQNO_EU_HWAN_2_6>
{
public:
    explicit CQNO_EU_HWAN_2_6(const char* pszCodeName)
        : CQHwan16<CQNO_EU_HWAN_2_6>(pszCodeName)
    {
    }

    static const sQHwan16Text s_Text;
};

// The global object (0xD5FF68; dynamic initializer sub_90B4C0, template Q001).
extern CQNO_EU_HWAN_2_6 g_QNO_EU_HWAN_2_6;

// The event handlers of the quest scripts of QNO_EU_HWAN_2_5 (RTTI namespace QNO_EU_HWAN_2_5).
namespace QNO_EU_HWAN_2_5
{
extern GOBJ_POSITION g_InstanceWorld; // 0xC676EC the instance world of the quest (set by its SetupConfig).
// QNO_EU_HWAN_2_5::OnInstanceInvitaionAnswered (vftable 0xb3cbc8): slot 1 0x909770.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC82778 the quest ID of QNO_EU_HWAN_2_5 (0 until a handler of the quest looks it up).
// QNO_EU_HWAN_2_5::OnLeaveWorld (vftable 0xb3cbec): slot 1 0x90A070.
QUEST_EVENT_HANDLER(OnLeaveWorld)
// QNO_EU_HWAN_2_5::OnSetupQuest (new'd with 0x24 bytes by the setup, event 17; Provided by chunk
// 140: slot 1 0x90A590).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_EU_HWAN_2_5::OnEnterWorld (C140 porter): slot 1 0x90A120 (QUEST_ON_ENTER_WORLD_HWAN);
// new'd by the OnSetupQuest (slot 1 0x90A590, QUEST_ON_SETUP_INSTANCE_TIME).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_EU_HWAN_2_5::OnUpdate (C140 porter): the layer handler of event 19; slot 1 0x909A00.
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_EU_HWAN_2_5::OnDeadForGhost (C140 porter): kind 0, event 2 of the ghost (new'd by the
// OnUpdate); slot 1 0x9097D0.
QUEST_EVENT_HANDLER(OnDeadForGhost)
// QNO_EU_HWAN_2_5::OnEventZoneEntered: slot 1 ReturnConst_3 0x8DBAA0 (folded:
// COnEventZoneEntered::Handle); kind 1, event 25 (new'd by the OnEnterWorld).
class OnEventZoneEntered : public COnEventZoneEntered
{
};
}  // namespace QNO_EU_HWAN_2_5
