#include "SR_GameServer/Quest/QNO_WC_PRIEST3_1.h"

#include <string.h>
#include <algorithm>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"            // RefObjCommon
#include "ServerCommon/RefDataQuest.h"          // CReferenceData::FindQuestReward
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObj(ByCodeName)
#include "SR_GameServer/GameServerExtern.h"     // g_pGameReferenceData, Util_StrCmpNoCase
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"               // CReferenceData::FindB0CByName
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer
#include "SR_GameServer/Quest/QEV_WINTER_EVENT_2009.h"  // sQuestReward (Slot04, C141)

// QNO_WC_PRIEST3_1.cpp: the quest object of QNO_WC_PRIEST3_1 (0x8982D0 .. 0x89A0C0).

using namespace QuestScript;

namespace
{

const char* const s_pszItem01 = "ITEM_QNO_WC_PRIEST3_1_01";
const char* const s_pszPriest = "NPC_WC_PRIEST3";

// The player handlers of the quest (the order the slots register them).
void RegisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID)
{
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pObj, dwQuestID);
    pHandlers->m_dwEvent04 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 4);
    pHandlers->m_dwEvent09 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 9);
    pHandlers->m_dwEvent15 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 15);
    pHandlers->m_dwEvent21 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 21);
    pHandlers->m_dwEvent14 = (DWORD_PTR)pObj->RegisterEventHandler(1, dwQuestID, 14);
}

void UnregisterPlayerHandlers(IGObj* pObj, DWORD dwQuestID)
{
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pObj, dwQuestID);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent04);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent09);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent15);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent21);
    pObj->UnregisterEventHandler(pHandlers->m_dwEvent14);
}

// One quest item taken when the player has one (asserted on failure).
void TakeQuestItem(IGObj* pObj)
{
    if (InquireItem(pObj, s_pszItem01, 2, 0))
    {
        if (DeleteItem(pObj, InquireItem(pObj, s_pszItem01, 0, 0), 1, 0) != 1)
            BSAssertFail();
    }
}

}  // namespace

// sub_898320 (chunk 99)
CQNO_WC_PRIEST3_1 g_QNO_WC_PRIEST3_1("QNO_WC_PRIEST3_1");

CQNO_WC_PRIEST3_1::CQNO_WC_PRIEST3_1(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_pReward = new sQuestReward;
}

