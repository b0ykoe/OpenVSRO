#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_EASTEU_11_1.h: the quest QNO_EU_EASTEU_11_1 (C127): the catch quest after
// QNO_EU_EASTEU_11 (level 5, party level 16) at NPC_EU_WITCH, a variant of CQNO_EU_EASTEU_5:
// the item ITEM_QNO_EU_EASTEU_11_02 used on a selected MOB_EU_LADON within 300 catches it as the
// COS MOB_QT_01_LADON_COS (20 seconds). The item can be fetched from the NPC once a game day
// (sBasicQuestData::m_w0C), the pay checks CanPayQuest (slot 66). Slot 23 is sub_8AEC40
// (CQNO_EU_EASTEU_5::SaveGameDayEvent05, QNO_EU_EASTEU_12.cpp by address).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_11_1)
    // 1 (vf01 0x8AE6C0; player, item): as CQNO_EU_EASTEU_5's, with the volatile quest data
    // required too; texts _18 (a COS is held), _20 (not catchable), _19 (missed).
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8AE040): the talk of NPC_EU_WITCH (the daily fetch page 20 needs a free slot).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded): the game day saved, then CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8ADCF0, group Q075): QuestScript::CatchTimerTick (_09, _16, _17).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8ADE80, group Q038): QuestScript::CatchOnEvent25 (_10, _11).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (vf42 0x8AEAB0): event 30: sub_8E1450's body with the volatile quest data required.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD3FD58; dynamic initializer sub_8AD9D0, template Q001).
extern CQNO_EU_EASTEU_11_1 g_QNO_EU_EASTEU_11_1;
