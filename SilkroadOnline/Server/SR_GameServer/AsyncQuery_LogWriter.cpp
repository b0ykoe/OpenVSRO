#include "SR_GameServer/AsyncQuery_LogWriter.h"

#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <strsafe.h>

#include "BSLib/DB/Database.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/GameExtern.h"

#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjChar.h"
#include "ServerFramework/ServerDataExtern.h"

namespace
{

// ---------------------------------------------------------------------------------------------
// The log records


// The statement buffer of every MakeQuery (0xC00 characters, StringCchPrintfA_wrap 0x425f70;
// a failure asserts and the truncated text is still used).
enum { LOG_QUERY_SIZE = 0xC00 };

void FormatLogQuery(std::string* pstrQuery, const char* pszFormat, ...)
{
    char szQuery[LOG_QUERY_SIZE];
    va_list args;
    va_start(args, pszFormat);
    if (StringCchVPrintfA(szQuery, LOG_QUERY_SIZE, pszFormat, args))
        BSAssertFail();
    va_end(args);
    pstrQuery->assign(szQuery, strlen(szQuery));
}

}  // namespace

void AQ_Base::InitOwner()
{
    Init(GetSingleton_CMainProcess()->GetMainTask());
}

AQ_JOB_POOL(AQ_AvatarSpecial);

AQ_AvatarSpecial::AQ_AvatarSpecial()
{
    m_nType = AQ_TYPE_AVATAR_SPECIAL;
    m_dwJID = 0;
}

AQ_AvatarSpecial::~AQ_AvatarSpecial()
{
}

void AQ_AvatarSpecial::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_strQuery.clear();
    m_dwJID = 0;
    m_byOp = 0;
    m_pItem = NULL;
}

