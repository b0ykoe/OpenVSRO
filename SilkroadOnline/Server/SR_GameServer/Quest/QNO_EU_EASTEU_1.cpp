#include "SR_GameServer/Quest/QNO_EU_EASTEU_1.h"

#include <stdlib.h>
#include <string>
#include <vector>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"       // g_pEventGameServer
#include "SR_GameServer/Quest/QuestScriptUtil.h"   // sQuestMenuContext, DeleteStacksByCount

// QNO_EU_EASTEU_1.cpp: the quest object of QNO_EU_EASTEU_1 and its slots (C127; slot 3 is in
// QNO_CA_WAREHOUSE_1.cpp by address).

// sub_8A9DD0 (the dynamic initializer): CBasicQuest::ctor with the code name, then the
// vftable of the class.
CQNO_EU_EASTEU_1 g_QNO_EU_EASTEU_1("QNO_EU_EASTEU_1");

namespace
{
const char* const s_pszEast1Source = "ITEM_QNO_EU_EASTEU_3_02";
const char* const s_pszEast1Item = "ITEM_QNO_EU_EASTEU_1_02";
const char* const s_pszEast1NotNow = "SN_TALK_QNO_EU_EASTEU_3_13";

inline sBasicQuestData* East1Data(IGObj* pPlayer, DWORD dwQuestID)
{
    return (sBasicQuestData*)pPlayer->GetQuestData(dwQuestID);
}

inline int ShowEast1Menu(IGObj* pPlayer, DWORD dwQuestID, const char* pszText,
                         const char* const* ppszAnswer, int nAnswerCount, DWORD_PTR dwHandler)
{
    return pPlayer->ShowMenu(dwQuestID, 4, (DWORD_PTR)pszText,
                             (DWORD_PTR)ppszAnswer, (DWORD)nAnswerCount, dwHandler, 0, 0);
}

inline void SendEast1Message(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}
}  // namespace

// vf55 (0x8A9E40). The stores in the binary's order.
int CQNO_EU_EASTEU_1::SetupConfig()
{
    m_pCondition->m_dwFlags |= 2;
    m_by2D = 1;
    m_pCondition->m_dwFlags |= 1;
    m_pCondition->m_dwPartyLevel = 11;
    m_pCondition->m_nMinLevel = 1;
    m_pCondition->m_byTimerKind = 2;
    m_pNPCList->m_dwFlags |= 1;
    m_pNPCList->m_nCount = 1;
    m_pNPCList->m_apszNPC[0] = "NPC_EU_WITCH";
    m_vecNPC2.push_back(std::string("NPC_EU_WITCH"));
    m_dw484 = 2;
    sQuestMission2* pKill = new sQuestMission2;
    pKill->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pKill->m_dw09 = QUEST_MISSION_KILL_MONSTER;
    pKill->m_dw04 = m_dwID;
    pKill->m_by08 = 0;
    pKill->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_1_01";
    pKill->m_nMonsterCount = 1;
    pKill->m_adwMonster[0] = (DWORD_PTR)"MOB_QT_01_BAROI";
    pKill->m_dw149 = 25;
    m_vecMission.push_back(pKill);
    sQuestMission10* pChange = new sQuestMission10;
    pChange->m_dwQuest = (DWORD_PTR)g_pEventGameServer;
    pChange->m_dw04 = m_dwID;
    pChange->m_by08 = 1;
    pChange->m_dw09 = QUEST_MISSION_CHANGE_ITEM;
    pChange->m_dw0D = (DWORD_PTR)"SN_CON_QNO_EU_EASTEU_1_02";
    pChange->m_dwItem2CodeName = (DWORD_PTR)s_pszEast1Source;
    pChange->m_dw19 = 5;
    pChange->m_dwItemCodeName = (DWORD_PTR)s_pszEast1Item;
    m_vecMission.push_back(pChange);
    m_dwTalkMenuTitle = (DWORD_PTR)"SN_NPC_EU_WITCH_QS";
    m_pszTalkProgress = "SN_TALK_QNO_EU_EASTEU_1_01";
    m_pszTalkAccept = "SN_TALK_QNO_EU_EASTEU_1_02";
    m_pszTalkNoReward = "SN_TALK_QNO_EU_EASTEU_1_03";
    m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_1_04";
    m_pszTalkFail = "SN_TALK_QNO_EU_EASTEU_1_06";
    m_pszTalkReward = "SN_TALK_QNO_EU_EASTEU_1_07";
    m_pszChatComplete = "SN_TALK_QNO_EU_EASTEU_1_08";
    return LoadReward(m_dwID, 0) != 0;
}

