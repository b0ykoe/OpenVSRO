#include "SR_GameServer/Quest/QSP_ALL_POTION_2.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"            // RefObjItem::MaxStack
#include "ServerCommon/ReferenceData.h"         // CReferenceData::FindRefObj
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward

// QSP_ALL_POTION_2.cpp: the quest object of QSP_ALL_POTION_2 (0x88CBF0 .. 0x88E670): the helper
// sub_88CBF0 and CQSP_ALL_POTION_2 (chunk 125).

using namespace QuestScript;

namespace
{

const char* const s_pszPotion = "ITEM_QSP_ALL_POTION_2_01";
const char* const s_pszHerb = "ITEM_QSP_ALL_POTION_2_02";
const char* const s_pszPotion1 = "ITEM_QSP_ALL_POTION_1_01";
const char* const s_pszFirstTalk = "SN_TALK_QSP_ALL_POTION_2_01";

// The talk texts of both merchants (slot 17 writes them one by one).
const char* const s_aapszTalk[QSP_POTION2_NPC_COUNT][5] =
{
    { "SN_TALK_QSP_ALL_POTION_2_02", "SN_TALK_QSP_ALL_POTION_2_03", "SN_TALK_QSP_ALL_POTION_2_04",
      "SN_TALK_QSP_ALL_POTION_2_05", "SN_TALK_QSP_ALL_POTION_2_08" },
    { "SN_TALK_QSP_ALL_POTION_2_02", "SN_TALK_QSP_ALL_POTION_2_03", "SN_TALK_QSP_ALL_POTION_2_04",
      "SN_TALK_QSP_ALL_POTION_2_05", "SN_TALK_QSP_ALL_POTION_2_08" },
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

// sub_88CBF0. DelItem_EXT writes its result into the checked WORD.
BOOL QSP_DeleteItemCount(int nCount, IGObj* pObj, const char* pszCodeName)
{
    DWORD dwChecked = 0;
    while (nCount > 0)
    {
        int nStack = pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 1, (DWORD)-1, 1);
        if (!nStack)
            return FALSE;
        int nSlot = pObj->InquireSameItem(0, (DWORD_PTR)pszCodeName, 0, (DWORD)-1, 1);
        if (nCount < nStack)
        {
            pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nCount, (DWORD_PTR)&dwChecked, 0, 0);
            if ((WORD)dwChecked == 1)
                return TRUE;
            BSAssertFail();
            return FALSE;
        }
        pObj->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nStack, (DWORD_PTR)&dwChecked, 0, 0);
        if ((WORD)dwChecked != 1)
        {
            BSAssertFail();
            return FALSE;
        }
        nCount -= nStack;
    }
    return TRUE;
}

// sub_88CD20 (chunk 137)
CQSP_ALL_POTION_2 g_QSP_ALL_POTION_2("QSP_ALL_POTION_2");

CQSP_ALL_POTION_2::CQSP_ALL_POTION_2(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pReward = new sQuestReward;
}

// sub_88CDD0
DWORD_PTR CQSP_ALL_POTION_2::GetTalkHandler(IGObj* pNPC)
{
    for (int i = 0; i < QSP_POTION2_NPC_COUNT; ++i)
    {
        if ((IGObj*)m_apNPC[i] == pNPC)
            return m_aadwHandler[i][1];
    }
    BSAssertFail();
    return 0;
}

// sub_88CE00
const char* CQSP_ALL_POTION_2::GetTalkText(IGObj* pNPC, int nIndex)
{
    for (int i = 0; i < QSP_POTION2_NPC_COUNT; ++i)
    {
        if ((IGObj*)m_apNPC[i] == pNPC)
            return m_aapszTalk[i][nIndex];
    }
    BSAssertFail();
    return NULL;
}

// vf17: the talk tables are written around the flags (the binary's order: [n][0..1], the
// flags, [n][2..4]); the first two handlers of a merchant are zeroed before its lookup (the
// third is not).
int CQSP_ALL_POTION_2::Slot17()
{
    DWORD dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    m_dwID = dwID;
    if (!dwID)
        return 0;
    memcpy(m_aapszTalk, s_aapszTalk, sizeof(m_aapszTalk));
    m_by2D = 1;
    m_byGlobalEvent = 1;
    for (int i = 0; i < QSP_POTION2_NPC_COUNT; ++i)
    {
        const char* pszNPC = g_apszQSPPotionNPC[QSP_POTION2_NPC_FIRST + i];
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(pszNPC);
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
        RegisterAtNPC(pszNPC);
    }
    return LoadReward(m_dwID, this) != 0;
}

