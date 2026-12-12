#include "SR_GameServer/Quest/QNO_EU_EASTEU_14_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, HandInTimedItem

// QNO_EU_EASTEU_14_1.cpp: the quest objects of this .obj (C127: CQNO_EU_EASTEU_14_1's slots;
// slot 23 is in QNO_EU_EASTEU_12.cpp, slot 42 in QNO_EU_IVY_1.cpp by address).

// sub_8AF770 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_14_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_14_1, g_QNO_EU_EASTEU_14_1, "QNO_EU_EASTEU_14_1")

// 0xC82700: the quest game server of the handlers (set by the setup).
Quest::CGameServer* QNO_EU_EASTEU_14_1::g_pQuestServer = NULL;
// 0xC82704: the quest ID (looked up by the handlers; C137).
DWORD QNO_EU_EASTEU_14_1::g_dwQuestID = 0;

namespace
{
const char* const s_pszEast14Fetch = "ITEM_QNO_EU_EASTEU_14_02";
const char* const s_pszEast14Item = "ITEM_QNO_EU_EASTEU_14_1_02";

// The seconds to bring the item (sBasicQuestData::m_byRemainTime).
const BYTE EASTEU14_SECONDS = 20;

inline void SendEast14Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}
}  // namespace

// vf55 (0x8AF7E0). The stores in the binary's order.
int CQNO_EU_EASTEU_14_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_14"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 17;
    m_pCondition->m_nMinLevel = 6;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    QNO_EU_EASTEU_14_1::g_pQuestServer = g_pEventGameServer;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_EU_EASTEU_14_1::OnSetupQuest,
                                             &m_HandlerLinks);
    g_pGlobalEventHandlers->AddBeforeHandler(18, new QNO_EU_EASTEU_14_1::OnAbortQuest,
                                             &m_HandlerLinks);
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_14_1";
    pMission->m_adw19[0] = 1;
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszEast14Fetch;
    pMission->m_dw6D = 20;
    pMission->m_by79 = 1;
    pMission->m_dw7A = (DWORD_PTR)s_pszEast14Item;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_14_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_14_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_14_1_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_14_1_06";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_14_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_14_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_14_1_08";
    return LoadReward(m_dwID, 0) != 0;
}

// vf32 (0x8AFB00; event 14). The binary returns a char: 0 without quest data or time left,
// else SaveQuestNow's low byte.
INT_PTR CQNO_EU_EASTEU_14_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData || !pData->m_byRemainTime)
        return 0;
    BYTE byLeft = --pData->m_byRemainTime;
    if (!byLeft)
    {
        QuestScript_RemoveItems((DWORD_PTR)s_pszEast14Item, pPlayer);
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
        SendEast14Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_14_1_15");
        pData->m_w0A = 5;
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    else if (byLeft == 10)
    {
        SendEast14Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_14_1_16");
    }
    else if (byLeft == 5)
    {
        SendEast14Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_14_1_17");
    }
    BYTE byTime = pData->m_byRemainTime;
    if (!(byTime % 10))
        pPlayer->UpdateQuestTimeLimit(m_dwID, byTime / 60, byTime % 60, 0);
    return (BYTE)pPlayer->SaveQuestNow(m_dwID);
}

// vf39 (0x8AFC00; event 25, group Q041).
int CQNO_EU_EASTEU_14_1::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::HandInTimedItem(this, pPlayer, pOther, s_pszEast14Item,
                                        "SN_TALK_QNO_EU_EASTEU_14_1_11");
}

// vf22 (0x8AFCE0; pNPC, event, the answer kind, player). The single NPC's handler is
// m_adwNPCHandler01[0]; slot 83 gets that DWORD as its NPC argument. The pay page (3) checks the
// made item instead of a caught COS. A quest that is not ready or a kind other than 0 .. 2
// returns the binary's leftover eax (0 here). The status 1 / 7 / 8 path uses the quest data read
// at the start (NULL is dereferenced as in the binary).
INT_PTR CQNO_EU_EASTEU_14_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            int nCount = QuestScript::InquireItem(pPlayer, s_pszEast14Item, 2, (DWORD)-1);
            if (HasReward(pPlayer) && nCount > 0)
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (!QuestScript::InquireItem(pPlayer, s_pszEast14Item, 2, (DWORD)-1))
                {
                    int nResult = QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot,
                                                        &m_apszAnswer[0], 1, dwHandler);
                    pMenu->m_dwPage = 0;
                    return nResult;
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
            if (QuestScript::InquireItem(pPlayer, s_pszEast14Fetch, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (pData->m_w0C == wDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_14_1_14",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_14_1_12";
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_14_1_05", &pszAnswer, 1,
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
        if (!QuestScript::InquireItem(pPlayer, s_pszEast14Item, 2, (DWORD)-1))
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
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_14_1_13",
                                     &m_apszAnswer[0], 1, dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendEast14Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf41 (0x8B03D0; event 29: pOther the killed monster; group Q077).
INT_PTR CQNO_EU_EASTEU_14_1::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int nKind, IGObj* pOther)
{
    return QuestScript::TryTimedItemDrop(this, pPlayer, nKind, pOther, "MOB_EU_LION_CLON",
                                         s_pszEast14Item, EASTEU14_SECONDS,
                                         "SN_TALK_QNO_EU_EASTEU_14_1_10",
                                         "SN_TALK_QNO_EU_EASTEU_14_1_18",
                                         "SN_TALK_QNO_EU_EASTEU_14_1_20", NULL);
}

// vf01 (0x8B05B0; player, item; group Q078). Always 0.
int CQNO_EU_EASTEU_14_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszEast14Fetch, pItem->GetCodeName()))
        return 0;
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        SendEast14Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_14_1_10");
        return 0;
    }
    if (QuestScript::InquireItem(pPlayer, s_pszEast14Item, 2, (DWORD)-1))
        SendEast14Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_14_1_18");
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The handlers of the quest scripts of QNO_EU_EASTEU_14_1 (C137; QuestTemplates.h).

// QNO_EU_EASTEU_14_1::OnPreUseItem slot 1 (0x8AF3C0; from the asm).
QUEST_ON_PRE_USE_ITEM(QNO_EU_EASTEU_14_1, "ITEM_QNO_EU_EASTEU_14_02", "SN_TALK_QNO_EU_EASTEU_14_1_10", "ITEM_QNO_EU_EASTEU_14_1_02", "SN_TALK_QNO_EU_EASTEU_14_1_18")

// QNO_EU_EASTEU_14_1::OnSetupQuest slot 1 (0x8AF4E0).
QUEST_ON_SETUP_PRE_USE_ITEM(QNO_EU_EASTEU_14_1, "QNO_EU_EASTEU_14_1")

// QNO_EU_EASTEU_14_1::OnAbortQuest slot 1 (0x8AF6C0).
QUEST_ON_ABORT_PRE_USE_ITEM(QNO_EU_EASTEU_14_1, "QNO_EU_EASTEU_14_1", "ITEM_QNO_EU_EASTEU_14_02", "ITEM_QNO_EU_EASTEU_14_1_02")
