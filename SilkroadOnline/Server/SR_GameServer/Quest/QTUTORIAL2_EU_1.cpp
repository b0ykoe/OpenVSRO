#include "SR_GameServer/Quest/QTUTORIAL2_EU_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"
#include "SR_GameServer/Quest/QTUTORIAL2_CH_1.h"     // CQTUTORIAL2_CH_1 (slots 61 .. 63, C125)

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"               // RefObjCommon
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindRefObj
#include "SR_GameServer/GameExtern.h"              // CReferenceData::FindObj
#include "SR_GameServer/GameServerExtern.h"        // Util_StrCmpNoCase, GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QTUTORIAL2_EU_1.cpp: the quest objects of this .obj, CQTUTORIAL2_EU_1's slots (C127) and the
// slots 61 / 62 / 63 CQTUTORIAL2_CH_1 shares with it (C125).

namespace
{
const char* const s_pszEU1Contents = "SN_CON_QTUTORIAL2_EU_1";

inline sBasicQuestData* EU1QuestData(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline int ShowEU1Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                       const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The country of the player's reference object (the hash lookup the binary inlines in vf22, the
// call RefData_HashFindAt108 in vf70). A missing row counts as another country (0xFF).
inline BYTE EU1PlayerCountry(IGObj* pPlayer)
{
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    const RefObjCommon* pRef = pRefData->FindRefObj((int)pPlayer->GetRefObjID());
    return pRef ? pRef->Country : 0xFF;
}

// The quest mark of one of the first NPCs (status 4): 1, or 4 below the party level.
inline INT_PTR RegisterFirstSpot(IGObj* pPlayer, DWORD dwQuestID, IGObj* pNPC, int nPartyLevel)
{
    DWORD dwKind = (int)pPlayer->GetLevel() >= nPartyLevel ? 1 : 4;
    return pPlayer->RegisterSpot_Object(dwQuestID, pNPC->GetGameID(), 1, dwKind, 1);
}
}  // namespace

// sub_8827E0 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QTUTORIAL2_EU_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQTUTORIAL2_EU_1, g_QTUTORIAL2_EU_1, "QTUTORIAL2_EU_1")

// vf55 (0x882850). The stores in the binary's order.
int CQTUTORIAL2_EU_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 0x100;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 1;
    m_pCondition->m_nMinLevel = 1;
    m_bRetryAfterDrop = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 3;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_ADVICE";
    m_pNPCList->m_apszNPC[1] = "NPC_EU_ADVICE2";
    m_pNPCList->m_apszNPC[2] = "NPC_EU_ADVICE3";
    m_vecNPC2.push_back(std::string("NPC_EU_ADVICE3"));
    m_dw484 = 1;
    sQuestMission6* pMission = new sQuestMission6;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_DIALOG;
    pMission->m_dw0D = (DWORD_PTR)s_pszEU1Contents;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_ADVICE3";
    pMission->m_by6A = 1;
    pMission->m_adw1E[0] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_EU_1_06";
    pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QTUTORIAL2_EU_1_09";
    pMission->m_dw11 = 1;
    m_vecMission.push_back(pMission);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_EU_ADVICE_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_EU_ADVICE2_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_EU_ADVICE3_QS";
    m_pszTalkProgress = "SN_TALK_QTUTORIAL2_EU_1_01";
    m_pszTalkAccept = "SN_TALK_QTUTORIAL2_EU_1_04";
    m_pszTalkNoReward = "SN_TALK_QTUTORIAL2_EU_1_05";
    m_pszTalkCannot = "SN_TALK_QTUTORIAL2_EU_1_08";
    // the second answer ("SN_TALK_COMMON_ACCEPT") replaced
    m_apszAnswer[1] = "SN_TALK_QTUTORIAL2_EU_1_03";
    m_byRewardIndexCount = 0;
    sQuestReward* pReward = new sQuestReward;
    pReward->m_nExp = 300;
    SetRewardKey(pReward);
    m_mapReward.insert(RewardMap::value_type(m_byRewardKey, pReward));
    return 1;
}