// vf21 (0x88CF70)
int CQSP_ALL_POTION_2::RegisterAtNPC(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// vf04 (0x88D110). The binary returns nothing (0 here).
int CQSP_ALL_POTION_2::Slot04()
{
    if (m_pReward)
    {
        delete m_pReward;
        m_pReward = NULL;
    }
    return 0;
}

// vf20 (0x88D140)
void CQSP_ALL_POTION_2::SendNpcIDs(IGObj* pObj)
{
    QuestScript::SendNpcIDs(pObj, m_dwID, m_vecNPCName);
}

// vf02. The objects of the events: 1 / 11 / 18 (NPC, player), 4 (player, monster), 5 (-,
// player), 6 (monster, player), 8 / 9 / 21 (player). Every talk needs level 20.
INT_PTR CQSP_ALL_POTION_2::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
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
            if (dwResponse == 6)
            {
                if (InquireItem(pPlayer, s_pszPotion, 2, (DWORD)-1) > 0)
                {
                    CMsg* pMsg = pPlayer->AllocMsgForPeer(0x3204);
                    return pPlayer->SendMsgToPeer(pMsg);
                }
                pCtx->m_dwPage = 3;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 4), &pszOk, 1,
                                GetTalkHandler(pNPC));
            }
            if (dwResponse != 5)
                return (int)(dwResponse - 6);
            if (!IsInProgress(pPlayer, m_dwID))
            {
                pCtx->m_dwPage = 2;
                const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 0), apszAnswer, 2,
                                GetTalkHandler(pNPC));
            }
            unsigned int nPotion1 = (unsigned int)InquireItem(pPlayer, s_pszPotion1, 2, (DWORD)-1);
            if (nPotion1 > 29)
                return (int)nPotion1;
            int nHerb = InquireItem(pPlayer, s_pszHerb, 2, (DWORD)-1);
            if (nHerb < 10)
            {
                pCtx->m_dwPage = 1;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 1), &pszOk, 1,
                                GetTalkHandler(pNPC));
            }
            int nUnits = nHerb / 10;
            int nGive = nUnits;
            if (nUnits)
            {
                int nHeld = InquireItem(pPlayer, s_pszPotion1, 2, (DWORD)-1);
                if (nHeld + nUnits > 30)
                    nGive = 30 - nHeld;
            }
            // BUG(GS-3711): ten herbs per unit are deleted even when the 30 cap gives fewer
            // potions, and the potions are added with AddItem_EXT's dry-run mode (argument 7 = 1):
            // the herbs are taken and no potion is given (with a potion stack to merge into, the
            // dry run fails and the talk shows the failure page after the herbs are gone).
            BOOL bOk = TRUE;
            int nDelete = 10 * nUnits;
            DWORD dwCursor = 0;
            while (nDelete > 0)
            {
                int nStack = InquireItem(pPlayer, s_pszHerb, 1, dwCursor);
                int nSlot = InquireItem(pPlayer, s_pszHerb, 0, dwCursor);
                dwCursor = (DWORD)nSlot;
                if (!nStack)
                {
                    bOk = FALSE;
                    break;
                }
                DWORD dwResult = 0;
                if (nStack > nDelete)
                {
                    pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nDelete, (DWORD_PTR)&dwResult,
                                         0, 1);
                    if ((WORD)dwResult != 1)
                    {
                        bOk = FALSE;
                        break;
                    }
                    nDelete = 0;
                }
                else
                {
                    pPlayer->DelItem_EXT(0, (DWORD)nSlot, (DWORD)nStack, (DWORD_PTR)&dwResult,
                                         0, 1);
                    if ((WORD)dwResult != 1)
                    {
                        bOk = FALSE;
                        break;
                    }
                    nDelete -= nStack;
                }
            }
            for (int nLeft = nGive; bOk && nLeft > 0; )
            {
                int nCount = nLeft >= 5 ? 5 : nLeft;
                DWORD dwResult = 0;
                pPlayer->AddItem_EXT(0, s_pszPotion, nCount, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
                if ((WORD)dwResult != 1)
                    bOk = FALSE;
                nLeft -= nCount;
            }
            if (!bOk)
            {
                pCtx->m_dwPage = 1;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 2), &pszOk, 1,
                                GetTalkHandler(pNPC));
            }
            pCtx->m_dwPage = 4;
            DWORD_PTR dwHandler = GetTalkHandler(pNPC);
            return pPlayer->ShowRewardWindow(m_dwID, 4, (DWORD_PTR)GetTalkText(pNPC, 3),
                                             dwHandler);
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
            const char* apszAnswer[2] = { "SN_QSP_ALL_POTION_1", "SN_TALK_QSP_ALL_POTION_2_07" };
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
        // A monster killed: the drop chance is 5% of the experience level rate (Zoe with
        // percent * 100); a hit gives the monster a handler of its event 6.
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
        // The constant is the double of the float 0.05 (dbl_B45F60); x87 precision is not
        // reproduced.
        float fRate = (float)((double)g_pEventGameServer->GetExpLevelRate(
                                  (CGObjChar*)pPlayer, (CGObjChar*)pMonster) * (double)0.05f);
        int nResult = pPlayer->Zoe(2, 0, m_dwID, (DWORD)(int)(fRate * 100.0));
        if (!nResult)
            return 0;
        return (INT_PTR)pMonster->RegisterEventHandler(1, m_dwID, 6);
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
        return pMonster->ForceDropItem((DWORD_PTR)s_pszHerb, 1, pPlayer->GetGameID(), 0, 0,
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
        const char* apszAnswer[2] = { "SN_QSP_ALL_POTION_1", "SN_TALK_QSP_ALL_POTION_2_07" };
        return ShowMenu(pPlayer, m_dwID, s_pszFirstTalk, apszAnswer, 2, GetTalkHandler(pNPC));
    }
    case 60:
    {
        if (!m_pReward)
            return 0;
        // BUG(GS-2455): the chosen reward item is looked up by the quest ID (find, 0x5A2090), as
        // in QNO_WC_PRIEST3_1 and CQSP_ALL_POTION_3.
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

// vf03
INT_PTR CQSP_ALL_POTION_2::OnAccepted(CGObjPC* pPC)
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

// sub_88DBE0: the quest data is fetched and not used.
int CQSP_ALL_POTION_2::StartQuest(IGObj* pPlayer)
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

// sub_88C270 (CQSP_ALL_POTION_1::CloseQuest's code)
int CQSP_ALL_POTION_2::CloseQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    return pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
}