// vf22 (0x8AA0C0; pNPC, event, the answer kind, player). One NPC (handler 0). Without a reward
// the "cannot" text of the quest (m_pszTalkCannot, shared by every player) is switched by the
// source items: "_05" with some (page 0), "_04" without (page 10). eax: the call results; the
// paths the binary leaves without a call return 0.
INT_PTR CQNO_EU_EASTEU_1::OnEvent01(IGObj* pNPC, int /*nEvent*/, int nKind, IGObj* pPlayer)
{
    if (!m_bReady)
        return 0;
    sQuestMenuContext* pMenu = QuestScript::GetMenuContext(pPlayer);
    sBasicQuestData* pData = East1Data(pPlayer, m_dwID);
    DWORD_PTR dwHandler = m_adwNPCHandler01[0];
    if (nKind == 1)
        return UpdateSpots(pPlayer, pNPC);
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
            if (dwResponse != 5)
                return ShowEast1Menu(pPlayer, m_dwID, m_pszTalkNoReward, &m_apszAnswer[0], 1,
                                     dwHandler);
            if (pPlayer->PrepareQuestData(m_dwID, 0, 0) == 1)
            {
                StartQuest(pPlayer);
                ShowEast1Menu(pPlayer, m_dwID, m_pszTalkAccept, &m_apszAnswer[0], 1, dwHandler);
            }
            return pPlayer->SendQuestEventMessage((DWORD_PTR)m_pszChatDeliver, 1, 0);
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
            sBasicQuestData* pPayData = East1Data(pPlayer, m_dwID);
            if (!pPayData)
            {
                g_pEventGameServer->Log(0x2000000,
                                        "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            else
            {
                pPayData->m_byPayStep = 1;
                pPlayer->SaveQuestNow(m_dwID);
                if (!PayQuest(pPlayer, pNPC, 1))
                {
                    g_pEventGameServer->Log(0x2000000, "fail pay quest : %s[%d] -> %s",
                                            m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                }
                else
                {
                    bPaid = TRUE;
                    if (!TakeQuestItems(pPlayer))
                        g_pEventGameServer->Log(0x2000000, "fail Delete quest item : %s[%d] -> %s",
                                                m_strCodeName.c_str(), m_dwID,
                                                pPlayer->GetCharName());
                }
            }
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
        return ShowEast1Menu(pPlayer, m_dwID, m_pszTalkProgress, &m_apszAnswer[1], 2, dwHandler);
    }
    if (QuestScript::IsInProgress(pPlayer, m_dwID))
    {
        if (!HasReward(pPlayer))
        {
            if (QuestScript::InquireItem(pPlayer, s_pszEast1Source, 2, (DWORD)-1))
            {
                pMenu->m_dwPage = 0;
                m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_1_05";
            }
            else
            {
                pMenu->m_dwPage = 10;
                m_pszTalkCannot = "SN_TALK_QNO_EU_EASTEU_1_04";
            }
        }
        else if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszEast1Item, 2, (DWORD)-1) >= 5)
        {
            pData->m_byPayStep = 1;
            pPlayer->SaveQuestNow(m_dwID);
            if (CanPayQuest(pPlayer))
            {
                int nResult = pPlayer->ShowRewardWindow(m_dwID, 4,
                                                        (DWORD_PTR)m_pszTalkReward, dwHandler);
                pMenu->m_dwPage = 3;
                return nResult;
            }
            pMenu->m_dwPage = 0;
            return ShowEast1Menu(pPlayer, m_dwID, m_pszTalkFail, &m_apszAnswer[0], 1, dwHandler);
        }
        else
        {
            pMenu->m_dwPage = 0;
        }
        return ShowEast1Menu(pPlayer, m_dwID, m_pszTalkCannot, &m_apszAnswer[0], 1, dwHandler);
    }
    if (pPlayer->GetQuestStatus(m_dwID) != 2)
        return 0;
    pMenu->m_dwPage = 3;
    return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)m_pszTalkReward, dwHandler);
}

