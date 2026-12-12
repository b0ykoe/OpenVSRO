#include "SR_GameServer/Quest/QNO_EU_IVY_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "ServerCommon/ReferenceData.h"            // CReferenceData::m_mapRegion, RefRegionRow
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/MapFind.h"                 // MapFindValue
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_EU_EASTEU_14_1.h" // slot 42 of CQNO_EU_EASTEU_14_1 (folded)
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, HandInTimedItem

// QNO_EU_IVY_1.cpp: the quest objects of this .obj (C127: CQNO_EU_IVY_1's slots and the
// folded slot 42 sub_8BA940).

// sub_8B9750 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_IVY_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_IVY_1, g_QNO_EU_IVY_1, "QNO_EU_IVY_1")

// 0xC82714: the quest game server of the handlers (set by the setup).
Quest::CGameServer* QNO_EU_IVY_1::g_pQuestServer = NULL;
// 0xC82718: the quest ID (looked up by the handlers; C137).
DWORD QNO_EU_IVY_1::g_dwQuestID = 0;

namespace
{
const char* const s_pszIvy1Item = "ITEM_QNO_EU_IVY_1_01";
const char* const s_pszIvy1Punisher = "MOB_QT_02_PUNISHER_CLON";

// The seconds of the timed item (sBasicQuestData::m_byRemainTime).
const BYTE IVY1_SECONDS = 30;

// The position the player's slot 61 fills (a 0x0E-byte block new'd by the caller).
#pragma pack(push, 1)
struct sIvy1PosInfo
{
    WORD    wRegionID;      // +0
    float   x;              // +2
    float   y;              // +6
    float   z;              // +A
};
#pragma pack(pop)

C_ASSERT(sizeof(sIvy1PosInfo) == 0x0E);

inline void SendIvy1Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}
}  // namespace

// vf55 (0x8B97C0). The stores in the binary's order.
int CQNO_EU_IVY_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_HUNTER_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 30;
    m_pCondition->m_nMinLevel = 20;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_GENERAL";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_ADVENTURER";
    QNO_EU_IVY_1::g_pQuestServer = g_pEventGameServer;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_IVY_1::OnSetupQuest, &m_HandlerLinks);
    g_pGlobalEventHandlers->AddBeforeHandler(18, new QNO_EU_IVY_1::OnAbortQuest, &m_HandlerLinks);
    m_vecNPC2.push_back(std::string("NPC_EU_GENERAL"));
    m_dw484 = 2;
    sQuestMission8* pCatch = new sQuestMission8;
    pCatch->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pCatch->m_dw04 = m_dwID;
    pCatch->m_by08 = 0;
    pCatch->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pCatch->m_dw15 = (DWORD_PTR)"NPC_EU_GENERAL";
    pCatch->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_IVY_1_01";
    pCatch->m_adw19[0] = 0;
    pCatch->m_dw6D = 30;
    pCatch->m_by79 = 1;
    pCatch->m_dw7A = (DWORD_PTR)"ITEM_QNO_EU_IVY_1_02";
    m_vecMission.push_back(pCatch);
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 1;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_IVY_1_02";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)s_pszIvy1Punisher;
    pKill->m_dw149 = 15;
    m_vecMission.push_back(pKill);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_GENERAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_IVY_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_IVY_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_IVY_1_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_IVY_1_08";
    m_pszTalkCannot = "SN_TALK_QNO_EU_IVY_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_IVY_1_06";
    m_pszChatComplete = "SN_TALK_QNO_EU_IVY_1_16";
    return LoadReward(m_dwID, 0) != 0;
}

