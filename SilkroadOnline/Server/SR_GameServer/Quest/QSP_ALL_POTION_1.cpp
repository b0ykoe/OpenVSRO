#include "SR_GameServer/Quest/QSP_ALL_POTION_1.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward (Slot04, C140)
#include "ServerCommon/RefDataObj.h"            // RefObjItem::MaxStack (C141)
#include "ServerCommon/ReferenceData.h"         // CReferenceData::FindRefObj (C141)
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData (C141)
#include "SR_GameServer/Quest/QSP_ALL_POTION_2.h"   // QSP_DeleteItemCount, QSP_GivePotionItem

// QSP_ALL_POTION_1.cpp: the quest object of QSP_ALL_POTION_1 (0x88B0C0 .. 0x88CBF0).

using namespace QuestScript;

namespace
{

const char* const s_pszItem02 = "ITEM_QSP_ALL_POTION_1_02";
const char* const s_pszItem01 = "ITEM_QSP_ALL_POTION_1_01";
const char* const s_pszFirstTalk = "SN_TALK_QSP_ALL_POTION_1_00";

// The talk texts of every merchant (slot 17 writes them one by one).
const char* const s_aapszTalk[QSP_POTION_NPC_COUNT][6] =
{
    { "SN_TALK_QSP_ALL_POTION_1_01", "SN_TALK_QSP_ALL_POTION_1_02", "SN_TALK_QSP_ALL_POTION_1_03",
      "SN_TALK_QSP_ALL_POTION_1_04", "SN_TALK_QSP_ALL_POTION_1_05", "SN_TALK_QSP_ALL_POTION_1_23" },
    { "SN_TALK_QSP_ALL_POTION_1_01", "SN_TALK_QSP_ALL_POTION_1_02", "SN_TALK_QSP_ALL_POTION_1_03",
      "SN_TALK_QSP_ALL_POTION_1_04", "SN_TALK_QSP_ALL_POTION_1_05", "SN_TALK_QSP_ALL_POTION_1_23" },
    { "SN_TALK_QSP_ALL_POTION_1_13", "SN_TALK_QSP_ALL_POTION_1_14", "SN_TALK_QSP_ALL_POTION_1_15",
      "SN_TALK_QSP_ALL_POTION_1_16", "SN_TALK_QSP_ALL_POTION_1_17", "SN_TALK_QSP_ALL_POTION_1_24" },
    { "SN_TALK_QSP_ALL_POTION_1_18", "SN_TALK_QSP_ALL_POTION_1_19", "SN_TALK_QSP_ALL_POTION_1_20",
      "SN_TALK_QSP_ALL_POTION_1_21", "SN_TALK_QSP_ALL_POTION_1_22", "SN_TALK_QSP_ALL_POTION_1_25" },
    { "SN_TALK_QSP_ALL_POTION_1_18", "SN_TALK_QSP_ALL_POTION_1_19", "SN_TALK_QSP_ALL_POTION_1_20",
      "SN_TALK_QSP_ALL_POTION_1_21", "SN_TALK_QSP_ALL_POTION_1_22", "SN_TALK_QSP_ALL_POTION_1_25" },
};

// The player handlers of the events 4, 9 and 21.
void RegisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID, sQuestPlayerHandlers* pHandlers)
{
    pHandlers->m_dwEvent04 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 4);
    pHandlers->m_dwEvent09 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 9);
    pHandlers->m_dwEvent21 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 21);
}

void UnregisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID)
{
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pObj, dwQuestID);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent04);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent09);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent21);
}

}  // namespace

// 0xC805D4
const char* const g_apszQSPPotionNPC[QSP_POTION_NPC_COUNT] =
{
    "NPC_CH_POTION", "NPC_WC_POTION", "NPC_KT_POTION", "NPC_EU_POTION", "NPC_CA_POTION"
};

// sub_88B180 (chunk 98)
CQSP_ALL_POTION_1 g_QSP_ALL_POTION_1("QSP_ALL_POTION_1");