// vf02. The objects of the events: 1 (NPC, player), 4 (player, monster), 6 (monster, player),
// 8 / 14 / 20 (player), 9 / 15 (player, item), 10 (NPC, player), 21 (player, flag).
INT_PTR CQNO_WC_PRIEST3_1::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
                                      DWORD_PTR dwPlayer)
{
    IGObj* pArg1 = (IGObj*)dwArg1;
    IGObj* pArg4 = (IGObj*)dwPlayer;
    const char* apszOk[1] = { "SN_TALK_COMMON_OK" };
    switch (dwEvent)
    {
    case 1:
    {
        IGObj* pNPC = pArg1;
        IGObj* pPlayer = pArg4;
        sQuestMenuContext* pCtx = GetMenuContext(pPlayer);
        if (dwKind == 0)
        {
            if (pPlayer->GetQuestStatus(m_dwID) == 4)
            {
                const char* apszAnswer[2] = { "SN_TALK_COMMON_ACCEPT", "SN_TALK_COMMON_DENY" };
                pCtx->m_dwPage = 0;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_01", apszAnswer, 2,
                                m_adwHandler[0]);
            }
            if (InquireItem(pPlayer, s_pszItem01, 2, (DWORD)-1))
            {
                if (ExchangeItem(pPlayer))
                {
                    pCtx->m_dwPage = 2;
                    return pPlayer->ShowRewardWindow(
                        m_dwID, 4, (DWORD_PTR)"SN_TALK_QNO_WC_PRIEST3_1_06",
                        m_adwHandler[0]);
                }
                pCtx->m_dwPage = 3;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_05", apszOk, 1,
                                m_adwHandler[0]);
            }
            pCtx->m_dwPage = 1;
            return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_04", apszOk, 1,
                            m_adwHandler[0]);
        }
        if (dwKind != 2)
            return (int)(dwKind - 2);
        switch (pCtx->m_dwPage)
        {
        case 0:
        {
            if (pCtx->m_dwResponse != 5)
            {
                pCtx->m_dwPage = 4;
                return ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_03", apszOk, 1,
                                m_adwHandler[0]);
            }
            int nResult = pPlayer->PrepareQuestData(m_dwID, 0, 0);
            if (nResult != 1)
                return nResult;
            pCtx->m_dwPage = 4;
            ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_02", apszOk, 1, m_adwHandler[0]);
            return StartQuest(pPlayer);
        }
        case 2:
            GiveReward(pPlayer, pNPC);
            pPlayer->AddQuestAchievementCount(m_dwID);
            CloseQuest(pPlayer);
            // fall through
        case 1:
        case 3:
        case 4:
            pPlayer->TerminateMenu();
            return UpdateSpots(pPlayer, pNPC);
        default:
            return (int)pCtx->m_dwPage;
        }
    }
    case 4:
    {
        // A monster killed: MOB_DH_NACHAL(_CLON) has a 20% chance to get a handler of its event 6
        // (its drop).
        IGObj* pPlayer = pArg1;
        IGObj* pMonster = pArg4;
        if (!GetQuestData<sPriest3QuestData>(pPlayer, m_dwID))
            return 0;
        pPlayer->SetEventResultInfo(m_dwID, 0, 0);
        if (g_pEventGameServer->CompareText(pMonster->GetCodeName(), "MOB_DH_NACHAL_CLON") != 0)
        {
            int nResult = g_pEventGameServer->CompareText(pMonster->GetCodeName(), "MOB_DH_NACHAL");
            if (nResult != 0)
                return nResult;
        }
        if (!g_pEventGameServer->CheckPercent(0.2f))
            return 0;
        return (INT_PTR)pMonster->RegisterEventHandler(1, m_dwID, 6);
    }
    case 5:
    {
        if (!m_bReady)
            return 0;
        IGObj* pPlayer = pArg4;
        GetMenuContext(pPlayer)->m_dwPage = 4;
        ShowMenu(pPlayer, m_dwID, "SN_TALK_QNO_WC_PRIEST3_1_02", apszOk, 1, m_adwHandler[0]);
        return StartQuest(pPlayer);
    }
    case 6:
    {
        // The monster drops one quest item for the player.
        IGObj* pMonster = pArg1;
        IGObj* pPlayer = pArg4;
        if (!GetQuestData<sPriest3QuestData>(pPlayer, m_dwID))
            return 0;
        pMonster->ForceDropItem((DWORD_PTR)s_pszItem01, 1, pPlayer->GetGameID(), 0, 0, 0,
                                0, 0);
        return pPlayer->SetEventResultInfo(m_dwID, 6, 1);
    }
    case 8:
        DropQuest(pArg1);
        return UpdateSpots(pArg1, NULL);
    case 9:
    {
        // The quest item picked up: 15 seconds to bring it to the priest.
        IGObj* pPlayer = pArg1;
        sPriest3QuestData* pData = GetQuestData<sPriest3QuestData>(pPlayer, m_dwID);
        if (!pData)
            return 0;
        int nResult = g_pEventGameServer->CompareText(pArg4->GetCodeName(), s_pszItem01);
        if (nResult)
            return nResult;
        pData->m_nRemainSec = 15;
        pData->m_by04 = 1;
        pPlayer->SaveQuestNow(m_dwID);
        pPlayer->UpdateQuestTimeLimit(m_dwID, (DWORD)(pData->m_nRemainSec / 60),
                                      (DWORD)(pData->m_nRemainSec % 60), 0);
        SendNpcIDs(pPlayer);
        pPlayer->UpdateQuestStatus(m_dwID, 8, 1, 1);
        UpdateContents(pPlayer, 0, 0);
        pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_PRIEST3_1_07", 1, 0);
        pPlayer->ResetQuestBlock();
        return 0;
    }
    case 10:
        return UpdateSpots(pArg4, pArg1);
    case 11:
    {
        IGObj* pPlayer = pArg4;
        DWORD bEnable = 0;
        if (pPlayer->GetQuestStatus(m_dwID) == 1 || pPlayer->GetQuestStatus(m_dwID) == 7 ||
            pPlayer->GetQuestStatus(m_dwID) == 8 || CanOffer(pPlayer))
        {
            bEnable = 1;
        }
        else if (pPlayer->GetQuestStatus(m_dwID) == 6)
        {
            pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
            pPlayer->SaveQuestNow(m_dwID);
            bEnable = 1;
        }
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        return pPlayer->EnableTalkMenuItem((DWORD_PTR)pszName, bEnable);
    }
    case 14:
    {
        // The second timer: at 0 the item held turns into _02 and the quest is dropped; every
        // 10 seconds the time limit is sent again.
        IGObj* pPlayer = pArg1;
        sPriest3QuestData* pData = GetQuestData<sPriest3QuestData>(pPlayer, m_dwID);
        if (!pData)
            return 0;
        if (pData->m_nRemainSec >= 1)
            --pData->m_nRemainSec;
        int nRemain = pData->m_nRemainSec;
        if (nRemain)
        {
            int nMin = nRemain / 60;
            int nSec = nRemain % 60;
            if (nSec % 10 == 0 && (DWORD)InquireItem(pPlayer, s_pszItem01, 2, 0) > 0)
                pPlayer->UpdateQuestTimeLimit(m_dwID, (DWORD)nMin, (DWORD)nSec, 0);
        }
        else if (InquireItem(pPlayer, s_pszItem01, 2, 0) > 0)
        {
            int nCount = InquireItem(pPlayer, s_pszItem01, 1, 0);
            int nSlot = InquireItem(pPlayer, s_pszItem01, 0, 0);
            if (nCount &&
                !pPlayer->MutateItemAt((DWORD)nSlot, (DWORD_PTR)"ITEM_QNO_WC_PRIEST3_1_02"))
            {
                // The log names the items without "WC_".
                g_pEventGameServer->Log(0x2000001, "Item Mutate fail : %s, %s[%d] -> %s",
                                        pPlayer->GetCharName(), "ITEM_QNO_PRIEST3_1_01", nSlot,
                                        "ITEM_QNO_PRIEST3_1_02");
            }
            DropQuest(pPlayer);
            UpdateSpots(pPlayer, NULL);
            pPlayer->SendQuestEventMessage((DWORD_PTR)"SN_TALK_QNO_WC_PRIEST3_1_08", 1, 0);
        }
        return pPlayer->SaveQuestNow(m_dwID);
    }
    case 15:
    {
        // The quest item used: the block of the player is released.
        IGObj* pPlayer = pArg1;
        IGObj* pItem = pArg4;
        int nResult = pPlayer->InquireSameItem(0, (DWORD_PTR)pItem->GetCodeName(), 2, 0, 1);
        if (nResult <= 0)
            return nResult;
        nResult = Util_StrCmpNoCase(s_pszItem01, pItem->GetCodeName());
        if (nResult)
            return nResult;
        return pPlayer->SetEventResult(0);
    }
    case 20:
    {
        IGObj* pPlayer = pArg1;
        if (!IsInProgress(pPlayer, m_dwID))
            return 0;
        if (!GetQuestData<sPriest3QuestData>(pPlayer, m_dwID))
            return 0;
        if ((DWORD)InquireItem(pPlayer, s_pszItem01, 2, 0) == 0)
            return 0;
        return pPlayer->QB_ForceBlockOperation(0x60000);
    }
    case 21:
        return UpdateContents(pArg1, 0, dwPlayer);
    case 60:
    {
        if (!m_pReward)
            return 0;
        // BUG(GS-2455): the chosen reward item is looked up by the quest ID (find, 0x5A2090)
        // instead of the item ID of the event; the choice is marked only on an item whose key
        // equals the quest ID.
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
INT_PTR CQNO_WC_PRIEST3_1::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    if (!IsInProgress(pObj, m_dwID))
        return 0;
    sPriest3QuestData* pData = GetQuestData<sPriest3QuestData>(pObj, m_dwID);
    if (!pData)
        return 0;
    RegisterPlayerHandlers(pObj, m_dwID);
    if (pObj->GetQuestStatus(m_dwID) == 8)
    {
        m_vecNPCName.push_back(std::string(s_pszPriest));
        SendNpcIDs(pObj);
        m_vecNPCName.clear();
    }
    int nSec = pData->m_nRemainSec % 60;
    int nMin = pData->m_nRemainSec / 60;
    if (InquireItem(pObj, s_pszItem01, 2, 0))
        pObj->UpdateQuestTimeLimit(m_dwID, (DWORD)nMin, (DWORD)nSec, 1);
    UpdateContents(pObj, 0, 0);
    pObj->ResetQuestBlock();
    return 0;
}

