#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_RM_OLDWOMAN_5.h: the quests QNO_RM_OLDWOMAN_6 and QNO_RM_OLDWOMAN_5 of this .obj.

// CQNO_RM_OLDWOMAN_6 (vftable 0xB3073C; C127): a party instance quest (after
// QNO_RM_OLDWOMAN_5; level 10, party level 20, NPC_RM_SLAVE2). The leader of a shared party
// opens the instance world INS_QNO_RM_OLDWOMAN_6 (slot 103, 22 minutes); killing
// MOB_QT_01_TAHOMET with ITEM_QNO_RM_OLDWOMAN_7_03 turns it into ITEM_QNO_RM_OLDWOMAN_7_01,
// which is gathered at the NPC (mission kind 4). Own virtual slots 103 / 104 (beyond
// CBasicQuest's 0 .. 102).
class CQNO_RM_OLDWOMAN_6 : public CBasicQuest
{
public:
    explicit CQNO_RM_OLDWOMAN_6(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22 (vf22 0x8A3690): the talk of NPC_RM_SLAVE2 (the instance entry pages 1 / 4 / 10 / 20,
    // the gather page 2, the pay page 3).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (vf23 0x8A4260): event 5: the game day stored, then CBasicQuest::OnEvent05; the page 0.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 24 (vf24 0x8A3480): event 4 (a kill) in a party: the kill missions; a counted kill
    // completes the quest and turns ITEM_QNO_RM_OLDWOMAN_7_03 into _7_01.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 29 (vf29 0x8A42F0, group Q069): event 8: the quest data reset, the quest dropped, the
    // marks and the items _7_01 removed, one repeat given back.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 43 (sub_8E3FB0, QNO_TQ_BAEKRYOUNG_10.cpp by address; identical code folding with slot 43
    // of CQNO_CA_GORIA_7, CQNO_CH_HWAN_1_1 / 1_5 / 2_1 / 2_5, CQNO_EU_EASTEU_21): event 26: the
    // first world / layer value kept in m_w0A / m_w0C.
    virtual INT_PTR OnEvent26(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 43
    // 55 (vf55 0x8A30A0): the configuration, the instance world, the OnSetupQuest handler and
    // the two missions; the reward (slot 95 with 1).
    virtual int SetupConfig();                                              // 55
    // 103 (vf103 0x8A3E40): the instance world created for the leader's party
    // (QuestScript::CreatePartyInstance). TRUE when the request was sent.
    virtual BOOL CreateInstance(IGObj* pLeader);                            // 103
    // 104 (vf104 0x8A4110): a running quest of the leader of a shared party in the world 1
    // that is not teleporting creates the instance (slot 103). 0.
    virtual int TryCreateInstance(IGObj* pPlayer);                          // 104
};

// The global object (0xD38508; dynamic initializer sub_8A3030, template Q001).
extern CQNO_RM_OLDWOMAN_6 g_QNO_RM_OLDWOMAN_6;

class CGObjPC;

// CQNO_RM_OLDWOMAN_5 (C131): the change quest after QNO_RM_OLDWOMAN_4 (level 79, party level
// 89) at NPC_RM_SLAVE2: the dig item ITEM_QNO_RM_OLDWOMAN_5_08 (1000 from MOB_RM_ROCKY) used at
// the seven dig spots in turn (sBasicQuestData::m_bStarted the next spot + 1) starts a time
// bar; when it runs out (event 24) ITEM_QNO_RM_OLDWOMAN_7_03 is found with the spot's chance
// (25 .. 100 %); seven of them complete the change mission (kind 10).
BASIC_QUEST_CLASS_BEGIN(CQNO_RM_OLDWOMAN_5)
    // 1 (vf01 0x8A0AA0; player, item): the dig item used at the next spot (in its range, fewer
    // than 7 found items) with a free slot starts the spot's time bar (m_byMissionMask the spot,
    // m_byRemainTime the seconds); _17 at no spot, _16 without a free slot.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (vf03 0x8A08E0): a running quest clears the spot and the time bar, saves and resumes.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8A03F0): the talk of NPC_RM_SLAVE2 (the intro pages 10 / 20 / 30 / 40).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (vf23 0x8A0F60): event 5: the game day stored (+9), CBasicQuest's slot, the state.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 37 (sub_8C8770, folded; QNO_CA_WAREHOUSE_1.cpp): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8A0970): event 24 (the time bar tick): at 0 the spot's chance gives the item.
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 58 (vf58 0x8A0F40): CBasicQuest::ResumeQuest, then the state; the first result.
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58

private:
    // sub_8A0E60 (quest in edi, player in esi): a quest that is not offered (4) or done (5):
    // after the seventh spot (m_bStarted 0 or above 7) the reward key and pay step 1, saved,
    // slot 69; before it the contents string resent and saved (without quest data only
    // resent). eax: the status, or the last call's result.
    int UpdateDigState(IGObj* pPlayer);
BASIC_QUEST_CLASS_END()

// The global object (0xD37F90; dynamic initializer sub_8A0060, template Q001).
extern CQNO_RM_OLDWOMAN_5 g_QNO_RM_OLDWOMAN_5;

// The event handlers of the quest scripts of QNO_RM_OLDWOMAN_6 (RTTI namespace QNO_RM_OLDWOMAN_6).
namespace QNO_RM_OLDWOMAN_6
{
// QNO_RM_OLDWOMAN_6::OnAfterActivated (vftable 0xb306e8): slot 1 0x8A1170.
QUEST_EVENT_HANDLER(OnAfterActivated)
extern GOBJ_POSITION g_InstanceWorld; // 0xC676A0 the instance world of the quest (set by its SetupConfig).
// QNO_RM_OLDWOMAN_6::OnInstanceInvitaionAnswered (vftable 0xb306dc): slot 1 0x8A1050.
QUEST_EVENT_HANDLER(OnInstanceInvitaionAnswered)
extern DWORD g_dwQuestID; // 0xC826FC the quest ID of QNO_RM_OLDWOMAN_6 (0 until a handler of the quest looks it up).
// QNO_RM_OLDWOMAN_6::OnSetupQuest (vftable 0xb30730): slot 1 0x8A2D40 (C137: QUEST_ON_SETUP_INSTANCE);
// its constructor is inlined (C127: CQNO_RM_OLDWOMAN_6::SetupConfig news it).
QUEST_EVENT_HANDLER(OnSetupQuest)
// QNO_RM_OLDWOMAN_6::OnLeaveWorld (vftable 0xb30718): slot 1 0x8A2660.
QUEST_EVENT_HANDLER_1(OnLeaveWorld, CEVENTHandler*, m_pTimer)            // +24 the timer handler
// QNO_RM_OLDWOMAN_6::OnEnterWorld (C137): slot 1 0x8A2750 (QUEST_ON_ENTER_WORLD_INSTANCE); new'd by the
// OnSetupQuest (kind 0, event 3 of the player).
QUEST_EVENT_HANDLER(OnEnterWorld)
// QNO_RM_OLDWOMAN_6::OnUpdate (C137): the layer handler of event 19 (new'd by the OnEnterWorld); slot 1
// 0x8A1940 (C138; QNO_RM_OLDWOMAN_5.cpp).
QUEST_EVENT_HANDLER(OnUpdate)
// QNO_RM_OLDWOMAN_6::OnDead (C137): kind 0, event 2 of the unique monster (new'd by the OnUpdate); slot 1
// 0x8A1290 (QUEST_ON_DEAD_TELEPORT).
QUEST_EVENT_HANDLER(OnDead)
// QNO_RM_OLDWOMAN_6::OnPartyStatusChanged (C137): kind 1, event 22 (new'd by the OnEnterWorld, held by
// the OnLeaveWorld); slot 1 sub_8D7270 (folded; QUEST_ON_PARTY_STATUS_CHANGED).
QUEST_EVENT_HANDLER(OnPartyStatusChanged)
}  // namespace QNO_RM_OLDWOMAN_6
