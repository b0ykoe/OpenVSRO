#include "SR_GameServer/AsyncQuery_Siege.h"

#include "BSLib/DB/Database.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjPC.h"

#include <map>
#include <strsafe.h>
#include "SR_GameServer/GObjSiegeObject.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/SiegeFortressMgr.h"

AQ_JOB_POOL(AQ_Siege);

namespace
{

// The statement buffer of Init (0xC00 characters).
enum { SIEGE_SQL_SIZE = 0xC00 };

// The fortress objects and structs keep their record data after the "in use" byte.
inline const InstanceSiegeFortressObjectData& SiegeObjectData(void* pSubject)
{
    return *(const InstanceSiegeFortressObjectData*)&((SiegeFortressObject*)pSubject)->dwFortressID;
}

inline const InstanceSiegeFortressStructData& SiegeStructData(void* pSubject)
{
    return *(const InstanceSiegeFortressStructData*)&((SiegeFortressStruct*)pSubject)->dwFortressID;
}

// ITEM_FORGE_COLLECT: the return value (int), two BIGINT and one TINYINT outputs.
void Siege_PushCollectParams(DBParamList* pParams)
{
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_INTEGER;
    param.nIOType = SQL_PARAM_OUTPUT;
    pParams->push_back(param);
    param.llValue = 0;
    param.nType = DBPARAM_BIGINT;
    pParams->push_back(param);
    param.llValue = 0;
    pParams->push_back(param);
    param.byValue = 0;
    param.nType = DBPARAM_TINYINT;
    pParams->push_back(param);
}

// Kinds whose player is marked busy while the job runs (the jump table of vf09 / vf10).
bool Siege_HasPlayer(int nKind)
{
    switch (nKind)
    {
    case QUERY_SIEGE_TEMPORAL_OWNER:
    case QUERY_SIEGE_7:
    case QUERY_SIEGE_9:
    case QUERY_SIEGE_BATTLE_RECORD_ADD:
    case QUERY_SIEGE_24:
    case QUERY_SIEGE_BATTLE_RECORD_UPDATE:
    case QUERY_SIEGE_TEMP_FINISHED:
    case QUERY_SIEGE_FINISHED:
        return false;
    default:
        return true;
    }
}

} // namespace

// sub_456E20
CSiegeFortress* CSiegeFortressMgr::FindFortress(DWORD dwFortressID)
{
    return MapFindValue(m_mapFortress, dwFortressID);
}

AQ_Siege::AQ_Siege()
{
    m_nType = AQ_TYPE_SIEGE;
    m_nKind = QUERY_SIEGE_NONE;
    m_nResult = 0;
    m_dw34 = 0;
    m_dwFortressID = 0;
    m_dwJID = 0;
    m_dwCharID = 0;
    m_pSubject = NULL;
    m_nValue = 0;
    m_nOut2 = 0;
    m_nOut3 = 0;
    m_wValue = 0;
    m_byOut4 = 0;
}

void AQ_Siege::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwFortressID = 0;
    m_pSubject = NULL;
    m_dwJID = 0;
    m_nResult = 0;
    m_dw34 = 0;
    m_nValue = 0;
    m_nOut2 = 0;
    m_nOut3 = 0;
    m_wValue = 0;
    m_byOut4 = 0;
    m_nKind = -1;
    m_strQuery.clear();
}