// vf17
int CQNO_WC_PRIEST3_1::Slot17()
{
    m_bReady = 0;
    m_dwID = g_pEventGameServer->GetQuestIDByCodeName(m_strCodeName.c_str());
    if (!m_dwID)
        return 0;
    m_byGlobalEvent = 1;
    m_by2D = 1;
    m_pPriest = g_pEventGameServer->FindNPCByCodeName(s_pszPriest);
    m_vecNPCName.push_back(std::string(s_pszPriest, 0xE));
    if (!RegisterAtMobs())
        return 0;
    memset(m_adwHandler, 0, sizeof(m_adwHandler));
    if (m_pPriest)
    {
        IGObj* pNPC = m_pPriest;
        m_adwHandler[0] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 1);
        m_adwHandler[1] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 10);
        m_adwHandler[2] = (DWORD_PTR)pNPC->RegisterEventHandler(1, m_dwID, 11);
        pNPC->AddAvailableInteraction(2);
        pNPC->SetTalkMenuTitle((DWORD_PTR)"SN_NPC_WC_PRIEST3_QS");
        const char* pszName = g_pEventGameServer->GetQuestName(m_dwID);
        pNPC->RegisterTalkMenuItem((DWORD_PTR)pszName, m_adwHandler[0], 0);
        if (!RegisterAtPriest())
            return 0;
    }
    if (!LoadReward(m_dwID, this))
        return 0;
    m_bReady = 1;
    return 1;
}

