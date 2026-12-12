#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"

#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <strsafe.h>

#include <algorithm>

#include "BSLib/Util/DateTimeUtil.h"
#include "BSLib/Util/TimeSpan.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerConfig.h"     // Cfg_ReadNextToken (0x951E50)
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_OpenMarket.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GItemCOSSummoner.h"

namespace
{

COpenMarketMgr s_OpenMarketMgr;                                      // 0xCCEE0C

const LONG OPEN_MARKET_KEEP_SECONDS = 28 * 24 * 60 * 60;

// The log of a request from a player outside the open market mode ("access of a session whose
// interaction mode has changed"); OnSearchReq logs the CharID as %d.
const char* const OPEN_MARKET_MODE_LOG =
    "## %s %d ## \xC0\xCE\xC5\xCD\xBE\xD7\xBC\xC7 \xB8\xF0\xB5\xE5\xB0\xA1 \xBA\xAF\xC1\xFA\xB5\xC8 "
    "\xBC\xBC\xBC\xC7\xC0\xC7 \xC1\xA2\xB1\xD9 : CharName[%s], CharID[%i64d]";

const char* const OPEN_MARKET_MODE_LOG_DWORD =
    "## %s %d ## \xC0\xCE\xC5\xCD\xBE\xD7\xBC\xC7 \xB8\xF0\xB5\xE5\xB0\xA1 \xBA\xAF\xC1\xFA\xB5\xC8 "
    "\xBC\xBC\xBC\xC7\xC0\xC7 \xC1\xA2\xB1\xD9 : CharName[%s], CharID[%d]";

// The mode check of the requests: TRUE in interaction mode 9, otherwise the access is logged.
BOOL OpenMarket_IsInMode(CGObjPC* pPC, const char* pszFunc, int nLine)
{
    if (pPC->StateBlock()[6] == 9)
        return TRUE;
    __int64 nCharID = pPC->GetCharID64();
    const char* pszName = GObj_Cast(pPC)->GetCharName();
    LogPrintf(0x2000001, OPEN_MARKET_MODE_LOG, pszFunc, nLine, pszName, nCharID);
    return FALSE;
}

// The item object of a goods: sub_485E70 at the place of the player with the first item
// record and the binding options of the goods (the list stands in the character data
// argument). The record list must not be empty (a checked iterator throws).
CGItem* CreateGoodsItem(CGObjPC* pPC, openmarket_goods* pGoods)
{
    CDBRecord* pRecord = pGoods->m_listItem.front();
    GOBJ_POSITION pos;
    DWORD dwPlace = *(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos);
    return (CGItem*)CGObjFactory::CreateNPC(dwPlace, pRecord, NULL,
                                          (CharData*)&pGoods->m_listBindingOption, 1);
}

}  // namespace

void openmarket_goods::ReadPutonRequest(CMsg* pMsg)
{
    pMsg->Read(m_bySlot);
    pMsg->Read(SellCnt);
    pMsg->Read(RefItemID);
    pMsg->Read(TidGroupID);
    pMsg->Read(Price);
}

void openmarket_goods::WriteTo(WORD wOpcode, CMsg* pMsg)
{
    // The end time: EndDate as a local time value (CDateTime from its components).
    #define OPEN_MARKET_END_TIME()                                                              \
        CDateTime dtEnd(EndDate.year, EndDate.month, EndDate.day, EndDate.hour,               \
                        EndDate.minute, EndDate.second);                                      \
        __time32_t tEnd

    switch (wOpcode)
    {
    case 0x350D:
    case 0x3510:
        {
            OPEN_MARKET_END_TIME();
            pMsg->Write(PersnalID);
            pMsg->Write(RefItemID);
            pMsg->Write(Status);
            tEnd = dtEnd.GetTime();
            pMsg->Write(tEnd);
        }
        break;
    case 0xB506:
    case 0xB50B:
        pMsg->Write(PersnalID);
        break;
    case 0xB508:
        {
            OPEN_MARKET_END_TIME();
            pMsg->Write(m_bySlot);
            pMsg->Write(Status);
            pMsg->Write(PersnalID);
            pMsg->Write(RefItemID);
            pMsg->Write(Deposit);
            pMsg->Write(SellFee);
            tEnd = dtEnd.GetTime();
            pMsg->Write(tEnd);
        }
        break;
    case 0xB509:
    case 0xB50A:
        pMsg->Write(PersnalID);
        pMsg->Write(m_bySlot);
        break;
    case 0xB50C:
        {
            OPEN_MARKET_END_TIME();
            pMsg->Write(PersnalID);
            *pMsg << CharName16;
            pMsg->Write(Status);
            pMsg->Write(RefItemID);
            pMsg->Write(SellCnt);
            pMsg->Write(Price);
            tEnd = dtEnd.GetTime();
            pMsg->Write(tEnd);
        }
        break;
    case 0xB50E:
        {
            OPEN_MARKET_END_TIME();
            pMsg->Write(PersnalID);
            pMsg->Write(Status);
            pMsg->Write(RefItemID);
            pMsg->Write(SellCnt);
            pMsg->Write(Price);
            pMsg->Write(Deposit);
            pMsg->Write(SellFee);
            tEnd = dtEnd.GetTime();
            pMsg->Write(tEnd);
        }
        break;
    default:
        BSAssertFail();
        break;
    }

    #undef OPEN_MARKET_END_TIME
}

// ---------------------------------------------------------------------------------------------
// COpenMarketMgr

COpenMarketMgr::COpenMarketMgr()
{
    m_anSetFeeRate[1] = 1;
    m_anSetFeeRate[2] = 1;
    m_anSetFeeRate[3] = 1;
    m_anSetFeeRate[0] = 0;
    m_anSellFeeRate[0] = 0;
    m_anSellFeeRate[1] = 3;
    m_anSellFeeRate[2] = 3;
    m_anSellFeeRate[3] = 3;
}

