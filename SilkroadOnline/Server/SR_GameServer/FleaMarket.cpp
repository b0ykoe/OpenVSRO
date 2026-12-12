#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/FMarketManager.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <new>

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AgentMsg.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "BSLib/DB/Database.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include <strsafe.h>
#include <math.h>
#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"           // CDateTime
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/OverlappedJobMgr.h"

extern IBSNet* g_pBSNet;

namespace
{

// The static objects of FleaMarket.cpp, in the order of the binary.
// 0xCC4CB0: the agent message of BroadcastToParticipants.
CAgentMsg s_AgentMsg;

CFMarketManager s_FMarketManager;                       // 0xCCECC8

const char s_szSourceFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\FleaMarket.cpp";

// The highest price of a stall item (9,999,999,999).
const __int64 FMARKET_MAX_PRICE = 0x2540BE3FFLL;

// The InteractionAbuser.log line of a check of SellFMarketItem.
void LogAbuser(int nLine, CGObjPC* pPC)
{
    LogFile_AppendTimestampedLine("InteractionAbuser.log", "%s, %s, %d, %s",
                                  "CFleaMarket::SellFMarketItem", s_szSourceFile, nLine,
                                  GObj_Cast(pPC)->GetCharName());
}

void WriteBYTE(CMsg* pMsg, BYTE byValue)
{
    pMsg->WriteBytes(&byValue, 1);
}

void WriteWORD(CMsg* pMsg, WORD wValue)
{
    pMsg->WriteBytes(&wValue, 2);
}

void WriteDWORD(CMsg* pMsg, DWORD dwValue)
{
    pMsg->WriteBytes(&dwValue, 4);
}

// The 0x30B7 notice of a visitor who entered (2) or left (1) to one participant.
void SendParticipantNotice(CGObjPC* pTo, BYTE byKind, CGObjPC* pPC)
{
    CMsg* pMsg = pTo->AllocClientMsg(0x30B7);
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    WriteBYTE(pMsg, byKind);
    WriteDWORD(pMsg, dwID);
    pTo->SendClientMsg(pMsg);
}

// The block of the item (slot 303, +4) has the flag 2 (+0x38).
BOOL IsSlot303Flag2(CGItem* pItem)
{
    void* pObject = pItem->GetCharData();
    if (!pObject)
        return FALSE;
    const CInstanceCOS* pCOS = (const CInstanceCOS*)((const CharData*)pObject)->m_pRecord;
    return pCOS && (pCOS->State & 2);
}

// The stream 0xCD3A80 is the game server's 0x18-byte CMsgStream (+14 the source, 0xCD3A94).
CMsgStream& GetPCDataMsgStream()
{
    return g_PCDataStream;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

CMsg* Transaction_NewMsg7C00(DWORD dwID, WORD wValue)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C00);
    pMsg->WriteBytes(&dwID, 4);
    pMsg->WriteBytes(&wValue, 2);
    return pMsg;
}

void TRADE_INFO::AddItem(DWORD dwID, trade_item* pItem, BYTE* pbyIndex)
{
    *pbyIndex = 0xFF;
    TRADE_SIDE& side = aSide[dwID == aSide[1].dwID];
    if (side.listItem.size() > 12)
        BSAssertFail();
    if (std::find(side.listItem.begin(), side.listItem.end(), pItem) != side.listItem.end())
    {
        *pbyIndex = 0;
        return;
    }
    *pbyIndex = (BYTE)side.listItem.size();
    side.listItem.push_back(pItem);
}

BYTE CGItem::GetReqLevel(BYTE byIndex)
{
    CInstanceItem* pRecord = GetRecord();
    if (byIndex >= 4)
        BSAssertFail();
    const RefObjReqLevel& req = pRecord->m_pRefObj->ReqLevel[byIndex];
    if (req.Type < 0)
        return 0;
    return req.Level;
}

