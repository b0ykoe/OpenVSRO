#include "SR_GameServer/TJ_EnterWorldGroupKeeper.h"
#include "SR_GameServer/TimedJobManagerForPC.h"



#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"

// The pool of the enter world group keepers (LINKGAP pass; its dynamic initializer 0x658440 sits
// in the range of TJ_CharParamKeeper.cpp): no init function, 500 per block, the name from its
// SetName instance 0x659AD0.
CChunkAllocatorST<CTJ_EnterWorldGroupKeeper> g_TJEnterWorldGroupKeeperPool(NULL, 0, 500,
    "CTJ_EnterWorldGroupKeeper");                                   // 0xD15DB8, initializer 0x658440

// CTJ_EnterWorldGroupKeeper::ctor
CTJ_EnterWorldGroupKeeper::CTJ_EnterWorldGroupKeeper()
{
}

// sub_6508A0
CTJ_EnterWorldGroupKeeper::~CTJ_EnterWorldGroupKeeper()
{
}

// CTJ_EnterWorldGroupKeeper::vf03: now (time(0)) plus the span of TimeToKeep seconds
// (CTimeSpan::operator+=), as PenaltyKeeper does.
int CTJ_EnterWorldGroupKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                          ITimedJobCommonData* pRecord, int bNew)
{
    int nResult = CTimedJob::Initialize(pMgr, pOwner, pRecord, 0);
    if (!nResult)
        return nResult;
    if ((BYTE)bNew == 1)
    {
        CTimeSpan spanEnd((LONG)time(NULL));
        CTimeSpan spanAdd(0, 0, 0, pRecord->GetTimeToKeep());
        spanEnd += spanAdd;
        pRecord->SetTimeToKeep(spanEnd.GetTotalSeconds());
    }
    return 1;
}

// CTJ_EnterWorldGroupKeeper::vf08
int CTJ_EnterWorldGroupKeeper::Update(float fElapsed)
{
    float fTick = fElapsed + m_f0C;
    m_f0C = fTick;
    if (fTick >= 10.0)
    {
        CDateTime now = CDateTime::GetCurrent();
        CDateTime end((__time32_t)GetRecord()->GetTimeToKeep());
        if ((end - now).GetTotalSeconds() <= 0)
            return 0;
        m_f0C = (float)(m_f0C - 10.0);
    }
    return 1;
}

// CTJ_EnterWorldGroupKeeper::vf10
void CTJ_EnterWorldGroupKeeper::ReturnToPool()
{
    Clear();
    g_TJEnterWorldGroupKeeperPool.Free(this);
}

// CTJ_EnterWorldGroupKeeper::vf12: the seconds are taken before the message, the job ID after.
INT_PTR CTJ_EnterWorldGroupKeeper::Start()
{
    CDateTime now = CDateTime::GetCurrent();
    CDateTime end((__time32_t)GetRecord()->GetTimeToKeep());
    int nLeft = (end - now).GetTotalSeconds();
    CMsg* pMsg = m_pPeer->AllocMsg(0x320C);
    if (pMsg)
    {
        int nJobID = GetRecord()->GetJobID();
        BYTE byType = 12;
        pMsg->WriteBytes(&byType, 1);
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nLeft, 4);
        m_pPeer->SendMsg(pMsg);
    }
    return TRUE;
}