// vf20: status 6 is closed (4) and saved first. Closed: the priest's spot (kind 4 below level
// 69) when he offers the quest and the level grade to 69 is not 4, else every spot goes. In
// progress: the priest's spot (kind 3 with the item, 2 without).
INT_PTR CQNO_WC_PRIEST3_1::UpdateSpots(IGObj* pObj, IGObj* pNPC)
{
    if (!m_bReady || !m_pPriest)
        return 0;
    IGObj* pPriest = m_pPriest;
    if (pObj->GetQuestStatus(m_dwID) == 6)
    {
        pObj->UpdateQuestStatus(m_dwID, 4, 1, 1);
        pObj->SaveQuestNow(m_dwID);
    }
    else if (pObj->GetQuestStatus(m_dwID) != 4)
    {
        DWORD dwKind = (DWORD)InquireItem(pObj, s_pszItem01, 2, 0) > 0 ? 3 : 2;
        return pObj->RegisterSpot_Object(m_dwID, pPriest->GetGameID(), 1, dwKind, 1);
    }
    int nGrade = g_pEventGameServer->GetLevelGrade(pObj->GetLevel(), 0x45);
    if (!CanOffer(pObj) || nGrade == 4)
        return pObj->UnregisterSpotByQuest(m_dwID);
    DWORD dwKind = pObj->GetLevel() < 0x45 ? 4 : 1;
    return pObj->RegisterSpot_Object(m_dwID, pPriest->GetGameID(), 1, dwKind, 1);
}

