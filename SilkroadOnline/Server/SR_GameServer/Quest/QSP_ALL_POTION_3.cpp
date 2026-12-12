#include "SR_GameServer/Quest/QSP_ALL_POTION_3.h"

#include <string.h>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward (Slot04, C140)
#include "SR_GameServer/Quest/QSP_ALL_POTION_2.h"   // QSP_DeleteItemCount

// QSP_ALL_POTION_3.cpp: the quest object of QSP_ALL_POTION_3 (0x88E670 .. 0x8903A0).

// Util_StrCompareLocale (0x426F30; defined in GObjPC_2.cpp): 0 when the strings are equal.
int Util_StrCompareLocale(const char* psz1, const char* psz2);

using namespace QuestScript;

namespace
{

const char* const s_pszItem01 = "ITEM_QSP_ALL_POTION_3_01";

// The talk texts of every merchant (slot 17 writes them one by one).
const char* const s_aapszTalk[QSP_POTION_NPC_COUNT][8] =
{
    { "SN_TALK_QSP_ALL_POTION_3_01", "SN_TALK_QSP_ALL_POTION_3_02", "SN_TALK_QSP_ALL_POTION_3_03",
      "SN_TALK_QSP_ALL_POTION_3_04", "SN_TALK_QSP_ALL_POTION_3_05", "SN_TALK_QSP_ALL_POTION_3_06",
      "SN_TALK_QSP_ALL_POTION_3_12", "SN_TALK_QSP_ALL_POTION_3_13" },
    { "SN_TALK_QSP_ALL_POTION_3_01", "SN_TALK_QSP_ALL_POTION_3_02", "SN_TALK_QSP_ALL_POTION_3_03",
      "SN_TALK_QSP_ALL_POTION_3_04", "SN_TALK_QSP_ALL_POTION_3_05", "SN_TALK_QSP_ALL_POTION_3_06",
      "SN_TALK_QSP_ALL_POTION_3_12", "SN_TALK_QSP_ALL_POTION_3_13" },
    { "SN_TALK_QSP_ALL_POTION_3_14", "SN_TALK_QSP_ALL_POTION_3_15", "SN_TALK_QSP_ALL_POTION_3_16",
      "SN_TALK_QSP_ALL_POTION_3_17", "SN_TALK_QSP_ALL_POTION_3_18", "SN_TALK_QSP_ALL_POTION_3_19",
      "SN_TALK_QSP_ALL_POTION_3_20", "SN_TALK_QSP_ALL_POTION_3_13" },
    { "SN_TALK_QSP_ALL_POTION_3_21", "SN_TALK_QSP_ALL_POTION_3_22", "SN_TALK_QSP_ALL_POTION_3_23",
      "SN_TALK_QSP_ALL_POTION_3_24", "SN_TALK_QSP_ALL_POTION_3_25", "SN_TALK_QSP_ALL_POTION_3_26",
      "SN_TALK_QSP_ALL_POTION_3_26", "SN_TALK_QSP_ALL_POTION_3_26" },
    { "SN_TALK_QSP_ALL_POTION_3_21", "SN_TALK_QSP_ALL_POTION_3_22", "SN_TALK_QSP_ALL_POTION_3_23",
      "SN_TALK_QSP_ALL_POTION_3_24", "SN_TALK_QSP_ALL_POTION_3_25", "SN_TALK_QSP_ALL_POTION_3_26",
      "SN_TALK_QSP_ALL_POTION_3_27", "SN_TALK_QSP_ALL_POTION_3_28" },
};

const char* const s_apszCommon[QSP_POTION3_TEXT_COUNT] =
{
    "SN_TALK_COMMON_OK", "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY",
    "SN_TALK_COMMON_PREVIOUS", "SN_TALK_COMMON_NEXT", "SN_TALK_COMMON_REWARD"
};

const char* const s_apszNPCTitle[QSP_POTION_NPC_COUNT] =
{
    "SN_NPC_CH_POTION_QS", "SN_NPC_WC_POTION_QS", "SN_NPC_KT_POTION_QS", "SN_NPC_EU_POTION_QS",
    "SN_NPC_CA_POTION_QS"
};

// The player handlers of the events 4, 9, 15 and 21.
void RegisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID, sQuestPlayerHandlers* pHandlers)
{
    pHandlers->m_dwEvent04 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 4);
    pHandlers->m_dwEvent09 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 9);
    pHandlers->m_dwEvent15 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 15);
    pHandlers->m_dwEvent21 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 21);
}

void UnregisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID)
{
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pObj, dwQuestID);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent04);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent09);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent15);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent21);
}

}  // namespace

// sub_88E700 (chunk 98)
CQSP_ALL_POTION_3 g_QSP_ALL_POTION_3("QSP_ALL_POTION_3");

CQSP_ALL_POTION_3::CQSP_ALL_POTION_3(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pReward = new sQuestReward;
    m_nRequired = 0;
}

// vf02. The objects of the events: 1 / 11 (NPC, player), 4 (player, monster), 5 (-, player),
// 6 (monster, player), 8 (player), 9 / 15 (player, item), 21 (player, item code name).
INT_PTR CQSP_ALL_POTION_3::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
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
        int nNPC = 0;
        BOOL bFound = FALSE;
        for (; nNPC < QSP_POTION_NPC_COUNT; ++nNPC)
        {
            if ((IGObj*)m_apNPC[nNPC] == pNPC)
            {
                bFound = TRUE;
                break;
            }
        }
        // The merchant talks while the composite item is used in a gold time (or uses are
        // left). nNPC is 5 when the NPC was not found (then bFound ends the talk first).
        BOOL bGoldTime = pPlayer->IsQuestByCompositeItem(m_dwID) &&
                         pPlayer->IsUsingBunusTimeOfGoldTimeItem();
        if (!bGoldTime && !pPlayer->GetRemainCountOfQuestByCompositeItem(m_dwID))
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        if (!bFound)
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        DWORD_PTR dwHandler = m_aadwHandler[nNPC][0];
        const char** ppszOk = &m_apszCommon[QSP_POTION3_TEXT_OK];
        if (dwKind == 0)
        {
            if (pPlayer->GetQuestStatus(m_dwID) == 4)
            {
                pCtx->m_dwPage = 1;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 0),
                                &m_apszCommon[QSP_POTION3_TEXT_ACCEPT], 2, dwHandler);
            }
            if (IsInProgress(pPlayer, m_dwID))
            {
                if (InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1) < 100)
                {
                    pCtx->m_dwPage = 0;
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 3), ppszOk, 1, dwHandler);
                }
                const char* apszAnswer[5] =
                {
                    "SN_TALK_QSP_ALL_POTION_3_07", "SN_TALK_QSP_ALL_POTION_3_08",
                    "SN_TALK_QSP_ALL_POTION_3_09", "SN_TALK_QSP_ALL_POTION_3_10",
                    "SN_TALK_QSP_ALL_POTION_3_11"
                };
                pCtx->m_dwPage = 10;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 5), apszAnswer, 5, dwHandler);
            }
            BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
            if (byStatus != 2)
                return byStatus;
            pCtx->m_dwPage = 3;
            return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 3), ppszOk, 1, dwHandler);
        }
        if (dwKind == 1)
        {
            pPlayer->TerminateMenu();
            return 0;
        }
        if (dwKind != 2)
            return (int)(dwKind - 2);
        if (pPlayer->GetQuestStatus(m_dwID) == 4)
        {
            switch (pCtx->m_dwPage)
            {
            case 1:
            {
                DWORD dwResponse = pCtx->m_dwResponse;
                pCtx->m_dwPage = 2;
                if (dwResponse != 5)
                    return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 2), ppszOk, 1, dwHandler);
                int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
                if (nResult != 1)
                    return nResult;
                StartQuest(pPlayer);
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 1), ppszOk, 1, dwHandler);
            }
            case 2:
            case 20:
                pPlayer->TerminateMenu();
                return 0;
            default:
                return (int)(pCtx->m_dwPage - 20);
            }
        }
        switch (pCtx->m_dwPage)
        {
        case 0:
        case 2:
            pPlayer->TerminateMenu();
            return 0;
        case 10:
        {
            if (!CheckPayCount((int)(pCtx->m_dwResponse - 5), pPlayer))
            {
                pCtx->m_dwPage = 0;
                return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 4), ppszOk, 1, dwHandler);
            }
            if (PayReward(pPlayer, m_nRequired) == 1)
            {
                if (!pPlayer->UseQuestByCompositeItem(m_dwID))
                {
                    BSAssertFail();
                    g_pEventGameServer->Log(
                        0x2000000,
                        "fail UseQuestByCompositeItem. because don`t have QuestData : %s[%d] - >%s",
                        m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
                }
                if (pPlayer->GetQuestAchievementCount(m_dwID) == 2)
                    pPlayer->SetQuestAchievementCount(m_dwID, 0);
                else
                    pPlayer->AddQuestAchievementCount(m_dwID);
                CloseQuest(pPlayer);
                pPlayer->SaveQuestNow(m_dwID);
            }
            else
            {
                g_pEventGameServer->Log(
                    0x2000000, "fail pay quest. because don`t have QuestData : %s[%d] - >%s",
                    m_strCodeName.c_str(), m_dwID, pPlayer->GetCharName());
            }
            pCtx->m_dwPage = 20;
            return ShowMenu(pPlayer, m_dwID, GetTalkText(pNPC, 6), ppszOk, 1, dwHandler);
        }
        case 20:
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_COMMON_END", 1, 0);
            pPlayer->TerminateMenu();
            return 0;
        default:
            return (int)pCtx->m_dwPage;
        }
    }
    case 4:
    {
        // A monster killed: the drop chance is 5% of the experience level rate (Zoe with
        // percent * 100); below 500 items held the monster gets a handler of its event 6.
        IGObj* pPlayer = pArg1;
        IGObj* pMonster = pArg4;
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        if (!IsInProgress(pPlayer, m_dwID))
            return 0;
        // The constant is the double of the float 0.05 (dbl_B45F60); x87 precision is not
        // reproduced.
        float fRate = (float)((double)g_pEventGameServer->GetExpLevelRate(
                                  (CGObjChar*)pPlayer, (CGObjChar*)pMonster) * (double)0.05f);
        BOOL bDrop = pPlayer->Zoe(2, 0, m_dwID, (DWORD)(int)(fRate * 100.0)) != 0;
        DWORD dwCount = (DWORD)InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1);
        if (bDrop && dwCount < 500)
            pMonster->RegisterEventHandler(1, m_dwID, 6);
        if (dwCount >= 500)
            return pPlayer->SetEventResultInfo(m_dwID, 6, 2);
        return pPlayer->SetEventResultInfo(m_dwID, 6, 1);
    }
    case 5:
        StartQuest(pArg4);
        pArg4->TerminateMenu();
        return 0;
    case 6:
    {
        // The monster drops one quest item while the composite item is played in a premium
        // gold time with uses left.
        IGObj* pMonster = pArg1;
        IGObj* pPlayer = pArg4;
        if (!pPlayer->GetQuestData(m_dwID))
            return 0;
        if (!IsInProgress(pPlayer, m_dwID))
            return 0;
        if (!pPlayer->IsQuestByCompositeItem(m_dwID) || !pPlayer->IsUsingBunusTimeOfGoldTimeItem() ||
            !pPlayer->IsPremiumItemPlayState() ||
            !pPlayer->GetRemainCountOfQuestByCompositeItem(m_dwID))
        {
            return 0;
        }
        return pMonster->ForceDropItem((DWORD_PTR)s_pszItem01, 1, pPlayer->GetGameID(), 0,
                                       0, 0, 0, 0);
    }
    case 8:
        return DropQuest(pArg1);
    case 9:
    {
        IGObj* pItem = pArg4;
        if (!pItem || !pItem->IsItem())
            return 0;
        int nResult = Util_StrCompareLocale(pItem->GetCodeName(), s_pszItem01);
        if (nResult)
            return nResult;
        return UpdateContents(pArg1, 0);
    }
    case 11:
    {
        IGObj* pNPC = pArg1;
        IGObj* pPlayer = pArg4;
        DWORD bEnable = 0;
        for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
        {
            if ((IGObj*)m_apNPC[i] == pNPC)
            {
                if (pPlayer->IsQuestByCompositeItem(m_dwID) &&
                    pPlayer->GetRemainCountOfQuestByCompositeItem(m_dwID) > 0)
                {
                    bEnable = 1;
                }
                break;
            }
        }
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)pszName, bEnable);
    }
    case 15:
    {
        IGObj* pPlayer = pArg1;
        IGObj* pItem = pArg4;
        if (!pItem)
            return 0;
        int nResult = Util_StrCompareLocale(pItem->GetCodeName(), s_pszItem01);
        if (nResult)
            return nResult;
        nResult = InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1);
        if (nResult < 500)
            return nResult;
        return pPlayer->SetEventResult(0);
    }
    case 21:
    {
        // dwPlayer is the code name of the item here.
        const char* pszCodeName = (const char*)dwPlayer;
        if (!pszCodeName)
            return 0;
        int nResult = Util_StrCompareLocale(pszCodeName, s_pszItem01);
        if (nResult)
            return nResult;
        return UpdateContents(pArg1, 0);
    }
    case 60:
    {
        if (!m_pReward)
            return 0;
        // BUG(GS-2455): the chosen reward item is looked up by the quest ID (find, 0x5A2090), as
        // in QNO_WC_PRIEST3_1.
        sQuestReward::ItemMap::iterator it = m_pReward->m_mapItem.find(m_dwID);
        if (it == m_pReward->m_mapItem.end())
            return 0;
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
INT_PTR CQSP_ALL_POTION_3::OnAccepted(CGObjPC* pPC)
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

// vf17: the flags are set before the quest ID check.
int CQSP_ALL_POTION_3::Slot17()
{
    DWORD dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    m_dwID = dwID;
    m_by2D = 3;
    m_byGlobalEvent = 1;
    if (!dwID)
        return 0;
    memcpy(m_aapszTalk, s_aapszTalk, sizeof(m_aapszTalk));
    memcpy(m_apszCommon, s_apszCommon, sizeof(m_apszCommon));
    for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
    {
        CGObjChar* pChar = g_pEventGameServer->FindNPCByCodeName(g_apszQSPPotionNPC[i]);
        m_apNPC[i] = pChar;
        if (!pChar)
            continue;
        IGObj* pNPC = pChar;
        DWORD_PTR* pHandler = m_aadwHandler[i];
        pHandler[0] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        pHandler[1] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 10);
        pHandler[2] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        pNPC->AddAvailableInteraction(2);
        pNPC->SetTalkMenuTitle((DWORD_PTR)s_apszNPCTitle[i]);
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        pNPC->RegisterTalkMenuItem((DWORD_PTR)pszName, pHandler[0], 0);
        if (!RegisterAtNPC(g_apszQSPPotionNPC[i]))
            return 0;
    }
    return LoadReward(m_dwID, this) != 0;
}