// vf58 (0x882B50; group Q055)
int CQTUTORIAL2_EU_1::ResumeQuest(IGObj* pPlayer)
{
    return ResumeTutorial(pPlayer, s_pszEU1Contents);
}

// sub_882AC0 (C125; CQTUTORIAL2_CH_1 slot 63, also CQTUTORIAL2_EU_1's): a ready quest
// unregisters the event 38 handler, then CBasicQuest::DropQuest.
INT_PTR CQTUTORIAL2_CH_1::DropQuest(IGObj* pPlayer, int nArg)
{
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    if (m_bReady)
        pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent38);
    return CBasicQuest::DropQuest(pPlayer, nArg);
}

// sub_882B10 (C125; slot 62, also CQTUTORIAL2_EU_1's)
int CQTUTORIAL2_CH_1::CloseQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent38);
    return CBasicQuest::CloseQuest(pPlayer);
}

// sub_882BD0 (C125; slot 61, also CQTUTORIAL2_EU_1's)
int CQTUTORIAL2_CH_1::StartQuest(IGObj* pPlayer)
{
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    pHandlers->m_dwEvent38 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 38);
    return CBasicQuest::StartQuest(pPlayer);
}

// vf71 (0x882C10; player, NPC or NULL, bTimerFree). CBasicQuest::CanStart's checks in the same
// order, with these differences: a talk at an NPC other than the first two (more than one NPC)
// fails; there is no daily reset of a real-time quest; the achievement limit applies without
// the flag 0x100000 test. The country lookup is inlined (a missing row asserts and reads
// NULL + 0x88, as the base). C137: the body is CBasicQuest::CanStartTutorial2 (EU_7 has the
// same code with the third NPC).
int CQTUTORIAL2_EU_1::CanStart(IGObj* pPlayer, IGObj* pNPC, int bTimerFree)
{
    return CanStartTutorial2(pPlayer, pNPC, bTimerFree, 2);
}

