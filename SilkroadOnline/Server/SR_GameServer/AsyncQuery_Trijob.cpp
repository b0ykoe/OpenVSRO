#include "SR_GameServer/AsyncQuery_Trijob.h"

#include "BSLib/DB/Database.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjPC.h"

#include <strsafe.h>
#include "ServerFramework/ServerDataExtern.h"

AQ_JOB_POOL(AQ_Trijob);

namespace
{

const size_t TRIJOB_SQL_SIZE = 0xC00;

// sub_44C710 into the list: an output parameter of the type with the value 0.
void Trijob_PushOutput(DBParamList* pParams, int nType)
{
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = nType;
    param.nIOType = SQL_PARAM_OUTPUT;
    pParams->push_back(param);
}

// The first parameter of the list, taken off it (list::front, sub_466500).
DB_PARAM Trijob_PopOutput(DBParamList* pParams)
{
    DB_PARAM param = pParams->front();
    pParams->pop_front();
    return param;
}

int Trijob_GetCharID(CDBRecord* pRecord)
{
    // CharID (+0x18) of CInstanceCharTrijob and CInstanceCharTrijobSafeTrade.
    return static_cast<CInstanceCharTrijob*>(pRecord)->CharID;
}

BOOL Trijob_Assign(std::string* pstrQuery, const char* pszQuery)
{
    pstrQuery->assign(pszQuery, strlen(pszQuery));
    return TRUE;
}

}

// ---------------------------------------------------------------------------------------------

AQ_Trijob::AQ_Trijob()
{
    m_byKind = 0xFF;
    m_dwJID = 0;
    // Only the low DWORD; Init and ReleaseId clear both.
    *(DWORD*)&m_nResult = 0;
    m_nType = AQ_TYPE_TRIJOB;
    memset(m_aOldJob, 0, sizeof(m_aOldJob));
    memset(&m_Data, 0, sizeof(m_Data));
}

void AQ_Trijob::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_byKind = 0xFF;
    m_nResult = 0;
    memset(m_aOldJob, 0, sizeof(m_aOldJob));
    memset(&m_Data, 0, sizeof(m_Data));
    m_strQuery.clear();
}

BOOL AQ_Trijob::Init(CGObjPC* pPC, int nKind, TRIJOB_JOB_DATA data)
{
    if (!pPC || !pPC->GetCharID64())
    {
        BSAssertFail();
        return FALSE;
    }
    m_byKind = (BYTE)nKind;
    m_dwJID = GObj_Cast(pPC)->GetJID();
    m_Data = data;
    m_nResult = 0;
    memset(m_aOldJob, 0, sizeof(m_aOldJob));
    CDBRecord* pTrijob = pPC->GetTrijobRecord();
    CDBRecord* pSafeTrade = pPC->GetTrijobSafeTradeRecord();
    if (!pTrijob)
    {
        BSAssertFail();
        return FALSE;
    }
    BOOL bBuilt;
    switch (nKind)
    {
    case TRIJOB_QUERY_OLD_INFO:
        bBuilt = BuildQueryOldInfo(pTrijob, &m_strQuery, data);
        break;
    case TRIJOB_CAN_ASSIGN_NICKNAME:
        bBuilt = BuildCanAssignNickName(&m_strQuery, data.szName);
        break;
    case TRIJOB_ASSIGN_NICKNAME:
        bBuilt = BuildAssignNickName(pTrijob, &m_strQuery, data.szName);
        break;
    case TRIJOB_ADD_REWARD:
        bBuilt = BuildAddReward(data, &m_strQuery, pTrijob);
        break;
    case TRIJOB_DELETE_OLD_DATA:
        bBuilt = BuildDeleteOldData(&m_strQuery, pTrijob);
        break;
    case TRIJOB_GET_OLD_DATA:
        bBuilt = BuildGetOldData(&m_strQuery, pTrijob);
        break;
    case TRIJOB_INSERT_SAFE_TRADE:
        bBuilt = BuildInsertSafeTrade(&m_strQuery, pTrijob, data, pSafeTrade);
        break;
    case TRIJOB_DELETE_SAFE_TRADE:
        bBuilt = BuildDeleteSafeTrade(&m_strQuery, pTrijob, data, pSafeTrade);
        break;
    default:
        return FALSE;
    }
    if (!bBuilt)
        return FALSE;
    InitOwner();
    return TRUE;
}

