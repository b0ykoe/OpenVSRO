#include "SR_GameServer/Quest/QNO_RM_SLAVE2_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "ServerCommon/ReferenceData.h"            // CReferenceData::m_mapRegion, RefRegionRow
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/MapFind.h"                 // MapFindValue
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TwoNPCTalk, ShowMenu

// QNO_RM_SLAVE2_2.cpp: the quest objects of this .obj.

// sub_8A4D20 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_SLAVE2_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_SLAVE2_2, g_QNO_RM_SLAVE2_2, "QNO_RM_SLAVE2_2")

// ---------------------------------------------------------------------------------------------
// CQNO_RM_SLAVE2_2's slots (C134).

namespace
{
const char* const s_pszSlave22Mob = "MOB_QT_01_WINGTRIBE";
}  // namespace

// vf55 (0x8A4D90). The stores in the binary's order.
int CQNO_RM_SLAVE2_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_SLAVE1_4"));
    m_pCondition->m_byResetBlock = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 85;
    m_pCondition->m_nMinLevel = 75;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_RM_SLAVE2";
    m_pNPCList->m_apszNPC[1] = "NPC_RM_SLAVE1";
    m_vecNPC2.push_back(std::string("NPC_RM_SLAVE1"));
    m_dw484 = 1;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_SLAVE2_2";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)s_pszSlave22Mob;
    pKill->m_dw149 = 10;
    m_vecMission.push_back(pKill);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_RM_SLAVE2_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_RM_SLAVE1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_SLAVE2_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_SLAVE2_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_SLAVE2_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_SLAVE2_2_04";
    m_pszChatDeliver = "SN_TALK_QNO_RM_SLAVE2_2_08";
    m_pszChatComplete = "SN_TALK_QNO_RM_SLAVE2_2_09";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8E6440 (slot 22, folded; the body is in QNO_TQ_BAEKRYOUNG_16.cpp's .obj).
INT_PTR CQNO_RM_SLAVE2_2::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::TwoNPCTalk(this, pNPC, nEvent, nKind, pPlayer);
}

// vf38 (0x8A5000, event 24; the player first; checked in the asm). Status 1: the tick counter
// (m_byRemainTime) 60, status 7 (1, 1), saved. Status 7 / 8: the player's position (slot 61
// into a new'd 0x0E-byte block; NULL: freed, the end); in a battle-field region
// (RefRegionRow::IsBattleField; no region: freed, the end) with the counter at 0 and the
// player not dead (life state 2) a MOB_QT_01_WINGTRIBE is spawned (kind 1) at the player's place
// (slot 86 into a cleared place) in the player's world with a random angle (0 .. 2 pi,
// truncated to a WORD) and radius (0 .. 20), and the counter set to 60. Then the block freed,
// the counter counted down (not below 0) and saved. The quest data is not NULL-checked. The
// binary returns void: eax is the last call's result here (0 on the paths that end early).
int CQNO_RM_SLAVE2_2::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (pPlayer->GetQuestStatus(m_dwID) == 1)
    {
        pData->m_byRemainTime = 60;
        pPlayer->UpdateQuestStatus(m_dwID, 7, 1, 1);
        pPlayer->SaveQuestNow(m_dwID);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 7 && pPlayer->GetQuestStatus(m_dwID) != 8)
        return 0;
    GOBJ_ENTRY_POINT* pPos = (GOBJ_ENTRY_POINT*)operator new(sizeof(GOBJ_ENTRY_POINT));
    pPlayer->GetPosInfo(pPos);
    if (!pPos)
    {
        operator delete(pPos);
        return 0;
    }
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    RefRegionRow* pRegion = MapFindValue(pRefData->m_mapRegion, (DWORD)pPos->wRegionID);
    if (!pRegion)
    {
        operator delete(pPos);
        return 0;
    }
    if (pRegion->IsBattleField && !pData->m_byRemainTime && pPlayer->GetLifeState() != 2)
    {
        GOBJ_PLACE place;
        QuestScript::ClearPlace(&place);
        GetObjPlace(pPlayer, &place);
        float fUnit = (float)((double)rand() / 32767.0);
        float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
        fUnit = (float)((double)rand() / 32767.0);
        float fRadius = (float)(fUnit * 20.0 + 0.0);
        const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszSlave22Mob));
        if (!pRefMob)
        {
            operator delete(pPos);
            return 0;
        }
        DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszSlave22Mob), 0);
        DWORD dwAngle = (WORD)(int)fAngle;
        GOBJ_POSITION pos;
        const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
        g_pEventGameServer->SpawnMonster(pdwWorld, 1, (DWORD)((const RefObjCommon*)pRefMob)->ID,
                                         dwAI, place,
                                         dwAngle, fRadius, NULL, 0);
        pData->m_byRemainTime = 60;
    }
    operator delete(pPos);
    if (pData->m_byRemainTime)
        --pData->m_byRemainTime;
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf103 (0x8A5340; pNPC, event, the answer kind, player). Handler 0. The achievement count is
// asked and not read. Kind 0: status 4 the progress page 1 (ACCEPT / DENY); running: the first
// talk only marks the data started (menu closed, spots), later "_04" (page 0); status 2 the
// text "SN_TALK_RM_SLAVE2_2_05" with REWARD (page 3). Kind 1: the spots (the menu stays). Kind 2
// (status 4 only; else page 0 closes): page 1 with the answer 5 (page 0) starts the quest and
// shows "_02", then the deliver chat (also when the start failed); another answer "_03" (page
// 2); page 2 closes. The binary returns void: eax is the last call's result here (0 on the
// paths that end on a test).
INT_PTR CQNO_RM_SLAVE2_2::OnFirstNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    pPlayer->GetQuestAchievementCount(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_01",
                                         &m_apszAnswer[1], 2, dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted == 1)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_04",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pData->m_bStarted = 1;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        // BUG(GS-3873): the text code lacks "QNO_" (SN_TALK_QNO_RM_SLAVE2_2_05 is the quest's).
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_RM_SLAVE2_2_05", &m_apszAnswer[5], 1,
                                     dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 4)
    {
        if (pMenu->m_dwPage)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (pMenu->m_dwPage != 1)
    {
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (pMenu->m_dwResponse != 5)
    {
        pMenu->m_dwPage = 2;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_03",
                                     &m_apszAnswer[0], 1, dwHandler);
    }
    pMenu->m_dwPage = 0;
    if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
    {
        StartQuest(pPlayer);
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_02", &m_apszAnswer[0], 1,
                              dwHandler);
    }
    return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
}

