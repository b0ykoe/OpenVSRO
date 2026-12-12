#include "SR_GameServer/Quest/QNO_CA_WAREHOUSE_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"               // RefObjCommon
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindRefObj
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, IsInProgress

// QNO_CA_WAREHOUSE_2.cpp: the quest objects of this .obj (the slots: C133 porter, C131 rest).

// sub_8C8A30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_WAREHOUSE_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_WAREHOUSE_2, g_QNO_CA_WAREHOUSE_2, "QNO_CA_WAREHOUSE_2")

namespace
{
const char* const s_pszWarehouse2Item1 = "ITEM_QNO_CA_WAREHOUSE_2_01";
const char* const s_pszWarehouse2Item2 = "ITEM_QNO_CA_WAREHOUSE_2_02";
const char* const s_pszWarehouseNPC = "NPC_CA_WAREHOUSE";
const char* const s_pszPotionNPC = "NPC_CA_POTION";
const char* const s_pszHorseNPC = "NPC_CA_HORSE";
}  // namespace

// vf55 (0x8C8AA0). The stores in the binary's order; two dialog missions (sub_872110, kind 6).
int CQNO_CA_WAREHOUSE_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_WAREHOUSE_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 29;
    m_pCondition->m_nMinLevel = 19;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = s_pszWarehouseNPC;
    m_pNPCList->m_apszNPC[1] = s_pszPotionNPC;
    m_pNPCList->m_apszNPC[2] = s_pszHorseNPC;
    m_vecMissionNPC.push_back(std::string(s_pszWarehouseNPC));
    m_vecMissionNPC.push_back(std::string(s_pszPotionNPC));
    m_vecNPC2.push_back(std::string(s_pszHorseNPC));
    m_dw484 = 2;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw15 = (DWORD_PTR)s_pszPotionNPC;
    pMission->m_by1D = 2;
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_WAREHOUSE_2";
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_08";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_09";
    pMission->m_adw1E[2] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_10";
    pMission->m_adw1E[3] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_12";
    pMission->m_adw1E[10] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_09";
    pMission->m_adw1E[11] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_11";
    pMission->m_adw1E[12] = (DWORD_PTR)"SN_TALK_COMMON_ACCEPT";
    m_vecMission.push_back(pMission);
    pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 1;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw15 = (DWORD_PTR)s_pszHorseNPC;
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_WAREHOUSE_2_1";
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_14";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_14";
    pMission->m_dw6B = 0;
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_POTION_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_CA_HORSE_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_WAREHOUSE_2_03";
    m_pszTalkAccept = "SN_TALK_QNO_CA_WAREHOUSE_2_04";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_WAREHOUSE_2_05";
    m_pszTalkFail = "SN_TALK_QNO_CA_WAREHOUSE_2_07";
    m_pszTalkCannot = "SN_TALK_QNO_CA_WAREHOUSE_2_06";
    m_pszTalkReward = "SN_TALK_QNO_CA_WAREHOUSE_2_14";
    m_pszChatDeliver = "SN_TALK_QNO_CA_WAREHOUSE_2_15";
    m_pszChatComplete = "SN_TALK_QNO_CA_WAREHOUSE_2_16";
    return LoadReward(m_dwID, 0) != 0;
}

// vf103 (0x8C96E0; retn 4, this is not read).
int CQNO_CA_WAREHOUSE_2::TakeQuestItems(IGObj* pPlayer)
{
    QuestScript_RemoveItems((DWORD_PTR)s_pszWarehouse2Item1, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)s_pszWarehouse2Item2, pPlayer);
    return 1;
}

