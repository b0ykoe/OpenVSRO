#include "SR_GameServer/AsyncQuery_MutatedItem.h"

#include "BSLib/DB/Database.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Game.h"

#include <strsafe.h>
#include "SR_GameServer/GObjPC.h"                // CGObjPC::OnAsyncQueryResult
#include "ServerFramework/ServerDataExtern.h"

AQ_JOB_POOL(AQ_MutatedItem);

AQ_MutatedItem::AQ_MutatedItem()
{
    m_w50 = 0;
    m_nType = AQ_TYPE_MUTATED_ITEM;
    m_dwJID = 0;
    m_bySlot = 0;
    m_dw54 = 0;
}

void AQ_MutatedItem::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_strQuery.clear();
    m_dwJID = 0;
    m_bySlot = 0;
    m_byFlags = 0;
    m_dw28 = 0;
    m_dw54 = 0;
}

BOOL AQ_MutatedItem::Init(BYTE byFlags, DWORD dwJID, BYTE bySlot, CInstanceItem* pItem,
                          DWORD dw28, WORD w50, DWORD_PTR dw54)
{
    InitOwner();
    if (!BuildQuery(byFlags, pItem))
        return FALSE;
    m_bySlot = bySlot;
    m_dwJID = dwJID;
    m_byFlags = byFlags;
    m_dw54 = dw54;
    m_dw28 = dw28;
    m_w50 = w50;
    return TRUE;
}

BOOL AQ_MutatedItem::BuildQuery(BYTE byFlags, CInstanceItem* pItem)
{
    char szQuery[0xC00];
    m_strQuery.clear();
    if (!byFlags)
    {
        BSAssertFail();
        return FALSE;
    }
    if (byFlags == MUTATED_ITEM_REFITEMID)
    {
        StringCchPrintfA(szQuery, sizeof(szQuery),
                         "UPDATE _ITEMS SET REFITEMID = %d WHERE ID64 = %I64d",
                         pItem->RefItemID, pItem->ID64);
        m_strQuery.assign(szQuery, strlen(szQuery));
        return m_strQuery.size() != 0;
    }
    if (!pItem->BuildUpdate(m_strQuery, -1) || m_strQuery.size() == 0)
        return FALSE;
    if (byFlags & MUTATED_ITEM_REFITEMID)
    {
        std::string::size_type nPos = m_strQuery.find("SET", 0);
        if (nPos == std::string::npos)
            return FALSE;
        std::string strHead(m_strQuery, 0, nPos + 3);
        std::string strTail(m_strQuery, nPos + 3, std::string::npos);
        StringCchPrintfA(szQuery, sizeof(szQuery), "%s REFITEMID=%d, %s", strHead.c_str(),
                         pItem->RefItemID, strTail.c_str());
        m_strQuery = szQuery;
    }
    return m_strQuery.size() != 0;
}

bool AQ_MutatedItem::Execute()
{
    // The same code as AQ_AvatarSpecial::Execute (one function in the original).
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 1, NULL);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_MutatedItem::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_MutatedItem::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_MutatedItem::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_MutatedItem::OnUnpost()
{
    // sub_465670 (shared with AQ_Trijob).
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