bool AQ_AvatarSpecial::Execute()
{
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

void AQ_AvatarSpecial::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

BOOL AQ_AvatarSpecial::Init(DWORD dwJID, CDBRecord* pRecord, DWORD dw2C, CGItem* pItem)
{
    InitOwner();
    if (!BuildQuery(pRecord))
        return FALSE;
    m_dw2C = dw2C;
    m_byOp = 0x10;
    m_dwJID = dwJID;
    m_pItem = pItem;
    return TRUE;
}

BOOL AQ_AvatarSpecial::BuildQuery(CDBRecord* pRecord)
{
    m_strQuery.clear();
    if (!pRecord->BuildUpdate(m_strQuery, -1))
        return FALSE;
    return m_strQuery.size() != 0;
}

DWORD AQ_AvatarSpecial::GetItemRefObjID()
{
    if (!m_pItem)
        return 0;
    return GObj_Cast(m_pItem)->GetRefObjID();
}

__int64 AQ_AvatarSpecial::GetItemSerial()
{
    if (!m_pItem)
        return 0;
    return m_pItem->GetSerial();
}

AQ_JOB_POOL(AQ_LogWriter);

_LogChar::_LogChar()
{
    Reset();
}

void _LogChar::MakeQuery(std::string* pstrQuery)
{
    FormatLogQuery(pstrQuery, "{CALL _ADDLOGCHAR (%d,%u,%d,%d,'%s','%s')}", m_dwCharID, m_byOperation,
                   m_dwData1, m_dwData2, m_strPos.c_str(), m_strDesc.c_str());
}

void _LogChar::Reset()
{
    m_nKind = 0;
    m_dwCharID = 0;
    m_byOperation = 0;
    m_dwData1 = 0;
    m_dwData2 = 0;
    m_strPos.clear();
    m_strDesc.clear();
}

void _LogChar::Assign(const _LogChar& src)
{
    m_nKind = src.m_nKind;
    m_dwCharID = src.m_dwCharID;
    m_byOperation = src.m_byOperation;
    m_dwData1 = src.m_dwData1;
    m_dwData2 = src.m_dwData2;
    m_strPos.assign(src.m_strPos, 0, std::string::npos);
    m_strDesc.assign(src.m_strDesc, 0, std::string::npos);
}

_LogItem::_LogItem()
{
    Reset();
}

void _LogItem::MakeQuery(std::string* pstrQuery)
{
    // The original pushes the halves of the two 64-bit values one by one, which only fits %I64d
    // where an argument takes 4 bytes.
    __int64 nSerial = (__int64)((unsigned __int64)m_dwSerialHigh << 32 | m_dwSerialLow);
    __int64 nGold = (__int64)((unsigned __int64)m_dwGoldHigh << 32 | m_dwGoldLow);
    FormatLogQuery(pstrQuery,
                   "{CALL _ADDLOGITEM (%d,%d,%I64d,%d, %u,%u,%u,%u, '%s','%s', %I64d)}",
                   m_dwCharID, m_dwRefItemID, nSerial, m_dwData, m_abyStorageOpFromTo[0],
                   m_abyStorageOpFromTo[1], m_abyStorageOpFromTo[2], m_abyStorageOpFromTo[3],
                   m_strPos.c_str(), m_strDesc.c_str(), nGold);
}

void _LogItem::Reset()
{
    m_nKind = 1;
    m_dwCharID = 0;
    m_dwRefItemID = 0;
    m_abyStorageOpFromTo[0] = 0;
    m_abyStorageOpFromTo[1] = 0;
    m_abyStorageOpFromTo[2] = 0;
    m_abyStorageOpFromTo[3] = 0;
    m_dwData = 0;
    m_dwGoldLow = 0;
    m_dwGoldHigh = 0;
    m_dw64 = 0;
    m_n68 = 0;
    m_dw78 = 0xFF;
    m_strPos.clear();
    m_strDesc.clear();
    m_dwOwnerCharID = 0;
}

void _LogItem::Assign(const _LogItem& src)
{
    m_nKind = src.m_nKind;
    m_dwCharID = src.m_dwCharID;
    m_dwRefItemID = src.m_dwRefItemID;
    m_dwSerialLow = src.m_dwSerialLow;
    m_dwSerialHigh = src.m_dwSerialHigh;
    m_dwData = src.m_dwData;
    m_abyStorageOpFromTo[0] = src.m_abyStorageOpFromTo[0];
    m_abyStorageOpFromTo[1] = src.m_abyStorageOpFromTo[1];
    m_abyStorageOpFromTo[2] = src.m_abyStorageOpFromTo[2];
    m_abyStorageOpFromTo[3] = src.m_abyStorageOpFromTo[3];
    m_dwGoldLow = src.m_dwGoldLow;
    m_dwGoldHigh = src.m_dwGoldHigh;
    m_strPos.assign(src.m_strPos, 0, std::string::npos);
    m_strDesc.assign(src.m_strDesc, 0, std::string::npos);
    m_dwOwnerCharID = src.m_dwOwnerCharID;
    m_dw64 = src.m_dw64;
    m_n68 = src.m_n68;
    m_n70 = src.m_n70;
    m_dw78 = src.m_dw78;
}

_LogSiegeFortress::_LogSiegeFortress()
{
    Reset();
}

void _LogSiegeFortress::MakeQuery(std::string* pstrQuery)
{
    FormatLogQuery(pstrQuery, "{CALL _ADDLOGSIEGEFORTRESS (%d,%u,%d,%d,%d,'%s')}",
                   m_dwFortressID, m_byOperation, m_dw10, m_dw14, m_dw18, m_strDesc.c_str());
}

void _LogSiegeFortress::Reset()
{
    m_nKind = 4;
    m_dwFortressID = 0;
    m_byOperation = 0;
    m_dw10 = 0;
    m_dw14 = 0;
    m_dw18 = 0;
    m_strDesc.clear();
}

_LogServerEvent::_LogServerEvent()
{
    Reset();
}

void _LogServerEvent::MakeQuery(std::string* pstrQuery)
{
    FormatLogQuery(pstrQuery, "{CALL _AddLogServerEvent (%d,%d,'%s')}", m_dwEventID, m_byType,
                   m_strDesc.c_str());
}

void _LogServerEvent::Reset()
{
    m_nKind = 5;
    m_dwEventID = 0;
    m_byType = 0;
    m_strDesc.clear();
}

_LogSchedule::_LogSchedule()
{
    Reset();
}

void _LogSchedule::MakeQuery(std::string* pstrQuery)
{
    CDateTime now(_time32(NULL));
    FormatLogQuery(pstrQuery,
                   "{CALL _AddLogSchedule ('%s', %d, '%s', %d, '%s', "
                   "'%02d-%02d-%02d %02d:%02d:%02d')}",
                   m_strModule.c_str(), m_dwServerID, m_strDefine.c_str(), m_dwScheduleID, m_strState.c_str(),
                   now.GetYear(), now.GetMonth(), now.GetDay(), now.GetHour(), now.GetMinute(),
                   now.GetSecond());
}

void _LogSchedule::Reset()
{
    m_nKind = 6;
    m_strModule.clear();
    m_dwServerID = 0;
    m_strDefine.clear();
    m_dwScheduleID = 0;
    m_strState.clear();
}

void _LogSchedule::Assign(const _LogSchedule& src)
{
    m_nKind = src.m_nKind;
    m_strModule.assign(src.m_strModule, 0, std::string::npos);
    m_dwServerID = src.m_dwServerID;
    m_strDefine.assign(src.m_strDefine, 0, std::string::npos);
    m_dwScheduleID = src.m_dwScheduleID;
    m_strState.assign(src.m_strState, 0, std::string::npos);
}

// ---------------------------------------------------------------------------------------------
// AQ_LogWriter

AQ_LogWriter::AQ_LogWriter()
{
    m_pLog = NULL;
}

void AQ_LogWriter::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_LogChar.Reset();
    m_LogItem.Reset();
    m_LogServerEvent.Reset();
    m_pLog = NULL;
}

