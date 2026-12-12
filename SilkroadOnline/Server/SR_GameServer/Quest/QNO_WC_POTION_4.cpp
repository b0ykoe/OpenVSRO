#include "SR_GameServer/Quest/QNO_WC_POTION_4.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <string>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::TwoNPCTalk, ShowMenu, DeleteItem

// QNO_WC_POTION_4.cpp: the quest objects of this .obj.

// sub_897310 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_WC_POTION_4", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_WC_POTION_4, g_QNO_WC_POTION_4, "QNO_WC_POTION_4")

// ---------------------------------------------------------------------------------------------
// CQNO_WC_POTION_4's slots (C134).

namespace
{
const char* const s_pszPotion4Item01 = "ITEM_QNO_WC_POTION_3_01";
const char* const s_pszPotion4Item02 = "ITEM_QNO_WC_POTION_3_02";
const char* const s_pszPotion4Item03 = "ITEM_QNO_WC_POTION_3_03";

// One stack of the item deleted (InquireSameItem 0, -1; the result is not read) when the player
// holds it (InquireSameItem 2, 0); else an assert.
void TakeOnePotion4Item(IGObj* pPlayer, const char* pszItem)
{
    if (QuestScript::InquireItem(pPlayer, pszItem, 2, 0))
        QuestScript::DeleteItem(pPlayer, QuestScript::InquireItem(pPlayer, pszItem, 0, (DWORD)-1),
                                1, 0);
    else
        BSAssertFail();
}
}  // namespace

// vf55 (0x897380). The stores in the binary's order.
int CQNO_WC_POTION_4::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_WC_POTION_3"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 32;
    m_pCondition->m_nMinLevel = 22;
    m_pCondition->m_dwFlags |= 4;
    m_pCondition->m_vecAllItem.push_back(std::string(s_pszPotion4Item01));
    m_pCondition->m_vecAllItem.push_back(std::string(s_pszPotion4Item02));
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 2;
    m_pNPCList->m_apszNPC[0] = "NPC_CH_ACCESSORY";
    m_pNPCList->m_apszNPC[1] = "NPC_WC_SPECIAL";
    m_bRetryAfterDrop = 1;
    m_vecMissionNPC.push_back(std::string("NPC_WC_SPECIAL"));
    m_dw484 = 1;
    sQuestMission3* pDeliver = new sQuestMission3;
    pDeliver->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pDeliver->m_adw1A[0] = 1;
    pDeliver->m_dw04 = m_dwID;
    pDeliver->m_by08 = 0;
    pDeliver->m_dw09 = QUEST_MISSION_DELIVER_ITEM;
    pDeliver->m_dw15 = (DWORD_PTR)"NPC_CH_ACCESSORY";
    pDeliver->m_dw0D = (DWORD_PTR)"SN_CON_QNO_WC_POTION_4";
    pDeliver->m_by19 = 1;
    pDeliver->m_adw42[0] = (DWORD_PTR)s_pszPotion4Item03;
    pDeliver->m_by110 = 1;
    m_vecMission.push_back(pDeliver);
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CH_ACCESSORY_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_WC_SPECIAL_QS";
    m_pszTalkFail = "SN_TALK_QNO_WC_POTION_4_04";
    m_pszTalkAccept = "SN_TALK_QNO_WC_POTION_4_02";
    m_pszChatDeliver = "SN_TALK_QNO_WC_POTION_4_07";
    return LoadReward(m_dwID, 0) != 0;
}

// sub_8E6440 (slot 22, folded; the body is in QNO_TQ_BAEKRYOUNG_16.cpp's .obj).
INT_PTR CQNO_WC_POTION_4::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::TwoNPCTalk(this, pNPC, nEvent, nKind, pPlayer);
}