// vf32 (0x8B9B60; event 14). While the timed item runs: the player's position (slot 61 into a
// new'd 0x0E-byte block); in a battle-field region (RefRegionRow::IsBattleField) a
// MOB_QT_02_PUNISHER_CLON is spawned (kind 1) at it with a random angle (0 .. 2 pi, truncated to
// a WORD) and radius (0 .. 20). Then the seconds counted down: at 0 one stack of the item loses
// one (a failed deletion asserts, logs and ends), the status 1 (1, 1), the time limit 0, _10,
// m_w0A 5 and slot 69; at 10 / 5 the texts _11 / _12. Every 10 seconds the time limit is
// resent; saved. The binary returns void: eax is the last call's result here.
INT_PTR CQNO_EU_IVY_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || !pData->m_byRemainTime)
        return 0;
    sIvy1PosInfo* pPos = (sIvy1PosInfo*)operator new(sizeof(sIvy1PosInfo));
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
    if (pRegion->IsBattleField)
    {
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = pPos->wRegionID;
        place.w0A = 0;      // not set in the binary (stack value)
        place.x = pPos->x;
        place.y = pPos->y;
        place.z = pPos->z;
        float fUnit = (float)((double)rand() / 32767.0);
        float fAngle = (float)(fUnit * 6.283185482025146 + 0.0);
        fUnit = (float)((double)rand() / 32767.0);
        float fRadius = (float)(fUnit * 20.0 + 0.0);
        const BYTE* pRefMob = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(s_pszIvy1Punisher));
        if (!pRefMob)
        {
            operator delete(pPos);
            return 0;
        }
        DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(s_pszIvy1Punisher), 0);
        DWORD dwAngle = (WORD)(int)fAngle;
        GOBJ_POSITION pos;
        const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
        g_pEventGameServer->SpawnMonster(pdwWorld, 1, (DWORD)((const RefObjCommon*)pRefMob)->ID,
                                         dwAI, place,
                                         dwAngle, fRadius, NULL, 0);
    }
    operator delete(pPos);
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        if (QuestScript::InquireItem(pPlayer, s_pszIvy1Item, 2, (DWORD)-1))
        {
            int nSlot = QuestScript::InquireItem(pPlayer, s_pszIvy1Item, 0, (DWORD)-1);
            if (QuestScript::DeleteItem(pPlayer, nSlot, 1, 0) != 1)
            {
                BSAssertFail();
                return g_pEventGameServer->Log(0x2000000, "fail Delete CatchMob Item : %s[%d] -> %s",
                                               m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
        }
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
        pPlayer->UpdateQuestTimeLimit(m_dwID, 0, 0, 0);
        SendIvy1Message(pPlayer, "SN_TALK_QNO_EU_IVY_1_10");
        pData->m_w0A = 5;
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        SendIvy1Message(pPlayer, "SN_TALK_QNO_EU_IVY_1_11");
    }
    else if (byLeft == 5)
    {
        SendIvy1Message(pPlayer, "SN_TALK_QNO_EU_IVY_1_12");
    }
    BYTE byTime = pData->m_byRemainTime;
    if (!(byTime % 10))
        pPlayer->UpdateQuestTimeLimit(m_dwID, byTime / 60, byTime % 60, 0);
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf39 (0x8B9FA0; event 25, group Q041).
int CQNO_EU_IVY_1::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::HandInTimedItem(this, pPlayer, pOther, s_pszIvy1Item,
                                        "SN_TALK_QNO_EU_IVY_1_10");
}

