#include "SR_GameServer/Quest/QTUTORIAL2_CH_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"               // RefObjCommon
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindRefObj
#include "SR_GameServer/Game.h"                    // CGame::FindObjectByID
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GameServerExtern.h"        // Util_StrCmpNoCase, GetSingleton_CGameReferenceData
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QTUTORIAL2_CH_1.cpp: the quest objects of this .obj and CQTUTORIAL2_CH_1's slots (chunk 125;
// slots 61 / 62 / 63 are in QTUTORIAL2_EU_1.cpp).

namespace
{
const char* const s_pszCH1Contents = "SN_CON_QTUTORIAL2_CH_1";

inline sBasicQuestData* CH1QuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline sBasicQuestHandlers* CH1Handlers(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(dwQuestID);
}

inline int ShowCH1Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                       const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The country of the player's reference object (the hash lookup CReferenceData::FindRefObj the
// binary inlines in vf22, the call in vf70). A missing row counts as another country (0xFF).
inline BYTE PlayerCountry(IGObj* pPlayer)
{
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    const RefObjCommon* pRef = pRefData->FindRefObj((int)pPlayer->GetRefObjID());
    return pRef ? pRef->Country : 0xFF;
}
}  // namespace

// vf55 (0x87C590). The stores in the binary's order.
int CQTUTORIAL2_CH_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_GENARAL";
    m_pNPCList->m_apszNPC[1] = "NPC_CH_SOLDIER_SO1";
    m_vecNPC2.push_back(std::string("NPC_CH_SOLDIER_SO1"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)s_pszCH1Contents;
    pMission->m_dw15 = (DWORD_PTR)"NPC_CH_SOLDIER_SO1";
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_CH_1_05";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_CH_1_08";
    pMission->m_dw11 = 1;
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_GENARAL_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CH_SOLDIER_SO1_QS";
    m_pszTalkProgress = "SN_TALK_QTUTORIAL2_CH_1_01";
    m_pszTalkAccept = "SN_TALK_QTUTORIAL2_CH_1_03";
    m_pszTalkNoReward = "SN_TALK_QTUTORIAL2_CH_1_04";
    m_pszTalkCannot = "SN_TALK_QTUTORIAL2_CH_1_07";
    // the second answer ("SN_TALK_COMMON_ACCEPT") replaced
    m_apszAnswer[1] = "SN_TALK_QTUTORIAL2_CH_1_02";
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 300;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}

// vf58 (0x87C7E0; group Q055 with CQTUTORIAL2_EU_1's 0x882B50)
int CQTUTORIAL2_CH_1::ResumeQuest(IGObj* pPlayer)
{
    return ResumeTutorial(pPlayer, s_pszCH1Contents);
}

// The Q055 body: the event 38 handler, CBasicQuest::ResumeQuest, the contents with a reward.
int CQTUTORIAL2_CH_1::ResumeTutorial(IGObj* pPlayer, const char* pszContents)
{
    sBasicQuestHandlers* pHandlers = CH1Handlers(pPlayer, m_dwID);
    pHandlers->m_dwEvent38 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 38);
    int nResult = CBasicQuest::ResumeQuest(pPlayer);
    if (HasReward(pPlayer))
        pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)pszContents, 1, 1, 0, 0,
                                           0, 2);
    return nResult;
}

// vf49 (0x87CC00, event 38; group Q056 with CQTUTORIAL2_EU_1's 0x883900).
INT_PTR CQTUTORIAL2_CH_1::OnEvent38(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return OnTutorialObject(pPlayer, pOther, s_pszCH1Contents);
}

// The Q056 body. eax: the object (NULL / not ready), the type test, the quest data or the
// contents call.
INT_PTR CQTUTORIAL2_CH_1::OnTutorialObject(IGObj* pPlayer, IGObj* pOther, const char* pszContents)
{
    CGObjChar* pObj = CGame::FindObjectByID((DWORD)(DWORD_PTR)pOther);
    if (!m_bReady || !pObj)
        return (INT_PTR)pObj;
    WORD wTypeID;
    wTypeID = *pObj->GetTID(&wTypeID);
    int nResult = TypeID_Is1_2_2(&wTypeID);
    if (!nResult)
        return nResult;
    sBasicQuestData* pData = CH1QuestData(pPlayer, m_dwID);
    if (!pData)
        return 0;
    pData->m_byMissionMask = 1;
    pData->m_w0A = 1;
    pData->m_byRewardKey = 1;
    pPlayer->SaveQuestNow(m_dwID);
    return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)pszContents, 1, 1, 0,
                                              0, 0, 2);
}

// vf70 (0x87C860)
INT_PTR CQTUTORIAL2_CH_1::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;
    if (PlayerCountry(pPlayer))
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    return UpdateTutorialSpots(pPlayer, pNPC);
}

