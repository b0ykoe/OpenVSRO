#pragma once

#include "SR_GameServer/WorldContextController.h"

// BattleArenaContextController.h: CBattleArenaContextController (vftable 0xB01378, 14 slots,
// 4 bytes; ctor 0x604E80 / dtor sub_604F00, both only the vftable and the base), the
// controller of the battle arena worlds (kind 5). Slots 4 .. 8 call the battle arena variants
// of the objects' slots; the others keep the defaults.

class CBattleArenaContextController : public CWorldContextController
{
public:
    // CBattleArenaContextController::ctor (0x604E80): the base, the vftable.
    CBattleArenaContextController() {}
    // sub_604F00 (scalar deleting CBattleArenaContextController::vf00 0x604EE0)
    virtual ~CBattleArenaContextController() {}                             // 0

    // 0x604E70 (IDA: __RTC_NumErrors_0, mov eax 5): 5.
    virtual int GetKind() { return 5; }                                     // 1

    virtual int IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg)                      // 3 sub_604E00
    {
        return ForwardIsEnemy(pChar, dwArg);
    }
    // CBattleArenaContextController::vf04 (0x604F50): slot 411 of the object.
    virtual int Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2);       // 4
    // CBattleArenaContextController::vf05 (0x604F70): slot 396 (CheckAttackableInBattleArena).
    virtual int CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 5
    // CBattleArenaContextController::vf06 (0x604F90): slot 413 (the two values as they are).
    virtual int CanEnterJobMode(CGObjChar* pChar, DWORD dwKind, WORD* pwResult);   // 6
    // CBattleArenaContextController::vf07 (0x604FB0): slot 412.
    virtual int IsFreeForJobMode(CGObjChar* pChar);                         // 7
    // CBattleArenaContextController::vf08 (0x604FD0): slot 410.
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

C_ASSERT(sizeof(CBattleArenaContextController) == 4);

// ---------------------------------------------------------------------------------------------
// CDefaultWorldContextController (vftable 0xB013B4, 14 slots, 4 bytes; ctor 0x605030 / dtor
// sub_6050B0, only the vftable and the base; deleting slot 0 0x605090): the controller of the
// world "INS_DEFAULT" (CGameWorldMgr::Initialize). Kind 1; every other slot keeps the defaults.

class CDefaultWorldContextController : public CWorldContextController
{
public:
    CDefaultWorldContextController() {}
    virtual ~CDefaultWorldContextController() {}                            // 0

    // ReturnConst_1_3 (0x5ECFD0): 1.
    virtual int GetKind() { return 1; }                                     // 1

    WORLD_CONTEXT_CONTROLLER_FORWARD_SLOTS()                                // 3 .. 13
};

C_ASSERT(sizeof(CDefaultWorldContextController) == 4);