// vf22 (0x8BA080; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]; slot 83 gets that DWORD as its NPC argument. The pay page (3) deletes
// one item ITEM_QNO_EU_IVY_1_01 and every ITEM_QNO_EU_IVY_2_01. A quest that is not ready or a
// kind other than 0 .. 2 returns the binary's leftover eax (0 here). The status 1 / 7 / 8 path
// uses the quest data read at the start (NULL is dereferenced as in the binary).
INT_PTR CQNO_EU_IVY_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            int nCount = QuestScript::InquireItem(pPlayer, s_pszIvy1Item, 2, (DWORD)-1);
            if (HasReward(pPlayer) && nCount > 0)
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
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_1_05",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pPlayer->GetQuestStatus(m_dwID);    // read again, the result is not used
            pMenu->m_dwPage = 0;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_1_04",
                                         &m_apszAnswer[0], 1, dwHandler);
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
        if (!QuestScript::InquireItem(pPlayer, s_pszIvy1Item, 2, (DWORD)-1))
        {
            // The menu stays.
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            return 0;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!PayQuest(pPlayer, pNPC, 1))
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            break;
        }
        int nSlot = QuestScript::InquireItem(pPlayer, s_pszIvy1Item, 0, (DWORD)-1);
        if (QuestScript::DeleteItem(pPlayer, nSlot, 1, 0) != 1)
        {
            BSAssertFail();
            return g_pEventGameServer->Log(0x2000000, "fail Delete CatchMob Item : %s[%d] -> %s",
                                           m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        QuestScript_RemoveItems((DWORD_PTR)"ITEM_QNO_EU_IVY_2_01", pPlayer);
        bPaid = TRUE;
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
        // BUG(GS-3753): the menu of page 10 is shown, then closed by the common tail below
        // (no return as in CQNO_EU_EASTEU_14_1), so the fetch page 10 is never answered.
        pMenu->m_dwPage = 10;
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_1_13", &m_apszAnswer[0], 1,
                              dwHandler);
        break;
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendIvy1Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf41 (0x8BA700; event 29: pOther the killed monster).
INT_PTR CQNO_EU_IVY_1::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int nKind, IGObj* pOther)
{
    return QuestScript::TryTimedItemDrop(this, pPlayer, nKind, pOther, "MOB_QT_01_PUNISHER_CLON",
                                         s_pszIvy1Item, IVY1_SECONDS, "SN_TALK_QNO_EU_IVY_1_08",
                                         "SN_TALK_QNO_EU_IVY_1_13", "SN_TALK_QNO_EU_IVY_1_17",
                                         "SN_TALK_QNO_EU_IVY_1_07");
}

// vf63 (0x8BA8F0)
INT_PTR CQNO_EU_IVY_1::DropQuest(IGObj* pPlayer, int nArg)
{
    TakeQuestItems(pPlayer);
    return CBasicQuest::DropQuest(pPlayer, nArg);
}

// vf103 (0x8BA920; group Q080 with CQNO_CA_THIEF_2's 0x8C5980; retn 4, this is not read).
int CQNO_EU_IVY_1::TakeQuestItems(IGObj* pPlayer)
{
    QuestScript_RemoveItems((DWORD_PTR)s_pszIvy1Item, pPlayer);
    return 1;
}

// sub_8BA940 (C127): slot 42 of CQNO_EU_IVY_1 and, by identical code folding, of
// CQNO_EU_EASTEU_14_1 / CQNO_CA_GORIA_6 / CQNO_EU_GENERAL_1 (the last two get it with their
// chunks): QuestScript::ResendCatchTime.
INT_PTR CQNO_EU_IVY_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ResendCatchTime(this, pPlayer);
}

INT_PTR CQNO_EU_EASTEU_14_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return QuestScript::ResendCatchTime(this, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// The handlers of the quest scripts of QNO_EU_IVY_1 (C137; QuestTemplates.h).

// QNO_EU_IVY_1::OnPreUseItem slot 1 (0x8B93A0; from the asm).
QUEST_ON_PRE_USE_ITEM(QNO_EU_IVY_1, "ITEM_QNO_EU_IVY_2_01", "SN_TALK_QNO_EU_IVY_1_08", "ITEM_QNO_EU_IVY_1_01", "SN_TALK_QNO_EU_IVY_1_13")

// QNO_EU_IVY_1::OnSetupQuest slot 1 (0x8B94C0).
QUEST_ON_SETUP_PRE_USE_ITEM(QNO_EU_IVY_1, "QNO_EU_IVY_1")

// QNO_EU_IVY_1::OnAbortQuest slot 1 (0x8B96A0).
QUEST_ON_ABORT_PRE_USE_ITEM(QNO_EU_IVY_1, "QNO_EU_IVY_1", "ITEM_QNO_EU_IVY_2_01", "ITEM_QNO_EU_IVY_1_01")
