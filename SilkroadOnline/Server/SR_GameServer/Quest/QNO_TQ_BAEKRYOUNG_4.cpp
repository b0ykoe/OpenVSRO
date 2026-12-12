#include "SR_GameServer/Quest/QNO_TQ_BAEKRYOUNG_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include "SR_GameServer/Quest/QNO_EU_EASTEU_5.h"
#include "SR_GameServer/Quest/QNO_EU_EASTEU_17_1.h"
#include "SR_GameServer/Quest/QNO_TQ_FINDTHIEF_2.h"
#include "SR_GameServer/Quest/QuestScriptUtil.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer

// QNO_TQ_BAEKRYOUNG_4.cpp: the quest objects of this .obj (C131: CQNO_TQ_BAEKRYOUNG_4's slots).

// sub_8E0320 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_TQ_BAEKRYOUNG_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_TQ_BAEKRYOUNG_4, g_QNO_TQ_BAEKRYOUNG_4, "QNO_TQ_BAEKRYOUNG_4")

// sub_8E1450 (C126; slot 42 of CQNO_EU_EASTEU_5 and, by identical code folding, of
// CQNO_EU_EASTEU_17_1 / CQNO_TQ_BAEKRYOUNG_4 / CQNO_TQ_FINDTHIEF_2, whose classes get it with
// their chunks): event 30 while caught (m_w0A 10) without the COS: it is spawned again at the
// player (as CQNO_RM_FLYSHIP1_3::OnEvent30) and the time left is resent. eax: the status / data
// checks' results, BSAssertFail's with the COS still there, else the call results.
// C127: the body of sub_8E1450 as the static CQNO_EU_EASTEU_5::RespawnCatchCOS the folded
// slots 42 forward to (the event arguments other than the player are not read).
int CQNO_EU_EASTEU_5::RespawnCatchCOS(CBasicQuest* pQuest, IGObj* pPlayer)
{
    if (pPlayer->GetQuestStatus(pQuest->m_dwID) != 1 && pPlayer->GetQuestStatus(pQuest->m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(pQuest->m_dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pQuest->m_dwID);
    if (!pData || pData->m_w0A != 10)
        return 0;
    if (pPlayer->SearchHaveCatchMob(pQuest->m_pCatchMonster->m_dwRefObjID) == 1)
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
    pQuest->GetObjPlace(pPlayer, &place);
    GOBJ_POSITION pos;
    const DWORD* pdwWorld = (const DWORD*)pPlayer->GetWorldID(&pos);
    INT_PTR nCOS =
        g_pEventGameServer->SpawnMonster(pdwWorld, 2, pQuest->m_pCatchMonster->m_dwRefObjID,
                                                pQuest->m_pCatchMonster->m_dwAI, place, 0, 5.0f, pPlayer, 0);
    if (!nCOS)
        return 0;
    int nResult = pPlayer->SpawnCatchCOSForCatchQuest((DWORD)nCOS, pQuest->m_pCatchMonster->m_byArg);
    if (!nResult)
        return 0;
    return pPlayer->UpdateQuestTimeLimit(pQuest->m_dwID, pData->m_byRemainTime / 60,
                                         pData->m_byRemainTime % 60, 0);
}

INT_PTR CQNO_EU_EASTEU_5::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                    IGObj* /*pOther*/)
{
    return RespawnCatchCOS(this, pPlayer);
}

// sub_8E1450: slot 42 of CQNO_TQ_FINDTHIEF_2 (C127; the same folded body).
INT_PTR CQNO_TQ_FINDTHIEF_2::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return CQNO_EU_EASTEU_5::RespawnCatchCOS(this, pPlayer);
}

// sub_8E1450: slot 42 of CQNO_EU_EASTEU_17_1 and CQNO_TQ_BAEKRYOUNG_4 (C131; the same folded
// body).
INT_PTR CQNO_EU_EASTEU_17_1::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return CQNO_EU_EASTEU_5::RespawnCatchCOS(this, pPlayer);
}

INT_PTR CQNO_TQ_BAEKRYOUNG_4::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                        IGObj* /*pOther*/)
{
    return CQNO_EU_EASTEU_5::RespawnCatchCOS(this, pPlayer);
}