// vf20
void CQSP_ALL_POTION_3::SendNpcIDs(IGObj* pObj)
{
    QuestScript::SendNpcIDs(pObj, m_dwID, m_vecNPCName);
}

// vf21 (0x88EAF0)
int CQSP_ALL_POTION_3::RegisterAtNPC(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// sub_88ECC0
const char* CQSP_ALL_POTION_3::GetTalkText(IGObj* pNPC, int nIndex)
{
    for (int i = 0; i < QSP_POTION_NPC_COUNT; ++i)
    {
        if ((IGObj*)m_apNPC[i] == pNPC)
            return m_aapszTalk[i][nIndex];
    }
    BSAssertFail();
    return NULL;
}

// sub_88EDF0 (the choice is the BYTE in dl)
BOOL CQSP_ALL_POTION_3::CheckPayCount(int nChoice, IGObj* pPlayer)
{
    int nRequired;
    switch ((BYTE)nChoice)
    {
    case 0: nRequired = 100; break;
    case 1: nRequired = 200; break;
    case 2: nRequired = 300; break;
    case 3: nRequired = 400; break;
    case 4: nRequired = 500; break;
    default:
        BSAssertFail();
        return FALSE;
    }
    m_nRequired = nRequired;
    return InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1) >= nRequired;
}

