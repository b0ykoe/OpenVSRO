#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/BasicQuest.h"

class IGObj;

// QArchemy.h (C140 porter): the repeatable Roc item quests QNO_RM_ARCHEMY_1 .. 8. The binary has
// the same talk code per quest (one copy per .obj, vf22 0x90F270 / 0x90FB00 / 0x910390 /
// 0x910E40 / 0x9116D0 / 0x911F60 / 0x9127F0 / 0x913080; diffed: only the item
// ITEM_QNO_RM_ARCHEMY_<n>); slot 63 is the shared CBasicQuest::DropGatherQuest (sub_9108B0). The
// rewrite keeps the talk once as the template CQArchemy<TQuest> (QArchemy.inl), instantiated by
// each quest's .cpp; TQuest supplies s_pszItem (three are paid). The setup is template Q005
// (QUEST_SETUP_GATHER_AT_NPC) in each class. The talk is CQMeetrocEct's with another order:
// kind 0 tests the reward (slot 59) instead of the item count, the pay page tests the count.
template <class TQuest>
class CQArchemy : public CBasicQuest
{
public:
    explicit CQArchemy(const char* pszCodeName)
        : CBasicQuest(pszCodeName)
    {
    }

    // 22: the talk of the quest's NPC (repeatable: the pay sets the status back to 4).
    virtual INT_PTR OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer);  // 22
    // 63 (sub_9108B0, folded): CBasicQuest::DropGatherQuest.
    virtual INT_PTR DropQuest(IGObj* pPlayer, int nArg);                        // 63

    enum { ITEM_COUNT = 3 };    // the items paid
};

// The class of a QNO_RM_ARCHEMY_<n> quest (its .cpp defines s_pszItem and instantiates the
// template).
#define QARCHEMY_CLASS(Class)                                                               \
    class Class : public CQArchemy<Class>                                                   \
    {                                                                                       \
    public:                                                                                 \
        explicit Class(const char* pszCodeName)                                             \
            : CQArchemy<Class>(pszCodeName)                                                 \
        {                                                                                   \
        }                                                                                   \
                                                                                            \
        virtual int SetupConfig();                                                          \
                                                                                            \
        static const char* const s_pszItem;                                                 \
    };
