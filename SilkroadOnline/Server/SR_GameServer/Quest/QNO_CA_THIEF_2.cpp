#include "SR_GameServer/Quest/QNO_CA_THIEF_2.h"

#include "SR_GameServer/Quest/QuestTemplates.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"               // RefGameWorld
#include "ServerCommon/ReferenceData.h"            // CReferenceData::FindGameWorldByCodeName
#include "SR_GameServer/EventHandlers.h"           // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GameServerExtern.h"        // g_pGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // GOBJ_PARTY_INFO
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/MissionBase.h"       // CMissionBase::OnEvent
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QNO_EU_EASTEU_5.h"   // CQNO_EU_EASTEU_5::SaveGameDayEvent05
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // QuestScript::DialogChainTalk, TimedItemTick

// QNO_CA_THIEF_2.cpp: the quest objects of this .obj (C131 rest: CQNO_CA_THIEF_2; C132:
// CQNO_CA_GORIA_6 / 7).

// sub_8C3960 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_GORIA_7", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_GORIA_7, g_QNO_CA_GORIA_7, "QNO_CA_GORIA_7")

// sub_8C0E90 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_GORIA_6", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_GORIA_6, g_QNO_CA_GORIA_6, "QNO_CA_GORIA_6")

// sub_8C4B70 (the dynamic initializer; template Q001): CBasicQuest::ctor with "QNO_CA_THIEF_2", then
// the vftable of the class.
BASIC_QUEST_OBJECT(CQNO_CA_THIEF_2, g_QNO_CA_THIEF_2, "QNO_CA_THIEF_2")

// QNO_CA_GORIA_7::OnAfterActivated::vf01 (0x8C1DD0; template Q007).
QUEST_ON_AFTER_ACTIVATED(QNO_CA_GORIA_7)

// 0xC676AC: the instance world of the quest (set by its SetupConfig).
GOBJ_POSITION QNO_CA_GORIA_7::g_InstanceWorld = { 1, 1 };

// 0xC82724: the quest ID of QNO_CA_GORIA_7 (0 until a handler of the quest looks it up).
DWORD QNO_CA_GORIA_7::g_dwQuestID;

// QNO_CA_GORIA_7::OnLeaveWorld::vf01 (0x8C30A0; template Q022).
QUEST_ON_LEAVE_WORLD_TIMER(QNO_CA_GORIA_7)

// QNO_CA_GORIA_7::OnSetupQuest::vf01 (0x8C3780; C137: the instance quests' copy without the
// OnInstanceInvitaionAnswered).
QUEST_ON_SETUP_INSTANCE_NO_INVITATION(QNO_CA_GORIA_7)

// QNO_CA_GORIA_7::OnEnterWorld::vf01 (0x8C3190; C137).
QUEST_ON_ENTER_WORLD_INSTANCE(QNO_CA_GORIA_7)

// QNO_CA_GORIA_7::OnPartyStatusChanged::vf01 (sub_8BBB40, folded; C137).
QUEST_ON_PARTY_STATUS_CHANGED(QNO_CA_GORIA_7, QUEST_PARTY_LEAVE_REQ)

// QNO_CA_GORIA_7::OnDead::vf01 (0x8C1EF0; C137).
QUEST_ON_DEAD_TELEPORT(QNO_CA_GORIA_7, "MOB_QT_01_HUNLANCER", "SN_TALK_QNO_CA_GORIA_7_15", 1, 0)

// QNO_CA_GORIA_7::OnUpdate::vf01 (0x8C25B0; C138; step 3: the state before the leave).
QUEST_ON_UPDATE_INSTANCE(QNO_CA_GORIA_7, "MOB_QT_01_HUNLANCER", "GORIA", (void)0,
    QUEST_UPDATE_STATE0_TALK(QNO_CA_GORIA_7, "GORIA", "SN_TALK_QNO_CA_GORIA_7_14"), 1,
    "SN_TALK_QNO_CA_GORIA_7_25", "SN_TALK_QNO_CA_GORIA_7_16", "SN_TALK_QNO_CA_GORIA_7_17",
    "SN_TALK_QNO_CA_GORIA_7_23", QUEST_USER_STATE_LEAVE_TIME(QNO_CA_GORIA_7),
    QUEST_USER_STATE_LEAVE(QNO_CA_GORIA_7))