// sub_88F9E0: the quest data is fetched and not used. The achievement count is the BYTE
// difference of the composite item's maximum and remaining uses (the binary passes it in a
// DWORD whose upper bytes are an uninitialised local; 0 here).
int CQSP_ALL_POTION_3::StartQuest(IGObj* pPlayer)
{
    pPlayer->GetQuestData(m_dwID);
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pPlayer, m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
    RegisterPlayerHandlers(pPlayer, m_dwID, pHandlers);
    BYTE byMax = pPlayer->GetMaxCountOfQuestByCompositeItem(m_dwID);
    BYTE byUsed = (BYTE)(byMax - pPlayer->GetRemainCountOfQuestByCompositeItem(m_dwID));
    pPlayer->SetQuestAchievementCount(m_dwID, byUsed);
    UpdateContents(pPlayer, 1);
    pPlayer->UpdateQuestStartDataAll(m_dwID);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
    return 0;   // eax: LogChar's (void)
}

// sub_88FB00
int CQSP_ALL_POTION_3::CloseQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    return pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
}

// sub_88FBA0: the dropped quest gets status 4 (not 6). A failed deletion returns
// BSAssertFail's eax.
int CQSP_ALL_POTION_3::DropQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    if (!DeleteAllItems(pPlayer, s_pszItem01))
        return 0;
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    return 0;   // eax: LogChar's (void)
}

