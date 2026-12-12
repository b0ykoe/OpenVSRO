// QHwan141.inl: the members of CQHwan141<TQuest> (QHwan141.h), included by QNO_EU_HWAN_1_1.cpp
// (CQNO_CH_HWAN_1_4_1) and QNO_CH_HWAN_2_1.cpp (CQNO_EU_HWAN_1_4_1), which instantiate it for
// their class (C133). The addresses: CH / EU slot 1 0x8F61C0 / 0x8FDA40, 22 0x8F5810 /
// 0x8FD090, 41 0x8F5F80 / 0x8FD800, 55 0x8F53E0 / 0x8FCC60.

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu, InquireItem

namespace
{
// The same items and monster in both quests.
const char* const s_pszHwan141Catch = "ITEM_QNO_CH_HWAN_1_4_01";
const char* const s_pszHwan141Gather = "ITEM_QNO_CH_HWAN_1_4_02";
const char* const s_pszHwan141Fetch = "ITEM_QNO_CH_HWAN_1_4_04";
const char* const s_pszHwan141Mob = "MOB_TK_BONEGENERAL";
}  // namespace

// vf55. The stores in the binary's order: QNO_EU_EASTEU_14_1's setup with two NPCs, the catch
// mission (kind 8: one of 100, the fetch item _04, 30, then _01) and a gather mission (kind 1:
// one _02 from the bone general, m_by08 1, not all taken, 10 per item). The fail text is
// QNO_EU_EASTEU_14_1's. LoadReward with 1; its result when 0, else whether RegisterAtItem of
// _04 is not 0.
template <class TQuest>
int CQHwan141<TQuest>::SetupConfig()
{
    const sQHwan141Text& t = Text();
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(t.pszPreQuest));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 95;
    m_pCondition->m_nMinLevel = 95;
    m_pCondition->m_byResetBlock = 0;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = t.pszFirstNPC;
    m_pNPCList->m_apszNPC[1] = t.pszSecondNPC;
    TQuest::QuestServer() = g_pEventGameServer;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new typename TQuest::CSetupHandler,
                                             &m_HandlerLinks);
    g_pGlobalEventHandlers->AddBeforeHandler(18, new typename TQuest::CAbortHandler,
                                             &m_HandlerLinks);
    m_vecNPC2.push_back(std::string(t.pszSecondNPC));
    m_dw484 = 2;
    sQuestMission8* pCatch = new sQuestMission8;
    pCatch->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pCatch->m_dw04 = m_dwID;
    pCatch->m_by08 = 0;
    pCatch->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pCatch->m_dw15 = (DWORD_PTR)t.pszSecondNPC;
    pCatch->m_dw0D = (DWORD_PTR)t.pszContents;
    pCatch->m_adw19[0] = 1;
    pCatch->m_adw19[1] = 100;
    pCatch->m_adw45[0] = (DWORD_PTR)s_pszHwan141Fetch;
    pCatch->m_dw6D = 30;
    pCatch->m_by79 = 1;
    pCatch->m_dw7A = (DWORD_PTR)s_pszHwan141Catch;
    m_vecMission.push_back(pCatch);
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 0.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 1;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dw0D = (DWORD_PTR)t.pszContents;
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)s_pszHwan141Mob;
    pGather->m_dwNPCCodeName = (DWORD_PTR)t.pszSecondNPC;
    pGather->m_nItemNeed = 1;
    pGather->m_bTakeAll = 0;
    pGather->m_nGoldPerItem = 10;
    pGather->m_dwItemCodeName = (DWORD_PTR)s_pszHwan141Gather;
    m_vecMission.push_back(pGather);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)t.pszFirstTitle;
    m_adwTalkMenuTitle[1] = (DWORD_PTR)t.pszSecondTitle;
    m_pszTalkProgress = t.apszTalk[1];
    m_pszTalkAccept = t.apszTalk[2];
    m_pszTalkNoReward = t.apszTalk[10];
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_14_1_06";
    m_pszTalkCannot = t.apszTalk[3];
    m_pszTalkReward = t.apszTalk[6];
    m_pszChatDeliver = t.apszTalk[7];
    int nResult = LoadReward(m_dwID, 1);
    if (!nResult)
        return nResult;
    return RegisterAtItem(s_pszHwan141Fetch) != 0;
}

