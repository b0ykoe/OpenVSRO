#include "SR_GameServer/TradeMgr.h"

#include <math.h>

#include <new>
#include <string>

#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_OpenMarket.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjPC.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/GameTime.h"
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "NavMesh_new/RegionID.h"

namespace
{

CTradeMgr s_TradeMgr;                       // 0xCCEE3C

const char s_szSourceFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\TradeMgr.cpp";

// A failed check of a player to InteractionAbuser.log.
void LogAbuser(const char* pszFunction, int nLine, CGObjPC* pPC)
{
    LogFile_AppendTimestampedLine("InteractionAbuser.log", "%s, %s, %d, %s", pszFunction,
                                  s_szSourceFile, nLine, GObj_Cast(pPC)->GetCharName());
}

// The stream 0xCD3A80 is the game server's 0x18-byte CMsgStream (+14 the source, 0xCD3A94).
CMsgStream& GetPCDataMsgStream()
{
    return g_PCDataStream;
}

// The distance limit of an established trade (0xB460DC).
const float TRADE_MAX_DISTANCE = 320.0f;

}  // namespace

LONG Timestamp_GetSpan(const TIMESTAMP_STRUCT* pFrom, int nUnit, const TIMESTAMP_STRUCT* pTo)
{
    CDateTime dtFrom(pFrom->year, pFrom->month, pFrom->day, pFrom->hour, pFrom->minute,
                     pFrom->second);
    CDateTime dtTo(pTo->year, pTo->month, pTo->day, pTo->hour, pTo->minute, pTo->second);
    CTimeSpan span = dtTo - dtFrom;
    switch (nUnit)
    {
    case 0:
        return span.GetDays();
    case 1:
        return span.GetTotalHours();
    case 2:
        return span.GetTotalMinutes();
    case 3:
        return span.GetTotalSeconds();
    default:
        return 0;
    }
}

// The static objects of TradeMgr.cpp.

// ---------------------------------------------------------------------------------------------
// TRADE_SIDE / TRADE_INFO (trade_p2p)

void TRADE_SIDE::WriteItems(CMsg* pMsg, BOOL bWithSlot) const
{
    BYTE byCount = (BYTE)listItem.size();
    pMsg->WriteBytes(&dwID, 4);
    pMsg->WriteBytes(&byCount, 1);

    // The shared stream is emptied and attached to the packet (sub_42C8F0).
    CMsgStream& stream = GetPCDataMsgStream();
    stream.m_pSource = NULL;
    stream.m_nWritePos = 0;
    stream.m_nReadPos = 0;
    stream.m_dw08 = 0;
    stream.m_nCapacity = 0;
    stream.m_pBuffer = NULL;
    new (&stream) CMsgStream(pMsg);

    BYTE byIndex = 0;
    for (ItemList::const_iterator it = listItem.begin(); it != listItem.end(); ++it, ++byIndex)
    {
        const trade_item* pEntry = *it;
        CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(dwID);
        if (!pPC)
            BSAssertFail();
        CGStorage* pInventory = pPC->GetInventory();
        if (!pInventory)
            BSAssertFail();
        CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
        if (!pItem)
            BSAssertFail();
        BYTE bySlot = pInventory->FindItemSlot(pItem);
        if (bWithSlot)
            stream.Write<BYTE>(bySlot);
        stream.Write<BYTE>(byIndex);
        GObj_Cast(pItem)->WriteToStream(&stream, 1);
    }
    stream.Detach(pMsg);
}

TRADE_SIDE* TRADE_INFO::FindSide(DWORD dwID)
{
    for (int i = 0; i < 2; ++i)
    {
        if (aSide[i].dwID == dwID)
            return &aSide[i];
    }
    return NULL;
}

DWORD TRADE_INFO::GetItemCount(DWORD dwID) const
{
    for (int i = 0; i < 2; ++i)
    {
        if (aSide[i].dwID == dwID)
            return (DWORD)aSide[i].listItem.size();
    }
    return 0;
}

BOOL TRADE_INFO::RemoveItem(DWORD dwID, BYTE byIndex, __int64* pnDBID)
{
    if (byIndex == 0xFF || byIndex >= 12)
        BSAssertFail();
    TRADE_SIDE& side = aSide[dwID == aSide[1].dwID];
    if (byIndex >= side.listItem.size())
        return FALSE;
    unsigned int nIndex = 0;
    for (TRADE_SIDE::ItemList::iterator it = side.listItem.begin(); it != side.listItem.end();
         ++it, ++nIndex)
    {
        if (nIndex == byIndex)
        {
            trade_item* pItem = *it;
            *pnDBID = pItem->m_nDBID;
            side.listItem.erase(it);
            delete pItem;
            return TRUE;
        }
    }
    return FALSE;
}