// sub_88DCB0: the dropped quest gets status 4 (not 6). A failed deletion returns
// BSAssertFail's eax.
int CQSP_ALL_POTION_2::DropQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    if (!DeleteAllItems(pPlayer, s_pszHerb))
        return 0;
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    return 0;   // eax: LogChar's (void)
}

// sub_88DDE0
int CQSP_ALL_POTION_2::UpdateContents(IGObj* pPlayer, DWORD dwArg)
{
    INT_PTR nData = pPlayer->GetQuestData(m_dwID);
    if (!nData)
        return 0;
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 1)
        return byStatus;
    int nCount = InquireItem(pPlayer, s_pszHerb, 2, (DWORD)-1);
    return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)"SN_CON_QSP_ALL_POTION_2",
                                              1, (DWORD)nCount, 0, 0, 1, dwArg);
}

// sub_88DE50
int CQSP_ALL_POTION_2::LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_2* pQuest)
{
    return LoadRewardGroups(dwQuestID, pQuest->m_pReward);
}

// sub_88E330. Group 0 is looked up with find (0x5A2090, named STL_tree_LowerBound_3 in the
// database). BUG(GS-3712): LoadRewardGroups (sub_88DE50) skips group 0, so the group is never
// there and the exchange of talk page 4 always fails (the quest is never closed there).
int CQSP_ALL_POTION_2::ExchangeGroupItems(IGObj* pPlayer)
{
    if (!m_pReward)
        return 0;
    sQuestReward::GroupMap::iterator it = m_pReward->m_mapGroup.find(0);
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
        int nHeld = InquireItem(pPlayer, s_pszPotion1, 2, (DWORD)-1);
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

// sub_88E5A0 (C137; count in ebx, player in edi, code name and rent code name pushed): CBasicQuest::
// GiveItem's code (vf99) without the test flag: AddItem_EXT with the rent code name only when it
// is a known binding option entry; 1 on the WORD result 1, else logged and 0. The result slot
// is the stack slot of the code name argument (its low WORD is read when AddItem_EXT does not
// write it).
int QSP_GivePotionItem(int nCount, IGObj* pPlayer, const char* pszCodeName,
                       const char* pszRentCodeName)
{
    DWORD dwResult = (DWORD)(DWORD_PTR)pszCodeName;
    if (!GetSingleton_CGameReferenceData()->FindRentItem(pszRentCodeName))
        pPlayer->AddItem_EXT(0, pszCodeName, nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0, 0);
    else
        pPlayer->AddItem_EXT(0, pszCodeName, nCount, &dwResult, 0, 0, 0, 0, 0, 1, 0,
                             (INT_PTR)pszRentCodeName);
    if ((WORD)dwResult == 1)
        return 1;
    g_pEventGameServer->Log(0x1000000, " don`t have QuestItem! CharName[%s] PayQuestItem code[%d]",
                            pPlayer->GetCharName(), (WORD)dwResult);
    return 0;
}
