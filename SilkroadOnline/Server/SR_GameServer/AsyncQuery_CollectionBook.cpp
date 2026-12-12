#include "SR_GameServer/AsyncQuery_CollectionBook.h"

#include "BSLib/DB/Database.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjChar.h"

#include <strsafe.h>
#include "SR_GameServer/GObjPC.h"                // CGObjPC::OnAsyncQueryResult

AQ_JOB_POOL(AQ_CollectionBook);

AQ_CollectionBook::AQ_CollectionBook()
{
    m_nType = AQ_TYPE_COLLECTION_BOOK;
    m_dwOwnerID = 0;
    m_dwCharID = 0;
    m_dwThemeID = 0;
    m_dwSlot = 0;
}

AQ_CollectionBook::~AQ_CollectionBook()
{
    AQ_CollectionBook::ReleaseId();
}

void AQ_CollectionBook::ReleaseId()
{
    COverlapJob::ReleaseId();
    memset(m_szQuery, 0, sizeof(m_szQuery));
    memset(m_szItemName, 0, sizeof(m_szItemName));
    m_dwOwnerID = 0;
    m_dwCharID = 0;
    m_dwThemeID = 0;
    m_dwSlot = 0;
}

BOOL AQ_CollectionBook::Init(DWORD dwOwnerID, DWORD dwCharID, DWORD dwThemeID, DWORD dwSlot,
                             const char* pszItemName)
{
    InitOwner();
    m_dwOwnerID = dwOwnerID;
    m_dwSlot = dwSlot;
    m_dwThemeID = dwThemeID;
    m_dwCharID = dwCharID;
    // Inlined StringCchCopyA.
    if (FAILED(StringCchCopyA(m_szItemName, sizeof(m_szItemName), pszItemName)))
        return FALSE;
    return StringCchPrintfA(m_szQuery, sizeof(m_szQuery),
                            "exec _AddCollectionBook_Item %u, %u, %u",
                            m_dwCharID, m_dwThemeID, m_dwSlot) == S_OK;
}

char* AQ_CollectionBook::GetItemName()
{
    return m_szItemName;
}

bool AQ_ExecuteQuery28(char* pszQuery)
{
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0, pszQuery,
                                                       1, NULL);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, pszQuery);
    return false;
}

bool AQ_CollectionBook::Execute()
{
    return AQ_ExecuteQuery28(m_szQuery);
}

bool AQ_CollectionBook::OnComplete()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar && GObj_Cast(pChar)->IsPC())
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_CollectionBook::OnFail()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar && GObj_Cast(pChar)->IsPC())
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}