// ---------------------------------------------------------------------------------------------
// CQNO_CA_THIEF_2's slots (C131 rest).

namespace
{
const char* const s_pszThief2Item = "ITEM_QNO_CA_THIEF_2_01";
}  // namespace

// vf55 (0x8C4BE0). The stores in the binary's order; the five dialog missions (sub_872110,
// kind 6) by the binary's switch on the index (+1E the first talk, +22 / +26 the shared texts).
int CQNO_CA_THIEF_2::SetupConfig()
{
    static const char* const s_apszNPC[5] =
    {
        "NPC_CA_WAREHOUSE", "NPC_CA_SMITH", "NPC_CA_ARMOR", "NPC_CA_POTION", "NPC_CA_MERCHANT"
    };
    static const char* const s_apszContents[5] =
    {
        "SN_CON_QNO_CA_THIEF_2_01", "SN_CON_QNO_CA_THIEF_2_02", "SN_CON_QNO_CA_THIEF_2_03",
        "SN_CON_QNO_CA_THIEF_2_04", "SN_CON_QNO_CA_THIEF_2_05"
    };
    static const char* const s_apszTalk[5] =
    {
        "SN_TALK_QNO_CA_THIEF_2_05", "SN_TALK_QNO_CA_THIEF_2_10", "SN_TALK_QNO_CA_THIEF_2_12",
        "SN_TALK_QNO_CA_THIEF_2_14", "SN_TALK_QNO_CA_THIEF_2_16"
    };
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_THIEF_1"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 31;
    m_pCondition->m_nMinLevel = 21;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 6;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    m_pNPCList->m_apszNPC[1] = "NPC_CA_WAREHOUSE";
    m_pNPCList->m_apszNPC[2] = "NPC_CA_SMITH";
    m_pNPCList->m_apszNPC[3] = "NPC_CA_ARMOR";
    m_pNPCList->m_apszNPC[4] = "NPC_CA_POTION";
    m_pNPCList->m_apszNPC[5] = "NPC_CA_MERCHANT";
    m_vecMissionNPC.push_back(std::string("NPC_CA_WAREHOUSE"));
    m_vecMissionNPC.push_back(std::string("NPC_CA_SMITH"));
    m_vecMissionNPC.push_back(std::string("NPC_CA_ARMOR"));
    m_vecMissionNPC.push_back(std::string("NPC_CA_POTION"));
    m_vecMissionNPC.push_back(std::string("NPC_CA_MERCHANT"));
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 5;
    for (int i = 0; i < (int)m_dw484; ++i)
    {
        sQuestMission6* pMission = new sQuestMission6;
        pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
        pMission->m_dw04 = m_dwID;
        pMission->m_by08 = (BYTE)i;
        pMission->m_dw09 = QUEST_MISSION_DIALOG;
        if (i < 5)
        {
            pMission->m_dw15 = (DWORD_PTR)s_apszNPC[i];
            pMission->m_dw0D = (DWORD_PTR)s_apszContents[i];
            pMission->m_adw1E[0] = (DWORD_PTR)s_apszTalk[i];
            pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_2_07";
            pMission->m_adw1E[2] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_2_09";
        }
        m_vecMission.push_back(pMission);
    }
    m_adwTalkMenuTitle[0] = (DWORD_PTR)"SN_NPC_CA_HUNTER_QS";
    m_adwTalkMenuTitle[1] = (DWORD_PTR)"SN_NPC_CA_WAREHOUSE_QS";
    m_adwTalkMenuTitle[2] = (DWORD_PTR)"SN_NPC_CA_SMITH_QS";
    m_adwTalkMenuTitle[3] = (DWORD_PTR)"SN_NPC_CA_ARMOR_QS";
    m_adwTalkMenuTitle[4] = (DWORD_PTR)"SN_NPC_CA_POTION_QS";
    m_adwTalkMenuTitle[5] = (DWORD_PTR)"SN_NPC_CA_MERCHANT_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_THIEF_2_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_THIEF_2_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_THIEF_2_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_THIEF_2_04";
    m_pszTalkReward = "SN_TALK_QNO_CA_THIEF_2_18";
    m_pszChatComplete = "SN_TALK_QNO_CA_THIEF_2_19";
    return LoadReward(m_dwID, 0) != 0;
}

