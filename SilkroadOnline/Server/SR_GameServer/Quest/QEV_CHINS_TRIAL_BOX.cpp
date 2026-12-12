#include "SR_GameServer/Quest/QEV_CHINS_TRIAL_BOX.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include "SR_GameServer/GameServerExtern.h"        // GOBJ_ENTRY_POINT
#include "SR_GameServer/Quest/QEVChinsBox.inl"

// QEV_CHINS_TRIAL_BOX.cpp: the quest objects of this .obj (0x913C00 .. 0x914420), the constants
// of the box's template slots and the CQEVChinsBox helpers of this range.

// vf21 (0x913CC0): the ratios as the binary's floats.
const sChinsBoxConfig CQEV_CHINS_TRIAL_BOX::s_Config =
{
    10142,
    "SN_QET_TQ_TREASUREBOX2",
    "NPC_TQ_TREASUREBOX2",
    "ITEM_ETC_TREASUREBOX_KEY_TRIAL",
    0.25f,
    "SN_NPC_TQ_TREASUREBOX2_QS",
    { 8.8849f, 30.0f, 30.0f, 20.0f, 10.0f, 0.85f, 0.17f, 0.0944f, 0.0007f },
};

// vf25 (0x9141E0): the switch cases 0 .. 8; the equipment of sub_913EF0 (flag, eighth
// argument, kind as pushed).
const sChinsBoxReward CQEV_CHINS_TRIAL_BOX::s_Reward =
{
    20.0f,
    76000,
    10,
    "ITEM_ETC_HP_SPOTION_01",
    "ITEM_ETC_ARCHEMY_REINFORCE_RECIPE_ACCESSARY_B",
    { { 0, 5, 0 }, { 1, 2, 0 }, { 0, 3, 1 }, { 1, 3, 1 } },
};

template class CQEVChinsBoxT<CQEV_CHINS_TRIAL_BOX>;

// sub_913DE0 (__stdcall; from the asm). The guard's reference object; the player's position
// (slot 61); then up to two spawns in the world instance {1, 1} (kind 1, no tactics, the
// player's region and position in a place with zero cell / mesh, angle 0, radius 30, no owner,
// flags 6). After the second the text _03 goes to the player: 1. No monster or a failed spawn:
// asserted, 0.
int CQEVChinsBox::SpawnGuards(IGObj* pPlayer)
{
    DWORD dwRefObjID = g_pEventGameServer->GetRefObjIDByCodeName("MOB_TQ_TREASURE_GUARD_CLON");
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
            if (++byCount >= 2)
            {
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QET_TQ_TREASUREBOX_03", 1, 0);
                return 1;
            }
        }
    }
    BSAssertFail();
    return 0;
}

// sub_9140F0 (player in esi, the percent pushed; from the asm). A PC loses the percent of its
// maximum HP: the new HP is cur - max * percent / 100 (both read again when it is at least
// 1.0, else 1.0), ConsumeHpMp(cur - (int)new, 0, 1), then the text _02. 1; IsPC's 0 else.
int CQEVChinsBox::HurtPlayer(IGObj* pPlayer, float fPercent)
{
    int nIsPC = pPlayer->IsPC();
    if (!nIsPC)
        return nIsPC;
    double dCur = (double)pPlayer->GetCurHP();
    double dFactor = fPercent / 100.0;
    double dMax = (double)pPlayer->GetMaxHP();
    double dHP = 1.0;
    if (!(1.0 > dCur - dMax * dFactor))
    {
        dCur = (double)pPlayer->GetCurHP();
        dMax = (double)pPlayer->GetMaxHP();
        dHP = dCur - dMax * dFactor;
    }
    int nCur = pPlayer->GetCurHP();
    pPlayer->ConsumeHpMp((DWORD)(nCur - (int)dHP), 0, 1);
    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QET_TQ_TREASUREBOX_02", 1, 0);
    return 1;
}

// sub_913C50 (the dynamic initializer; template Q010): CNormalEvent::ctor with "QEV_CHINS_TRIAL_BOX", then
// the vftable of the class.
QUEST_SCRIPT_OBJECT(CQEV_CHINS_TRIAL_BOX, g_QEV_CHINS_TRIAL_BOX, "QEV_CHINS_TRIAL_BOX")