BOOL AQ_Trijob::BuildQueryOldInfo(CDBRecord* pTrijob, std::string* pstrQuery,
                                  const TRIJOB_JOB_DATA& data)
{
    BYTE byJobType = data.byValue;
    if (byJobType > 0 && byJobType <= 3)
    {
        char szQuery[TRIJOB_SQL_SIZE];
        memset(szQuery, 0, sizeof(szQuery));
        if (StringCchPrintfA(szQuery, sizeof(szQuery),
                             "{CALL _QueryOldTrijobInfo (%d, %d, ?, ?, ?)}",
                             Trijob_GetCharID(pTrijob), byJobType) == S_OK)
            return Trijob_Assign(pstrQuery, szQuery);
    }
    BSAssertFail();
    return FALSE;
}

BOOL AQ_Trijob::BuildCanAssignNickName(std::string* pstrQuery, const char* pszName)
{
    if (lstrlenA(pszName))
    {
        char szQuery[TRIJOB_SQL_SIZE];
        memset(szQuery, 0, sizeof(szQuery));
        if (StringCchPrintfA(szQuery, sizeof(szQuery), "{?=CALL _CanAssignThisNickName ('%s')}",
                             pszName) == S_OK)
            return Trijob_Assign(pstrQuery, szQuery);
    }
    BSAssertFail();
    return FALSE;
}

BOOL AQ_Trijob::BuildAssignNickName(CDBRecord* pTrijob, std::string* pstrQuery,
                                    const char* pszName)
{
    if (lstrlenA(pszName))
    {
        char szQuery[TRIJOB_SQL_SIZE];
        memset(szQuery, 0, sizeof(szQuery));
        if (StringCchPrintfA(szQuery, sizeof(szQuery), "{?=CALL _AssignNickName (%d, '%s')}",
                             Trijob_GetCharID(pTrijob), pszName) == S_OK)
            return Trijob_Assign(pstrQuery, szQuery);
    }
    BSAssertFail();
    return FALSE;
}

BOOL AQ_Trijob::BuildAddReward(const TRIJOB_JOB_DATA& data, std::string* pstrQuery,
                               CDBRecord* pTrijob)
{
    BYTE byRewardType;
    switch (static_cast<CInstanceCharTrijob*>(pTrijob)->JobType)
    {
    case 1:
        byRewardType = 3;
        break;
    case 2:
        byRewardType = 2;
        break;
    default:
        BSAssertFail();
        return FALSE;
    }
    char szQuery[TRIJOB_SQL_SIZE];
    memset(szQuery, 0, sizeof(szQuery));
    if (StringCchPrintfA(szQuery, sizeof(szQuery), "EXEC _AddTrijobReward %d, %d", byRewardType,
                         data.dwValue) != S_OK)
    {
        BSAssertFail();
        return FALSE;
    }
    return Trijob_Assign(pstrQuery, szQuery);
}

BOOL AQ_Trijob::BuildDeleteOldData(std::string* pstrQuery, CDBRecord* pTrijob)
{
    char szQuery[TRIJOB_SQL_SIZE];
    memset(szQuery, 0, sizeof(szQuery));
    if (StringCchPrintfA(szQuery, sizeof(szQuery), "EXEC _DeleteOldTrijobData %d",
                         Trijob_GetCharID(pTrijob)) != S_OK)
    {
        BSAssertFail();
        return FALSE;
    }
    return Trijob_Assign(pstrQuery, szQuery);
}

BOOL AQ_Trijob::BuildGetOldData(std::string* pstrQuery, CDBRecord* pTrijob)
{
    char szQuery[TRIJOB_SQL_SIZE];
    memset(szQuery, 0, sizeof(szQuery));
    if (StringCchPrintfA(szQuery, sizeof(szQuery),
                         "{CALL _GetOldTrijobData (%d, ?, ?, ?, ?, ?, ?, ?)}",
                         Trijob_GetCharID(pTrijob)) != S_OK)
    {
        BSAssertFail();
        return FALSE;
    }
    return Trijob_Assign(pstrQuery, szQuery);
}

