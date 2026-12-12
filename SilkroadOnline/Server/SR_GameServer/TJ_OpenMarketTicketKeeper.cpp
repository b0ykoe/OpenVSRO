#include "SR_GameServer/TJ_OpenMarketTicketKeeper.h"
#include "SR_GameServer/TimedJobManagerForPC.h"


#include <time.h>

#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/Transaction.h"          // CLogBuilder
#include "SR_GameServer/OpenMarketMgr.h"        // COpenMarketMgr::UpdateOpenMarketGoods

// CTJ_OpenMarketTicketKeeper (chunk 67)

CChunkAllocatorST<CTJ_OpenMarketTicketKeeper> g_TJOpenMarketTicketKeeperPool(
    NULL, 0, 500, "CTJ_OpenMarketTicketKeeper");

// 0x6554C0 (the ICF thunk of CreateJob's category 11): a job from the pool.
CTimedJob* TJ_OpenMarketTicketKeeper_PoolAlloc()
{
    return g_TJOpenMarketTicketKeeperPool.Alloc();
}

namespace
{

const WORD MSG_OPEN_MARKET_TICKET_START = 0x3530;

const WORD MSG_OPEN_MARKET_TICKET_END   = 0x3532;

const BYTE ITEM_LOG_OPEN_MARKET_TICKET  = 0xA9;

}  // namespace

// CTJ_OpenMarketTicketKeeper::ctor
CTJ_OpenMarketTicketKeeper::CTJ_OpenMarketTicketKeeper()
{
}

// CTJ_OpenMarketTicketKeeper::vf03
int CTJ_OpenMarketTicketKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                           ITimedJobCommonData* pRecord, int nArg4)
{
    if (pMgr && pOwner && pRecord)
        return CTimedJob::Initialize(pMgr, pOwner, pRecord, 0) != 0;
    LogPrintf(0x2000001, "CTJ_OpenMarketTicketKeeper::Create() Parameter has NULL Pointer");
    BSAssertFail();
    return 0;
}

// CTJ_OpenMarketTicketKeeper::vf08
int CTJ_OpenMarketTicketKeeper::Update(float fElapsed)
{
    DWORD dwNow = (DWORD)time(NULL);
    if (dwNow < (DWORD)GetRecord()->GetTimeToKeep())
    {
        m_f0C = m_f0C + fElapsed;
        return 1;
    }
    return End() != 1;
}

// CTJ_OpenMarketTicketKeeper::vf10
void CTJ_OpenMarketTicketKeeper::ReturnToPool()
{
    Clear();
    g_TJOpenMarketTicketKeeperPool.Free(this);
}

// CTJ_OpenMarketTicketKeeper::vf12: FALSE without a message.
INT_PTR CTJ_OpenMarketTicketKeeper::Start()
{
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_OPEN_MARKET_TICKET_START);
    if (!pMsg)
        return FALSE;
    int nRemain = CTimedJob::GetRemainSeconds(GetRecord()->GetTimeToKeep(), (int)time(NULL));
    int nJobID = GetRecord()->GetJobID();
    pMsg->WriteBytes(&nJobID, 4);
    pMsg->WriteBytes(&nRemain, 4);
    m_pPeer->SendMsg(pMsg);
    return TRUE;
}

// sub_655670
int CTJ_OpenMarketTicketKeeper::End()
{
    if (!m_pOwner)
    {
        BSAssertFail();
        return 0;
    }
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    CGObj* pOwner = (CGObj*)m_pOwner;
    DWORD dwServiceRefID = (DWORD)GetRecord()->GetJobID();
    COpenMarketMgr::UpdateOpenMarketGoods(dwServiceRefID, pOwner->GetJID());
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_OPEN_MARKET_TICKET_END);
    if (pMsg)
    {
        int nJobID = GetRecord()->GetJobID();
        pMsg->WriteBytes(&nJobID, 4);
        m_pPeer->SendMsg(pMsg);
    }
    else
    {
        BSAssertFail();
    }
    GetSingleton_CLogBuilder()->LogItem((CGObjChar*)m_pOwner, NULL, ITEM_LOG_OPEN_MARKET_TICKET,
                                        0xFF, 0xFF, 0, 0, NULL, m_pRecord, 0);
    return 1;
}