void TRADE_INFO::SetGold(DWORD dwID, __int64 nGold)
{
    if (nGold >= 0)
        aSide[dwID == aSide[1].dwID].nGold = nGold;
}

BOOL TRADE_INFO::HasItem(DWORD dwID, __int64 nDBID) const
{
    const TRADE_SIDE& side = aSide[dwID == aSide[1].dwID];
    for (TRADE_SIDE::ItemList::const_iterator it = side.listItem.begin();
         it != side.listItem.end(); ++it)
    {
        if ((*it)->m_nDBID == nDBID)
            return TRUE;
    }
    return FALSE;
}

BOOL TRADE_INFO::BothPresent() const
{
    return aSide[0].dwID && aSide[1].dwID && CGame::FindObjectByID(aSide[0].dwID)
        && CGame::FindObjectByID(aSide[1].dwID);
}

BOOL TRADE_INFO::VerifyLoadedItemValidity() const
{
    if (!BothPresent())
        return FALSE;
    for (int i = 0; i < 2; ++i)
    {
        const TRADE_SIDE& side = aSide[i];
        for (TRADE_SIDE::ItemList::const_iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            const trade_item* pEntry = *it;
            if (!pEntry)
                return FALSE;
            CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(side.dwID);
            if (!pPC)
                BSAssertFail();
            CGStorage* pInventory = pPC->GetInventory();
            if (!pInventory)
                BSAssertFail();
            CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
            if (!pItem)
                return FALSE;
            if (GObj_Cast(pItem)->GetID64() != pEntry->m_nDBID)
                return FALSE;

            // A pet summon item (TypeID 3/2/1/1 or 3/2/1/2, not bionic) whose pet is out.
            WORD wBuffer;
            WORD wTypeID = *GObj_Cast(pItem)->GetTID(&wBuffer);
            if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x40
                && (wTypeID & 0x780) == 0x80)
            {
                WORD wTypeID4 = (WORD)(wTypeID >> 11);
                if ((wTypeID4 == 2 || wTypeID4 == 1)
                    && ((CGObjPC*)pPC->vf375((DWORD)pItem->GetRecord()->Data)))
                {
                    LogFile_AppendTimestampedLine("InteractionAbuser.log",
                                   "%s, %s, %d, CharID:%d", "trade_p2p::VerifyLoadedItemValidity",
                                   s_szSourceFile, 142, pPC->GetCharID64());
                    return FALSE;
                }
            }
        }
    }
    return TRUE;
}