CAgentMsg::CAgentMsg()
{
    m_nUsedSessions = 0;
    memset(m_adwUsedSession, 0, sizeof(m_adwUsedSession));
    for (int i = 0; i < MAX_AGENT_SESSION; ++i)
        m_avecClient[i].reserve(1000);
}

std::vector<std::string> g_vecFMarketTitleSuffix;      // 0xCCECB4


// ---------------------------------------------------------------------------------------------
// FMARKET_SLOT

WORD FMARKET_SLOT::Set(CGObjPC* pOwner, BYTE byInvSlot, const FMARKET_INFO* pInfo, CMsg* pMsg)
{
    WORD wResult;
    CGItem* pGItem = ((CGObjChar*)pOwner)->GetInventoryItem(byInvSlot);
    if (!pGItem)
    {
        wResult = 0x3C06;
    }
    else if (pInfo->IsSlotListed(byInvSlot) == 1)
    {
        wResult = 0x3C13;
    }
    else if (GObj_Cast(pGItem)->IsContainerSummonerItem() == 1 && IsSlot303Flag2(pGItem))
    {
        wResult = 0x3C3A;
    }
    else if (GObj_Cast(pGItem)->IsDevilSpirit() == 1 && pGItem->IsAvatarPeriodValid())
    {
        return 0x3C55;
    }
    else if (!GObj_Cast(pGItem)->CanTrade() || GObj_Cast(pGItem)->IsSpecialty() == 1)
    {
        wResult = 0x3C2D;
    }
    else
    {
        __int64 nItemSerial = GObj_Cast(pGItem)->GetID64();
        pItem = pGItem;
        bySlot = byInvSlot;
        nSerial = nItemSerial;
        pMsg->Read(wCount);
        if (wCount != (WORD)pItem->GetStockCount() || wCount > pItem->GetMaxStack()
            || wCount > (WORD)pItem->GetStockCount())
        {
            wResult = 0x3C07;
        }
        else
        {
            pMsg->Read(nPrice);
            if (nPrice < 0 || nPrice > FMARKET_MAX_PRICE)
            {
                wResult = 0x3C08;
            }
            else
            {
                pMsg->Read(dw1C);
                if (dw1C)
                    return 1;
                wResult = 0x3C3C;
            }
        }
    }
    Reset();
    return wResult;
}

// ---------------------------------------------------------------------------------------------
// FMARKET_INFO

FMARKET_INFO::FMARKET_INFO()
{
    Reset();
}

void FMARKET_INFO::Reset()
{
    m_byOpen = 0;
    m_by39 = 0;
    m_strTitle.clear();
    m_strMessage.clear();
    m_vecParticipant.clear();
    m_by3A = 0;
    for (int i = 0; i < SLOT_COUNT; ++i)
        m_aSlot[i].Reset();
}

WORD FMARKET_INFO::Open(CMsg* pMsg, CGObjPC* pOwner)
{
    *pMsg >> m_strTitle;
    if (!m_strTitle.size() || m_strTitle.size() > 0x40)
        return 0x3C09;
    if (pOwner->NotifyIfBlocked(0) == 1)
    {
        m_strTitle = GObj_Cast(pOwner)->GetCharName();
        size_t nCount = g_vecFMarketTitleSuffix.size();
        const std::string& strSuffix = g_vecFMarketTitleSuffix[rand() % nCount];
        m_strTitle.append(strSuffix.c_str());
    }
    if (m_vecParticipant.size())
        BSAssertFail();
    m_vecParticipant.push_back(pOwner);
    return 1;
}

BOOL FMARKET_INFO::IsSlotListed(BYTE byInvSlot) const
{
    for (int i = 0; i < SLOT_COUNT; ++i)
    {
        if (m_aSlot[i].pItem && m_aSlot[i].bySlot == byInvSlot)
            return TRUE;
    }
    return FALSE;
}

