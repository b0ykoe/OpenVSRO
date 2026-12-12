#include "SR_GameServer/Quest/QTUTORIAL2_EU_6.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

// QTUTORIAL2_EU_6.cpp: the quest objects of this .obj, their texts, sub_88A730 and the template
// CQTutorial2Step6 (QTutorial2Step6.inl; CQTUTORIAL2_CH_6's slots of chunk 125, made a template
// for CQTUTORIAL2_EU_6 in C133).

#include "SR_GameServer/Quest/QTutorial2Step6.inl"

// sub_888ED0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_6, g_QTUTORIAL2_CH_6, "QTUTORIAL2_CH_6")

// The texts of QTUTORIAL2_CH_6 (sQTutorial2Step6Text).
const sQTutorial2Step6Text CQTUTORIAL2_CH_6::s_Text =
{
    "QTUTORIAL2_CH_5",
    0,
    "NPC_CH_SOLDIER_SO1",
    "SN_CON_QTUTORIAL2_CH_6_1",
    { "SN_TALK_QTUTORIAL2_CH_3_04", "SN_TALK_QTUTORIAL2_CH_6_09" },
    "SN_NPC_CH_SOLDIER_SO1_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_6_01",
        "SN_TALK_QTUTORIAL2_CH_6_02",
        "SN_TALK_QTUTORIAL2_CH_6_03",
        "SN_TALK_QTUTORIAL2_CH_6_04",
        "SN_TALK_QTUTORIAL2_CH_6_05",
        "SN_TALK_QTUTORIAL2_CH_6_06",
        "SN_TALK_QTUTORIAL2_CH_6_07",
        "SN_TALK_QTUTORIAL2_CH_6_08",
        "SN_TALK_QTUTORIAL2_CH_6_09",
        "SN_TALK_QTUTORIAL2_CH_6_10",
        "SN_TALK_QTUTORIAL2_CH_6_11"
    },
    "SN_TALK_QTUTORIAL2_CH_6_11",
    1,
    2,
    {
        {
            { "ITEM_CH_W_CLOTHES_01_AA_C", "ITEM_CH_W_CLOTHES_01_FA_B" },
            { "ITEM_CH_W_LIGHT_01_AA_C", "ITEM_CH_W_LIGHT_01_FA_B" },
            { "ITEM_CH_W_HEAVY_01_AA_C", "ITEM_CH_W_HEAVY_01_FA_B" }
        },
        {
            { "ITEM_CH_M_CLOTHES_01_AA_C", "ITEM_CH_M_CLOTHES_01_FA_B" },
            { "ITEM_CH_M_LIGHT_01_AA_C", "ITEM_CH_M_LIGHT_01_FA_B" },
            { "ITEM_CH_M_HEAVY_01_AA_C", "ITEM_CH_M_HEAVY_01_FA_B" }
        }
    }
};

// sub_889DC0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_EU_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_EU_6, g_QTUTORIAL2_EU_6, "QTUTORIAL2_EU_6")

// The texts of QTUTORIAL2_EU_6 (sQTutorial2Step6Text).
const sQTutorial2Step6Text CQTUTORIAL2_EU_6::s_Text =
{
    "QTUTORIAL2_EU_5",
    1,
    "NPC_EU_ADVICE3",
    "SN_CON_QTUTORIAL2_EU_6_1",
    { "SN_TALK_QTUTORIAL2_EU_6_04", "SN_TALK_QTUTORIAL2_EU_6_10" },
    "SN_NPC_EU_ADVICE3_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_EU_6_01",
        "SN_TALK_QTUTORIAL2_EU_6_02",
        "SN_TALK_QTUTORIAL2_EU_6_03",
        "SN_TALK_QTUTORIAL2_EU_6_04",
        "SN_TALK_QTUTORIAL2_EU_6_05",
        "SN_TALK_QTUTORIAL2_EU_6_06",
        "SN_TALK_QTUTORIAL2_EU_6_07",
        "SN_TALK_QTUTORIAL2_EU_6_08",
        "SN_TALK_QTUTORIAL2_EU_6_09",
        "SN_TALK_QTUTORIAL2_EU_6_10",
        "SN_TALK_QTUTORIAL2_EU_6_11"
    },
    "SN_TALK_QTUTORIAL2_EU_6_07",
    9,
    10,
    {
        {
            { "ITEM_EU_W_CLOTHES_01_AA_C", "ITEM_EU_W_CLOTHES_01_FA_B" },
            { "ITEM_EU_W_LIGHT_01_AA_C", "ITEM_EU_W_LIGHT_01_FA_B" },
            { "ITEM_EU_W_HEAVY_01_AA_C", "ITEM_EU_W_HEAVY_01_FA_B" }
        },
        {
            { "ITEM_EU_M_CLOTHES_01_AA_C", "ITEM_EU_M_CLOTHES_01_FA_B" },
            { "ITEM_EU_M_LIGHT_01_AA_C", "ITEM_EU_M_LIGHT_01_FA_B" },
            { "ITEM_EU_M_HEAVY_01_AA_C", "ITEM_EU_M_HEAVY_01_FA_B" }
        }
    }
};

// sub_88A730 (player in esi): eax is the AddItem_EXT result.
INT_PTR QTutorial2_GiveEuWeapon(IGObj* pPlayer)
{
    DWORD dwWeapon = 0;
    DWORD dwType = 0;
    DWORD dwResult = 0;
    pPlayer->GetEquipedWeaponType((DWORD_PTR)&dwWeapon, (DWORD_PTR)&dwType);
    const char* pszWeapon;
    switch (dwType)
    {
    case 8:
        pszWeapon = "ITEM_EU_TSWORD_01_C";
        break;
    case 9:
        pszWeapon = "ITEM_EU_AXE_01_C";
        break;
    case 10:
        pszWeapon = "ITEM_EU_DARKSTAFF_01_C";
        break;
    case 11:
        pszWeapon = "ITEM_EU_TSTAFF_01_C";
        break;
    case 12:
        pszWeapon = "ITEM_EU_CROSSBOW_01_C";
        break;
    case 13:
        pszWeapon = "ITEM_EU_DAGGER_01_C";
        break;
    case 14:
        pszWeapon = "ITEM_EU_HARP_01_C";
        break;
    case 15:
        pszWeapon = "ITEM_EU_STAFF_01_C";
        break;
    default:
        pszWeapon = "ITEM_EU_SWORD_01_C";
        break;
    }
    return pPlayer->AddItem_EXT(0, pszWeapon, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
}