BOOL TRADE_INFO::AssignReceiverSlots()
{
    CGObjPC* apPC[2];
    apPC[0] = (CGObjPC*)CGame::FindObjectByID(aSide[0].dwID);
    apPC[1] = (CGObjPC*)CGame::FindObjectByID(aSide[1].dwID);
    for (int i = 0; i < 2; ++i)
    {
        CGStorage* pInventory = (apPC[i == 0])->GetInventory();
        TRADE_SIDE& side = aSide[i != 0];
        if (side.listItem.size()
            > (unsigned int)pInventory->CountEmptySlot(13, -1))
            return FALSE;
        int nFirstSlot = 13;
        for (TRADE_SIDE::ItemList::iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            trade_item* pEntry = *it;
            BYTE bySlot = pInventory->FindFirstEmptySlot(nFirstSlot);
            if (bySlot == 0xFF)
                return FALSE;
            pEntry->m_byDestSlot = bySlot;
            nFirstSlot = bySlot + 1;
        }
    }
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CTradeMgr

CTradeMgr::CTradeMgr()
{
    m_dwLastTradeID = 0;
}

CTradeMgr::~CTradeMgr()
{
    DeleteAll();
}

void CTradeMgr::DeleteAll()
{
    for (TradeMap::iterator it = m_mapTrade.begin(); it != m_mapTrade.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapTrade.clear();
}

WORD CTradeMgr::FindTrade(CGObjPC* pPC, TRADE_INFO** ppTrade)
{
    DWORD dwTradeID = pPC->m_dwTradeID;
    if (!dwTradeID)
        return 0x181B;
    TradeMap::iterator it = m_mapTrade.find((DWORD)dwTradeID);
    if (it == m_mapTrade.end())
        return 0x181B;
    TRADE_INFO* pTrade = it->second;
    *ppTrade = pTrade;
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    if (pTrade->aSide[0].dwID == dwID || pTrade->aSide[1].dwID == dwID)
        return 1;
    return 0x1825;
}

BOOL CTradeMgr::IsParticipant(DWORD dwTradeID, DWORD dwObjectID)
{
    TradeMap::iterator it = m_mapTrade.find((DWORD)dwTradeID);
    if (it == m_mapTrade.end())
        return FALSE;
    TRADE_INFO* pTrade = it->second;
    return pTrade->aSide[0].dwID == dwObjectID || pTrade->aSide[1].dwID == dwObjectID;
}

WORD CTradeMgr::OpenTradeSession(CGObjPC* pRequester, DWORD dwTargetID, DWORD* pdwTradeID)
{
    if (pRequester->CanStartTrade() != 1)
        BSAssertFail();
    if (!pRequester->CanStartTrade())
    {
        LogAbuser("CTradeMgr::OpenTradeSession", 236, pRequester);
        return 0x1811;
    }
    CGObjChar* pTargetChar = CGame::FindObjectByID(dwTargetID);
    if (!pTargetChar || !GObj_Cast(pTargetChar)->IsPC())
        return 3;
    CGObjPC* pTarget = (CGObjPC*)pTargetChar;
    if (!pTarget->CanStartTrade())
        return 0x181E;

    if (++m_dwLastTradeID == 0)
        m_dwLastTradeID = 1;
    *pdwTradeID = m_dwLastTradeID;
    if (m_mapTrade.find(*pdwTradeID) != m_mapTrade.end())
        return 0x1811;
    if (!trs_wait_response::Post(1, 0, pTargetChar, ((CGObjChar*)pRequester)->GetObjectID(),
                              *pdwTradeID, 0, 0, 0))
        return 2;

    TRADE_INFO* pTrade = new TRADE_INFO;
    pTrade->dwContextID = *pdwTradeID;
    pTrade->dwStep = 1;
    pTrade->nContext = TRADE_CONTEXT_EXCHANGE;
    std::string strName;
    for (int i = 0; i < 2; ++i)
    {
        CGObjPC* pPC = i ? pTarget : pRequester;
        DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
        strName.assign(GObj_Cast(pPC)->GetCharName());
        DWORD dwCharID = pPC->GetCharID();
        DWORD dwSideStep = i ? 0 : 1;
        TRADE_SIDE& side = pTrade->aSide[i];
        side.dwID = dwID;
        side.strName.assign(strName, 0, std::string::npos);
        side.dwCharID = dwCharID;
        side.dwStep = dwSideStep;
    }
    m_mapTrade.insert(TradeMap::value_type(*pdwTradeID, pTrade));

    ((CGObjChar*)pRequester)->m_pLifeState[6] = 1;
    pRequester->SetTradeID(*pdwTradeID);
    pTargetChar->m_pLifeState[6] = 1;
    pTarget->SetTradeID(*pdwTradeID);
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pRequester, pTargetChar, 50, 0xFF, 0xFF, 0,
                                        0, NULL, NULL, 0);
    GetSingleton_CLogBuilder()->LogItem(pTargetChar, (CGObjChar*)pRequester, 51, 0xFF, 0xFF, 0,
                                        0, NULL, NULL, 0);
    return 1;
}

void CTradeMgr::EstablishTradeSession(DWORD dwTargetID, DWORD_PTR dwTradeID)
{
    CGObjPC* apPC[2] = { NULL, NULL };
    WORD wError;
    TradeMap::iterator it = m_mapTrade.find((DWORD)dwTradeID);
    if (it == m_mapTrade.end())
    {
        wError = 0x181B;
    }
    else
    {
        TRADE_INFO* pTrade = it->second;
        if (pTrade->aSide[0].dwID != dwTargetID && pTrade->aSide[1].dwID != dwTargetID)
        {
            wError = 0x1825;
        }
        else if (pTrade->dwStep != 1)
        {
            wError = 0x181F;
        }
        else if (!pTrade->BothPresent())
        {
            wError = 0x1827;
        }
        else
        {
            wError = 0;
            for (int i = 0; i < 2; ++i)
            {
                apPC[i] = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[i].dwID);
                if (!apPC[i])
                {
                    wError = 0x1827;
                    break;
                }
            }
            if (!wError)
            {
                const Vector3* pPos1 = ((CGObjChar*)apPC[1])->GetPlacePos();
                const Vector3* pPos0 = ((CGObjChar*)apPC[0])->GetPlacePos();
                Vector3 vTo = { pPos1->x, pPos1->y, pPos1->z };
                Vector3 vFrom = { pPos0->x, pPos0->y, pPos0->z };
                WORD wRegion1;
                WORD wRegion0;
                const WORD* pRegion1 = ((CGObjChar*)apPC[1])->GetRegionID(&wRegion1);
                const WORD* pRegion0 = ((CGObjChar*)apPC[0])->GetRegionID(&wRegion0);
                Vector3 vOffset;
                RegionID::GetOffset(&vOffset, &vTo, &vFrom, pRegion0, pRegion1);
                float fLengthSq = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                    + vOffset.z * vOffset.z;
                if (!(sqrt((double)fLengthSq) < TRADE_MAX_DISTANCE))
                {
                    wError = 4;
                }
                else
                {
                    pTrade->dwStep = 2;
                    for (int i = 0; i < 2; ++i)
                    {
                        CGObjPC* pPC = apPC[i];
                        pTrade->aSide[i].dwStep = 2;
                        BYTE* pState = ((CGObjChar*)pPC)->m_pLifeState;
                        if (pState[6] != 1)
                        {
                            LogAbuser("CTradeMgr::EstablishTradeSession", 377, pPC);
                            wError = 0x1811;
                            break;
                        }
                        pPC->vf426();
                        pState[6] = 2;
                        pPC->SetTradeID((DWORD)dwTradeID);
                        CMsg* pMsg;
                        if (i == 0)
                        {
                            pMsg = pPC->AllocClientMsg(0xB081);
                            BYTE byResult = 1;
                            pMsg->WriteBytes(&byResult, 1);
                            pMsg->WriteBytes(&pTrade->aSide[1].dwID, 4);
                        }
                        else
                        {
                            pMsg = pPC->AllocClientMsg(0x3085);
                            pMsg->WriteBytes(&pTrade->aSide[0].dwID, 4);
                        }
                        pPC->SendClientMsg(pMsg);
                        GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 52, 0xFF, 0xFF,
                                                            0, 0, NULL, NULL, 0);
                    }
                    if (!wError)
                        return;
                }
            }
        }
    }
    CloseTradeSession(dwTargetID, dwTradeID, wError);
}

