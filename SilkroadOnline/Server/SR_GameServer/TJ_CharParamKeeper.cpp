#include "SR_GameServer/TJ_CharParamKeeper.h"
#include "SR_GameServer/TimedJobManagerForPC.h"



#include "BSLib/Util/TimeSpan.h"            // CDateTime, CTimeSpan
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/GObjCOS.h"

// ---------------------------------------------------------------------------------------------
// CTJ_CharParamKeeper

namespace
{

// The keeper's messages (through the manager) and its manager events.
const WORD MSG_CHAR_PARAM_STARTED   = 0x325F;
const WORD MSG_CHAR_PARAM_EXPIRED   = 0x3261;
const int CHAR_PARAM_EVENT_STARTED  = 125;
const int CHAR_PARAM_EVENT_EXPIRED  = 127;

void CharParamKeeper_Insert(CTJ_CharParamKeeper::ParamMap& mapParam, DWORD dwCode,
                            DWORD dwIndex, WORD wParamID)
{
    CHAR_PARAM_KEEPER_ENTRY entry;
    entry.dwIndex = dwIndex;
    entry.wParamID = wParamID;
    entry.nKind = 0;
    mapParam.insert(std::make_pair(dwCode, entry));     // sub_656A90
}

}  // namespace

// CTJ_CharParamKeeper::vf03
int CTJ_CharParamKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                    ITimedJobCommonData* pRecord, int /*nArg4*/)
{
    if (pMgr && pOwner && pRecord)
    {
        if (CTimedJob::Initialize(pMgr, pOwner, pRecord, 0))
        {
            InitParams();
            return 1;
        }
    }
    else
    {
        LogPrintf(0x2000001, "CTJ_CharParamKeeper::Create() Parameter has NULL Pointer");
        BSAssertFail();
    }
    return 0;
}

// CTJ_CharParamKeeper::vf08
int CTJ_CharParamKeeper::Update(float fElapsed)
{
    DWORD dwNow = (DWORD)time(NULL);
    if (dwNow < (DWORD)GetRecord()->GetTimeToKeep())
    {
        m_f0C = m_f0C + fElapsed;
        return 1;
    }
    return OnExpired() != 1;
}

// CTJ_CharParamKeeper::vf09 (the base's body is reached with a jump)
void CTJ_CharParamKeeper::Clear()
{
    m_adwActive[0] = 0;
    m_adwActive[1] = 0;
    m_adwActive[2] = 0;
    m_adwActive[3] = 0;
    CTimedJob::Clear();
}

// CTJ_CharParamKeeper::vf10
void CTJ_CharParamKeeper::ReturnToPool()
{
    Clear();
    g_TJCharParamKeeperPool.Free(this);
}

// CTJ_CharParamKeeper::vf11
int CTJ_CharParamKeeper::Slot11()
{
    GetRecord()->SetTimeToKeep((int)time(NULL));
    return 1;
}

// CTJ_CharParamKeeper::vf12: the record values are read in the order Data1, Data2, TimeToKeep,
// job ID; the entry's defaults are slot -1, parameter 0, kind 0. FALSE for an unknown parameter.
INT_PTR CTJ_CharParamKeeper::Start()
{
    int nCode = GetRecord()->GetData1();
    int nValue = GetRecord()->GetData2();
    int nNow = (int)time(NULL);
    int nLeft = GetSecondsLeft(GetRecord()->GetTimeToKeep(), nNow);
    int nJobID = GetRecord()->GetJobID();
    CHAR_PARAM_KEEPER_ENTRY entry;
    entry.wParamID = 0;
    entry.nKind = 0;
    entry.dwIndex = (DWORD)-1;
    if (!FindParam(&entry, (DWORD)nCode))
        return FALSE;
    SetParam(entry.wParamID, 1, entry.dwIndex, entry.nKind, (float)(DWORD)nValue);
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_CHAR_PARAM_STARTED);
    if (pMsg)
    {
        DWORD dwGameID = ((CGObjChar*)m_pOwner)->GetGameID();
        pMsg->WriteBytes(&dwGameID, 4);
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nCode, 4);
        pMsg->WriteBytes(&nValue, 4);
        pMsg->WriteBytes(&nLeft, 4);
        m_pPeer->SendMsg(pMsg);
    }
    // Slot 5 (LogItem): the record goes in the item argument (the binary pushes m_pRecord).
    m_pPeer->LogItem(CHAR_PARAM_EVENT_STARTED, 0, 0, (DWORD)nCode, GetRecord()->GetJobID(), NULL,
                     (CGItem*)m_pRecord, NULL);
    return TRUE;
}