// vf103 (0x8AA590; group Q037)
int CQNO_EU_EASTEU_1::TakeQuestItems(IGObj* pPlayer)
{
    return QuestScript::DeleteStacksByCount(pPlayer, s_pszEast1Source);
}

// vf38 (0x8AA630, event 24; group Q073 with CQNO_TQ_ORNAMENT_3's 0x8D6B10). The binary returns a
// BYTE in al over the quest data pointer: eax is (pData & ~0xFF) | the low byte of the last
// call's result (or of the count read).
int CQNO_EU_EASTEU_1::OnEvent24(IGObj* pPlayer, int /*nEvent*/, int /*nKind*/, IGObj* /*pOther*/)
{
    DWORD dwResult = 0;
    sBasicQuestData* pData = East1Data(pPlayer, m_dwID);
    if (!pData)
        return 0;
    DWORD dwHigh = (DWORD_PTR)pData & ~0xFFu;
    BYTE byLeft = pData->m_byRemainTime;
    if (!byLeft)
        return (int)dwHigh;
    pData->m_byRemainTime = byLeft - 1;
    BYTE byLow = (BYTE)pPlayer->SaveQuestNow(m_dwID);
    if (pData->m_byRemainTime)
        return (int)(dwHigh | byLow);
    if (rand() % 101 <= 50)
    {
        byLow = (BYTE)pPlayer->AddItem_EXT(0, s_pszEast1Item, 1, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
        // The item code name goes in the fifth (unread) argument of slot 69, not the fourth.
        if ((WORD)dwResult == 1)
            byLow = (BYTE)CheckComplete(pPlayer, 0, 0, NULL, (INT_PTR)s_pszEast1Item);
    }
    else
    {
        byLow = (BYTE)pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_EU_EASTEU_1_12",
                                                     1, 0);
    }
    return (int)(dwHigh | byLow);
}

// vf01 (0x8AA700; player, item). The target place's WORD +0x0A is not set by the binary (a
// stack value; 0 here).
int CQNO_EU_EASTEU_1::CheckRaise(DWORD_PTR dwPlayer, DWORD_PTR dwItem)
{
    IGObj* pPlayer = (IGObj*)dwPlayer;
    IGObj* pItem = (IGObj*)dwItem;
    if (g_pEventGameServer->CompareText(s_pszEast1Source, pItem->GetCodeName()))
        return 0;
    sBasicQuestData* pData = East1Data(pPlayer, m_dwID);
    if (!pData)
    {
        SendEast1Message(pPlayer, s_pszEast1NotNow);
        return 0;
    }
    if (!QuestScript::IsInProgress(pPlayer, m_dwID) || pData->m_byRemainTime)
    {
        SendEast1Message(pPlayer, s_pszEast1NotNow);
        return 0;
    }
    DWORD dwSlots = 0;
    GOBJ_PLACE placePlayer;
    placePlayer.dw00 = 0;
    placePlayer.dw04 = 0;
    placePlayer.wRegionID = 0;
    placePlayer.w0A = 0;
    placePlayer.x = 0.0f;
    placePlayer.y = 0.0f;
    placePlayer.z = 0.0f;
    GOBJ_PLACE placeTarget;
    placeTarget.dw00 = 0;
    placeTarget.dw04 = 0;
    GetObjPlace(pPlayer, &placePlayer);
    placeTarget.x = 249.0f;
    placeTarget.y = 24.0f;
    placeTarget.z = 759.0f;
    placeTarget.wRegionID = 27211;
    placeTarget.w0A = 0;
    if (!g_pEventGameServer->IsInRange(&placePlayer, &placeTarget, 200))
    {
        SendEast1Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_1_09");
        return 0;
    }
    if ((unsigned int)QuestScript::InquireItem(pPlayer, s_pszEast1Item, 2, (DWORD)-1) >= 5)
    {
        SendEast1Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_1_11");
        return 0;
    }
    if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlots))
    {
        SendEast1Message(pPlayer, "SN_TALK_QNO_EU_EASTEU_1_10");
        return 0;
    }
    pPlayer->SendQuestStartTimeBar(m_dwID, 10);
    pData->m_byRemainTime = 10;
    pPlayer->SaveQuestNow(m_dwID);
    return 1;
}
