#include "SR_GameServer/Quest/QTUTORIAL2_CH_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GameServerExtern.h"        // Util_StrCmpNoCase
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QTUTORIAL2_CH_2.cpp: the quest objects of this .obj and CQTUTORIAL2_CH_2's slots (chunk 125;
// slot 61 is in QTUTORIAL2_EU_2.cpp, slot 70 in QTUTORIAL2_CH_3.cpp).

namespace
{
const char* const s_pszCH2Potion = "ITEM_ETC_HP_POTION_01";

inline sBasicQuestData* CH2QuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline sBasicQuestHandlers* CH2Handlers(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
}

// IGObj::ShowMenu (kind 4) with the answers and the NPC handler.
inline int ShowCH2Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                       const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}
}  // namespace

// vf55 of CH_2 (0x87DCA0) / EU_2 (0x884780; diffed: only the texts and the country). The
// stores in the binary's order.
int CQTUTORIAL2_CH_2::SetupConfigText(const sQTutorial2Step2Text& T)
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string(T.pszPreQuest));
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_byCountry = T.byCountry;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = T.pszFirstNPC;
    m_pNPCList->m_apszNPC[1] = T.pszSecondNPC;
    m_vecNPC2.push_back(std::string(T.pszSecondNPC));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw11 = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)T.pszContents;
    pMission->m_dw15 = (DWORD_PTR)T.pszSecondNPC;
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)T.apszTalk[4];
    pMission->m_adw1E[1] = (DWORD_PTR)T.apszTalk[9];
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)T.pszFirstTitle;
    m_adwTalkMenuTitle[1] = (DWORD_PTR)T.pszSecondTitle;
    m_pszTalkProgress = T.apszTalk[1];
    m_pszTalkAccept = T.apszTalk[2];
    m_pszTalkNoReward = T.apszTalk[3];
    m_pszTalkCannot = T.apszTalk[8];
    m_pszTalkFail = T.apszTalk[7];
    return LoadReward(m_dwID, 0) != 0;
}

// sub_87DEF0 (slot 63; also CQTUTORIAL2_EU_2's)
INT_PTR CQTUTORIAL2_CH_2::DropQuest(IGObj* pPlayer, int nArg)
{
    sBasicQuestHandlers* pHandlers = CH2Handlers(pPlayer, m_dwID);
    if (m_bReady)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent39);
    return CBasicQuest::DropQuest(pPlayer, nArg);
}

// sub_87DF40 (slot 62; also CQTUTORIAL2_EU_2's)
int CQTUTORIAL2_CH_2::CloseQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers = CH2Handlers(pPlayer, m_dwID);
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent39);
    return CBasicQuest::CloseQuest(pPlayer);
}

// vf58 of CH_2 (0x87DF80) / EU_2 (0x8849D0; only the contents text differs)
int CQTUTORIAL2_CH_2::ResumeQuestText(IGObj* pPlayer, const sQTutorial2Step2Text& T)
{
    sBasicQuestHandlers* pHandlers = CH2Handlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent39 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 39);
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    if (HasReward(pPlayer))
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)T.pszContents, 1, 1, 0, 0,
                                           0, 2);
    return nResult;
}

// vf50 of CH_2 (0x87E000) / EU_2 (0x884A90; only the NPC and the contents differ) (event 39: player = pPlayer, the item = pItem). eax without the potion:
// CompareStringA - 2; without quest data: 0.
INT_PTR CQTUTORIAL2_CH_2::OnEvent39Text(IGObj* pPlayer, IGObj* pItem, const sQTutorial2Step2Text& T)
{
    const char* pszCode = pItem->GetCodeName();
    int nPotionLen = lstrlenA(s_pszCH2Potion);
    int nCodeLen = lstrlenA(pszCode);
    int nResult = CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszCode, nCodeLen,
                                 s_pszCH2Potion, nPotionLen) -
                  CSTR_EQUAL;
    if (nResult)
        return nResult;
    sBasicQuestData* pData = CH2QuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    DWORD dwRefObjID = g_pEventGameServer->GetRefObjIDByCodeName(T.pszSecondNPC);
    CGObjChar* pNPC = g_pEventGameServer->FindObject(dwRefObjID);
    pData->m_byMissionMask = 1;
    pData->m_w0A = 1;
    pData->m_byRewardKey = 1;
    pPlayer->SaveQuestNow(m_dwID);
    pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)T.pszContents, 1, 1, 0, 0,
                                       0, 0);
    return UpdateSpots(pPlayer, (IGObj*)pNPC);
}

// sub_87E0E0 (slot 22; also CQTUTORIAL2_EU_2's; pNPC, event, the answer kind, player). As
// CQTUTORIAL2_CH_3::OnEvent01: the accept (page 1, answer 5) gives 1000 gold
// (OffsetGold(1000, 1, 1, 1)) before the quest data; a kind other than 0 .. 2 returns the
// caller's eax in the binary (0 here).
INT_PTR CQTUTORIAL2_CH_2::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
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
    sBasicQuestData* pData = CH2QuestData(pPlayer, m_dwID);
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
                return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1, dwHandler);
            pPlayer->OffsetGold((__int64)1000, 1, 1, 1);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 3)
        {
            sBasicQuestData* pPayData = CH2QuestData(pPlayer, m_dwID);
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
            return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
        return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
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
                ShowCH2Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
                pMenu->m_dwPage = 3;
                // eax: the menu context the page was stored through
                return (INT_PTR)pMenu;
            }
            pMenu->m_dwPage = 0;
            return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 0;
        return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return ShowCH2Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// vf85 of CH_2 (0x87E6F0) / EU_2 (0x884B70; diffed: only the texts differ; pNPC, event, kind, player). 0 when the NPC is not one of the quest's or a
