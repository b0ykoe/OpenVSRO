#include "SR_GameServer/Quest/QNO_EU_GENERAL_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddHandler / AddBeforeHandler
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_EU_EASTEU_5.h"   // CQNO_EU_EASTEU_5::SaveGameDayEvent05
#include "SR_GameServer/Quest/QNO_EU_IVY_1.h"      // QNO_EU_GENERAL_2::OnTimer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TimedItemTick, HandInTimedItem

// QNO_EU_GENERAL_1.cpp: the quest objects of this .obj.

// sub_8B88F0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_GENERAL_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_GENERAL_2, g_QNO_EU_GENERAL_2, "QNO_EU_GENERAL_2")

// sub_8B7920 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_GENERAL_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_GENERAL_1, g_QNO_EU_GENERAL_1, "QNO_EU_GENERAL_1")

// 0xC8270C: the quest game server of the handlers (set by the setup).
Quest::CGameServer* QNO_EU_GENERAL_1::g_pQuestServer = NULL;
// 0xC82710: the quest ID (looked up by the handlers; C137).
DWORD QNO_EU_GENERAL_1::g_dwQuestID = 0;

// ---------------------------------------------------------------------------------------------
// CQNO_EU_GENERAL_1's slots (C132).

namespace
{
const char* const s_pszGeneral1Fetch = "ITEM_QNO_EU_GENERAL_1_01";
const char* const s_pszGeneral1Item = "ITEM_QNO_EU_GENERAL_1_02";
}  // namespace

// vf55 (0x8B7990). The stores in the binary's order (CQNO_EU_EASTEU_14_1's setup without the
// previous quest).
int CQNO_EU_GENERAL_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_byBlockOperation = 0;
    m_pCondition->m_dwPartyLevel = 23;
    m_pCondition->m_nMinLevel = 13;
    m_pCondition->m_dwFlags |= 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    QNO_EU_GENERAL_1::g_pQuestServer = g_pEventGameServer;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_GENERAL_1::OnSetupQuest,
                                             &m_HandlerLinks);
    g_pGlobalEventHandlers->AddBeforeHandler(18, new QNO_EU_GENERAL_1::OnAbortQuest,
                                             &m_HandlerLinks);
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_GENERAL";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_GENERAL_1";
    pMission->m_adw19[0] = 1;
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszGeneral1Fetch;
    pMission->m_dw6D = 20;
    pMission->m_by79 = 1;
    pMission->m_dw7A = (DWORD_PTR)s_pszGeneral1Item;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_GENERAL_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_GENERAL_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_GENERAL_1_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_GENERAL_1_09";
    m_pszTalkCannot = "SN_TALK_QNO_EU_GENERAL_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_GENERAL_1_10";
    m_pszChatComplete = "SN_TALK_QNO_EU_GENERAL_1_11";
    return LoadReward(m_dwID, 0) != 0;
}

// vf32 (0x8B7C40; event 14, group Q079).
INT_PTR CQNO_EU_GENERAL_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                     IGObj* /*pOther*/)
{
    return QuestScript::TimedItemTick(this, pPlayer, s_pszGeneral1Item, "SN_TALK_QNO_EU_GENERAL_1_14",
                                      "SN_TALK_QNO_EU_GENERAL_1_15", "SN_TALK_QNO_EU_GENERAL_1_16");
}

// vf39 (0x8B7D50; event 25).
int CQNO_EU_GENERAL_1::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::HandInTimedItem(this, pPlayer, pOther, s_pszGeneral1Item,
                                        "SN_TALK_QNO_EU_GENERAL_1_13");
}

