// QTutorial2Step3.inl: the members of CQTutorial2Step3<TQuest> (QTutorial2Step3.h), included by
// QTUTORIAL2_CH_3.cpp and QTUTORIAL2_EU_3.cpp, which instantiate it for their class (C130: the
// CQTUTORIAL2_CH_3 bodies of C125 / C126 with the texts of the quest; the binary has one copy
// per quest, except the folded slots 61, 62, 63 and 66). The addresses: CH_3 / EU_3 slot 22
// 0x87F930 / 0x885C40, 52 0x87F4F0 / 0x885B60, 55 0x87ED30 / 0x885500, 58 0x87F430 / 0x885AE0,
// 67 0x87EFF0 / 0x8857C0, 85 0x87FFC0 / 0x8862D0, TalkDialogMission sub_880500 / sub_886810;
// folded: 61 sub_87F4B0, 62 sub_87F3F0, 63 sub_885A90, 66 sub_87F2C0.

#include <string.h>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GameServerExtern.h"        // Util_StrCmpNoCase
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

namespace
{

inline sBasicQuestData* TutorialQuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline sBasicQuestHandlers* TutorialHandlers(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
}

// IGObj::ShowMenu (kind 4) with one or two answers and the NPC handler.
inline int ShowTutorialMenu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                            const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The item code name of reward slot nSlot, entry nIndex (sQuestReward +0x6B: 10 slots of 20
// code names).
inline const char* RewardSlotItem(const sQuestReward* pReward, int nSlot, int nIndex)
{
    return (const char*)pReward->m_aadwSlotItem[nSlot][nIndex];
}
}  // namespace

// vf67 (QTutorial2::GiveReward, QTUTORIAL2_CH_3.cpp) with the helmet of the quest.
template <class TQuest>
int CQTutorial2Step3<TQuest>::GiveReward(IGObj* pPlayer, IGObj* pNPC)
{
    return QTutorial2::GiveReward(this, pPlayer, pNPC, &TQuest::GiveHelmet);
}

// sub_87F2C0 (QTutorial2::CanPayReward, QTUTORIAL2_CH_3.cpp).
template <class TQuest>
int CQTutorial2Step3<TQuest>::CanPayQuest(IGObj* pPlayer)
{
    return QTutorial2::CanPayReward(this, pPlayer);
}

// sub_87F3F0
template <class TQuest>
int CQTutorial2Step3<TQuest>::CloseQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = TutorialHandlers(pPlayer, m_dwID);
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent12);
    return CBasicQuest::CloseQuest(pPlayer);
}

// vf58
template <class TQuest>
int CQTutorial2Step3<TQuest>::ResumeQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = TutorialHandlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent12 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 12);
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    if (HasReward(pPlayer))
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)Text().pszContents, 1, 1,
                                           0, 0, 0, 2);
    return nResult;
}

// sub_87F4B0
template <class TQuest>
int CQTutorial2Step3<TQuest>::StartQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = TutorialHandlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent12 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 12);
    return CBasicQuest::StartQuest(pPlayer);
}

// vf52 (event 12: player = pObj, the item = pOther). eax without the necklace: CompareStringA
// - 2; without quest data: 0.
template <class TQuest>
INT_PTR CQTutorial2Step3<TQuest>::OnEvent12(IGObj* pPlayer, int nEvent, int nKind, IGObj* pItem)
{
    const char* pszCode = pItem->GetCodeName();
    int nResult = CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode,
                                 lstrlenA(pszCode), Text().pszNecklace,
                                 lstrlenA(Text().pszNecklace)) -
                  CSTR_EQUAL;
    if (nResult)
        return nResult;
    sBasicQuestData* pData = TutorialQuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    DWORD dwRefObjID = g_pEventGameServer->GetRefObjIDByCodeName(Text().pszSecondNPC);
    CGObjChar* pSoldier = g_pEventGameServer->FindObject(dwRefObjID);
    pData->m_byMissionMask = 1;
    pData->m_w0A = 1;
    pData->m_byRewardKey = 1;
    pPlayer->SaveQuestNow(m_dwID);
    pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)Text().pszContents, 1, 1, 0, 0,
                                       0, 0);
    return UpdateSpots(pPlayer, pSoldier);
}