WORD CTradeMgr::SetSideStep(CGObjPC* pPC, DWORD dwStep, DWORD dwSideStep, TRADE_INFO** ppTrade,
                            CGObjPC** ppOther, BOOL* pbBoth)
{
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    WORD wResult = FindTrade(pPC, ppTrade);
    if (wResult != 1)
        return wResult;
    TRADE_INFO* pTrade = *ppTrade;
    if (pTrade->dwStep != dwStep)
        return 0x181F;

    DWORD dwOtherID = 0;
    for (int i = 0; i < 2; ++i)
    {
        if (pTrade->aSide[i].dwID != dwID)
        {
            dwOtherID = pTrade->aSide[i].dwID;
            break;
        }
    }
    if (!dwOtherID || dwOtherID == dwID)
        BSAssertFail();
    *ppOther = (CGObjPC*)CGame::FindObjectByID(dwOtherID);
    if (!*ppOther)
        return 0x1820;

    int nSide = 0;
    while (pTrade->aSide[nSide].dwID != dwID)
    {
        if (++nSide >= 2)
        {
            BSAssertFail();
            return 2;
        }
    }
    pTrade->aSide[nSide].dwStep = dwSideStep;
    int nCount = pTrade->aSide[0].dwStep == dwSideStep;
    if (pTrade->aSide[1].dwStep == dwSideStep)
        ++nCount;
    *pbBoth = nCount == 2;
    return 1;
}

WORD CTradeMgr::ConfirmTrade(CGObjPC* pPC)
{
    TRADE_INFO* pTrade = NULL;
    CGObjPC* pOther = NULL;
    BOOL bBoth = FALSE;
    WORD wResult = SetSideStep(pPC, 2, 3, &pTrade, &pOther, &bBoth);
    if (wResult != 1)
        return wResult;
    if (bBoth == 1)
        pTrade->dwStep = 3;
    if (!pPC)
        return 2;
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    if (!dwID)
        return 2;
    wResult = SendSideItems(pTrade, dwID, 0);
    if (wResult != 1)
        return wResult;

    CMsg* pMsg = pOther->AllocClientMsg(0x3089);
    __int64 nGold = pTrade->aSide[pTrade->aSide[1].dwID == dwID].nGold;
    BYTE byKind = 2;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&nGold, 8);
    pOther->SendClientMsg(pMsg);
    pOther->SendClientMsg(pOther->AllocClientMsg(0x3086));
    return wResult;
}

