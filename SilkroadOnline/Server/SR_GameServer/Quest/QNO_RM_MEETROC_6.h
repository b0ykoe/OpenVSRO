#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QNO_RM_MEETROC_6.h: the quest QNO_RM_MEETROC_6 (vftable 0xB3D2A4, 103 slots; the .obj
// 0x90C2B0 .. 0x90D660), a CBasicQuest with the overrides 24, 29, 42, 55, 58, 61, 67 and 69 (no
// members of its own; the object 0xD60FD0, dynamic initializer sub_90C300, template Q001). The
// Roc quest after QNO_RM_MEETROC_2 (any of the pre-quests; level 80, party level 100): seven kill
// missions of the clones MOB_QT_01 .. 07_ROCKY_CLON2 (one bit each of sBasicQuestData::m_w06) and
// a gather mission of ITEM_QNO_RM_MEETROC_6_03 at NPC_RM_VILLAGECHIEF. All seven killed (mask
// 0x7F) turns ITEM_QNO_RM_MEETROC_6_03 into ITEM_QNO_RM_MEETROC_6_02 and completes the quest.
// The drop and the reward reset the quest data of QNO_RM_MEETROC_2.
//
// C125: the class was a missing declaration (the chunk 64 initializer was pending for it).
class CQNO_RM_MEETROC_6 : public CBasicQuest
{
public:
    explicit CQNO_RM_MEETROC_6(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 24 (vf24 0x90C9D0): event 4, a monster killed by the player (party flags 1 and 2 needed):
    // the kill mission of the monster gets its bit, every kill mission's contents are sent; all
    // seven bits turn the item _03 into _02 and complete the quest.
    virtual INT_PTR OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob); // 24
    // 29 (vf29 0x90CE00): event 8, the quest dropped: CBasicQuest::DropQuest (1), the spots, the
    // quest items removed, the repeat count, then the quest data of QNO_RM_MEETROC_2 reset.
    virtual INT_PTR OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 29
    // 42 (vf42 0x90D140): event 30, in progress: the kill missions' contents sent again.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 55 (vf55 0x90C370): the configuration, then the reward (slot 95 with 7 reward indexes).
    virtual int SetupConfig();                                              // 55
    // 58 (vf58 0x90D090): CBasicQuest::ResumeQuest, then the event 30 handler when the first
    // mission is a kill mission. 1; 0 without the player or quest data.
    virtual int ResumeQuest(IGObj* pPlayer);                                // 58
    // 61 (vf61 0x90CEF0): CBasicQuest::StartQuest, then the kill missions' contents.
    virtual int StartQuest(IGObj* pPlayer);                                 // 61
    // 67 (vf67 0x90D4C0): CBasicQuest::GiveReward, then the handlers off, the items removed,
    // log 201, the drop and the reset of QNO_RM_MEETROC_2 (as slot 29).
    virtual int GiveReward(IGObj* pPlayer, IGObj* pNPC);                   // 67
    // 69 (vf69 0x90D2D0): the kill missions' contents; with a reward the completed status (the
    // base slot is not called).
    virtual int CheckComplete(IGObj* pPlayer, int nArg, int bNoMission, const char* pszCodeName,
                              INT_PTR nArg5);                                   // 69

private:
    // The drop tail of slots 29 / 67 (inlined twice in the binary): DropQuest (1), the spots,
    // the items, the repeat count; then QNO_RM_MEETROC_2's quest data reset, its achievement
    // count 0, saved and event 8 raised. The RaiseEvent result (*pbFound TRUE); without that
    // data the assert's (0 here, *pbFound FALSE).
    INT_PTR DropAndResetMeetroc2(IGObj* pPlayer, BOOL* pbFound);
};

// The global object (0xD60FD0; dynamic initializer sub_90C300, template Q001).
extern CQNO_RM_MEETROC_6 g_QNO_RM_MEETROC_6;
