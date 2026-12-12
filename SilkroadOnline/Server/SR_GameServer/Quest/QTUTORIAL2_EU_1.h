#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTUTORIAL2_CH_1.h"

class IGObj;

// QTUTORIAL2_EU_1.h: the quest QTUTORIAL2_EU_1 (the object 0xD2BF88, dynamic initializer
// sub_8827E0, template Q001), the European copy of CQTUTORIAL2_CH_1: only for the European
// characters (country 1; another country gets "SN_TALK_QTUTORIAL2_EU_0_01" and no marks), three
// NPCs (NPC_EU_ADVICE / 2 / 3); event 38 with an object of type 1.2.2 completes the dialog
// mission of NPC_EU_ADVICE3, whose talk pays the quest (300 exp) and may start QTUTORIAL2_EU_2
// with 1000 gold.
//
// C127: derived from CQTUTORIAL2_CH_1 (no members of its own; the layout is CBasicQuest's).
// The slots 61 / 62 / 63 of both classes are one body each in the binary (identical code
// folding, defined in QTUTORIAL2_EU_1.cpp as CQTUTORIAL2_CH_1's); the slots 49 / 58 / 85 share
// CQTUTORIAL2_CH_1's bodies with the EU texts. Slots 23 / 71 are older copies of CBasicQuest's.
class CQTUTORIAL2_EU_1 : public CQTUTORIAL2_CH_1
{
public:
    explicit CQTUTORIAL2_EU_1(const char* pszCodeName)
        : CQTUTORIAL2_CH_1(pszCodeName)
    {
    }

    // 22 (vf22 0x8839A0): the talk; the country check, then CQTUTORIAL2_CH_1::OnEvent01's pages
    // (the accept only prepares the quest data: the start comes with event 5, slot 23; the
    // progress text away from NPC_EU_ADVICE2 is "SN_TALK_QTUTORIAL2_EU_1_02"; only the third NPC
    // pays).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 23 (vf23 0x8833F0): event 5 (the answer of the accept): kind 0 starts the quest, 1 / 2
    // complete it (status 5 / 4); the quest block reset for the mission kinds 1 / 4 / 8.
    virtual INT_PTR OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 23
    // 49 (vf49 0x883900, group Q056): CQTUTORIAL2_CH_1's body with "SN_CON_QTUTORIAL2_EU_1".
    virtual INT_PTR OnEvent38(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 49
    // 55 (vf55 0x882850): the configuration (level 1; three NPCs; one dialog mission at
    // NPC_EU_ADVICE3; the talk texts) and the reward of 300 exp built here (no LoadReward).
    virtual int SetupConfig();                                              // 55
    // 58 (vf58 0x882B50, group Q055): CQTUTORIAL2_CH_1's body with "SN_CON_QTUTORIAL2_EU_1".
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 70 (vf70 0x883500): no marks for another country; the marks of the three NPCs.
    virtual INT_PTR UpdateSpots(IGObj* pPlayer, IGObj* pNPC);                  // 70
    // 71 (vf71 0x882C10): CBasicQuest::CanStart without the daily reset (flag 0x100000) and
    // with the first two NPCs as quest givers.
    virtual int CanStart(IGObj* pPlayer, IGObj* pNPC, int bTimerFree);     // 71
    // 85 (vf85 0x884210): CQTUTORIAL2_CH_1's body with QTUTORIAL2_EU_1 / QTUTORIAL2_EU_2.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
};

// The global object (0xD2BF88; dynamic initializer sub_8827E0, template Q001).
extern CQTUTORIAL2_EU_1 g_QTUTORIAL2_EU_1;
