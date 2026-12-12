#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QMeetrocEct.h (C136): the repeatable Roc deliver quests QNO_RM_MEETROC_ECT_1 / 2 / 3. The
// binary has the same talk code per quest (one copy per .obj, vf22 0x90D9B0 / 0x90E1C0 /
// 0x90E9C0) with the item and its count of the quest; slot 63 is the shared
// CBasicQuest::DropGatherQuest (sub_9108B0). The rewrite keeps the talk once as the template
// CQMeetrocEct<TQuest> (QMeetrocEct.inl), instantiated by each quest's .cpp; TQuest supplies
// s_pszItem and s_nItemCount (ECT_1: ITEM_QNO_RM_MEETROC_ECT_01, 7; ECT_2 (C140): _02, 10;
// ECT_3: _03, 15). The setup
// is template Q005 (QUEST_SETUP_GATHER_AT_NPC) in each class.
template <class TQuest>
class CQMeetrocEct : public CBasicQuest
{
public:
    explicit CQMeetrocEct(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22: the talk of the quest's NPC (repeatable: the pay sets the status back to 4).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 63 (sub_9108B0, folded): CBasicQuest::DropGatherQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63
};