void COpenMarketMgr::OnPutonGoodsReq(DWORD dwObjectID, CMsg* pMsg)
{
    WORD wResult = 2;
    GoodsList list;
    COpenMarketAgent* pRegAgent = NULL;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        if (!OpenMarket_IsInMode(pPC, "COpenMarketMgr::OnPutonGoodsReq", 837))
        {
            wResult = 0x7009;
        }
        else
        {
            BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
            if (byCount)
            {
                for (int n = byCount; n; --n)
                {
                    openmarket_goods* pGoods = openmarket_goods::New();
                    pGoods->Reset();
                    pGoods->ReadPutonRequest(pMsg);
                    list.push_back(pGoods);
                }
                wResult = CheckPutonItemList(&list, pPC);
                if (wResult == 1)
                {
                    COpenMarketAgent* pAgent = pPC->GetOpenMarketAgent();
                    if (!pAgent->CalcFreeSlots(pPC))
                    {
                        wResult = 0x7017;
                    }
                    else
                    {
                        __int64 nFee = 0;
                        wResult = CheckSetFeePayable(&list, pPC, &nFee);
                        if (wResult == 1)
                        {
                            GObj_Cast(pPC)->BackupData(0xC0, 0);
                            pPC->vf426();
                            pRegAgent = pAgent;
                            if (!pAgent->PutonGoods(&list, pPC))
                            {
                                LogPrintf(0x2000000,
                                          "##%s %d##Pop item from inventory is failed. Requester "
                                          "will be logout! [CharDBID : %I64d",
                                          "COpenMarketMgr::OnPutonGoodsReq", 916,
                                          pPC->GetCharID64());
                                wResult = 2;
                            }
                            else
                            {
                                pPC->ChangeGold(-nFee, 0x2B, 1, 0);
                                pPC->ClearRecordDirty(3);
                                wResult = PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_INSERT, 0);
                                if (wResult == 1)
                                    return;
                            }
                        }
                    }
                }
            }
        }
    }
    // Goods PutonGoods registered in the agent leave its list before they are released.
    if (pRegAgent)
    {
        for (GoodsList::iterator it = list.begin(); it != list.end(); ++it)
            pRegAgent->m_listGoods.remove(*it);
    }
    OnRequestFailed(pMsg, &list, wResult, 0xB508, pPC);
}

void COpenMarketMgr::OnPutoutGoodsReq(DWORD dwObjectID, CMsg* pMsg)
{
    BYTE byMode = 0;
    DWORD dwPersnalID = 0;
    WORD wResult = 2;
    GoodsList list;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        if (!OpenMarket_IsInMode(pPC, "COpenMarketMgr::OnPutoutGoodsReq", 993))
        {
            wResult = 0x7009;
        }
        else
        {
            int nOperation;
            pMsg->Read(byMode);
            COpenMarketAgent* pAgent = pPC->GetOpenMarketAgent();
            if (byMode == 1)
            {
                pMsg->Read(dwPersnalID);
                wResult = pAgent->PutoutItemWithDBIDX(pPC, dwPersnalID, &list);
                nOperation = OPEN_MARKET_OP_CANCLE_3;
            }
            else
            {
                wResult = pAgent->PutoutItemOverTime(pPC, &list);
                nOperation = OPEN_MARKET_OP_CANCLE_2;
            }
            if (wResult == 1)
            {
                if (!byMode && list.empty())
                {
                    wResult = 0x701F;
                }
                else
                {
                    GObj_Cast(pPC)->BackupData(0x80, 0);
                    pPC->vf426();
                    wResult = PostAsyncQeury(pPC, &list, nOperation, 0);
                    if (wResult == 1)
                        return;
                }
            }
        }
    }
    OnRequestFailed(pMsg, &list, wResult, 0xB509, pPC);
}

void COpenMarketMgr::OnPurchaseGoodsReq(DWORD dwObjectID, CMsg* pMsg)
{
    CTimeSpan spanKeep(0, 0, 0, OPEN_MARKET_KEEP_SECONDS);
    CDateTime dtEnd = CDateTime::GetCurrent();
    dtEnd += spanKeep;
    std::string strCharName;
    GoodsList list;
    WORD wResult = 2;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        DWORD dwCharID = pPC->GetCharID();
        if (!OpenMarket_IsInMode(pPC, "COpenMarketMgr::OnPurchaseGoodsReq", 1088))
        {
            wResult = 0x7009;
        }
        else
        {
            DWORD dwPersnalID = 0;
            DWORD dwUnused = 0;
            *pMsg >> strCharName >> dwPersnalID >> dwUnused;
            openmarket_goods* pGoods = FindContextGoods(dwCharID, strCharName, (int)dwPersnalID);
            if (!pGoods)
            {
                wResult = 3;
            }
            else if (pGoods->Status)
            {
                wResult = 0x701A;
            }
            else if (!pGoods->IsBeforeEnd())
            {
                wResult = 0x7019;
            }
            else if (pPC->GetRecord()->RemainGold < pGoods->Price)
            {
                wResult = 0x700D;
            }
            else
            {
                BYTE bySlot = ((CGStorage*)pPC->GetInventory())->FindFirstEmptySlot(13);
                if (bySlot == 0xFF)
                {
                    wResult = 0x700E;
                }
                else
                {
                    pGoods->m_bySlot = bySlot;
                    pGoods->SetStatus(1);
                    OpenMarket_ToTimestamp(&pGoods->EndDate, &dtEnd);
                    GObj_Cast(pPC)->BackupData(0x80, 0);
                    pPC->vf426();
                    list.push_back(pGoods);
                    wResult = PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_PURCHASE, 0);
                    if (wResult == 1)
                        return;
                }
            }
        }
    }
    OnRequestFailed(pMsg, NULL, wResult, 0xB50A, pPC);
}

