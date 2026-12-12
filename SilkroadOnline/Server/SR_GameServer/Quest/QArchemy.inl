// QArchemy.inl: the members of CQArchemy<TQuest> (QArchemy.h), included by QNO_RM_ARCHEMY_1.cpp,
// QNO_RM_ARCHEMY_2.cpp, QNO_RM_ARCHEMY_3.cpp and QNO_RM_ARCHEMY_8.cpp (4 .. 8), which instantiate
// it for their classes (C140 porter). The addresses are in QArchemy.h.

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// vf22 (pNPC, event, the answer kind, player; userpurge in the decompile). Handler 0 for every
// page; the quest data is asked first (not read). Kind 0: status 4 the progress page 1 (accept /
// deny); running (1 / 7 / 8): no reward (slot 59) the cannot text, no inventory room (slot 66 not
// 1) the fail text (page 2 both), else (and at status 2) the reward window (page 3). Kind 1: the
// spots (no menu close). Kind 2, status 4: page 1 (page 2 then) answer 5 prepares and starts the
// quest with the accept text and saves it when the quest data exists, then (also when the
// prepare failed) the deliver chat; another answer the no-reward text; page 2 closes and the
// spots. Kind 2 otherwise: page 2 closes and the spots; page 3 pays: without quest data the log;
// fewer than three items (InquireSameItem 2) the cannot text, no free slot the
// fail text (page 2 both, no close); else three single items deleted (the first stack each time;
// a WORD result other than 1 ends the slot), the pay step 1 saved and the reward (slot 67):
// fully paid (step 8) the achievement, status 4 again (flags 1, 1), saved, slot 62, the menu
// closed and the spots; a failed reward is logged. Then (every page but the early ends) the menu
// is closed and the spots updated (page 2: twice each). The binary returns void: eax is the last
// call's result here (0 where it ends on a test).
template <class TQuest>
INT_PTR CQArchemy<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax not set
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    pPlayer->GetQuestData(m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkProgress,
                                     (DWORD_PTR)&m_apszAnswer[1], 2, dwHandler, 0, 0);
        }
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8)
        {
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 2;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            if (CanPayQuest(pPlayer) != 1)
            {
                pMenu->m_dwPage = 2;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
        }
        else if (pPlayer->GetQuestStatus(m_dwID) != 2)
        {
            return 0;
        }
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkNoReward,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                                  (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
                if (pPlayer->GetQuestData(m_dwID))
                    pPlayer->SaveQuestNow(m_dwID);
            }
            return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (pMenu->m_dwPage == 2)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (pMenu->m_dwPage == 3)
    {
        sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
        if (!pPayData)
        {
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            if ((unsigned int)pPlayer->InquireSameItem(0, (DWORD_PTR)TQuest::s_pszItem, 2, 0,
                                                       1) < (unsigned int)ITEM_COUNT)
            {
                pMenu->m_dwPage = 2;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            DWORD dwResult = 0;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
            {
                pMenu->m_dwPage = 2;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            for (int i = 0; i < ITEM_COUNT; ++i)
            {
                int nSlot = pPlayer->InquireSameItem(0, (DWORD_PTR)TQuest::s_pszItem, 0, 0, 1);
                pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
                if ((WORD)dwResult != 1)
                    return 0;   // eax: the compare's leftover (not the result)
            }
            pPayData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (GiveReward(pPlayer, pNPC))
            {
                if (pPayData->m_byPayStep == 8)
                {
                    pPlayer->AddQuestAchievementCount(m_dwID);
                    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
                    pPlayer->SaveQuestNow(m_dwID);
                    CloseQuest(pPlayer);
                    pPlayer->TerminateMenu();
                    UpdateSpots(pPlayer, pNPC);
                }
            }
            else
            {
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
        }
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}

// sub_9108B0 (slot 63, folded): CBasicQuest::DropGatherQuest (QNO_RM_ARCHEMY_8.cpp).
template <class TQuest>
INT_PTR CQArchemy<TQuest>::DropQuest(IGObj* pPlayer, int nArg)
{
    return DropGatherQuest(pPlayer, nArg);
}