BOOL AQ_Siege::Init(void* pSubject, CGObjPC* pPC, int nKind, DWORD dwFortressID,
                    __int64 nValue, WORD wValue)
{
    char szSql[SIEGE_SQL_SIZE];
    BOOL bOk;

    InitOwner();
    m_nKind = nKind;
    m_dwFortressID = dwFortressID;
    m_pSubject = pSubject;
    m_dwJID = pPC ? GObj_Cast(pPC)->GetJID() : 0;
    m_dwCharID = pPC ? pPC->GetCharID() : 0;
    m_nValue = nValue;
    m_wValue = wValue;
    m_byOut4 = 0;
    if (!m_strQuery.empty())
        m_strQuery.clear();

    switch (m_nKind)
    {
    case QUERY_SIEGE_TAX_RATIO:
    case QUERY_SIEGE_TAX_COLLECT:
    case QUERY_SIEGE_HIRED_NPC:
        if (!pPC)
            BSAssertFail();
        bOk = ((CSiegeFortress*)pSubject)->BuildQuery(m_nKind, m_nValue, pPC, &m_strQuery);
        break;
    case QUERY_SIEGE_TAX_ACCUMULATE:
    case QUERY_SIEGE_TEMPORAL_OWNER:
        bOk = ((CSiegeFortress*)pSubject)->BuildQuery(m_nKind, m_nValue, pPC, &m_strQuery);
        break;
    case QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION:
        bOk = ((CSiegeFortress*)pSubject)->BuildQuery(QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION, m_nValue,
                                       NULL, &m_strQuery);
        break;
    case QUERY_SIEGE_6:
    case QUERY_SIEGE_7:
    case QUERY_SIEGE_8:
        bOk = ((CSiegeFortress*)pSubject)->BuildQuery(m_nKind, m_nValue, pPC, &m_strQuery);
        break;
    case QUERY_SIEGE_9:
        bOk = ((CSiegeFortress*)pSubject)->BuildQuery(QUERY_SIEGE_9, 0, NULL, &m_strQuery);
        break;
    case QUERY_SIEGE_REQUEST_ADD:
        if (!pPC)
            BSAssertFail();
        bOk = ((SiegeFortressRequest*)pSubject)->BuildAdd(&m_strQuery, pPC->GetCharID());
        break;
    case QUERY_SIEGE_REQUEST_REMOVE:
        bOk = ((SiegeFortressRequest*)pSubject)->BuildRemove(&m_strQuery);
        break;
    case QUERY_SIEGE_ITEM_FORGE_ADD:
        bOk = ((SiegeFortressItemForge*)pSubject)->BuildAdd(&m_strQuery);
        break;
    case QUERY_SIEGE_ITEM_FORGE_REMOVE:
        bOk = ((SiegeFortressItemForge*)pSubject)->BuildRemove(&m_strQuery);
        break;
    case QUERY_SIEGE_ITEM_FORGE_UPDATE:
    case QUERY_SIEGE_BATTLE_RECORD_UPDATE:
    case QUERY_SIEGE_STONE_STATE_UPDATE:
        bOk = ((SiegeFortressSubRecord*)pSubject)->BuildUpdate(&m_strQuery);
        break;
    case QUERY_SIEGE_ITEM_FORGE_COLLECT:
        bOk = ((SiegeFortressItemForge*)pSubject)->BuildCollect(&m_strQuery, m_dwCharID, m_wValue);
        break;
    case QUERY_SIEGE_OBJECT_ADD:
    {
        if (!pSubject)
            BSAssertFail();
        const InstanceSiegeFortressObjectData& obj = SiegeObjectData(pSubject);
        if (StringCchPrintfA(szSql, SIEGE_SQL_SIZE,
                             "{?=CALL _AddSiegeFortressObject(%d,%d,%d,%d,%d,%f,%f,%f,%f,%d)}",
                             obj.ID, obj.OwnerGuildID, obj.RefObjID, obj.HP, (WORD)obj.Region,
                             obj.PosX, obj.PosY, obj.PosZ, obj.Direction, obj.OwnerLevel))
        {
            BSAssertFail();
            return FALSE;
        }
        m_strQuery.assign(szSql);
        return TRUE;
    }
    case QUERY_SIEGE_OBJECT_REMOVE:
        bOk = ((CGObjSiegeObject*)pSubject)->BuildDeleteQuery(&m_strQuery);
        break;
    case QUERY_SIEGE_OBJECT_UPDATE:
        bOk = ((CGObjSiegeObject*)pSubject)->BuildUpdateQuery(&m_strQuery);
        break;
    case QUERY_SIEGE_STRUCT_ADD:
    case QUERY_SIEGE_STRUCT_UPGRADE:
    {
        if (!pSubject)
            BSAssertFail();
        const InstanceSiegeFortressStructData& st = SiegeStructData(pSubject);
        std::string strDate;
        GS_FormatTimestamp(&strDate, &st.MakeDate);
        HRESULT hr;
        if (m_nKind == QUERY_SIEGE_STRUCT_ADD)
            hr = StringCchPrintfA(szSql, SIEGE_SQL_SIZE,
                                  "{?=CALL _SiegeFortressStructInsert(%d,%d,%d,%d,%d,'%s',%d)}",
                                  st.FortressID, st.OwnerGuildID, st.RefEventStructID,
                                  st.RefObjID, st.HP, strDate.c_str(), (WORD)st.State);
        else
            hr = StringCchPrintfA(szSql, SIEGE_SQL_SIZE,
                                  "UPDATE _SiegeFortressStruct SET OwnerGuildID=%d,RefObjID=%d,"
                                  "HP=%d,State=%d, MakeDate='%s' WHERE RefEventStructID=%d",
                                  st.OwnerGuildID, st.RefObjID, st.HP, (WORD)st.State,
                                  strDate.c_str(), st.RefEventStructID);
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
        m_strQuery.assign(szSql);
        return TRUE;
    }
    case QUERY_SIEGE_STRUCT_UPDATE:
        bOk = ((CGObjSiegeStruct*)pSubject)->BuildUpdateQuery(&m_strQuery);
        break;
    case QUERY_SIEGE_STRUCT_REMOVE:
        bOk = ((CGObjSiegeStruct*)pSubject)->BuildDeleteQuery(&m_strQuery);
        break;
    case QUERY_SIEGE_BATTLE_RECORD_ADD:
        bOk = ((SiegeFortressBattleRecord*)pSubject)->BuildAdd(&m_strQuery);
        break;
    case QUERY_SIEGE_24:
        bOk = ((SiegeFortressBattleRecord*)pSubject)->BuildRemove(&m_strQuery);
        break;
    case QUERY_SIEGE_STONE_STATE_ADD:
        bOk = ((SiegeFortressStoneState*)pSubject)->BuildAdd(&m_strQuery);
        break;
    case QUERY_SIEGE_27:
        bOk = ((SiegeFortressStoneState*)pSubject)->BuildRemove(&m_strQuery);
        break;
    case QUERY_SIEGE_TEMP_FINISHED:
        bOk = ((CSiegeFortress*)pSubject)->BuildTempFinished(&m_strQuery);
        break;
    case QUERY_SIEGE_FINISHED:
        bOk = ((CSiegeFortress*)pSubject)->BuildFinished(&m_strQuery);
        break;
    default:
        BSAssertFail();
        return TRUE;
    }
    if (!bOk)
    {
        BSAssertFail();
        return FALSE;
    }
    return TRUE;
}