void COpenMarketMgr::OnSearchReq(DWORD dwObjectID, CMsg* pMsg)
{
    std::string strText;
    GoodsList list;
    WORD wResult = 2;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        DWORD dwCharID = pPC->GetCharID();
        if (pPC->StateBlock()[6] != 9)
        {
            LogPrintf(0x2000001, OPEN_MARKET_MODE_LOG_DWORD, "COpenMarketMgr::OnSearchReq", 1221,
                      GObj_Cast(pPC)->GetCharName(), dwCharID);
            wResult = 0x7009;
        }
        else
        {
            BYTE byOperation = pMsg->ReadForwardOnly<BYTE>();
            BYTE byPage = pMsg->ReadForwardOnly<BYTE>();
            BOOL bSearch = FALSE;
            if (byOperation == 2)
            {
                if (RemoveContext(dwCharID))
                    bSearch = TRUE;
                else
                    BSAssertFail();
            }
            else if (byOperation == 3)
            {
                pMsg->SkipRemaining();
                SendSearchPage(pPC, byPage);
                return;
            }
            else if (byOperation == 1)
            {
                bSearch = TRUE;
            }
            if (bSearch)
            {
                if (byPage)
                {
                    wResult = 0x701B;
                }
                else
                {
                    PrepareContext(dwCharID, 0);
                    openmarket_goods* pGoods = openmarket_goods::New();
                    pGoods->Reset();
                    // The text after the item class is read and not used.
                    *pMsg >> pGoods->TidGroupID >> pGoods->ItemClass >> strText;
                    if (!pGoods->TidGroupID)
                    {
                        wResult = 0x701B;
                        openmarket_goods::Delete(&pGoods);
                    }
                    else
                    {
                        list.push_back(pGoods);
                        wResult = PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_SEARCH, 0);
                        if (wResult == 1)
                            return;
                    }
                }
            }
        }
    }
    OnRequestFailed(pMsg, &list, wResult, 0xB50C, pPC);
}

void COpenMarketMgr::OnSelectGoodsReq(DWORD dwObjectID, CMsg* pMsg)
{
    WORD wResult = 2;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        wResult = PostAsyncQeury(pPC, pPC->GetOpenMarketAgent()->GetGoodsList(),
                                 OPEN_MARKET_OP_SELECT, 0);
        if (wResult == 1)
            return;
        BSAssertFail();
    }
    OnRequestFailed(pMsg, NULL, wResult, 0xB50E, pPC);
}

void COpenMarketMgr::OnGoodsDetailDataReq(DWORD dwObjectID, CMsg* pMsg)
{
    WORD wResult = 2;
    GoodsList list;
    std::string strCharName;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        DWORD dwCharID = pPC->GetCharID();
        if (!OpenMarket_IsInMode(pPC, "COpenMarketMgr::OnGoodsDetailDataReq", 1358))
        {
            wResult = 0x7009;
        }
        else
        {
            BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
            DWORD dwPersnalID = 0;
            DWORD dwRefItemID = 0;
            *pMsg >> strCharName >> dwPersnalID >> dwRefItemID;
            BOOL bPost = TRUE;
            openmarket_goods* pGoods;
            switch (byKind)
            {
            case 0:
                pGoods = FindContextGoods(dwCharID, strCharName, (int)dwPersnalID);
                if (!pGoods)
                {
                    wResult = 3;
                    bPost = FALSE;
                }
                else if (dwRefItemID == (DWORD)pGoods->RefItemID)
                {
                    list.push_back(pGoods);
                }
                break;
            case 1:
                pGoods = pPC->GetOpenMarketAgent()->FindGoods((int)dwPersnalID);
                if (pGoods && dwRefItemID == (DWORD)pGoods->RefItemID)
                {
                    list.push_back(pGoods);
                    break;
                }
                BSAssertFail();
                wResult = 3;
                bPost = FALSE;
                break;
            default:
                BSAssertFail();
                break;
            }
            if (bPost)
            {
                wResult = PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_SELECT_ITEMS, byKind);
                if (wResult == 1)
                    return;
                BSAssertFail();
            }
        }
    }
    OnRequestFailed(pMsg, NULL, wResult, 0xB506, pPC);
}

void COpenMarketMgr::OnReceiptReq(DWORD dwObjectID, CMsg* pMsg)
{
    WORD wResult = 2;
    GoodsList list;
    CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwObjectID);
    if (pPC)
    {
        if (!OpenMarket_IsInMode(pPC, "COpenMarketMgr::OnReceiptReq", 1451))
        {
            wResult = 0x7009;
        }
        else
        {
            GObj_Cast(pPC)->BackupData(0x80, 0);
            pPC->vf426();
            BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
            COpenMarketAgent* pAgent = pPC->GetOpenMarketAgent();
            DWORD dwPersnalID = 0;
            __int64 nGold = 0;
            if (byCount)
            {
                BYTE byIndex = 0;
                do
                {
                    pMsg->Read(dwPersnalID);
                    // BUG(GS-333): goods received before a failing one keep status 0xFF unpaid.
                    wResult = pAgent->ReceiptGoods(dwPersnalID, &nGold, &list);
                    if (wResult != 1)
                        break;
                    ++byIndex;
                } while (byIndex < byCount);
                if (wResult == 1)
                {
                    pPC->ChangeGold(nGold, 0x2D, 1, 0);
                    pPC->ClearRecordDirty(3);
                    wResult = PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_RECEIPT, 0);
                    if (wResult == 1)
                        return;
                }
            }
        }
    }
    OnRequestFailed(pMsg, NULL, wResult, 0xB50B, pPC);
}

