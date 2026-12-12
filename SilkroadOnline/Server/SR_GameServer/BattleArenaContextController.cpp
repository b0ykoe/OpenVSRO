#include "SR_GameServer/WorldContextController.h"
#include "SR_GameServer/BattleArenaContextController.h"

#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"

// BattleArenaContextController.cpp: the folded slot bodies 0x604E00 .. 0x605140 of the world
// context controllers (CBattleArena-, CDataDrivenWCC_NormalizeA, CDefault-, CFlag-,
// CInstanceWorldContextController) and the own slots 4 .. 8 of CBattleArenaContextController
// (chunk 66). Each is __stdcall with the controller unused and only calls the object's slot.

// CBattleArenaContextController::vf04
int CBattleArenaContextController::Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2)
{
    return static_cast<CGObjPC*>(pChar)->vf411(dwArg1, dwArg2);
}

// CBattleArenaContextController::vf05
int CBattleArenaContextController::CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                                   INT_PTR nArg3)
{
    return pChar->CheckAttackableInBattleArena(nArg1, nArg2, nArg3);
}

// CBattleArenaContextController::vf06
int CBattleArenaContextController::CanEnterJobMode(CGObjChar* pChar, DWORD dwKind,
                                                   WORD* pwResult)
{
    return static_cast<CGObjPC*>(pChar)->vf413(dwKind, (DWORD_PTR)pwResult);
}

// CBattleArenaContextController::vf07
int CBattleArenaContextController::IsFreeForJobMode(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->vf412();
}

// CBattleArenaContextController::vf08
int CBattleArenaContextController::Slot08(CGObjChar* pChar, INT_PTR nValue)
{
    return static_cast<CGObjPC*>(pChar)->vf410((DWORD)nValue);
}

// sub_604E00 (slot 3): slot 356 of the object.
int CWorldContextController::ForwardIsEnemy(CGObjChar* pChar, DWORD_PTR dwArg)
{
    return pChar->IsEnemyDefault(dwArg);
}

// sub_605100 (slot 4): slot 401.
int CWorldContextController::ForwardSlot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2)
{
    return static_cast<CGObjPC*>(pChar)->vf401(dwArg1, dwArg2);
}

// sub_604E20 (slot 5): slot 394.
int CWorldContextController::ForwardCheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                                    INT_PTR nArg3)
{
    return pChar->CheckAttackableDefault(nArg1, nArg2, nArg3);
}

// sub_605120 (slot 6): sub_5297E0 (the kind byte, the player, the result).
int CWorldContextController::ForwardCanEnterJobMode(CGObjChar* pChar, DWORD dwKind,
                                                    WORD* pwResult)
{
    return static_cast<CGObjPC*>(pChar)->CanEnterJobMode((BYTE)dwKind, pwResult);
}

// sub_604E40 (slot 7): sub_529880.
int CWorldContextController::ForwardIsFreeForJobMode(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->IsFreeForJobMode();
}

// sub_604E50 (slot 8): slot 403.
int CWorldContextController::ForwardSlot08(CGObjChar* pChar, INT_PTR nValue)
{
    return static_cast<CGObjPC*>(pChar)->vf403((DWORD)nValue);
}

// sub_604FF0 (slot 9): slot 306.
int CWorldContextController::ForwardDie(CGObjChar* pChar)
{
    return pChar->DieDefault();
}

// sub_605140 (slot 10): slot 317.
INT_PTR CWorldContextController::ForwardTakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                               int nArg3, int nArg4, INT_PTR nArg5)
{
    return pChar->TakeDamageDefault(nArg1, nArg2, nArg3, nArg4, nArg5);
}

// sub_605010 (slot 11): slot 415.
INT_PTR CWorldContextController::ForwardSlot11(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->vf415();
}