void FMARKET_INFO::Write(CMsg* pMsg, CGObjPC* pExclude)
{
    *pMsg << m_strMessage.c_str();
    pMsg->WriteBytes(&m_byOpen, 1);
    pMsg->WriteBytes(&m_by39, 1);
    WriteSlots(pMsg);
    BYTE byCount = (BYTE)m_vecParticipant.size();
    if (byCount < 2)
        BSAssertFail();
    WriteBYTE(pMsg, (BYTE)(byCount - 2));
    for (int i = 1; i < byCount; ++i)
    {
        CGObjPC* pPC = m_vecParticipant[i];
        if (pPC != pExclude)
            WriteDWORD(pMsg, ((CGObjChar*)pPC)->GetObjectID());
    }
}

void FMARKET_INFO::WriteSlots(CMsg* pMsg)
{
    // The shared stream is emptied and attached to the packet (sub_42C8F0).
    CMsgStream& stream = GetPCDataMsgStream();
    stream.m_pSource = NULL;
    stream.m_nWritePos = 0;
    stream.m_nReadPos = 0;
    stream.m_dw08 = 0;
    stream.m_nCapacity = 0;
    stream.m_pBuffer = NULL;
    new (&stream) CMsgStream(pMsg);
    for (int i = 0; i < SLOT_COUNT; ++i)
    {
        FMARKET_SLOT& slot = m_aSlot[i];
        if (!slot.pItem)
            continue;
        stream.Write<BYTE>((BYTE)i);
        if (!slot.pItem)
            BSAssertFail();
        GObj_Cast(slot.pItem)->WriteToStream(&stream, 1);
        stream.Write<BYTE>(slot.bySlot);
        stream.Write<WORD>(slot.wCount);
        stream.Write<__int64>(slot.nPrice);
    }
    stream.Detach(pMsg);
    WriteBYTE(pMsg, 0xFF);
}

void FMARKET_INFO::RelinkItems(CGObjPC* pOwner)
{
    for (int i = 0; i < SLOT_COUNT; ++i)
    {
        FMARKET_SLOT& slot = m_aSlot[i];
        CGItem* pItem = ((CGObjChar*)pOwner)->GetInventoryItem(slot.bySlot);
        if (pItem && GObj_Cast(pItem)->GetID64() == slot.nSerial)
            slot.pItem = pItem;
        else
            slot.pItem = NULL;
    }
}

// ---------------------------------------------------------------------------------------------
// CFleaMarket

CFleaMarket::CFleaMarket()
{
    m_pOwner = NULL;
    m_dw230 = 0;
}

CFleaMarket::~CFleaMarket()
{
}

WORD CFleaMarket::Open(CGObjPC* pOwner, CMsg* pMsg)
{
    Clear();
    if (m_pOwner || !pOwner)
        BSAssertFail();
    m_pOwner = pOwner;
    WORD wResult = m_Info.Open(pMsg, pOwner);
    if (wResult != 1)
        return wResult;

    m_dwOwnerID = ((CGObjChar*)pOwner)->GetObjectID();
    CMsg* pNotice = GameMsg_Alloc(0x30B8);
    DWORD dwValue = m_pOwner->GetAvatarNoticeParam();
    WriteDWORD(pNotice, ((CGObjChar*)m_pOwner)->GetObjectID());
    *pNotice << m_Info.m_strTitle.c_str();
    WriteDWORD(pNotice, dwValue);
    CGObj::SendToRegion((CGObjChar*)m_pOwner, pNotice);
    return 1;
}

void CFleaMarket::RemoveParticipant(CGObjPC* pPC)
{
    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    FMARKET_INFO::ParticipantVector::iterator it = std::find(vec.begin(), vec.end(), pPC);
    if (it == vec.end())
        return;
    vec.erase(it);
    for (size_t i = 0; i < vec.size(); ++i)
        SendParticipantNotice(vec[i], 1, pPC);
}

WORD CFleaMarket::AddParticipant(CGObjPC* pPC)
{
    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    if (std::find(vec.begin(), vec.end(), pPC) != vec.end())
        return 5;
    for (size_t i = 0; i < vec.size(); ++i)
        SendParticipantNotice(vec[i], 2, pPC);
    vec.push_back(pPC);
    return 1;
}

