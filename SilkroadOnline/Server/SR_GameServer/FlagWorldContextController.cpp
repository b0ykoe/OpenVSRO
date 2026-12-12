#include "SR_GameServer/FlagWorldContextController.h"

#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"

// FlagWorldContextController.cpp: the own slots 4 .. 8 of CFlagWorldContextController
// (chunk 67). Each is __stdcall with the controller unused and only calls the object's slot.

// CFlagWorldContextController::vf04
int CFlagWorldContextController::Slot04(CGObjChar* pChar, DWORD dwArg1, DWORD dwArg2)
{
    return static_cast<CGObjPC*>(pChar)->vf407(dwArg1, dwArg2);
}

// CFlagWorldContextController::vf05
int CFlagWorldContextController::CheckAttackable(CGObjChar* pChar, INT_PTR nArg1, int nArg2,
                                                 INT_PTR nArg3)
{
    if (pChar->IsPC() == 1)
        return static_cast<CGObjPC*>(pChar)->vf406((DWORD)nArg1, (DWORD)nArg2, (DWORD)nArg3);
    return pChar->CheckAttackableDefault(nArg1, nArg2, nArg3);
}

// CFlagWorldContextController::vf06
int CFlagWorldContextController::CanEnterJobMode(CGObjChar* pChar, DWORD dwKind,
                                                 WORD* pwResult)
{
    return static_cast<CGObjPC*>(pChar)->vf409(dwKind, (DWORD_PTR)pwResult);
}

// CFlagWorldContextController::vf07
int CFlagWorldContextController::IsFreeForJobMode(CGObjChar* pChar)
{
    return static_cast<CGObjPC*>(pChar)->vf408();
}

// CFlagWorldContextController::vf08
int CFlagWorldContextController::Slot08(CGObjChar* pChar, INT_PTR nValue)
{
    return static_cast<CGObjPC*>(pChar)->vf405((DWORD)nValue);
}
