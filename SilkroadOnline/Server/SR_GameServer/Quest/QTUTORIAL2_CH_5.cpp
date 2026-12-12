#include "SR_GameServer/Quest/QTUTORIAL2_CH_5.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

#include "SR_GameServer/Quest/QTutorial2Step5.inl"

// QTUTORIAL2_CH_5.cpp: the quest objects of this .obj and the texts of the step 5 template.

// The texts of the quest (sQTutorial2Step5Text).
const sQTutorial2Step5Text CQTUTORIAL2_CH_5::s_Text =
{
    "QTUTORIAL2_CH_4",
    "QTUTORIAL2_CH_6",
    "NPC_CH_SOLDIER_SO1",
    "SN_CON_QTUTORIAL2_CH_5",
    "MOB_CH_GYO_CLON",
    "SN_NPC_CH_SOLDIER_SO1_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_5_01",
        "SN_TALK_QTUTORIAL2_CH_5_02",
        "SN_TALK_QTUTORIAL2_CH_5_03",
        "SN_TALK_QTUTORIAL2_CH_5_04",
        "SN_TALK_QTUTORIAL2_CH_5_05",
        "SN_TALK_QTUTORIAL2_CH_5_06",
        "SN_TALK_QTUTORIAL2_CH_5_07",
        "SN_TALK_QTUTORIAL2_CH_5_08",
    },
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_6_01",
        "SN_TALK_QTUTORIAL2_CH_6_02",
        NULL,
        NULL,
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_CH_6_07",
        NULL,
        "SN_TALK_QTUTORIAL2_CH_6_09",
    },
    0,
};

INT_PTR CQTUTORIAL2_CH_5::GiveWeapon(IGObj* pPlayer)
{
    return QTutorial2_GiveWeapon(pPlayer);
}

// The slots of the template (QTutorial2Step5.inl) for this quest.
template class CQTutorial2Step5<CQTUTORIAL2_CH_5>;

// sub_881620 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_5, g_QTUTORIAL2_CH_5, "QTUTORIAL2_CH_5")

// sub_8821A0 (player in esi): eax is the AddItem_EXT result.
INT_PTR QTutorial2_GiveWeapon(IGObj* pPlayer)
{
    DWORD dwWeapon = 0;
    DWORD dwType = 0;
    DWORD dwResult = 0;
    pPlayer->GetEquipedWeaponType((DWORD_PTR)&dwWeapon, (DWORD_PTR)&dwType);
    const char* pszWeapon;
    switch (dwType)
    {
    case 3:
        pszWeapon = "ITEM_CH_BLADE_01_C";
        break;
    case 4:
        pszWeapon = "ITEM_CH_SPEAR_01_C";
        break;
    case 5:
        pszWeapon = "ITEM_CH_TBLADE_01_C";
        break;
    case 6:
        pszWeapon = "ITEM_CH_BOW_01_C";
        break;
    default:
        pszWeapon = "ITEM_CH_SWORD_01_C";
        break;
    }
    return pPlayer->AddItem_EXT(0, pszWeapon, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
}