CGObjPC* AQ_Siege::GetPlayer()
{
    if (!m_dwJID)
        return NULL;
    return CGame::FindPCByJID(m_dwJID);
}

bool AQ_Siege::Execute()
{
    if (m_strQuery.empty())
        return false;
    switch (m_nKind)
    {
    case QUERY_SIEGE_TAX_ACCUMULATE:
    case QUERY_SIEGE_TEMPORAL_OWNER:
    case QUERY_SIEGE_MODIFY_GUILD_INTRODUCTION:
    case QUERY_SIEGE_7:
    case QUERY_SIEGE_9:
    case QUERY_SIEGE_REQUEST_REMOVE:
    case QUERY_SIEGE_ITEM_FORGE_ADD:
    case QUERY_SIEGE_ITEM_FORGE_REMOVE:
    case QUERY_SIEGE_ITEM_FORGE_UPDATE:
    case QUERY_SIEGE_OBJECT_REMOVE:
    case QUERY_SIEGE_OBJECT_UPDATE:
    case QUERY_SIEGE_STRUCT_UPDATE:
    case QUERY_SIEGE_STRUCT_REMOVE:
    case QUERY_SIEGE_STRUCT_UPGRADE:
    case QUERY_SIEGE_BATTLE_RECORD_ADD:
    case QUERY_SIEGE_24:
    case QUERY_SIEGE_BATTLE_RECORD_UPDATE:
    case QUERY_SIEGE_STONE_STATE_ADD:
    case QUERY_SIEGE_27:
    case QUERY_SIEGE_STONE_STATE_UPDATE:
    {
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                           m_strQuery.c_str(), 0, NULL);
        if ((nResult & ~1) == 0 || nResult == SQL_NO_DATA)
            return true;
        LogPrintf(0x2000001, "AQ_Siege::DB Query Error(%d): %s", nResult, m_strQuery.c_str());
        return false;
    }
    case QUERY_SIEGE_TAX_RATIO:
    case QUERY_SIEGE_TAX_COLLECT:
    case QUERY_SIEGE_HIRED_NPC:
    case QUERY_SIEGE_6:
    case QUERY_SIEGE_8:
    case QUERY_SIEGE_REQUEST_ADD:
    case QUERY_SIEGE_OBJECT_ADD:
    case QUERY_SIEGE_STRUCT_ADD:
    case QUERY_SIEGE_TEMP_FINISHED:
    case QUERY_SIEGE_FINISHED:
    {
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        int nResult = CDatabase::ExecDirectWithReturnValue(
            g_pShardDB->GetSession(), 0, m_strQuery.c_str(), 1 | DBEXEC_RETURN_INT, &m_nResult);
        if ((nResult & ~1) != 0 && nResult != SQL_NO_DATA)
        {
            LogPrintf(0x2000001, "AQ_Siege::DB Query Error(%d): %s", nResult,
                      m_strQuery.c_str());
            return false;
        }
        if (m_nResult >= 1)
            return true;
        LogPrintf(0x2000001,
                  "Failed to Siege AQ_Job[%d]. SP Return Value : %d. Func Return Value : %d. "
                  "Query : %s",
                  m_nKind, m_nResult, nResult, m_strQuery.c_str());
        return false;
    }
    case QUERY_SIEGE_ITEM_FORGE_COLLECT:
    {
        InterlockedIncrement(&g_lQueryCount);
        DBParamList params;
        Siege_PushCollectParams(&params);
        int nResult = CDatabase::ExecDirectWithParams(GetSingleton_CShardDB()->GetSession(), 0,
                                                      m_strQuery.c_str(), &params);
        if (nResult & ~1)
        {
            LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, m_strQuery.c_str());
            return false;
        }
        DBParamList::iterator it = params.begin();
        m_nResult = it->nValue;
        if (m_nResult < 1)
            return false;
        ++it;
        m_nOut2 = it->llValue;
        if (m_nOut2 <= 0)
            return false;
        ++it;
        m_nOut3 = it->llValue;
        ++it;
        m_byOut4 = it->byValue;
        return true;
    }
    default:
        BSAssertFail();
        return false;
    }
}

