#include "SR_GameServer/Quest/QNO_RM_MEETROC_6.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::UpdateKindContents

// QNO_RM_MEETROC_6.cpp: the quest object of this .obj (0x90C2B0 .. 0x90D660) and
// CQNO_RM_MEETROC_6's slots (chunk 125).

namespace
{
const char* const s_pszMeetroc6Item2 = "ITEM_QNO_RM_MEETROC_6_02";
const char* const s_pszMeetroc6Item3 = "ITEM_QNO_RM_MEETROC_6_03";
const char* const s_pszMeetroc6Chief = "NPC_RM_VILLAGECHIEF";

// The kill mask of the seven clones (sBasicQuestData::m_w06).
const WORD MEETROC6_ALL_KILLED = 0x7F;

// A kill mission of the setup (operator new(0x152), the inlined constructor, then the values).
void AddMeetroc6Kill(CBasicQuest* pQuest, BYTE byIndex, const char* pszContents,
                     const char* pszMonster)
{
    sQuestMission2* pMission = new sQuestMission2;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = pQuest->m_dwID;
    pMission->m_by08 = byIndex;
    pMission->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pMission->m_dw0D = (DWORD_PTR)pszContents;
    pMission->m_nMonsterCount = 1;
    pMission->m_adwMonster[0] = (DWORD_PTR)pszMonster;
    pMission->m_dw149 = 1;
    pMission->m_by14D = 0;
    pQuest->m_vecMission.push_back(pMission);
}
}  // namespace

// vf55 (0x90C370). The stores in the binary's order.
int CQNO_RM_MEETROC_6::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecAnyPreQuest.push_back(std::string("QNO_RM_MEETROC_2"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 4;
    m_pCondition->m_dwPartyLevel = 100;
    m_pCondition->m_nMinLevel = 80;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = s_pszMeetroc6Chief;
    m_vecNPC2.push_back(std::string(s_pszMeetroc6Chief));
    m_dw484 = 8;
    AddMeetroc6Kill(this, 0, "SN_CON_QNO_RM_MEETROC_6_01", "MOB_QT_01_ROCKY_CLON2");
    AddMeetroc6Kill(this, 1, "SN_CON_QNO_RM_MEETROC_6_02", "MOB_QT_02_ROCKY_CLON2");
    AddMeetroc6Kill(this, 2, "SN_CON_QNO_RM_MEETROC_6_03", "MOB_QT_03_ROCKY_CLON2");
    AddMeetroc6Kill(this, 3, "SN_CON_QNO_RM_MEETROC_6_04", "MOB_QT_04_ROCKY_CLON2");
    AddMeetroc6Kill(this, 4, "SN_CON_QNO_RM_MEETROC_6_05", "MOB_QT_05_ROCKY_CLON2");
    AddMeetroc6Kill(this, 5, "SN_CON_QNO_RM_MEETROC_6_06", "MOB_QT_06_ROCKY_CLON2");
    AddMeetroc6Kill(this, 6, "SN_CON_QNO_RM_MEETROC_6_07", "MOB_QT_07_ROCKY_CLON2");
    sQuestMission4* pGather = new sQuestMission4;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 7;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    // The contents string of the gather mission is the seventh kill's (as in the binary).
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_RM_MEETROC_6_07";
    pGather->m_adw19[0] = 1;
    pGather->m_dw15 = (DWORD_PTR)s_pszMeetroc6Chief;
    pGather->m_adw45[0] = (DWORD_PTR)s_pszMeetroc6Item3;
    pGather->m_adw19[1] = 1;
    pGather->m_dw6D = 0;
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_RM_VILLAGECHIEF_QS";
    m_pszTalkProgress = "SN_TALK_QNO_RM_MEETROC_6_01";
    m_pszTalkAccept = "SN_TALK_QNO_RM_MEETROC_6_02";
    m_pszTalkNoReward = "SN_TALK_QNO_RM_MEETROC_6_03";
    m_pszTalkCannot = "SN_TALK_QNO_RM_MEETROC_6_04";
    m_pszTalkReward = "SN_TALK_QNO_RM_MEETROC_6_05";
    m_pszTalkFail = "SN_TALK_QNO_RM_MEETROC_6_07";
    m_pszChatComplete = "SN_TALK_QNO_RM_MEETROC_6_06";
    return LoadReward(m_dwID, 7) != 0;
}

// vf24 (0x90C9D0; player, event, kind, the monster). The binary's slot returns nothing (eax:
// the party info destructor's; 0 here); without quest data 0.
INT_PTR CQNO_RM_MEETROC_6::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return 0;
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    GOBJ_PARTY_INFO info;
    if (!pPlayer->GetPartyInfo((DWORD_PTR)&info) || !(info.byFlags & 1) ||
        !(info.byFlags & 2))
        return 0;
    for (size_t i = 0; i < m_vecMissionHandler.size(); ++i)
    {
        sQuestMissionHead* pHead = m_vecMission.at(i);
        if (pHead->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMission2* pMission = (sQuestMission2*)m_vecMission.at(i);
        const char* pszMob = pMob->GetCodeName();
        const char* pszMonster = (const char*)pMission->m_adwMonster[0];
        int nMobLen = lstrlenA(pszMob);
        int nMonsterLen = lstrlenA(pszMonster);
        if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszMonster, nMonsterLen,
                           pszMob, nMobLen) == CSTR_EQUAL)
        {
            pData->m_w06 |= (WORD)(1 << pMission->m_by08);
            WORD wMask = pData->m_w06;
            pPlayer->UpdateQuestContentsString(m_dwID, pMission->m_by08, m_vecMission.at(i)->m_dw0D,
                                               1, (wMask & (1 << pMission->m_by08)) != 0, 0, 0, 2,
                                               0);
        }
        else
        {
            BOOL bDone = (pData->m_w06 & (1 << pMission->m_by08)) != 0;
            pPlayer->UpdateQuestContentsString(m_dwID, pMission->m_by08, m_vecMission.at(i)->m_dw0D,
                                               1, bDone, 0, 0, !bDone, 0);
        }
        pPlayer->SaveQuestNow(m_dwID);
    }
    if (pData->m_w06 != MEETROC6_ALL_KILLED)
        return 0;
    if (pPlayer->InquireSameItem(0, (DWORD_PTR)s_pszMeetroc6Item2, 2, (DWORD)-1, 1))
        return 0;
    if (!pPlayer->InquireSameItem(0, (DWORD_PTR)s_pszMeetroc6Item3, 2, (DWORD)-1, 1))
        return 0;
    QuestScript_RemoveItems((DWORD_PTR)s_pszMeetroc6Item3, pPlayer);
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, s_pszMeetroc6Item2, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 1)
    {
        pData->m_byRewardKey = (BYTE)pData->m_w06;
        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatComplete, 1, 0);
        SendNpcIDs2(pPlayer);
        pPlayer->UpdateQuestStatus(m_dwID, 8, 1, 1);
        pData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
    }
    else
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x2000000, "Failed to add item to player [JID: %d]",
                                pPlayer->GetJID());
    }
    return 0;
}