// sub_8985E0
int CQNO_WC_PRIEST3_1::RegisterAtMobs()
{
    static const char* const s_apszMob[2] = { "MOB_DH_NACHAL_CLON", "MOB_DH_NACHAL" };
    for (int i = 0; i < 2; ++i)
    {
        std::string strCodeName(s_apszMob[i], strlen(s_apszMob[i]));
        if (!g_pGameReferenceData)
            BSAssertFail();
        const BYTE* pRefObj = g_pGameReferenceData->FindObjByCodeName(strCodeName);
        if (!pRefObj)
        {
            BSAssertFail();
            return 0;
        }
        const DWORD& dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
        RefObjQuestIDMap::iterator it = g_mapRefObjEventIDs.find(dwRefObjID);
        if (it == g_mapRefObjEventIDs.end())
        {
            std::vector<DWORD>* pVec = new std::vector<DWORD>;
            pVec->push_back(m_dwID);
            g_mapRefObjEventIDs.insert(RefObjQuestIDMap::value_type(dwRefObjID, pVec));
        }
        else
        {
            std::vector<DWORD>* pVec = g_mapRefObjEventIDs[dwRefObjID];
            if (std::find(pVec->begin(), pVec->end(), m_dwID) == pVec->end())
                g_mapRefObjEventIDs[dwRefObjID]->push_back(m_dwID);
        }
    }
    return 1;
}

// sub_898850
int CQNO_WC_PRIEST3_1::RegisterAtPriest()
{
    return RegisterAtRefObj(s_pszPriest);
}

// sub_898A80
void CQNO_WC_PRIEST3_1::SendNpcIDs(IGObj* pObj)
{
    QuestScript::SendNpcIDs(pObj, m_dwID, m_vecNPCName);
}

// sub_899680: the quest data is fetched and not used.
int CQNO_WC_PRIEST3_1::StartQuest(IGObj* pPlayer)
{
    pPlayer->GetQuestData(m_dwID);
    sQuestPlayerHandlers* pHandlers = GetPlayerHandlers(pPlayer, m_dwID);
    pPlayer->UpdateQuestStatus(m_dwID, 1, 0, 1);
    pHandlers->m_dwEvent04 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 4);
    pHandlers->m_dwEvent09 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 9);
    pHandlers->m_dwEvent15 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 15);
    pHandlers->m_dwEvent21 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 21);
    pHandlers->m_dwEvent14 = (DWORD_PTR)pPlayer->RegisterEventHandler(1, m_dwID, 14);
    TakeQuestItem(pPlayer);
    UpdateContents(pPlayer, 1, 0);
    pPlayer->UpdateQuestStartDataAll(m_dwID);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 200, m_dwID, 0, 0);
    pPlayer->ResetQuestBlock();
    return 0;   // eax: ResetQuestBlock's (void)
}

// sub_899800
int CQNO_WC_PRIEST3_1::CloseQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    WORD wCount = pPlayer->GetQuestAchievementCount(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 201, m_dwID, wCount, 0);
    pPlayer->UpdateQuestStatus(m_dwID, 4, 1, 1);
    pPlayer->SaveQuestNow(m_dwID);
    pPlayer->ResetQuestBlock();
    return 0;   // eax: ResetQuestBlock's (void)
}

