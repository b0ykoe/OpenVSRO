#include "SR_GameServer/AsyncQuery_ItemQuotation.h"

#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Game.h"

#include <strsafe.h>
#include "SR_GameServer/GObjPC.h"                // CGObjPC::OnAsyncQueryResult

AQ_JOB_POOL(AQ_ItemQuotation);

BOOL AQ_ItemQuotation::Init(DWORD_PTR dwNpcID, DWORD_PTR dwJID)
{
    m_nType = AQ_TYPE_ITEM_QUOTATION;
    m_dwJID = (DWORD)dwJID;
    m_dwNpcID = dwNpcID;
    InitOwner();
    return TRUE;
}

void AQ_ItemQuotation::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_dwNpcID = 0;
    m_listRecord.clear();
}

bool AQ_ItemQuotation::Execute()
{
    char szClause[0xC00];
    InterlockedIncrement(&g_lQueryCount);
    if (StringCchPrintfA(szClause, sizeof(szClause), "WHERE AssocNPC=%d and Service <> 0",
                         m_dwNpcID) == S_OK)
    {
        if (!g_pShardDB)
            BSAssertFail();
        CDBTable* pTable = g_pShardDB->GetTable(9);
        if (pTable->SelectWhere(szClause, 1, &m_listRecord, 1))
            return true;
    }
    BSAssertFail();
    return false;
}

bool AQ_ItemQuotation::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_ItemQuotation::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_ItemQuotation::OnPost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

CDBRecordList* AQ_ItemQuotation::GetRecords()
{
    return &m_listRecord;
}

void AQ_ItemQuotation::OnUnpost()
{
    // sub_465670 (shared with AQ_Trijob).
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