WORD CFleaMarket::SellFMarketItem(BYTE byIndex, CGObjPC* pBuyer)
{
    if (!m_pOwner || !pBuyer)
        return 2;
    if (m_pOwner == pBuyer)
        return 5;
    if (!m_pOwner->IsFMarketOwner() || pBuyer->StateBlock()[6] != 2)
    {
        LogAbuser(408, m_pOwner);
        m_pOwner->Disconnect(4);
        LogAbuser(415, pBuyer);
        pBuyer->Disconnect(4);
        return 2;
    }
    if (!m_Info.m_byOpen)
        return 0x3C2E;
    if (m_pOwner->StateBlock()[4] == 1 || m_Trade.dwStep == 5)
        return 2;

    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    if (std::find(vec.begin(), vec.end(), pBuyer) == vec.end())
        return 0x3C0F;
    if (byIndex >= FMARKET_INFO::SLOT_COUNT)
        return 0x3C10;
    FMARKET_SLOT* pSlot = &m_Info.m_aSlot[byIndex];
    if (!pSlot->pItem || pSlot->bySlot == 0xFF)
        return 0x3C10;
    WORD wCount = (WORD)pSlot->pItem->GetStockCount();
    if (pBuyer->GetRecord()->RemainGold < pSlot->nPrice)
        return 0x3C11;
    CGStorage* pInventory = pBuyer->GetInventory();
    if (!pInventory->CountEmptySlot(13, -1))
        return 0x3C12;
    if (m_Trade.dwStep == 5 || m_Trade.dwContextID)
        return 0x3C2E;

    GObj_Cast(m_pOwner)->BackupData(0x80, 0);
    GObj_Cast(pBuyer)->BackupData(0x80, 0);
    m_pOwner->vf426();
    pBuyer->vf426();
    m_Trade.Reset();
    m_Trade.dwContextID = m_dwOwnerID;
    m_Trade.dwSlotIndex = byIndex;
    m_Trade.dwStep = 5;
    m_Trade.nContext = TRADE_CONTEXT_FMARKET_SELL;
    TRADE_SIDE& buyer = m_Trade.aSide[0];
    TRADE_SIDE& seller = m_Trade.aSide[1];
    buyer.dwID = ((CGObjChar*)pBuyer)->GetObjectID();
    buyer.strName = GObj_Cast(pBuyer)->GetCharName();
    buyer.dwCharID = pBuyer->GetCharID();
    seller.dwID = ((CGObjChar*)m_pOwner)->GetObjectID();
    seller.strName = GObj_Cast(m_pOwner)->GetCharName();
    seller.dwCharID = m_pOwner->GetCharID();
    if (pBuyer->GetRecord()->RemainGold < pSlot->nPrice)
        BSAssertFail();
    seller.nGold = pSlot->nPrice;
    buyer.nGold = -pSlot->nPrice;

    trade_item* pEntry = new trade_item;
    if (pEntry)
    {
        pEntry->m_bySlot = pSlot->bySlot;
        pEntry->m_nDBID = pSlot->nSerial;
    }
    pEntry->m_byDestSlot = pInventory->FindFirstEmptySlot(13);
    BYTE byItemIndex;
    m_Trade.AddItem(((CGObjChar*)m_pOwner)->GetObjectID(), pEntry, &byItemIndex);
    if (m_Trade.dwSlotIndex >= FMARKET_INFO::SLOT_COUNT)
        BSAssertFail();

    if (!CTradeMgr::DealIt(&m_Trade))
    {
        LogAbuser(549, m_pOwner);
        m_pOwner->Disconnect(4);
        LogAbuser(556, pBuyer);
        pBuyer->Disconnect(4);
        return 2;
    }

    CLogBuilder* pBuilder = GetSingleton_CLogBuilder();
    pBuilder->LogItem((CGObjChar*)m_pOwner, (CGObjChar*)pBuyer, 0x4B, pEntry->m_bySlot, byIndex,
                      wCount, pSlot->nPrice, pSlot->pItem, NULL, 0);
    pBuilder = GetSingleton_CLogBuilder();
    pBuilder->LogItem((CGObjChar*)pBuyer, (CGObjChar*)m_pOwner, 0x4D, byIndex, pEntry->m_byDestSlot,
                      wCount, pSlot->nPrice, pSlot->pItem, NULL, 0);
    pSlot->Reset();

    AQ_ItemXChanger* pJob = AQ_ItemXChanger::Alloc();
    if (pJob->Init(NULL, &m_Trade))
    {
        CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
        if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
            return 1;
        LogPrintf(0x2000000,
                  "SellFMarketItem(): failed to post AQ_ItemXChanger. both of participants will "
                  "be logout! [CharDBIDs: %d, %d]",
                  m_Trade.aSide[0].dwCharID, m_Trade.aSide[1].dwCharID);
    }
    else
    {
        // A failed initialisation is not logged as a failed post too (the binary logs both).
        LogPrintf(0x2000000,
                  "SellFMarketItem(): Failed To Initialize AQ_ItemXChanger. This stall session "
                  "will be terminated abnormaly! [CharDBIDs: %d, %d]",
                  m_Trade.aSide[0].dwCharID, m_Trade.aSide[1].dwCharID);
        pJob->ReturnToPool();
    }
    m_pOwner->Disconnect(4);
    pBuyer->Disconnect(4);
    GetSingleton_CFMarketManager()->Close(m_Trade.dwContextID, 0x3C2F);
    return 0x3C2F;
}