// The tail of vf29 / vf67 (inlined in both).
INT_PTR CQNO_RM_MEETROC_6::DropAndResetMeetroc2(IGObj* pPlayer, BOOL* pbFound)
{
    DropQuest(pPlayer, 1);
    if (m_bReady)
    {
        UpdateSpots(pPlayer, NULL);
        QuestScript_RemoveItems((DWORD_PTR)s_pszMeetroc6Item2, pPlayer);
        QuestScript_RemoveItems((DWORD_PTR)s_pszMeetroc6Item3, pPlayer);
        sQuestCondition* pCond = m_pCondition;
        if (pCond->m_nRepeatMax > 0 && pCond->m_nRepeatLeft < pCond->m_nRepeatMax)
            ++pCond->m_nRepeatLeft;
    }
    DWORD dwQuest2 = g_pEventGameServer->GetQuestIDByCodeName("QNO_RM_MEETROC_2");
    sBasicQuestData* pData2 = (sBasicQuestData*)pPlayer->GetQuestData(dwQuest2);
    if (!pData2)
    {
        *pbFound = FALSE;
        BSAssertFail();
        return 0;
    }
    *pbFound = TRUE;
    pData2->m_w0C = 0;
    pData2->m_bStarted = 0;
    pData2->m_byMissionMask = 0xFF;
    pData2->m_byRewardKey = 0;
    pPlayer->SetQuestAchievementCount(dwQuest2, 0);
    pPlayer->SaveQuestNow(dwQuest2);
    return pPlayer->RaiseEvent(dwQuest2, 8, 0, 0);
}

// vf29 (0x90CE00; event 8). 0 without quest data; the RaiseEvent result (QNO_RM_MEETROC_2's
// event 8), or the assert's without its quest data.
INT_PTR CQNO_RM_MEETROC_6::OnEvent08(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    BOOL bFound;
    return DropAndResetMeetroc2(pPlayer, &bFound);
}