// vf22 (0x8B7E30; pNPC, event, the answer kind, player): CQNO_EU_EASTEU_14_1::OnEvent01 with
// the general's texts; the give-again page is 10 at once (the page 20 text "_13" is not
// reached from the talk), the page 3 pay removes _01 and _02. The pay path's order (the
// item test after the save) is the binary's; the status 1 / 7 / 8 path uses the quest data
// read at the start (NULL is dereferenced as in the binary).
INT_PTR CQNO_EU_GENERAL_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            int nCount = QuestScript::InquireItem(pPlayer, s_pszGeneral1Item, 2, (DWORD)-1);
            if (HasReward(pPlayer) && nCount > 0)
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (!QuestScript::InquireItem(pPlayer, s_pszGeneral1Item, 2, (DWORD)-1))
                {
                    pMenu->m_dwPage = 0;
                    return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0],
                                                 1, dwHandler);
                }
                if (!CanPayQuest(pPlayer))
                {
                    pMenu->m_dwPage = 0;
                    // BUG(GS-3752): the "cannot pay" text of QNO_EU_IVY_1, not this quest's.
                    return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_1_05",
                                                 &m_apszAnswer[0], 1, dwHandler);
                }
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                        dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            if (QuestScript::InquireItem(pPlayer, s_pszGeneral1Fetch, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (pData->m_w0C == wDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_GENERAL_1_08",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_EU_GENERAL_1_06";
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_GENERAL_1_05", &pszAnswer, 1,
                                  dwHandler);
            pData->m_w0C = wDay;
            return pPlayer->SaveQuestNow(m_dwID);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage != 1)
        {
            if (pMenu->m_dwPage != 2)
                return 0;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        sBasicQuestData* pNewData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pNewData)
            return 0;
        pNewData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        return pPlayer->SaveQuestNow(m_dwID);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 2:
        // The binary goes to the status 4 page 2 code: one TerminateMenu, then slot 70.
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 3:
    {
        sBasicQuestData* pPayData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        if (!QuestScript::InquireItem(pPlayer, s_pszGeneral1Item, 2, (DWORD)-1))
        {
            // The menu stays.
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            return 0;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
        {
            QuestScript_RemoveItems((DWORD_PTR)s_pszGeneral1Fetch, pPlayer);
            QuestScript_RemoveItems((DWORD_PTR)s_pszGeneral1Item, pPlayer);
            bPaid = TRUE;
        }
        else
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        break;
    }
    case 10:
        if (GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8) == 2)
        {
            pMenu->m_dwPage = 0;
        }
        else
        {
            pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    case 20:
        pMenu->m_dwPage = 10;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_GENERAL_1_13",
                                     &m_apszAnswer[0], 1, dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf41 (0x8B8520; event 29: pOther the killed monster): no running test, no hit text.
INT_PTR CQNO_EU_GENERAL_1::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int nKind, IGObj* pOther)
{
    return QuestScript::TryTimedItemDrop(this, pPlayer, nKind, pOther, "MOB_AM_ROGUE",
                                         s_pszGeneral1Item, 20, "SN_TALK_QNO_EU_GENERAL_1_12", NULL,
                                         "SN_TALK_QNO_EU_GENERAL_1_19", NULL);
}

// sub_8AEC40 (slot 23, folded; QNO_EU_EASTEU_12.cpp).
INT_PTR CQNO_EU_GENERAL_1::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8BA940 (slot 42, folded; QNO_EU_IVY_1.cpp).
INT_PTR CQNO_EU_GENERAL_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                     IGObj* /*pOther*/)
{
    return QuestScript::ResendCatchTime(this, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// CQNO_EU_GENERAL_2's slots (C136 porter, chunk 135).

namespace
{
const char* const s_pszGeneral2Item1 = "ITEM_QNO_EU_GENERAL_2_01";
const char* const s_pszGeneral2Item3 = "ITEM_QNO_EU_GENERAL_2_03";
const char* const s_pszGeneral2Mob = "MOB_QT_01_ROGUE";
const char* const s_pszGeneral2Clone = "MOB_QT_01_ROGUE_CLON";

// A spawned monster of CheckRaise gets its OnTimer (kind 1, event 20, once after 300000 ms).
void General2AddTimer(IGObj* pMob)
{
    QNO_EU_GENERAL_2::OnTimer* pTimer = new QNO_EU_GENERAL_2::OnTimer;
    pTimer->SetTimer(300000, 0);
    pMob->GetEventHandlers()->AddHandler(1, 20, pTimer, NULL);
}
}  // namespace

// vf55 (0x8B8960). The stores in the binary's order; the two gather missions (kind 1) are built
// by a loop over m_dw484 (2; an index past 1 would push a mission with only the head set).
int CQNO_EU_GENERAL_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_GENERAL_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 23;
    m_pCondition->m_nMinLevel = 13;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 2;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission1* pGather = new sQuestMission1;
        pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pGather->m_dw04 = m_dwID;
        pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
        pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_GENERAL";
        pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_GENERAL_2";
        if (i == 0 || i == 1)
        {
            float fRatio;
            if (i == 0)
            {
                fRatio = 100.0f;
                pGather->m_by08 = 0;
                pGather->m_adwMonster[0] = (DWORD_PTR)s_pszGeneral2Mob;
                pGather->m_dwItemCodeName = (DWORD_PTR)s_pszGeneral2Item3;
            }
            else
            {
                fRatio = 25.0f;
                pGather->m_by08 = 1;
                pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_AM_ROGUE";
                pGather->m_dwItemCodeName = (DWORD_PTR)s_pszGeneral2Item1;
                pGather->m_dw10D = 1;
                pGather->m_ab111[0] = 1;
                pGather->m_bTakeAll = 0;
            }
            pGather->m_afDropRatio[0] = fRatio;
            pGather->m_nItemNeed = 1;
            pGather->m_nMonsterCount = 1;
        }
        m_vecMission.push_back(pGather);
    }
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_GENERAL_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_GENERAL_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_GENERAL_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_GENERAL_2_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_GENERAL_2_05";
    m_pszTalkReward = "SN_TALK_QNO_EU_GENERAL_2_06";
    m_pszTalkParty = "SN_TALK_QNO_EU_GENERAL_2_10";
    return LoadReward(m_dwID, 1) != 0;
}