void COpenMarketMgr::OnSoldItemNotice(CMsg* pMsg, CGObjPC* pPC)
{
    GoodsList list;
    DWORD dwPersnalID = 0;
    BYTE byStatus = 0xFF;
    BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
    for (BYTE byIndex = 0; byIndex < byCount; ++byIndex)
    {
        DWORD dwUnused;
        DWORD dwEndTime;
        pMsg->Read(dwPersnalID);
        pMsg->Read(dwUnused);
        pMsg->Read(byStatus);
        pMsg->Read(dwEndTime);
        openmarket_goods* pGoods = pPC->GetOpenMarketAgent()->FindGoods((int)dwPersnalID);
        if (!pGoods || pGoods->Status)
        {
            pMsg->SkipRemaining();
            LogPrintf(0x2000001,
                      "##%s %d## Invalid sold item status! [JID:%d],[PersnalID:%d],[Status:%d]",
                      "COpenMarketMgr::OnRELAY_OPEN_MARKET_SOLD_ITEM_NOTICE", 1568,
                      GObj_Cast(pPC)->GetJID(), dwPersnalID, byStatus);
            pPC->Disconnect(4);
            return;
        }
        pGoods->SetStatus(byStatus);
        CDateTime dtEnd((__time32_t)dwEndTime);
        OpenMarket_ToTimestamp(&pGoods->EndDate, &dtEnd);
        list.push_back(pGoods);
    }
    CMsg* pOut = pPC->AllocClientMsg(0x350D);
    WriteGoodsList(pOut, 0x350D, &list, NULL);
    pPC->SendClientMsg(pOut);
}

void COpenMarketMgr::UpdateOpenMarketGoods(DWORD dwServiceRefID, DWORD dwJID)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        LogPrintf(0x2000000, "##%s %d## Requester is offline. [JID: %d]",
                  "COpenMarketMgr::UpdateOpenMarketGoods", 1580, dwJID);
        return;
    }
    COpenMarketAgent* pAgent = pPC->GetOpenMarketAgent();
    GoodsList list;
    if (dwServiceRefID)
        pAgent->OnServiceEnded(&list, dwServiceRefID);
    else
        pAgent->CheckExpired(&list);
    if (!list.empty() && PostAsyncQeury(pPC, &list, OPEN_MARKET_OP_UPDATE, 0) != 1)
        pPC->Disconnect(4);
}

int COpenMarketMgr::GetPriceTier(__int64 nPrice)
{
    if (nPrice < 1)
        return -1;
    if (nPrice < 1000000)
        return 0;
    if (nPrice < 10000000)
        return 1;
    if (nPrice < 100000000)
        return 2;
    return 3;
}

__int64 COpenMarketMgr::CalcSetFee(__int64 nPrice)
{
    int nTier = GetPriceTier(nPrice);
    if (nTier == -1)
        return -1;
    return (__int64)m_anSetFeeRate[nTier] * (nPrice / 100);
}

__int64 COpenMarketMgr::CalcSellFee(CGObjPC* pPC, __int64 nPrice)
{
    int nTier = GetPriceTier(nPrice);
    if (nTier == -1)
        return -1;
    if (!nTier)
        return 0;
    int nRate;
    CTimedJob* pEntry = pPC->vf374()->FindByCategory(TIMED_JOB_OPEN_MARKET_TICKET);
    if (pEntry)
        nRate = pEntry->GetRecord()->GetData3();
    else
        nRate = m_anSellFeeRate[nTier];
    return nPrice / 100 * nRate;
}

WORD COpenMarketMgr::CheckSetFeePayable(GoodsList* pGoods, CGObjPC* pPC, __int64* pnFee)
{
    for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
    {
        openmarket_goods* pEntry = *it;
        pEntry->Deposit = CalcSetFee(pEntry->Price);
        if (pEntry->Deposit == -1)
        {
            LogPrintf(0x2000001, "##%s %d## Fail to get Open market goods set fee! [Price : %I64d]",
                      "COpenMarketMgr::CheckSetFeePayable", 1690, pEntry->Price);
            return 2;
        }
        *pnFee += pEntry->Deposit;
    }
    if (pPC->GetRecord()->RemainGold < *pnFee)
    {
        *pnFee = 0;
        return 0x7008;
    }
    return 1;
}

WORD COpenMarketMgr::CheckPutonItemList(GoodsList* pGoods, CGObjPC* pPC)
{
    CGStorage* pInventory = (CGStorage*)pPC->GetInventory();
    for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
    {
        openmarket_goods* pEntry = *it;
        if (!pEntry)
            return 3;
        BYTE bySlot = pEntry->m_bySlot;
        if ((int)bySlot >= pInventory->m_nSize)
            return 0x700F;
        CGItem* pItem = pInventory->GetItem(bySlot);
        if (!pItem)
        {
            LogPrintf(0x2000000,
                      "##%s %d## Client slot data is not async server data. [CharID: %I64d]",
                      "COpenMarketMgr::CheckPutonItemList", 1880, pPC->GetCharID64());
            return 3;
        }
        if (pEntry->RefItemID != (int)((CGObjChar*)pItem)->GetRefID())
            return 3;
        if (!pItem->GetRecord()->ID64)
            return 3;
        WORD wTypeID;
        GObj_Cast(pItem)->GetTID(&wTypeID);
        if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0xC && (wTypeID & 1))
            return 0x700A;
        if (GObj_Cast(pItem)->IsContainerSummonerItem() == 1)
        {
            BYTE* pSlot303 = (BYTE*)pItem->GetCharData();
            if (pSlot303)
            {
                const CInstanceCOS* pCOS =
                    (const CInstanceCOS*)((const CharData*)pSlot303)->m_pRecord;
                if (pCOS && (pCOS->State & 2))
                    return 0x7022;
            }
        }
        // R (0x42FE50): item 3-3-8.
        if (!GObj_Cast(pItem)->CanTrade() || InstanceItem_IsTypeID(wTypeID, 3, 8) == 1)
            return 0x7010;
        if (pItem->IsRentItem() == 1)
            return 0x700B;
        if (bySlot < 13)
            return 0x700C;
        if (pEntry->Price < 1 || pEntry->Price > 9999999999i64)
            return 0x701C;
        if (GObj_Cast(pItem)->IsEquip())
        {
            if (pEntry->SellCnt != 1)
                return 0x7018;
        }
        else if (GObj_Cast(pItem)->IsExpendables() && pEntry->SellCnt != (int)(WORD)pItem->GetStockCount())
        {
            LogPrintf(0x2000001,
                      "##%s %d## Invalid stock count used! : CharID[%I64d] Slot[%d] RefItemID[%d] "
                      "Recv Count[%d] Stock Count[%d]",
                      "COpenMarketMgr::CheckPutonItemList", 1981, pPC->GetCharID64(),
                      (int)pEntry->m_bySlot, pEntry->RefItemID, pEntry->SellCnt,
                      (int)(WORD)pItem->GetStockCount());
            return 0x7018;
        }
    }
    return 1;
}