WORD CTradeMgr::Exchange(CGObjPC* pPC)
{
    TRADE_INFO* pTrade = NULL;
    CGObjPC* pOther = NULL;
    BOOL bBoth = FALSE;
    WORD wResult = SetSideStep(pPC, 3, 4, &pTrade, &pOther, &bBoth);
    if (wResult != 1)
        return wResult;
    if (!pTrade)
        return 0x181C;
    if (!bBoth)
        return 1;
    if (!pTrade->VerifyLoadedItemValidity())
        return 0x1841;
    if (((CGObjChar*)pPC)->m_pLifeState[6] != 2)
    {
        LogAbuser("CTradeMgr::Exchange", 538, pPC);
        return 0x1811;
    }
    if (((CGObjChar*)pOther)->m_pLifeState[6] != 2)
    {
        LogAbuser("CTradeMgr::Exchange", 544, pOther);
        return 0x1811;
    }
    if (!CGame::FindObjectByID(pTrade->aSide[0].dwID) || !CGame::FindObjectByID(pTrade->aSide[1].dwID))
        BSAssertFail();
    if (!pTrade->HasContent())
        return 0x1823;

    // Each player needs the empty inventory slots for the items of the other side, and his
    // gold plus what he gains must not become negative.
    CGObjPC* apPC[2] = { NULL, NULL };
    __int64 anGain[2];
    for (int i = 0; i < 2; ++i)
    {
        int nOther = i == 0;
        CGObjPC* pSidePC = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[i].dwID);
        apPC[i] = pSidePC;
        GObj_Cast(pSidePC)->BackupData(0x80, 0);
        unsigned int nEmpty = (unsigned int)((CGStorage*)pSidePC->GetInventory())->CountEmptySlot(13, -1);
        if (nEmpty < pTrade->aSide[nOther].listItem.size())
            return 0x1841;
        __int64 nGain = pTrade->aSide[nOther].nGold - pTrade->aSide[i].nGold;
        if (pSidePC->GetRecord()->RemainGold + nGain < 0)
            return 0x1841;
        anGain[i] = nGain;
    }
    pTrade->aSide[0].nGold = anGain[0];
    pTrade->aSide[1].nGold = anGain[1];
    if (!pTrade->AssignReceiverSlots())
    {
        LogPrintf(0x2000000,
                  "Exchange(): exchange bay corrupted! trade session will be terminated!");
        return 0x1841;
    }

    pTrade->dwStep = 5;
    if (!DealIt(pTrade))
    {
        LogAbuser("CTradeMgr::Exchange", 615, pPC);
        LogAbuser("CTradeMgr::Exchange", 616, pOther);
        return 0x1811;
    }

    AQ_ItemXChanger* pJob = AQ_ItemXChanger::Alloc();
    if (pJob->Init(NULL, pTrade))
    {
        CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
        if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
            return 1;
        LogPrintf(0x2000000,
                  "Exchange(): failed to post AQ_ItemXChanger. both of participants will be "
                  "logout! [CharDBIDs: %d, %d]",
                  pTrade->aSide[0].dwCharID, pTrade->aSide[1].dwCharID);
    }
    else
    {
        pJob->ReturnToPool();
        // A failed initialisation is not logged as a failed post too (the binary logs both).
        LogPrintf(0x2000000,
                  "Exchange(): Failed To Initialize AQ_ItemXChanger. This trading session will "
                  "be terminated abnormaly! [CharDBIDs: %d, %d]",
                  pTrade->aSide[0].dwCharID, pTrade->aSide[1].dwCharID);
    }
    // The first disconnect closes the trade (0x182B) and deletes it: the ID is kept first.
    DWORD dwContextID = pTrade->dwContextID;
    for (int i = 0; i < 2; ++i)
        (apPC[i])->Disconnect(4);
    CloseTradeSession(0, dwContextID, 0x1811);
    return 0x1811;
}

