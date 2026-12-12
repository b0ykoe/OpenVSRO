#pragma once

#include "SR_GameServer/WorldContextController.h"

// SiegeWorldContextController.h: CSiegeWorldContextController (vftable 0xB01468, 14 slots,
// 4 bytes), the controller of the fortress siege worlds. Slots 3 .. 13 call the objects'
// siege variants (the slot after the default one of the object); slot 2 is the base's.

class CSiegeWorldContextController : public CWorldContextController
{
public:
    // CSiegeWorldContextController::ctor (0x605430, __stdcall object): the base, the vftable.
    CSiegeWorldContextController() {}
    // sub_6054B0 (scalar deleting 0x605490): the vftable, then the base's (sub_6049E0).
    virtual ~CSiegeWorldContextController() {}                              // 0

    // CSiegeWorldContextController::vf01 (0x605420; folded with an ATL "return 3"): 3.
    virtual int GetKind();                                                  // 1

    virtual int IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg);                     // 3
    virtual int Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2);       // 4
    virtual int CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 5
    virtual int CanEnterJobMode(CGObjChar* pChar, DWORD dwKind, WORD* pwResult);   // 6
    virtual int IsFreeForJobMode(CGObjChar* pChar);                         // 7
    virtual int Slot08(CGObjChar* pChar, INT_PTR nValue);                       // 8
    virtual int Die(CGObjChar* pChar);                                      // 9
    virtual INT_PTR TakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                           INT_PTR nArg5);                                      // 10
    virtual INT_PTR Slot11(CGObjChar* pChar);                                   // 11
    virtual int Slot12(CGObjChar* pChar);                                   // 12
    virtual int SelectObject(CGObjChar* pChar, CGObjChar* pTarget);         // 13
};

C_ASSERT(sizeof(CSiegeWorldContextController) == 4);