void COpenMarketMgr::WriteGoodsList(CMsg* pMsg, WORD wOpcode, GoodsList* pGoods, CGObjPC* pPC)
{
    switch (wOpcode)
    {
    case 0x350D:
    case 0x3510:
    case 0xB508:
    case 0xB50B:
    case 0xB50E:
        {
            BYTE byCount = (BYTE)pGoods->size();
            pMsg->Write(byCount);
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
                (*it)->WriteTo(wOpcode, pMsg);
        }
        break;
    case 0xB509:
    case 0xB50A:
        {
            if (wOpcode == 0xB509)
            {
                BYTE byCount = (BYTE)pGoods->size();
                pMsg->Write(byCount);
            }
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
            {
                openmarket_goods* pEntry = *it;
                pEntry->WriteTo(wOpcode, pMsg);
                CGItem* pItem = ((CGObjChar*)pPC)->GetInventoryItem(pEntry->m_bySlot);
                if (!pItem)
                {
                    pPC->Disconnect(4);
                    return;
                }
                CMsgStream stream(pMsg);
                GObj_Cast(pItem)->WriteToStream(&stream, 1);
                stream.Detach(pMsg);
            }
        }
        break;
    case 0xB506:
        {
            if (pGoods->empty())
            {
                pPC->Disconnect(4);
                return;
            }
            openmarket_goods* pEntry = pGoods->front();
            CGItem* pItem = CreateGoodsItem(pPC, pEntry);
            if (!pItem)
            {
                pPC->Disconnect(4);
                return;
            }
            if (GObj_Cast(pItem)->IsContainerSummonerItem() == 1 && pEntry->m_listCOS.size())
            {
                CDBRecord* pCOS = pEntry->m_listCOS.front();
                ((CInstanceCOS*)pCOS)->ResolveRefObj();
                ((CGItemCOSSummoner*)pItem)->SetEngagedCOSforOpenMarket((CInstanceCOS*)pCOS);
                pEntry->m_listCOS.clear();
            }
            pGoods->front()->m_listItem.clear();
            pGoods->front()->m_listBindingOption.clear();
            *pMsg << pEntry->CharName16;
            pMsg->Write(pEntry->PersnalID);
            CMsgStream stream(pMsg);
            GObj_Cast(pItem)->WriteToStream(&stream, 4);
            stream.Detach(pMsg);
            GetSingleton_CGame()->RemoveObject((CGObj*)pItem);
        }
        break;
    default:
        BSAssertFail();
        break;
    }
}

void COpenMarketMgr::PrepareContext(DWORD dwCharID, BYTE byValue)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it != m_mapContext.end())
    {
        it->second->m_byPage = byValue;
        return;
    }
    OpenMarketContext* pContext = OpenMarketContext::Alloc();
    pContext->m_byPage = byValue;
    m_mapContext.insert(ContextMap::value_type(dwCharID, pContext));
}

BOOL COpenMarketMgr::AddSearchResult(DWORD dwCharID, const CInstanceOpenMarket* pRecord)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it == m_mapContext.end())
    {
        BSAssertFail();
        return FALSE;
    }
    OpenMarketContext* pContext = it->second;
    OpenMarketContext::GoodsVector& vecGoods = pContext->m_vecGoods;
    for (OpenMarketContext::GoodsVector::iterator itGoods = vecGoods.begin();
         itGoods != vecGoods.end(); ++itGoods)
    {
        if ((*itGoods)->JID == pRecord->JID && (*itGoods)->PersnalID == pRecord->PersnalID)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    openmarket_goods* pGoods = openmarket_goods::New();
    pGoods->CopyFromSearchRecord(pRecord);
    // The context is in the map already: the insert changes nothing.
    m_mapContext.insert(ContextMap::value_type(dwCharID, pContext));
    vecGoods.push_back(pGoods);
    return TRUE;
}

void COpenMarketMgr::SendSearchPage(CGObjPC* pPC, BYTE byPage)
{
    CMsg* pMsg = pPC->AllocClientMsg(0xB50C);
    BYTE byResult = 1;
    pMsg->Write(byResult);
    if (!WriteSearchPage(pMsg, pPC->GetCharID(), byPage))
    {
        g_pBSNet->ReleaseMsg(pMsg);
        pPC->SendError(0xB50C, 0x701B);
        return;
    }
    pPC->SendClientMsg(pMsg);
}

BOOL COpenMarketMgr::RemoveContext(DWORD dwCharID)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it == m_mapContext.end())
        return FALSE;
    OpenMarketContext* pContext = it->second;
    pContext->Clear();
    OpenMarketContext::ReleaseContext(&pContext);
    m_mapContext.erase(it);
    return TRUE;
}

