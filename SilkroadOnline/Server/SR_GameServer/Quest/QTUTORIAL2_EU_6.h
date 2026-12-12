#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/QTutorial2Step6.h"
#include "SR_GameServer/Quest/QTUTORIAL2_CH_5.h"   // QTutorial2_GiveWeapon

class IGObj;

// QTUTORIAL2_EU_6.h: the .obj 0x888E80 .. 0x88AFB0 holds the quests QTUTORIAL2_CH_6 and
// QTUTORIAL2_EU_6.
//
// QTUTORIAL2_CH_6 (vftable 0xB2D6D4, 103 slots): a CBasicQuest with the overrides 22, 51, 55,
// 58, 61, 62, 63, 66 and 67 (no members of its own; the object 0xD2E058). The Chinese tutorial
// step 6 (after QTUTORIAL2_CH_5): NPC_CH_SOLDIER_SO1 gives the quest with a weapon by the
// equipped weapon type (sub_8821A0); wearing armour (event 40) completes the dialog mission;
// the reward (1100 exp, the reward slots) adds a pair of armour items by gender and armour type.
//
// QTUTORIAL2_EU_6 (vftable 0xB2D874, 103 slots; C133): the same code with QTUTORIAL2_EU_5,
// NPC_EU_ADVICE3, the QTUTORIAL2_EU_6 texts, country 1, the European armour (types 9 / 10) and
// weapons (sub_88A730). Slots 61 / 62 / 63 / 66 point at the same (folded) code in both.
//
// C133: both are the template CQTutorial2Step6 (QTutorial2Step6.h; the C125 CH_6 bodies).
class CQTUTORIAL2_CH_6 : public CQTutorial2Step6<CQTUTORIAL2_CH_6>
{
public:
    explicit CQTUTORIAL2_CH_6(const char* pszCodeName)
        : CQTutorial2Step6<CQTUTORIAL2_CH_6>(pszCodeName)
    {
    }

    // sub_8821A0 (QTUTORIAL2_CH_5.cpp): the weapon of the equipped weapon type.
    static INT_PTR GiveWeapon(IGObj* pPlayer)
    {
        return QTutorial2_GiveWeapon(pPlayer);
    }

    // The texts of the quest (QTUTORIAL2_EU_6.cpp).
    static const sQTutorial2Step6Text s_Text;
};

// The global object (0xD2E058; dynamic initializer sub_888ED0, template Q001).
extern CQTUTORIAL2_CH_6 g_QTUTORIAL2_CH_6;

// sub_88A730 (player in esi; C133; also called by chunk 136's code): the weapon of the player's
// equipped weapon type (slot 154: 8 .. 15 ITEM_EU_TSWORD / AXE / DARKSTAFF / TSTAFF / CROSSBOW /
// DAGGER / HARP / STAFF_01_C, else ITEM_EU_SWORD_01_C) given. eax is the AddItem_EXT result.
INT_PTR QTutorial2_GiveEuWeapon(IGObj* pPlayer);

class CQTUTORIAL2_EU_6 : public CQTutorial2Step6<CQTUTORIAL2_EU_6>
{
public:
    explicit CQTUTORIAL2_EU_6(const char* pszCodeName)
        : CQTutorial2Step6<CQTUTORIAL2_EU_6>(pszCodeName)
    {
    }

    // sub_88A730: the weapon of the equipped weapon type.
    static INT_PTR GiveWeapon(IGObj* pPlayer)
    {
        return QTutorial2_GiveEuWeapon(pPlayer);
    }

    // The texts of the quest (QTUTORIAL2_EU_6.cpp).
    static const sQTutorial2Step6Text s_Text;
};

// The global object (0xD2E5D0; dynamic initializer sub_889DC0, template Q001).
extern CQTUTORIAL2_EU_6 g_QTUTORIAL2_EU_6;