CQSP_ALL_POTION_1::CQSP_ALL_POTION_1(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pReward = new sQuestReward;
}

// vf03
INT_PTR CQSP_ALL_POTION_1::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    BYTE byStatus = pObj->GetQuestStatus(m_dwID);
    if (byStatus != 1)
        return byStatus;
    INT_PTR nData = pObj->GetQuestData(m_dwID);
    if (!nData)
        return 0;
    RegisterPlayerHandlers(pObj, m_dwID, GetPlayerHandlers(pObj, m_dwID));
    return UpdateContents(pObj, 0);
}

// vf17: the talk tables are written before the flags; the first two handlers of a merchant are
// zeroed before its lookup (the third is not).
int CQSP_ALL_POTION_1::Slot17()
{
    DWORD dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    m_dwID = dwID;
    if (!dwID)
        return 0;
    memcpy(m_aapszTalk, s_aapszTalk, sizeof(m_aapszTalk));
    m_by2D = 1;
    m_byGlobalEvent = 1;
    for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
    {
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(g_apszQSPPotionNPC[i]);
        m_apNPC[i] = pChar;
        DWORD_PTR* pHandler = m_aadwHandler[i];
        pHandler[0] = 0;
        pHandler[1] = 0;
        if (!pChar)
            continue;
        IGObj* pNPC = pChar;
        pHandler[0] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 18);
        pHandler[1] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        pHandler[2] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        RegisterAtNPC(g_apszQSPPotionNPC[i]);
    }
    return LoadReward(m_dwID, this) != 0;
}

// vf20
void CQSP_ALL_POTION_1::SendNpcIDs(IGObj* pObj)
{
    QuestScript::SendNpcIDs(pObj, m_dwID, m_vecNPCName);
}

// vf21 (0x88B490)
int CQSP_ALL_POTION_1::RegisterAtNPC(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// sub_88B230
DWORD_PTR CQSP_ALL_POTION_1::GetTalkHandler(IGObj* pNPC)
{
    for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
    {
        if ((IGObj*)m_apNPC[i] == pNPC)
            return m_aadwHandler[i][1];
    }
    BSAssertFail();
    return 0;
}

// sub_88B260
const char* CQSP_ALL_POTION_1::GetTalkText(IGObj* pNPC, int nIndex)
{
    for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
    {
        if ((IGObj*)m_apNPC[i] == pNPC)
            return m_aapszTalk[i][nIndex];
    }
    BSAssertFail();
    return NULL;
}

// sub_88C1A0: the quest data is fetched and not used.
int CQSP_ALL_POTION_1::StartQuest(IGObj* pPlayer)
{
    pPlayer->GetQuestData(m_dwID);
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pPlayer, m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
    RegisterPlayerHandlers(pPlayer, m_dwID, pHandlers);
    UpdateContents(pPlayer, 1);
    pPlayer->UpdateQuestStartDataAll(m_dwID);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
    return 0;   // eax: LogChar's (void)
}

// sub_88C270
int CQSP_ALL_POTION_1::CloseQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    return pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
}

// sub_88C300: the dropped quest gets status 4 (not 6). A failed deletion returns
// BSAssertFail's eax.
int CQSP_ALL_POTION_1::DropQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    if (!DeleteAllItems(pPlayer, s_pszItem02))
        return 0;
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    return 0;   // eax: LogChar's (void)
}

// sub_88C430
int CQSP_ALL_POTION_1::UpdateContents(IGObj* pPlayer, DWORD dwArg)
{
    INT_PTR nData = pPlayer->GetQuestData(m_dwID);
    if (!nData)
        return 0;
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 1)
        return byStatus;
    int nCount = InquireItem(pPlayer, s_pszItem02, 2, (DWORD)-1);
    return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)"SN_CON_QSP_ALL_POTION_1",
                                              1, (DWORD)nCount, 0, 0, 1, dwArg);
}

// sub_88C4A0
int CQSP_ALL_POTION_1::LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_1* pQuest)
{
    return LoadRewardGroups(dwQuestID, pQuest->m_pReward);
}

