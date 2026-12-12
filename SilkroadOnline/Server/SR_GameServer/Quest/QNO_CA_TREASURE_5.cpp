#include "SR_GameServer/Quest/QNO_CA_TREASURE_5.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddHandler
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_EU_IVY_3.h"      // QNO_CA_TREASURE_5::OnTimer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, QuestScript::ClearPlace

// QNO_CA_TREASURE_5.cpp: the quest objects of this .obj (C136 porter, chunk 135:
// CQNO_CA_TREASURE_5's slots).

// sub_8C6ED0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_TREASURE_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_TREASURE_5, g_QNO_CA_TREASURE_5, "QNO_CA_TREASURE_5")

namespace
{
const char* const s_pszTreasure5Map = "ITEM_QNO_CA_TREASURE_5_01";
const char* const s_pszTreasure5Mob = "MOB_QT_01_ONG";
}  // namespace

// vf55 (0x8C6F40). The stores in the binary's order: the gather mission (kind 1) of the ghost's
// item _02 (100 %), then a kind 4 mission (m_by08 1) of the five _01.
int CQNO_CA_TREASURE_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_TREASURE_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 34;
    m_pCondition->m_nMinLevel = 23;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_SMITH";
    m_vecNPC2.push_back(std::string("NPC_CA_SMITH"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 100.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_SMITH";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_TREASURE_5";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)s_pszTreasure5Mob;
    pGather->m_nItemNeed = 1;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CA_TREASURE_5_02";
    m_vecMission.push_back(pGather);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 1;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_TREASURE_5";
    pBring->m_adw19[0] = 1;
    pBring->m_dw15 = (DWORD_PTR)"NPC_CA_SMITH";
    pBring->m_adw45[0] = (DWORD_PTR)s_pszTreasure5Map;
    pBring->m_adw19[1] = 5;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_SMITH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_TREASURE_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_TREASURE_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_TREASURE_5_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_TREASURE_5_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_TREASURE_5_05";
    m_pszTalkReward = "SN_TALK_QNO_CA_TREASURE_5_16";
    m_pszChatComplete = "SN_TALK_QNO_CA_TREASURE_5_14";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8C7260; pNPC, event, the answer kind, player; from the asm: IDA lost the arguments and
// mistracked one esp delta: the free slot and the AddItem result share one DWORD). Handler 0
// for every page. Kind 0: status 4 the progress page 1 (accept / deny); running (1 / 7 / 8):
// missions done: the story page 30 ("_09" / "_10"), else with an _01 held the cannot text (page
// 0), without one the give-again page 20 ("_05" / "_06"); status 2 the reward window (page 3).
// Kind 1: the spots. Kind 2, status 4: page 1 (page 2 then) answer 5: with a free slot five _01
// are given (a failed AddItem asserts), the quest is prepared and started with the accept text
// (no free slot: the fail text; another answer: the no-reward text); page 2 closes. Kind 2
// otherwise, by page: 0 / 2 close and update the spots (then again: twice); 3 pays (step 1,
// slot 65 with 1): every _01 removed, the menu closed (again with the end chat when m_dw48C);
// 10 gives the mission items (kind 8; 2: page 0, else as page 2); 20 gives five _01 again
// ("_07", page 10; no free slot: "_08", page 2; a failed AddItem asserts and ends the slot); 30
// / 40 the story pages "_11" / "_13" (pages 40 / 50); 50 the pay step 1 (saved) and the reward
// window (page 3) or the fail text (page 0). Every kind 2 page then updates the spots. The
// quest data read at the start is not tested (NULL is dereferenced as in the binary). The
// binary returns void: eax is the last call's result here (0 where it ends on a test).
INT_PTR CQNO_CA_TREASURE_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax not set
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                                     (DWORD_PTR)&m_apszAnswer[1], 2, dwHandler, 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (HasReward(pPlayer))
            {
                pMenu->m_dwPage = 30;
                const char* pszAnswer = "SN_TALK_QNO_CA_TREASURE_5_10";
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_09",
                                         (DWORD_PTR)&pszAnswer, 1, dwHandler, 0, 0);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszTreasure5Map, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_CA_TREASURE_5_06";
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_05",
                                     (DWORD_PTR)&pszAnswer, 1, dwHandler, 0, 0);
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
    DWORD dwResult = 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 2)
        {
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        if (pMenu->m_dwPage != 1)
            return 0;
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkNoReward,
                                     (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                     (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        pPlayer->AddItem_EXT(0, s_pszTreasure5Map, 5, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return 0;
        }
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                                 (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
    }
    switch (pMenu->m_dwPage)
    {
    case 0:
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
    {
        sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!PayQuest(pPlayer, pNPC, 1))
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        QuestScript_RemoveItems((DWORD_PTR)s_pszTreasure5Map, pPlayer);
        pPlayer->TerminateMenu();
        if (m_dw48C)
        {
            pPlayer->TerminateMenu();
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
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
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    case 20:
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        {
            pMenu->m_dwPage = 2;
            pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_08",
                              (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            break;
        }
        pPlayer->AddItem_EXT(0, s_pszTreasure5Map, 5, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return 0;
        }
        pMenu->m_dwPage = 10;
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_07",
                          (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        break;
    case 30:
    {
        pMenu->m_dwPage = 40;
        const char* pszAnswer = "SN_TALK_QNO_CA_TREASURE_5_12";
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_11",
                          (DWORD_PTR)&pszAnswer, 1, dwHandler, 0, 0);
        break;
    }
    case 40:
    {
        pMenu->m_dwPage = 50;
        const char* pszAnswer = "SN_TALK_QNO_CA_TREASURE_5_15";
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_13",
                          (DWORD_PTR)&pszAnswer, 1, dwHandler, 0, 0);
        break;
    }
    case 50:
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!CanPayQuest(pPlayer))
        {
            pMenu->m_dwPage = 0;
            pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                              (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        }
        else
        {
            pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
            pMenu->m_dwPage = 3;
        }
        break;
    default:
        break;
    }
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8C7910; player, item; from the asm, x87). The item _01 used by a player with quest
// data (else 0) while the quest runs (7 / 1; else "cannot use"): the player's place (slot 86),
// a random angle (rand() / 32767 * 2 pi, as a WORD) and distance (20 .. 100), then within 400
// of the treasure spot (region 26219, 1525 / 152 / 1495; else "_17") MOB_QT_01_ONG is spawned
// at the spot in the quest's world m_570 ({1, 1}) and gets an OnTimer (kind 1, event 20, once
// after 300000 ms). A missing reference row: 0 (no assert); else 1. The messages go with 1, 0.
int CQNO_CA_TREASURE_5::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszTreasure5Map, pItem->GetCodeName()) ||
        !pPlayer->GetQuestData(m_dwID))
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"UIIT_MSG_QUEST_ERR_CANNOT_USE_ITEM", 1, 0);
        return 0;
    }
    GOBJ_PLACE placePlayer;
    QuestScript::ClearPlace(&placePlayer);
    GetObjPlace(pPlayer, &placePlayer);
    float fUnit = (float)((double)rand() / 32767.0);
    float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
    fUnit = (float)((double)rand() / 32767.0);
    GOBJ_PLACE placeSpot;
    QuestScript::ClearPlace(&placeSpot);
    placeSpot.wRegionID = 26219;
    float fRadius = (float)(fUnit * 80.0 + 20.0);
    placeSpot.x = 1525.0f;
    placeSpot.y = 152.0f;
    placeSpot.z = 1495.0f;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeSpot, 400))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_TREASURE_5_17", 1, 0);
        return 0;
    }
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszTreasure5Mob));
    if (!pRefMob)
        return 0;
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszTreasure5Mob), 0);
    IGObj* pMob = (IGObj*)g_pEventGameServer->SpawnMonster(
        (const DWORD*)&m_570, 1, (DWORD)((const RefObjCommon*)pRefMob)->ID, dwAI, placeSpot,
        (WORD)(int)fAngle, fRadius, NULL, 0);
    if (!pMob)                                  // a failed spawn gets no timer
        return 1;
    QNO_CA_TREASURE_5::OnTimer* pTimer = new QNO_CA_TREASURE_5::OnTimer;
    pTimer->SetTimer(300000, 0);
    pMob->GetEventHandlers()->AddHandler(1, 20, pTimer, NULL);
    return 1;
}
