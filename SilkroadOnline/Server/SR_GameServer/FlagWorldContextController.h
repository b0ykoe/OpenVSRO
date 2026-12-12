#pragma once

#include "SR_GameServer/WorldContextController.h"

// FlagWorldContextController.h: CFlagWorldContextController (vftable 0xB013F0, 14 slots,
// 4 bytes; ctor 0x605180 / dtor sub_605200, both only the vftable and the base; scalar
// deleting vf00 0x6051E0), the controller of the flag worlds (kind 4). Slots 4 .. 8 call the
// flag world variants of the objects' slots; the others keep the defaults.

class CFlagWorldContextController : public CWorldContextController
{
public:
    // CFlagWorldContextController::ctor (0x605180): the base, the vftable.
    CFlagWorldContextController() {}
    // sub_605200 (scalar deleting CFlagWorldContextController::vf00 0x6051E0)
    virtual ~CFlagWorldContextController() {}                               // 0

    // 0x605170 (IDA: __RTC_NumErrors_1, mov eax 4): 4.
    virtual int GetKind() { return 4; }                                     // 1

    virtual int IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg)                      // 3 sub_604E00
    {
        return ForwardIsEnemy(pChar, dwArg);
    }
    // CFlagWorldContextController::vf04 (0x605250): slot 407 of the object.
    virtual int Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2);       // 4
    // CFlagWorldContextController::vf05 (0x605270): a player (slot 7 is 1) checks with slot
    // 406, any other object with slot 394 (CheckAttackableDefault); the three values as they
    // are.
    virtual int CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 5
    // CFlagWorldContextController::vf06 (0x6052B0): slot 409 (the two values as they are).
    virtual int CanEnterJobMode(CGObjChar* pChar, DWORD dwKind, WORD* pwResult);   // 6
    // CFlagWorldContextController::vf07 (0x6052D0): slot 408.
    virtual int IsFreeForJobMode(CGObjChar* pChar);                         // 7
    // CFlagWorldContextController::vf08 (0x6052F0): slot 405.
    virtual int Slot08(CGObjChar* pChar, INT_PTR nValue);                       // 8
    virtual int Die(CGObjChar* pChar)                                       // 9 sub_604FF0
    {
        return ForwardDie(pChar);
    }
    virtual INT_PTR TakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                           INT_PTR nArg5)                                       // 10 sub_605140
    {
        return ForwardTakeDamage(pChar, nArg1, nArg2, nArg3, nArg4, nArg5);
    }
    virtual INT_PTR Slot11(CGObjChar* pChar)                                    // 11 sub_605010
    {
        return ForwardSlot11(pChar);
    }
    virtual int Slot12(CGObjChar* pChar)                                    // 12 sub_605400
    {
        return ForwardSlot12(pChar);
    }
    virtual int SelectObject(CGObjChar* pChar, CGObjChar* pTarget)          // 13 NoOp_10 0x605310
    {
        return ForwardSelectObject(pChar, pTarget);
    }
};

C_ASSERT(sizeof(CFlagWorldContextController) == 4);
