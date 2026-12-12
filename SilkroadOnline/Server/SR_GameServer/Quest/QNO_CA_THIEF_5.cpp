#include "SR_GameServer/Quest/QNO_CA_THIEF_5.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QNO_CA_THIEF_5.cpp: the quest objects of this .obj (C136 porter, chunk 135: CQNO_CA_THIEF_5's
// slots).

// sub_8C5E90 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_THIEF_5", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_THIEF_5, g_QNO_CA_THIEF_5, "QNO_CA_THIEF_5")

namespace
{
const char* const s_pszThief5Next1 = "QNO_CA_THIEF_6_1";
const char* const s_pszThief5Next2 = "QNO_CA_THIEF_6_2";
}  // namespace

// vf55 (0x8C5F00). The stores in the binary's order (no party condition flag).
int CQNO_CA_THIEF_5::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_THIEF_4"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 32;
    m_pCondition->m_nMinLevel = 21;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_SPECIAL";
    m_vecNPC2.push_back(std::string("NPC_CA_SPECIAL"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 10.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_CA_SPECIAL";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_THIEF_5";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_CA_PERYTON";
    pGather->m_nItemNeed = 10;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_CA_THIEF_5_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_SPECIAL_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_THIEF_5_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_THIEF_5_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_THIEF_5_06";
    m_pszTalkCannot = "SN_TALK_QNO_CA_THIEF_5_07";
    m_pszTalkFail = "SN_TALK_QNO_CA_THIEF_5_08";
    m_pszTalkReward = "SN_TALK_QNO_CA_THIEF_5_09";
    m_pszChatComplete = "SN_TALK_QNO_CA_THIEF_5_10";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8C6180; pNPC, event, the answer kind, player; from the asm: IDA lost the arguments).
// Handler 0 for every page. Kind 0: status 4 the progress text with the two choices _02 / _04
// (page 1); running (1 / 7 / 8): the first talk only marks m_bStarted (not saved), closes the
// menu and updates the spots, later ones the reward window (the pay step 1 saved; page 4) or
// the cannot / fail text (page 0); status 2 the reward window (page 4 first). Kind 1: page 2 /
// 20 store the choice 1 / 2 in m_w0C (saved) and close the menu; then the spots. Kind 2,
// status 4: page 1 keeps the choice (answer 5: page 2, "_03", QNO_CA_THIEF_6_2; else page 20,
// "_05", QNO_CA_THIEF_6_1; the text is stored in m_pszTalkAccept of the shared quest object),
// prepares and starts the quest with that text, then a closed follow-up quest with quest data
// goes back to status 5 (saved); page 2 closes. Kind 2 otherwise: page 2 / 20 as kind 1, page
// 4 pays (step 1, slot 65 with 1; the logs), every other page closes (the end
// chat after a pay) and updates the spots. The quest data read at the start is not tested
// (NULL is dereferenced as in the binary). The binary returns void: eax is the last call's
// result here (0 where it ends on a test).
INT_PTR CQNO_CA_THIEF_5::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax not set
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            const char* apszChoice[2] = { "SN_TALK_QNO_CA_THIEF_5_02", "SN_TALK_QNO_CA_THIEF_5_04" };
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                                     (DWORD_PTR)apszChoice, 2, dwHandler, 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            int nResult = pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward,
                                                    dwHandler);
            pMenu->m_dwPage = 4;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 4;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
    {
        if (pMenu->m_dwPage == 2 || pMenu->m_dwPage == 20)
        {
            pData->m_w0C = (WORD)(pMenu->m_dwPage == 2 ? 1 : 2);
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
        }
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 2)
        {
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        if (pMenu->m_dwPage != 1)
            return 0;
        const char* pszNext;
        if (pMenu->m_dwResponse == 5)
        {
            pMenu->m_dwPage = 2;
            pszNext = s_pszThief5Next2;
            m_pszTalkAccept = "SN_TALK_QNO_CA_THIEF_5_03";
        }
        else
        {
            pMenu->m_dwPage = 20;
            pszNext = s_pszThief5Next1;
            m_pszTalkAccept = "SN_TALK_QNO_CA_THIEF_5_05";
        }
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
        {
            StartQuest(pPlayer);
            pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                              (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        }
        DWORD dwNext = g_pEventGameServer->GetQuestIDByCodeName(pszNext);
        INT_PTR nResult = pPlayer->PrepareClosedQuestData(dwNext);
        if (nResult != 1)
            return nResult;
        nResult = pPlayer->GetQuestData(dwNext);
        if (!nResult)
            return nResult;
        pPlayer->UpdateQuestStatus(dwNext, 5, 0, 1);
        return pPlayer->SaveQuestNow(dwNext);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 2:
    case 20:
        pData->m_w0C = (WORD)(pMenu->m_dwPage == 2 ? 1 : 2);
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    case 4:
    {
        sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
        if (pPayData)
        {
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        break;
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf63 (0x8C6640; nArg is not read). CQNO_KT_SMITH_2::DropQuest's loop (a ready quest
// unregisters the handlers of the gather (kind 1: the events 4, 9, 15, 21, 32, 33, 59, then every
// stack of the item taken; a failed deletion asserts and ends the slot) and kill (kind 2: event
// 4) missions; another kind asserts and the loop goes on) and the achievement
// (m_byCountAchievement). Then the follow-up quest by the choice in m_w0C (the quest data read
// at the start, not tested): 1 QNO_CA_THIEF_6_2, 2 QNO_CA_THIEF_6_1, 0 the first of the two
// with quest data (6_1 first; none: the slot ends without the status change, eax 0; an unknown
// code name asserts). The follow-up quest goes back to status 4 (flag 1), this quest to status
// 6, both saved, logged 202 (an unknown follow-up ID asserts and ends the slot). eax: LogChar's
// (void; 0 here); 0 after an assert.
INT_PTR CQNO_CA_THIEF_5::DropQuest(IGObj* pPlayer, int /*nArg*/)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (m_bReady)
    {
        sBasicQuestHandlers* pHandlers =
            (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            sQuestMissionHead* pHead = *it;
            if (pHead->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER)
            {
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent09);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent15);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent21);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent32);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent33);
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent59);
                DWORD_PTR dwItem = ((sQuestMission1*)pHead)->m_dwItemCodeName;
                int nTotal = pPlayer->InquireSameItem(0, dwItem, 2, (DWORD)-1, 1);
                DWORD dwResult = 0;
                while (nTotal > 0)
                {
                    int nCount = pPlayer->InquireSameItem(0, dwItem, 1, (DWORD)-1, 1);
                    if (!nCount)
                        break;
                    int nSlot = pPlayer->InquireSameItem(0, dwItem, 0, (DWORD)-1, 1);
                    pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwResult,
                                         0, 0);
                    if ((WORD)dwResult != 1)
                    {
                        BSAssertFail();
                        return 0;
                    }
                    nTotal -= nCount;
                }
            }
            else if (pHead->m_dw09 == QUEST_MISSION_KILL_MONSTER)
            {
                pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
            }
            else
            {
                BSAssertFail();
            }
        }
    }
    if (m_pCondition->m_byCountAchievement == 1)
        pPlayer->AddQuestAchievementCount(m_dwID);
    DWORD dwNext;
    WORD wChoice = pData->m_w0C;
    if (wChoice == 0)
    {
        dwNext = g_pEventGameServer->GetQuestIDByCodeName(s_pszThief5Next1);
        if (!dwNext)
        {
            BSAssertFail();
            return 0;
        }
        if (!pPlayer->GetQuestData(dwNext))
        {
            dwNext = g_pEventGameServer->GetQuestIDByCodeName(s_pszThief5Next2);
            if (!dwNext)
            {
                BSAssertFail();
                return 0;
            }
            INT_PTR nResult = pPlayer->GetQuestData(dwNext);
            if (!nResult)
                return nResult;
        }
    }
    else
    {
        const char* pszNext = NULL;
        if (wChoice == 1)
            pszNext = s_pszThief5Next2;
        else if (wChoice == 2)
            pszNext = s_pszThief5Next1;
        // Another choice value is asserted like a follow-up quest that is not found.
        dwNext = pszNext ? g_pEventGameServer->GetQuestIDByCodeName(pszNext) : 0;
        if (!dwNext)
        {
            BSAssertFail();
            return 0;
        }
    }
    pPlayer->UpdateQuestStatus(dwNext, 4, 0, 1);
    pPlayer->SaveQuestNow(dwNext);
    pPlayer->UpdateQuestStatus(m_dwID, 6, 0, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    return 0;
}