// vf85 (0x8C50F0; pNPC, event, kind, player). The first dialog mission of the NPC (CompareText
// of +15 with the NPC's code name): a page 150 closes the menu and updates the spots first; at
// the dialog count 4 the first talk (+1E) is the mission's "next" text of the table, at 5 the
// second (+22) "_08" (both put back after the call); the mission's handler (+19 the NPC's
// handler) runs. Counted: the count + 1, started; at 5 a free slot gets _01 (AddItem_EXT, the
// WORD result 1 or the slot ends with 0); then saved, the menu closed, the spots and at 5
// slot 69. Not counted: pages 10 / 9 / 40 keep the menu, else closed and the spots. 0 then.
int CQNO_CA_THIEF_2::OnMissionTalk(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
    if (!pData)
        return 1;
    const char* apszNext[5] =
    {
        "SN_TALK_QNO_CA_THIEF_2_06", "SN_TALK_QNO_CA_THIEF_2_11", "SN_TALK_QNO_CA_THIEF_2_13",
        "SN_TALK_QNO_CA_THIEF_2_15", "SN_TALK_QNO_CA_THIEF_2_17"
    };
    unsigned int nMission = 0;
    std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
    sQuestMission6* pMission = NULL;
    for (;; ++it, ++nMission)
    {
        if (it == m_vecMissionHandler.end())
            return 1;
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_DIALOG)
            continue;
        pMission = (sQuestMission6*)m_vecMission.at(nMission);
        if (!g_pEventGameServer->CompareText((const char*)pMission->m_dw15,
                                             pNPC->GetCodeName()))
            break;
    }
    CMissionBase* pHandler = *it;
    if (pMenu->m_dwPage == 150)
    {
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
    }
    DWORD_PTR dwOldTalk = 0;
    DWORD_PTR dwOldSecond = 0;
    if (pData->m_w0C == 4)
    {
        dwOldTalk = pMission->m_adw1E[0];
        pMission->m_adw1E[0] = (DWORD_PTR)apszNext[pMission->m_by08];
    }
    else if (pData->m_w0C == 5)
    {
        dwOldSecond = pMission->m_adw1E[1];
        pMission->m_adw1E[1] = (DWORD_PTR)"SN_TALK_QNO_CA_THIEF_2_08";
    }
    pMission->m_dw19 = m_adwNPCHandler01[pMission->m_by08 + 1];
    int nDone = pHandler->OnEvent(pMission, pNPC, nEvent, nKind, pPlayer);
    if (dwOldTalk)
        pMission->m_adw1E[0] = dwOldTalk;
    if (dwOldSecond)
        pMission->m_adw1E[1] = dwOldSecond;
    if (!nDone)
    {
        DWORD dwPage = pMenu->m_dwPage;
        if (dwPage == 10 || dwPage == 9 || dwPage == 40)
            return 0;
        pPlayer->TerminateMenu();
        UpdateSpots(pPlayer, pNPC);
        return 0;
    }
    ++pData->m_w0C;
    pData->m_bStarted = 1;
    // The FindEmptySlotNum count and the AddItem_EXT result share one DWORD (the asm; Hex-Rays
    // showed two variables, IDA's sp delta is off by 8 at the push).
    DWORD dwResult = 0;
    if (pData->m_w0C == 5)
    {
        if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwResult))
        {
            // BUG(GS-3831): the fail path writes through the wrong locals: the count (WORD +0C)
            // and the mission bit (+2) go to the menu context instead of the quest data, and the
            // page 150 goes to [iterator + 1], the bytes 1 .. 4 of this mission's handler pointer
            // in m_vecMissionHandler (the next talk of the mission calls a broken pointer).
            BYTE* pbyMenu = (BYTE*)pMenu;
            *(WORD*)(pbyMenu + 0x0C) = 4;
            pbyMenu[2] ^= (BYTE)(1 << pMission->m_by08);
            *(DWORD*)((BYTE*)&*it + 1) = 150;
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_THIEF_2_09", &m_apszAnswer[0], 1,
                                  m_adwNPCHandler01[pMission->m_by08 + 1]);
            return 0;
        }
        pPlayer->AddItem_EXT(0, s_pszThief2Item, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        if ((WORD)dwResult != 1)
            return 0;
    }
    pPlayer->SaveQuestNow(m_dwID);
    pPlayer->TerminateMenu();
    UpdateSpots(pPlayer, pNPC);
    if (pData->m_w0C == 5)
        CheckComplete(pPlayer, 0, 0, NULL, 0);
    return 0;
}