// vf22 (pNPC, event, the answer kind, player): CBasicQuest::OnEvent01's pages without the
// script function. Differences: a talk the missions keep (slot 85 returned 0) still refreshes
// the spots; the accept gives the necklace (a dry run first: without a free slot the
// "SN_TALK_QTUTORIAL2_CH_3_06" menu); the page paths refresh the spots without NPC (the
// binary passes its pay flag, 0 there) and again with the NPC; the offer has no real-time
// check; a running quest with a reward pays at an NPC other than the first one.
template <class TQuest>
INT_PTR CQTutorial2Step3<TQuest>::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    int nNPC = 0;
    for (; nNPC < m_pNPCList->m_nCount; ++nNPC)
    {
        const char* pszName = m_pNPCList->m_apszNPC[nNPC];
        const char* pszCode = pNPC->GetCodeName();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, lstrlenA(pszCode),
                           pszName, lstrlenA(pszName)) == CSTR_EQUAL)
            break;
    }
    if (m_pNPCList->m_nCount <= 0)
        nNPC = 0;
    DWORD_PTR dwHandler = m_adwNPCHandler01[nNPC];
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = TutorialQuestData(pPlayer, m_dwID);
    if (!OnMissionTalk(pNPC, nEvent, nKind, pPlayer))
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 2)
    {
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
                return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                        dwHandler);
            DWORD dwSlot = 0;
            BYTE byFree = pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot);
            DWORD dwResult = 0;
            pPlayer->AddItem_EXT(0, Text().pszNecklace, 1, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
            if (byFree < 1)
                return ShowTutorialMenu(pPlayer, m_dwID, Text().apszTalk[6],
                                        &m_apszAnswer[0], 1, dwHandler);
            pPlayer->AddItem_EXT(0, Text().pszNecklace, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 3)
        {
            sBasicQuestData* pPayData = TutorialQuestData(pPlayer, m_dwID);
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
        }
        else if (dwPage == 0 || dwPage == 2)
        {
            if (dwPage == 2 && m_pszChatDeliver)
                pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, (IGObj*)(INT_PTR)bPaid);
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
        return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
        pPlayer->GetQuestStatus(m_dwID) == 8)
    {
        if (HasReward(pPlayer) && Util_StrCmpNoCase(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]))
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (CanPayQuest(pPlayer))
            {
                ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
                pMenu->m_dwPage = 3;
                return 0;
            }
            pMenu->m_dwPage = 0;
            return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 0;
        return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return ShowTutorialMenu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// sub_880500. The game server is the mission head's +00 (CompareText through it); the menus of
