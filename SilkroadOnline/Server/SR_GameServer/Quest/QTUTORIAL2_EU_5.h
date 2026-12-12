#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTutorial2Step5.h"
#include "SR_GameServer/Quest/QTUTORIAL2_EU_6.h"   // QTutorial2_GiveEuWeapon

class IGObj;

// QTUTORIAL2_EU_5.h: the quest QTUTORIAL2_EU_5, a CBasicQuest with the overrides 22, 24 and 55
// (no members of its own). The European tutorial step 5: one MOB_EU_EDENP for NPC_EU_ADVICE3
// (kill mission, counted in body mode 1); the accepted reward page gives the weapon of the
// equipped weapon type (twice, BUG(GS-3930)) and starts QTUTORIAL2_EU_6.
//
// C136: the slots are the template CQTutorial2Step5 (QTutorial2Step5.h; diffed with CH_5: the
// texts, the country 1 and the second weapon). The addresses of this class: 22 vf22 0x887C00,
// 24 sub_8818F0 (folded with CH_5), 55 0x8879A0.
class CQTUTORIAL2_EU_5 : public CQTutorial2Step5<CQTUTORIAL2_EU_5>
{
public:
    explicit CQTUTORIAL2_EU_5(const char* pszCodeName)
        : CQTutorial2Step5<CQTUTORIAL2_EU_5>(pszCodeName)
    {
    }

    // sub_88A730: the weapon of the equipped weapon type.
    static INT_PTR GiveWeapon(IGObj* pPlayer)
    {
        return QTutorial2_GiveEuWeapon(pPlayer);
    }
    // sub_88A730 again after the next quest's ID lookup (from the asm).
    // BUG(GS-3930): the accepted page gives the step weapon twice.
    static INT_PTR GiveWeaponAgain(IGObj* pPlayer)
    {
        return QTutorial2_GiveEuWeapon(pPlayer);
    }

    // The texts of the quest (QTUTORIAL2_EU_5.cpp).
    static const sQTutorial2Step5Text s_Text;
};

// The global object (0xD2D568; dynamic initializer sub_887930, template Q001).
extern CQTUTORIAL2_EU_5 g_QTUTORIAL2_EU_5;