// sub_8E15E0 (C127): slot 23 of CQNO_TQ_FINDTHIEF_2 (and of CQNO_TQ_BAEKRYOUNG_4, whose class
// gets it with its chunk): QuestScript::SaveThenEvent05.
INT_PTR CQNO_TQ_FINDTHIEF_2::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::SaveThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8E15E0: slot 23 of CQNO_TQ_BAEKRYOUNG_4 (C131).
INT_PTR CQNO_TQ_BAEKRYOUNG_4::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::SaveThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// CQNO_TQ_BAEKRYOUNG_4 (C131)

namespace
{
const char* const s_pszBaek4Item = "ITEM_QNO_TQ_BAEKRYEONG_4_01";
const char* const s_pszBaek4COS = "MOB_QT_TQ_SNAKEMAN_CLON_COS";

inline void SendBaek4Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}
}  // namespace

// vf55 (0x8E0390). The stores in the binary's order.
int CQNO_TQ_BAEKRYOUNG_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_TQ_BAEKRYOUNG_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 98;
    m_pCondition->m_nMinLevel = 88;
    m_pCondition->m_byResetBlock = 0;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_POTION";
    m_vecNPC2.push_back(std::string("NPC_CH_POTION"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_CH_POTION";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_TQ_BAEKRYOUNG_4_01";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszBaek4Item;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CH_POTION_QS";
    m_pszTalkProgress = "SN_TALK_QNO_TQ_BAEKRYEONG_4_01";
    m_pszTalkAccept = "SN_TALK_QNO_TQ_BAEKRYEONG_4_02";
    m_pszTalkNoReward = "SN_TALK_QNO_TQ_BAEKRYEONG_4_03";
    m_pszTalkFail = "SN_TALK_QNO_TQ_BAEKRYEONG_4_09";
    m_pszTalkCannot = "SN_TALK_QNO_TQ_BAEKRYEONG_4_04";
    m_pszTalkReward = "SN_TALK_QNO_TQ_BAEKRYEONG_4_10";
    m_pszChatComplete = "SN_TALK_QNO_TQ_BAEKRYEONG_4_11";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszBaek4COS, 15) != 0;
}

// vf32 (0x8E0640; event 14, group Q074: CQNO_EU_EASTEU_5::OnEvent14's shape, every 5 seconds).
INT_PTR CQNO_TQ_BAEKRYOUNG_4::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                        IGObj* /*pOther*/)
{
    return QuestScript::CatchTimerTick(this, pPlayer, "SN_TALK_QNO_TQ_BAEKRYEONG_4_13",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_19",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_20", TRUE, 5);
}

// vf39 (0x8E07E0; event 25, group Q038).
int CQNO_TQ_BAEKRYOUNG_4::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::CatchOnEvent25(this, pPlayer, pOther, s_pszBaek4COS,
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_14",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_15");
}

// vf22 (0x8E09A0; pNPC, event, the answer kind, player): CQNO_EU_EASTEU_17_1's talk (C131
// diff) without the slot check before the reward window, with "_08" for a fetch on the same
// game day, the accept without the game day stored (the data only saved), and page 20 giving
// the item with "_07" (page 2, the spots without closing the menu); no free slot sends
// m_pszTalkFail. The single NPC's handler is m_adwNPCHandler01[0]; slot 83 gets that DWORD
// as its NPC argument. A quest that is not ready or a kind other than 0 .. 2 returns the
// binary's leftover eax (0 here). Page 20 and the status 1 / 7 / 8 path use the quest data
// read at the start (NULL is dereferenced as in the binary).
INT_PTR CQNO_TQ_BAEKRYOUNG_4::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                        dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            if (QuestScript::InquireItem(pPlayer, s_pszBaek4Item, 2, (DWORD)-1) != 0)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_4_08",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_TQ_BAEKRYEONG_4_06";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_4_05",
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
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_TQ_BAEKRYEONG_4_07", &m_apszAnswer[0], 1,
                              dwHandler);
        return UpdateSpots(pPlayer, pNPC);
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendBaek4Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8E1030; the player, the item used). retn 8.
int CQNO_TQ_BAEKRYOUNG_4::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    return QuestScript::CatchRaiseOnce(this, dwPlayer, dwItem, s_pszBaek4Item, "MOB_TQ_SNAKEMAN_CLON",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_17",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_17",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_18",
                                       "SN_TALK_QNO_TQ_BAEKRYEONG_4_12", 60, 0, 1);
}
