#include "SR_GameServer/Quest/QNO_RM_OLDWOMAN_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"                  // CGObjPC
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext

// QNO_RM_OLDWOMAN_2.cpp: the quest objects of this .obj and CQNO_RM_OLDWOMAN_2's slots (C127).

// sub_89DD10 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_RM_OLDWOMAN_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_OLDWOMAN_2, g_QNO_RM_OLDWOMAN_2, "QNO_RM_OLDWOMAN_2")

namespace
{
const char* const s_pszOldwoman2NPC = "NPC_RM_VILLAGECHIEF";

// The seconds of the timed choice (30 minutes).
const WORD OLDWOMAN2_TIME = 1800;

#pragma pack(push, 1)
// The time mission of the setup (kind 11; operator new(0x1E) and its inlined constructor: the
// head, +15 0, +16 0, +1A 1). BUG(GS-3751): CMissionTimeCheck reads its contents flag at +0x21
// (sQuestMission11::m_dw21), past the end of this 0x1E-byte object.
struct sOldwoman2TimeMission : public sQuestMissionHead
{
    sOldwoman2TimeMission()
        : m_by15(0), m_dwMinutes(0), m_dw1A(1)
    {
    }

    BYTE        m_by15;             // +15 0
    DWORD       m_dwMinutes;        // +16 60
    DWORD       m_dw1A;             // +1A 1
};
#pragma pack(pop)

C_ASSERT(sizeof(sOldwoman2TimeMission) == 0x1E);

inline sBasicQuestData* Oldwoman2Data(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline int ShowOldwoman2Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                             const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

// The timed choice started: the data +4 1, 1800 seconds (+0x0C), saved, the time sent.
inline void StartOldwoman2Timer(IGObj* pPlayer, DWORD dwQuestID, sBasicQuestData* pData)
{
    pData->m_byRemainTime = 1;
    pData->m_w0C = OLDWOMAN2_TIME;
    pPlayer->SaveQuestNow(dwQuestID);
    pPlayer->UpdateQuestTimeLimit(dwQuestID, pData->m_w0C / 60, pData->m_w0C % 60, 0);
}
}  // namespace

// vf55 (0x89DD80). The stores in the binary's order.
int CQNO_RM_OLDWOMAN_2::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_RM_OLDWOMAN_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 89;
    m_pCondition->m_nMinLevel = 79;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = s_pszOldwoman2NPC;
    m_vecNPC2.push_back(std::string(s_pszOldwoman2NPC));
    m_dw484 = 2;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 15.0f;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_dwNPCCodeName = (DWORD_PTR)s_pszOldwoman2NPC;
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_2_01";
    pGather->m_nMonsterCount = 1;
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_RM_ROCKY";
    pGather->m_nItemNeed = 100;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_RM_OLDWOMAN_2_01";
    m_vecMission.push_back(pGather);
    sOldwoman2TimeMission* pTime = new sOldwoman2TimeMission;
    pTime->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pTime->m_dw04 = m_dwID;
    pTime->m_by08 = 0;
    pTime->m_dw09 = QUEST_MISSION_TIME_CHECK;
    pTime->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_OLDWOMAN_2_02";
    pTime->m_dwMinutes = 60;
    m_vecMission.push_back(pTime);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_FLYSHIP1_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_OLDWOMAN_2_01";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_OLDWOMAN_2_09";
    m_pszTalkReward = "SN_TALK_QNO_RM_FLYSHIP1_1_05";
    m_pszChatComplete = "SN_TALK_QNO_RM_OLDWOMAN_2_12";
    return LoadReward(m_dwID, 1) != 0;
}

