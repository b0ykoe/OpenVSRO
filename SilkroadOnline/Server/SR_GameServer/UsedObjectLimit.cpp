#include "SR_GameServer/UsedObjectLimit.h"

#include "SR_GameServer/GObjPC.h"
#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "SR_GameServer/AsyncQuery.h"       // AQ_BrutalQuery::Post

// ---------------------------------------------------------------------------------------------
// CUsedObjectLimit (chunk 70; slots 1 / 2 chunk 110)

// CUsedObjectLimit::ctor (0x653940): the base (Reset of CCompositeItemWork), then Reset.
CUsedObjectLimit::CUsedObjectLimit()
{
    CUsedObjectLimit::Reset();
}

// sub_653A10
int CUsedObjectLimit::GetRemainSeconds()
{
    ITimedJobCommonData* pRecord = m_pJob->GetRecord();
    int nNow = (int)time(NULL);
    return CTimedJob::GetRemainSeconds(pRecord->GetData4(), nNow);
}

// sub_653A40. The period count is an unsigned division truncated to a BYTE.
void CUsedObjectLimit::RenewPeriod(int nRemainSeconds)
{
    if (nRemainSeconds > 0)
    {
        BSAssertFail();
        return;
    }
    ITimedJobCommonData* pRecord = m_pJob->GetRecord();
    BYTE byPeriods = (BYTE)((DWORD)-nRemainSeconds / (DWORD)pRecord->GetData3());
    CDateTime dtEnd((__time32_t)pRecord->GetData4());
    CTimeSpan span((LONG)((byPeriods + 1) * pRecord->GetData3()));
    pRecord->SetData4((int)(dtEnd + span).GetTime());
    WORD wMax = (WORD)pRecord->GetData5();
    pRecord->SetData5((int)(wMax | ((DWORD)wMax << 16)));
    ITimedJobCommonData* pLogRecord = m_pJob->GetRecord();
    int nData2 = pLogRecord->GetData2();
    int nData1 = pLogRecord->GetData1();
    int nJobID = pLogRecord->GetJobID();
    LogUse(2, (BYTE)GetRemainCount(), nJobID, nData1, nData2, pRecord);
}

// CUsedObjectLimit::vf01
void CUsedObjectLimit::OnStart()
{
    ITimedJobCommonData* pRecord = m_pJob->GetRecord();
    int nRemain = GetRemainSeconds();
    if (nRemain <= 0)
        RenewPeriod(nRemain);
    if (!m_dw0C)
        return;
    CMsg* pMsg = AllocMsg(m_awOpcode[0]);
    if (pMsg)
    {
        BYTE byRemain = (BYTE)GetRemainCount();
        int nData2 = m_pJob->GetRecord()->GetData2();
        int nNow = (int)time(NULL);
        int nLeft = CTimedJob::GetRemainSeconds(pRecord->GetTimeToKeep(), nNow);
        int nJobID = m_pJob->GetRecord()->GetJobID();
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nLeft, 4);
        pMsg->WriteBytes(&nData2, 4);
        pMsg->WriteBytes(&byRemain, 1);
        SendMsg(pMsg);
    }
}