BOOL COpenMarketMgr::WriteSearchPage(CMsg* pMsg, DWORD dwCharID, BYTE byPage)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it == m_mapContext.end())
        return FALSE;
    WORD wCountPos = pMsg->m_wWritePos;
    BYTE byCount = 0;
    OpenMarketContext* pContext = it->second;
    pContext->m_byPage = byPage;
    OpenMarketContext::GoodsVector& vecGoods = pContext->m_vecGoods;
    if (vecGoods.empty())
    {
        BYTE byPages = 0;
        pMsg->Write(byPages);
        pMsg->Write(byCount);
        return TRUE;
    }
    BYTE byPages;
    pMsg->Write(byCount);
    if (vecGoods.size() <= 10)
    {
        byPages = 1;
    }
    else
    {
        byPages = (BYTE)(vecGoods.size() / 10);
        if (vecGoods.size() % 10)
            ++byPages;
    }
    pMsg->Write(byPages);
    unsigned int nIndex = pContext->m_byPage * 10;
    unsigned int nEnd = nIndex + 10;
    for (; nIndex < nEnd && nIndex < vecGoods.size(); ++nIndex)
    {
        if (vecGoods[nIndex] && !vecGoods[nIndex]->Status)
        {
            vecGoods[nIndex]->WriteTo(0xB50C, pMsg);
            ++byCount;
        }
    }
    // The count goes back to its place in the inline buffer of the packet.
    if (wCountPos + 1 > pMsg->m_wWritePos)
    {
        BSAssertFail();
        throw CMsgException();
    }
    pMsg->m_InlineBuf[wCountPos] = byCount;
    return TRUE;
}

WORD COpenMarketMgr::PostAsyncQeury(CGObjPC* pPC, GoodsList* pGoods, int nOperation, DWORD dwArg)
{
    DWORD dwCharID = pPC->GetCharID();
    AQ_OpenMarket* pJob = AQ_OpenMarket::Alloc();
    if (!pJob->Init(pGoods, nOperation, dwCharID, dwArg))
    {
        pJob->ReturnToPool();
        LogPrintf(0x2000000,
                  "##%s %d##AQ Initializing is failed. Requester will be logout! [OPERATION : %d] "
                  "[CharDBID : %d]",
                  "COpenMarketMgr::PostAsyncQeury", 2187, nOperation, dwCharID);
        return 2;
    }
    if (GameDBJob_Post(pJob, 1) != 1)
    {
        LogPrintf(0x2000000,
                  "##%s %d##Open market AQ posting is failed. Requester will be logout! "
                  "[OPERATION : %d] [CharDBID : %d]",
                  "COpenMarketMgr::PostAsyncQeury", 2202, nOperation, dwCharID);
        return 2;
    }
    return 1;
}

void COpenMarketMgr::OnQueryDone(AQ_OpenMarket* pJob, BOOL bSucceeded)
{
    if (!pJob)
        BSAssertFail();
    if (bSucceeded == 1)
        AsyncQuerySucceeded(pJob);
    else
        AsyncQueryFailed(pJob);
}

