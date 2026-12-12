#include "SR_GameServer/AsyncQuery_ItemXChanger.h"

#include "BSLib/DB/Database.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/FMarketManager.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjPC.h"

#include <strsafe.h>

#include <algorithm>
#include "ServerFramework/ServerDataExtern.h"

// The equipment slots of an inventory (0 .. 12) cannot be traded.
static const BYTE TRADE_FIRST_INVENTORY_SLOT = 0x0D;

// The receiver of the items of side i.
static CGObjChar* FindReceiver(const TRADE_INFO& trade, int i)
{
    return CGame::FindObjectByID(trade.aSide[i == 0].dwID);
}

// The traded item in the receiver's inventory (the exchange is done in memory first).
static CGItem* FindTradedItem(CGObjChar* pReceiver, const trade_item* pEntry)
{
    return (((CGObjPC*)pReceiver)->GetInventory())->FindItemByDBID(pEntry->m_nDBID);
}

// The _LogItem row of a traded item (log operations 57 / 58 / 115 / 116).
static void LogTradedItem(BYTE byOperation, CGObjChar* pChar, CGObjChar* pOther,
                          const trade_item* pEntry, CGItem* pItem)
{
    BYTE byTo = pEntry->m_byDestSlot;
    BYTE byFrom = pEntry->m_bySlot;
    CLogBuilder* pBuilder = GetSingleton_CLogBuilder();
    pBuilder->LogItem(pChar, pOther, byOperation, byFrom, byTo, 0, GObj_Cast(pItem)->GetRefObjID(), pItem,
                      NULL, 0);
}

// The SQL statement buffer of Execute (0xC00 characters).
static const size_t XCHANGE_SQL_SIZE = 0xC00;

void AQ_ItemXChanger::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_Trade.Reset();
    m_nResult = 0;
    m_anRemainGold[0] = -1;
    m_anRemainGold[1] = -1;
}