// vf31 (0x8C9710, event 11; pNPC, event, kind, player; from the asm). Not ready: nothing (eax
// is not set; 0 here). The NPC not interactable or QNO_CA_WAREHOUSE_1 never achieved or this
// quest achieved: the item off. Status 4 / 6: on at NPC_CA_WAREHOUSE (a dropped quest goes back
// to status 4 first), off elsewhere. Running: on at the warehouse, at the potion before the
// first step (m_w0C 0), at the horse after it while the player holds _02. A missing reference
// row of the player asserts and ends the slot. eax: EnableTalkMenuItem's.
int CQNO_CA_WAREHOUSE_2::OnEvent11(IGObj* pNPC, int /*nEvent*/, int /*nKind*/, IGObj* pPlayer)
{
    int bEnable = 0;
    if (!m_bReady)
        return 0;
    BOOL bNotAble;
    {
        const char* pszCode = pNPC->GetCodeName();
        std::string strNPC(pszCode, strlen(pszCode));
        bNotAble = pPlayer->IsInteractionAble((DWORD_PTR)&strNPC) == 0;
    }
    if (bNotAble)
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID), 0);
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    if (!pRefData->FindRefObj((int)pPlayer->GetRefObjID()))
    {
        BSAssertFail();
        return 0;   // eax: the assert's
    }
    if (!pPlayer->GetQuestAchievementCount(
            g_pEventGameServer->GetQuestIDByCodeName("QNO_CA_WAREHOUSE_1")) ||
        pPlayer->GetQuestAchievementCount(m_dwID) >= 1)
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID), 0);
    if (pPlayer->GetQuestStatus(m_dwID) == 4 || pPlayer->GetQuestStatus(m_dwID) == 6)
    {
        int bOn;
        if (g_pEventGameServer->CompareText(pNPC->GetCodeName(), s_pszWarehouseNPC))
        {
            bOn = 0;
        }
        else
        {
            if (pPlayer->GetQuestStatus(m_dwID) == 6)
            {
                pPlayer->GetQuestData(m_dwID);
                pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
                pPlayer->SaveQuestNow(m_dwID);
            }
            bOn = 1;
        }
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                           (DWORD)bOn);
    }
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID), 0);
    if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), s_pszWarehouseNPC) &&
        QuestScript::IsInProgress(pPlayer, m_dwID))
        bEnable = 1;
    if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), s_pszPotionNPC))
    {
        if (QuestScript::IsInProgress(pPlayer, m_dwID) && pData->m_w0C == 0)
            bEnable = 1;
    }
    else if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), s_pszHorseNPC) &&
             QuestScript::IsInProgress(pPlayer, m_dwID) && pData->m_w0C == 1 &&
             (unsigned int)QuestScript::InquireItem(pPlayer, s_pszWarehouse2Item2, 2, (DWORD)-1) > 0)
    {
        bEnable = 1;
    }
    return pPlayer->EnableTalkMenuItem((DWORD_PTR)g_pEventGameServer->GetQuestName(m_dwID),
                                       (DWORD)bEnable);
}

// vf70 (0x8C9B20; player, NPC or NULL; from the asm). Not dropped-for-good (status 5): the spots
// removed; with an NPC and QNO_CA_WAREHOUSE_1 achieved, the NPC of the step (no quest data or
// status 6: the warehouse; m_w0C 0: the potion; else the horse) gets the offer spot (kind 1)
// unless the level grade is 4. eax: the last call's, or the value the binary compared last.
INT_PTR CQNO_CA_WAREHOUSE_2::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus == 5)
        return byStatus;
    INT_PTR nResult = pPlayer->UnregisterSpotByQuest(m_dwID);
    if (!pNPC)
        return nResult;
    WORD wDone = pPlayer->GetQuestAchievementCountByName((DWORD_PTR)"QNO_CA_WAREHOUSE_1");
    if (!wDone)
        return wDone;
    int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                   (BYTE)m_pCondition->m_dwPartyLevel);
    const char* pszNPC;
    if (!pData)
    {
        nResult = nGrade;
        pszNPC = s_pszWarehouseNPC;
    }
    else if ((nResult = pPlayer->GetQuestStatus(m_dwID)) == 6)
    {
        pszNPC = s_pszWarehouseNPC;
    }
    else
    {
        nResult = (INT_PTR)pData;
        pszNPC = pData->m_w0C ? s_pszHorseNPC : s_pszPotionNPC;
    }
    if (nGrade == 4)
        return nResult;
    nResult = g_pEventGameServer->CompareText(pNPC->GetCodeName(), pszNPC);
    if (nResult)
        return nResult;
    return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 1, 1);
}

