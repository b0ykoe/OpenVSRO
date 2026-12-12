#include "SR_GameServer/Quest/QNO_RM_FLYSHIP1_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QNO_RM_FLYSHIP1_3.cpp: the quest object of this .obj and CQNO_RM_FLYSHIP1_3's slots (chunk 125).

namespace
{
const char* const s_pszFlyshipItem = "ITEM_QNO_RM_FLYSHIP1_3_01";
const char* const s_pszFlyshipMob = "MOB_QT_01_ANTELOPE_CLON";
const char* const s_pszFlyshipCOS = "MOB_QT_01_ANTELOPE_CLON_COS";

// The seconds of the catch (sBasicQuestData::m_byRemainTime).
const BYTE FLYSHIP_CATCH_SECONDS = 50;

inline sBasicQuestData* FlyshipQuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline void SendFlyshipMessage(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// IGObj::ShowMenu (kind 4) with the answers and the NPC handler.
inline int ShowFlyshipMenu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                           const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}
}  // namespace

// vf55 (0x89C510). The stores in the binary's order.
int CQNO_RM_FLYSHIP1_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_FLYSHIP1_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 82;
    m_pCondition->m_nMinLevel = 72;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_FLYSHIP1";
    m_vecNPC2.push_back(std::string("NPC_RM_FLYSHIP1"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_RM_FLYSHIP1";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_FLYSHIP1_3";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszFlyshipItem;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_FLYSHIP1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_FLYSHIP1_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_FLYSHIP1_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_FLYSHIP1_3_03";
    m_pszTalkFail = "SN_TALK_QNO_RM_FLYSHIP1_3_06";
    m_pszTalkCannot = "SN_TALK_QNO_RM_FLYSHIP1_3_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_FLYSHIP1_3_08";
    m_pszChatComplete = "SN_TALK_QNO_RM_FLYSHIP1_3_19";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszFlyshipCOS, 30) != 0;
}

// vf03 (0x89C7B0). eax: the status / quest data when not in progress.
INT_PTR CQNO_RM_FLYSHIP1_3::OnAccepted(CGObjPC* pPC)
{
    IGObj* pPlayer = pPC;
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pData->m_byRemainTime)
        pPlayer->UpdateQuestTimeLimit(m_dwID, pData->m_byRemainTime / 60, pData->m_byRemainTime % 60,
                                      0);
    return ResumeQuest(pPlayer);
}

// vf32 (0x89C850; event 14). The binary returns a char: 0 without quest data or time left,
// else the low byte of SaveQuestNow's result.
INT_PTR CQNO_RM_FLYSHIP1_3::OnEvent14(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    if (!pData || !pData->m_byRemainTime)
        return 0;
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_10");
        if (!pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID))
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
        pData->m_w0A = 5;
        pData->m_byRewardKey = 0;
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
        pPlayer->UpdateQuestTimeLimit(m_dwID, (DWORD)-1, 0, 0);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 10, 0);
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_14");
    }
    else if (byLeft == 5)
    {
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_15");
    }
    return (BYTE)pPlayer->SaveQuestNow(m_dwID);
}

// vf39 (0x89C9C0; event 25: the player, the other object). eax otherwise: the call results of
// the checks (0 without quest data).
int CQNO_RM_FLYSHIP1_3::OnEvent25(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    const char* pszText;
    if (pOther->IsPC())
    {
        int nResult = pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID);
        if (nResult != 1)
            return nResult;
        pszText = "SN_TALK_QNO_RM_FLYSHIP1_3_17";
    }
    else
    {
        int nResult = pOther->IsCOS();
        if (!nResult)
            return nResult;
        nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), s_pszFlyshipCOS);
        if (nResult)
            return nResult;
        pszText = "SN_TALK_QNO_RM_FLYSHIP1_3_12";
    }
    pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
    pData->m_w0A = 5;
    pData->m_byRewardKey = 0;
    pData->m_byRemainTime = 0;
    pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
    pPlayer->UpdateQuestTimeLimit(m_dwID, (DWORD)-1, 0, 0);
    pPlayer->SaveQuestNow(m_dwID);
    CheckComplete(pPlayer, 0, 0, NULL, 0);
    return pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// vf22 (0x89CB80; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]. A quest that is not ready or a kind other than 0 .. 2 returns the
