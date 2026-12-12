#include "SR_GameServer/Quest/QNO_EU_EASTEU_5.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QNO_EU_EASTEU_5.cpp: the quest object of this .obj and CQNO_EU_EASTEU_5's slots (chunk 126;
// slot 23 is in QNO_EU_EASTEU_12.cpp, slot 42 in QNO_TQ_BAEKRYOUNG_4.cpp).

namespace
{
const char* const s_pszEastItem = "ITEM_QNO_EU_EASTEU_5_01";
const char* const s_pszEastMob = "MOB_EU_DOWB";
const char* const s_pszEastCOS = "MOB_QT_01_DOWB_COS";

// The seconds of the catch (sBasicQuestData::m_byRemainTime).
const BYTE EASTEU5_CATCH_SECONDS = 20;

inline sBasicQuestData* EastQuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline void SendEastMessage(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// IGObj::ShowMenu (kind 4) with the answers and the NPC handler.
inline int ShowEastMenu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                        const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// A place with the members the original zeroes (+0A is not set there).
inline void ClearPlace(GOBJ_PLACE* pPlace)
{
    pPlace->dw00 = 0;
    pPlace->dw04 = 0;
    pPlace->wRegionID = 0;
    pPlace->w0A = 0;
    pPlace->x = 0.0f;
    pPlace->y = 0.0f;
    pPlace->z = 0.0f;
}
}  // namespace

// vf55 (0x8ABE60). The stores in the binary's order.
int CQNO_EU_EASTEU_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 12;
    m_pCondition->m_nMinLevel = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_byBlockOperation = 0;
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_5";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszEastItem;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_5_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_5_06";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_5_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_5_08";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_5_11";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszEastCOS, 15) != 0;
}

// vf32 (0x8AC110; event 14). The binary returns a char: 0 without quest data or time left,
// else SaveQuestNow's low byte.
INT_PTR CQNO_EU_EASTEU_5::OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sBasicQuestData* pData = EastQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pData->m_byMissionMask)
    {
        --pData->m_byMissionMask;
        pPlayer->SaveQuestNow(m_dwID);
    }
    if (!pData->m_byRemainTime)
        return 0;
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_12");
        if (!pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID))
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
        pData->m_w0A = 5;
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 0);
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_19");
    }
    else if (byLeft == 5)
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_20");
    }
    BYTE byTime = pData->m_byRemainTime;
    if (!(byTime % 10))
        pPlayer->UpdateQuestTimeLimit(m_dwID, byTime / 60, byTime % 60, 0);
    return (BYTE)pPlayer->SaveQuestNow(m_dwID);
}

// vf39 (0x8AC2B0; event 25). The text of the PC path is sent with the arguments (0, 1).
int CQNO_EU_EASTEU_5::OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sBasicQuestData* pData = EastQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pOther->IsPC())
    {
        int nResult = pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID);
        if (nResult != 1)
            return nResult;
        pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
        pData->m_w0A = 5;
        pData->m_byRemainTime = 0;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 0);
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        return pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_5_13", 0, 1);
    }
    int nResult = pOther->IsCOS();
    if (!nResult)
        return nResult;
    nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), s_pszEastCOS);
    if (nResult)
        return nResult;
    pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
    SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_14");
    pData->m_byRemainTime = 0;
    pData->m_w0A = 5;
    CheckComplete(pPlayer, 0, 0, NULL, 0);
    pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 0);
    pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf22 (0x8AC470; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]. A quest that is not ready or a kind other than 0 .. 2 returns the
// binary's leftover eax (0 here). Slot 83 gets the NPC handler DWORD as its NPC argument.
INT_PTR CQNO_EU_EASTEU_5::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = EastQuestData(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return ShowEastMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 2)
        {
            pMenu->m_dwPage = 3;
            return ShowEastMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
        {
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 8)
                return byStatus;
        }
        if (HasReward(pPlayer))
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            DWORD dwSlot;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
            {
                pMenu->m_dwPage = 0;
                return ShowEastMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_5_07", &m_apszAnswer[0], 1,
                                    dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (QuestScript::InquireItem(pPlayer, s_pszEastItem, 2, (DWORD)-1) > 0)
        {
            pMenu->m_dwPage = 0;
            return ShowEastMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
        }
        WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
        if (pData->m_w0C == wDay)
        {
            pMenu->m_dwPage = 0;
            return ShowEastMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_5_15", &m_apszAnswer[0], 1,
                                dwHandler);
        }
        pMenu->m_dwPage = 20;
        const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_5_16";
        ShowEastMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_5_05", &pszAnswer, 1, dwHandler);
        pData->m_w0C = wDay;
        return pPlayer->SaveQuestNow(m_dwID);
    }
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
            return ShowEastMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1, dwHandler);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        ShowEastMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        sBasicQuestData* pNewData = EastQuestData(pPlayer, m_dwID);
        if (!pNewData)
            return 0;
        pNewData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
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
        sBasicQuestData* pPayData = EastQuestData(pPlayer, m_dwID);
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
        pMenu->m_dwPage = 10;
        return ShowEastMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_5_17", &m_apszAnswer[0], 1,
                            dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendEastMessage(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8ACAD0; the player, the item used). retn 8. The places of the range check and the
// trap have their members zeroed as in the original (the floats and +0 .. +8).
int CQNO_EU_EASTEU_5::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszEastItem, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = EastQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    std::string strMob(s_pszEastMob);
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRefMob = g_pGameReferenceData->FindObjByCodeName(strMob);
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1)
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_21");
        return 0;
    }
    IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pTarget)
    {
        SendEastMessage(pPlayer, "UIIT_SKILL_USE_FAIL_NONESELECTETARGET");
        return 0;
    }
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    ClearPlace(&placePlayer);
    ClearPlace(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    GetObjPlace(pTarget, &placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 300))
    {
        SendEastMessage(pPlayer, "UIIT_MSG_QUEST_ERR_TOO_FAR_FROM_CATCH_MONSTER");
        return 0;
    }
    if (!pPlayer->IsCatchMob((DWORD_PTR)s_pszEastMob))
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_23");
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
        ClearPlace(&place);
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
        pData->m_byRemainTime = EASTEU5_CATCH_SECONDS;
        pData->m_w0A = 10;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, EASTEU5_CATCH_SECONDS, 0);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else
    {
        SendEastMessage(pPlayer, "SN_TALK_QNO_EU_EASTEU_5_22");
        byResult = 2;
    }
    // The binary passes the BYTE in a DWORD slot whose upper bytes are stack values.
    pPlayer->SendQuestCatchMobResult(m_dwID, byResult);
    return 1;
}

// sub_8ABDF0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_5, g_QNO_EU_EASTEU_5, "QNO_EU_EASTEU_5")