// sub_8C9C60 (from the asm; Hex-Rays lost the pushes). eax: the status (4 / 5), 0 without quest
// data, else UpdateQuestContentsString's.
int CQNO_CA_WAREHOUSE_2::RefreshMissionNPC(IGObj* pPlayer)
{
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus == 4)
        return byStatus;
    byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus == 5)
        return byStatus;
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    const char* pszContents;
    if (pData->m_w0C == 0)
    {
        m_vecMissionNPC.clear();
        m_vecMissionNPC.push_back(std::string(s_pszPotionNPC));
        SendMissionNpcIDs(pPlayer);
        m_vecMissionNPC.clear();
        pszContents = "SN_CON_QNO_CA_WAREHOUSE_2";
    }
    else
    {
        m_vecMissionNPC.clear();
        m_vecMissionNPC.push_back(std::string(s_pszHorseNPC));
        SendMissionNpcIDs(pPlayer);
        m_vecMissionNPC.clear();
        pszContents = "SN_CON_QNO_CA_WAREHOUSE_2_1";
    }
    return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)pszContents, 0, 0, 0, 0,
                                              1, 0);
}

// vf58 (0x8C9DC0).
int CQNO_CA_WAREHOUSE_2::ResumeQuest(IGObj* pPlayer)
{
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    RefreshMissionNPC(pPlayer);
    return nResult;
}

// vf85 (0x8C8E60; pNPC, event, kind, player; checked in the asm). The first dialog mission of
// the NPC (CompareText of +15 with the NPC's code name; 1 when none or no quest data): a page
// 150 closes the menu and updates the spots first; the mission's handler (+19 the NPC's handler)
// runs. Potion counted: _01 removed, a free slot gets _02 (m_w0C 1, the text _16) or the
// full-inventory menu _13; saved, closed, the spots, RefreshMissionNPC. Horse (after the first
// step) counted: _02 removed, paid at once (pay step 1, reward key 3, CanPayQuest, PayQuest),
// achieved, status 4, CloseQuest, "SN_TALK_COMMON_END". Not counted: pages 10 / 9 / 40 keep the
// menu, else closed and the spots. 0 then.
int CQNO_CA_WAREHOUSE_2::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 1;
    unsigned int nMission = 0;
    std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
    sQuestMission6* pMission = NULL;
    for (;; ++it, ++nMission)
    {
        if (it == m_vecMissionHandler.end())
            return 1;
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DIALOG)
            continue;
        pMission = (sQuestMission6*)m_vecMission.at(nMission);
        if (!g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                             pNPC->GetCodeName()))
            break;
    }
    CMissionBase* pHandler = *it;
    if (pMenu->m_dwPage == 150)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    pMission->m_dw19 = m_adwNPCHandler01[pMission->m_by08 + 1];
    if (!g_pEventGameServer->CompareText((const char*)pMission->m_dw15, s_pszPotionNPC))
    {
        if (pHandler->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer))
        {
            // The FindEmptySlotNum count and the AddItem_EXT result share one DWORD (the asm;
            // IDA's sp delta is off by 8 at the push).
            DWORD dwResult = 0;
            QuestScript_RemoveItems((DWORD_PTR)s_pszWarehouse2Item1, pPlayer);
            if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            {
                pPlayer->AddItem_EXT(0, s_pszWarehouse2Item2, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
                if ((WORD)dwResult != 1)
                    return 0;
                pData->m_w0C = 1;
                pPlayer->SaveQuestNow(m_dwID);
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_16", 1, 0);
            }
            else
            {
                // BUG(GS-3832): the full-inventory path writes the page 150 into the quest data
                // (bytes 1 .. 4: pay step, mission mask, reward key, remain time) instead of the
                // menu context, and takes the NPC index from byte +8 of the mission handler (a
                // static CMissionBase of 4 bytes, so a byte of the next object) instead of the
                // mission.
                *(DWORD*)((BYTE*)pData + 1) = 150;
                BYTE byIndex = ((const BYTE*)pHandler)[8];
                QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_WAREHOUSE_2_13", &m_apszAnswer[0],
                                      1, m_adwNPCHandler01[byIndex + 1]);
            }
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            RefreshMissionNPC(pPlayer);
            return 0;
        }
    }
    else
    {
        if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15, s_pszHorseNPC) ||
            !pData->m_w0C)
            return 0;
        if (pHandler->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer))
        {
            QuestScript_RemoveItems((DWORD_PTR)s_pszWarehouse2Item2, pPlayer);
            pData->m_byPayStep = 1;
            pData->m_byRewardKey = 3;
            pPlayer->SaveQuestNow(m_dwID);
            CanPayQuest(pPlayer);
            if (!PayQuest(pPlayer, pNPC, 1))
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            UpdateSpots(pPlayer, NULL);
            pPlayer->AddQuestAchievementCount(m_dwID);
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            CloseQuest(pPlayer);
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
            return 0;
        }
    }
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 10 || dwPage == 9 || dwPage == 40)
        return 0;
    pPlayer->TerminateMenu();
    UpdateSpots(pPlayer, pNPC);
    return 0;
}