bool AQ_LogWriter::Execute()
{
    if (!m_pLog)
    {
        BSAssertFail();
        return false;
    }
    InterlockedIncrement(&g_lQueryCount);
    std::string strQuery;
    m_pLog->MakeQuery(&strQuery);
    int nKind = m_pLog->m_nKind;
    if (nKind == -1)
    {
        BSAssertFail();
        return false;
    }
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetLogSession(), nKind,
                                                       strQuery.c_str(), 1, NULL);
    return (nResult & ~1) == 0;
}

bool AQ_LogWriter::InitChar(const _LogChar& log)
{
    InitOwner();
    m_LogChar.Reset();
    m_LogChar.Assign(log);
    if (!m_LogChar.m_dwCharID)
        return false;
    m_pLog = &m_LogChar;
    return true;
}

bool AQ_LogWriter::InitItem(const _LogItem& log)
{
    InitOwner();
    m_LogItem.Reset();
    m_LogItem.Assign(log);
    if (!m_LogItem.m_dwCharID)
        return false;
    m_pLog = &m_LogItem;
    return true;
}

// The copy of the fortress record is inlined.
bool AQ_LogWriter::InitSiegeFortress(const _LogSiegeFortress& log)
{
    InitOwner();
    m_LogFortress.Reset();
    m_LogFortress.m_nKind = log.m_nKind;
    m_LogFortress.m_dwFortressID = log.m_dwFortressID;
    m_LogFortress.m_byOperation = log.m_byOperation;
    m_LogFortress.m_dw10 = log.m_dw10;
    m_LogFortress.m_dw14 = log.m_dw14;
    m_LogFortress.m_dw18 = log.m_dw18;
    m_LogFortress.m_strDesc.assign(log.m_strDesc, 0, std::string::npos);
    if (!m_LogFortress.m_dwFortressID)
        return false;
    m_pLog = &m_LogFortress;
    return true;
}

// The copy of the event record is inlined.
bool AQ_LogWriter::InitServerEvent(const _LogServerEvent& log)
{
    InitOwner();
    m_LogServerEvent.Reset();
    m_LogServerEvent.m_nKind = log.m_nKind;
    m_LogServerEvent.m_dwEventID = log.m_dwEventID;
    m_LogServerEvent.m_byType = log.m_byType;
    m_LogServerEvent.m_strDesc.assign(log.m_strDesc, 0, std::string::npos);
    if (!m_LogServerEvent.m_dwEventID)
        return false;
    m_pLog = &m_LogServerEvent;
    return true;
}

bool AQ_LogWriter::InitSchedule(const _LogSchedule& log)
{
    InitOwner();
    m_LogSchedule.Reset();
    m_LogSchedule.Assign(log);
    m_pLog = &m_LogSchedule;
    return true;
}
