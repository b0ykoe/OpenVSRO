#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_TQ_BAEKRYOUNG_4.h: the quest QNO_TQ_BAEKRYOUNG_4 (C131): the catch quest after
// QNO_TQ_BAEKRYOUNG_3 (level 88, party level 98) at NPC_CH_POTION, a variant of
// CQNO_EU_EASTEU_17_1: ITEM_QNO_TQ_BAEKRYEONG_4_01 used on a selected MOB_TQ_SNAKEMAN_CLON
// within 300 catches it as the COS MOB_QT_TQ_SNAKEMAN_CLON_COS (60 seconds); the item once a
// game day (page 20 with a free slot). The texts are SN_TALK_QNO_TQ_BAEKRYEONG_4_* (sic).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_BAEKRYOUNG_4)
    // 1 (vf01 0x8E1030; player, item): QuestScript::CatchRaiseOnce (_17, _17, _18, _12, 60 s;
    // the "too far" message with (0, 1)).
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8E09A0): the talk of NPC_CH_POTION.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8E15E0, folded): QuestScript::SaveThenEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8E0640, group Q074): QuestScript::CatchTimerTick (_13, _19, _20; the time
    // limit reset; resent every 5 seconds).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8E07E0, group Q038): QuestScript::CatchOnEvent25 (_14, _15).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8E1450, folded): CQNO_EU_EASTEU_5::RespawnCatchCOS.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD52A20; dynamic initializer sub_8E0320, template Q001).
extern CQNO_TQ_BAEKRYOUNG_4 g_QNO_TQ_BAEKRYOUNG_4;
