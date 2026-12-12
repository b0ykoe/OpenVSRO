#include "SR_GameServer/Quest/QEV_CHINS_HERO_BOX.h"
#include "SR_GameServer/Quest/QuestTemplates.h"

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameServerExtern.h"        // GOBJ_ENTRY_POINT (C136)
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem, sQuestMenuContext
#include "SR_GameServer/Quest/QEVChinsBox.inl"    // CQEVChinsBoxT<CQEV_CHINS_CHALLENGE_BOX> (C136)

// QEV_CHINS_HERO_BOX.cpp: the event QEV_CHINS_HERO_BOX (0x914420 .. 0x915420) and the folded
// CQEVChinsBox slots of this range (C134).

// sub_914420 (slot 38 of the four boxes; from the asm). Without a key code name eax is not set
// (0 here). The object (the killed monster) must be a monster of the tomb (slot 195); one that
// is no monster asserts. The factor 1.0 (8.0 for a party monster, slot 193) times the key's
// drop ratio goes to CheckPercent; a hit drops one key owned by the player (ForceDropItem;
// the five trailing zeros are pushed before GetGameID). eax: the last call's result.
INT_PTR CQEVChinsBox::OnEvent06(IGObj* pObj, int /*nEvent*/, int /*nKind*/, IGObj* pPlayer)
{
    if (!m_apszDropItem[0])
        return 0;   // eax not set
    int nResult = pObj->IsChinsTombMonster();
    if (!nResult)
        return nResult;
    float fFactor = 1.0f;
    if (!pObj->IsMonster())
    {
        BSAssertFail();
        return 0;   // eax: BSAssertFail's
    }
    if (pObj->IsPartySupportMonster() == 1)
        fFactor = 8.0f;
    float fPercent = m_afDropRatio[0] * fFactor;
    if (!g_pEventGameServer->CheckPercent(fPercent))
        return 0;
    return pObj->ForceDropItem((DWORD_PTR)m_apszDropItem[0], 1, pPlayer->GetGameID(), 0, 0,
                               0, 0, 0);
}

// sub_9149F0 (chunk 136; count in edi, player in esi, the code name pushed; from the asm).
// AddItem_EXT(0, name, count, &result, 0, 0, 0, 0, 0, 1, 0, 0) after a non-zero count and a free
// slot. 1 on result 1; else asserted, 0.
int CQEVChinsBox::GiveItemCount(IGObj* pPlayer, const char* pszCodeName, unsigned int nCount)
{
    DWORD dwResult = 0;
    if (!nCount || !pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        return 0;
    pPlayer->AddItem_EXT(0, pszCodeName, (int)nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        return 1;
    BSAssertFail();
    return 0;
}

// sub_914A60 (slot 30 of the four boxes; from the asm; the NPC, event, kind, player). Kind 0,
// page 0, the answer m_adw878[1]: no key (InquireSameItem count 0) m_psz854; a key and a free
// slot (the FindEmptySlotNum BYTE; its DWORD is the player's argument slot, zeroed) slot 25,
// then the menu closes; a key and no free slot m_psz858. Kind 2 closes the menu. eax: the
// call's, else nKind - 2.
INT_PTR CQEVChinsBox::OnEvent30(IGObj* pObj, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pContext = QuestScript::GetMenuContext(pPlayer);
    int nIndex = FindNPCIndex((DWORD_PTR)pObj);
    if (nKind != 0)
    {
        if (nKind == 2)
        {
            pPlayer->TerminateMenu();
            return 0;   // eax: TerminateMenu's (void)
        }
        return nKind - 2;
    }
    DWORD dwResult = 0;
    const char* pszText;
    if (!QuestScript::InquireItem(pPlayer, m_apszDropItem[0], 2, (DWORD)-1))
    {
        pszText = m_psz854;
    }
    else if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
    {
        pszText = m_psz858;
    }
    else
    {
        GiveEventItems(pPlayer);
        pPlayer->TerminateMenu();
        return 0;   // eax: TerminateMenu's (void)
    }
    pContext->m_dwPage = 0;
    return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)pszText, (DWORD_PTR)&m_adw878[1], 1,
                             m_aadwNPCHandler[nIndex][0], 0, 0);
}

// CQEV_CHINS_HERO_BOX::vf21 (0x914E90): the stores in the binary's order.
int CQEV_CHINS_HERO_BOX::SetupConfig()
{
    m_afRatio[0] = 2.2042f;
    m_nPayItemCount = 9;
    m_nRatioCount = 9;
    m_afRatio[1] = 5.0f;
    m_apszPayItem[0] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[2] = 42.5f;
    m_apszPayItem[1] = "ITEM_ETC_HP_SPOTION_01";
    m_apszPayItem[2] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[3] = 20.0f;
    m_apszPayItem[3] = "ITEM_ETC_HP_SPOTION_01";
    m_apszPayItem[4] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[4] = 23.0f;
    m_apszPayItem[5] = "ITEM_ETC_HP_SPOTION_01";
    m_apszPayItem[6] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[5] = 5.6666f;
    m_apszPayItem[7] = "ITEM_ETC_HP_SPOTION_01";
    m_apszPayItem[8] = "ITEM_ETC_HP_SPOTION_01";
    m_afRatio[6] = 1.0625f;
    m_dwID = 10144;
    m_dwTalkMenuItem = (DWORD_PTR)"SN_QET_TQ_TREASUREBOX4";
    m_afRatio[7] = 0.5666f;
    m_byGlobalEvent = 1;
    m_apszNPCCodeName[0] = "NPC_TQ_TREASUREBOX4";
    m_afRatio[8] = 0.0001f;
    m_apszDropItem[0] = "ITEM_ETC_TREASUREBOX_KEY_HERO";
    m_adw878[0] = (DWORD_PTR)"SN_TALK_QEV_CH_EVENT_KISAENG_070214_B";
    m_afDropRatio[0] = 0.025f;
    m_adw878[1] = (DWORD_PTR)"SN_TALK_COMMON_EXIT";
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_TQ_TREASUREBOX4_QS";
    m_psz854 = "SN_TALK_QET_TQ_TREASUREBOX_04";
    m_psz858 = "SN_TALK_QET_TQ_TREASUREBOX_05";
    return 1;
}

