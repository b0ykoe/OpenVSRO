#include "SR_GameServer/TJ_SpecialTradeKeeper.h"


#include "SR_GameServer/GObjPC.h"

#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan

// CTJ_SpecialTradeKeeper (chunk 67). The pool follows the other TJ pools (500 per block; its
// dynamic initializer is not ported).

CChunkAllocatorST<CTJ_SpecialTradeKeeper> g_TJSpecialTradeKeeperPool(NULL, 0, 500,
                                                                    "CTJ_SpecialTradeKeeper");

// 0x651870 (the ICF thunk of CreateJob's category 7): a job from the pool.
CTimedJob* TJ_SpecialTradeKeeper_PoolAlloc()
{
    return g_TJSpecialTradeKeeperPool.Alloc();
}

namespace
{

const WORD MSG_SPECIAL_TRADE_TIME       = 0x320C;

const BYTE SPECIAL_TRADE_TIME_KIND      = 7;

}  // namespace

// CTJ_SpecialTradeKeeper::ctor
CTJ_SpecialTradeKeeper::CTJ_SpecialTradeKeeper()
{
}

// CTJ_SpecialTradeKeeper::vf03. CTimeSpan(days, 0, minutes, seconds) (sub_975400).
int CTJ_SpecialTradeKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                       ITimedJobCommonData* pRecord, int nArg4)
{
    if (!CTimedJob::Initialize(pMgr, pOwner, pRecord, 0))
        return 0;
    if ((BYTE)nArg4 != 1)
        return 1;
    CTimeSpan spanAdd;
    switch (GetRecord()->GetJobID())
    {
    case 0:
        spanAdd = CTimeSpan(36500, 0, 1, 0);
        break;
    case 1:
        spanAdd = CTimeSpan(0, 0, 10, 0);
        break;
    default:
        BSAssertFail();
        return 0;
    }
    CTimeSpan spanEnd((LONG)time(NULL));
    spanEnd += spanAdd;
    pRecord->SetTimeToKeep(spanEnd.GetTotalSeconds());
    return 1;
}

// CTJ_SpecialTradeKeeper::vf08
int CTJ_SpecialTradeKeeper::Update(float fElapsed)
{
    float fSum = fElapsed + m_f0C;
    m_f0C = fSum;
    if ((double)fSum >= 10.0)
    {
        switch (GetRecord()->GetJobID())
        {
        case 0:
            break;
        case 1:
        {
            CDateTime dtNow = CDateTime::GetCurrent();
            CDateTime dtEnd(GetRecord()->GetTimeToKeep());
            if ((dtEnd - dtNow).GetTotalSeconds() <= 0)
                return 0;
            break;
        }
        default:
            BSAssertFail();
            return 0;
        }
        m_f0C = m_f0C - 10.0f;
    }
    return 1;
}

// CTJ_SpecialTradeKeeper::vf10
void CTJ_SpecialTradeKeeper::ReturnToPool()
{
    Clear();
    g_TJSpecialTradeKeeperPool.Free(this);
}

// CTJ_SpecialTradeKeeper::vf12
INT_PTR CTJ_SpecialTradeKeeper::Start()
{
    switch (GetRecord()->GetJobID())
    {
    case 0:
        return TRUE;
    case 1:
        break;
    default:
        BSAssertFail();
        return FALSE;
    }
    CDateTime dtNow = CDateTime::GetCurrent();
    CDateTime dtEnd(GetRecord()->GetTimeToKeep());
    int nSeconds = (dtEnd - dtNow).GetTotalSeconds();
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_SPECIAL_TRADE_TIME);
    if (!pMsg)
        return TRUE;
    BYTE byKind = SPECIAL_TRADE_TIME_KIND;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&nSeconds, 4);
    m_pPeer->SendMsg(pMsg);
    return TRUE;
}
