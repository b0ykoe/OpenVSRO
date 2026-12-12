#include "SR_GameServer/Quest/QNO_EU_EASTEU_3.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::ShowMenu / GetMenuContext

// QNO_EU_EASTEU_3.cpp: the quest objects of this .obj and CQNO_EU_EASTEU_3's slots (C137).

// sub_8AAD20 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_EU_EASTEU_3", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_EU_EASTEU_3, g_QNO_EU_EASTEU_3, "QNO_EU_EASTEU_3")

namespace
{
const char* const s_pszEast3Gift = "ITEM_QNO_EU_EASTEU_3_02";
}

// vf55 (0x8AAD90). The stores in the binary's order; the reward (slot 95 with 0).
int CQNO_EU_EASTEU_3::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecRunningQuest.push_back(std::string("QNO_EU_EASTEU_1"));
    m_vecPreQuest.push_back(std::string("QNO_EU_EASTEU_2"));
    m_bRepeatable = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 11;
    m_pCondition->m_nMinLevel = 1;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_UNION2";
    m_vecNPC2.push_back(std::string("NPC_EU_UNION2"));
    m_dw484 = 1;
    sQuestMission1* pGather = new sQuestMission1;
    pGather->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pGather->m_afDropRatio[0] = 20.0f;
    pGather->m_dw09 = QUEST_MISSION_GATHER_FROM_MONSTER;
    pGather->m_nMonsterCount = 1;
    pGather->m_dw04 = m_dwID;
    pGather->m_by08 = 0;
    pGather->m_dwNPCCodeName = (DWORD_PTR)"NPC_EU_UNION2";
    pGather->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_3";
    pGather->m_adwMonster[0] = (DWORD_PTR)"MOB_EU_DOWB_CLON";
    pGather->m_nItemNeed = 20;
    pGather->m_dwItemCodeName = (DWORD_PTR)"ITEM_QNO_EU_EASTEU_3_01";
    m_vecMission.push_back(pGather);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_UNION2_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_3_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_3_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_3_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_3_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_3_06";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_3_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_3_08";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8AB070, from the asm; pNPC, event, the answer kind, player). One NPC (handler 0). Kind
// 0: status 4 without an achievement m_pszTalkProgress with accept / deny (page 1); after one:
// holding a _02 "_11", the same game day as the data's m_w06 "_12" (both page 2), else "_05"
// (the answer "_09", page 20); running (1 / 7 / 8): without a reward (slot 59) m_pszTalkCannot
// (page 0); else pay step 1, saved, then (slot 66) the reward window m_pszTalkReward (page 3)
// or m_pszTalkFail (page 0); status 2: the reward window (page 3). Kind 1: the spots (the menu
// stays). Kind 2, status 4: page 1 (page 2 first): the deny shows m_pszTalkNoReward, the accept
// starts the quest when PrepareQuestData gives 1 (slot 61, m_pszTalkAccept), then
// m_pszChatDeliver (not set: NULL) as an event message either way; page 2 closes the menu and
// updates the spots; page 20: with a free slot the game day into m_w06, saved, ten _02 given
// (another result asserts) and "_10", else "_06" (both page 2). Kind 2, another status: pages 0
// / 2 close the menu and update the spots first; page 3 pays (pay step 1, saved, slot 65 with
// 1; the logs of QuestScript::PayAndTakeItems); then the menu closed, COMMON_END after a pay
// (m_dw48C) and the spots. The binary keeps the quest data, then the pay flag, in the player
// argument's slot (the AddItem_EXT result starts as the data pointer). It returns void: eax is
// the last call's result here (0 otherwise).
INT_PTR CQNO_EU_EASTEU_3::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 0)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            if (!pPlayer->GetQuestAchievementCount(m_dwID))
            {
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                             dwHandler);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (QuestScript::InquireItem(pPlayer, s_pszEast3Gift, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_3_11", &m_apszAnswer[0],
                                             1, dwHandler);
            }
            if (wDay == pData->m_w06)
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_3_12", &m_apszAnswer[0],
                                             1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_EU_EASTEU_3_09";
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_3_05", &pszAnswer, 1,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (!HasReward(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (!CanPayQuest(pPlayer))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nResult =
                pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
            pMenu->m_dwPage = 3;
            return nResult;
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 3;
        return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
    }
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
    if (nKind != 2)
        return 0;
    if (pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        switch (pMenu->m_dwPage)
        {
        case 1:
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                             dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
            }
            return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        }
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 20:
        {
            DWORD dwSlot = 0;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_3_06", &m_apszAnswer[0],
                                             1, dwHandler);
            }
            pData->m_w06 = (WORD)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            DWORD dwResult = (DWORD)(DWORD_PTR)pData;
            pPlayer->AddItem_EXT(0, s_pszEast3Gift, 10, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
            if ((WORD)dwResult != 1)
                BSAssertFail();
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_EU_EASTEU_3_10", &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        default:
            return 0;
        }
    }
    BOOL bPaid = FALSE;
    DWORD dwPage = pMenu->m_dwPage;
    if (dwPage == 0 || dwPage == 2)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    else if (dwPage == 3)
    {
        sBasicQuestData* pPay = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
        if (!pPay)
        {
            g_pEventGameServer->Log(0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        else
        {
            pPay->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s", m_strCodeName.c_str(),
                                        m_dwID, pPlayer->GetCharName());
        }
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}