// the open / reward pages go out with quest ID 0, the "not yet" page with the mission's quest.
template <class TQuest>
int CQTutorial2Step3<TQuest>::TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission,
                                        TQuest* pQuest, CMissionBase* pHandler,
                                        IGObj* pNPC, int nKind)
{
    Quest::CGameServer* pServer = (Quest::CGameServer*)pMission->m_dwQuest;
    sBasicQuestData* pData = TutorialQuestData(pPlayer, pMission->m_dw04);
    if (!pData)
        return 0;
    if (pMission->m_adw6F[3])
    {
        BOOL bFound = FALSE;
        for (int i = 0; i < 10; ++i)
        {
            const char* pszName = (const char*)pMission->m_adw6F[4 + i];
            if (pszName && !pServer->CompareText(pNPC->GetCodeName(), pszName))
                bFound = TRUE;
        }
        if (!bFound)
            return 0;
    }
    else if (pServer->CompareText(pNPC->GetCodeName(), (const char*)pMission->m_dw15))
    {
        return 0;
    }
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    if (nKind == 0)
    {
        if (!((BYTE)(1 << pMission->m_by08) & pData->m_byMissionMask) || pData->m_w0A != 1)
        {
            pMenu->m_dwPage = 9;
            const char* pszOK = "SN_TALK_COMMON_OK";
            pPlayer->ShowMenu(pMission->m_dw04, 4, pMission->m_adw1E[1], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
        pMenu->m_dwPage = 10;
        const char* pszReward = "SN_TALK_COMMON_REWARD";
        const char* const* ppszAnswer;
        if (pMission->m_by1D)
        {
            pMenu->m_dwPage = 40;
            pMenu->m_by00 = 1;
            ppszAnswer = (const char* const*)&pMission->m_adw1E[10];
        }
        else
        {
            pMenu->m_dwPage = 9;
            if (!pQuest->CanPayQuest(pPlayer))
            {
                pPlayer->ShowMenu(0, 4, (DWORD_PTR)pQuest->m_pszTalkFail,
                                  (DWORD_PTR)pQuest->m_apszAnswer, 1, pMission->m_dw19, 0, 0);
                return 0;
            }
            if (!pPlayer->GetCurArmorType(0))
            {
                pPlayer->ShowMenu(0, 4, (DWORD_PTR)Text().apszNextTalk[10],
                                  (DWORD_PTR)pQuest->m_apszAnswer, 1, pMission->m_dw19, 0, 0);
                return 0;
            }
            pMenu->m_dwPage = 10;
            ppszAnswer = &pszReward;
        }
        pPlayer->ShowMenu(0, 4, pMission->m_adw1E[0], (DWORD_PTR)ppszAnswer, 1,
                          pMission->m_dw19, 0, 0);
        return 0;
    }
    if (nKind != 2)
        return 0;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 40)
    {
        BYTE byPage = pMenu->m_by00;
        BYTE byCount = pMission->m_by1D;
        if (byPage == byCount)
        {
            pMenu->m_dwPage = 10;
            const char* pszOK = "SN_TALK_COMMON_OK";
            pPlayer->ShowMenu(0, 4, pMission->m_adw1E[byPage + 1], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
        if (byPage >= byCount)
        {
            BSAssertFail();
            return 0;
        }
        pMenu->m_by00 = byPage + 1;
        pMenu->m_dwPage = 40;
        pPlayer->ShowMenu(0, 4, pMission->m_adw1E[byPage + 1],
                          (DWORD_PTR)&pMission->m_adw1E[10 + byPage], 1, pMission->m_dw19, 0, 0);
        return 0;
    }
    if (dwPage == 10)
    {
        pMenu->m_dwPage = 20;
        if (pMission->m_dw6B)
        {
            pData->m_bStarted = 2;
            pData->m_byMissionMask &= (BYTE)~(1 << pMission->m_by08);
            pPlayer->SaveQuestNow(pMission->m_dw04);
            pHandler->UpdateContents(pMission, pPlayer, 0, 0, 0);
        }
        return 1;
    }
    pMenu->m_dwPage = 21;
    return 0;
}

// vf85 (pNPC, event, kind, player). 0 when the NPC is not one of the quest's or a mission took
// the talk; 1 when no dialog mission of the NPC exists.
template <class TQuest>
int CQTutorial2Step3<TQuest>::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = TutorialQuestData(pPlayer, m_dwID);
    if (m_pNPCList->m_nCount <= 0)
        return 0;
    int nNPC = 0;
    for (;;)
    {
        const char* pszName = m_pNPCList->m_apszNPC[nNPC];
        const char* pszCode = pNPC->GetCodeName();
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, lstrlenA(pszCode),
                           pszName, lstrlenA(pszName)) == CSTR_EQUAL)
            break;
        if (++nNPC >= m_pNPCList->m_nCount)
            return 0;
    }
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DIALOG)
            continue;
        CMissionBase* pHandler = *it;
        sQuestMission6* pMission = (sQuestMission6*)m_vecMission.at(nMission);
        if (g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                            pNPC->GetCodeName()))
            continue;
        DWORD dwQuestID = pMission->m_dw04;
        pMission->m_dw19 = m_adwNPCHandler01[pMission->m_by08 + 1];
        if (pPlayer->GetQuestStatus(dwQuestID) == 4 ||
            !TalkDialogMission(pPlayer, pMission, static_cast<TQuest*>(this), pHandler, pNPC,
                               nKind))
        {
            if (pPlayer->GetQuestAchievementCountByName(
                    (DWORD_PTR)Text().pszCodeName) == 1 &&
                pPlayer->GetQuestStatusByName((DWORD_PTR)Text().pszNextQuest) == 4 &&
                nKind != 1)
            {
                if (pPlayer->GetRecvQuestCount() >= 0x21)
                {
                    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_MAXQUEST", 1, 0);
                }
                else
                {
                    DWORD dwQuest4 = g_pEventGameServer->GetQuestIDByCodeName(Text().pszNextQuest);
                    BOOL bNotPage9 = pMenu->m_dwPage != 9;
                    DWORD dwSlot = 0;
                    if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot) >= 2)
                    {
                        // the binary writes the HP result into the slot of its menu pointer
                        DWORD dwResult = 0;
                        pPlayer->AddItem_EXT(0, "ITEM_ETC_HP_POTION_01", 20, &dwResult, 0, 0, 0, 0, 0,
                                             1, 0, 0);
                        pPlayer->AddItem_EXT(0, "ITEM_ETC_MP_POTION_01", 20, &dwSlot, 0, 0, 0, 0, 0, 1,
                                             0, 0);
                        if (pPlayer->PrepareQuestData(dwQuest4, 0, 0) == 1)
                            pPlayer->RaiseEvent(dwQuest4, 5, 0, (DWORD_PTR)pPlayer);
                        ShowTutorialMenu(pPlayer, m_dwID, Text().apszNextTalk[2],
                                         &m_apszAnswer[0], 1, m_adwNPCHandler01[nNPC]);
                    }
                    else
                    {
                        ShowTutorialMenu(pPlayer, m_dwID, Text().apszNextTalk[8],
                                         &m_apszAnswer[0], 1, m_adwNPCHandler01[nNPC]);
                        pMenu->m_dwPage = 9;
                    }
                    if (bNotPage9)
                        return 0;
                }
            }
            else
            {
                DWORD dwPage = pMenu->m_dwPage;
                if (dwPage == 10 || dwPage == 9 || dwPage == 40)
                    return 0;
            }
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            return 0;
        }
        if (pMission->m_by6A == 1)
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
            {
                const char* pszAccept = "SN_TALK_COMMON_ACCEPT";
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                pPlayer->ShowMenu(0, 4, (DWORD_PTR)Text().apszNextTalk[1],
                                  (DWORD_PTR)&pszAccept, 1, pMission->m_dw19, 0, 0);
                return 0;
            }
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", m_strCodeName.c_str(),
                                    m_dwID, pPlayer->GetCharName());
            return 0;
        }
        pData->m_bStarted = 1;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        return 0;
    }
    return 1;
}