void COpenMarketMgr::AsyncQuerySucceeded(AQ_OpenMarket* pJob)
{
    CGObjPC* pPC = CGame::FindPCByCharID(pJob->m_dwCharID);
    if (!pPC)
    {
        LogPrintf(0x2000000, "##%s %d## Requester is offline. [CharID: %d]",
                  "COpenMarketMgr::AsyncQuerySucceeded", 2237, pJob->m_dwCharID);
        return;
    }
    GoodsList* pGoods = &pJob->m_listGoods;
    CGStorage* pInventory = (CGStorage*)pPC->GetInventory();
    BYTE byResult = 1;
    switch (pJob->m_nKind)
    {
    case OPEN_MARKET_OP_INSERT:
        {
            CMsg* pMsg = pPC->AllocClientMsg(0xB508);
            pMsg->Write(byResult);
            WriteGoodsList(pMsg, 0xB508, pGoods, NULL);
            pPC->SendClientMsg(pMsg);
        }
        break;
    case OPEN_MARKET_OP_RECEIPT:
        {
            CMsg* pMsg = pPC->AllocClientMsg(0xB50B);
            pMsg->Write(byResult);
            WriteGoodsList(pMsg, 0xB50B, pGoods, NULL);
            pPC->SendClientMsg(pMsg);
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
            {
                if (!pPC->GetOpenMarketAgent()->RemoveGoods((*it)->PersnalID))
                    BSAssertFail();
            }
        }
        break;
    case OPEN_MARKET_OP_CANCLE_2:
    case OPEN_MARKET_OP_CANCLE_3:
        {
            pInventory->CountEmptySlot(13, -1);
            CMsg* pMsg = pPC->AllocClientMsg(0xB509);
            pMsg->Write(byResult);
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
            {
                openmarket_goods* pEntry = *it;
                CGItem* pItem = CreateGoodsItem(pPC, pEntry);
                if (!pItem)
                {
                    g_pBSNet->ReleaseMsg(pMsg);
                    pPC->Disconnect(4);
                    return;
                }
                pEntry->m_listItem.clear();
                pItem->SetOwner(GObj_Cast(pPC));
                // The item made here stays alive when it cannot be placed.
                if (pInventory->GetItem(pEntry->m_bySlot) ||
                    !pInventory->PutItem(pEntry->m_bySlot, pItem))
                {
                    g_pBSNet->ReleaseMsg(pMsg);
                    pPC->Disconnect(4);
                    return;
                }
            }
            WriteGoodsList(pMsg, 0xB509, pGoods, pPC);
            pPC->SendClientMsg(pMsg);
        }
        break;
    case OPEN_MARKET_OP_SEARCH:
        {
            CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x38);
            if (!pTable)
            {
                LogPrintf(0x2000001, "LOADTARGET__OPEN_MARKET_SELECT Get table failed (%d)",
                          2505);
                return;
            }
            if (pJob->m_listRecord.size())
            {
                for (CDBRecordList::iterator it = pJob->m_listRecord.begin();
                     it != pJob->m_listRecord.end(); ++it)
                {
                    if (!AddSearchResult(pJob->m_dwCharID, (const CInstanceOpenMarket*)*it))
                    {
                        CDBObjectList_DetachAndClear(&pJob->m_listRecord, pTable);
                        LogPrintf(0x2000001,
                                  "LOADTARGET_OPENMARKET_SELECT Create openmarket search info "
                                  "failed",
                                  2519);
                        return;
                    }
                }
                CDBObjectList_DetachAndClear(&pJob->m_listRecord, pTable);
            }
            SendSearchPage(pPC, (BYTE)pJob->m_dwSearchArg);
        }
        break;
    case OPEN_MARKET_OP_PURCHASE:
        {
            pInventory->CountEmptySlot(13, -1);
            CMsg* pMsg = pPC->AllocClientMsg(0xB50A);
            pMsg->Write(byResult);
            if (pGoods->empty() || !pGoods->front()->m_listItem.size())
            {
                g_pBSNet->ReleaseMsg(pMsg);
                pPC->Disconnect(4);
                return;
            }
            openmarket_goods* pEntry = pGoods->front();
            CGItem* pItem = CreateGoodsItem(pPC, pEntry);
            if (!pItem)
            {
                g_pBSNet->ReleaseMsg(pMsg);
                pPC->Disconnect(4);
                return;
            }
            pEntry->m_listItem.clear();
            pItem->SetOwner(GObj_Cast(pPC));
            if (pInventory->GetItem(pEntry->m_bySlot) ||
                !pInventory->PutItem(pEntry->m_bySlot, pItem))
            {
                g_pBSNet->ReleaseMsg(pMsg);
                pPC->Disconnect(4);
                return;
            }
            if (GObj_Cast(pItem)->IsContainerSummonerItem() == 1 && pEntry->m_listCOS.size())
            {
                CDBRecord* pCOS = pEntry->m_listCOS.front();
                ((CInstanceCOS*)pCOS)->ResolveRefObj();
                ((CGItemCOSSummoner*)pItem)->SetEngagedCOS((CInstanceCOS*)pCOS);
                pEntry->m_listCOS.clear();
            }
            WriteGoodsList(pMsg, 0xB50A, pGoods, pPC);
            pPC->SendClientMsg(pMsg);
            GetSingleton_CLogBuilder()->LogOpenMarketGoods(0xA6, pPC, pGoods->front());
            // The sold notice of the seller goes through the shard manager.
            CMsg* pNotice = g_pBSNet->AllocMsg(FALSE);
            pNotice->SetOpcode(0x3510);
            pNotice->Write(pEntry->JID);
            WriteGoodsList(pNotice, 0x3510, pGoods, NULL);
            CMainProcess::SendToShardManager(pNotice);
            GetSingleton_CLogBuilder()->LogOpenMarketGoods(0xA5, pPC, pGoods->front());
            EraseContextGoods(pPC->GetCharID(), pEntry->CharName16, pEntry->PersnalID);
        }
        break;
    case OPEN_MARKET_OP_SELECT:
        {
            CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x38);
            if (!pTable)
            {
                LogPrintf(0x2000001, "LOADTARGET__OPEN_MARKET_SELECT Get table failed (%d)",
                          2536);
                return;
            }
            CMsg* pMsg = pPC->AllocClientMsg(0xB50E);
            pMsg->Write(byResult);
            if (!pJob->m_listRecord.size())
            {
                byResult = 0;
                pMsg->Write(byResult);
                pPC->SendClientMsg(pMsg);
                return;
            }
            COpenMarketAgent* pAgent = pPC->GetOpenMarketAgent();
            for (CDBRecordList::iterator it = pJob->m_listRecord.begin();
                 it != pJob->m_listRecord.end(); ++it)
            {
                if (!pAgent->AddGoods(pPC, (const CInstanceOpenMarket*)*it))
                {
                    g_pBSNet->ReleaseMsg(pMsg);
                    CDBObjectList_DetachAndClear(&pJob->m_listRecord, pTable);
                    LogPrintf(0x2000000,
                              "LOADTARGET__OPEN_MARKET_SELECT Create OpenMarket info failed (%d)",
                              2570);
                    pPC->Disconnect(4);
                    return;
                }
            }
            CDBObjectList_DetachAndClear(&pJob->m_listRecord, pTable);
            time(NULL);
            UpdateOpenMarketGoods(0, GObj_Cast(pPC)->GetJID());
            WriteGoodsList(pMsg, 0xB50E, pAgent->GetGoodsList(), NULL);
            pPC->SendClientMsg(pMsg);
        }
        break;
    case OPEN_MARKET_OP_SELECT_ITEMS:
        {
            CMsg* pMsg = pPC->AllocClientMsg(0xB506);
            pMsg->Write(byResult);
            pMsg->Write(pJob->m_bySelectArg);
            WriteGoodsList(pMsg, 0xB506, pGoods, pPC);
            pPC->SendClientMsg(pMsg);
        }
        break;
    case OPEN_MARKET_OP_UPDATE:
        {
            CMsg* pMsg = pPC->AllocClientMsg(0x350D);
            WriteGoodsList(pMsg, 0x350D, pGoods, NULL);
            pPC->SendClientMsg(pMsg);
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
            {
                openmarket_goods* pEntry = *it;
                if (!pEntry)
                {
                    pPC->Disconnect(4);
                    return;
                }
                if (pEntry->Status == 0xFF)
                {
                    GetSingleton_CLogBuilder()->LogOpenMarketGoods(0xA8, pPC, pEntry);
                    pPC->GetOpenMarketAgent()->RemoveGoods(pEntry->PersnalID);
                }
                else if (!pEntry->UseCash && pEntry->Status != 2)
                {
                    LogPrintf(0x1000000,
                              "##%s %d## QUERY_OPENMARKET_UPDATE is not logging in logDB. "
                              "[Status: %d]",
                              "COpenMarketMgr::AsyncQuerySucceeded", 2655, pEntry->Status);
                }
            }
        }
        break;
    default:
        BSAssertFail();
        break;
    }
}