// vf103 (0x897680; pNPC, event, the answer kind, player; checked in the asm). Handler 0. Kind 0:
// status 4 the offer "_01" with NEXT (page 10); running: the first talk only marks the data
// started (menu closed, spots), later "_03" (page 0); status 2 "_02" (page 0). Kind 1: the menu
// closed, the spots. Kind 2, status 4: pages 0 / 2 close; page 1 (page 0) with the answer 5
// gives the deliver items (slot 83, handler 0, 1: given -> the deliver chat, 2 -> page 2 and
// the end) and starts the quest with QNO_WC_POTION_3's accept text "SN_TALK_QNO_WC_POTION_3_03"
// (BUG GS-3890); another answer "_04" (page 2); page 10 (page 0) takes one _01 and one _02 (a
// missing one asserts), gives the deliver items and starts the quest with "_02". Kind 2
// otherwise: the menu closed, the spots. The binary returns void: eax is the last call's
// result here (0 on the paths that end on a test).
INT_PTR CQNO_WC_POTION_4::OnFirstNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            pMenu->m_dwPage = 10;
            return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_4_01",
                                         &m_apszAnswer[4], 1, dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted == 1)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_4_03",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pData->m_bStarted = 1;
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        }
        if (pPlayer->GetQuestStatus(m_dwID) != 2)
            return 0;
        pMenu->m_dwPage = 0;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_4_02",
                                     &m_apszAnswer[0], 1, dwHandler);
    }
    if (nKind == 2 && pPlayer->GetQuestStatus(m_dwID) == 4)
    {
        const char* pszAccept;
        switch (pMenu->m_dwPage)
        {
        case 0:
        case 2:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        case 1:
            if (pMenu->m_dwResponse != 5)
            {
                pMenu->m_dwPage = 2;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_4_04",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 0;
            // BUG(GS-3890): the accept text of QNO_WC_POTION_3.
            pszAccept = "SN_TALK_QNO_WC_POTION_3_03";
            break;
        case 10:
            pMenu->m_dwPage = 0;
            TakeOnePotion4Item(pPlayer, s_pszPotion4Item01);
            TakeOnePotion4Item(pPlayer, s_pszPotion4Item02);
            pszAccept = "SN_TALK_QNO_WC_POTION_4_02";
            break;
        default:
            return 0;
        }
        BYTE byResult = GiveMissionItems(pPlayer, (IGObj*)dwHandler, 1);
        if (byResult == 1)
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
        }
        else if (byResult == 2)
        {
            pMenu->m_dwPage = 2;
            return 0;
        }
        int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
        if (nResult != 1)
            return nResult;
        StartQuest(pPlayer);
        return QuestScript::ShowMenu(pPlayer, m_dwID, pszAccept, &m_apszAnswer[0], 1, dwHandler);
    }
    if (nKind != 1 && nKind != 2)
        return 0;
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}

// vf104 (0x897A40; pNPC, event, the answer kind, player). Handler 1. Kind 0: running (the first
// talk only marks the data started: menu closed, spots) or status 2: "_05" with NEXT (page 10).
// Kind 1: the menu closed, the spots. Kind 2, not status 4: page 10 the reward window "_06"
// (page 0) and the end; page 0 takes every _03 (InquireSameItem 2, 0 for the count, 0, 0 for
// the slot): deleted (WORD result 1): the reward key 1, status 8 (1, 1), the pay step 1, saved
// and slot 65 with 1 (COMMON_END, or logged); then (pages 0 / 2) the menu closed and the spots.
// The quest data is not NULL-checked. The binary returns void: eax is the last call's result
// here (0 on the paths that end on a test).
INT_PTR CQNO_WC_POTION_4::OnSecondNPCTalk(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[1];
    if (nKind == 0)
    {
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (pData->m_bStarted != 1)
            {
                pData->m_bStarted = 1;
                pPlayer->TerminateMenu();
                return UpdateSpots(pPlayer, pNPC);
            }
        }
        else if (pPlayer->GetQuestStatus(m_dwID) != 2)
        {
            return 0;
        }
        pMenu->m_dwPage = 10;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_POTION_4_05",
                                     &m_apszAnswer[4], 1, dwHandler);
    }
    if (nKind == 2)
    {
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
            return 0;
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 10)
        {
            pMenu->m_dwPage = 0;
            return pPlayer->ShowRewardWindow(m_dwID, 4,
                                             (DWORD_PTR)"SN_TALK_QNO_WC_POTION_4_06",
                                             dwHandler);
        }
        if (dwPage != 0 && dwPage != 2)
            return 0;
        if (dwPage == 0)
        {
            int nCount = QuestScript::InquireItem(pPlayer, s_pszPotion4Item03, 2, 0);
            if (nCount >= 1)
            {
                int nSlot = QuestScript::InquireItem(pPlayer, s_pszPotion4Item03, 0, 0);
                if (QuestScript::DeleteItem(pPlayer, nSlot, nCount, 0) == 1)
                {
                    pData->m_byRewardKey = 1;
                    pPlayer->UpdateQuestStatus(m_dwID, 8, 1, 1);
                    pData->m_byPayStep = 1;
                    pPlayer->SaveQuestNow(m_dwID);
                    if (PayQuest(pPlayer, pNPC, 1))
                        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1,
                                                       0);
                    else
                        g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                                m_strCodeName.c_str(), m_dwID,
                                                pPlayer->GetCharName());
                }
            }
        }
    }
    else if (nKind != 1)
    {
        return 0;
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}