void CFleaMarket::Close(WORD wReason)
{
    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    for (size_t i = 0; i < vec.size(); ++i)
    {
        CGObjPC* pPC = vec[i];
        if (pPC)
            pPC->SetFMarket(NULL, pPC->StateBlock()[6] == 4);
    }
    m_pOwner->SetField21D4(0);

    CMsg* pNotice = GameMsg_Alloc(0x30B9);
    WriteDWORD(pNotice, ((CGObjChar*)m_pOwner)->GetObjectID());
    pNotice->WriteBytes(&wReason, 2);
    CGObj::SendToRegion((CGObjChar*)m_pOwner, pNotice);

    if (m_Trade.dwStep == 5 || wReason == 0x3C2F || wReason == 0x3C48)
    {
        for (int i = 0; i < 2; ++i)
        {
            CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(m_Trade.aSide[i].dwID);
            if (pPC)
                pPC->Disconnect(4);
        }
        LogPrintf(0x1000000,
                  "FMarket: Close FMarket is requested.. Logout all associated users [reason: %d]",
                  wReason);
    }
    Clear();
}

WORD CFleaMarket::OnChangeRequest(CMsg* pReq, CMsg* pAns)
{
    BYTE byOp = pReq->ReadForwardOnly<BYTE>();
    if (byOp != 5 && byOp != 4 && byOp != 6 && m_Info.m_byOpen)
        return 0x3C2B;
    if (m_pOwner->StateBlock()[4] == 1 || m_Trade.dwStep == 5)
        return 5;

    switch (byOp)
    {
    case 1:     // the price of a slot
        {
            BYTE byIndex = pReq->ReadForwardOnly<BYTE>();
            if (byIndex >= FMARKET_INFO::SLOT_COUNT)
                return 0x3C10;
            FMARKET_SLOT& slot = m_Info.m_aSlot[byIndex];
            if (!slot.pItem)
                return 0x3C10;
            WORD wCount = pReq->ReadForwardOnly<WORD>();
            if ((int)wCount != (int)(WORD)slot.pItem->GetStockCount())
                return 0x3C07;
            __int64 nPrice = pReq->ReadForwardOnly<__int64>();
            if ((unsigned __int64)nPrice > (unsigned __int64)FMARKET_MAX_PRICE)
                return 0x3C08;
            if ((int)wCount > slot.pItem->GetMaxStack()
                || (int)wCount > (int)(WORD)slot.pItem->GetStockCount())
                return 0x3C07;
            __int64 nOldPrice = slot.nPrice;
            slot.nPrice = nPrice;
            pReq->ReadForwardOnly<WORD>();
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            WriteBYTE(pAns, byIndex);
            WriteWORD(pAns, wCount);
            pAns->WriteBytes(&nPrice, 8);
            WriteWORD(pAns, 0);
            GetSingleton_CLogBuilder()->LogItem((CGObjChar*)m_pOwner, NULL, 0x4A, 0xFF, byIndex,
                                                0, nPrice, NULL, NULL, nOldPrice);
            return 1;
        }

    case 2:     // an item into a slot (the first free one when the slot is used)
        {
            BYTE byIndex = pReq->ReadForwardOnly<BYTE>();
            if (byIndex >= FMARKET_INFO::SLOT_COUNT)
                return 0x3C10;
            if (m_Info.m_aSlot[byIndex].pItem)
            {
                byIndex = m_Info.FindFreeSlot();
                if (byIndex == 0xFF)
                    return 0x3C30;
            }
            FMARKET_SLOT* pSlot = &m_Info.m_aSlot[byIndex];
            if (pSlot->pItem)
            {
                BSAssertFail();
                return 0x3C10;
            }
            BYTE byInvSlot;
            pReq->Read(byInvSlot);
            if (byInvSlot < 13)
                return 0x3C06;
            WORD wResult = pSlot->Set(m_pOwner, byInvSlot, &m_Info, pReq);
            if (wResult != 1)
                return wResult;
            pReq->ReadForwardOnly<WORD>();
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            WriteWORD(pAns, 0);
            m_Info.WriteSlots(pAns);
            GetSingleton_CLogBuilder()->LogItem((CGObjChar*)m_pOwner, NULL, 0x48, byInvSlot,
                                                byIndex, pSlot->wCount, pSlot->nPrice, NULL,
                                                NULL, 0);
            return 1;
        }

    case 3:     // the item of a slot out
        {
            BYTE byIndex = pReq->ReadForwardOnly<BYTE>();
            if (byIndex >= FMARKET_INFO::SLOT_COUNT)
                return 0x3C10;
            FMARKET_SLOT* pSlot = &m_Info.m_aSlot[byIndex];
            if (!pSlot->pItem)
                return 0x3C10;
            DWORD dwRefID = GObj_Cast(pSlot->pItem)->GetRefObjID();
            GetSingleton_CLogBuilder()->LogItem((CGObjChar*)m_pOwner, NULL, 0x49, byIndex,
                                                pSlot->bySlot, 0, (__int64)dwRefID, NULL, NULL,
                                                0);
            pReq->ReadForwardOnly<WORD>();
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            WriteWORD(pAns, 0);
            pSlot->Reset();
            m_Info.WriteSlots(pAns);
            return 1;
        }

    case 4:
        {
            BYTE byValue = pReq->ReadForwardOnly<BYTE>();
            if (byValue >= 3)
                return 0x3C2B;
            m_Info.m_by39 = byValue;
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            WriteBYTE(pAns, byValue);
            return 1;
        }

    case 5:     // open / close the sale
        {
            BYTE byOpen = pReq->ReadForwardOnly<BYTE>();
            if (byOpen >= 2)
                return 0x3C31;
            pReq->ReadForwardOnly<WORD>();
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            WriteBYTE(pAns, byOpen);
            WriteWORD(pAns, 0);
            m_Info.m_byOpen = byOpen;
            return 1;
        }

    case 6:     // the message (up to 64 characters, may be empty)
        {
            std::string strMessage;
            *pReq >> strMessage;
            if (strMessage.size() > 0x40)
                return 0x3C0A;
            m_Info.m_strMessage.assign(strMessage, 0, std::string::npos);
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            *pAns << strMessage;
            return 1;
        }

    case 7:     // the title (1 .. 64 characters), 0x30BB around the owner
        {
            std::string strTitle;
            *pReq >> strTitle;
            if (!strTitle.size() || strTitle.size() > 0x40)
                return 0x3C09;
            m_Info.m_strTitle.assign(strTitle, 0, std::string::npos);
            CMsg* pNotice = GameMsg_Alloc(0x30BB);
            WriteDWORD(pNotice, ((CGObjChar*)m_pOwner)->GetObjectID());
            *pNotice << strTitle.c_str();
            CGObj::SendToRegion((CGObjChar*)m_pOwner, pNotice);
            WriteBYTE(pAns, 1);
            WriteBYTE(pAns, byOp);
            return 1;
        }

    default:
        return 5;
    }
}