// CTJ_CharParamKeeper::vf15
int CTJ_CharParamKeeper::OnExpired()
{
    int nCode = GetRecord()->GetData1();
    int nValue = GetRecord()->GetData2();
    int nJobID = GetRecord()->GetJobID();
    CHAR_PARAM_KEEPER_ENTRY entry;
    entry.wParamID = 0;
    entry.nKind = 0;
    entry.dwIndex = (DWORD)-1;
    if (!FindParam(&entry, (DWORD)nCode))
        return 0;
    SetParam(entry.wParamID, 0, entry.dwIndex, entry.nKind, (float)(DWORD)nValue);
    CMsg* pMsg = m_pPeer->AllocMsg(MSG_CHAR_PARAM_EXPIRED);
    if (pMsg)
    {
        DWORD dwGameID = ((CGObjChar*)m_pOwner)->GetGameID();
        pMsg->WriteBytes(&dwGameID, 4);
        pMsg->WriteBytes(&nJobID, 4);
        pMsg->WriteBytes(&nCode, 4);
        m_pPeer->SendMsg(pMsg);
    }
    // Slot 5 (LogItem): the record goes in the item argument (the binary pushes m_pRecord).
    m_pPeer->LogItem(CHAR_PARAM_EVENT_EXPIRED, 0, 255, (DWORD)nCode, GetRecord()->GetJobID(), NULL,
                     (CGItem*)m_pRecord, NULL);
    return 1;
}

// sub_6552D0
void CTJ_CharParamKeeper::InitParams()
{
    CharParamKeeper_Insert(m_mapParam, CHAR_PARAM_CODE_THP, 0, 0x3C);
    CharParamKeeper_Insert(m_mapParam, CHAR_PARAM_CODE_UREP, 1, 0x100);
    CharParamKeeper_Insert(m_mapParam, CHAR_PARAM_CODE_URSP, 2, 0x102);
    CharParamKeeper_Insert(m_mapParam, CHAR_PARAM_CODE_URES, 3, 0x102);
    if (m_mapParam.size() != 4)
        BSAssertFail();
}

// sub_6553C0
BOOL CTJ_CharParamKeeper::FindParam(CHAR_PARAM_KEEPER_ENTRY* pEntry, DWORD dwCode)
{
    ParamMap::iterator it = m_mapParam.find(dwCode);
    if (it == m_mapParam.end())
    {
        BSAssertFail();
        return FALSE;
    }
    *pEntry = it->second;
    return TRUE;
}

// sub_655430: the job ID is read before the keeper call.
void CTJ_CharParamKeeper::SetParam(WORD wParamID, BOOL bOn, DWORD dwIndex, int nKind,
                                   float fValue)
{
    if (bOn != (m_adwActive[dwIndex] == 0))
        return;
    m_adwActive[dwIndex] = bOn;
    CParamKeeper* pKeeper = &((CGObjChar*)m_pOwner)->m_Param;
    if (bOn)
        pKeeper->Set(wParamID, nKind, (DWORD)GetRecord()->GetJobID(), fValue);
    else
        pKeeper->Remove(wParamID, (DWORD)GetRecord()->GetJobID());
}

// sub_655490
int CTJ_CharParamKeeper::GetSecondsLeft(int nEnd, int nNow)
{
    CTimeSpan span((LONG)(nEnd - nNow));
    return CTimeSpan(span).GetTotalSeconds();
}

// CTJ_CharParamKeeper::ctor (the map is built by sub_656A10)
CTJ_CharParamKeeper::CTJ_CharParamKeeper()
{
    m_adwActive[0] = 0;
    m_adwActive[1] = 0;
    m_adwActive[2] = 0;
    m_adwActive[3] = 0;
}

// The pool of the char param keepers (LINKGAP pass; its dynamic initializer 0x657FC0 sits in
// this file's range): no init function, 500 per block, the name from its SetName instance
// 0x6597D0.
CChunkAllocatorST<CTJ_CharParamKeeper> g_TJCharParamKeeperPool(NULL, 0, 500,
    "CTJ_CharParamKeeper");                                         // 0xD15CF8, initializer 0x657FC0
