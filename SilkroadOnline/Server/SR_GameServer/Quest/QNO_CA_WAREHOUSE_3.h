#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class CGObjPC;
class IGObj;
struct sQuestMissionHead;

// QNO_CA_WAREHOUSE_3.h: the quest QNO_CA_WAREHOUSE_3 (C127): level 25 (party level 35) at
// NPC_CA_WAREHOUSE; 20 items ITEM_QNO_CA_WAREHOUSE_3_01 from MOB_CA_HUNARCHER_CLON (kind 1, drop
// ratio 30, own drop slot 104) changed into 20 ITEM_QNO_CA_WAREHOUSE_3_02 (kind 10): the item use
// (slot 1) near the place (region 0x666B, 1525 / 152 / 1495) starts a 10-second bar (data +4,
// slot 38), then a 50 % chance of one _02. Own slots 103 / 104 (beyond CBasicQuest's 0 .. 102).
BASIC_QUEST_CLASS_BEGIN(CQNO_CA_WAREHOUSE_3)
    // 1 (vf01 0x8CA7B0): the use of ITEM_QNO_CA_WAREHOUSE_3_01 (player, item): within 500 of
    // the place, below 20 made items, with a free slot: the time bar of 10 (data +4). TRUE when
    // it started.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, QNO_CA_WAREHOUSE_1.cpp by address; identical code folding): a running
    // quest clears the data +4, then slot 58 (QuestScript::ResumeWithoutTimeBar).
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8CA170): the talk (the pay page deletes the _01 items, slot 103).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 37 (sub_8C8770, folded; QNO_CA_WAREHOUSE_1.cpp; C131: the slot was missing):
    // QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8CA6E0, the group Q073 shape): event 24 (the time bar tick): the data +4
    // counted down; at 0 a 50 % chance of ITEM_QNO_CA_WAREHOUSE_3_02 (then slot 69), else "_08".
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 103 (vf103 0x8CA640, group Q037; the quest is not read): every stack of
    // ITEM_QNO_CA_WAREHOUSE_3_01 deleted (QuestScript::DeleteStacksByCount).
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
    // 104 (vf104 0x8CA990; this is not read, retn 14h): the drop of the kind-1 mission
    // (pMission, pObj the monster, the event, the kind, pPlayer): a running quest, the drop
    // ratio of the monster index (CheckPercent), below 20 items, the mission's m_byPayKind 1:
    // ForceDropItem (the item, m_dw245, the player's game ID); 1. Else 0.
    virtual int DropMissionItem(sQuestMissionHead* pMission, IGObj* pObj, int nEvent, int nKind,
                                IGObj* pPlayer);                            // 104
BASIC_QUEST_CLASS_END()

// The global object (0xD4A168; dynamic initializer sub_8C9E50, template Q001).
extern CQNO_CA_WAREHOUSE_3 g_QNO_CA_WAREHOUSE_3;