// vf61 (0x90CEF0). The binary returns nothing: eax is the end pointer of m_vecMissionHandler
// after the loop, 0 without quest data, the caller's without a player (0 here).
int CQNO_RM_MEETROC_6::StartQuest(IGObj* pPlayer)
{
    if (!pPlayer)
        return 0;
    CBasicQuest::StartQuest(pPlayer);
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return 0;
    QuestScript::UpdateKindContents(pPlayer, this, QUEST_MISSION_KILL_MONSTER, pData->m_w06, TRUE,
                                    -1, 1);
    return m_vecMissionHandler.empty()
               ? 0
               : (INT_PTR)(&m_vecMissionHandler[0] + m_vecMissionHandler.size());
}

// vf58 (0x90D090)
int CQNO_RM_MEETROC_6::ResumeQuest(IGObj* pPlayer)
{
    if (!pPlayer)
        return 0;
    CBasicQuest::ResumeQuest(pPlayer);
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    if (m_vecMission.at(0)->m_dw09 == QUEST_MISSION_KILL_MONSTER)
    {
        DWORD_PTR dwHandler = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 30);
        if (dwHandler)
            pHandlers->m_dwEvent30 = dwHandler;
    }
    return 1;
}

// vf42 (0x90D140; event 30). eax: the quest status (another status), 0 without quest data,
// else the address of m_vecMissionHandler (left by the loop).
INT_PTR CQNO_RM_MEETROC_6::OnEvent30(IGObj* pPlayer, int nEvent, int nKind, IGObj* pOther)
{
    if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
    {
        BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
        if (byStatus != 8)
            return byStatus;
    }
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return 0;
    QuestScript::UpdateKindContents(pPlayer, this, QUEST_MISSION_KILL_MONSTER, pData->m_w06, FALSE,
                                    1, 1);
    return (INT_PTR)&m_vecMissionHandler;
}

// vf69 (0x90D2D0). 0 without quest data; HasReward's 0; else the SaveQuestNow result.
int CQNO_RM_MEETROC_6::CheckComplete(IGObj* pPlayer, int nArg, int bNoMission,
                                     const char* pszCodeName, INT_PTR nArg5)
{
    sBasicQuestData* pData = (sBasicQuestData*)pPlayer->GetQuestData(m_dwID);
    if (!pData)
        return 0;
    QuestScript::UpdateKindContents(pPlayer, this, QUEST_MISSION_KILL_MONSTER, pData->m_w06, FALSE,
                                    -1, 1);
    int nResult = HasReward(pPlayer);
    if (!nResult)
        return nResult;
    if (m_pszChatComplete && pPlayer->GetQuestStatus(m_dwID) != 8)
        pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatComplete, 1, 0);
    SendNpcIDs2(pPlayer);
    pPlayer->UpdateQuestStatus(m_dwID, 8, nArg == 0, 1);
    if (pData->m_by08 == 1)
        pData->m_by08 = 2;
    return pPlayer->SaveQuestNow(m_dwID);
}

// vf67 (0x90D4C0; player, NPC). 0 without the player handlers or quest data; 1 after the drop
// (0 when QNO_RM_MEETROC_2 has no quest data).
int CQNO_RM_MEETROC_6::GiveReward(IGObj* pPlayer, IGObj* pNPC)
{
    CBasicQuest::GiveReward(pPlayer, pNPC);
    sBasicQuestHandlers* pHandlers =
        (sBasicQuestHandlers*)pPlayer->GetVolatileQuestData(m_dwID);
    if (!pHandlers)
        return 0;
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent04);
    pPlayer->UnregisterEventHandler(pHandlers->m_dwEvent30);
    QuestScript_RemoveItems((DWORD_PTR)s_pszMeetroc6Item3, pPlayer);
    QuestScript_RemoveItems((DWORD_PTR)s_pszMeetroc6Item2, pPlayer);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    if (!pPlayer->GetQuestData(m_dwID))
        return 0;
    BOOL bFound;
    DropAndResetMeetroc2(pPlayer, &bFound);
    return bFound ? 1 : 0;
}

// sub_90C300 (the dynamic initializer, chunk 64; template Q001): CBasicQuest::ctor with
// "QNO_RM_MEETROC_6", then the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_RM_MEETROC_6, g_QNO_RM_MEETROC_6, "QNO_RM_MEETROC_6")