// binary's leftover eax (0 here). Slots 83 / 84 get the NPC handler DWORD as their NPC
// argument (as in the binary).
INT_PTR CQNO_RM_FLYSHIP1_3::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return ShowFlyshipMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (!HasReward(pPlayer))
            {
                if (QuestScript::InquireItem(pPlayer, s_pszFlyshipItem, 2, (DWORD)-1) > 0)
                {
                    pMenu->m_dwPage = 0;
                    return ShowFlyshipMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                           dwHandler);
                }
                pMenu->m_dwPage = 10;
                return ShowFlyshipMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_FLYSHIP1_3_05",
                                       &m_apszAnswer[0], 1, dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return ShowFlyshipMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_FLYSHIP1_3_07",
                                       &m_apszAnswer[0], 1, dwHandler);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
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
            return ShowFlyshipMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1, dwHandler);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        return ShowFlyshipMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
    case 3:
    {
        sBasicQuestData* pPayData = FlyshipQuestData(pPlayer, m_dwID);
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
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendFlyshipMessage(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x89D0E0; the player, the item used). retn 8.
int CQNO_RM_FLYSHIP1_3::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszFlyshipItem, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1 || pData->m_byRemainTime)
    {
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_13");
        return 0;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 1)
        return 0;
    const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszFlyshipMob));
    if (!pRefMob)
    {
        BSAssertFail();
        return 0;
    }
    if (!pPlayer->IsCatchMob((DWORD_PTR)s_pszFlyshipMob))
    {
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_18");
        return 0;
    }
    int nRoll = rand() % 101;
    int nLevelDiff = (int)m_pCatchMonster->m_byLevel - (int)pPlayer->GetLevel();
    BOOL bHit = nLevelDiff > 0 ? nRoll < 50 - 3 * nLevelDiff : nRoll < 50;
    BYTE byResult;
    if (bHit)
    {
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = 0;
        place.w0A = 0;      // not set in the binary (stack garbage)
        place.x = 0.0f;
        place.y = 0.0f;
        place.z = 0.0f;
        DWORD dwAngle = 0;
        byResult = 1;
        IGObj* pTarget = (IGObj*)pPlayer->GetCurSelectedObj();
        if (!pTarget)
            return 0;
        if (pTarget->REH_OnTrapped(0, (DWORD_PTR)&place, (DWORD_PTR)&dwAngle) != 1)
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
        pData->m_byRemainTime = FLYSHIP_CATCH_SECONDS;
        pData->m_w0A = 10;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, FLYSHIP_CATCH_SECONDS, 0);
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_09");
    }
    else
    {
        SendFlyshipMessage(pPlayer, "SN_TALK_QNO_RM_FLYSHIP1_3_16");
        byResult = 2;
    }
    // The binary passes the BYTE in a DWORD slot whose upper bytes are stack garbage.
    pPlayer->SendQuestCatchMobResult(m_dwID, byResult);
    return 1;
}

// vf42 (0x89D410; event 30). eax: the status / data checks' results, BSAssertFail's with the
// COS still there, else the spawn results.
INT_PTR CQNO_RM_FLYSHIP1_3::OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = FlyshipQuestData(pPlayer, m_dwID);
    if (!pData || pData->m_w0A != 10)
        return 0;
    if (pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID) == 1)
    {
        BSAssertFail();
        return 0;
    }
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = 0;
    place.w0A = 0;          // not set in the binary (stack garbage)
    place.x = 0.0f;
    place.y = 0.0f;
    place.z = 0.0f;
    GetObjPlace(pPlayer, &place);
    GOBJ_POSITION pos;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
    INT_PTR nCOS = g_pEventGameServer->SpawnMonster(pdwWorld, 2, m_pCatchMonster->m_dwRefObjID,
                                                m_pCatchMonster->m_dwAI, place, 0, 5.0f, pPlayer, 0);
    if (!nCOS)
        return 0;
    return pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, m_pCatchMonster->m_byArg);
}

// sub_89C4A0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_FLYSHIP1_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_FLYSHIP1_3, g_QNO_RM_FLYSHIP1_3, "QNO_RM_FLYSHIP1_3")