// vf04 (0x88B630; C140 porter). The reward block deleted (sQuestReward's destructor sub_871CF0) and
// cleared. The binary returns nothing (0 here).
int CQSP_ALL_POTION_1::Slot04()
{
    if (m_pReward)
    {
        delete m_pReward;
        m_pReward = NULL;
    }
    return 0;
}

// vf02 (C141). The objects of the events: 1 / 11 / 18 (NPC, player), 4 (player, monster), 5 (-,
// player), 6 (monster, player), 8 / 9 / 21 (player). Every talk needs level 20. The binary
// returns a char (the callers read al); the rewrite returns the whole value of the call.
INT_PTR CQSP_ALL_POTION_1::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
                                      DWORD_PTR dwPlayer)
{
    IGObj* pArg1 = (IGObj*)dwArg1;
    IGObj* pArg4 = (IGObj*)dwPlayer;
    switch (dwEvent)
    {
    case 1:
    {
        IGObj* pNPC = pArg1;
        IGObj* pPlayer = pArg4;
        sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
        // eax: the menu context (kind 0: the talk starts with event 18).
        if (!dwKind)
            return (INT_PTR)pCtx;
        if (pPlayer->GetLevel() < 20)
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        const char* pszOk = "SN_TALK_COMMON_OK";
        switch (pCtx->m_dwPage)
        {
        case 0:
        {
            if (dwKind != 2)
            {
                pPlayer->TerminateMenu();
                return 0;
            }
            DWORD dwResponse = pCtx->m_dwResponse;
            if (dwResponse == 5)
            {
                if (!IsInProgress(pPlayer, m_dwID))
                {
                    pCtx->m_dwPage = 2;
                    const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
                    DWORD_PTR dwHandler = GetTalkHandler(pNPC);
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 0), apszAnswer, 2, dwHandler);
                }
                if ((unsigned int)InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1) > 29)
                {
                    pCtx->m_dwPage = 1;
                    DWORD_PTR dwHandler = GetTalkHandler(pNPC);
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 5), &pszOk, 1, dwHandler);
                }
                int nHerb = InquireItem(pPlayer, s_pszItem02, 2, (DWORD)-1);
                if (nHerb < 10)
                {
                    pCtx->m_dwPage = 1;
                    DWORD_PTR dwHandler = GetTalkHandler(pNPC);
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 1), &pszOk, 1, dwHandler);
                }
                int nUnits = nHerb / 10;
                if (nUnits)
                {
                    int nHeld = InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1);
                    if (nHeld + nUnits > 30)
                        nUnits = 30 - nHeld;
                }
                // BUG(GS-3711): the potions are added with AddItem_EXT's dry-run mode (argument
                // 7 = 1): the herbs are taken and no potion is given (as CQSP_ALL_POTION_2).
                BOOL bOk = TRUE;
                int nDelete = 10 * nUnits;
                DWORD dwCursor = 0;
                while (nDelete > 0)
                {
                    int nStack = InquireItem(pPlayer, s_pszItem02, 1, dwCursor);
                    int nSlot = InquireItem(pPlayer, s_pszItem02, 0, dwCursor);
                    dwCursor = (DWORD)nSlot;
                    if (!nStack)
                    {
                        bOk = FALSE;
                        break;
                    }
                    if (nStack <= nDelete)
                    {
                        if (DeleteItem(pPlayer, nSlot, nStack, 1) != 1)
                        {
                            bOk = FALSE;
                            break;
                        }
                        nDelete -= nStack;
                    }
                    else
                    {
                        if (DeleteItem(pPlayer, nSlot, nDelete, 1) != 1)
                        {
                            bOk = FALSE;
                            break;
                        }
                        nDelete = 0;
                    }
                }
                for (int nLeft = nUnits; bOk && nLeft > 0; )
                {
                    int nCount = nLeft >= 5 ? 5 : nLeft;
                    DWORD dwResult = 0;
                    pPlayer->AddItem_EXT(0, s_pszItem01, nCount, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
                    if ((WORD)dwResult != 1)
                        bOk = FALSE;
                    nLeft -= nCount;
                }
                if (!bOk)
                {
                    pCtx->m_dwPage = 1;
                    DWORD_PTR dwHandler = GetTalkHandler(pNPC);
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 2), &pszOk, 1, dwHandler);
                }
                pCtx->m_dwPage = 4;
                DWORD_PTR dwHandler = GetTalkHandler(pNPC);
                return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)GetTalkText(pNPC, 3),
                                                 dwHandler);
            }
            if (dwResponse != 6)
                return (int)(dwResponse - 6);
            if (InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1))
            {
                CMsg* pMsg = pPlayer->AllocMsgForPeer(0x3204);
                return pPlayer->SendMsgToPeer(pMsg);
            }
            pCtx->m_dwPage = 3;
            DWORD_PTR dwHandler = GetTalkHandler(pNPC);
            return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 4), &pszOk, 1, dwHandler);
        }
        case 1:
            pPlayer->TerminateMenu();
            return 0;
        case 2:
        {
            if (dwKind == 1)
            {
                pPlayer->TerminateMenu();
                return 0;
            }
            DWORD dwResponse = pCtx->m_dwResponse;
            if (dwResponse == 5)
            {
                int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
                if (nResult != 1)
                    return nResult;
                StartQuest(pPlayer);
                pPlayer->TerminateMenu();
                return 0;
            }
            if (dwResponse != 6)
                return (int)(dwResponse - 6);
            // fall through to page 3
        }
        case 3:
        {
            pCtx->m_dwPage = 0;
            const char* apszAnswer[2] = { "SN_QSP_ALL_POTION_1", "SN_TALK_QSP_ALL_POTION_1_07" };
            return ShowMenu(pPlayer, m_dwID, s_pszFirstTalk, apszAnswer, 2, GetTalkHandler(pNPC));
        }
        case 4:
        {
            int nResult = ExchangeGroupItems(pPlayer);
            if (!nResult)
                return 0;
            return CloseQuest(pPlayer);
        }
        default:
            return (int)pCtx->m_dwPage;
        }
    }
    case 4:
    {
        // A monster killed: below 300 herbs the drop chance is 5% of the experience level rate
        // (Zoe with percent * 100); a hit gives the monster a handler of its event 6 and the
        // result 1, else the result 2.
        IGObj* pPlayer = pArg1;
        IGObj* pMonster = pArg4;
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
        {
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 8)
                return byStatus;
        }
        if ((unsigned int)InquireItem(pPlayer, s_pszItem02, 2, (DWORD)-1) >= 300)
            return pPlayer->SetEventResultInfo(m_dwID, 6, 2);
        // The constant is the double of the float 0.05 (dbl_B45F60); x87 precision is not
        // reproduced.
        float fRate = (float)((double)g_pEventGameServer->GetExpLevelRate(
                                  (CGObjChar*)pPlayer, (CGObjChar*)pMonster) * (double)0.05f);
        if (pPlayer->Zoe(2, 0, m_dwID, (DWORD)(int)(fRate * 100.0)))
        {
            pMonster->RegisterEventHandler(1, m_dwID, 6);
            return pPlayer->SetEventResultInfo(m_dwID, 6, 1);
        }
        return pPlayer->SetEventResultInfo(m_dwID, 6, 2);
    }
    case 5:
        StartQuest(pArg4);
        pArg4->TerminateMenu();
        return 0;
    case 6:
    {
        // The monster drops one herb for a player of level 20 and up in progress.
        IGObj* pMonster = pArg1;
        IGObj* pPlayer = pArg4;
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        if (pPlayer->GetQuestStatus(m_dwID) != 1 && pPlayer->GetQuestStatus(m_dwID) != 7)
        {
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 8)
                return byStatus;
        }
        BYTE byLevel = pPlayer->GetLevel();
        if (byLevel < 20)
            return byLevel;
        return pMonster->ForceDropItem((DWORD_PTR)s_pszItem02, 1, pPlayer->GetGameID(), 0, 0,
                                       0, 0, 0);
    }
    case 8:
        return DropQuest(pArg1);
    case 9:
    case 21:
        return UpdateContents(pArg1, 0);
    case 11:
    {
        BYTE byLevel = pArg4->GetLevel();
        if (byLevel < 20)
            return byLevel;
        return pArg1->SetAvailableInteractionPerGObj(10);
    }
    case 18:
    {
        IGObj* pNPC = pArg1;
        IGObj* pPlayer = pArg4;
        if (pPlayer->GetLevel() < 20)
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
        pCtx->m_dwPage = 0;
        const char* apszAnswer[2] = { "SN_QSP_ALL_POTION_1", "SN_TALK_QSP_ALL_POTION_1_07" };
        return ShowMenu(pPlayer, m_dwID, s_pszFirstTalk, apszAnswer, 2, GetTalkHandler(pNPC));
    }
    case 60:
    {
        if (!m_pReward)
            return 0;
        // BUG(GS-2455): the chosen reward item is looked up by the quest ID (find, 0x5A2090), as
        // in QNO_WC_PRIEST3_1 and CQSP_ALL_POTION_2 / 3.
        sQuestReward::ItemMap::iterator it = m_pReward->m_mapItem.find(m_dwID);
        if (it == m_pReward->m_mapItem.end())
            return 1;   // eax: the iterator compare's TRUE
        sQuestRewardItem* pItem = it->second;
        if (pItem && m_pReward->m_byType == 1)
            pItem->m_dw08 = 1;
        return (INT_PTR)pItem;
    }
    default:
        // eax: dwEvent - 1 (its low byte is returned).
        return (int)(dwEvent - 1);
    }
}