WORD CFleaMarket::CanEnter(CGObjPC* pPC)
{
    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    if (vec.size() == 8)
        return 0x3C18;
    return std::find(vec.begin(), vec.end(), pPC) != vec.end() ? 0x3C19 : 1;
}

void CFleaMarket::WriteInfo(CMsg* pMsg, CGObjPC* pExclude)
{
    WriteDWORD(pMsg, ((CGObjChar*)m_pOwner)->GetObjectID());
    m_Info.Write(pMsg, pExclude);
}

void CFleaMarket::OnSold()
{
    if (m_Trade.dwStep != 5)
        BSAssertFail();
    CGObjPC* pBuyer = (CGObjPC*)CGame::FindObjectByID(m_Trade.aSide[0].dwID);
    if (pBuyer)
    {
        CMsg* pAnswer = pBuyer->AllocClientMsg(0xB0B4);
        BYTE byIndex = (BYTE)m_Trade.dwSlotIndex;
        WriteBYTE(pAnswer, 1);
        WriteBYTE(pAnswer, byIndex);
        pBuyer->SendClientMsg(pAnswer);

        // The sold items are in the inventory of the buyer now.
        CGObjChar* pSeller = CGame::FindObjectByID(m_Trade.aSide[1].dwID);
        TRADE_SIDE::ItemList& list = m_Trade.aSide[1].listItem;
        for (TRADE_SIDE::ItemList::iterator it = list.begin(); it != list.end(); ++it)
        {
            trade_item* pEntry = *it;
            CGStorage* pInventory = pBuyer->GetInventory();
            if (!pInventory)
                BSAssertFail();
            CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
            if (!pItem)
            {
                BSAssertFail();
                continue;
            }
            if (GObj_Cast(pItem)->IsQuest_n_EventItem())
            {
                GObj_Cast((CGObjChar*)pBuyer)->RaiseEvent2(0x21, 0, pItem);
                if (pSeller)
                    GObj_Cast(pSeller)->RaiseEvent2(0x21, 0, pItem);
            }
        }
    }

    if (!m_Trade.aSide[0].strName.size())
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(0x30B7);
    BYTE byIndex = (BYTE)m_Trade.dwSlotIndex;
    WriteBYTE(pMsg, 3);
    WriteBYTE(pMsg, byIndex);
    if (pBuyer)
    {
        if (GObj_Cast((CGObjChar*)pBuyer)->GetJobState() == 4
            || !GObj_Cast((CGObjChar*)pBuyer)->GetJobState())
            *pMsg << GObj_Cast(pBuyer)->GetCharName();
        else
            *pMsg << pBuyer->GetName2();
    }
    else
    {
        std::string strName("unknown");
        *pMsg << strName.c_str();
    }
    m_Info.RelinkItems(m_pOwner);
    m_Info.WriteSlots(pMsg);
    BroadcastToParticipants(pMsg);
    m_Trade.Reset();
}