// vf32 (0x89E050, event 14). The quest data is not checked for NULL. eax: the quest data, else
// the save result.
INT_PTR CQNO_RM_OLDWOMAN_2::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                      IGObj* /*pOther*/)
{
    sBasicQuestData* pData = Oldwoman2Data(pPlayer, m_dwID);
    if (pData->m_byRemainTime != 1 || pData->m_w0A)
        return (INT_PTR)pData;
    if (pData->m_w0C)
    {
        WORD wLeft = --pData->m_w0C;
        if (wLeft % 10)
            pPlayer->UpdateQuestTimeLimit(m_dwID, wLeft / 60, wLeft % 60, 0);
    }
    else
    {
        // BUG(GS-3750): the completion chat of the quest object (every player's) is switched to
        // the time-out text for good.
        m_pszChatComplete = "SN_TALK_QNO_RM_OLDWOMAN_2_13";
        pData->m_w0A = 1;
        pData->m_byMissionMask = 100;
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    }
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf03 (0x89E100). eax: the third status read when the quest is not running, 0 without quest
// data, else slot 58's.
INT_PTR CQNO_RM_OLDWOMAN_2::OnAccepted(CGObjPC* pPC)
{
    IGObj* pPlayer = pPC;
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;    // eax: the status (the high bytes are the callee's)
    }
    sBasicQuestData* pData = Oldwoman2Data(pPlayer, m_dwID);
    if (!pData)
        return 0;
    if (pData->m_byRemainTime == 1)
        pPlayer->UpdateQuestTimeLimit(m_dwID, pData->m_w0C / 60, pData->m_w0C % 60, 0);
    return ResumeQuest(pPlayer);
}

