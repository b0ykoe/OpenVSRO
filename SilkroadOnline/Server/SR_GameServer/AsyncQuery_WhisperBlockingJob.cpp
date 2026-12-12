#include "SR_GameServer/AsyncQuery.h"

#include "SR_GameServer/AsyncQuery_CharDataLoader.h"

#include "BSLib/Util/DateTimeUtil.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/MainProcess.h"

#include <strsafe.h>

#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"

// ---------------------------------------------------------------------------------------------
// AQ_WhisperBlockingJob

AQ_JOB_POOL(AQ_WhisperBlockingJob);

AQ_WhisperBlockingJob::AQ_WhisperBlockingJob()
{
    m_nType = AQ_TYPE_WHISPER_BLOCKING;
    m_dwJID = 0;
    m_nResult = 0;
    m_szName[0] = 0;
    m_nKind = 0;
}

void AQ_WhisperBlockingJob::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_nResult = 0;
    m_szName[0] = 0;
    m_nKind = 0;
    m_strQuery.clear();
}

BOOL AQ_WhisperBlockingJob::Init(INT_PTR nKind, const char* pszName, CGObjPC* pPC)
{
    // The procedure name buffer is not set for an unknown kind (asserted only).
    char szProc[0xC00];
    char szSql[0xC00];

    // The CharID test uses all 64 bits of slot 224; the statement gets its low DWORD.
    if (!GObj_Cast((CGObjChar*)pPC)->IsPC() || !pPC->GetCharID64() || !pszName ||
        strlen(pszName) >= 0x80)
    {
        BSAssertFail();
        return FALSE;
    }
    InitOwner();
    DWORD dwCharID = pPC->GetCharID();
    m_nKind = (int)nKind;
    if (nKind == 1)
        strcpy_s(szProc, sizeof(szProc), "_BlockedWhisperer_Add");
    else if (nKind == 2)
        strcpy_s(szProc, sizeof(szProc), "_BlockedWhisperer_Remove");
    else
    {
        // The binary goes on with the uninitialized szProc in the statement.
        BSAssertFail();
        return FALSE;
    }
    if (StringCchPrintfA(szSql, sizeof(szSql), "{?=CALL %s (%d, '%s')}", szProc, dwCharID,
                         pszName))
    {
        BSAssertFail();
        return FALSE;
    }
    m_strQuery.assign(szSql);
    m_dwJID = GObj_Cast(pPC)->GetJID();
    strcpy_s(m_szName, sizeof(m_szName), pszName);
    return TRUE;
}

bool AQ_WhisperBlockingJob::Execute()
{
    if (!m_dwJID || !m_strQuery.size())
        return false;
    InterlockedIncrement(&g_lQueryCount);
    m_nResult = 0;
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
    if ((nResult & ~1) == 0)
        return *(int*)&m_nResult > 0;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_AvatarSpecial::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_AvatarSpecial::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

bool AQ_WhisperBlockingJob::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_WhisperBlockingJob::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_WhisperBlockingJob::OnPost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_WhisperBlockingJob::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

void AQ_AvatarSpecial::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