BOOL AQ_Trijob::BuildInsertSafeTrade(std::string* pstrQuery, CDBRecord* pTrijob,
                                     const TRIJOB_JOB_DATA& data, CDBRecord* pSafeTrade)
{
    if (data.byValue == 1 && !pSafeTrade)
    {
        char szQuery[TRIJOB_SQL_SIZE];
        memset(szQuery, 0, sizeof(szQuery));
        if (StringCchPrintfA(szQuery, sizeof(szQuery),
                             "{?=CALL _InsertCharTrijobSafeTradeData (%d, %d, %d)}",
                             Trijob_GetCharID(pTrijob), 0, 0) == S_OK)
            return Trijob_Assign(pstrQuery, szQuery);
    }
    BSAssertFail();
    return FALSE;
}

BOOL AQ_Trijob::BuildDeleteSafeTrade(std::string* pstrQuery, CDBRecord* pTrijob,
                                     const TRIJOB_JOB_DATA& data, CDBRecord* pSafeTrade)
{
    if (data.byValue == 1 && pSafeTrade)
    {
        char szQuery[TRIJOB_SQL_SIZE];
        memset(szQuery, 0, sizeof(szQuery));
        if (StringCchPrintfA(szQuery, sizeof(szQuery),
                             "{?=CALL _DeleteCharTrijobSafeTradeData (%d)}",
                             Trijob_GetCharID(pTrijob)) == S_OK)
            return Trijob_Assign(pstrQuery, szQuery);
    }
    BSAssertFail();
    return FALSE;
}

// ---------------------------------------------------------------------------------------------

bool AQ_Trijob::Execute()
{
    if (!m_dwJID || !m_strQuery.size())
        return false;
    InterlockedIncrement(&g_lQueryCount);
    switch (m_byKind)
    {
    case TRIJOB_QUERY_OLD_INFO:
        return ExecQueryOldInfo();
    case TRIJOB_CAN_ASSIGN_NICKNAME:
    case TRIJOB_ASSIGN_NICKNAME:
        return ExecReturnValue();
    case TRIJOB_ADD_REWARD:
    case TRIJOB_DELETE_OLD_DATA:
        return ExecPlain();
    case TRIJOB_GET_OLD_DATA:
        return ExecGetOldData();
    case TRIJOB_INSERT_SAFE_TRADE:
        return ExecSafeTrade(0);
    case TRIJOB_DELETE_SAFE_TRADE:
        return ExecSafeTrade(1);
    default:
        return false;
    }
}

bool AQ_Trijob::ExecQueryOldInfo()
{
    DBParamList listParam;
    Trijob_PushOutput(&listParam, DBPARAM_INTEGER);
    Trijob_PushOutput(&listParam, DBPARAM_TINYINT);
    Trijob_PushOutput(&listParam, DBPARAM_INTEGER);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 1, m_strQuery.c_str(),
                                                  &listParam);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
        return false;
    }
    *(int*)&m_nResult = Trijob_PopOutput(&listParam).nValue;
    m_aOldJob[0].byValue = Trijob_PopOutput(&listParam).byValue;
    m_aOldJob[0].nValue = Trijob_PopOutput(&listParam).nValue;
    return true;
}

bool AQ_Trijob::ExecReturnValue()
{
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_Trijob::ExecPlain()
{
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 1, NULL);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_Trijob::ExecGetOldData()
{
    DBParamList listParam;
    Trijob_PushOutput(&listParam, DBPARAM_INTEGER);
    for (int i = 3; i; --i)
    {
        Trijob_PushOutput(&listParam, DBPARAM_TINYINT);
        Trijob_PushOutput(&listParam, DBPARAM_INTEGER);
    }
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 1, m_strQuery.c_str(),
                                                  &listParam);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
        return false;
    }
    *(int*)&m_nResult = Trijob_PopOutput(&listParam).nValue;
    if (*(int*)&m_nResult > 0)
    {
        for (int i = 0; i < 3; ++i)
        {
            m_aOldJob[i].byValue = Trijob_PopOutput(&listParam).byValue;
            m_aOldJob[i].nValue = Trijob_PopOutput(&listParam).nValue;
        }
    }
    return true;
}

bool AQ_Trijob::ExecSafeTrade(int nConn)
{
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), nConn,
                                                       m_strQuery.c_str(), 3, &m_nResult);
    if ((nResult & ~1) == 0)
        return *(int*)&m_nResult >= 0;
    LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

// ---------------------------------------------------------------------------------------------

bool AQ_Trijob::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_Trijob::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_Trijob::OnPost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_Trijob::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