// C137: CQTUTORIAL2_EU_1's (0x882C10, nGivers 2) and CQTUTORIAL2_EU_7's (0x888640, nGivers 3)
// slot 71. The NPC tests run in the list's order and stop at the first match (the binary
// unrolls them).
int CBasicQuest::CanStartTutorial2(IGObj* pPlayer, IGObj* pNPC, int bTimerFree, int nGivers)
{
    sQuestNPCList* pList = m_pNPCList;
    if ((pList->m_dwFlags & 1) && pList->m_nCount > 1 && pNPC)
    {
        int nNPC = 0;
        for (; nNPC < nGivers; ++nNPC)
        {
            if (!g_pEventGameServer->CompareText(m_pNPCList->m_apszNPC[nNPC], pNPC->GetCodeName()))
                break;
        }
        if (nNPC == nGivers)
            return 0;
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 6)
        return 0;
    sQuestCondition* pCond = m_pCondition;
    if ((pCond->m_dwFlags & 1) && pPlayer->GetLevel() < pCond->m_nMinLevel)
        return 0;
    if (pCond->m_dwFlags & 2)
    {
        if (m_by2D && pPlayer->GetQuestAchievementCount(m_dwID) >= m_by2D && !m_bRepeatable)
            return 0;
        unsigned int nIndex = 0;
        std::vector<std::string>::iterator it;
        for (it = m_vecPreQuest.begin(); it != m_vecPreQuest.end(); ++it, ++nIndex)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID) < m_abPreQuestCount[nIndex])
                return 0;
        }
        for (it = m_vecFinishedQuest.begin(); it != m_vecFinishedQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID))
                return 0;
            if (pPlayer->GetQuestStatusByName((DWORD_PTR)it->c_str()) != 5)
                return 0;
        }
        for (it = m_vecNoAchievementQuest.begin(); it != m_vecNoAchievementQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestAchievementCount(dwQuestID))
                return 0;
        }
        for (it = m_vecRunningQuest.begin(); it != m_vecRunningQuest.end(); ++it)
        {
            DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
            if (pPlayer->GetQuestStatus(dwQuestID) != 1 && pPlayer->GetQuestStatus(dwQuestID) != 7 &&
                pPlayer->GetQuestStatus(dwQuestID) != 8)
                return 0;
        }
        if (!m_vecAnyPreQuest.empty())
        {
            BOOL bAny = FALSE;
            for (it = m_vecAnyPreQuest.begin(); it != m_vecAnyPreQuest.end(); ++it)
            {
                DWORD dwQuestID = g_pEventGameServer->GetQuestIDByCodeName(it->c_str());
                // BUG(GS-2461): as CBasicQuest::CanStart, the index the m_vecPreQuest loop ended at.
                if (pPlayer->GetQuestAchievementCount(dwQuestID) >= m_abPreQuestCount[nIndex])
                    bAny = TRUE;
            }
            if (!bAny)
                return 0;
        }
    }
    if (m_pCondition->m_dwFlags & 4)
    {
        std::vector<std::string>& vecAll = m_pCondition->m_vecAllItem;
        for (std::vector<std::string>::iterator it = vecAll.begin(); it != vecAll.end(); ++it)
        {
            if (!pPlayer->InquireSameItem(0, (DWORD_PTR)it->c_str(), 2, 0, 1))
                return 0;
        }
        std::vector<std::string>& vecAny = m_pCondition->m_vecAnyItem;
        BOOL bAny = FALSE;
        for (std::vector<std::string>::iterator it = vecAny.begin(); it != vecAny.end(); ++it)
        {
            if (pPlayer->InquireSameItem(0, (DWORD_PTR)it->c_str(), 2, 0, 1))
                bAny = TRUE;
        }
        if (!bAny && !vecAny.empty())
            return 0;
    }
    sQuestCondition* pFlags = m_pCondition;
    if ((pFlags->m_dwFlags & 8) && !pFlags->m_nTimeLimit)
        return 0;
    if (pFlags->m_dwFlags & 0x100)
    {
        const RefObjCommon* pRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObj(pPlayer->GetRefObjID());
        if (!pRef)
            BSAssertFail();
        BYTE byCountry = m_pCondition->m_byCountry;
        if (byCountry != 3 && byCountry != pRef->Country)
            return 0;
    }
    pFlags = m_pCondition;
    if ((pFlags->m_dwFlags & 0x200) && pFlags->m_byGender != pPlayer->GetGender())
        return 0;
    pFlags = m_pCondition;
    if (pFlags->m_dwFlags & 0x1000)
    {
        BYTE byJob = pPlayer->GetJobState();
        if (m_pCondition->m_bJobEqual)
        {
            if (m_pCondition->m_byJob != byJob)
                return 0;
        }
        else if (m_pCondition->m_byJob == byJob)
        {
            return 0;
        }
    }
    pFlags = m_pCondition;
    if (pFlags->m_dwFlags & 0x20000)
    {
        int nTimeKind = pFlags->m_nTimeKind;
        if (nTimeKind)
        {
            if (nTimeKind == 1 && g_pEventGameServer->GetGameHour() >= 4 &&
                g_pEventGameServer->GetGameHour() < 20)
                return 0;
            if (m_pCondition->m_nTimeKind == 2 && (g_pEventGameServer->GetGameHour() < 4 ||
                                                   g_pEventGameServer->GetGameHour() >= 20))
                return 0;
        }
        sQuestCondition* pCond2 = m_pCondition;
        if (pCond2->m_nRepeatMax > 0 && !pCond2->m_nRepeatLeft && !bTimerFree)
            return 0;
    }
    return 1;
}