// sub_885A90 (slot 63; its code is in the QTUTORIAL2_EU_3 .obj): a ready quest unregisters the
// player's event 12 handler, then CBasicQuest::DropQuest.
template <class TQuest>
INT_PTR CQTutorial2Step3<TQuest>::DropQuest(IGObj* pPlayer, int nArg)
{
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    if (m_bReady)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent12);
    return CBasicQuest::DropQuest(pPlayer, nArg);
}

// vf55 (C130, from CQTUTORIAL2_EU_3's 0x885500; CQTUTORIAL2_CH_3's 0x87ED30 differs only in the
// texts and the country): the start conditions (the previous step, country, level 1), the two
// NPCs (the accessory trader and the second NPC), the dialog mission at the second NPC, the
// talk texts and the reward (500 exp, slot 0: 10 newbie return scrolls).
template <class TQuest>
int CQTutorial2Step3<TQuest>::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(Text().pszPreQuest));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = Text().byCountry;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = Text().pszFirstNPC;
    m_pNPCList->m_apszNPC[1] = Text().pszSecondNPC;
    m_vecNPC2.push_back(std::string(Text().pszSecondNPC));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)Text().pszContents;
    pMission->m_dw15 = (DWORD_PTR)Text().pszSecondNPC;
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)Text().apszTalk[4];
    pMission->m_adw1E[1] = (DWORD_PTR)Text().apszTalk[8];
    pMission->m_dw11 = 1;
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)Text().pszFirstTitle;
    m_adwTalkMenuTitle[1] = (DWORD_PTR)Text().pszSecondTitle;
    m_pszTalkProgress = Text().apszTalk[1];
    m_pszTalkAccept = Text().apszTalk[2];
    m_pszTalkNoReward = Text().apszTalk[3];
    m_pszTalkCannot = Text().apszTalk[9];
    m_pszTalkFail = Text().apszTalk[7];
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 500;
    pReward->m_adw3B3[0] = 1;
    pReward->m_aadwSlotItem[0][0] = (DWORD_PTR)"ITEM_ETC_SCROLL_RETURN_NEWBIE_01";
    pReward->m_adw38B[0] = 10;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}
