#include "SR_GameServer/Quest/QNO_TQ_FINDTHIEF_2.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, CatchTimerTick

// QNO_TQ_FINDTHIEF_2.cpp: the quest object of QNO_TQ_FINDTHIEF_2 and its slots (C127; slots 23
// and 42 are in QNO_TQ_BAEKRYOUNG_4.cpp by address).

// sub_8D0C40 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class. The binary registers no destructor for the object.
CQNO_TQ_FINDTHIEF_2 g_QNO_TQ_FINDTHIEF_2("QNO_TQ_FINDTHIEF_2");

namespace
{
const char* const s_pszThief2Item = "ITEM_QNO_TQ_FINDTHIEF_2_01";
const char* const s_pszThief2Mob = "MOB_QT_TQ_THIEF_01";
const char* const s_pszThief2COS = "MOB_QT_TQ_THIEF_01_COS";

// The seconds of the catch (sBasicQuestData::m_byRemainTime).
const BYTE THIEF2_CATCH_SECONDS = 20;

inline void SendThief2Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// A place with the members the original zeroes.
inline void ClearThief2Place(GOBJ_PLACE* pPlace)
{
    pPlace->dw00 = 0;
    pPlace->dw04 = 0;
    pPlace->wRegionID = 0;
    pPlace->w0A = 0;        // not set in the binary (stack value)
    pPlace->x = 0.0f;
    pPlace->y = 0.0f;
    pPlace->z = 0.0f;
}
}  // namespace

// vf55 (0x8D0CB0). The stores in the binary's order. The talk menu title is the witch's
// ("SN_NPC_EU_WITCH_QS", as the binary).
int CQNO_TQ_FINDTHIEF_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_FINDTHIEF_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 85;
    m_pCondition->m_nMinLevel = 75;
    m_pCondition->m_byResetBlock = 0;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_DOCTOR";
    m_vecNPC2.push_back(std::string("NPC_CH_DOCTOR"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_CH_DOCTOR";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_FINDTHIEF_2_01";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszThief2Item;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_FINDTHIEF_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_FINDTHIEF_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_FINDTHIEF_2_03";
    m_pszTalkFail = "SN_TALK_QNO_TQ_FINDTHIEF_2_09";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_FINDTHIEF_2_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_FINDTHIEF_2_10";
    m_pszChatComplete = "SN_TALK_QNO_TQ_FINDTHIEF_2_11";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszThief2COS, 15) != 0;
}

// vf32 (0x8D0F60; event 14; the CQNO_EU_EASTEU_5 shape). The binary tests the seconds % 60
// against 10 a second time (always true here).
INT_PTR CQNO_TQ_FINDTHIEF_2::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return QuestScript::CatchTimerTick(this, pPlayer, "SN_TALK_QNO_TQ_FINDTHIEF_2_12",
                                       "SN_TALK_QNO_TQ_FINDTHIEF_2_16",
                                       "SN_TALK_QNO_TQ_FINDTHIEF_2_17", TRUE);
}

// vf39 (0x8D1120; event 25).
int CQNO_TQ_FINDTHIEF_2::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::CatchOnEvent25(this, pPlayer, pOther, s_pszThief2COS,
                                       "SN_TALK_QNO_TQ_FINDTHIEF_2_13",
                                       "SN_TALK_QNO_TQ_FINDTHIEF_2_14", TRUE);
}

// vf22 (0x8D12E0; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]; slot 83 gets that DWORD as its NPC argument. The reward window needs a
// free slot. A quest that is not ready or a kind other than 0 .. 2 returns the binary's leftover
// eax (0 here). The status 1 / 7 / 8 path and pages 10 / 20 use the quest data read at the
// start (NULL is dereferenced as in the binary).
INT_PTR CQNO_TQ_FINDTHIEF_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (HasReward(pPlayer))
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                DWORD dwSlots = 0;
                if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszThief2Item, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_FINDTHIEF_2_08",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_TQ_FINDTHIEF_2_06";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_FINDTHIEF_2_05",
                                         &pszAnswer, 1, dwHandler);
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
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        return pPlayer->SaveQuestNow(m_dwID);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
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
        if (!pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID))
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
            pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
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
    {
        DWORD dwSlot = 0;
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8);
        pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(m_dwID);
        pMenu->m_dwPage = 2;
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_FINDTHIEF_2_07", &m_apszAnswer[0], 1,
                              dwHandler);
        return UpdateSpots(pPlayer, pNPC);
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendThief2Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8D19A0; the player, the item used). retn 8. CQNO_EU_EASTEU_5's body with the BYTE +2
// countdown test first and the held-COS test after the catchable test.
int CQNO_TQ_FINDTHIEF_2::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszThief2Item, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    std::string strMob(s_pszThief2Mob);
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRefMob = g_pGameReferenceData->FindObjByCodeName(strMob);
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    if (pData->m_byMissionMask)
    {
        SendThief2Message(pPlayer, "SN_TALK_QNO_TQ_FINDTHIEF_2_19");
        return 0;
    }
    IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pTarget)
    {
        SendThief2Message(pPlayer, "UIIT_SKILL_USE_FAIL_NONESELECTETARGET");
        return 0;
    }
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    ClearThief2Place(&placePlayer);
    ClearThief2Place(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    GetObjPlace(pTarget, &placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 300))
    {
        SendThief2Message(pPlayer, "UIIT_MSG_QUEST_ERR_TOO_FAR_FROM_CATCH_MONSTER");
        return 0;
    }
    if (!pPlayer->IsCatchMob((DWORD_PTR)s_pszThief2Mob))
    {
        SendThief2Message(pPlayer, "SN_TALK_QNO_TQ_FINDTHIEF_2_20");
        return 0;
    }
    if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1)
    {
        SendThief2Message(pPlayer, "SN_TALK_QNO_TQ_FINDTHIEF_2_18");
        return 0;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1)
        return 0;
    int nRoll = rand() % 101;
    int nLevelDiff = (int)m_pCatchMonster->m_byLevel - (int)pPlayer->GetLevel();
    BOOL bHit = nLevelDiff < 0 ? nRoll < 50 - 3 * nLevelDiff : nRoll < 50;
    BYTE byResult;
    if (bHit)
    {
        GOBJ_PLACE place;
        ClearThief2Place(&place);
        DWORD dwAngle = 0;
        byResult = 1;
        IGObj* pTrapped = (IGObj*)pPlayer->GetCurSelectedObj();
        if (!pTrapped)
            return 0;
        if (pTrapped->REH_OnTrapped(0, (DWORD_PTR)&place, (DWORD_PTR)&dwAngle) != 1)
            return 0;
        sQuestCatchMonster* pCatch = m_pCatchMonster;
        GOBJ_POSITION pos;
        const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
        INT_PTR nCOS =
            g_pEventGameServer->SpawnMonster(pdwWorld, 2, pCatch->m_dwRefObjID, pCatch->m_dwAI,
                                                    place, 0, 0.0f, pPlayer, 0);
        if (!nCOS)
            return 0;
        if (!pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, m_pCatchMonster->m_byArg))
            return 0;
        pData->m_byRemainTime = THIEF2_CATCH_SECONDS;
        pData->m_w0A = 10;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, THIEF2_CATCH_SECONDS, 0);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else
    {
        SendThief2Message(pPlayer, "SN_TALK_QNO_TQ_FINDTHIEF_2_15");
        byResult = 2;
    }
    // The binary passes the BYTE in a DWORD slot whose upper bytes are rand()'s (0).
    pPlayer->SendQuestCatchMobResult(m_dwID, byResult);
    return 1;
}
