#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_TQ_FINDTHIEF_2.h: the quest QNO_TQ_FINDTHIEF_2 (C127): the catch quest after
// QNO_TQ_FINDTHIEF_1 (level 75, party level 85) at NPC_CH_DOCTOR, a variant of CQNO_EU_EASTEU_5:
// ITEM_QNO_TQ_FINDTHIEF_2_01 used on a selected MOB_QT_TQ_THIEF_01 within 300 catches it as the
// COS MOB_QT_TQ_THIEF_01_COS (20 seconds); the item once a game day (m_w0C, page 20 with a free
// slot). Slot 23 is sub_8E15E0 and slot 42 sub_8E1450 (folded bodies, QNO_TQ_BAEKRYOUNG_4.cpp
// by address).
BASIC_QUEST_CLASS_BEGIN(CQNO_TQ_FINDTHIEF_2)
    // 1 (vf01 0x8D19A0; player, item): the catch try; _19 while the BYTE +2 countdown runs, _20
    // not catchable, _18 a COS held, _15 missed.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8D12E0): the talk of NPC_CH_DOCTOR.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8E15E0, folded): the quest data saved, then CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8D0F60): QuestScript::CatchTimerTick (_12, _16, _17; the time limit reset).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8D1120): QuestScript::CatchOnEvent25 (_13, _14; the lost COS clears the time).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8E1450, folded): CQNO_EU_EASTEU_5::RespawnCatchCOS.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD4F370; dynamic initializer sub_8D0C40).
extern CQNO_TQ_FINDTHIEF_2 g_QNO_TQ_FINDTHIEF_2;
