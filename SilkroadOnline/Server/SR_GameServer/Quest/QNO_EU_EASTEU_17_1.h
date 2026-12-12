#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;

// QNO_EU_EASTEU_17_1.h: the quest QNO_EU_EASTEU_17_1 (C131): the catch quest after
// QNO_EU_EASTEU_17 (level 7, party level 18) at NPC_EU_WITCH, CQNO_EU_EASTEU_11_1 again with
// other texts: the item ITEM_QNO_EU_EASTEU_17_1_01 used on a selected MOB_EU_SIREN_CLON within
// 300 catches it as the COS MOB_QT_01_SIREN_CLON_COS (30 seconds). The item can be fetched once
// a game day; the use waits for the fetch countdown (m_byMissionMask) instead of the volatile
// data, and the pay checks a free slot instead of CanPayQuest (slot 66).
BASIC_QUEST_CLASS_BEGIN(CQNO_EU_EASTEU_17_1)
    // 1 (vf01 0x8B1C30; player, item): QuestScript::CatchRaiseOnce (_18, _15, _20, _19, 30 s).
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8B15A0): the talk of NPC_EU_WITCH (CQNO_EU_EASTEU_11_1's; the daily fetch page
    // 20 and the reward need a free slot, text _21).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40, folded; QNO_EU_EASTEU_12.cpp): CQNO_EU_EASTEU_5::SaveGameDayEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8B1250, group Q075): QuestScript::CatchTimerTick (_09, _16, _17).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8B13E0, group Q038): QuestScript::CatchOnEvent25 (_10, _11).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8E1450, folded; QNO_TQ_BAEKRYOUNG_4.cpp): CQNO_EU_EASTEU_5::RespawnCatchCOS.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
BASIC_QUEST_CLASS_END()

// The global object (0xD41E28; dynamic initializer sub_8B0F30, template Q001).
extern CQNO_EU_EASTEU_17_1 g_QNO_EU_EASTEU_17_1;
