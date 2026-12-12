#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"

class CGObjPC;
class IGObj;

// QNO_RM_OLDWOMAN_2.h: the quest QNO_RM_OLDWOMAN_2 (vftable 0xB30054; C127): after
// QNO_RM_OLDWOMAN_1 (level 79, party level 89) at NPC_RM_VILLAGECHIEF; 100 items
// ITEM_QNO_RM_OLDWOMAN_2_01 gathered from MOB_RM_ROCKY (drop ratio 15), or, chosen with the
// second answer, the 30-minute time mission (kind 11): the player's data +4 is 1 and +0x0C
// counts the seconds down (slot 32).
class CQNO_RM_OLDWOMAN_2 : public CBasicQuest
{
public:
    explicit CQNO_RM_OLDWOMAN_2(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 3 (vf03 0x89E100): a running quest resends the time left of the timed choice, then
    // slot 58.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x89E670): the talk (three answers on the progress page: the gather, the timed
    // choice, deny).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 24 (vf24 0x89E1A0): event 4 without the timed choice: the kill missions, then the first
    // gather mission that counts.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 32 (vf32 0x89E050): event 14 (a second) of the timed choice: the count down; at 0 the
    // quest is complete (the chat "_13").
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 55 (vf55 0x89DD80): the configuration, the gather and the time missions, the reward.
    virtual int SetupConfig();                                              // 55
    // 69 (vf69 0x89E3B0): CBasicQuest::CheckComplete without the contents string, with the
    // contents of the chosen missions only.
    virtual int CheckComplete(IGObj* pPlayer, int nArg, int bNoMission, const char* pszCodeName,
                              INT_PTR nArg5);                                   // 69
};

// The global object (0xD36F28; dynamic initializer sub_89DD10, template Q001).
extern CQNO_RM_OLDWOMAN_2 g_QNO_RM_OLDWOMAN_2;
