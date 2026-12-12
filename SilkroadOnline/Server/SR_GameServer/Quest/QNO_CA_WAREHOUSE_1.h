#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class CGObjPC;
class IGObj;

// QNO_CA_WAREHOUSE_1.h: the quest QNO_CA_WAREHOUSE_1 (C131): after QNO_CA_HORSE_3 (level 19,
// party level 29) at NPC_CA_WAREHOUSE: 5 ITEM_QNO_CA_WAREHOUSE_1_02 from MOB_QT_01_ARCHER_CLON
// (paid at NPC_CA_HORSE), each used within 1000 of the place (region 27237, 1057 / 218 / 634)
// starts a 10-second time bar; then a 67 % chance of one ITEM_QNO_CA_WAREHOUSE_1_01 (10 needed,
// change-item mission kind 10). Own slot 103 (beyond CBasicQuest's 0 .. 102).
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_WAREHOUSE_1)
    // 1 (vf01 0x8C87B0; player, item): the use of ITEM_QNO_CA_WAREHOUSE_1_02 while running (7 /
    // 1), never achieved, below 10 made items, at the place, with a free slot: the time bar of
    // 10 (data +4). TRUE when it started.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, folded): QuestScript::ResumeWithoutTimeBar.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8C8130): the talk of NPC_CA_WAREHOUSE (the pay page deletes the source items,
    // slot 103).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 37 (sub_8C8770, folded): QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8C86A0, group Q073 shape): QuestScript::TimeBarItemRoll (67 %, "_09").
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 103 (vf103 0x8C8580, group Q037; the quest is not read): every stack of
    // ITEM_QNO_CA_WAREHOUSE_1_02 deleted (QuestScript::DeleteStacksByCount).
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD49678; dynamic initializer sub_8C7DA0, template Q001).
extern CQNO_CA_WAREHOUSE_1 g_QNO_CA_WAREHOUSE_1;
