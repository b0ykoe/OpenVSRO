#pragma once

#include "SR_GameServer/Quest/BasicQuest.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

class IGObj;
struct sQuestMission6;

// QNO_RM_OLDWOMAN_4.h: the quest QNO_RM_OLDWOMAN_4, a CBasicQuest with a vftable of its own.

// The quest QNO_RM_OLDWOMAN_4 (C134): after QNO_RM_OLDWOMAN_3 (level 79, party level 89, job 2)
// at NPC_RM_VILLAGECHIEF; three dialog missions (kind 6) at NPC_RM_SLAVE2 (it pays the quest:
// m_by6A 1), NPC_RM_SLAVE1 and NPC_RM_SLAVE3 (two pages each). Its talk (slot 22) is an older
// copy of CBasicQuest::OnEvent01 (no script, no real-time repeat test; the reward is a menu
// with the REWARD answer), its dialog missions run in its own slots 85 / 103 (a copy of
// CMissionDialog::OnEvent01 without the NPC list and the reward window of the last page).
BASIC_QUEST_CLASS_BEGIN(CQNO_RM_OLDWOMAN_4)
    // 22 (vf22 0x89F470): the talk of the four NPCs.
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 36 (nullsub_6 0x92F270, ret 0x10): eax is not set; 0 here.
    virtual int OnEvent20(IGObj* /*pObj*/, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/) // 36
    {
        return 0;
    }
    // 85 (vf85 0x89FA50): the dialog mission of the NPC the player talks to.
    virtual int OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer); // 85
    // 103 (vf103 0x89FDA0): one dialog mission's talk; 1 when it was done.
    virtual int OnDialogMission(sQuestMission6* pMission, IGObj* pNPC, int nEvent, int nKind,
                                IGObj* pPlayer);                            // 103
BASIC_QUEST_CLASS_END()

// The global object (0xD37A18; dynamic initializer sub_89F060, template Q001).
extern CQNO_RM_OLDWOMAN_4 g_QNO_RM_OLDWOMAN_4;
