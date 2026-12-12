// QHwan2x.inl: the members of CQHwan23<TQuest> / CQHwan24<TQuest> (QHwan2x.h), included by
// QNO_CH_HWAN_2_3.cpp / QNO_EU_HWAN_2_3.cpp (CQHwan23) and QNO_EU_HWAN_2_1.cpp /
// QNO_EU_HWAN_2_5.cpp (CQHwan24), which instantiate them for their class (C136; the CQHwan23
// bodies are the C135 CQNO_CH_HWAN_2_3 code). The addresses are in QHwan2x.h.

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::InquireItem, ClearTimeBar

// The items of both quests of a pair (the CH items also in the EU quests).
static const char* const s_pszHwan23Item1 = "ITEM_QNO_CH_WHAN_2_3_01";
static const char* const s_pszHwan23Item2 = "ITEM_QNO_CH_WHAN_2_3_02";
static const char* const s_pszHwan24Item1 = "ITEM_QNO_CH_WHAN_2_4_01";
static const char* const s_pszHwan24Item2 = "ITEM_QNO_CH_WHAN_2_4_02";

// ---------------------------------------------------------------------------------------------
// CQHwan23<TQuest>

// vf55. The stores in the binary's order: the change mission (kind 10, _01 -> _02, one each)
// and the gather mission (kind 1, 100 _01 from the goats, 100 % each, not all taken). The fail
// text is QNO_TQ_BAEKRYEONG_4's (as the binary, also in the EU quest).
template <class TQuest>
int CQHwan23<TQuest>::SetupConfig()
{
    const sQHwan2xText& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = t.pszNPC;
    m_vecNPC2.push_back(std::string(t.pszNPC));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 0;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)t.pszContents;
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszHwan23Item1;
    pChange->m_dw19 = 1;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszHwan23Item2;
    pChange->m_dw21 = 1;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_afDropRatio[1] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)t.pszNPC;
    pGather->m_dw0D = (DWORD_PTR)t.pszContents;
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_GOAT_CLON";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_RM_GOAT";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszHwan23Item1;
    pGather->m_bTakeAll = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)t.pszTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[3];
    m_pszTalkFail = "SN_TALK_QNO_TQ_BAEKRYEONG_4_09";
    m_pszTalkCannot = t.apszTalk[4];
    m_pszTalkReward = t.apszTalk[5];
    m_pszChatDeliver = t.apszTalk[6];
    m_pszChatComplete = t.apszTalk[8];
    return LoadReward(m_dwID, 1) != 0;
}

// vf01 (from the pseudocode; player, item). Only the item _01, with quest data and without _02.
// No selected target: UIIT_SKILL_USE_FAIL_NONESELECTETARGET. The player's and the target's
// places (slot 86) must be within 300 and the status 7 or 1. The target (read again) must be
// one of MOB_CH_YEOHA_CLON / MOB_CH_YEOHA (each reference object looked up first: a missing one
// asserts, 0); another target gets _09: 0. Without _01 left: 1. Else one _02 given: saved, slot
// 69, 1; a failed AddItem_EXT is logged: 0.
template <class TQuest>
int CQHwan23<TQuest>::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszHwan23Item1, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID) ||
        QuestScript::InquireItem(pPlayer, s_pszHwan23Item2, 2, (DWORD)-1))
        return 0;
    IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pTarget)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_SKILL_USE_FAIL_NONESELECTETARGET", 1, 0);
        return 0;
    }
    // The places with the members the binary zeroes (the target's w0A and floats are stack
    // values there; 0 here).
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    GetObjPlace(pTarget, &placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 300) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1))
        return 0;
    IGObj* pMob = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pMob)
        return 0;
    const char* apszMob[2] = { "MOB_CH_YEOHA_CLON", "MOB_CH_YEOHA" };
    for (int i = 0; ; )
    {
        const char* pszMob = apszMob[i];
        const BYTE* pRefMob;
        {
            std::string strMob(pszMob);
            pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(strMob);
        }
        if (!pRefMob)
        {
            BSAssertFail();
            return 0;
        }
        if (!g_pEventGameServer->CompareText(pszMob, pMob->GetCodeName()))
            break;
        if (++i >= 2)
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[9], 1, 0);
            return 0;
        }
    }
    DWORD dwResult = 0;
    if (!QuestScript::InquireItem(pPlayer, s_pszHwan23Item1, 2, (DWORD)-1))
        return 1;
    pPlayer->AddItem_EXT(0, s_pszHwan23Item2, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
    {
        pPlayer->SaveQuestNow(m_dwID);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        return 1;
    }
    g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]", pPlayer->GetJID());
    return 0;
}