// vf01 (0x8B8C40; player, item; from the asm, x87). The item _01 used by a player with the
// running quest (7 / 1); with the party condition (m_by2E; else "_08") and within 700 of the
// spot (region 25690, 773 / 124 / 110; else "_09"): MOB_QT_01_ROGUE is spawned in the player's
// world at the player's place, then four MOB_QT_01_ROGUE_CLON (the reference row looked up
// once), each with a random angle (rand() / 32767 * 2 pi, as a WORD) and distance (20 .. 100)
// and, when the spawn succeeded, an OnTimer. A missing reference row asserts: 0. Else 1 (also
// when spawns fail). The messages go with 1, 0.
int CQNO_EU_GENERAL_2::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszGeneral2Item1, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID) ||
        (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1))
        return 0;
    if (m_by2E == 1 && !CheckParty(pPlayer))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_GENERAL_2_08", 1, 0);
        return 0;
    }
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeSpot;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeSpot);
    GetObjPlace(pPlayer, &placePlayer);
    placeSpot.x = 773.0f;
    placeSpot.y = 124.0f;
    placeSpot.z = 110.0f;
    placeSpot.wRegionID = 25690;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeSpot, 700))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_GENERAL_2_09", 1, 0);
        return 0;
    }
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszGeneral2Mob));
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszGeneral2Mob), 0);
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    float fRadius = (float)(fUnit * 80.0 + 20.0);
    GOBJ_POSITION pos;
    IGObj* pMob = (IGObj*)g_pEventGameServer->SpawnMonster(
        (const DWORD*)pPlayer->GetWorldID(&pos), 1, (DWORD)((const RefObjCommon*)pRefMob)->ID, dwAI,
        placePlayer, (WORD)(int)fAngle, fRadius, NULL, 0);
    if (pMob)
        General2AddTimer(pMob);
    const BYTE* pRefClone = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszGeneral2Clone));
    if (!pRefClone)
    {
        BSAssertFail();
        return 0;
    }
    DWORD dwCloneAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszGeneral2Clone), 0);
    for (int nLeft = 4; nLeft; --nLeft)
    {
        fUnit = (float)((double)rand() / 32767.0);
        fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
        fUnit = (float)((double)rand() / 32767.0);
        fRadius = (float)(fUnit * 80.0 + 20.0);
        GOBJ_POSITION posClone;
        IGObj* pClone = (IGObj*)g_pEventGameServer->SpawnMonster(
            (const DWORD*)pPlayer->GetWorldID(&posClone), 1,
                (DWORD)((const RefObjCommon*)pRefClone)->ID,
            dwCloneAI, placePlayer, (WORD)(int)fAngle, fRadius, NULL, 0);
        if (pClone)
            General2AddTimer(pClone);
    }
    return 1;
}

// sub_8B73B0 (slot 24, folded with CQNO_EU_FERRY2_1).
INT_PTR CQNO_EU_GENERAL_2::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    return QuestScript::PartyGatherMissions(this, pPlayer, nEvent, nKind, pMob);
}

// vf27 (0x8B91C0; event 9: the deleted item in the fourth argument; no NULL tests): _01 sends
// "_07", _03 "_11"; then CBasicQuest::OnEvent09 (its result).
INT_PTR CQNO_EU_GENERAL_2::OnEvent09(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem)
{
    if (!g_pEventGameServer->CompareText(s_pszGeneral2Item1, pItem->GetCodeName()))
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_GENERAL_2_07", 1, 0);
    else if (!g_pEventGameServer->CompareText(s_pszGeneral2Item3, pItem->GetCodeName()))
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_GENERAL_2_11", 1, 0);
    return CBasicQuest::OnEvent09(pPlayer, nEvent, nKind, pItem);
}

// ---------------------------------------------------------------------------------------------
// The handlers of the quest scripts of QNO_EU_GENERAL_1 (C137; QuestTemplates.h).

// QNO_EU_GENERAL_1::OnPreUseItem slot 1 (0x8B7570; from the asm).
QUEST_ON_PRE_USE_ITEM(QNO_EU_GENERAL_1, "ITEM_QNO_EU_GENERAL_1_01", "SN_TALK_QNO_EU_GENERAL_1_12", "ITEM_QNO_EU_GENERAL_1_02", "SN_TALK_QNO_EU_GENERAL_1_17")

// QNO_EU_GENERAL_1::OnSetupQuest slot 1 (0x8B7690).
QUEST_ON_SETUP_PRE_USE_ITEM(QNO_EU_GENERAL_1, "QNO_EU_GENERAL_1")

// QNO_EU_GENERAL_1::OnAbortQuest slot 1 (0x8B7870).
QUEST_ON_ABORT_PRE_USE_ITEM(QNO_EU_GENERAL_1, "QNO_EU_GENERAL_1", "ITEM_QNO_EU_GENERAL_1_01", "ITEM_QNO_EU_GENERAL_1_02")