BOOL AQ_ItemXChanger::Init(const STORAGE_UPDATE* pUpdate, const TRADE_INFO* pTrade)
{
    InitOwner();
    m_nResult = 0;
    pTrade->CopyTo(&m_Trade);
    if (pUpdate &&
        (m_Trade.nContext == TRADE_CONTEXT_PC_3 || m_Trade.nContext == TRADE_CONTEXT_PC_4))
        m_Update = *pUpdate;

    if ((unsigned int)m_Trade.nContext > TRADE_CONTEXT_PC_4)
    {
        LogPrintf(0x2000000, "unknown trading context usage: %d", m_Trade.nContext);
        return FALSE;
    }

    // TRADE_INFO::HasContent inlined.
    BOOL bGold = FALSE;
    size_t nItems = 0;
    for (int i = 0; i < 2; ++i)
    {
        if (m_Trade.aSide[i].nGold)
            bGold = TRUE;
        nItems += m_Trade.aSide[i].listItem.size();
    }
    if (!bGold && !nItems)
    {
        LogPrintf(0x2000000, "nothing to exchange");
        return FALSE;
    }

    for (int i = 0; i < 2; ++i)
    {
        const TRADE_SIDE& side = m_Trade.aSide[i];
        if (!side.dwCharID)
        {
            LogPrintf(0x2000000, "Char DBID of trading participant is 0");
            BSAssertFail();
            return FALSE;
        }
        CGObjChar* pChar = CGame::FindObjectByID(side.dwID);
        if (!pChar)
        {
            LogPrintf(0x2000000, "can't find trading participant object");
            BSAssertFail();
            return FALSE;
        }
        if (side.nGold)
        {
            if (GObj_Cast(pChar)->IsPC() != 1)
                BSAssertFail();
            if (GObj_Cast(pChar)->IsPC() == 1)
                m_anRemainGold[i] = ((CGObjPC*)pChar)->GetRecord()->RemainGold;
        }
        else
        {
            m_anRemainGold[i] = -1;
        }
    }

    for (int i = 0; i < 2; ++i)
    {
        const TRADE_SIDE& side = m_Trade.aSide[i];
        CGame::FindObjectByID(side.dwID);
        CGObjChar* pReceiver = FindReceiver(m_Trade, i);
        for (TRADE_SIDE::ItemList::const_iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            const trade_item* pEntry = *it;
            bool bEquipSlot;
            if (m_Trade.nContext == TRADE_CONTEXT_PC_3)
                bEquipSlot = pEntry->m_bySlot < TRADE_FIRST_INVENTORY_SLOT;
            else if (m_Trade.nContext == TRADE_CONTEXT_PC_4)
                bEquipSlot = pEntry->m_byDestSlot < TRADE_FIRST_INVENTORY_SLOT;
            else
                bEquipSlot = pEntry->m_bySlot < TRADE_FIRST_INVENTORY_SLOT ||
                             pEntry->m_byDestSlot < TRADE_FIRST_INVENTORY_SLOT;
            if (bEquipSlot)
            {
                BSAssertFail();
                LogPrintf(0x2000000,
                          "[P2P exchange or Flemarket error] can't trade Equiped Item!! "
                          "[from: %d, to: %d]",
                          pEntry->m_bySlot, pEntry->m_byDestSlot);
                return FALSE;
            }

            CGItem* pItem = FindTradedItem(pReceiver, pEntry);
            if (!pItem)
            {
                BSAssertFail();
                LogPrintf(0x2000000,
                          "[P2P exchange or Flemarket error] given Item is NULL "
                          "[%s, from: %d, to: %d]",
                          GObj_Cast((CGObjPC*)pReceiver)->GetCharName(), pEntry->m_bySlot,
                          pEntry->m_byDestSlot);
                return FALSE;
            }
            if (GObj_Cast(pItem)->GetID64() == 0)
            {
                BSAssertFail();
                LogPrintf(0x2000000,
                          "[P2P trade or Flemarket error] given Item DBID is 0 "
                          "[char: %s, item: %s from: %d, to: %d]",
                          GObj_Cast((CGObjPC*)pReceiver)->GetCharName(),
                          GObj_Cast((CGObj*)pItem)->GetCodeName(), pEntry->m_bySlot, pEntry->m_byDestSlot);
                return FALSE;
            }
        }
    }

    if (m_Trade.nContext != TRADE_CONTEXT_EXCHANGE && m_Trade.nContext != TRADE_CONTEXT_PC_3 &&
        m_Trade.nContext != TRADE_CONTEXT_PC_4)
        return TRUE;

    for (int i = 0; i < 2; ++i)
    {
        const TRADE_SIDE& side = m_Trade.aSide[i];
        CGObjChar* pGiver = CGame::FindObjectByID(side.dwID);
        CGObjChar* pReceiver = FindReceiver(m_Trade, i);
        for (TRADE_SIDE::ItemList::const_iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            const trade_item* pEntry = *it;
            CGItem* pItem = FindTradedItem(pReceiver, pEntry);
            if (GObj_Cast(pGiver)->IsPC() == 1 && GObj_Cast(pReceiver)->IsPC() == 1)
            {
                LogTradedItem(57, pGiver, pReceiver, pEntry, pItem);
                LogTradedItem(58, pReceiver, pGiver, pEntry, pItem);
            }
            else if (GObj_Cast(pGiver)->IsPC() == 1)
            {
                LogTradedItem(115, pGiver, pReceiver, pEntry, pItem);
            }
            else if (GObj_Cast(pReceiver)->IsPC() == 1)
            {
                LogTradedItem(116, pReceiver, pGiver, pEntry, pItem);
            }
        }
        // BUG(GS-200): the gold of a side is logged only when it is negative, never for a
        // real gold transfer.
        if (side.nGold < 0)
        {
            if (GObj_Cast(pGiver)->IsPC() != 1 || GObj_Cast(pReceiver)->IsPC() != 1)
                BSAssertFail();
            if (GObj_Cast(pGiver)->IsPC() == 1 && GObj_Cast(pReceiver)->IsPC() == 1)
            {
                GetSingleton_CLogBuilder()->LogItem(pGiver, pReceiver, 59, 0xFE, 0xFE, 0,
                                                    side.nGold, NULL, NULL, 0);
                GetSingleton_CLogBuilder()->LogItem(pReceiver, pGiver, 60, 0xFE, 0xFE, 0,
                                                    side.nGold, NULL, NULL, 0);
            }
        }
    }
    return TRUE;
}

