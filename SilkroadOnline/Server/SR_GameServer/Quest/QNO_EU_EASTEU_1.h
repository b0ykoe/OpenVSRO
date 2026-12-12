#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"

class CGObjPC;
class IGObj;

// QNO_EU_EASTEU_1.h: the quest QNO_EU_EASTEU_1 (C127): level 11 at NPC_EU_WITCH; 25 kills of
// MOB_QT_01_BAROI, and 5 items ITEM_QNO_EU_EASTEU_1_02 made from ITEM_QNO_EU_EASTEU_3_02
// (change-item mission, kind 10): the item use (slot 1) near the witch's place starts a
// 10-second bar (the data +4, slot 38), then a 50 % chance of one item. Own slot 103 (beyond
// CBasicQuest's 0 .. 102).
class CQNO_EU_EASTEU_1 : public CBasicQuest
{
public:
    explicit CQNO_EU_EASTEU_1(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (vf01 0x8AA700): the use of ITEM_QNO_EU_EASTEU_3_02 (player, item): within 200 of the
    // place (region 0x6A4B, 249 / 24 / 759), below 5 made items, with a free slot: the time bar
    // of 10 (data +4). TRUE when it started.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (sub_8C8620, QNO_CA_WAREHOUSE_1.cpp by address; identical code folding with slot 3 of
    // CQNO_CA_WAREHOUSE_1 / 3, CQNO_EU_EASTEU_19, CQNO_EU_IVY_2, CQNO_TQ_ORNAMENT_3): a running
    // quest clears the data +4, then slot 58.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x8AA0C0): the talk (the pay page deletes the source items, slot 103).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 37 (sub_8C8770, folded; QNO_CA_WAREHOUSE_1.cpp; C131: the slot was missing):
    // QuestScript::ClearTimeBar.
    virtual int OnEvent23(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 37
    // 38 (vf38 0x8AA630, group Q073): event 24 (the time bar tick): the data +4 counted down; at
    // 0 a 50 % chance of ITEM_QNO_EU_EASTEU_1_02 (then slot 69), else "_12".
    virtual int OnEvent24(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 38
    // 55 (vf55 0x8A9E40): the configuration, the kill and change-item missions, the reward.
    virtual int SetupConfig();                                              // 55
    // 103 (vf103 0x8AA590, group Q037; the quest is not read): every stack of
    // ITEM_QNO_EU_EASTEU_3_02 deleted (QuestScript::DeleteStacksByCount).
    virtual int TakeQuestItems(IGObj* pPlayer);                             // 103
};

// The global object (0xD3D198; dynamic initializer sub_8A9DD0).
extern CQNO_EU_EASTEU_1 g_QNO_EU_EASTEU_1;