// vf22 (0x8C9300; pNPC, event, the answer kind, player; checked in the asm). Not ready or the
// mission talk (slot 85) took it: nothing. Kind 0: status 4 offers (the repeat count used up,
// the party condition, else the offer "_01" with the answer "_02"); running without a reward
// the "cannot" page. Kind 1: the spots. Kind 2, status 4: page 0 the progress / counted-start
// text with accept / deny (page 1); page 1 accept (response 5) gives _01 and starts the quest
// (the accept page; the fail page without a free slot), another answer the no-reward page;
// page 2 closes. Kind 2 running: page 2 the deliver text "_15" and RefreshMissionNPC; then
// closed and the spots (twice on pages 0 / 2, as the binary). eax: the last call's.
INT_PTR CQNO_CA_WAREHOUSE_2::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    pPlayer->GetQuestData(m_dwID);
    INT_PTR nResult = OnMissionTalk(pNPC, nEvent, nKind, pPlayer);
    if (!nResult)
        return 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (m_pCondition->m_nRepeatMax > 0 && !m_pCondition->m_nRepeatLeft)
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (m_by2E == 1 && !CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pMenu->m_dwPage = 0;
            const char* pszAnswer = "SN_TALK_QNO_CA_WAREHOUSE_2_02";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_WAREHOUSE_2_01", &pszAnswer,
                                         1, dwHandler);
        }
        if (!QuestScript::IsInProgress(pPlayer, m_dwID))
            return 0;   // eax: the status compared last (1 / 7 / 8 failed)
        nResult = HasReward(pPlayer);
        if (nResult)
            return nResult;
        pMenu->m_dwPage = 0;
        return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return nResult;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 0)
        {
            pMenu->m_dwPage = 1;
            if (m_pCondition->m_by1D == 1)
            {
                int nCount = pPlayer->GetQuestAchievementCount(m_dwID);
                if (nCount)
                {
                    if (nCount <= 0)
                        return nCount;
                    BSAssertFail();
                    return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2,
                                                 dwHandler);
                }
            }
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                             dwHandler);
            // The FindEmptySlotNum count and the AddItem_EXT result share one DWORD (the
            // argument slot of nKind in the binary).
            DWORD dwResult = 0;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             m_adwNPCHandler01[0]);
            nResult = pPlayer->AddItem_EXT(0, s_pszWarehouse2Item1, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                return nResult;
            nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            StartQuest(pPlayer);
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                         m_adwNPCHandler01[0]);
        }
        if (dwPage != 2)
            return (int)dwPage - 2;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 2)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_WAREHOUSE_2_15", 1, 0);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        RefreshMissionNPC(pPlayer);
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}