// vf22 (0x8C5480; pNPC, event, the answer kind, player).
INT_PTR CQNO_CA_THIEF_2::OnEvent01(IGObj* pNPC, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::DialogChainTalk(this, pNPC, nEvent, nKind, pPlayer, s_pszThief2Item, 0);
}

// vf103 (0x8C5980; group Q080 with CQNO_EU_IVY_1's 0x8BA920; retn 4, this is not read).
int CQNO_CA_THIEF_2::TakeQuestItems(IGObj* pPlayer)
{
    QuestScript_RemoveItems((DWORD_PTR)s_pszThief2Item, pPlayer);
    return 1;
}

// vf29 (0x8C59A0, event 8; group Q069 with CQNO_RM_OLDWOMAN_6's 0x8A42F0).
INT_PTR CQNO_CA_THIEF_2::OnEvent08(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ResetDialogQuest(this, pPlayer, s_pszThief2Item);
}

// ---------------------------------------------------------------------------------------------
// CQNO_CA_GORIA_6's slots (C132).

// 0xC82720: the quest game server of the handlers (set by the setup).
Quest::CGameServer* QNO_CA_GORIA_6::g_pQuestServer = NULL;

namespace
{
const char* const s_pszGoria6Fetch = "ITEM_QNO_CA_GORIA_6_01";
const char* const s_pszGoria6Item = "ITEM_QNO_CA_GORIA_6_02";
}  // namespace

// vf55 (0x8C0F00). The stores in the binary's order (CQNO_EU_EASTEU_14_1's setup). The menu
// title is "SN_NPC_EU_HUNTER_QS" (sic, the binary's).
int CQNO_CA_GORIA_6::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_GORIA_5"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 40;
    m_pCondition->m_nMinLevel = 29;
    m_byBlockOperation = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pCondition->m_byTimerKind = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    QNO_CA_GORIA_6::g_pQuestServer = g_pEventGameServer;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_CA_GORIA_6::OnSetupQuest,
                                             &m_HandlerLinks);
    g_pGlobalEventHandlers->AddBeforeHandler(18, new QNO_CA_GORIA_6::OnAbortQuest,
                                             &m_HandlerLinks);
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 1;
    sQuestMission8* pMission = new sQuestMission8;
    pMission->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pMission->m_dw04 = m_dwID;
    pMission->m_by08 = 0;
    pMission->m_dw09 = QUEST_MISSION_CATCH_MONSTER;
    pMission->m_dw15 = (DWORD_PTR)"NPC_CA_HUNTER";
    pMission->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_6";
    pMission->m_adw19[0] = 1;
    pMission->m_adw19[1] = 5;
    pMission->m_adw45[0] = (DWORD_PTR)s_pszGoria6Fetch;
    pMission->m_dw6D = 20;
    pMission->m_by79 = 1;
    pMission->m_dw7A = (DWORD_PTR)s_pszGoria6Item;
    m_vecMission.push_back(pMission);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_HUNTER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_GORIA_6_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_GORIA_6_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_GORIA_6_03";
    m_pszTalkFail = "SN_TALK_QNO_CA_GORIA_6_09";
    m_pszTalkCannot = "SN_TALK_QNO_CA_GORIA_6_04";
    m_pszTalkReward = "SN_TALK_QNO_CA_GORIA_6_11";
    m_pszChatComplete = "SN_TALK_QNO_CA_GORIA_6_12";
    return LoadReward(m_dwID, 0) != 0;
}