bool AQ_Siege::OnComplete()
{
    OnUnpost();
    if ((unsigned int)m_nKind > QUERY_SIEGE_FINISHED)
    {
        BSAssertFail();
        return false;
    }
    CSiegeFortress* pFortress = GetSingleton_CSiegeFortressMgr()->FindFortress(
                                                              m_dwFortressID);
    if (!pFortress)
    {
        BSAssertFail();
        return false;
    }
    pFortress->OnQueryDone(this, TRUE);
    return true;
}

bool AQ_Siege::OnFail()
{
    OnUnpost();
    if ((unsigned int)m_nKind > QUERY_SIEGE_FINISHED)
    {
        BSAssertFail();
        return false;
    }
    CSiegeFortress* pFortress = GetSingleton_CSiegeFortressMgr()->FindFortress(
                                                              m_dwFortressID);
    if (!pFortress)
    {
        BSAssertFail();
        return false;
    }
    pFortress->OnQueryDone(this, FALSE);
    return true;
}

void AQ_Siege::OnPost()
{
    if ((unsigned int)m_nKind > QUERY_SIEGE_FINISHED)
    {
        BSAssertFail();
        return;
    }
    if (!Siege_HasPlayer(m_nKind))
        return;
    CGObjPC* pPC = GetPlayer();
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_Siege::OnUnpost()
{
    if ((unsigned int)m_nKind > QUERY_SIEGE_FINISHED)
    {
        BSAssertFail();
        return;
    }
    if (!Siege_HasPlayer(m_nKind))
        return;
    CGObjPC* pPC = GetPlayer();
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
