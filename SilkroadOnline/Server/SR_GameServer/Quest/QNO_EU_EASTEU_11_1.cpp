#include "SR_GameServer/Quest/QNO_EU_EASTEU_11_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, CatchTimerTick

// QNO_EU_EASTEU_11_1.cpp: the quest objects of this .obj (C127: CQNO_EU_EASTEU_11_1's slots;
// slot 23 is in QNO_EU_EASTEU_12.cpp by address).

// sub_8AD9D0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_11_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_11_1, g_QNO_EU_EASTEU_11_1, "QNO_EU_EASTEU_11_1")

namespace
{
const char* const s_pszEast11Item = "ITEM_QNO_EU_EASTEU_11_02";
const char* const s_pszEast11Mob = "MOB_EU_LADON";
const char* const s_pszEast11COS = "MOB_QT_01_LADON_COS";

// The seconds of the catch (sBasicQuestData::m_byRemainTime).
const BYTE EASTEU11_CATCH_SECONDS = 20;

inline void SendEast11Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// A place with the members the original zeroes.
inline void ClearEast11Place(GOBJ_PLACE* pPlace)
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

// vf55 (0x8ADA40). The stores in the binary's order.
int CQNO_EU_EASTEU_11_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_11"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 16;
    m_pCondition->m_nMinLevel = 5;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_11_1";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszEast11Item;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_11_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_11_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_11_1_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_11_1_06";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_11_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_11_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_11_1_08";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszEast11COS, 15) != 0;
}

// vf32 (0x8ADCF0; event 14, group Q075).
INT_PTR CQNO_EU_EASTEU_11_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return QuestScript::CatchTimerTick(this, pPlayer, "SN_TALK_QNO_EU_EASTEU_11_1_09",
                                       "SN_TALK_QNO_EU_EASTEU_11_1_16",
                                       "SN_TALK_QNO_EU_EASTEU_11_1_17");
}

// vf39 (0x8ADE80; event 25, group Q038).
int CQNO_EU_EASTEU_11_1::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::CatchOnEvent25(this, pPlayer, pOther, s_pszEast11COS,
                                       "SN_TALK_QNO_EU_EASTEU_11_1_10",
                                       "SN_TALK_QNO_EU_EASTEU_11_1_11");
}

// vf22 (0x8AE040; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]; slot 83 gets that DWORD as its NPC argument (as CQNO_EU_EASTEU_5). A
// quest that is not ready or a kind other than 0 .. 2 returns the binary's leftover eax (0
// here). Page 20 and the status 1 / 7 / 8 path use the quest data read at the start (NULL is
// dereferenced as in the binary).
INT_PTR CQNO_EU_EASTEU_11_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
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
                if (CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_11_1_06",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszEast11Item, 2, (DWORD)-1) != 0)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_11_1_14",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_11_1_12";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_11_1_05",
                                         &pszAnswer, 1, dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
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
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_11_1_06",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8);
        pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendEast11Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8AE6C0; the player, the item used). retn 8. CQNO_EU_EASTEU_5's body with the volatile
// quest data required after the quest data.
int CQNO_EU_EASTEU_11_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszEast11Item, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || !pPlayer->GetVolatileQuestData(m_dwID))
        return 0;
    std::string strMob(s_pszEast11Mob);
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
        SendEast11Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_11_1_18");
        return 0;
    }
    IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
    if (!pTarget)
    {
        SendEast11Message(pPlayer, "UIIT_SKILL_USE_FAIL_NONESELECTETARGET");
        return 0;
    }
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeTarget;
    ClearEast11Place(&placePlayer);
    ClearEast11Place(&placeTarget);
    GetObjPlace(pPlayer, &placePlayer);
    GetObjPlace(pTarget, &placeTarget);
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 300))
    {
        SendEast11Message(pPlayer, "UIIT_MSG_QUEST_ERR_TOO_FAR_FROM_CATCH_MONSTER");
        return 0;
    }
    if (!pPlayer->IsCatchMob((DWORD_PTR)s_pszEast11Mob))
    {
        SendEast11Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_11_1_20");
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
        ClearEast11Place(&place);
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
        pData->m_byRemainTime = EASTEU11_CATCH_SECONDS;
        pData->m_w0A = 10;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, EASTEU11_CATCH_SECONDS, 0);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else
    {
        SendEast11Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_11_1_19");
        byResult = 2;
    }
    // The binary passes the BYTE in a DWORD slot whose upper bytes are stack values.
    pPlayer->SendQuestCatchMobResult(m_dwID, byResult);
    return 1;
}

// vf42 (0x8AEAB0; event 30): sub_8E1450's body (CQNO_EU_EASTEU_5::RespawnCatchCOS) with the
// volatile quest data required. eax: the failing check's result, BSAssertFail's with the COS
// still there, else the call results.
INT_PTR CQNO_EU_EASTEU_11_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    INT_PTR nVolatile = pPlayer->GetVolatileQuestData(m_dwID);
    if (!nVolatile)
        return 0;
    if (pData->m_w0A != 10)
        return nVolatile;
    if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1)
    {
        BSAssertFail();
        return 0;
    }
    GOBJ_PLACE place;
    ClearEast11Place(&place);
    GetObjPlace(pPlayer, &place);
    GOBJ_POSITION pos;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
    INT_PTR nCOS = g_pEventGameServer->SpawnMonster(pdwWorld, 2, m_pCatchMonster->m_dwRefObjID,
                                                m_pCatchMonster->m_dwAI, place, 0, 5.0f, pPlayer, 0);
    if (!nCOS)
        return 0;
    int nResult = pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, m_pCatchMonster->m_byArg);
    if (!nResult)
        return 0;
    return pPlayer->UpdateQuestTimeLimit(m_dwID, pData->m_byRemainTime / 60,
                                         pData->m_byRemainTime % 60, 0);
}