// sub_88C980 (C141). Group 5 is looked up with find (0x5A2090, named STL_tree_LowerBound_3 in the
// database). The result of QSP_DeleteItemCount is not checked.
int CQSP_ALL_POTION_1::ExchangeGroupItems(IGObj* pPlayer)
{
    if (!m_pReward)
        return 0;
    sQuestReward::GroupMap::iterator it = m_pReward->m_mapGroup.find(5);
    if (it == m_pReward->m_mapGroup.end())
        return 0;
    std::vector<sQuestRewardGroupItem*>* pVec = it->second;
    for (std::vector<sQuestRewardGroupItem*>::iterator itItem = pVec->begin();
         itItem != pVec->end(); ++itItem)
    {
        sQuestRewardGroupItem* pItem = *itItem;
        const char* pszCodeName = pItem->m_str00.c_str();
        const char* pszRentCodeName = pItem->m_strRentCodeName.c_str();
        if (!g_pGameReferenceData)
            BSAssertFail();
        const RefObjItem* pRef = (const RefObjItem*)((CReferenceData*)g_pGameReferenceData)
                                     ->FindRefObj((int)pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        const char* pszItem = pRef->CodeName128.c_str();
        int nMaxStack = pRef->MaxStack;
        int nPerUnit = (int)pItem->m_dw1C;
        int nUnits = InquireItem(pPlayer, pszCodeName, 2, (DWORD)-1) / nPerUnit;
        int nHeld = InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1);
        if (nUnits >= 30 - nHeld)
            nUnits = 30 - nHeld;
        int nStacks = nUnits / nMaxStack;
        int nRest = nUnits % nMaxStack;
        for (int i = 0; i < nStacks; ++i)
        {
            DWORD dwSlot;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
                return 0;
            QSP_DeleteItemCount(nMaxStack * nPerUnit, pPlayer, pszCodeName);
            if (!QSP_GivePotionItem(nMaxStack, pPlayer, pszItem, pszRentCodeName))
                return 0;
        }
        if (nRest)
        {
            DWORD dwSlot;
            if (!pPlayer->FindEmptySlotNum(0, (DWORD_PTR)&dwSlot))
                return 0;
            QSP_DeleteItemCount(nPerUnit * nRest, pPlayer, pszCodeName);
            if (!QSP_GivePotionItem(nRest, pPlayer, pszItem, pszRentCodeName))
                return 0;
        }
    }
    return 1;
}
