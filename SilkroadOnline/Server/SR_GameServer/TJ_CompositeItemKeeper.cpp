#include "SR_GameServer/TJ_CompositeItemKeeper.h"

#include <time.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/InstanceRecords.h"       // ITimedJobCommonData
#include "SR_GameServer/BuffCharacterStatus.h"
#include "SR_GameServer/TimedJobManager.h"
#include "SR_GameServer/UsedItemLimit.h"
#include "SR_GameServer/UsedQuestLimit.h"
#include "SR_GameServer/BuffItem.h"

// TJ_CompositeItemKeeper.cpp (0x654C00 .. 0x654EB0): the slots of CTJ_CompositeItemKeeper; its
// constructor sits in TJ_PenaltyKeeper.obj's range (0x650520). The works
// (CUsedItemLimit, CBuffItem, ...) have their own headers (UsedItemLimit.h, BuffItem.h,
// BuffCharacterStatus.h, ...).

// CTJ_CompositeItemKeeper::ctor (0x650520)
CTJ_CompositeItemKeeper::CTJ_CompositeItemKeeper()
{
    m_pWork = NULL;
}

CChunkAllocatorST<CTJ_CompositeItemKeeper> g_TJCompositeItemKeeperPool(NULL, 0, 500,
                                                                      "CTJ_CompositeItemKeeper");

// CTJ_CompositeItemKeeper::vf10
void CTJ_CompositeItemKeeper::ReturnToPool()
{
    Clear();
    g_TJCompositeItemKeeperPool.Free(this);
}

// CTJ_CompositeItemKeeper::vf15
CCompositeItemWork* CTJ_CompositeItemKeeper::CreateWork(DWORD dwKind)
{
    switch (dwKind)
    {
    case COMPOSITE_WORK_USED_ITEM_LIMIT:
        return new CUsedItemLimit;                  // 0x1C
    case COMPOSITE_WORK_BUFF_CHAR_STATUS:
        return new CBuffCharacterStatus;            // 0x14
    case COMPOSITE_WORK_BUFF_ITEM:
        return new CBuffItem;                       // 0x14
    case COMPOSITE_WORK_USED_QUEST_LIMIT:
        return new CUsedQuestLimit;                 // 0x1C
    }
    BSAssertFail();
    return NULL;
}

// CTJ_CompositeItemKeeper::vf03
int CTJ_CompositeItemKeeper::Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner,
                                        ITimedJobCommonData* pRecord, int /*nArg4*/)
{
    int nResult = CTimedJob::Initialize(pMgr, pOwner, pRecord, 0);
    if (!nResult)
        return nResult;
    if (m_pWork)
        BSAssertFail();
    m_pWork = CreateWork((DWORD)GetRecord()->GetData1());
    m_pWork->m_pJob = this;                         // CGObjPC::SetField_0x10 (folded setter)
    return 1;
}

// CTJ_CompositeItemKeeper::vf12
INT_PTR CTJ_CompositeItemKeeper::Start()
{
    if (!m_pWork)
        BSAssertFail();
    m_pWork->OnStart();
    return (unsigned int)time(NULL) < (unsigned int)GetRecord()->GetTimeToKeep();
}

// CTJ_CompositeItemKeeper::vf08
int CTJ_CompositeItemKeeper::Update(float fElapsed)
{
    unsigned int nNow = (unsigned int)time(NULL);
    if (nNow >= (unsigned int)GetRecord()->GetTimeToKeep())
    {
        m_pWork->OnEnd();
        // The record of the work's job (this job): Data2, Data1 and the job ID, in this order.
        ITimedJobCommonData* pJobRecord = m_pWork->m_pJob->GetRecord();
        int nData2 = pJobRecord->GetData2();
        int nData1 = m_pWork->m_pJob->GetRecord()->GetData1();
        int nJobID = m_pWork->m_pJob->GetRecord()->GetJobID();
        m_pPeer->LogItem(123, 0, 0, (DWORD)nJobID, nData1, NULL, (CGItem*)(INT_PTR)nData2,
                         m_pRecord);
        return 0;
    }
    m_f0C += fElapsed;
    m_pWork->AddValue(fElapsed);
    return 1;
}

// CTJ_CompositeItemKeeper::vf09
void CTJ_CompositeItemKeeper::Clear()
{
    if (m_pWork)
        m_pWork->Reset();
    if (m_pWork)
        delete m_pWork;                             // slot 0 (1)
    m_pWork = NULL;
    CTimedJob::Clear();                            // JUMPOUT(0x650BA0)
}
