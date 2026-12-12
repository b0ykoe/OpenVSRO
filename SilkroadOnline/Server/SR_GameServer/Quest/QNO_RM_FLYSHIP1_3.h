#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class CGObjPC;
class IGObj;

// QNO_RM_FLYSHIP1_3.h: the quest QNO_RM_FLYSHIP1_3 (vftable 0xB2FD14, 103 slots; the .obj
// 0x89C450 .. 0x89D590), a CBasicQuest with the overrides 1, 3, 22, 32, 39, 42 and 55 (no members
// of its own; the object 0xD36438, dynamic initializer sub_89C4A0, template Q001). The catch
// quest after QNO_RM_FLYSHIP1_2 (level 72, party level 82) at NPC_RM_FLYSHIP1: using the item
// ITEM_QNO_RM_FLYSHIP1_3_01 on a MOB_QT_01_ANTELOPE_CLON (slot 1; a level-dependent chance)
// catches it as the COS MOB_QT_01_ANTELOPE_CLON_COS (the catch monster of slot 91), which must
// be brought to the NPC within 50 seconds (the timer, slot 32). sBasicQuestData: m_byRemainTime
// the seconds left, m_w0A 10 while the COS is caught, 5 after a loss.
//
// C125: the class had only its global (BASIC_QUEST_CLASS); its slots are declared now.
class CQNO_RM_FLYSHIP1_3 : public CBasicQuest
{
public:
    explicit CQNO_RM_FLYSHIP1_3(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 1 (vf01 0x89D0E0; player, item): the catch item used on the selected antelope: the chance
    // is 50 % less 3 % per level the monster is above the player; a hit spawns the COS at the
    // trapped place, starts the 50 seconds and sends SN_TALK_QNO_RM_FLYSHIP1_3_09, a miss _16;
    // then the catch result (1 / 2). 1 after a try; 0 otherwise.
    virtual int CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem);                   // 1
    // 3 (vf03 0x89C7B0): in progress: the time left resent, then slot 58.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 22 (vf22 0x89CB80): the talk of NPC_RM_FLYSHIP1 (CBasicQuest::OnEvent01's pages without the
    // script function): the reward page needs the caught COS, which is taken by the pay.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 32 (vf32 0x89C850): event 14, the second timer: the time counts down (messages at 10 and
    // 5); at 0 the COS is deleted and the catch restarts (m_w0A 5).
    virtual INT_PTR OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 32
    // 39 (vf39 0x89C9C0): event 25, a death: killed by a player with the COS, or the COS itself
    // killed: the COS is deleted and the catch restarts (texts _17 / _12).
    virtual int OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 39
    // 42 (vf42 0x89D410): event 30: while caught (m_w0A 10) without the COS, it is spawned again
    // at the player.
    virtual INT_PTR OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther); // 42
    // 55 (vf55 0x89C510): the configuration (one catch mission, kind 8), the reward, then the
    // catch monster (slot 91 with 30).
    virtual int SetupConfig();                                              // 55
};

// The global object (0xD36438; dynamic initializer sub_89C4A0, template Q001).
extern CQNO_RM_FLYSHIP1_3 g_QNO_RM_FLYSHIP1_3;