BOOL CTradeMgr::DealIt(TRADE_INFO* pTrade)
{
    CGObjPC* apPC[2];
    apPC[0] = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[0].dwID);
    apPC[1] = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[1].dwID);
    if (!apPC[0] || !apPC[1])
        BSAssertFail();

    for (int i = 0; i < 2; ++i)
    {
        CGObjPC* pGiver = apPC[i != 0];
        CGObjPC* pReceiver = apPC[i == 0];
        if (!pGiver)
            BSAssertFail();
        if (!pReceiver)
            BSAssertFail();
        TRADE_SIDE& side = pTrade->aSide[i != 0];
        CGStorage* pReceiverInventory = pReceiver->GetInventory();

        // The gold of the side is what its player gains (set by Exchange).
        if (side.nGold != 0)
        {
            if (GObj_Cast((CGObjChar*)apPC[i])->IsPC() != 1)
                BSAssertFail();
            if (GObj_Cast((CGObjChar*)apPC[i])->IsPC() == 1)
            {
                (apPC[i])->ChangeGold(side.nGold, 0x22, 1, 0);
                (apPC[i])->ClearRecordDirty(3);
            }
        }

        // Slot 7 of the receiver inventory's owner (+0x14); the result is not used.
        GObj_Cast(pReceiverInventory->m_pOwner)->IsPC();

        for (TRADE_SIDE::ItemList::iterator it = side.listItem.begin();
             it != side.listItem.end(); ++it)
        {
            trade_item* pEntry = *it;
            CGStorage* pGiverInventory = pGiver->GetInventory();
            CGItem* pItem = pGiverInventory->FindItemByDBID(pEntry->m_nDBID);
            if (!pItem)
            {
                // BUG(GS-371): the gold and the items moved before stay moved.
                return FALSE;
            }

            // A pet summon item (TypeID 3/2/1/1 or 3/2/1/2, not bionic) whose pet is out.
            WORD wBuffer;
            WORD wTypeID = *GObj_Cast(pItem)->GetTID(&wBuffer);
            if (!(wTypeID & 2) && (wTypeID & 0x1C) == 0x0C && (wTypeID & 0x60) == 0x40
                && (wTypeID & 0x780) == 0x80)
            {
                WORD wTypeID4 = (WORD)(wTypeID >> 11);
                if ((wTypeID4 == 2 || wTypeID4 == 1)
                    && ((CGObjPC*)pGiver->vf375((DWORD)pItem->GetRecord()->Data)))
                {
                    __int64 nReceiverCharID = pReceiver->GetCharID64();
                    __int64 nGiverCharID = pGiver->GetCharID64();
                    // The low DWORDs of the IDs for the two %d (the binary passes both 64-bit
                    // IDs: the acceptor shows the giver's high DWORD).
                    LogFile_AppendTimestampedLine("InteractionAbuser.log",
                                   "%s, %s, %d, Donor CharID:%d, Acceptor CharID:%d",
                                   "CTradeMgr::DealIt", s_szSourceFile, 844, (DWORD)nGiverCharID,
                                   (DWORD)nReceiverCharID);
                    // BUG(GS-371): the gold and the items moved before stay moved.
                    return FALSE;
                }
            }

            BYTE bySlot = pGiverInventory->FindItemSlot(pItem);
            pEntry->m_bySlot = bySlot;
            CGItem* pMoved = pGiverInventory->PopItem(bySlot);
            if (!pMoved)
                BSAssertFail();
            pReceiverInventory->PutItem(pEntry->m_byDestSlot, pMoved);
        }
    }
    return TRUE;
}

WORD CTradeMgr::OnExchanged(DWORD dwTradeID)
{
    if (!dwTradeID)
        BSAssertFail();
    TradeMap::iterator it = m_mapTrade.find((DWORD)dwTradeID);
    if (it != m_mapTrade.end())
        it->second->dwStep = 6;

    it = m_mapTrade.find((DWORD)dwTradeID);
    if (it != m_mapTrade.end())
    {
        TRADE_INFO* pTrade = it->second;
        CGObjChar* apChar[2];
        for (int i = 0; i < 2; ++i)
            apChar[i] = CGame::FindObjectByID(pTrade->aSide[i].dwID);
        for (int nSide = 0; nSide < 2; ++nSide)
        {
            TRADE_SIDE& side = pTrade->aSide[nSide];
            CGObjPC* pGiver = (CGObjPC*)CGame::FindObjectByID(side.dwID);
            for (TRADE_SIDE::ItemList::iterator itItem = side.listItem.begin();
                 itItem != side.listItem.end(); ++itItem)
            {
                const trade_item* pEntry = *itItem;
                CGStorage* pInventory = pGiver->GetInventory();
                if (!pInventory)
                    BSAssertFail();
                CGItem* pItem = pInventory->FindItemByDBID(pEntry->m_nDBID);
                if (pItem && GObj_Cast(pItem)->IsQuest_n_EventItem())
                {
                    for (int i = 0; i < 2; ++i)
                        GObj_Cast(apChar[i])->RaiseEvent2(0x21, 0, pItem);
                }
            }
        }
    }
    return CloseTradeSession(0, dwTradeID, 1);
}