// vf32 (0x8C1220; event 14, group Q079).
INT_PTR CQNO_CA_GORIA_6::OnEvent14(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::TimedItemTick(this, pPlayer, s_pszGoria6Item, "SN_TALK_QNO_CA_GORIA_6_15",
                                      "SN_TALK_QNO_CA_GORIA_6_16", "SN_TALK_QNO_CA_GORIA_6_17");
}

// vf39 (0x8C1330; event 25, group Q041). BUG(GS-3850): m_w0A 0 and the seconds 5 (the other
// quests of the group store 5 and 0): the hand-in leaves the timer running.
int CQNO_CA_GORIA_6::OnEvent25(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::HandInTimedItem(this, pPlayer, pOther, s_pszGoria6Item,
                                        "SN_TALK_QNO_CA_GORIA_6_14", 0, 5);
}

// vf22 (0x8C1410; pNPC, event, the answer kind, player). Kind 0: status 4 the progress page 1;
// running: with a reward or the made item (BUG(GS-3851): "or", the other quests of the shape
// need both) the pay step 1, saved, the reward window (page 3) or the fail text "_10" (page 0);
// else holding the fetch item the "cannot" text, the same game day "_08" (page 0), otherwise
// page 20 with "_05" (the answer "_06"; the day in m_w0C, saved). Kind 1: the spots. Kind 2,
// status 4: page 1 accepts (answer 5; the mission items of kind 8 first, the day in m_w0C),
// page 2 closes. Otherwise: pages 0 / 2 close and update the spots, page 3 pays when the made
// item is held, page 10 gives the fetch items again (2: page 0; else the day, saved, closed,
// the spots), page 20 shows "_07" (page 10); then the menu closed, COMMON_END after a pay and
// the spots. The quest data read at the start is not NULL-checked (as in the binary). The
// binary returns void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_CA_GORIA_6::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            pMenu->m_dwPage = 1;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            int nCount = QuestScript::InquireItem(pPlayer, s_pszGoria6Item, 2, (DWORD)-1);
            if (HasReward(pPlayer) || nCount > 0)
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_6_10",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszGoria6Fetch, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            WORD wDay = (WORD)g_pEventGameServer->GetGameDay();
            if (pData->m_w0C == wDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_6_08",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 20;
            const char* pszAnswer = "SN_TALK_QNO_CA_GORIA_6_06";
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_6_05", &pszAnswer, 1,
                                  dwHandler);
            pData->m_w0C = wDay;
            return pPlayer->SaveQuestNow(m_dwID);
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
        if (QuestScript::InquireItem(pPlayer, s_pszGoria6Item, 2, (DWORD)-1))
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (PayQuest(pPlayer, pNPC, 1))
                bPaid = TRUE;
            else
                g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        }
        break;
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
        pMenu->m_dwPage = 10;
        return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_6_07",
                                     &m_apszAnswer[0], 1, dwHandler);
    default:
        break;
    }
    pPlayer->TerminateMenu();
    if (bPaid && m_dw48C)
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
    return UpdateSpots(pPlayer, pNPC);
}

// vf41 (0x8C19E0; event 29: pOther the killed monster; group Q077 with CQNO_EU_EASTEU_14_1).
INT_PTR CQNO_CA_GORIA_6::OnEvent29(IGObj* pPlayer, int /*nEvent*/, int nKind, IGObj* pOther)
{
    return QuestScript::TryTimedItemDrop(this, pPlayer, nKind, pOther, "MOB_QT_01_HUNARCHER_CLON",
                                         s_pszGoria6Item, 20, "SN_TALK_QNO_CA_GORIA_6_13",
                                         "SN_TALK_QNO_CA_GORIA_6_18", "SN_TALK_QNO_CA_GORIA_6_20",
                                         NULL);
}

// sub_8AEC40 (slot 23, folded; QNO_EU_EASTEU_12.cpp).
INT_PTR CQNO_CA_GORIA_6::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return CQNO_EU_EASTEU_5::SaveGameDayEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8BA940 (slot 42, folded; QNO_EU_IVY_1.cpp).
INT_PTR CQNO_CA_GORIA_6::OnEvent30(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    return QuestScript::ResendCatchTime(this, pPlayer);
}

