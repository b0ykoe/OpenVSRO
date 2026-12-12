#include "SR_GameServer/TJ_NoneSkillExpDateJob.h"


#include "SR_GameServer/GObjPC.h"

#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet

// CTJ_NoneSkillExpDateJob (chunk 76). The pool follows the other TJ pools (500 per block; its
// dynamic initializer is not ported).

CChunkAllocatorST<CTJ_NoneSkillExpDateJob> g_TJNoneSkillExpDateJobPool(NULL, 0, 500,
                                                                      "CTJ_NoneSkillExpDateJob");

// 0x651540 (the ICF thunk of CreateJob's category 4): a job from the pool.
CTimedJob* TJ_NoneSkillExpDateJob_PoolAlloc()
{
    return g_TJNoneSkillExpDateJobPool.Alloc();
}

namespace
{

const WORD MSG_NONE_SKILL_EXP_START     = 0x3209;

const WORD MSG_NONE_SKILL_EXP_REMAIN    = 0x320A;

const WORD MSG_NONE_SKILL_EXP_END       = 0x320B;

}  // namespace

// CTJ_NoneSkillExpDateJob::ctor
CTJ_NoneSkillExpDateJob::CTJ_NoneSkillExpDateJob()
{
    m_bActive = 1;
    m_dwInterval = 3600;
}

// sub_6517F0
int CTJ_NoneSkillExpDateJob::GetRemainSeconds()
{
    CDateTime dtNow((__time32_t)time(NULL));
    CDateTime dtEnd(GetRecord()->GetTimeToKeep());
    if (!(dtNow < dtEnd))
        return 0;
    return CTimeSpan(dtEnd - dtNow).GetTotalSeconds();
}

// CTJ_NoneSkillExpDateJob::vf08
int CTJ_NoneSkillExpDateJob::Update(float fElapsed)
{
    unsigned int nNow = (unsigned int)time(NULL);
    if (nNow > (unsigned int)GetRecord()->GetTimeToKeep())
    {
        m_bActive = 0;
        CMsg* pMsg = m_pPeer->AllocMsg(MSG_NONE_SKILL_EXP_END);
        if (pMsg)
        {
            int nData1 = GetRecord()->GetData1();
            int nJobID = GetRecord()->GetJobID();
            pMsg->WriteBytes(&nJobID, 4);
            pMsg->WriteBytes(&nData1, 4);
            m_pPeer->SendMsg(pMsg);
        }
        return m_bActive;
    }
    float fSum = m_fTick + fElapsed;
    m_fTick = fSum;
    float fInterval = (float)(double)m_dwInterval;
    if (fInterval < fSum)
    {
        m_fTick = fSum - fInterval;
        CMsg* pMsg = m_pPeer->AllocMsg(MSG_NONE_SKILL_EXP_REMAIN);
        if (pMsg)
        {
            int nData1 = GetRecord()->GetData1();
            int nRemain = GetRemainSeconds();
            int nJobID = GetRecord()->GetJobID();
            pMsg->WriteBytes(&nJobID, 4);
            pMsg->WriteBytes(&nRemain, 4);
            pMsg->WriteBytes(&nData1, 4);
            m_pPeer->SendMsg(pMsg);
        }
    }
    return m_bActive;
}

// CTJ_NoneSkillExpDateJob::vf09
void CTJ_NoneSkillExpDateJob::Clear()
{
    CTimedJob::Clear();
    m_fTick = 0.0f;
}

// CTJ_NoneSkillExpDateJob::vf10
void CTJ_NoneSkillExpDateJob::ReturnToPool()
{
    Clear();
    g_TJNoneSkillExpDateJobPool.Free(this);
}

// CTJ_NoneSkillExpDateJob::vf12
INT_PTR CTJ_NoneSkillExpDateJob::Start()
{
    m_fTick = 0.0f;
    unsigned int nNow = (unsigned int)time(NULL);
    if (nNow >= (unsigned int)GetRecord()->GetTimeToKeep())
    {
        m_bActive = 0;
        return TRUE;
    }
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_NONE_SKILL_EXP_START);
    if (pMsg)
    {
        int nData1 = GetRecord()->GetData1();
        int nRemain = GetRemainSeconds();
        int nJobID = GetRecord()->GetJobID();
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nRemain, 4);
        pMsg->WriteBytes(&nData1, 4);
    }
    if (GetRecord()->GetJobID())
    {
        BSAssertFail();
        if (pMsg)
            g_pBSNet->ReleaseMsg(pMsg);
        return FALSE;
    }
    m_dwInterval = 3600;
    m_bActive = 1;
    if (pMsg)
        m_pPeer->SendMsg(pMsg);
    return TRUE;
}