bool AQ_ItemXChanger::Execute()
{
    char szSql[XCHANGE_SQL_SIZE];
    if (m_nResult)
        BSAssertFail();
    for (int i = 0; i < 2; ++i)
    {
        const TRADE_SIDE& side = m_Trade.aSide[i];
        const TRADE_SIDE& other = m_Trade.aSide[i == 0];
        CGObjChar* pReceiver = CGame::FindObjectByID(other.dwID);
        if (!pReceiver)
        {
            BSAssertFail();
            return false;
        }
        CGStorage* pInventory = ((CGObjPC*)pReceiver)->GetInventory();
        for (TRADE_SIDE::ItemList::const_iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            const trade_item* pEntry = *it;
            // No NULL check: Init found every item.
            CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
            BYTE byOperation;
            if ((unsigned int)(m_Trade.nContext - TRADE_CONTEXT_PC_3) > 1)
                byOperation = 0x26;
            else
                byOperation = m_Update.m_byOperation;
            const CInstanceItem* pRecord = (CInstanceItem*)pItem->m_pRecord;
            if (StringCchPrintfA(szSql, XCHANGE_SQL_SIZE,
                                 "{?=CALL _STRG_MOVEITEM_NEW (%d, %d, %d, %d, %d, %d, %d, %d, "
                                 "%d)}",
                                 byOperation, 0, side.dwCharID, other.dwCharID, pEntry->m_bySlot,
                                 pEntry->m_byDestSlot, 0, pRecord->Data, 0))
            {
                BSAssertFail();
                return false;
            }
            InterlockedIncrement(&g_lQueryCount);
            if (!g_pShardDB)
                BSAssertFail();
            int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0, szSql,
                                                               3, &m_nResult);
            if (nResult & ~1)
            {
                LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, szSql);
                return false;
            }
            if (*(int*)&m_nResult <= 0)
            {
                LogPrintf(0x2000000, "item exchange stored procedure returns error [%s, ret: %d]",
                          szSql, *(int*)&m_nResult);
                return false;
            }
        }

        if (side.nGold)
        {
            if (m_anRemainGold[i] < 0)
            {
                BSAssertFail();
                LogPrintf(0x2000000,
                          "can't be assigned negative values for remaingold column "
                          "[CharDBID: %d, Gold: %I64d]",
                          side.dwCharID, m_anRemainGold[i]);
            }
            else
            {
                if (StringCchPrintfA(szSql, XCHANGE_SQL_SIZE,
                                     "UPDATE _Char SET RemainGold = %I64d WHERE CharID = %d",
                                     m_anRemainGold[i], side.dwCharID))
                {
                    BSAssertFail();
                    return false;
                }
                InterlockedIncrement(&g_lQueryCount);
                if (!g_pShardDB)
                    BSAssertFail();
                int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                                   szSql, 0, NULL);
                if (nResult & ~1)
                {
                    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, szSql);
                    return false;
                }
            }
        }
    }
    return true;
}

void AQ_ItemXChanger::OnPost()
{
    for (int i = 0; i < 2; ++i)
    {
        CGObjChar* pChar = CGame::FindObjectByID(m_Trade.aSide[i].dwID);
        if (pChar && GObj_Cast(pChar)->IsPC() == 1)
            pChar->SetAsyncQueryPending(1);
    }
}

void AQ_ItemXChanger::OnUnpost()
{
    for (int i = 0; i < 2; ++i)
    {
        CGObjChar* pChar = CGame::FindObjectByID(m_Trade.aSide[i].dwID);
        if (pChar && GObj_Cast(pChar)->IsPC() &&
            pChar->m_dwGameID == m_Trade.aSide[i].dwID)
            pChar->SetAsyncQueryPending(0);
    }
}

bool AQ_ItemXChanger::OnComplete()
{
    OnUnpost();
    switch (m_Trade.nContext)
    {
    case 0:
        if (!g_pTradeMgr)
            BSAssertFail();
        g_pTradeMgr->OnExchanged(m_Trade.dwContextID);
        return true;
    case 1:
        if (!g_pFMarketManager)
            BSAssertFail();
        g_pFMarketManager->OnSold(m_Trade.dwContextID);
        return true;
    case 2:
        if (!g_pFMarketManager)
            BSAssertFail();
        g_pFMarketManager->OnBought(m_Trade.dwContextID);
        return true;
    case 3:
    case 4:
        {
            CGObjChar* pChar = CGame::FindObjectByID(m_Trade.dwContextID);
            if (!pChar)
                return false;
            ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
            return true;
        }
    default:
        BSAssertFail();
        return true;
    }
}

bool AQ_ItemXChanger::OnFail()
{
    OnUnpost();
    switch (m_Trade.nContext)
    {
    case 0:
        if (!g_pTradeMgr)
            BSAssertFail();
        g_pTradeMgr->CloseTradeSession(0, m_Trade.dwContextID, 0x1811);
        return true;
    case 1:
        if (!g_pFMarketManager)
            BSAssertFail();
        g_pFMarketManager->Close(m_Trade.dwContextID, 0x3C2F);
        return true;
    case 2:
        if (!g_pFMarketManager)
            BSAssertFail();
        g_pFMarketManager->Close(m_Trade.dwContextID, 0x3C48);
        return true;
    case 3:
    case 4:
        {
            CGObjChar* pChar = CGame::FindObjectByID(m_Trade.dwContextID);
            if (!pChar)
                return false;
            ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
            return true;
        }
    default:
        BSAssertFail();
        return true;
    }
}