// vf27 (event 9: player, event, kind, the deleted item). With both objects and quest data, the
// item _01 sends _07 and runs CBasicQuest::OnEvent09. The binary returns void: the base's
// result, else 0 (the binary leaves the last call's eax).
template <class TQuest>
INT_PTR CQHwan23<TQuest>::OnEvent09(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem)
{
    if (!pPlayer || !pItem || !pPlayer->GetQuestData(m_dwID))
        return 0;
    if (g_pEventGameServer->CompareText(s_pszHwan23Item1, pItem->GetCodeName()))
        return 0;
    pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[7], 1, 0);
    return CBasicQuest::OnEvent09(pPlayer, nEvent, nKind, pItem);
}

// ---------------------------------------------------------------------------------------------
// CQHwan24<TQuest>

// vf55. The stores in the binary's order: the timer kind 2 (event 24), the change mission (kind
// 10, _01 -> _02, one each) and the gather mission (kind 1, 100 _01 from MOB_KK_ISHADE /
// _CLON, 100 % each; m_dw245 stored 1 again).
template <class TQuest>
int CQHwan24<TQuest>::SetupConfig()
{
    const sQHwan2xText& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 100;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = t.pszNPC;
    m_vecNPC2.push_back(std::string(t.pszNPC));
    m_dw484 = 2;
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)t.pszContents;
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszHwan24Item1;
    pChange->m_dw19 = 1;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszHwan24Item2;
    m_vecMission.push_back(pChange);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_afDropRatio[1] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)t.pszNPC;
    pGather->m_dw0D = (DWORD_PTR)t.pszContents;
    pGather->m_nMonsterCount = 2;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_KK_ISHADE";
    pGather->m_adwMonster[1] = (DWORD_PTR)"MOB_KK_ISHADE_CLON";
    pGather->m_nItemNeed = 100;
    pGather->m_dw245 = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszHwan24Item1;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)t.pszTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[3];
    m_pszTalkCannot = t.apszTalk[4];
    m_pszTalkReward = t.apszTalk[5];
    m_pszChatDeliver = t.apszTalk[6];
    m_pszChatComplete = t.apszTalk[8];
    return LoadReward(m_dwID, 1) != 0;
}

// vf01 (player, item). Only the item _01, with quest data, while the status is 7 or 8: within
// 300 of the spot (region 25954, 1672 / 180 / 232) without an _02 held: the ten-second time bar
// (slot 117 with 10), m_byRemainTime 10 (not saved): 1. Else "_09": 0.
template <class TQuest>
int CQHwan24<TQuest>::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszHwan24Item1, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8)
        return 0;
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeSpot;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeSpot);
    GetObjPlace(pPlayer, &placePlayer);
    placeSpot.x = 1672.0f;
    placeSpot.y = 180.0f;
    placeSpot.wRegionID = 25954;
    placeSpot.z = 232.0f;
    if (g_pEventGameServer->IsInRange(&placePlayer, &placeSpot, 300) &&
        !QuestScript::InquireItem(pPlayer, s_pszHwan24Item2, 2, (DWORD)-1))
    {
        pPlayer->SendQuestStartTimeBar(m_dwID, 10);
        pData->m_byRemainTime = 10;
        return 1;
    }
    pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[9], 1, 0);
    return 0;
}

// sub_8C8770 (slot 37, folded; QNO_CA_WAREHOUSE_1.cpp by address).
template <class TQuest>
int CQHwan24<TQuest>::OnEvent23(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ClearTimeBar(this, pPlayer);
}

// vf38 (event 24, the player first; the quest data is not tested). A running time bar
// (m_byRemainTime) counts down; when it reaches 0 the roll rand() % 101 up to 10 gives one _02
// (a WORD result 1: slot 69 with 2 and the item), "_08", the reward key and the pay step 1,
// saved, slot 69; a higher roll "_10". eax: al the remaining time (0 when none ran; the high
// bytes are the binary's), else the message's or slot 69's result.
template <class TQuest>
int CQHwan24<TQuest>::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    BYTE byLeft = pData->m_byRemainTime;
    if (!byLeft)
        return 0;
    pData->m_byRemainTime = --byLeft;
    if (byLeft)
        return byLeft;
    if (rand() % 101 > 10)
        return pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[10], 1, 0);
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, s_pszHwan24Item2, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
        CheckComplete(pPlayer, 2, 0, NULL, (INT_PTR)s_pszHwan24Item2);
    pPlayer->SendQuestEventMessage((DWORD_PTR)Text().apszTalk[8], 1, 0);
    pData->m_byRewardKey = 1;
    pData->m_byPayStep = 1;
    pPlayer->SaveQuestNow(m_dwID);
    return CheckComplete(pPlayer, 0, 0, NULL, 0);
}
