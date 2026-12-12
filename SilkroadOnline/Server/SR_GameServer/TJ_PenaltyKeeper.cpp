#include "SR_GameServer/TJ_PenaltyKeeper.h"


#include "SR_GameServer/GObjPC.h"

#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_ShardManager/PackedDateTime.h"   // PackedDateTime_GetLocal (game server copy)

// ---------------------------------------------------------------------------------------------
// CTJ_PenaltyKeeper (chunk 53)

namespace
{

const int PENALTY_PK_PERIOD = 172800;     // seconds of one TotalPK point (two days)

// The packed local time (PackedDateTime.h) as a point in time.
CDateTime PenaltyKeeper_PackedToDateTime(DWORD dwPacked)
{
    return CDateTime((dwPacked & 0x3F) + 2000, (dwPacked >> 6) & 0xF, (dwPacked >> 10) & 0x1F,
                     (dwPacked >> 15) & 0x1F, (dwPacked >> 20) & 0x3F, dwPacked >> 26);
}

// The PC record of the owner (+0x34).
inline CInstancePC* PenaltyKeeper_PCRecord(void* pOwner)
{
    return (CInstancePC*)((CGObj*)pOwner)->m_pRecord;
}

}  // namespace

// 0x6503C0
CTJ_PenaltyKeeper::CTJ_PenaltyKeeper()
{
    m_bActive = 1;
}

// sub_650420
CTJ_PenaltyKeeper::~CTJ_PenaltyKeeper()
{
}

// CTJ_PenaltyKeeper::vf01
INT_PTR CTJ_PenaltyKeeper::BuildSaveQuery(std::string* pstrQuery)
{
    switch (GetRecord()->GetJobID())
    {
    case 0:
    {
        DWORD dwPacked = 0;
        PackedDateTime_GetLocal(&dwPacked);
        GetRecord()->SetData1((int)dwPacked);
        return CTimedJob::BuildSaveQuery(pstrQuery);
    }
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
        break;
    default:
        BSAssertFail();
        break;
    }
    return CTimedJob::BuildSaveQuery(pstrQuery);
}

// CTJ_PenaltyKeeper::vf03: the TimeToKeep is time(0) plus the span (CTimeSpan::operator+=).
int CTJ_PenaltyKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                  ITimedJobCommonData* pRecord, int bNew)
{
    int nResult = CTimedJob::Initialize(pMgr, pOwner, pRecord, 0);
    if (!nResult)
        return nResult;
    CTimeSpan spanAdd;
    switch (GetRecord()->GetJobID())
    {
    case 0:
        if (!pOwner->IsPC())
        {
            BSAssertFail();
            return 0;
        }
        if (PenaltyKeeper_PCRecord(pOwner)->PKPenaltyPoint <= 0)
            return 1;
        LogPrintf(0x2000001, "kek! PenaltyKeeper created but you have penalty points still... "
                  "-_-; [ID: %s]", pOwner->GetCharName());
        m_bActive = 0;
        return 1;
    case 1:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(3, 0, 0, 0);
        break;
    case 2:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(7, 0, 0, 0);
        break;
    case 3:
    case 4:
    case 5:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(0, 0, 0, pRecord->GetTimeToKeep());
        break;
    case 7:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(604800);
        break;
    case 8:
    case 9:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(86400);
        break;
    case 10:
        if ((BYTE)bNew != 1)
            return 1;
        spanAdd = CTimeSpan(259200);
        break;
    default:
        BSAssertFail();
        return 0;
    }
    CTimeSpan spanEnd((LONG)_time32(NULL));
    spanEnd += spanAdd;
    pRecord->SetTimeToKeep(spanEnd.GetTotalSeconds());
    return 1;
}

// CTJ_PenaltyKeeper::vf08: JobID 0 counts the TimeToKeep (unsigned, as a double) down; at the
// end one TotalPK point goes (slot 17) and a new period starts while points are left. The
// other JobIDs check the end time every 10 seconds of the tick (+0x0C, a float).
int CTJ_PenaltyKeeper::Update(float fElapsed)
{
    if (!m_bActive)
        return 0;
    switch (GetRecord()->GetJobID())
    {
    case 0:
    {
        double dTime = (double)(DWORD)GetRecord()->GetTimeToKeep();
        if (fElapsed >= dTime)
        {
            int nLeft = OffsetTotalPK(-1, 1);
            if (nLeft > 0)
            {
                GetRecord()->SetTimeToKeep(PENALTY_PK_PERIOD);
                return 1;
            }
            GetRecord()->SetTimeToKeep(0);
            return 0;
        }
        dTime = (double)(DWORD)GetRecord()->GetTimeToKeep();
        GetRecord()->SetTimeToKeep((int)(__int64)(dTime - fElapsed));
        return 1;
    }
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
    {
        float fTick = m_f0C + fElapsed;
        m_f0C = fTick;
        if (m_f0C < 10.0f)
            return m_bActive;
        CDateTime now = CDateTime::GetCurrent();
        CDateTime end((__time32_t)GetRecord()->GetTimeToKeep());
        if ((end - now).GetTotalSeconds() > 0)
        {
            m_f0C = (float)(m_f0C - 10.0);
            return m_bActive;
        }
        m_bActive = 0;
        return 0;
    }
    default:
        BSAssertFail();
        return 0;
    }
}

// The dynamic initializer 0x6576C0 (SetName 0x6591D0 with the class name).
CChunkAllocatorST<CTJ_PenaltyKeeper> g_TJPenaltyKeeperPool(NULL, 0, 500, "CTJ_PenaltyKeeper");

