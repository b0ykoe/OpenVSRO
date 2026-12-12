#pragma once

#include <windows.h>

class CGObjPC;

// IQuest (RTTI .?AVIQuest@@, the first base of CQuestBase): the quest interface. No vftable of its
// own in the original (no locator): __declspec(novtable). Which of CQuestBase's twenty slots the
// interface declares is not visible in the binary; it declares all of them, so the tables of the
// quests are the same either way.
class __declspec(novtable) IQuest
{
public:
    virtual int Slot00(DWORD dwArg1, DWORD dwArg2) = 0;                     // 0
    virtual int CheckRaise(DWORD_PTR dwArg1, DWORD_PTR dwArg2) = 0;                 // 1
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer) =
        0;  // 2
    virtual INT_PTR OnAccepted(CGObjPC* pPC) = 0;                               // 3
    virtual int Slot04() = 0;                                               // 4
    virtual const char* GetName() = 0;                                      // 5
    virtual DWORD GetID() = 0;                                              // 6
    virtual int IsAutoQuest() = 0;                                          // 7
    virtual int GetMinLevel() = 0;                                          // 8
    virtual BYTE IsEvent() = 0;                                             // 9
    virtual BYTE Slot10() = 0;                                              // 10
    virtual BYTE Slot11() = 0;                                              // 11
    virtual BYTE IsGlobalEvent() = 0;                                       // 12
    virtual void OnScriptReset13(DWORD dwID, const char* pszCodeName) = 0;  // 13
    virtual void OnScriptReset14(DWORD dwID, const char* pszCodeName) = 0;  // 14
    virtual void Slot15() = 0;                                              // 15
    virtual int Slot16(DWORD dwValue, DWORD dwObj) = 0;                     // 16
    virtual int Slot17() = 0;                                               // 17
    virtual int Slot18(const char* pszArg) = 0;                             // 18
    virtual int Slot19() = 0;                                               // 19
};