// ---------------------------------------------------------------------------------------------
// CQNO_CA_GORIA_7's slots (C132).

namespace
{
const char* const s_pszGoria7Key = "ITEM_QNO_CA_GORIA_7_03";
}  // namespace

// vf55 (0x8C39D0). CQNO_EU_EASTEU_21's setup with the hunter's texts (diffed): the timer kind 0,
// the gather mission's index BYTE is 6 (the binary's), no deliver chat, the completion chat
// NULL. Without the instance world (or one that is not of type 1) 0 before the handler and the
// missions.
int CQNO_CA_GORIA_7::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_vecPreQuest.push_back(std::string("QNO_CA_GORIA_6"));
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 40;
    m_pCondition->m_nMinLevel = 29;
    m_pCondition->m_dwFlags |= 0x10000;
    m_by2E = 1;
    m_bRetryAfterDrop = 1;
    m_pCondition->m_byTimerKind = 0;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_CA_HUNTER";
    m_by56C = 1;
    const RefGameWorld* pWorld;
    {
        std::string strWorld("INS_QNO_CA_GORIA_7");
        if (!g_pGameReferenceData)
            BSAssertFail();
        pWorld = ((CReferenceData*)g_pGameReferenceData)->FindGameWorldByCodeName(strWorld);
    }
    if (!pWorld || pWorld->Type != 1)
        return 0;
    m_570.wValue = (WORD)pWorld->ID;
    m_570.wSet = 1;
    g_pGlobalEventHandlers->AddBeforeHandler(17, new QNO_CA_GORIA_7::OnSetupQuest,
                                             &m_HandlerLinks);
    QNO_CA_GORIA_7::g_InstanceWorld.wGameWorldID = (WORD)pWorld->ID;
    QNO_CA_GORIA_7::g_InstanceWorld.wRegionID = 1;
    m_vecNPC2.push_back(std::string("NPC_CA_HUNTER"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_7";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_HUNLANCER";
    pKill->m_dw149 = 1;
    m_vecMission.push_back(pKill);
    sQuestMission4* pBring = new sQuestMission4;
    pBring->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pBring->m_dw04 = m_dwID;
    pBring->m_by08 = 6;
    pBring->m_dw09 = QUEST_MISSION_GATHER_FROM_NPC;
    pBring->m_dw0D = (DWORD_PTR)"SN_CON_QNO_CA_GORIA_7";
    pBring->m_dw15 = (DWORD_PTR)"NPC_CA_HUNTER";
    pBring->m_adw19[0] = 1;
    pBring->m_adw45[0] = (DWORD_PTR)s_pszGoria7Key;
    pBring->m_adw19[1] = 1;
    pBring->m_dw6D = 0;
    m_vecMission.push_back(pBring);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_CA_HUNTER_QS";
    m_pszTalkProgress = "SN_TALK_QNO_CA_GORIA_7_01";
    m_pszTalkAccept = "SN_TALK_QNO_CA_GORIA_7_02";
    m_pszTalkNoReward = "SN_TALK_QNO_CA_GORIA_7_03";
    m_pszTalkCannot = "SN_TALK_QNO_CA_GORIA_7_04";
    m_pszTalkFail = "SN_TALK_QNO_CA_GORIA_7_08";
    m_pszTalkReward = "SN_TALK_QNO_CA_GORIA_7_09";
    m_pszChatComplete = NULL;
    m_pszTalkParty = "SN_TALK_QNO_CA_GORIA_7_24";
    return LoadReward(m_dwID, 1) != 0;
}

// vf24 (0x8C3DA0; player, event, kind, the monster). The kill missions (kind 2) in a valid party
// (slot 90; the result info cleared first, no quest data test): a counted kill completes the
// quest (slot 69 with no mission test), updates the result of mission kind 4 and removes _03
// (no mission mask, no save). eax: 0 without party, else the handler vector (the loop's end
// test).
INT_PTR CQNO_CA_GORIA_7::OnEvent04(IGObj* pPlayer, int nEvent, int nKind, IGObj* pMob)
{
    pPlayer->SetEventResultInfo(m_dwID, 0, 0);
    if (!CheckParty(pPlayer))
        return 0;
    unsigned int nMission = 0;
    for (std::vector<CMissionBase*>::iterator it = m_vecMissionHandler.begin();
         it != m_vecMissionHandler.end(); ++it, ++nMission)
    {
        if (m_vecMission.at(nMission)->m_dw09 != QUEST_MISSION_KILL_MONSTER)
            continue;
        sQuestMissionHead* pMission = m_vecMission.at(nMission);
        if (!(*it)->OnEvent(pMission, pPlayer, nEvent, nKind, pMob))
            continue;
        CheckComplete(pPlayer, 0, 1, NULL, 0);
        UpdateMissionResult(pPlayer, 4, pMission->m_by08, 1);
        QuestScript_RemoveItems((DWORD_PTR)s_pszGoria7Key, pPlayer);
    }
    return (INT_PTR)&m_vecMissionHandler;
}

// vf22 (0x8C3F20; pNPC, event, the answer kind, player). Kind 0: status 4 the progress page 1
// in a valid party (slot 90), else the party text (page 2); running with a reward the pay step
// 1, saved, the reward window (page 3) or the fail text (page 0); without one holding _03 the
// "cannot" text, the same game day (the BYTE m_by09 against the day) "_19" (page 0), otherwise
// page 10 with "_05" (the answer "_06"; the day in m_by09, saved); status 2 the reward window.
// Kind 1: the spots. Kind 2, status 4: page 1 accepts (answer 5; the mission items of kind 2
// first, the day in m_by09), page 2 closes. Otherwise: pages 0 / 2 close and update the spots,
// page 3 pays (no item removed, no COMMON_END), page 10 gives the items again (2: page 0;
// else the day, saved, closed, the spots), page 20 shows "_18" (page 10); then always the menu
// closed and the spots. The quest data read at the start is not NULL-checked (as in the
// binary). The binary returns void: eax is the last call's result here (0 otherwise).
INT_PTR CQNO_CA_GORIA_7::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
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
            if (CheckParty(pPlayer))
            {
                pMenu->m_dwPage = 1;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1],
                                             2, dwHandler);
            }
            pMenu->m_dwPage = 2;
            return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkParty, &m_apszAnswer[0], 1,
                                         dwHandler);
        }
        if (QuestScript::IsInProgress(pPlayer, m_dwID))
        {
            if (HasReward(pPlayer))
            {
                pData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (CanPayQuest(pPlayer))
                {
                    int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                            (DWORD_PTR)m_pszTalkReward,
                                                            dwHandler);
                    pMenu->m_dwPage = 3;
                    return nResult;
                }
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            if (QuestScript::InquireItem(pPlayer, s_pszGoria7Key, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1,
                                             dwHandler);
            }
            int nDay = g_pEventGameServer->GetGameDay();
            if ((int)pData->m_by09 == nDay)
            {
                pMenu->m_dwPage = 0;
                return QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_7_19",
                                             &m_apszAnswer[0], 1, dwHandler);
            }
            pMenu->m_dwPage = 10;
            const char* pszAnswer = "SN_TALK_QNO_CA_GORIA_7_06";
            QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_7_05", &pszAnswer, 1,
                                  dwHandler);
            pData->m_by09 = (BYTE)nDay;
            return pPlayer->SaveQuestNow(m_dwID);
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
        if (pMenu->m_dwPage == 1)
        {
            DWORD dwResponse = pMenu->m_dwResponse;
            pMenu->m_dwPage = 2;
            if (dwResponse != 5)
                return QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0],
                                             1, dwHandler);
            BYTE byKinds = GetMissionKinds(pPlayer);
            if ((byKinds & 2) &&
                GiveMissionItems(pPlayer, (IGObj*)dwHandler, byKinds) == 2)
                return 0;
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) != 1)
                return 0;
            StartQuest(pPlayer);
            int nResult = QuestScript::ShowMenu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0],
                                                1, dwHandler);
            sBasicQuestData* pNew = QuestScript::GetQuestData<sBasicQuestData>(pPlayer, m_dwID);
            if (!pNew)
                return nResult;
            pNew->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
            return pPlayer->SaveQuestNow(m_dwID);
        }
        if (pMenu->m_dwPage != 2)
            return 0;
        pPlayer->TerminateMenu();
        return UpdateSpots(pPlayer, pNPC);
    }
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
        pPayData->m_byPayStep = 1;
        pPlayer->SaveQuestNow(m_dwID);
        if (!PayQuest(pPlayer, pNPC, 1))
            g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
        break;
    }
    case 10:
        if (GiveMissionItems(pPlayer, (IGObj*)dwHandler, 8) == 2)
        {
            pMenu->m_dwPage = 0;
        }
        else
        {
            pData->m_by09 = (BYTE)g_pEventGameServer->GetGameDay();
            pPlayer->SaveQuestNow(m_dwID);
            pPlayer->TerminateMenu();
            UpdateSpots(pPlayer, pNPC);
        }
        break;
    case 20:
        pMenu->m_dwPage = 10;
        QuestScript::ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_CA_GORIA_7_18", &m_apszAnswer[0], 1,
                              dwHandler);
        break;
    default:
        break;
    }
    pPlayer->TerminateMenu();
    return UpdateSpots(pPlayer, pNPC);
}

