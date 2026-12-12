// QMeetrocEct.inl: the members of CQMeetrocEct<TQuest> (QMeetrocEct.h), included by
// QNO_RM_MEETROC_ECT_1.cpp and QNO_RM_MEETROC_ECT_3.cpp, which instantiate it for their class
// (C136). The addresses are in QMeetrocEct.h.

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// vf22 (pNPC, event, the answer kind, player; from the asm: IDA lost the arguments). Handler 0
// for every page; the quest data is asked first (not read). Kind 0: status 4 the progress page
// 1 (accept / deny); running (1 / 7 / 8): fewer than s_nItemCount items (InquireSameItem 2
// with 0) the cannot text, no inventory room (slot 66) the fail text (page 2 both), else (and
// at status 2) the reward window (page 3). Kind 1: the menu closed and the spots. Kind 2,
// status 4: page 1 (page 2 then) answer 5 prepares and starts the quest with the accept text
// and saves it when the quest data exists (another answer: the no-reward text); page 2 closes.
// Kind 2 otherwise: page 2 closes; page 3 pays: without quest data the log; no
// free slot the fail text (page 2); else s_nItemCount single items deleted (the first stack
// each time; a WORD result other than 1 ends the slot), the pay step 1 saved and the reward
// (slot 67): fully paid (step 8) the achievement, status 4 again (flags 1, 1), saved, slot 62,
// the menu closed and the spots; a failed reward is logged. The binary returns void: eax is
// the last call's result here (0 where it ends on a test).
template <class TQuest>
INT_PTR CQMeetrocEct<TQuest>::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if ((unsigned int)pPlayer->InquireSameItem(0, (DWORD_PTR)TQuest::s_pszItem, 2, 0, 1) <
                (unsigned int)TQuest::s_nItemCount)
            {
                pMenu->m_dwPage = 2;
                return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkCannot,
                                         (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
            }
            if (!CanPayQuest(pPlayer))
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
    {
        pPlayer->TerminateMenu();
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
        DWORD dwResponse = pMenu->m_dwResponse;
        pMenu->m_dwPage = 2;
        if (dwResponse != 5)
            return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkNoReward,
                                     (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        INT_PTR nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkAccept,
                          (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
        nResult = pPlayer->GetQuestData(m_dwID);
        if (!nResult)
            return nResult;
        return pPlayer->SaveQuestNow(m_dwID);
    }
    if (pMenu->m_dwPage == 2)
    {
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    if (pMenu->m_dwPage != 3)
        return 0;
    sBasicQuestData* pPayData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pPayData)
    {
        g_pEventGameServer->Log(0x2000000,
                                "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        return 0;   // the binary returns Log's eax (void)
    }
    DWORD dwResult = 0;
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
    {
        pMenu->m_dwPage = 2;
        return pPlayer->ShowMenu(m_dwID, 4, (DWORD_PTR)m_pszTalkFail,
                                 (DWORD_PTR)&m_apszAnswer[0], 1, dwHandler, 0, 0);
    }
    for (int i = 0; i < TQuest::s_nItemCount; ++i)
    {
        int nSlot = pPlayer->InquireSameItem(0, (DWORD_PTR)TQuest::s_pszItem, 0, 0, 1);
        pPlayer->DelItem_EXT(0, (DWORD)nSlot, 1, (DWORD_PTR)&dwResult, 0, 0);
        if ((WORD)dwResult != 1)
            return 0;   // eax: the compare's leftover (not the result)
    }
    pPayData->m_byPayStep = 1;
    pPlayer->SaveQuestNow(m_dwID);
    if (!GiveReward(pPlayer, pNPC))
    {
        g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", m_strCodeName.c_str(),
                                m_dwID, pPlayer->GetCharName());
        return 0;   // the binary returns Log's eax (void)
    }
    if (pPayData->m_byPayStep != 8)
        return 0;   // eax: the compare's leftover
    pPlayer->AddQuestAchievementCount(m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    CloseQuest(pPlayer);
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}

// sub_9108B0 (slot 63, folded): CBasicQuest::DropGatherQuest (QNO_RM_ARCHEMY_8.cpp).
template <class TQuest>
INT_PTR CQMeetrocEct<TQuest>::DropQuest(IGObj* pPlayer, int nArg)
{
    return DropGatherQuest(pPlayer, nArg);
}
