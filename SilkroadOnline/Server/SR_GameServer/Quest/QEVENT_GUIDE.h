#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QuestBase.h"

class CGObjPC;

// QEVENT_GUIDE.h: the .obj of the quest object QEVENT_GUIDE (0x88AFB0 .. 0x88B0C0; C137).
//
// CQEVENT_GUIDE (vftable 0xB2DA14, 20 slots, 0x34 bytes): a CQuestBase whose quest data only
// holds the event guide bits of the player (CGObjPC reads the quest data of "QEVENT_GUIDE").
// Slots 2 (nullsub_6 0x92F270) and 4 (nullsub_1 0x66B100) are empty; 3 closes the quest at
// once; 17 looks the quest ID up. The other slots are CQuestBase's.
class CQEVENT_GUIDE : public CQuestBase
{
public:
    // sub_88B000 (the dynamic initializer of 0xD2EB44): CQuestBase with the code name, then
    // the vftable.
    explicit CQEVENT_GUIDE(const char* pszCodeName)
        : CQuestBase(pszCodeName)
    {
    }

    // 2 (nullsub_6 0x92F270, ret 10h; eax not set: 0 here).
    virtual INT_PTR RaiseEvent(DWORD_PTR /*dwArg1*/, DWORD /*dwEvent*/, DWORD /*dwKind*/,
                               DWORD_PTR /*dwPlayer*/)
    {
        return 0;
    }
    // 3 (vf03 0x88B0A0): the quest status of the player set to 5 (UpdateQuestStatus 5, 1, 1);
    // its result.
    virtual INT_PTR OnAccepted(CGObjPC* pPC);                                   // 3
    // 4 (nullsub_1 0x66B100; eax not set: 0 here).
    virtual int Slot04()
    {
        return 0;
    }
    // 17 (vf17 0x88B070): m_dwID = the quest ID of the code name; TRUE when it is not 0.
    virtual int Slot17();                                                   // 17

    DWORD m_dw30;   // +30 (not set by the constructor; the object is a zero-initialised global)
};

C_ASSERT(sizeof(CQEVENT_GUIDE) == 0x34);

// The global object (0xD2EB44; dynamic initializer sub_88B000).
extern CQEVENT_GUIDE g_QEVENT_GUIDE;