WORD CTradeMgr::CloseTradeSession(DWORD dwObjectID, DWORD_PTR dwTradeID, WORD wError)
{
    TradeMap::iterator it = m_mapTrade.find((DWORD)dwTradeID);
    if (it == m_mapTrade.end())
        return 0x181B;
    WORD wResult = 1;
    TRADE_INFO* pTrade = it->second;
    if (pTrade->dwStep == 5 || wError == 0x1811)
    {
        if (wError == 0x1811)
        {
            LogPrintf(0x2000000,
                      "Trading Session Closed Abnormally [reason: SERVER_INTERNAL_ERROR]");
        }
        else
        {
            LogPrintf(0x2000000,
                      "Trading Session Closed Abnormally [reason: %d][state: "
                      "TRADEP2P_STATE_WAIT_FOR_ASYNC_DBQUERY]",
                      (int)wError);
        }
        if (wError == 1)
            BSAssertFail();
        wResult = 0x182A;
        LogPrintf(0x1000000,
                  "CloseTradeSession() \xc8\xa3\xc3\xe2\x89\xe7\xb4\xc2\xb5\xa5 \xc0\xcc\xb9\xcc \xb5"
                  "\xc7\xb5\xc9\xb8\xb1 \xbc\xf6 \xbe\xf8\xb4\xc2 \xbb\xf3\xc5\xc2\xb6\xf3\xbc\xad \xb5"
                  "\xd1\xb4\xd9 \xb2\xf7\xb4\xc2\xb4\xd9");
        // The trade ID is cleared first, so the disconnect does not close the trade again.
        for (int i = 0; i < 2; ++i)
        {
            CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[i].dwID);
            if (pPC)
            {
                pPC->SetTradeID(0);
                pPC->Disconnect(4);
            }
        }
    }
    else if (dwObjectID && pTrade->aSide[0].dwID != dwObjectID
             && pTrade->aSide[1].dwID != dwObjectID)
    {
        // BUG(GS-373): the trade is deleted; its players keep their trade state and ID.
        wResult = 0x1825;
    }
    else
    {
        for (int i = 0; i < 2; ++i)
        {
            CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[i].dwID);
            if (!pPC)
                continue;
            ((CGObjChar*)pPC)->m_pLifeState[6] = 0;
            pPC->SetTradeID(0);
            CMsg* pMsg;
            if (wError == 1)
            {
                pMsg = pPC->AllocClientMsg(0x3087);
            }
            else
            {
                pMsg = pPC->AllocClientMsg(0x3088);
                pMsg->WriteBytes(&wError, 2);
            }
            pPC->SendClientMsg(pMsg);
            LogTradeClosed(pPC, wError, i == 0);
        }
    }
    delete pTrade;
    m_mapTrade.erase(it);
    return wResult;
}

void CTradeMgr::LogTradeClosed(CGObjPC* pPC, WORD wError, BOOL bFirstSide)
{
    DWORD dwReason;
    __int64 nError = 0;
    switch (wError)
    {
    case 1:
        dwReason = 1;
        break;
    case 0x1811:
        dwReason = 2;
        break;
    case 0x1828:
        dwReason = bFirstSide ? 7 : 8;
        break;
    case 0x182B:
        dwReason = bFirstSide ? 3 : 4;
        break;
    case 0x182C:
        dwReason = 5;
        break;
    case 0x1840:
        dwReason = 6;
        break;
    default:
        dwReason = 9;
        nError = wError;
        break;
    }
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 53, 0xFF, 0xFF, dwReason, nError,
                                        NULL, NULL, 0);
}

WORD CTradeMgr::AddTradeItem(CGObjPC* pPC, BYTE bySlot, BYTE* pbyIndex)
{
    if (bySlot == 0xFF)
        BSAssertFail();
    *pbyIndex = 0xFF;
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    TRADE_INFO* pTrade = NULL;
    WORD wResult = FindTrade(pPC, &pTrade);
    if (wResult != 1)
        return wResult;
    if (!pTrade)
        BSAssertFail();
    if (pTrade->dwStep != 2)
        return 0x181F;
    // FindTrade made sure the player is a side (the original reads +0x24 of NULL otherwise).
    if (pTrade->FindSide(((CGObjChar*)pPC)->GetObjectID())->dwStep != 2)
        return 0x181F;

    CGItem* pItem = ((CGStorage*)pPC->GetInventory())->GetItem(bySlot);
    if (pTrade->HasItem(dwID, GObj_Cast(pItem)->GetID64()))
        return 0x182D;
    if (bySlot < 13)
        return 0x1806;
    int nCount = (int)pTrade->GetItemCount(dwID);
    if (nCount >= 12)
        return 0x1821;
    DWORD dwOtherID = pTrade->aSide[0].dwID == dwID ? pTrade->aSide[1].dwID
                                                     : pTrade->aSide[0].dwID;
    if (!dwOtherID)
        BSAssertFail();
    CGObjPC* pOther = (CGObjPC*)CGame::FindObjectByID(dwOtherID);
    if (!pOther)
        return 0x1820;
    if (((CGStorage*)pOther->GetInventory())->CountEmptySlot(13, -1) < nCount + 1)
        return 0x1836;
    if (GObj_Cast(pItem)->IsSpecialty())
        return 0x1850;

    // The original sets the vftable, the slot and the DBID only; +04, +09 and +0C stay unset.
    trade_item* pEntry = new trade_item;
    if (pEntry)
    {
        pEntry->m_bySlot = bySlot;
        pEntry->m_nDBID = GObj_Cast(pItem)->GetID64();
    }
    pTrade->AddItem(dwID, pEntry, pbyIndex);
    if (*pbyIndex == 0xFF || *pbyIndex >= 12)
        BSAssertFail();
    wResult = SendSideItems(pTrade, dwID, 1);
    if (wResult != 1)
        return wResult;
    DWORD dwData = (DWORD)pItem->GetRecord()->Data;
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 54, bySlot, *pbyIndex, dwData, 0,
                                        NULL, NULL, 0);
    pItem->SetItemLock(1);
    return 1;
}

