#include "SR_GameServer/AsyncQuery_BindOptionWithItem.h"

#include "BSLib/DB/Database.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"

#include <strsafe.h>

#include "BSLib/Util/DateTimeUtil.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/TableKeeper.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Lobby.h"
#include "SR_GameServer/WhisperManager.h"
#include "SR_GameServer/Game.h"

namespace
{

// The statement buffer of Init (0xC00 characters).
enum { BIND_OPTION_SQL_SIZE = 0xC00 };

// The parameters of a _Bind_Option_Manager call: the return value (int output) and the slot of
// the option (TINYINT input / output).
void BindOption_PushParams(DBParamList* pParams, BYTE bySlot)
{
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_INTEGER;
    param.nIOType = SQL_PARAM_OUTPUT;
    pParams->push_back(param);
    param.byValue = bySlot;
    param.nType = DBPARAM_TINYINT;
    param.nIOType = SQL_PARAM_INPUT_OUTPUT;
    pParams->push_back(param);
}

// Kind 0: the slot the procedure returned (second parameter) is taken over.
void BindOption_TakeSlot(DBParamList* pParams, CInstanceBindingOptionWithItem* pOption)
{
    DBParamList::iterator it = pParams->begin();
    ++it;
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nSlot, it->byValue);
}

}  // namespace

AQ_JOB_POOL(AQ_BindOptionWithItem);

void AQ_BindOptionWithItem::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwOwnerID = 0;
    m_dwJID = 0;
    m_listOption.clear();
    m_listQuery.clear();
}

BOOL AQ_BindOptionWithItem::Init(CGObjPC* pPC, int nKind, CInstanceBindingOptionWithItem* pOption)
{
    char szSql[BIND_OPTION_SQL_SIZE];

    InitOwner();
    m_nType = AQ_TYPE_BIND_OPTION_WITH_ITEM;
    memset(szSql, 0, sizeof(szSql));
    m_dwOwnerID = pPC->m_dwGameID;
    m_dwJID = GObj_Cast(pPC)->GetJID();
    m_nKind = nKind;
    m_listOption.push_back(pOption);
    if (StringCchPrintfA(szSql, BIND_OPTION_SQL_SIZE,
                         "{?=CALL _Bind_Option_Manager (%d, %I64d, %d, %d, %d, %d, %d, %d, %d)}",
                         nKind, pOption->nItemDBID, pOption->bOptType, pOption->nSlot,
                         pOption->nOptID, pOption->nOptLvl, pOption->nOptValue,
                         pOption->nParam1, pOption->nParam2))
    {
        BSAssertFail();
        return FALSE;
    }
    m_listQuery.push_back(std::string(szSql));
    return TRUE;
}

bool AQ_BindOptionWithItem::Execute()
{
    if (m_nKind >= 0)
    {
        if (m_nKind <= BIND_OPTION_KIND_2)
            return DoWorkThis();
        if (m_nKind == BIND_OPTION_KIND_ALL)
            return DoWorkAll();
    }
    BSAssertFail();
    return false;
}

bool AQ_BindOptionWithItem::DoWorkThis()
{
    InterlockedIncrement(&g_lQueryCount);
    if (m_listOption.size() != 1)
        BSAssertFail();
    CInstanceBindingOptionWithItem* pOption = m_listOption.front();
    DBParamList params;
    BindOption_PushParams(&params, pOption->nSlot);
    if (m_listQuery.size() != 1)
        BSAssertFail();
    const std::string& strQuery = m_listQuery.front();
    if (!g_pShardDB)
        BSAssertFail();
    // BUG(GS-220): the statement has one parameter marker but two parameters are bound.
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, strQuery.c_str(),
                                                  &params);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, strQuery.c_str());
        return false;
    }
    if (params.front().nValue < 0)
    {
        LogPrintf(0x1000000, "## Stored procedure Error(%d): %s ## %s %s %d",
                  params.front().nValue, strQuery.c_str(),
                  "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\"
                  "AsyncQuery_BindOptionWithItem.cpp",
                  "AQ_BindOptionWithItem::DoWork_THIS", 156);
        return false;
    }
    if (m_nKind == BIND_OPTION_KIND_0)
        BindOption_TakeSlot(&params, pOption);
    return true;
}

bool AQ_BindOptionWithItem::DoWorkAll()
{
    OptionList::iterator itOption = m_listOption.begin();
    for (StringList::iterator it = m_listQuery.begin(); it != m_listQuery.end(); ++it)
    {
        InterlockedIncrement(&g_lQueryCount);
        DBParamList params;
        BindOption_PushParams(&params, (*itOption)->nSlot);
        if (!g_pShardDB)
            BSAssertFail();
        // BUG(GS-220): one parameter marker, two bound parameters (as in DoWorkThis).
        int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, it->c_str(),
                                                      &params);
        if (nResult & ~1)
        {
            LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, it->c_str());
            return false;
        }
        if (params.front().nValue < 0)
        {
            LogPrintf(0x1000000, "## Stored procedure Error(%d): %s ## %s %s %d",
                      params.front().nValue, it->c_str(),
                      "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\"
                      "AsyncQuery_BindOptionWithItem.cpp",
                      "AQ_BindOptionWithItem::DoWork_All", 205);
            return false;
        }
        if (m_nKind == BIND_OPTION_KIND_0)
            BindOption_TakeSlot(&params, *itOption);
        ++itOption;
    }
    if (itOption != m_listOption.end())
    {
        BSAssertFail();
        return false;
    }
    return true;
}

bool AQ_BindOptionWithItem::OnComplete()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_BindOptionWithItem::OnFail()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_BindOptionWithItem::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_BindOptionWithItem::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC && GObj_Cast((CGObjChar*)pPC)->IsPC() && GObj_Cast(pPC)->GetJID() == m_dwJID)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

// ---------------------------------------------------------------------------------------------
// AQ_CharDataSaver slots 9 and 10

void AQ_CharDataSaver::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_CharDataSaver::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC && GObj_Cast((CGObjChar*)pPC)->IsPC() && GObj_Cast(pPC)->GetJID() == m_dwJID)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
