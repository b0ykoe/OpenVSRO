#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/Quest/NormalEvent.h"

class IGObj;

// QEVChinsBox.h (C134): the treasure boxes of the tomb of Qin-Shi (QEV_CHINS_COURAGE_BOX,
// _TRIAL_BOX, _CHALLENGE_BOX, _HERO_BOX). The four vftables share the folded slots 30
// (sub_914A60), 36 (sub_877A00) and 38 (sub_914420): the base CQEVChinsBox. COURAGE / TRIAL
// repeat their slots 21 / 25 with other constants: the template CQEVChinsBoxT<TBox>
// (QEVChinsBox.inl), instantiated by each box's .cpp; TBox supplies s_Config and s_Reward.
// CHALLENGE (C136: vf21 0x9145C0, vf25 0x914B70 diffed: the template with other constants;
// sub_9147F0 its GiveEquipment; its reward 1 spawns one MOB_TQ_TREASURE_GUARD, sub_9146E0: the
// template calls TBox::SpawnRewardGuards) and HERO (chunk 140: vf25 0x9151C0, sub_914FC0) look
// the same: check its asm against the template when it is ported.

// The set-up of a box (slot 21; the COURAGE values in the comments). The binary stores nine
// pay items (all ITEM_ETC_HP_SPOTION_01, never given: slot 25 has its own rewards) with nine
// ratios, the key as the drop item.
struct sChinsBoxConfig
{
    DWORD       dwID;               // 10141
    const char* pszTalkMenuItem;    // "SN_QET_TQ_TREASUREBOX1"
    const char* pszNPC;             // "NPC_TQ_TREASUREBOX1"
    const char* pszKey;             // "ITEM_ETC_TREASUREBOX_KEY_COURAGE"
    float       fKeyDropRatio;      // 0.5 (percent of a monster of the tomb, slot 38)
    const char* pszTitle;           // "SN_NPC_TQ_TREASUREBOX1_QS"
    float       afRatio[9];         // the percent of the rewards 0 .. 8 of slot 25
};

// An equipment reward of slot 25 (the arguments of GiveEquipment).
struct sChinsBoxEquip
{
    BOOL        bRepairable;        // 0: the item gets MATTR_NOT_REPARABLE
    int         nArg8;              // AddItem_EXT's eighth argument
    BYTE        byKind;             // the kind of GetRandomRowNameByKind(9, kind)
};

// The rewards of slot 25 by the drawn index (the COURAGE values in the comments).
struct sChinsBoxReward
{
    float           fHurtPercent;   // 0: 10 (percent of the maximum HP taken, HurtPlayer)
                                    // 1: two guards (SpawnGuards)
    DWORD           dwGold;         // 2: 38000
    unsigned int    nPotionCount;   // 3: 50 ..
    const char*     pszPotion;      //    .. "ITEM_ETC_ALL_POTION_05"
    const char*     pszRecipe;      // 4: one "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_SHIELD_B"
    sChinsBoxEquip  aEquip[4];      // 5 .. 8: {0, 4, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}
};

class CQEVChinsBox : public CNormalEvent
{
public:
    explicit CQEVChinsBox(const char* pszCodeName)
        : CNormalEvent(pszCodeName)
    {
    }

    // 30 (sub_914A60, folded in the four boxes; QEV_CHINS_HERO_BOX.cpp): the talk of the box.
    // Kind 0: without the key m_psz854; with the key and a free slot slot 25 opens the box and
    // the menu closes; with the key and no free slot m_psz858. Kind 2 closes the menu.
    virtual INT_PTR OnEvent30(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 30
    // 36 (sub_877A00, folded; QEV_CH_EVENT_KISAENG_070919.h): the event 1 to slot 30.
    virtual INT_PTR OnEvent01(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)   // 36
    {
        return OnEvent30(pObj, nEvent, nKind, pPlayer);
    }
    // 38 (sub_914420, folded; QEV_CHINS_HERO_BOX.cpp): a monster of the tomb killed by the
    // player drops the key by the drop ratio (8 times the ratio for a party monster).
    virtual INT_PTR OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer);  // 38

    // sub_9140F0 (player in esi; QEV_CHINS_TRIAL_BOX.cpp): the percent of the maximum HP taken
    // from a PC (at least 1 HP left) with the text _02. 1; IsPC's 0 for another object.
    static int HurtPlayer(IGObj* pPlayer, float fPercent);
    // sub_913DE0 (__stdcall; QEV_CHINS_TRIAL_BOX.cpp): two MOB_TQ_TREASURE_GUARD_CLON at the
    // player with the text _03. 1; asserted, 0 without the monster or when a spawn fails.
    static int SpawnGuards(IGObj* pPlayer);
    // The guards of reward 1 of CQEVChinsBoxT<TBox>::GiveEventItems (C136): SpawnGuards for
    // COURAGE / TRIAL; CQEV_CHINS_CHALLENGE_BOX hides it with its own copy (sub_9146E0).
    static int SpawnRewardGuards(IGObj* pPlayer)
    {
        return SpawnGuards(pPlayer);
    }
    // sub_9149F0 (count in edi, player in esi, the code name pushed; chunk 136,
    // QEV_CHINS_HERO_BOX.cpp): nCount items given. 1; 0 for no count or no free slot,
    // asserted 0 when AddItem_EXT fails.
    static int GiveItemCount(IGObj* pPlayer, const char* pszCodeName, unsigned int nCount);
};

template <class TBox>
class CQEVChinsBoxT : public CQEVChinsBox
{
public:
    explicit CQEVChinsBoxT(const char* pszCodeName)
        : CQEVChinsBox(pszCodeName)
    {
    }

    // 21: the box from TBox::s_Config. 1.
    virtual int SetupConfig();                                              // 21
    // 25: the box opened: a reward drawn by the ratios (TBox::s_Reward), then the key taken.
    virtual int GiveEventItems(IGObj* pObj);                                // 25

    // sub_9137A0 / sub_913EF0 (player in esi; one copy per box): a random equipment item of
    // the kind (GetRandomRowNameByKind(9, kind)) given to a PC with a free slot, with
    // MATTR_NOT_REPARABLE unless bRepairable. 1; 0 without a PC, a free slot or an item name,
    // asserted 0 when AddItem_EXT fails.
    static int GiveEquipment(IGObj* pPlayer, BOOL bRepairable, int nArg8, BYTE byKind);
};