// vf23 (0x8833F0, event 5; the player in the fourth argument). As CBasicQuest::OnEvent05
// without the accept text, and the reset's own result returned.
INT_PTR CQTUTORIAL2_EU_1::OnEvent05(IGObj* /*pObj*/, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
    {
        BSAssertFail();
        return 0;   // eax: BSAssertFail's
    }
    if (nKind == 1 || nKind == 2)
    {
        if (!pPlayer->GetQuestData(m_dwID))
        {
            BSAssertFail();
            return 0;   // eax: BSAssertFail's
        }
        pPlayer->UpdateQuestStatus(m_dwID, nKind == 1 ? 5 : 4, 0, 1);
        pPlayer->SaveQuestNow(m_dwID);
    }
    else if (nKind == 0)
    {
        StartQuest(pPlayer);
    }
    if ((GetMissionKinds(pPlayer) & 1) || (GetMissionKinds(pPlayer) & 4) ||
        (GetMissionKinds(pPlayer) & 8) || m_pCondition->m_byResetBlock == 1)
    {
        pPlayer->ResetQuestBlock();
        return 0;   // eax: ResetQuestBlock's (void in the rewrite)
    }
    // eax: the condition block the last test read
    return (INT_PTR)m_pCondition;
}

// vf70 (0x883500; player, NPC or NULL). Another country: no marks. Status 4: the first two NPCs
// get the start mark (1, or 4 below the party level) while the quest can start; another NPC
// the reward mark (3) with a reward. In progress: the first two NPCs mark 2, the third 2 / 3
// (reward). Dropped (6, no retry): back to status 4 and the first NPC's start mark.
INT_PTR CQTUTORIAL2_EU_1::UpdateSpots(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_bReady)
        return 0;   // eax: not set by the binary (the caller's)
    if (EU1PlayerCountry(pPlayer) != 1)
        return pPlayer->UnregisterSpotByQuest(m_dwID);
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (!CanStart(pPlayer, pNPC, 1) || nGrade == 4)
            return pPlayer->UnregisterSpotByQuest(m_dwID);
        IGObj* pFirst = m_apNPC[0];
        if (pFirst && pFirst == pNPC)
            return RegisterFirstSpot(pPlayer, m_dwID, pFirst, (int)m_pCondition->m_dwPartyLevel);
        IGObj* pSecond = m_apNPC[1];
        if (pSecond && pSecond == pNPC)
            return RegisterFirstSpot(pPlayer, m_dwID, pSecond, (int)m_pCondition->m_dwPartyLevel);
        if (!pNPC || pFirst == pNPC)
            return (INT_PTR)pSecond;     // eax: the second NPC (loaded for its test)
        if (!HasReward(pPlayer))
            return 0;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 3, 1);
    }
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 1)
    {
        byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 7)
            byStatus = pPlayer->GetQuestStatus(m_dwID);
    }
    if (byStatus == 1 || byStatus == 7 || byStatus == 8)
    {
        if (!pNPC)
            return byStatus;    // eax: the status read last (the high bytes are the callee's)
        BOOL bReward = HasReward(pPlayer);
        if (!g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]) ||
            !g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[1]))
            return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, 2, 1);
        int nResult = g_pEventGameServer->CompareText(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[2]);
        if (nResult)
            return nResult;
        return pPlayer->RegisterSpot_Object(m_dwID, pNPC->GetGameID(), 1, bReward ? 3 : 2, 1);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 6 && !m_bRetryAfterDrop)
    {
        pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pPlayer->SaveQuestNow(m_dwID);
        int nGrade = g_pEventGameServer->GetLevelGrade(pPlayer->GetLevel(),
                                                       (BYTE)m_pCondition->m_dwPartyLevel);
        if (CanStart(pPlayer, pNPC, 1) && nGrade != 4 && m_apNPC[0])
            return RegisterFirstSpot(pPlayer, m_dwID, m_apNPC[0], (int)m_pCondition->m_dwPartyLevel);
    }
    return pPlayer->UnregisterSpotByQuest(m_dwID);
}

// vf49 (0x883900, event 38; group Q056)
INT_PTR CQTUTORIAL2_EU_1::OnEvent38(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return OnTutorialObject(pPlayer, pOther, s_pszEU1Contents);
}

