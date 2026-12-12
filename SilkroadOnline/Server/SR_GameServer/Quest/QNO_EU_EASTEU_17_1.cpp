#include "SR_GameServer/Quest/QNO_EU_EASTEU_17_1.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // CatchRaiseOnce, CatchTimerTick, CatchOnEvent25

// QNO_EU_EASTEU_17_1.cpp: the quest objects of this .obj (C131: CQNO_EU_EASTEU_17_1's slots).

// sub_8B0F30 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_17_1", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_17_1, g_QNO_EU_EASTEU_17_1, "QNO_EU_EASTEU_17_1")

namespace
{
const char* const s_pszEast17Item = "ITEM_QNO_EU_EASTEU_17_1_01";
const char* const s_pszEast17COS = "MOB_QT_01_SIREN_CLON_COS";

inline void SendEast17Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}
}  // namespace

// vf55 (0x8B0FA0). The stores in the binary's order.
int CQNO_EU_EASTEU_17_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_17"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 18;
    m_pCondition->m_nMinLevel = 7;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_adw19[0] = 1;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_EU_WITCH";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_17_1";
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszEast17Item;
    pMission->m_dw6D = 50;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_17_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_17_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_17_1_03";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_17_1_06";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_17_1_04";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_17_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_17_1_08";
    int nResult = LoadReward(m_dwID, 0);
    if (!nResult)
        return nResult;
    return SetCatchMonster(s_pszEast17COS, 15) != 0;
}

// vf32 (0x8B1250; event 14, group Q075).
INT_PTR CQNO_EU_EASTEU_17_1::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/,
                                       IGObj* /*pOther*/)
{
    return QuestScript::CatchTimerTick(this, pPlayer, "SN_TALK_QNO_EU_EASTEU_17_1_09",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_16",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_17");
}

// vf39 (0x8B13E0; event 25, group Q038).
int CQNO_EU_EASTEU_17_1::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::CatchOnEvent25(this, pPlayer, pOther, s_pszEast17COS,
                                       "SN_TALK_QNO_EU_EASTEU_17_1_10",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_11");
}

// vf22 (0x8B15A0; pNPC, event, the answer kind, player): CQNO_EU_EASTEU_11_1's body (C131
// diff: only the texts, and FindEmptySlotNum in place of CanPayQuest before the reward
// window). The single NPC's handler is m_adwNPCHandler01[0]; slot 83 gets that DWORD as its
// NPC argument (as CQNO_EU_EASTEU_5). A
// quest that is not ready or a kind other than 0 .. 2 returns the binary's leftover eax (0
// here). Page 20 and the status 1 / 7 / 8 path use the quest data read at the start (NULL is
// dereferenced as in the binary).
INT_PTR CQNO_EU_EASTEU_17_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (HasReward(pPlayer))
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                DWORD dwSlots = 0;
                if (pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_17_1_21",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszEast17Item, 2, (DWORD)-1) != 0)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (pData->m_w0C == (WORD)g_pEventGameServer->GetGameDay())
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_17_1_14",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_17_1_12";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_17_1_05",
                                         &pszAnswer, 1, dwHandler);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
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
                                         dwHandler);
        BYTE byKinds = GetMissionKinds(pPlayer);
        if ((byKinds & 8) && GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
            return 0;
        if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
            return 0;
        StartQuest(pPlayer);
        QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
        sBasicQuestData* pNewData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pNewData)
            return 0;
        pNewData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        return pPlayer->SaveQuestNow(m_dwID);
    }
    BOOL bPaid = FALSE;
    switch (pMenu->m_dwPage)
    {
    case 0:
    case 2:
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        break;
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
        if (!pPlayer->SearchHaveCatchMob(m_pCatchMonster->m_dwRefObjID))
        {
            // The menu stays.
            g_pEventGameServer->Log(0x2000000,
                                    "fail pay quest. because don`t have Catch Mob : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            return 0;
        }
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (PayQuest(pPlayer, pNPC, 1))
        {
            pPlayer->DeleteCatchCOS(m_pCatchMonster->m_dwRefObjID);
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
        if (GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8) == 2)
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
    {
        DWORD dwSlot = 0;
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
        {
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_17_1_21",
                                         &m_apszAnswer[0], 1, dwHandler);
        }
        GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8);
        pData->m_w0C = (WORD)g_pEventGameServer->GetGameDay();
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        SendEast17Message(pPlayer, "SN_TALK_COMMON_END");
    return UpdateSpots(pPlayer, pNPC);
}

// vf01 (0x8B1C30; the player, the item used). retn 8.
int CQNO_EU_EASTEU_17_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    return QuestScript::CatchRaiseOnce(this, dwPlayer, dwItem, s_pszEast17Item, "MOB_EU_SIREN_CLON",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_18",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_15",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_20",
                                       "SN_TALK_QNO_EU_EASTEU_17_1_19", 30, 1, 0);
}