// sub_8998D0
int CQNO_WC_PRIEST3_1::DropQuest(IGObj* pPlayer)
{
    UnregisterPlayerHandlers(pPlayer, m_dwID);
    TakeQuestItem(pPlayer);
    pPlayer->UpdateQuestStatus(m_dwID, 6, 0, 1);
    pPlayer->SaveQuestNow(m_dwID);
    g_pEventGameServer->LogChar(pPlayer, 202, m_dwID, 0, 0);
    pPlayer->ResetQuestBlock();
    return 0;   // eax: ResetQuestBlock's (void)
}

// sub_8999F0: the quest data is written without a NULL check when bReset is set. The eighth
// argument is dwArg with its low byte replaced by "no item held".
int CQNO_WC_PRIEST3_1::UpdateContents(IGObj* pPlayer, DWORD dwArg, DWORD_PTR bReset)
{
    sPriest3QuestData* pData = GetQuestData<sPriest3QuestData>(pPlayer, m_dwID);
    if (bReset && pPlayer->GetQuestStatus(m_dwID) == 8)
    {
        pData->m_by04 = 0;
        pPlayer->UpdateQuestStatus(m_dwID, 1, 1, 1);
    }
    int nCount = InquireItem(pPlayer, s_pszItem01, 2, 0);
    DWORD dwArg8 = (dwArg & 0xFFFFFF00) | (nCount < 1 ? 1 : 0);
    return pPlayer->UpdateQuestContentsString(m_dwID, 1, (DWORD_PTR)"SN_CON_QNO_WC_PRIEST3_1",
                                              1, (DWORD)nCount, 0, 0, dwArg8, dwArg);
}

// sub_899BA0
BOOL CQNO_WC_PRIEST3_1::CanOffer(IGObj* pPlayer)
{
    return pPlayer->GetQuestStatus(m_dwID) != 6 && pPlayer->GetLevel() >= 0x3B &&
           pPlayer->GetQuestAchievementCount(m_dwID) == 0;
}

// sub_899BE0
BOOL CQNO_WC_PRIEST3_1::ExchangeItem(IGObj* pPlayer)
{
    int nSlot = InquireItem(pPlayer, s_pszItem01, 0, 0);
    if (DeleteItem(pPlayer, nSlot, 1, 1) != 1)
        return FALSE;
    DWORD dwResult = 0;
    pPlayer->AddItem_EXT(0, "ITEM_ETC_SCROLL_RETURN_02", 50, &dwResult, 0, 0, 1, 0, 0, 1, 0, 0);
    return (WORD)dwResult == 1;
}

// sub_899EA0: the free slots are counted into an uninitialised local buffer.
int CQNO_WC_PRIEST3_1::HasRewardSlots(IGObj* pPlayer)
{
    if (!m_pReward)
        return 0;
    BYTE abSlot[4];
    int nCount = (int)m_pReward->m_mapItem.size();
    return (int)pPlayer->FindEmptySlotNum(0, (DWORD_PTR)abSlot) >= nCount;
}