// CUsedObjectLimit::vf02. x87: m_f04 <= m_fValue (fcompp, a NaN fails), then m_fValue - m_f04.
void CUsedObjectLimit::AddValue(float fValue)
{
    CCompositeItemWork::AddValue(fValue);
    ITimedJobCommonData* pRecord = m_pJob->GetRecord();
    int nNow = (int)time(NULL);
    int nRemain = CTimedJob::GetRemainSeconds(pRecord->GetData4(), nNow);
    if (nRemain <= 0)
    {
        RenewPeriod(nRemain);
        std::string strQuery;
        m_pJob->BuildSaveQuery(&strQuery);
        AQ_BrutalQuery::Post(strQuery.c_str());
        if (m_dw0C)
        {
            CMsg* pMsg = AllocMsg(m_awOpcode[3]);
            if (pMsg)
            {
                int nData2 = m_pJob->GetRecord()->GetData2();
                int nJobID = m_pJob->GetRecord()->GetJobID();
                pMsg->WriteBytes(&nJobID, 4);
                pMsg->WriteBytes(&nData2, 4);
                SendMsg(pMsg);
            }
        }
    }
    if (m_f04 <= m_fValue)
    {
        BOOL bNotify = m_dw0C != 0;
        m_fValue = m_fValue - m_f04;
        ITimedJobCommonData* pNowRecord = m_pJob->GetRecord();
        if (bNotify)
        {
            CMsg* pMsg = AllocMsg(m_awOpcode[2]);
            if (pMsg)
            {
                BYTE byRemain = (BYTE)GetRemainCount();
                int nData2 = m_pJob->GetRecord()->GetData2();
                int nTime = (int)time(NULL);
                int nLeft = CTimedJob::GetRemainSeconds(pNowRecord->GetTimeToKeep(), nTime);
                int nJobID = m_pJob->GetRecord()->GetJobID();
                pMsg->WriteBytes(&nJobID, 4);
                pMsg->WriteBytes(&nLeft, 4);
                pMsg->WriteBytes(&nData2, 4);
                pMsg->WriteBytes(&byRemain, 1);
                SendMsg(pMsg);
            }
        }
    }
}

// sub_654790 (UsedItemLimit.cpp by the address). The item ID is Data2 of the record (the whole
// DWORD is pushed).
WORD CUsedObjectLimit::UseAvatarNotice()
{
    WORD wResult = 2;
    if (!((CGObj*)m_pJob->m_pOwner)->IsPC())
    {
        BSAssertFail();
        return 2;
    }
    CGObjPC* pPC = (CGObjPC*)m_pJob->m_pOwner;
    int nItemID = m_pJob->GetRecord()->GetData2();
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj(nItemID);
    if (!pRef)
    {
        BSAssertFail();
        return 2;
    }
    if (RefTypeID_Is(pRef->TypeID, 0, 3, 3, 3, 4))
    {
        pPC->SetField21D4((DWORD)m_pJob->GetRecord()->GetData2());
        ITimedJobCommonData* pRecord = m_pJob->GetRecord();
        wResult = 1;
        int nData2 = pRecord->GetData2();
        int nData1 = m_pJob->GetRecord()->GetData1();
        int nJobID = m_pJob->GetRecord()->GetJobID();
        LogUse(1, 0xFF, nJobID, nData1, nData2, pRecord);
    }
    return wResult;
}

// CUsedObjectLimit::vf03
void CUsedObjectLimit::Reset()
{
    CCompositeItemWork::Reset();
    m_awOpcode[3] = 0;
    m_awOpcode[2] = 0;
    m_awOpcode[1] = 0;
    m_awOpcode[0] = 0;
}

// CUsedObjectLimit::vf04
void CUsedObjectLimit::OnEnd()
{
    if (!m_dw0C)
        return;
    CMsg* pMsg = AllocMsg(m_awOpcode[1]);
    if (pMsg)
    {
        ITimedJobCommonData* pRecord = m_pJob->GetRecord();
        int nData2 = pRecord->GetData2();
        int nJobID = pRecord->GetJobID();
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nData2, 4);
        SendMsg(pMsg);
    }
}

// sub_6538D0. The data DWORD is passed where the log takes the item pointer (the timed job
// manager's slot 5 signature), the record where it takes the parameter.
void CUsedObjectLimit::LogUse(BYTE byFrom, BYTE byTo, int nJobID, int nData1, INT_PTR nData2,
                              ITimedJobCommonData* pRecord)
{
    if (!((CGObj*)m_pJob->m_pOwner)->IsPC())
    {
        BSAssertFail();
        return;
    }
    m_pJob->m_pPeer->LogItem(122, byFrom, byTo, (DWORD)nJobID, nData1, NULL,
                             (CGItem*)nData2, pRecord);
}
