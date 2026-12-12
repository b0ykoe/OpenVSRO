#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QNO_EU_EASTEU_5.h: the quest QNO_EU_EASTEU_5 (the .obj 0x8ABDA0 .. 0x8ACEF0), a CBasicQuest
// with the overrides 1, 22, 23, 32, 39, 42 and 55 (no members of its own; the object 0xD3E778,
// dynamic initializer sub_8ABDF0, template Q001). The catch quest after QNO_EU_EASTEU_4 (level
// 2, party level 12) at NPC_EU_WITCH, the European variant of CQNO_RM_FLYSHIP1_3: using the item
// ITEM_QNO_EU_EASTEU_5_01 on a selected MOB_EU_DOWB within 300 of the player catches it as the COS
// MOB_QT_01_DOWB_COS (20 seconds). The catch item can be fetched from the NPC once a game day
// (sBasicQuestData::m_w0C the game day of the last fetch; m_byMissionMask a second countdown).
//
// C126: the class had only its global (BASIC_QUEST_CLASS). Slot 23 is sub_8AEC40 (one body
// with CQNO_CA_GORIA_6 / EASTEU_11_1 / 14_1 / 17_1 / 19, defined in QNO_EU_EASTEU_12.cpp by its
// address); slot 42 is sub_8E1450 (one body with EASTEU_17_1 / BAEKRYOUNG_4 / FINDTHIEF_2, in
// QNO_TQ_BAEKRYOUNG_4.cpp).
class CQNO_EU_EASTEU_5 : public CBasicQuest
{
public:
    explicit CQNO_EU_EASTEU_5(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (vf01 0x8ACAD0; player, item): the catch item used: the selected target must be within
    // 300 and a catchable MOB_EU_DOWB; the chance is 50 % plus 3 % per level the monster is below
    // the player; a hit spawns the COS at the trapped place and starts the 20 seconds, a miss
    // sends _22; then the catch result (1 / 2). 1 after a try; 0 otherwise.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 22 (vf22 0x8AC470): the talk of NPC_EU_WITCH; as CQNO_RM_FLYSHIP1_3's with the daily fetch
    // page of the catch item (20) and the pay check by a free slot.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (sub_8AEC40): the game day into the quest data (saved), then CBasicQuest::OnEvent05.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 32 (vf32 0x8AC110): event 14: the BYTE +2 and the time count down; at 0 the COS is deleted
    // and the catch restarts; every 10 seconds the time is resent.
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x8AC2B0): event 25 (as CQNO_RM_FLYSHIP1_3's; texts _13 / _14).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (sub_8E1450): event 30: the COS spawned again (as CQNO_RM_FLYSHIP1_3's), then the time
    // left resent.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 55 (vf55 0x8ABE60): the configuration (one catch mission, kind 8), the reward, the catch
    // monster (slot 91 with 15).
    virtual int SetupConfig();                                              // 55

    // The bodies of the folded slots (C127; QNO_EU_EASTEU_12.cpp / QNO_TQ_BAEKRYOUNG_4.cpp by
    // address): sub_8AEC40 (slot 23 of this class and of CQNO_CA_GORIA_6 / CQNO_EU_EASTEU_11_1 /
    // 14_1 / 17_1 / 19) and sub_8E1450 (slot 42 of this class and of CQNO_EU_EASTEU_17_1 /
    // CQNO_TQ_BAEKRYOUNG_4 / CQNO_TQ_FINDTHIEF_2); those slots forward here.
    static INT_PTR SaveGameDayEvent05(CBasicQuest* pQuest, IGObj* pObj, int nEvent, int nKind,
                                  IGObj* pPlayer);
    static int RespawnCatchCOS(CBasicQuest* pQuest, IGObj* pPlayer);
};

// The global object (0xD3E778; dynamic initializer sub_8ABDF0, template Q001).
extern CQNO_EU_EASTEU_5 g_QNO_EU_EASTEU_5;