// vf103 (0x8C4510, group Q042 with CQNO_EU_IVY_3 / CQNO_EU_EASTEU_21): 21 minutes; a member
// without an earlier run needs _03. The binary returns a char.
BOOL CQNO_CA_GORIA_7::CreateInstance(IGObj* pLeader)
{
    return QuestScript::CreatePartyInstance(this, pLeader, 1260000, "SN_TALK_QNO_CA_GORIA_7_26",
                                            s_pszGoria7Key, FALSE);
}

// vf01 (0x8C47E0; player, item): CQNO_EU_EASTEU_21::CheckRaise with the shared party test
// before the range test (the gate 1154 / 142 / 1506 in region 26991, range 700) and the hunter's
// texts; the teleport test comes before the quest data. The leader's slot 103 result is not
// read. Always 0.
int CQNO_CA_GORIA_7::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszGoria7Key, pItem->GetCodeName()))
        return 0;
    if (pPlayer->GetTeleportState() || !pPlayer->GetQuestData(m_dwID) ||
        !QuestScript::IsInProgress(pPlayer, m_dwID))
        return 0;
    GOBJ_POSITION pos;
    if (pPlayer->GetWorldID(&pos)->wGameWorldID != 1)
        return 0;
    if (!IsInSharedParty(pPlayer))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_GORIA_7_11", 1, 0);
        return 0;
    }
    GOBJ_PLACE placePlayer;
    GOBJ_PLACE placeGate;
    QuestScript::ClearPlace(&placePlayer);
    QuestScript::ClearPlace(&placeGate);
    GetObjPlace(pPlayer, &placePlayer);
    placeGate.x = 1154.0f;
    placeGate.y = 142.0f;
    placeGate.z = 1506.0f;
    placeGate.wRegionID = 26991;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeGate, 700))
    {
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_GORIA_7_13", 1, 0);
        return 0;
    }
    GOBJ_PARTY_INFO info;
    if (pPlayer->GetPartyInfo((DWORD_PTR)&info))
    {
        if (*(const DWORD*)info.ab0D != pPlayer->GetJID())
        {
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_CA_GORIA_7_12", 1, 0);
            return 0;
        }
        CreateInstance(pPlayer);
    }
    return 0;
}

// sub_8B5F90 (slot 23, folded; QNO_EU_EASTEU_21.cpp by address).
INT_PTR CQNO_CA_GORIA_7::OnEvent05(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    return QuestScript::StampDayThenEvent05(this, pObj, nEvent, nKind, pPlayer);
}

// sub_8E3FB0 (slot 43, folded; QNO_TQ_BAEKRYOUNG_10.cpp by address).
INT_PTR CQNO_CA_GORIA_7::OnEvent26(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* pOther)
{
    return QuestScript::KeepEvent26Value(this, pPlayer, pOther);
}