// CTJ_PenaltyKeeper::vf10
void CTJ_PenaltyKeeper::ReturnToPool()
{
    Clear();
    g_TJPenaltyKeeperPool.Free(this);
}

// CTJ_PenaltyKeeper::vf12. JobID 0: a record without Data1 gets the packed local time; the
// seconds since that time (0 or less: nothing) against the TimeToKeep plus one period per
// TotalPK point beyond the first: past it the PK points are cleared (slot 16) and the job
// stops, else the points of the elapsed periods go (slot 17, the absolute value of
// TotalPK - periods left - 1) and the rest of the current period is the TimeToKeep. JobIDs 3 ..
// 5 send 0x320C {2, JobID, the seconds to the end} through the manager (its slot 8 also gets a
// NULL message).
INT_PTR CTJ_PenaltyKeeper::Start()
{
    m_bActive = 1;
    BYTE byKind;
    switch (GetRecord()->GetJobID())
    {
    case 0:
    {
        if (!GetRecord()->GetData1())
        {
            DWORD dwPacked = 0;
            PackedDateTime_GetLocal(&dwPacked);
            GetRecord()->SetData1((int)dwPacked);
        }
        CDateTime start = PenaltyKeeper_PackedToDateTime((DWORD)GetRecord()->GetData1());
        CDateTime now((__time32_t)_time32(NULL));
        int nElapsed = (now - start).GetTotalSeconds();
        if (nElapsed <= 0)
            return TRUE;
        int nTotalPK = GetTotalPK();
        int nLimit = GetRecord()->GetTimeToKeep() + PENALTY_PK_PERIOD * nTotalPK -
                     PENALTY_PK_PERIOD;
        if (nElapsed >= nLimit)
        {
            ClearPK(1);
            GetRecord()->SetTimeToKeep(0);
            m_bActive = 0;
            return TRUE;
        }
        int nRemain = nLimit - nElapsed;
        int nPoints = abs(nTotalPK - nRemain / PENALTY_PK_PERIOD - 1);
        if (nPoints > 0)
            OffsetTotalPK(-nPoints, 1);
        GetRecord()->SetTimeToKeep(nRemain % PENALTY_PK_PERIOD);
        return TRUE;
    }
    case 1:
    case 2:
    case 7:
    case 8:
    case 9:
    case 10:
        m_bActive = 1;
        return TRUE;
    case 3:
        byKind = 3;
        break;
    case 4:
        byKind = 4;
        break;
    case 5:
        byKind = 5;
        break;
    default:
        BSAssertFail();
        return FALSE;
    }
    m_bActive = 1;
    CDateTime now = CDateTime::GetCurrent();
    CDateTime end((__time32_t)GetRecord()->GetTimeToKeep());
    DWORD dwRemain = (DWORD)(end - now).GetTotalSeconds();
    CMsg* pMsg = m_pPeer->AllocMsg(0x320C);
    if (pMsg)
    {
        BYTE byType = 2;
        pMsg->WriteBytes(&byType, 1);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwRemain, 4);
    }
    m_pPeer->SendMsg(pMsg);
    return TRUE;
}

// CTJ_PenaltyKeeper::vf13
void CTJ_PenaltyKeeper::OnInitialized()
{
    if (!m_pPeer)
        return;
    switch (GetRecord()->GetJobID())
    {
    case 0:
        m_pPeer->RegisterPKStateJob(this);
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
        break;
    default:
        BSAssertFail();
        break;
    }
}

// CTJ_PenaltyKeeper::vf14
void CTJ_PenaltyKeeper::OnOwnerStateChanged(int nKind, int nValue)
{
    switch (GetRecord()->GetJobID())
    {
    case 0:
        if (nKind == 7 && (BYTE)nValue == 2)
        {
            if (GetPKPenaltyPoint())
                m_bActive = 0;
            else
                LogPrintf(0x2000001, "kek! PenaltyKeeper State Error [ID: %s]",
                          ((CGObj*)m_pOwner)->GetCharName());
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
        break;
    default:
        BSAssertFail();
        break;
    }
}

// CTJ_PenaltyKeeper::vf15
int CTJ_PenaltyKeeper::GetTotalPK()
{
    if (((CGObj*)m_pOwner)->IsPC())
        return PenaltyKeeper_PCRecord(m_pOwner)->TotalPK;
    BSAssertFail();
    return 0;
}

// CTJ_PenaltyKeeper::vf16: the binary returns ClearPK's / the assert's eax (not kept).
void CTJ_PenaltyKeeper::ClearPK(BOOL bSave)
{
    if (((CGObj*)m_pOwner)->IsPC())
        ((CGObjPC*)m_pOwner)->ClearPK(bSave);
    else
        BSAssertFail();
}

// CTJ_PenaltyKeeper::vf17
int CTJ_PenaltyKeeper::OffsetTotalPK(int nAmount, BOOL bSave)
{
    if (((CGObj*)m_pOwner)->IsPC())
        return ((CGObjPC*)m_pOwner)->OffsetTotalPK(nAmount, bSave);
    BSAssertFail();
    return 0;
}

// CTJ_PenaltyKeeper::vf18
int CTJ_PenaltyKeeper::GetPKPenaltyPoint()
{
    if (((CGObj*)m_pOwner)->IsPC())
        return PenaltyKeeper_PCRecord(m_pOwner)->PKPenaltyPoint;
    BSAssertFail();
    return 0;
}