// sub_88FCE0
int CQSP_ALL_POTION_3::UpdateContents(IGObj* pPlayer, DWORD dwArg)
{
    INT_PTR nData = pPlayer->GetQuestData(m_dwID);
    if (!nData)
        return 0;
    BYTE byStatus = pPlayer->GetQuestStatus(m_dwID);
    if (byStatus != 1)
        return byStatus;
    int nCount = InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1);
    int nResult = pPlayer->UpdateQuestContentsString(
        m_dwID, 1, (DWORD_PTR)"SN_CON_QSP_ALL_POTION_3_01", 1, (DWORD)nCount, 0, 0, 1, dwArg);
    if (nCount == 500)
        return pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QSP_ALL_POTION_3_13", 1, 0);
    return nResult;
}

// sub_88FD70
int CQSP_ALL_POTION_3::LoadReward(DWORD dwQuestID, CQSP_ALL_POTION_3* pQuest)
{
    return LoadRewardGroups(dwQuestID, pQuest->m_pReward);
}

// sub_890250: group 4 is looked up with find (0x5A2090, named STL_tree_LowerBound_3 in the
// database); no group 4 returns 0. The result of QSP_DeleteItemCount is not checked.
int CQSP_ALL_POTION_3::PayReward(IGObj* pPlayer, int nCount)
{
    if (!m_pReward)
        return 0;
    sQuestReward::GroupMap::iterator it = m_pReward->m_mapGroup.find(4);
    if (it == m_pReward->m_mapGroup.end())
        return 0;
    std::vector<sQuestRewardGroupItem*>* pVec = it->second;
    for (std::vector<sQuestRewardGroupItem*>::iterator itItem = pVec->begin();
         itItem != pVec->end(); ++itItem)
    {
        sQuestRewardGroupItem* pItem = *itItem;
        if ((int)pItem->m_dw1C != nCount)
            continue;
        const char* pszCodeName = pItem->m_str00.c_str();
        if (InquireItem(pPlayer, pszCodeName, 2, (DWORD)-1) < nCount)
            return 0;
        QSP_DeleteItemCount(nCount, pPlayer, pszCodeName);
        int nSkillPoint = (int)pItem->m_dw20;
        if (nSkillPoint < 0)
            return 0;
        pPlayer->OffsetSkillPoint((DWORD)nSkillPoint, 1);
        pPlayer->BackupData(128, 0);
        g_pEventGameServer->LogChar(pPlayer, 204, m_dwID, 0, 0);
        return 1;
    }
    return 1;
}

// vf04 (0x88EC90; C140 porter). The reward block deleted (sQuestReward's destructor sub_871CF0) and
// cleared. The binary returns nothing (0 here).
int CQSP_ALL_POTION_3::Slot04()
{
    if (m_pReward)
    {
        delete m_pReward;
        m_pReward = NULL;
    }
    return 0;
}