// vf24 (0x89E1A0; player, event, kind, the monster). eax: the quest data when there is none or
// the timed choice runs, else the handler vector (the loop's end test).
INT_PTR CQNO_RM_OLDWOMAN_2::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    sBasicQuestData* pData = Oldwoman2Data(pPlayer, m_dwID);
    if (!pData || pData->m_byRemainTime == 1)
        return (INT_PTR)pData;
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    BOOL bGathered = FALSE;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 == QUEST_MISSION_KILL_MONSTER)
        {
            sQuestMissionHead* pMission = m_vecMission.at(nMission);
            if ((*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            {
                CheckComplete(pPlayer, 0, 1, NULL, 0);
                UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
            }
        }
        if (m_vecMission.at(nMission)->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER && !bGathered)
        {
            if ((*it)->OnEvent(m_vecMission.at(nMission), pPlayer, nEvent, nKind, pMob))
            {
                CheckComplete(pPlayer, 0, 1, NULL, 0);
                bGathered = TRUE;
            }
        }
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf69 (0x89E3B0; player, the status flag, bNoMission, the item code name or NULL, unread).
// With a code name, the first gather mission of it with +0x245 set resets the player's key and
// the status to 1. Without bNoMission the handlers refresh the contents of the chosen missions
// (flag 1: not the gather missions after the timed choice (menu BYTE 2), not the time missions
// after the gather choice (1); else by the data +4: the gather or the time missions skipped).
// No contents string. A quest with a reward is completed as in the base. eax: 0 without quest
// data / menu, the HasReward result, else the save result.
int CQNO_RM_OLDWOMAN_2::CheckComplete(IGObj* pPlayer, int nArg, int bNoMission,
                                      const char* pszCodeName, INT_PTR /*nArg5*/)
{
    sBasicQuestData* pData = Oldwoman2Data(pPlayer, m_dwID);
    if (!pData)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    if (!pMenu)
        return 0;
    if (pszCodeName)
    {
        for (std::vector<sQuestMissionHead*>::iterator it = m_vecMission.begin();
             it != m_vecMission.end(); ++it)
        {
            sQuestMission1* pMission = (sQuestMission1*)*it;
            if (pMission->m_dw09 == QUEST_MISSION_GATHER_FROM_MONSTER &&
                !g_pEventGameServer->CompareText((const char*)pMission->m_dwItemCodeName,
                                                 pszCodeName) &&
                pMission->m_dw245)
            {
                pData->m_byRewardKey = 0;
                pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
                pPlayer->SaveQuestNow(m_dwID);
                break;
            }
        }
    }
    if (!bNoMission)
    {
        unsigned int nMission = 0;
        for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
             it != m_vecMissionHandler.end(); ++it, ++nMission)
        {
            sQuestMissionHead* pMission = m_vecMission.at(nMission);
            DWORD dwKind = pMission->m_dw09;
            BOOL bSkip;
            if ((BYTE)nArg == 1)
            {
                if (pMenu->m_by00 == 2 && dwKind == QUEST_MISSION_GATHER_FROM_MONSTER)
                    bSkip = TRUE;
                else
                    bSkip = pMenu->m_by00 == 1 && dwKind == QUEST_MISSION_TIME_CHECK;
            }
            else if (pData->m_byRemainTime == 1)
            {
                bSkip = dwKind == QUEST_MISSION_GATHER_FROM_MONSTER;
            }
            else
            {
                bSkip = dwKind == QUEST_MISSION_TIME_CHECK;
            }
            if (!bSkip)
                (*it)->UpdateContents(pMission, pPlayer, nArg, (DWORD_PTR)pszCodeName, 0);
        }
    }
    int nReward = HasReward(pPlayer);
    if (!nReward)
        return nReward;
    if (m_pszChatComplete && pPlayer->GetQuestStatus(m_dwID) != 8)
        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatComplete, 1, 0);
    SendNpcIDs2(pPlayer);
    pPlayer->UpdateQuestStatus(m_dwID, 8, (BYTE)nArg == 0, 1);
    if (pData->m_by08 == 1)
        pData->m_by08 = 2;
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf22 (0x89E670; pNPC, event, the answer kind, player). One NPC (handler 0). The accept
// writes the quest's accept text (m_pszTalkAccept, shared by every player) by the choice:
// 5 the gather ("_03", menu BYTE 1), 6 the timed choice ("_07", menu BYTE 2, page 20).
// eax: the call results; the paths the binary leaves without a call return 0.
INT_PTR CQNO_RM_OLDWOMAN_2::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = Oldwoman2Data(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
    {
        if (pMenu->m_by00 == 2)
        {
            sBasicQuestData* pTimed = Oldwoman2Data(pPlayer, m_dwID);
            if (!pTimed)
                return 0;
            if (pTimed->m_byRemainTime != 1)
                StartOldwoman2Timer(pPlayer, m_dwID, pTimed);
        }
        return UpdateSpots(pPlayer, pNPC);
    }
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            DWORD dwPage = pMenu->m_dwPage;
            if (dwPage == 2)
            {
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
            if (dwPage != 1)
                return 0;
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse == 5)
            {
                pMenu->m_by00 = 1;
                m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_2_03";
            }
            else if (dwResponse == 6)
            {
                pMenu->m_dwPage = 20;
                pMenu->m_by00 = 2;
                m_pszTalkAccept = "SN_TALK_QNO_RM_OLDWOMAN_2_07";
            }
            else
            {
                return ShowOldwoman2Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                         dwHandler);
            }
            int nPrepared = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nPrepared != 1)
                return nPrepared;
            StartQuest(pPlayer);
            return ShowOldwoman2Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1,
                                     dwHandler);
        }
        BOOL bPaid = FALSE;
        switch (pMenu->m_dwPage)
        {
        case 20:
            StartOldwoman2Timer(pPlayer, m_dwID, pData);
            // fall through: as page 0
        case 0:
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 3:
        {
            sBasicQuestData* pPayData = Oldwoman2Data(pPlayer, m_dwID);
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
    if (nKind != 0)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        pMenu->m_dwPage = 1;
        // The three answers are built on the stack (the third over the pNPC argument slot).
        const char* apszAnswer[3] = {"SN_TALK_QNO_RM_OLDWOMAN_2_02", "SN_TALK_QNO_RM_OLDWOMAN_2_06",
                                     "SN_TALK_COMMON_DENY"};
        return ShowOldwoman2Menu(pPlayer, m_dwID, m_pszTalkProgress, apszAnswer, 3, dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            pMenu->m_dwPage = 0;
            return ShowOldwoman2Menu(pPlayer, m_dwID,
                                     pData->m_byRemainTime == 1 ? "SN_TALK_QNO_RM_OLDWOMAN_2_08"
                                                                : "SN_TALK_QNO_RM_OLDWOMAN_2_04",
                                     &m_apszAnswer[0], 1, dwHandler);
        }
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (pData->m_byRemainTime == 1)
        {
            int nResult = ShowOldwoman2Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_2_15",
                                            &m_apszAnswer[5], 1, dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (!CanPayQuest(pPlayer) && m_pszTalkFail)
        {
            pMenu->m_dwPage = 0;
            return ShowOldwoman2Menu(pPlayer, m_dwID, "SN_TALK_QNO_RM_OLDWOMAN_2_05",
                                     &m_apszAnswer[0], 1, dwHandler);
        }
        int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                (DWORD_PTR)"SN_TALK_QNO_RM_OLDWOMAN_2_14",
                                                dwHandler);
        pMenu->m_dwPage = 3;
        return nResult;
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
}