// vf22 (0x8839A0; pNPC, event, the answer kind, player). As CQTUTORIAL2_CH_1::OnEvent01 with
// these differences: the country must be 1; the accept prepares the quest data without a
// check and without StartQuest (event 5 starts it); the kind-0 progress text away from
// NPC_EU_ADVICE2 is "SN_TALK_QTUTORIAL2_EU_1_02" when the counted text is not used; only an
// NPC other than the first two pays; an unknown kind or page returns its value minus 2.
INT_PTR CQTUTORIAL2_EU_1::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;   // eax: not set by the binary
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
    sBasicQuestData* pData = EU1QuestData(pPlayer, m_dwID);
    if (EU1PlayerCountry(pPlayer) != 1)
    {
        if (nKind)
        {
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        return ShowEU1Menu(pPlayer, m_dwID, "SN_TALK_QTUTORIAL2_EU_0_01", &m_apszAnswer[0], 1,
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
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage != 1)
            {
                if (dwPage != 2)
                    return (int)(dwPage - 2);   // eax: the page minus 2 (the switch's)
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1, dwHandler);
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
            pPlayer->PrepareQuestData(m_dwID, 0, 0);
            return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        }
        BOOL bPaid = FALSE;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 3)
        {
            sBasicQuestData* pPayData = EU1QuestData(pPlayer, m_dwID);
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
            UpdateSpots(pPlayer, pNPC);
        }
        pPlayer->TerminateMenu();
        if (bPaid && m_dw48C)
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind != 0)
        return nKind - 2;   // eax: the kind minus 2 (the switch's)
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && !pCond->m_nRepeatLeft)
        {
            pMenu->m_dwPage = 2;
            return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkRepeat, &m_apszAnswer[0], 1, dwHandler);
        }
        if (m_by2E == 1 && !CheckParty(pPlayer))
        {
            pMenu->m_dwPage = 2;
            return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 1;
        if (m_pCondition->m_by1D == 1)
        {
            if (pPlayer->GetQuestAchievementCount(m_dwID))
                return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkStarted, &m_apszAnswer[1], 2, dwHandler);
            return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
        }
        if (Util_StrCmpNoCase(pNPC->GetCodeName(), "NPC_EU_ADVICE2"))
            return ShowEU1Menu(pPlayer, m_dwID, "SN_TALK_QTUTORIAL2_EU_1_02", &m_apszAnswer[1], 2,
                               dwHandler);
        return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
        pPlayer->GetQuestStatus(m_dwID) == 8)
    {
        if (HasReward(pPlayer) && Util_StrCmpNoCase(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[0]) &&
            Util_StrCmpNoCase(pNPC->GetCodeName(), m_pNPCList->m_apszNPC[1]))
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (CanPayQuest(pPlayer))
            {
                ShowEU1Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
                pMenu->m_dwPage = 3;
                // eax: the menu context the page was stored through
                return (INT_PTR)pMenu;
            }
            pMenu->m_dwPage = 0;
            return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        pMenu->m_dwPage = 0;
        return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 2)
        return byStatus;    // eax: the status (the high bytes are the callee's)
    pMenu->m_dwPage = 3;
    return ShowEU1Menu(pPlayer, m_dwID, m_pszTalkReward, &m_apszAnswer[5], 1, dwHandler);
}

// vf85 (0x884210): CQTUTORIAL2_CH_1::OnMissionTalk's shape (the dialog missions through
// CQTUTORIAL2_CH_1::TalkDialogMission, sub_87D910) with the EU quests and texts.
int CQTUTORIAL2_EU_1::OnMissionTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    static const sTutorialTalk s_talk = {"QTUTORIAL2_EU_1", "QTUTORIAL2_EU_2",
                                         "SN_TALK_QTUTORIAL2_EU_2_01", "SN_TALK_QTUTORIAL2_EU_2_02"};
    return TalkTutorialMissions(pNPC, nKind, pPlayer, s_talk);
}