// mission took the talk; 1 when no dialog mission of the NPC exists.
int CQTUTORIAL2_CH_2::OnMissionTalkText(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer,
                                         const sQTutorial2Step2Text& T)
{
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = CH2QuestData(pPlayer, m_dwID);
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
            !TalkDialogMission(pPlayer, pMission, this, pHandler, pNPC, nKind))
        {
            if (pPlayer->GetQuestAchievementCountByName((DWORD_PTR)T.pszCodeName) == 1 &&
                pPlayer->GetQuestStatusByName((DWORD_PTR)T.pszNextQuest) == 4 && nKind != 1)
            {
                if (pPlayer->GetRecvQuestCount() >= 0x21)
                {
                    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_MAXQUEST", 1, 0);
                }
                else
                {
                    DWORD dwQuest3 = g_pEventGameServer->GetQuestIDByCodeName(T.pszNextQuest);
                    BOOL bNotPage9 = pMenu->m_dwPage != 9;
                    DWORD dwResult = 0;
                    // the dry run of the necklace (test flag 1)
                    pPlayer->AddItem_EXT(0, T.pszNecklace, 1, &dwResult, 0, 0, 1, 0, 0, 1, 0,
                                         0);
                    if ((WORD)dwResult == 1)
                    {
                        pPlayer->AddItem_EXT(0, T.pszNecklace, 1, &dwResult, 0, 0, 0, 0, 0, 1,
                                             0, 0);
                        if (pPlayer->PrepareQuestData(dwQuest3, 0, 0) == 1)
                            pPlayer->RaiseEvent(dwQuest3, 5, 0, (DWORD_PTR)pPlayer);
                        ShowCH2Menu(pPlayer, m_dwID, T.apszNextTalk[2], &m_apszAnswer[0], 1,
                                    m_adwNPCHandler01[nNPC]);
                    }
                    else
                    {
                        ShowCH2Menu(pPlayer, m_dwID, T.apszNextTalk[6], &m_apszAnswer[0], 1,
                                    m_adwNPCHandler01[nNPC]);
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
                int nPotion = pPlayer->InquireSameItem(0, (DWORD_PTR)s_pszCH2Potion, 0,
                                                       (DWORD)-1, 1);
                DWORD dwResult = 0;
                pPlayer->DelItem_EXT(0, (DWORD)nPotion, 1, (DWORD_PTR)&dwResult, 0, 0);
                pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                pPlayer->ShowMenu(0, 4, (DWORD_PTR)T.apszNextTalk[1],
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

// The texts of the quest (sQTutorial2Step2Text).
const sQTutorial2Step2Text CQTUTORIAL2_CH_2::s_Text =
{
    "QTUTORIAL2_CH_2",
    "QTUTORIAL2_CH_1",
    "QTUTORIAL2_CH_3",
    "ITEM_CH_NECKLACE_01_A",
    "SN_CON_QTUTORIAL2_CH_2",
    "NPC_CH_SOLDIER_SO1",
    "NPC_CH_ACCESSORY",
    "SN_NPC_CH_SOLDIER_SO1_QS",
    "SN_NPC_CH_ACCESSORY_QS",
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_2_01",
        "SN_TALK_QTUTORIAL2_CH_2_02",
        "SN_TALK_QTUTORIAL2_CH_2_03",
        "SN_TALK_QTUTORIAL2_CH_2_04",
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_CH_2_07",
        "SN_TALK_QTUTORIAL2_CH_2_08",
        "SN_TALK_QTUTORIAL2_CH_2_09",
    },
    {
        NULL,
        "SN_TALK_QTUTORIAL2_CH_3_01",
        "SN_TALK_QTUTORIAL2_CH_3_02",
        NULL,
        NULL,
        NULL,
        "SN_TALK_QTUTORIAL2_CH_3_06",
    },
    0,
};

// vf55 (0x87DCA0)
int CQTUTORIAL2_CH_2::SetupConfig()
{
    return SetupConfigText(s_Text);
}

// vf58 (0x87DF80)
int CQTUTORIAL2_CH_2::ResumeQuest(IGObj* pPlayer)
{
    return ResumeQuestText(pPlayer, s_Text);
}

// vf50 (0x87E000)
INT_PTR CQTUTORIAL2_CH_2::OnEvent39(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pItem)
{
    return OnEvent39Text(pPlayer, pItem, s_Text);
}

// vf85 (0x87E6F0)
int CQTUTORIAL2_CH_2::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return OnMissionTalkText(pNPC, nEvent, nKind, pPlayer, s_Text);
}

// sub_87DC30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_2, g_QTUTORIAL2_CH_2, "QTUTORIAL2_CH_2")
