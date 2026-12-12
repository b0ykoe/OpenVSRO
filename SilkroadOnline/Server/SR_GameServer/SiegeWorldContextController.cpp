#include "SR_GameServer/SiegeWorldContextController.h"

#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_2.h"

// SiegeWorldContextController.cpp: CSiegeWorldContextController (0x605420 .. 0x605640 of
// SR_GameServer). The controller itself is not used by the slots; each calls one slot or
// helper of the object (the CGObjPC ones on the object as a player).

// CSiegeWorldContextController::vf01 (0x605420)
int CSiegeWorldContextController::GetKind()
{
    return 3;
}

// CSiegeWorldContextController::vf03 (0x605500): slot 357 of the object.
int CSiegeWorldContextController::IsEnemy(CGObjChar* pChar, DWORD_PTR dwArg)
{
    return pChar->IsEnemyInSiege(dwArg);
}

// CSiegeWorldContextController::vf04 (0x605520): slot 402.
int CSiegeWorldContextController::Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2)
{
    return static_cast<CGObjPC*>(pChar)->vf402(dwArg1, dwArg2);
}

// CSiegeWorldContextController::vf05 (0x605540): slot 395.
int CSiegeWorldContextController::CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                                  INT_PTR nArg3)
{
    return pChar->CheckAttackableInSiege(nArg1, nArg2, nArg3);
}

// CSiegeWorldContextController::vf06 (0x605560): sub_52CA50 with the result pointer only
// (error 0x18A2, FALSE).
int CSiegeWorldContextController::CanEnterJobMode(CGObjChar* pChar, DWORD dwKind,
                                                  WORD* pwResult)
{
    return SiegeWorldContext_RefuseJobMode(pwResult);
}

// CSiegeWorldContextController::vf07 (0x605570): sub_52CA60, a jump to sub_529880.
int CSiegeWorldContextController::IsFreeForJobMode(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->IsFreeForJobMode();
}

// CSiegeWorldContextController::vf08 (0x605580): slot 404.
int CSiegeWorldContextController::Slot08(CGObjChar* pChar, INT_PTR nValue)
{
    return static_cast<CGObjPC*>(pChar)->vf404((DWORD)nValue);
}

// CSiegeWorldContextController::vf09 (0x6055A0): slot 307.
int CSiegeWorldContextController::Die(CGObjChar* pChar)
{
    return pChar->DieInSiege();
}

// CSiegeWorldContextController::vf10 (0x6055C0): slot 318.
INT_PTR CSiegeWorldContextController::TakeDamage(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                                 int nArg3,
                                             int nArg4, INT_PTR nArg5)
{
    return pChar->TakeDamageInSiege(nArg1, nArg2, nArg3, nArg4, nArg5);
}

// CSiegeWorldContextController::vf11 (0x6055F0): slot 416.
INT_PTR CSiegeWorldContextController::Slot11(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->vf416();
}

// CSiegeWorldContextController::vf12 (0x605610): slot 418.
int CSiegeWorldContextController::Slot12(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->vf418();
}

// CSiegeWorldContextController::vf13 (0x605630): sub_52DA40 (a jump to sub_52B040) with the
// target in ecx and the object in edx.
int CSiegeWorldContextController::SelectObject(CGObjChar* pChar, CGObjChar* pTarget)
{
    return static_cast<CGObjPC*>(pChar)->SelectObject(pTarget);
}