WORD CTradeMgr::RemoveTradeItem(CGObjPC* pPC, BYTE byIndex)
{
    if (byIndex == 0xFF)
        BSAssertFail();
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    TRADE_INFO* pTrade = NULL;
    WORD wResult = FindTrade(pPC, &pTrade);
    if (wResult != 1)
        return wResult;
    if (!pTrade)
        BSAssertFail();
    if (pTrade->dwStep != 2)
        return 0x181F;
    // FindTrade made sure the player is a side (the original reads +0x24 of NULL otherwise).
    if (pTrade->FindSide(((CGObjChar*)pPC)->GetObjectID())->dwStep != 2)
        return 0x181F;

    DWORD dwCount = pTrade->GetItemCount(dwID);
    if (!dwCount)
        return 0x1824;
    if ((int)byIndex >= (int)dwCount || byIndex >= 12)
        return 0x1806;
    DWORD dwOtherID = pTrade->aSide[0].dwID == dwID ? pTrade->aSide[1].dwID
                                                     : pTrade->aSide[0].dwID;
    if (!dwOtherID)
        BSAssertFail();
    if (!CGame::FindObjectByID(dwOtherID))
        return 0x1820;
    __int64 nDBID = 0;
    if (!pTrade->RemoveItem(dwID, byIndex, &nDBID))
        return 0x1809;

    CGStorage* pInventory = pPC->GetInventory();
    CGItem* pItem = pInventory->FindItemByDBID(nDBID);
    if (!pItem)
    {
        // The 64-bit GID is passed to one %d.
        LogPrintf(0x2000001, "Invalid Item GID is detected. OwnerGID[%d] | ItemGID[%d]", dwID,
                  nDBID);
        BSAssertFail();
    }
    DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
    BYTE bySlot = pInventory->FindItemSlot(pItem);
    wResult = SendSideItems(pTrade, dwID, 1);
    if (wResult != 1)
        return wResult;
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 55, bySlot, byIndex, 0,
                                        (__int64)dwRefID, NULL, NULL, 0);
    return 1;
}

WORD CTradeMgr::SetTradeGold(CGObjPC* pPC, __int64 nGold)
{
    if (nGold <= 0)
        return 0x1829;
    if (nGold > 1000000000)
        return 2;
    DWORD dwID = ((CGObjChar*)pPC)->GetObjectID();
    TRADE_INFO* pTrade = NULL;
    WORD wResult = FindTrade(pPC, &pTrade);
    if (wResult != 1)
        return wResult;
    if (!pTrade)
        BSAssertFail();
    if (pTrade->dwStep != 2
        || pTrade->FindSide(((CGObjChar*)pPC)->GetObjectID())->dwStep != 2)
        return 0x181F;
    DWORD dwOtherID = pTrade->aSide[0].dwID == dwID ? pTrade->aSide[1].dwID
                                                     : pTrade->aSide[0].dwID;
    if (!dwOtherID)
        BSAssertFail();
    if (!CGame::FindObjectByID(dwOtherID))
        return 0x1820;
    if (nGold > pPC->GetRecord()->RemainGold)
        return 0x180F;
    pTrade->SetGold(dwID, nGold);
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 56, 0xFE, 0xFE, 0, nGold, NULL,
                                        NULL, 0);
    return 1;
}

WORD CTradeMgr::SendSideItems(TRADE_INFO* pTrade, DWORD dwID, int nMode)
{
    int nSide = 0;
    while (pTrade->aSide[nSide].dwID != dwID)
    {
        if (++nSide >= 2)
        {
            BSAssertFail();
            return 2;
        }
    }
    const TRADE_SIDE& side = pTrade->aSide[nSide];
    for (int i = 0; i < 2; ++i)
    {
        CGObjPC* pPC = (CGObjPC*)CGame::FindObjectByID(pTrade->aSide[i].dwID);
        if (!pPC)
            return 0x1820;
        if (nMode != 1 || pTrade->aSide[i].dwID == dwID)
        {
            CMsg* pMsg = pPC->AllocClientMsg(0x308C);
            side.WriteItems(pMsg, ((CGObjChar*)pPC)->GetObjectID() == dwID);
            pPC->SendClientMsg(pMsg);
        }
    }
    return 1;
}