// sub_914E20 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_CHINS_HERO_BOX", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_CHINS_HERO_BOX, g_QEV_CHINS_HERO_BOX, "QEV_CHINS_HERO_BOX")

// sub_914550 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_CHINS_CHALLENGE_BOX", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_CHINS_CHALLENGE_BOX, g_QEV_CHINS_CHALLENGE_BOX, "QEV_CHINS_CHALLENGE_BOX")

// ---------------------------------------------------------------------------------------------
// CQEV_CHINS_CHALLENGE_BOX (C136).

// vf21 (0x9145C0): the ratios as the binary's floats.
const sChinsBoxConfig CQEV_CHINS_CHALLENGE_BOX::s_Config =
{
    10143,
    "SN_QET_TQ_TREASUREBOX3",
    "NPC_TQ_TREASUREBOX3",
    "ITEM_ETC_TREASUREBOX_KEY_CHALLENGE",
    0.16666667f,
    "SN_NPC_TQ_TREASUREBOX3_QS",
    { 8.6398001f, 30.0f, 30.0f, 20.0f, 10.0f, 1.02f, 0.21250001f, 0.1275f, 0.00019999999f },
};

// vf25 (0x914B70): the switch cases 0 .. 8; the equipment of sub_9147F0 (flag, eighth
// argument, kind as pushed).
const sChinsBoxReward CQEV_CHINS_CHALLENGE_BOX::s_Reward =
{
    30.0f,
    110000,
    10,
    "ITEM_ETC_MP_SPOTION_01",
    "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ARMOR_B",
    { { 0, 6, 0 }, { 1, 3, 0 }, { 0, 0, 2 }, { 1, 0, 2 } },
};

template class CQEVChinsBoxT<CQEV_CHINS_CHALLENGE_BOX>;

// C140 porter: the values of CQEV_CHINS_HERO_BOX (vf21 0x914E90 above, the same values).
const sChinsBoxConfig CQEV_CHINS_HERO_BOX::s_Config =
{
    10144,
    "SN_QET_TQ_TREASUREBOX4",
    "NPC_TQ_TREASUREBOX4",
    "ITEM_ETC_TREASUREBOX_KEY_HERO",
    0.025f,
    "SN_NPC_TQ_TREASUREBOX4_QS",
    { 2.2042f, 5.0f, 42.5f, 20.0f, 23.0f, 5.6666f, 1.0625f, 0.5666f, 0.0001f },
};

// vf25 (0x9151C0; C140 porter, diffed with CHALLENGE 0x914B70): the switch cases 0 .. 8; the
// equipment of sub_914FC0 (flag, eighth argument, kind as pushed).
const sChinsBoxReward CQEV_CHINS_HERO_BOX::s_Reward =
{
    40.0f,
    400000,
    50,
    "ITEM_ETC_ALL_SPOTION_01",
    "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_WEAPON_B",
    { { 0, 7, 0 }, { 1, 4, 0 }, { 0, 0, 3 }, { 1, 0, 3 } },
};

// Reward 1: sub_9146E0 (the CHALLENGE box's one guard).
int CQEV_CHINS_HERO_BOX::SpawnRewardGuards(IGObj* pPlayer)
{
    return CQEV_CHINS_CHALLENGE_BOX::SpawnRewardGuards(pPlayer);
}

// CQEV_CHINS_HERO_BOX::vf25 (0x9151C0) and GiveEquipment (sub_914FC0): QEVChinsBox.inl.
template class CQEVChinsBoxT<CQEV_CHINS_HERO_BOX>;

// sub_9146E0 (__stdcall; from the asm). CQEVChinsBox::SpawnGuards (QEV_CHINS_TRIAL_BOX.cpp) with
// MOB_TQ_TREASURE_GUARD and one spawn: the guard's reference object; the player's position
// (slot 61); one spawn in the world instance {1, 1} (kind 1, no tactics, the player's region
// and position in a place with zero cell / mesh, angle 0, radius 30, no owner, flags 6), then
// the text _03: 1. No monster or a failed spawn: asserted, 0.
int CQEV_CHINS_CHALLENGE_BOX::SpawnRewardGuards(IGObj* pPlayer)
{
    DWORD dwRefObjID = g_pEventGameServer->GetRefObjIDByCodeName("MOB_TQ_TREASURE_GUARD");
    if (dwRefObjID)
    {
        GOBJ_ENTRY_POINT pos;
        pPlayer->GetPosInfo(&pos);
        WORD awWorld[2] = { 1, 1 };
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = pos.wRegionID;
        place.w0A = 0;      // not written by the binary (stack leftovers)
        place.pos = pos.vPos;
        BYTE byCount = 0;
        for (;;)
        {
            if (!g_pEventGameServer->SpawnMonster((const DWORD*)awWorld, 1, dwRefObjID, 0, place,
                                                  0, 30.0f, NULL, 6))
                break;
            if (++byCount >= 1)
            {
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QET_TQ_TREASUREBOX_03", 1, 0);
                return 1;
            }
        }
    }
    BSAssertFail();
    return 0;
}