// vf104 (0x8A55A0; pNPC, event, the answer kind, player; checked in the asm). Handler 1. The
// achievement count is asked and not read. Kind 0: status 8 (completed) with the data started
// and a reward: the reward window "_06" (page 3) when CanPayQuest passes, else "_05" (page 0);
// status 2 the reward window; any other status the text "_07" with REWARD (page 0). Kind 2,
// status 8: page 0 closes (the spots), page 3 pays (pay step 1, saved, slot 65 with 1); then
// the menu closed, COMMON_END after a pay (m_dw48C). Kind 1 / 2: the spots last. The binary
// returns void: eax is the last call's result here (0 on the paths that end on a test).
INT_PTR CQNO_RM_SLAVE2_2::OnSecondNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    pPlayer->GetQuestAchievementCount(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[1];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (pData->m_bStarted != 1 || !HasReward(pPlayer))
                return 0;
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_05",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
        }
        else if (pPlayer->GetQuestStatus(m_dwID) != 2)
        {
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_RM_SLAVE2_2_07",
                                         &m_apszAnswer[5], 1, dwHandler);
        }
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_RM_SLAVE2_2_06",
                                         dwHandler);
    }
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            BOOL bPaid = FALSE;
            if (pMenu->m_dwPage == 0)
            {
                pPlayer->TerminateMenu();
                UpdateSpots(pPlayer, pNPC);
            }
            else if (pMenu->m_dwPage == 3)
            {
                sBasicQuestData* pPayData =
                    QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
                if (pPayData)
                {
                    pPayData->m_byPayStep = 1;
                    pPlayer->SaveQuestNow(m_dwID);
                    if (PayQuest(pPlayer, pNPC, 1))
                        bPaid = TRUE;
                    else
                        g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                                m_strCodeName.c_str(), m_dwID,
                                                pPlayer->GetCharName());
                }
                else
                {
                    g_pEventGameServer->Log(
                        0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                }
            }
            pPlayer->TerminateMenu();
            if (bPaid && m_dw48C)
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        }
        else
        {
            pPlayer->TerminateMenu();
        }
    }
    else if (nKind != 1)
    {
        return 0;
    }
    return UpdateSpots(pPlayer, pNPC);
}