// vf22 (0x87CCA0; pNPC, event, the answer kind, player). As CQTUTORIAL2_CH_2::OnEvent01, with
// the country check first (another country: "SN_TALK_QTUTORIAL2_CH_0_01", or for an answer the
// menu closed and the spots) and the base accept: the mission items given (slots 84 / 83,
// result 2 ends the talk), then the quest data and the start.
INT_PTR CQTUTORIAL2_CH_1::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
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
    sBasicQuestData* pData = CH1QuestData(pPlayer, m_dwID);
    if (PlayerCountry(pPlayer))
    {
        if (nKind)
        {
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        return ShowCH1Menu(pPlayer, m_dwID, "SN_TALK_QTUTORIAL2_CH_0_01", &m_apszAnswer[0], 1,
                           dwHandler);
    }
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
                return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1, dwHandler);
            BYTE byKinds = GetMissionKinds(pPlayer);
            BYTE byDeliver = byKinds & 1;
            if ((byKinds & 1) || (byKinds & 0xA))
            {
                BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)m_adwNPCHandler01[0],
                                                 byKinds);
                if (byResult == 1)
                {
                    if (byDeliver && m_pszChatDeliver)
                        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
                }
                else if (byResult == 2)
                {
                    return 2;   // eax: slot 83's result
                }
            }
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 3)
        {
            sBasicQuestData* pPayData = CH1QuestData(pPlayer, m_dwID);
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
            return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1 && pPlayer->GetQuestAchievementCount(m_dwID))
            return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
        return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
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
                ShowCH1Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
                pMenu->m_dwPage = 3;
                // eax: the menu context the page was stored through
                return (INT_PTR)pMenu;
            }
            pMenu->m_dwPage = 0;
            return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 0;
        return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return ShowCH1Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// vf85 (0x87D480; pNPC, event, kind, player; CQTUTORIAL2_EU_1's 0x884210 is the same shape).
int CQTUTORIAL2_CH_1::OnMissionTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    static const sTutorialTalk s_talk = {"QTUTORIAL2_CH_1", "QTUTORIAL2_CH_2",
                                         "SN_TALK_QTUTORIAL2_CH_2_01", "SN_TALK_QTUTORIAL2_CH_2_02"};
    return TalkTutorialMissions(pNPC, nKind, pPlayer, s_talk);
}

// The vf85 body. 0 when the NPC is not one of the quest's or a mission took the talk; 1 when no
// dialog mission of the NPC exists.
int CQTUTORIAL2_CH_1::TalkTutorialMissions(IGObj* pNPC, int nKind, IGObj* pPlayer,
                                           const sTutorialTalk& talk)
{
    sQuestMenuContext* pMenu = (sQuestMenuContext*)pPlayer->GetMenuContext();
    sBasicQuestData* pData = CH1QuestData(pPlayer, m_dwID);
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
        if (pPlayer->GetQuestStatus(dwQuestID) != 4 &&
            TalkDialogMission(pPlayer, pMission, pHandler, pNPC, nKind))
        {
            if (pMission->m_by6A == 1)
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (PayQuest(pPlayer, pNPC, 1))
                {
                    const char* pszAccept = "SN_TALK_COMMON_ACCEPT";
                    pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
                    pPlayer->ShowMenu(0, 4, (DWORD_PTR)talk.pszPaidTalk,
                                      (DWORD_PTR)&pszAccept, 1, pMission->m_dw19, 0, 0);
                    return 0;
                }
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                return 0;
            }
            pData->m_bStarted = 1;
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            CheckComplete(pPlayer, 0, 1, NULL, 0);
            return 0;
        }
        if (pPlayer->GetQuestAchievementCountByName((DWORD_PTR)talk.pszQuest) != 1 ||
            pPlayer->GetQuestStatusByName((DWORD_PTR)talk.pszNextQuest) != 4 || nKind == 1)
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 10 || dwPage == 9 || dwPage == 40)
                return 0;
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            return 0;
        }
        if (pPlayer->GetRecvQuestCount() >= 0x21)
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_MAXQUEST", 1, 0);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
            return 0;
        }
        DWORD dwQuest2 = g_pEventGameServer->GetQuestIDByCodeName(talk.pszNextQuest);
        if (pPlayer->PrepareQuestData(dwQuest2, 0, 0) == 1)
            pPlayer->RaiseEvent(dwQuest2, 5, 0, (DWORD_PTR)pPlayer);
        pPlayer->OffsetGold((__int64)1000, 1, 1, 1);
        ShowCH1Menu(pPlayer, m_dwID, talk.pszNextTalk, &m_apszAnswer[0], 1,
                    m_adwNPCHandler01[nNPC]);
        return 0;
    }
    return 1;
}

// sub_87C520 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_CH_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_CH_1, g_QTUTORIAL2_CH_1, "QTUTORIAL2_CH_1")

// ---------------------------------------------------------------------------------------------
// sub_87D910 (C134): the pages of a dialog mission (6) of the NPC (checked in the asm; CQTUTORIAL2_CH_3::
// TalkDialogMission without the quest: the mission without pages opens with REWARD at once).
// The game server is the mission head's +00; the open / reward pages go out with quest ID 0,
// the "not yet" page (the bit not set or m_w0A not 1) with the mission's quest. Page 10 marks
// the mission done (m_dw6B: the data 2, the bit cleared, saved, the contents): TRUE.
int CQTUTORIAL2_CH_1::TalkDialogMission(IGObj* pPlayer, sQuestMission6* pMission,
                                CMissionBase* pHandler, IGObj* pNPC, int nKind)
{
    Quest::CGameServer* pServer = pMission->GetServer();
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(pMission->m_dw04);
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
    const char* pszOK = "SN_TALK_COMMON_OK";
    if (nKind == 0)
    {
        if (!((BYTE)(1 << pMission->m_by08) & pData->m_byMissionMask) || pData->m_w0A != 1)
        {
            pMenu->m_dwPage = 9;
            pPlayer->ShowMenu(pMission->m_dw04, 4, pMission->m_adw1E[1], (DWORD_PTR)&pszOK, 1,
                              pMission->m_dw19, 0, 0);
            return 0;
        }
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