void CFleaMarket::OnBought()
{
    if (m_Trade.dwStep != 5)
        BSAssertFail();
    CGObjPC* pBuyer = (CGObjPC*)CGame::FindObjectByID(m_Trade.aSide[0].dwID);
    if (pBuyer)
    {
        CMsg* pAnswer = pBuyer->AllocClientMsg(0xB463);
        WriteBYTE(pAnswer, 1);
        pBuyer->SendClientMsg(pAnswer);

        // The items of side 1 are in the inventory of side 0 now.
        CGObjChar* pSeller = CGame::FindObjectByID(m_Trade.aSide[1].dwID);
        TRADE_SIDE::ItemList& list = m_Trade.aSide[1].listItem;
        for (TRADE_SIDE::ItemList::iterator it = list.begin(); it != list.end(); ++it)
        {
            trade_item* pEntry = *it;
            CGStorage* pInventory = pBuyer->GetInventory();
            if (!pInventory)
                BSAssertFail();
            CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
            if (!pItem)
            {
                BSAssertFail();
                continue;
            }
            if (GObj_Cast(pItem)->IsQuest_n_EventItem())
            {
                GObj_Cast((CGObjChar*)pBuyer)->RaiseEvent2(0x21, 0, pItem);
                if (pSeller)
                    GObj_Cast(pSeller)->RaiseEvent2(0x21, 0, pItem);
            }
        }
    }

    if (m_Trade.aSide[0].nGold <= -100000)
    {
        CGObjPC* pSeller = (CGObjPC*)CGame::FindObjectByID(m_Trade.aSide[1].dwID);
        if (pSeller)
        {
            DWORD dwResult = 0;
            if (rand() % 1000 == 1 && pBuyer)
            {
                pBuyer->CreateItemByCodeName(0, "ITEM_ETC_WARENETWORK_EVENT", 1, &dwResult,
                                            5, 0, 0, 0, 0, 1, 0, 0);
            }
            if (rand() % 1000 == 1)
            {
                pSeller->CreateItemByCodeName(0, "ITEM_ETC_WARENETWORK_EVENT", 1,
                                            &dwResult, 5, 0, 0, 0, 0, 1, 0, 0);
            }
        }
    }

    if (!m_Trade.aSide[0].strName.size())
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(0x30B7);
    BYTE byIndex = (BYTE)m_Trade.dwSlotIndex;
    WriteBYTE(pMsg, 4);
    WriteBYTE(pMsg, byIndex);
    if (pBuyer)
    {
        if (GObj_Cast((CGObjChar*)pBuyer)->GetJobState() == 4
            || !GObj_Cast((CGObjChar*)pBuyer)->GetJobState())
            *pMsg << GObj_Cast(pBuyer)->GetCharName();
        else
            *pMsg << pBuyer->GetName2();
    }
    else
    {
        std::string strName("unknown");
        *pMsg << strName.c_str();
    }
    m_Info.RelinkItems(m_pOwner);
    m_Info.WriteSlots(pMsg);
    BroadcastToParticipants(pMsg);
    m_Trade.Reset();
}

void CFleaMarket::SendChat(const std::string& strSender, const std::string& strMessage)
{
    CMsg* pMsg = GameMsg_Alloc(0x3026);
    WriteBYTE(pMsg, 9);
    *pMsg << strSender.c_str();
    *pMsg << strMessage.c_str();
    BroadcastToParticipants(pMsg);
}

void CFleaMarket::BroadcastToParticipants(CMsg* pMsg)
{
    s_AgentMsg.Reset();
    int nCount = 0;
    FMARKET_INFO::ParticipantVector& vec = m_Info.m_vecParticipant;
    for (size_t i = 0; i < vec.size(); ++i)
    {
        if (!(vec.at(i))->GetClientContext())
        {
            LogPrintf(0x2000001,
                      "CFleaMarket::BroadcastToParticipants() - Cant get client context from "
                      "PC!!!");
            continue;
        }
        s_AgentMsg.AddTargetClient((vec[i])->GetClientContext());
        ++nCount;
    }
    if (nCount > 0)
        s_AgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    g_pBSNet->ReleaseMsg(pMsg);
}