// vf22 (pNPC, event, the answer kind, player). The first NPC (handler 0) takes the quest and
// hands out the daily fetch item _04, the second NPC (handler 1) pays.
// Kind 0: status 4 page 1 (the progress text, answers 1 / 2). Running (1 / 7 / 8) with a reward
// and _01 held: at the first NPC "_13" (page 2); elsewhere the pay step saved, then without _01
// the "cannot" text (page 0), a full inventory "SN_TALK_QNO_EU_IVY_1_05" (page 0), else the
// reward window of handler 1 (page 3). Running otherwise: at the second NPC "_12" (handler 1,
// page 2); elsewhere with _04 held the "cannot" text (page 0), on the day of the last fetch
// "_05" (page 0), else "_04" with the answer "SN_TALK_QNO_EU_EASTEU_14_1_12" (page 20) and the
// day saved. Status 2: the reward window (page 3, handler 1).
// Kind 1: the spots. Kind 2, status 4: page 1 accepts (answer 5; the mission items of kind 8
// first): the quest started with the accept text and saved, then the deliver chat (also when
// PrepareQuestData fails); another answer the "no reward" text; page 2 closes. Kind 2
// otherwise: page 0 closes (the spots), 2 closes, 3 pays (_01 needed), 10 gives the fetch item
// (the day saved; a refused give sets page 0), 20 shows "SN_TALK_QNO_EU_EASTEU_14_1_13" (page
// 10); then the menu closed, COMMON_END after a pay, and the spots. Every ShowMenu answer list
// is m_apszAnswer. The binary returns void: eax is the last call's result here (0 otherwise).
// The running paths use the quest data read at the start (NULL is dereferenced as in the
// binary).
template <class TQuest>
INT_PTR CQHwan141<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    const sQHwan141Text& t = Text();
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwFirst = m_adwNPCHandler01[0];
    DWORD_PTR dwSecond = m_adwNPCHandler01[1];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwFirst);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            int nCount = QuestScript::InquireItem(pPlayer, s_pszHwan141Catch, 2, (DWORD)-1);
            if (HasReward(pPlayer) && nCount > 0)
            {
                if (!g_pEventGameServer->CompareText(t.pszFirstNPC, pNPC->GetCodeName()))
                {
                    pMenu->m_dwPage = 2;
                    return QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[13],
                                                 &m_apszAnswer[0], 1, dwFirst);
                }
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (!QuestScript::InquireItem(pPlayer, s_pszHwan141Catch, 2, (DWORD)-1))
                {
                    int nResult = QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot,
                                                        &m_apszAnswer[0], 1, dwFirst);
                    pMenu->m_dwPage = 0;
                    return nResult;
                }
                if (!CanPayQuest(pPlayer))
                {
                    pMenu->m_dwPage = 0;
                    // The "cannot pay" text of QNO_EU_IVY_1 (as GS-3752).
                    return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_IVY_1_05",
                                                 &m_apszAnswer[0], 1, dwFirst);
                }
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                        (DWORD_PTR)m_pszTalkReward, dwSecond);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            if (!g_pEventGameServer->CompareText(t.pszSecondNPC, pNPC->GetCodeName()))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[12], &m_apszAnswer[0], 1,
                                             dwSecond);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszHwan141Fetch, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwFirst);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (pData->m_w0C == wDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[5], &m_apszAnswer[0], 1,
                                             dwFirst);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_14_1_12";
            QuestScript::ShowMenu(pPlayer, m_dwID, t.apszTalk[4], &pszAnswer, 1, dwFirst);
            pData->m_w0C = wDay;
            return pPlayer->SaveQuestNow(m_dwID);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwSecond);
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
                                         dwFirst);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwFirst, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
        {
            StartQuest(pPlayer);
            QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwFirst);
            if (pPlayer->GetQuestData(m_dwID))
                pPlayer->SaveQuestNow(m_dwID);
        }
        return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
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
        if (!QuestScript::InquireItem(pPlayer, s_pszHwan141Catch, 2, (DWORD)-1))
        {
            // The menu stays.
            return g_pEventGameServer->Log(0x2000000,
                                           "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                           m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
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
        if (GiveMissionItems(pPlayer, (IGObj*)dwFirst, 8) == 2)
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
                                     &m_apszAnswer[0], 1, dwFirst);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf41 (group Q098; event 29: pOther the caught monster; from the asm). Quest data, the status
// 7 or 1 and pOther MOB_TK_BONEGENERAL; without a free slot "_10". The roll rand() % 101 (the
// player's slot 73 is called and its result unused): 30 and up "_09"; below 2 one _01 (m_w0A
// 10), else one _02. A WORD result other than 1: BSAssertFail and its eax. Then slot 69,
// "_08" (_01) or "_14" (_02) through a std::string, the monster's REH_OnTrapped (the third
// argument, 0, 0). Every roll ends with the save. eax: the failing check's result, the
// message's, or SaveQuestNow's.
template <class TQuest>
INT_PTR CQHwan141<TQuest>::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int nKind, IGObj* pOther)
{
    const sQHwan141Text& t = Text();
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 1)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    int nResult = g_pEventGameServer->CompareText(pOther->GetCodeName(), s_pszHwan141Mob);
    if (nResult)
        return nResult;
    DWORD dwSlots;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
        return pPlayer->SendQuestEventMessage((DWORD_PTR)t.apszTalk[10], 1, 0);
    int nRoll = rand() % 101;
    pPlayer->GetLevel();
    if (nRoll >= 30)
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)t.apszTalk[9], 1, 0);
    }
    else
    {
        DWORD dwResult = 0;
        if (nRoll < 2)
        {
            pPlayer->AddItem_EXT(0, s_pszHwan141Catch, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            pData->m_w0A = 10;
        }
        else
        {
            pPlayer->AddItem_EXT(0, s_pszHwan141Gather, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        }
        if ((WORD)dwResult != 1)
            return BSAssertFail();
        CheckComplete(pPlayer, 0, 0, NULL, 0);
        std::string strText(nRoll < 2 ? t.apszTalk[8] : t.apszTalk[14]);
        pPlayer->SendQuestEventMessage((DWORD_PTR)strText.c_str(), 1, 0);
        pOther->REH_OnTrapped((DWORD)nKind, 0, 0);
    }
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf01 (player, item). The fetch item _04 used (EU: any other item, see bOtherItemRings) by a
// player with quest data: without a free slot pszNoSlot; with _01 held pszFetchHeld (an item
// code name sent as the message text, as the binary). Always 0.
template <class TQuest>
int CQHwan141<TQuest>::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    const sQHwan141Text& t = Text();
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    int nOther = g_pEventGameServer->CompareText(s_pszHwan141Fetch, pItem->GetCodeName());
    // BUG(GS-3871): the EU copy goes on for every item but _04 (bOtherItemRings).
    if (t.bOtherItemRings ? !nOther : nOther)
        return 0;
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    DWORD dwSlots = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)t.pszNoSlot, 1, 0);
        return 0;
    }
    if (QuestScript::InquireItem(pPlayer, s_pszHwan141Catch, 2, (DWORD)-1))
        pPlayer->SendQuestEventMessage((DWORD_PTR)t.pszFetchHeld, 1, 0);
    return 0;
}

// 70 (sub_8F4770, folded; C135, QNO_CH_HWAN_1_4.cpp): CBasicQuest::UpdateHwanSpots.
template <class TQuest>
INT_PTR CQHwan141<TQuest>::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    return UpdateHwanSpots(pPlayer, pNPC);
}