void COpenMarketMgr::AsyncQueryFailed(AQ_OpenMarket* pJob)
{
    CGObjPC* pPC = CGame::FindPCByCharID(pJob->m_dwCharID);
    if (!pPC)
    {
        LogPrintf(0x2000000, "##%s %d## Requester is offline. [CharID: %d]",
                  "COpenMarketMgr::AsyncQueryFailed", 2676, pJob->m_dwCharID);
        return;
    }
    switch (pJob->m_nKind)
    {
    case OPEN_MARKET_OP_INSERT:
    case OPEN_MARKET_OP_RECEIPT:
    case OPEN_MARKET_OP_CANCLE_2:
    case OPEN_MARKET_OP_CANCLE_3:
    case OPEN_MARKET_OP_UPDATE:
        pPC->Disconnect(4);
        break;
    case OPEN_MARKET_OP_SEARCH:
        pPC->SendError(0xB50C, 2);
        break;
    case OPEN_MARKET_OP_SELECT:
        pPC->SendError(0xB50E, 2);
        break;
    case OPEN_MARKET_OP_SELECT_ITEMS:
        pPC->SendError(0xB506, 2);
        break;
    case OPEN_MARKET_OP_PURCHASE:
        {
            // -1 sold out, -2 expired, -3 gone: the goods of the search results take the
            // status; any other result of the procedure is logged ("unknown SP result").
            int nResult = (int)pJob->m_nResult;
            if (nResult != -1 && nResult != -2 && nResult != -3)
            {
                LogPrintf(0x2000001,
                          "##%s %d## \xB9\xAB\xBD\xBC\xC0\xCF\xC0\xCE\xB5\xA5 "
                          "\xBF\xA9\xB1\xE2\xBC\xAD \xBB\xB8\xB3\xC4?? AQ OP (%d) : SP RESULT(%d)",
                          "COpenMarketMgr::AsyncQueryFailed", 2768, OPEN_MARKET_OP_PURCHASE,
                          nResult);
                pPC->Disconnect(4);
                break;
            }
            GoodsList* pGoods = &pJob->m_listGoods;
            for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
            {
                DWORD dwCharID = pPC->GetCharID();
                openmarket_goods* pEntry =
                    FindContextGoods(dwCharID, (*it)->CharName16, (*it)->PersnalID);
                if (!pEntry)
                    BSAssertFail();
                else if ((int)pJob->m_nResult == -3)
                    pEntry->Status = 0xFF;
                else if ((int)pJob->m_nResult == -2)
                    pEntry->Status = 2;
                else if ((int)pJob->m_nResult == -1)
                    pEntry->Status = 1;
                else
                    BSAssertFail();
                pPC->SendError(0xB50A, 0x701A);
            }
        }
        break;
    default:
        BSAssertFail();
        break;
    }
}

void COpenMarketMgr::OnRequestFailed(CMsg* pMsg, GoodsList* pGoods, WORD wError, WORD wOpcode,
                                     CGObjPC* pPC)
{
    pMsg->SkipRemaining();
    if (pGoods)
    {
        for (GoodsList::iterator it = pGoods->begin(); it != pGoods->end(); ++it)
        {
            openmarket_goods* pEntry = *it;
            if (pEntry)
                openmarket_goods::Delete(&pEntry);
        }
    }
    if (!pPC)                                   // the requester left: no answer
        return;
    if (wError == 2 || wError == 0x7018 || wError == 0x701D)
        pPC->Disconnect(4);
    else
        pPC->SendError(wOpcode, wError);
}

openmarket_goods* COpenMarketMgr::FindContextGoods(DWORD dwCharID, const std::string& strCharName,
                                                   int nPersnalID)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it == m_mapContext.end() || !it->second)
        return NULL;
    return it->second->FindItem(strCharName, nPersnalID);
}

BOOL COpenMarketMgr::EraseContextGoods(DWORD dwCharID, const std::string& strCharName,
                                       int nPersnalID)
{
    ContextMap::iterator it = m_mapContext.find(dwCharID);
    if (it == m_mapContext.end() || !it->second)
        return FALSE;
    return it->second->EraseItem(nPersnalID, strCharName);
}

void COpenMarketMgr::ParseFeeRates(const char* pszValue, int* pnRate)
{
    char szToken[0x80];
    szToken[0] = 0;
    memset(szToken + 1, 0, sizeof(szToken) - 1);
    char* pszText = new char[0x100];
    // The value is the format of the copy.
    if (StringCchPrintfA(pszText, 0x100, pszValue) != S_OK)
    {
        BSAssertFail();
        delete[] pszText;
        return;
    }
    const char* pszCursor = Cfg_ReadNextToken(pszText, szToken, sizeof(szToken));
    int nRates = 0;
    while (pszCursor && nRates < 4)                     // the price tiers 0 .. 3
    {
        int nTokenLen = lstrlenA(szToken);
        if (CompareStringA(0x400, 0, ",", lstrlenA(","), szToken, nTokenLen) != CSTR_EQUAL)
        {
            *pnRate = atol(szToken);
            ++pnRate;
            ++nRates;
        }
        pszCursor = Cfg_ReadNextToken(pszCursor, szToken, sizeof(szToken));
    }
    delete[] pszText;
}

void COpenMarketMgr::SetSetFeeRates(const char* pszValue)
{
    ParseFeeRates(pszValue, m_anSetFeeRate);
}

void COpenMarketMgr::SetSellFeeRates(const char* pszValue)
{
    ParseFeeRates(pszValue, m_anSellFeeRate);
}