// sub_899C60: the quest item is taken first (one). Without a reward block it returns 1.
int CQNO_WC_PRIEST3_1::GiveReward(IGObj* pPlayer, IGObj* pNPC)
{
    if (!m_pReward)
        return 1;
    if (!HasRewardSlots(pPlayer))
        return 0;
    if (DeleteItem(pPlayer, InquireItem(pPlayer, s_pszItem01, 0, 0), 1, 0) != 1)
        return 0;
    DWORD dwResult = 0;
    for (sQuestReward::ItemMap::iterator it = m_pReward->m_mapItem.begin();
         it != m_pReward->m_mapItem.end(); ++it)
    {
        sQuestRewardItem* pItem = it->second;
        if (!pItem)
            return 0;
        if (!g_pGameReferenceData)
            BSAssertFail();
        const RefObjCommon* pRef = (const RefObjCommon*)g_pGameReferenceData->FindObj(pItem->m_dwItemObjID);
        if (!pRef)
            return 0;
        const char* pszCodeName = pRef->CodeName128.c_str();
        const char* pszRent = pItem->m_strRentCodeName.c_str();
        if (!g_pGameReferenceData)
            BSAssertFail();
        if (g_pGameReferenceData->FindRentItem(pszRent))
        {
            pPlayer->AddItem_EXT(0, pszCodeName, (int)pItem->m_dw04, &dwResult, 0, 0, 0, 0, 0, 1,
                                 0, (INT_PTR)pItem->m_strRentCodeName.c_str());
        }
        else
        {
            pPlayer->AddItem_EXT(0, pszCodeName, (int)pItem->m_dw04, &dwResult, 0, 0, 0, 0, 0, 1,
                                 0, 0);
        }
        if ((WORD)dwResult != 1)
            return 0;
    }
    if (m_pReward->m_nExp > 0 || m_pReward->m_nSPExp > 0)
    {
        int nExp = m_pReward->m_nExp;
        int nSPExp = m_pReward->m_nSPExp;
        pPlayer->OffsetExpPoint((int)pNPC->GetGameID(), (DWORD)nExp, nExp >> 31, nSPExp,
                                nSPExp >> 31, 0);
    }
    int nGold = m_pReward->m_nGold;
    if (nGold > 0)
    {
        if (nGold >= 10000000)
            nGold = 10000000;
        m_pReward->m_nGold = nGold;
        pPlayer->OffsetGold((__int64)m_pReward->m_nGold, 1, 1, 1);
    }
    pPlayer->BackupData(128, 0);
    g_pEventGameServer->LogChar(pPlayer, 204, m_dwID, 0, 0);
    return 1;
}

// sub_899ED0: per group only the first row becomes a reward item (key: its item object ID; an
// existing key keeps its item and the new one leaks).
int CQNO_WC_PRIEST3_1::LoadReward(DWORD dwQuestID, CQNO_WC_PRIEST3_1* pQuest)
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    RefQuestReward* pRow = ((CReferenceData*)g_pGameReferenceData)->FindQuestReward(dwQuestID);
    if (!pRow)
        return 0;
    sQuestReward* pReward = pQuest->m_pReward;
    CopyQuestReward(pReward, pRow);
    if (!g_pGameReferenceData)
        BSAssertFail();
    CReferenceData::RefQuestRewardItemGroupMap* pGroups =
        ((CReferenceData*)g_pGameReferenceData)->FindQuestRewardItems(dwQuestID);
    if (!pGroups)
        return 1;
    for (CReferenceData::RefQuestRewardItemGroupMap::iterator it = pGroups->begin();
         it != pGroups->end(); ++it)
    {
        const RefQuestRewardItemsRow* pItemRow = it->second->begin()->second;
        sQuestRewardItem* pItem = new sQuestRewardItem;
        pItem->m_dwItemObjID = pItemRow->ItemObjID;
        pItem->m_dw04 = pItemRow->dw2C;
        pItem->m_dw08 = 1;
        pItem->m_strRentCodeName.assign(pItemRow->str30, 0, std::string::npos);
        pReward->m_mapItem.insert(sQuestReward::ItemMap::value_type(pItemRow->ItemObjID, pItem));
    }
    return 1;
}

// vf04 (0x8989F0; C141). Both vectors emptied (erase of begin .. end, sub_46FD20), then the reward
// block deleted (sQuestReward's destructor sub_871CF0) and cleared. The binary returns nothing
// (0 here).
int CQNO_WC_PRIEST3_1::Slot04()
{
    m_vecNPCName2.erase(m_vecNPCName2.begin(), m_vecNPCName2.end());
    m_vecNPCName.erase(m_vecNPCName.begin(), m_vecNPCName.end());
    if (m_pReward)
    {
        delete m_pReward;
        m_pReward = NULL;
    }
    return 0;
}
