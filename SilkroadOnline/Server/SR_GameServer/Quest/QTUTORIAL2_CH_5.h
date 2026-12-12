#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTutorial2Step5.h"

class IGObj;

// QTUTORIAL2_CH_5.h: the quest QTUTORIAL2_CH_5, a CBasicQuest with the overrides 22, 24 and 55
// (no members of its own). The Chinese tutorial step 5: one MOB_CH_GYO_CLON for
// NPC_CH_SOLDIER_SO1 (kill mission, counted in body mode 1); the accepted reward page gives the
// weapon of the equipped weapon type and starts QTUTORIAL2_CH_6.
//
// C134: the slots are the template CQTutorial2Step5 (QTutorial2Step5.h). The addresses of this
// class: 22 vf22 0x881B00, 24 sub_8818F0 (folded with EU_5), 55 0x881690.
class CQTUTORIAL2_CH_5 : public CQTutorial2Step5<CQTUTORIAL2_CH_5>
{
public:
    explicit CQTUTORIAL2_CH_5(const char* pszCodeName)
        : CQTutorial2Step5<CQTUTORIAL2_CH_5>(pszCodeName)
    {
    }

    // The weapon of the step (QTutorial2_GiveWeapon).
    static INT_PTR GiveWeapon(IGObj* pPlayer);

    // The texts of the quest (QTUTORIAL2_CH_5.cpp).
    static const sQTutorial2Step5Text s_Text;
};

// sub_8821A0 (player in esi; C130, QTUTORIAL2_CH_5.cpp): the weapon of
// the player's equipped weapon type (slot 154: 3 blade, 4 spear, 5 glaive, 6 bow, else sword;
// ITEM_CH_*_01_C) given (declared for CQTUTORIAL2_CH_6::OnEvent01, C125).
INT_PTR QTutorial2_GiveWeapon(IGObj* pPlayer);

// The global object (0xD2B498; dynamic initializer sub_881620, template Q001).
extern CQTUTORIAL2_CH_5 g_QTUTORIAL2_CH_5;
