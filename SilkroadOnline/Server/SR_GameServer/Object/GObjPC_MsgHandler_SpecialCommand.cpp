#include "SR_GameServer/Object/GObjPC_MsgHandler_SpecialCommand.h"

#include <list>
#include <string>
#include <string.h>
#include <strsafe.h>
#include <stdarg.h>

#include "BSLib/BSDebug.h"
#include "BSLib/DB/Database.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"
#include "BSNet/Session.h"
#include "ServerCommon/GameWorldCommon.h"   // sGameWorldCreateParam
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ReferenceData.h"     // RefObj_TypeIdIsClass0C
#include "ServerCommon/ShardDB.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/AsyncQuery.h"          // AQ_BrutalQuery
#include "SR_GameServer/ED_Job.h"
#include "SR_GameServer/EDA_ShowMsg.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObj.h"                // CGObjPC::GetPartyID
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjMob.h"             // GetSingleton_CEventDaemonMgr
#include "SR_GameServer/GEventDaemon.h"        // CEventDaemonMgr
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_COSManager.h"
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"        // CGuildManager::FindGuildByName
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/EventArg.h"

// GObjPC_GMCommand.cpp: the GM commands of a player (part 43, request 0x7010, answer 0xB010).
// The GM commands the shard manager passes on (0x780B) are CGame::OnGMCommand (GameGM.cpp).

// ED_Job.cpp: the jobs of the event daemon and their actions (part 44).

namespace
{

const WORD MSG_GM_COMMAND_ACK       = 0xB010;

// The GM command relayed to the shard manager: 0x7808 {0x7010, JID, command, ...}.
const WORD MSG_SHARD_GM_RELAY       = 0x7808;

const WORD GM_RELAY_KIND            = 0x7010;

const WORD MSG_SHARD_GM_34BB        = 0x34BB;

const WORD MSG_SHARD_GM_74B0        = 0x74B0;

const WORD MSG_SHARD_GM_74D0        = 0x74D0;

const WORD GM_ERROR_STATE           = 5;

const WORD GM_ERROR_MOVE            = 0x1402;

const WORD GM_ERROR_NOT_ALLOWED     = 0x1403;

const WORD GM_ERROR_NO_PLAYER       = 0x1404;

const WORD GM_ERROR_BODY_MODE       = 0x1405;

const WORD GM_ERROR_NO_GUILD        = 0x1406;

// The size of the log text of a command.
const size_t GM_LOG_SIZE            = 0x200;

// The 12-byte position of the commands 16 and 17 (sub_4240A0, CMsg::Read of 12 bytes).
struct GM_POS
{
    float   x;
    float   y;
    float   z;
};

const char* const GM_SOURCE_FILE =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\Object\\"
    "GObjPC_MsgHandler_SpecialCommand.cpp";

// How a command ends (the labels of sub_51DE90): the answer is sent, sent unless the command
// cleared bAnswer (else released), released, or the handler returns at once (no skip of the
// request, no log).
enum GM_END
{
    GM_END_SEND,
    GM_END_CHECK,
    GM_END_RELEASE,
    GM_END_ABORT,
};

// StringCchPrintfA_wrap (0x425F70): the result of StringCchPrintfA.
HRESULT GMFormat(char* pszDest, size_t cchDest, const char* pszFormat, ...)
{
    va_list args;
    va_start(args, pszFormat);
    HRESULT hr = StringCchVPrintfA(pszDest, cchDest, pszFormat, args);
    va_end(args);
    return hr;
}

void WriteResult(CMsg* pAck, BYTE byResult, WORD wValue)
{
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&wValue, 2);
}

// The command for a player of another game server: 0x7808 {0x7010, JID, command}; the caller
// adds the arguments and sends it.
CMsg* NewGMRelay(CGObjPC* pPC, WORD wCommand)
{
    CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
    pRelay->SetOpcode(MSG_SHARD_GM_RELAY);
    DWORD dwJID = pPC->GetJID();
    WORD wKind = GM_RELAY_KIND;
    pRelay->WriteBytes(&wKind, 2);
    pRelay->WriteBytes(&dwJID, 4);
    pRelay->WriteBytes(&wCommand, 2);
    return pRelay;
}

// The relay of a command with the name of a player who is not here.
void RelayGMCommandByName(CGObjPC* pPC, WORD wCommand, const std::string& strName)
{
    CMsg* pRelay = NewGMRelay(pPC, wCommand);
    *pRelay << strName.c_str();
    CMainProcess::SendToShardManager(pRelay);
}

// The player is moved to his own place again (after the quest statements of 27 .. 30).
void MoveToOwnPlace(CGObjPC* pPC)
{
    GOBJ_PLACE place = pPC->GetPlace();
    GOBJ_POSITION pos;
    pPC->MoveTo((DWORD*)pPC->GetWorldID(&pos), place.wRegionID, place.x, place.y, place.z, 2);
}

// The clamp of the item count to 1 .. nMax (CLAMP of the original, which logs a maximum below
// the minimum).
void LogClamp(int nMax, int nLine)
{
    NetEngineLog(0x2000001, "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                 1.0, (double)nMax, GM_SOURCE_FILE, nLine);
}

// sub_520D10 (reference object in eax): for a TypeID 1-2-1-2 monster one of the AI entries 2001
// .. 2004 (2004 for an even random value) of the reference data's map +0x238, else 0.
DWORD_PTR PickUniqueAI(const BYTE* pRefObj)
{
    if (!pRefObj)
        return 0;
    WORD wTypeID = ((const RefObjCommon*)pRefObj)->TypeID;
    if (!TypeID_Is1_2_1_2(&wTypeID))
        return 0;
    int nRandom = rand() % 2;
    int nIndex = nRandom == 0 ? 3 : rand() % 4;
    if (!g_pGameReferenceData)
        BSAssertFail();
    return (DWORD_PTR)g_pGameReferenceData->FindTactics(nIndex + 2001);
}

// sub_520D90 (flags in eax, reference object in esi): the low nibble of the spawn flags takes the
// rarity of the reference (+0x89) for rarity 3 / 8, or when the flags ask for 2, 3, 5, 6 or 8 ..
// 15.
void AdjustSpawnFlags(BYTE* pbyFlags, const BYTE* pRefObj)
{
    if (!pRefObj)
        return;
    BYTE byRarity = ((const RefObjCommon*)pRefObj)->Rarity;
    if (byRarity == 3 || byRarity == 8)
    {
        *pbyFlags &= 0x0F;
        *pbyFlags ^= (*pbyFlags ^ byRarity) & 0x0F;
    }
    else
    {
        BYTE byLow = *pbyFlags & 0x0F;
        if (byLow >= 2 && byLow != 7 && byLow != 4)
            *pbyFlags ^= (byRarity ^ *pbyFlags) & 0x0F;
    }
}

// sub_520A40 (request in eax; player, answer, command, log, size, kill pushed): the commands 6
// (SummonMonster) and 12 (ForceKillMob): {RefObjID, count (0: 1, at most 250), [flags]}: the
// monsters (TypeID 1-2-1 with bit 1) are spawned around the player at random angles; 12 kills
// each one at once.
void GMSummonMonster(CMsg* pMsg, CGObjPC* pPC, CMsg* pAck, WORD wCommand, char* pszLog,
                     const size_t* pcchLog, BYTE byKill)
{
    DWORD dwRefObjID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
    if (!byCount)
        byCount = 1;
    else if (byCount >= 0xFA)
        byCount = 0xFA;
    BYTE byFlags = 0;
    if (pMsg->m_wWritePos - pMsg->m_wReadPos)
        byFlags = pMsg->ReadForwardOnly<BYTE>() & 0x0F;
    if (!dwRefObjID)
    {
        WriteResult(pAck, 2, wCommand);
        return;
    }
    if (!g_pGameReferenceData)
        BSAssertFail();
    const BYTE* pRefObj = (const BYTE*)((CReferenceData*)(g_pGameReferenceData))->FindRefObj(dwRefObjID);
    WORD wTypeID;
    if (!pRefObj || ((wTypeID = ((const RefObjCommon*)pRefObj)->TypeID), (wTypeID & 2) == 0) ||
        (wTypeID & 0x1C) != 4 || (wTypeID & 0x60) != 0x40 ||
        (((const RefObjCommon*)pRefObj)->TypeID & 0x780) != 0x80)
    {
        WriteResult(pAck, 2, wCommand);
        return;
    }
    DWORD_PTR dwAI = PickUniqueAI(pRefObj);
    AdjustSpawnFlags(&byFlags, pRefObj);
    GOBJ_PLACE place = pPC->GetPlace();
    CGObjChar* pMob = NULL;
    for (int i = 0; i < (int)byCount; ++i)
    {
        float fAngle = (float)((double)rand() / 32767.0);
        fAngle = (float)(fAngle * 6.283185482025146 + 0.0);
        if (!g_pGameWorldMgr)
            BSAssertFail();
        CGameWorldMgr* pWorldMgr = g_pGameWorldMgr;
        GOBJ_POSITION pos;
        DWORD dwWorldLayer = *(const DWORD*)pPC->GetWorldID(&pos);
        pMob = (CGObjChar*)pWorldMgr->SpawnMonster(&place, dwWorldLayer, 0, pRefObj,
                                                   0, (INT_PTR)dwAI, fAngle, 0.0f, byFlags, 0, 0,
                                                   0.0f, 1);
        if (!pMob)
        {
            WriteResult(pAck, 2, wCommand);
            return;
        }
        if (byKill)
            pMob->TakeDamage((INT_PTR)pPC, pMob->GetMaxHP(), 0, 1, 0);
    }
    const char* pszCodeName = pMob->GetCodeName() ? pMob->GetCodeName() : NULL;
    WriteResult(pAck, 1, wCommand);
    const char* pszKind = byKill ? "ForceKillMob" : "SummonMonster";
    if (GMFormat(pszLog, *pcchLog, "%s : [%d of %s]", pszKind, byCount, pszCodeName))
        BSAssertFail();
}

// sub_520DE0 (__thiscall player; answer, command, log, size pushed): 14 Invisible (body mode
// 4), 15 Invincible (3) for the player and his COS; the mode again goes back to normal, the
// modes 1, 2, 5 and 6 refuse (0x1405).
void GMSetBodyMode(CGObjPC* pPC, CMsg* pAck, WORD wCommand, char* pszLog, const size_t* pcchLog)
{
    BYTE byCurrent = pPC->GetBodyMode();
    BYTE byMode;
    const char* pszMode;
    if (wCommand == 14)
    {
        byMode = 4;
        pszMode = "Invisible";
    }
    else
    {
        byMode = 3;
        pszMode = "Invincible";
    }
    std::string strMode(pszMode);
    if (byCurrent == byMode)
    {
        pPC->SetBodyMode(0, 0xFF, 0.0f, 0);
        pPC->m_COSManager.SetBodyModeAll(0);
        WriteResult(pAck, 1, wCommand);
        if (GMFormat(pszLog, *pcchLog, "%s: To Normal", strMode.c_str()))
            BSAssertFail();
    }
    else if (byCurrent == 1 || byCurrent == 2 || byCurrent == 5 || byCurrent == 6)
    {
        WriteResult(pAck, 2, GM_ERROR_BODY_MODE);
    }
    else
    {
        pPC->SetBodyMode(byMode, 0xFF, 0.0f, 0);
        pPC->m_COSManager.SetBodyModeAll(byMode);
        WriteResult(pAck, 1, wCommand);
        // The log names the previous mode first (the binary names the new mode twice,
        // "Invisible: To Invisible").
        const char* pszFrom = byCurrent == 3 ? "Invincible"
                            : byCurrent == 4 ? "Invisible" : "Normal";
        if (GMFormat(pszLog, *pcchLog, "%s: To %s", pszFrom, strMode.c_str()))
            BSAssertFail();
    }
}

// sub_521050 (request in ecx; answer, command, log, size pushed): 25 the character name of the
// player of the name in the second name map ("Who1"), 26 the nick name of the player of the name
// ("Who2", "##DONT_HAVE_NICKNAME##" without one): {1, command, the name}; {2, command, the
// name, 0x1404} without a player or with an empty character name.
void GMWho(CMsg* pMsg, CMsg* pAck, WORD wCommand, char* pszLog, const size_t* pcchLog)
{
    std::string strName;
    *pMsg >> strName;
    std::string strFound("");
    std::string strKind("");
    BOOL bFound = FALSE;
    if (wCommand == 25)
    {
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName2(strName.c_str());
        if (pTarget)
        {
            const char* pszName = pTarget->GetCharName();
            strFound.assign(pszName, strlen(pszName));
            strKind.assign("Who1", 4);
            bFound = TRUE;
        }
    }
    else
    {
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            const char* pszNick = pTarget->GetNickName();
            strFound.assign(pszNick, strlen(pszNick));
            if (strFound.empty())
                strFound.assign("##DONT_HAVE_NICKNAME##", 0x16);
            strKind.assign("Who2", 4);
            bFound = TRUE;
        }
    }
    if (bFound && !strFound.empty())
    {
        BYTE byOk = 1;
        pAck->WriteBytes(&byOk, 1);
        pAck->WriteBytes(&wCommand, 2);
        *pAck << strFound.c_str();
        if (GMFormat(pszLog, *pcchLog, "%s: %s", strKind.c_str(), strName.c_str()))
            BSAssertFail();
        return;
    }
    BYTE byFailed = 2;
    WORD wError = GM_ERROR_NO_PLAYER;
    pAck->WriteBytes(&byFailed, 1);
    pAck->WriteBytes(&wCommand, 2);
    *pAck << strName.c_str();
    pAck->WriteBytes(&wError, 2);
}

// sub_5209E0 (answer in edi; command, value pushed): the commands 42 / 43: 0x34BB {0 / 1} to the
// shard manager.
void GMSend34BB(CMsg* pAck, WORD wCommand, BYTE byValue)
{
    CMsg* pShard = g_pBSNet->AllocMsg(FALSE);
    pShard->SetOpcode(MSG_SHARD_GM_34BB);
    pShard->WriteBytes(&byValue, 1);
    CMainProcess::SendToShardManager(pShard);
    WriteResult(pAck, 1, wCommand);
}

// The output parameters of _GetNPCPosByCodename (sub_520890 / sub_5208E0 push them, sub_520930 /
// sub_520980 take them from the front).
void PushOutputParam(DBParamList* pParams, int nType)
{
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = nType;
    param.nIOType = SQL_PARAM_OUTPUT;
    pParams->push_back(param);
}

int PopIntParam(DBParamList* pParams)
{
    int nValue = pParams->front().nValue;
    pParams->pop_front();
    return nValue;
}

float PopFloatParam(DBParamList* pParams)
{
    float fValue = pParams->front().fValue;
    pParams->pop_front();
    return fValue;
}

// sub_520350 (request in ecx, answer in edx; player, command, answer flag pushed;
// CGObjPC::OnCommandMoveToNpc): the command 31 {code name}: the player moves to the NPC of the
// code name: an NPC of rarity 3 / 8 is looked up in the game (unknown here: the command goes to
// the shard manager, no answer), the others through _GetNPCPosByCodename (the code name goes into
// the SQL text with its quotes doubled; the original puts it in as it is). Not into a world whose
// reference has the BYTE +0x20 set ({2, command}). Always TRUE.
BOOL GMMoveToNPC(CMsg* pMsg, CMsg* pAck, CGObjPC* pPC, WORD wCommand, BOOL* pbAnswer)
{
    std::string strCodeName;
    *pMsg >> strCodeName;
    if (!pPC->GetCharName() || strCodeName.empty())
    {
        WriteResult(pAck, 2, wCommand);
        return TRUE;
    }
    float x = pPC->GetPlace().x;
    float y = pPC->GetPlace().y;
    float z = pPC->GetPlace().z;
    const BYTE* pRefObj;
    {
        std::string strKey(strCodeName.c_str());
        if (!g_pGameReferenceData)
            BSAssertFail();
        pRefObj = g_pGameReferenceData->FindObjByCodeName(strKey);
    }
    if (!pRefObj)
    {
        WriteResult(pAck, 2, wCommand);
        return TRUE;
    }
    WORD wWorldID;
    DWORD dwRegion;
    BYTE byRarity = ((const RefObjCommon*)pRefObj)->Rarity;
    if (byRarity == 3 || byRarity == 8)
    {
        CGObj* pNPC = GetSingleton_CGame()->FindObjectByCodeName(strCodeName);
        if (!pNPC)
        {
            RelayGMCommandByName(pPC, wCommand, strCodeName);
            *pbAnswer = FALSE;
            return TRUE;
        }
        GOBJ_PLACE place = pNPC->GetPlace();
        x = place.x;
        y = place.y;
        z = place.z;
        GOBJ_POSITION pos;
        wWorldID = pNPC->GetWorldID(&pos)->wGameWorldID;
        dwRegion = place.wRegionID;
    }
    else
    {
        std::string strSqlName;
        for (std::string::size_type i = 0; i < strCodeName.size(); ++i)
        {
            if (strCodeName[i] == '\'')
                strSqlName += '\'';
            strSqlName += strCodeName[i];
        }
        char szQuery[0xC00];
        if (GMFormat(szQuery, 0xC00, "{CALL _GetNPCPosByCodename ('%s', ?, ?, ?, ?, ? )}",
                     strSqlName.c_str()))
        {
            LogPrintf(0x2000000, "[%s] Query Statement copy Failed",
                      "CGObjPC::OnCommandMoveToNpc");
            WriteResult(pAck, 2, wCommand);
            return TRUE;
        }
        DBParamList params;
        PushOutputParam(&params, DBPARAM_INTEGER);
        PushOutputParam(&params, DBPARAM_INTEGER);
        PushOutputParam(&params, DBPARAM_REAL);
        PushOutputParam(&params, DBPARAM_REAL);
        PushOutputParam(&params, DBPARAM_REAL);
        int nResult = CDatabase::ExecDirectWithParams(GetSingleton_CShardDB()->GetSession(), 1,
                                                      szQuery, &params);
        if (nResult & ~1)
        {
            LogPrintf(0x2000000, "[%s] DB Query Error(%d): %s", "CGObjPC::OnCommandMoveToNpc",
                      nResult, szQuery);
            WriteResult(pAck, 2, wCommand);
            return TRUE;
        }
        wWorldID = (WORD)PopIntParam(&params);
        dwRegion = (DWORD)PopIntParam(&params);
        x = PopFloatParam(&params);
        y = PopFloatParam(&params);
        z = PopFloatParam(&params);
    }
    // The world is not tested for NULL.
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
    if (pWorld->GetRefRow()->Type)
    {
        WriteResult(pAck, 2, wCommand);
        return TRUE;
    }
    WriteResult(pAck, 1, wCommand);
    DWORD dwWorldKey = GameWorld_MakeKey(wWorldID, 1);
    pPC->MoveTo(&dwWorldKey, (WORD)dwRegion, x, y, z, 2);
    return TRUE;
}

// The quest statements of the commands 27 .. 30 for the player's own character.
struct GM_QUEST_COMMAND
{
    WORD        wCommand;
    const char* pszCall;
    BOOL        bWithQuest;
};

const GM_QUEST_COMMAND s_aQuestCommand[] =
{
    { 27, "{CALL _InsertQuestinCharByName ( '",     TRUE },
    { 28, "{CALL _ResetQuestByCharName ( '",        FALSE },
    { 29, "{CALL _InsertEndQuestinCharByName ( '",  TRUE },
    { 30, "{CALL _RemoveQuestByCharName ( '",       TRUE },
};

// The quest command: the statement for the character (and the quest name of the request) is
// posted, {1, command}, and the player is moved to his place again. Nothing without a name.
void GMQuestCommand(CGObjPC* pPC, CMsg* pMsg, CMsg* pAck, const GM_QUEST_COMMAND& command)
{
    std::string strQuest;
    std::string strQuery;
    if (command.bWithQuest)
        *pMsg >> strQuest;
    if (!pPC->GetCharName() || (command.bWithQuest && strQuest.empty()))
        return;
    strQuery.assign(command.pszCall);
    strQuery.append(pPC->GetCharName());
    if (command.bWithQuest)
    {
        strQuery.append("', '");
        strQuery.append(strQuest, 0, std::string::npos);
    }
    strQuery.append("' )}");
    AQ_BrutalQuery::Post(strQuery);
    WriteResult(pAck, 1, command.wCommand);
    MoveToOwnPlace(pPC);
}

// The item drop of the commands 7 (DropItem: {RefItemID, count}) and 38 (DropRentItem: {rent
// code, count}): an equipment item takes the count (at most 12) as its plus value.
BOOL GMDropItem(CGObjPC* pPC, const BYTE* pRefObj, BYTE byCount, BYTE* pbyPlus, void* pRent,
                BOOL bClampCount, int nClampLine)
{
    WORD wTypeID = ((const RefObjCommon*)pRefObj)->TypeID;
    BYTE byQuantity = byCount;
    *pbyPlus = 0;
    if (InstanceItem_IsTypeID(wTypeID, 1))
    {
        *pbyPlus = byCount;
        if (byCount >= 0x0C)
            *pbyPlus = 0x0C;
        if (bClampCount)
            byQuantity = 1;
    }
    else
    {
        BYTE byMaxStack = (BYTE)((const RefObjItem*)pRefObj)->MaxStack;
        if (byMaxStack < 1)
        {
            LogClamp(byMaxStack, nClampLine);
            if (bClampCount)
                byQuantity = 1;
        }
        else if (bClampCount && byQuantity < 1)
        {
            byQuantity = 1;
            bClampCount = FALSE;
        }
        if (bClampCount && byQuantity >= (BYTE)((const RefObjItem*)pRefObj)->MaxStack)
            byQuantity = (BYTE)((const RefObjItem*)pRefObj)->MaxStack;
    }
    const char* pszCodeName = ((const RefObjCommon*)pRefObj)->CodeName128.c_str();
    return pPC->ForceDropItem((DWORD_PTR)pszCodeName, byQuantity, 0, (DWORD_PTR)pbyPlus, 0, 1, 0,
                              (DWORD_PTR)pRent);
}

const DWORD ED_JOB_VERSION = 100;

}  // namespace

void CGObjPC::OnGMCommandReq(CMsg* pMsg)
{
    WORD wCommand = pMsg->ReadForwardOnly<WORD>();
    if (!vf397(wCommand))
    {
        SendError(MSG_GM_COMMAND_ACK, GM_ERROR_NOT_ALLOWED);
        pMsg->SkipRemaining();
        return;
    }
    size_t cchLog = GM_LOG_SIZE;
    char szLog[GM_LOG_SIZE];
    memset(szLog, 0, sizeof(szLog));
    BOOL bAnswer = TRUE;
    CMsg* pAck = AllocMsgForPeer(MSG_GM_COMMAND_ACK);
    GM_END nEnd = GM_END_SEND;

    switch (wCommand)
    {
    case 1:
    {
        // FindPlayer: the name; the region name and the position of the player.
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            BOOL bRegion;
            const std::string* pRegionName = pTarget->GetBlock128Name(&bRegion);
            if (!bRegion)
            {
                g_pBSNet->ReleaseMsg(pAck);
                return;
            }
            GOBJ_PLACE place = pTarget->GetPlace();
            const char* pszRegion = pRegionName->c_str();
            char szText[GM_LOG_SIZE];
            if (GMFormat(szText, GM_LOG_SIZE, "Pos of %s: %s (%.2f, %.2f, %.2f)",
                         pTarget->GetCharName(), pszRegion, (double)place.x, (double)place.y,
                         (double)place.z))
                BSAssertFail();
            WriteResult(pAck, 1, wCommand);
            *pAck << (const char*)szText;
            if (GMFormat(szLog, GM_LOG_SIZE, "FindPlayer: %s", szText))
                BSAssertFail();
        }
        else
        {
            RelayGMCommandByName(this, wCommand, strName);
            bAnswer = FALSE;
        }
        nEnd = GM_END_CHECK;
        break;
    }
    case 2:
        ReturnToTown(0);
        WriteResult(pAck, 1, wCommand);
        if (GMFormat(szLog, GM_LOG_SIZE, "MoveToTown: %s", GetCharName()))
            BSAssertFail();
        break;
    case 3:
    {
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            pTarget->ReturnToTown(0);
            WriteResult(pAck, 1, wCommand);
            if (GMFormat(szLog, GM_LOG_SIZE, "MoveTargetToTown: %s", pTarget->GetCharName()))
                BSAssertFail();
        }
        else
        {
            RelayGMCommandByName(this, wCommand, strName);
            bAnswer = FALSE;
        }
        nEnd = GM_END_CHECK;
        break;
    }
    case 4:
    {
        // ShowMeStatistics: the players of the game, the other characters, 0 items.
        DWORD dwPCs = (DWORD)GetSingleton_CGame()->m_mapPCByJID.size();
        DWORD dwNPCs = (DWORD)(CClassLink<CGObjChar>::ms_nCount - dwPCs);
        DWORD dwItems = 0;
        WriteResult(pAck, 1, wCommand);
        pAck->WriteBytes(&dwPCs, 4);
        pAck->WriteBytes(&dwNPCs, 4);
        pAck->WriteBytes(&dwItems, 4);
        if (GMFormat(szLog, GM_LOG_SIZE, "ShowMeStatistics: [PC: %d, NPC: %d, ItemOnGrd: %d",
                     dwPCs, dwNPCs, dwItems))
            BSAssertFail();
        break;
    }
    case 5:
    {
        // ShowMeCharData: nothing is written when the player is not here.
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            int nInt = (int)pTarget->GetParam(2);
            int nStr = (int)pTarget->GetParam(1);
            const char* pszName = strName.c_str();
            int nMaxMP = pTarget->GetMaxMP();
            int nCurMP = pTarget->GetCurMP();
            int nMaxHP = pTarget->GetMaxHP();
            int nCurHP = pTarget->GetCurHP();
            BYTE byLevel = pTarget->GetLevel();
            char szText[GM_LOG_SIZE];
            if (GMFormat(szText, GM_LOG_SIZE,
                         "Stat of %s >> Level: %d, Str: %d, Int: %d, HP: %d/%d MP: %d/%d",
                         pszName, byLevel, nStr, nInt, nCurHP, nMaxHP, nCurMP, nMaxMP))
                BSAssertFail();
            WriteResult(pAck, 1, wCommand);
            *pAck << (const char*)szText;
            if (GMFormat(szLog, GM_LOG_SIZE, "ShowMeCharData: %s", szText))
                BSAssertFail();
        }
        break;
    }
    case 6:
        GMSummonMonster(pMsg, this, pAck, wCommand, szLog, &cchLog, 0);
        break;
    case 7:
    {
        // DropItem: {RefItemID, count}.
        DWORD dwRefItemID = pMsg->ReadForwardOnly<DWORD>();
        BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
        const BYTE* pRefObj =
            (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(dwRefItemID);
        if (pRefObj)
        {
            WORD wTypeID = ((const RefObjCommon*)pRefObj)->TypeID;
            if (RefObj_TypeIdIsClass0C(wTypeID))
            {
                BYTE byPlus;
                GMDropItem(this, pRefObj, byCount, &byPlus, NULL, FALSE, 0x2A0);
            }
        }
        WriteResult(pAck, 1, wCommand);
        if (pRefObj)
            GMFormat(szLog, GM_LOG_SIZE, "DropItem: [%d of %s]", byCount,
                     ((const RefObjCommon*)pRefObj)->CodeName128.c_str());
        break;
    }
    case 8:
    {
        // MoveToPlayer: the GM moves to the player of the name.
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            GOBJ_PLACE place = pTarget->GetPlace();
            GOBJ_POSITION pos;
            if (MoveTo((DWORD*)pTarget->GetWorldID(&pos), place.wRegionID, place.x,
                            place.y, place.z, 2) == 1)
            {
                WriteResult(pAck, 1, wCommand);
                if (GMFormat(szLog, GM_LOG_SIZE, "MoveToPlayer: %s [%d, (%f, %f, %f)]",
                             pTarget->GetCharName(), place.wRegionID, (double)place.x,
                             (double)place.y, (double)place.z))
                    BSAssertFail();
            }
            else
            {
                WriteResult(pAck, 2, GM_ERROR_MOVE);
            }
        }
        else
        {
            RelayGMCommandByName(this, wCommand, strName);
            bAnswer = FALSE;
        }
        nEnd = GM_END_CHECK;
        break;
    }
    case 10:
    {
        // SetGameTime: the hour goes to the shard manager.
        BYTE byHour = pMsg->ReadForwardOnly<BYTE>();
        CMsg* pRelay = NewGMRelay(this, wCommand);
        pRelay->WriteBytes(&byHour, 1);
        CMainProcess::SendToShardManager(pRelay);
        if (GMFormat(szLog, GM_LOG_SIZE, "SetGameTime to %d", byHour))
            BSAssertFail();
        nEnd = GM_END_RELEASE;
        break;
    }
    case 12:
        GMSummonMonster(pMsg, this, pAck, wCommand, szLog, &cchLog, 1);
        break;
    case 13:
    {
        // BanPlayer: the player of the name is disconnected (reason 4).
        std::string strName;
        *pMsg >> strName;
        CGObjPC* pTarget = GetSingleton_CGame()->FindPCByName(strName.c_str());
        if (pTarget)
        {
            pTarget->Disconnect(4);
            WriteResult(pAck, 1, wCommand);
            if (GMFormat(szLog, GM_LOG_SIZE, "BanPlayer: %s", strName.c_str()))
                BSAssertFail();
        }
        else
        {
            WriteResult(pAck, 2, GM_ERROR_NO_PLAYER);
        }
        break;
    }
    case 14:
    case 15:
        GMSetBodyMode(this, pAck, wCommand, szLog, &cchLog);
        break;
    case 16:
    {
        // MoveTo: {region, position, world}.
        WORD wRegion;
        GM_POS pos;
        WORD wWorld;
        *pMsg >> wRegion;
        pMsg->Read(pos);
        *pMsg >> wWorld;
        // The original loads the whole DWORD of the world local into eax (its high WORD is never
        // written in this call); sub_5F85A0 takes the world in ax and reads only that WORD, so
        // passing the world ID is exact.
        if (!GetSingleton_CGameWorldMgr()->CanReturnTo(wWorld))
        {
            WriteResult(pAck, 2, GM_ERROR_MOVE);
            break;
        }
        DWORD dwWorldKey = GameWorld_MakeKey(wWorld, 1);
        if (MoveTo(&dwWorldKey, wRegion, pos.x, pos.y, pos.z, 2) == 1)
        {
            WriteResult(pAck, 1, wCommand);
            if (GMFormat(szLog, GM_LOG_SIZE, "MoveTo: [%d, (%f, %f, %f)]", wRegion,
                         (double)pos.x, (double)pos.y, (double)pos.z))
                BSAssertFail();
        }
        else
        {
            WriteResult(pAck, 2, GM_ERROR_MOVE);
        }
        break;
    }
    case 17:
    {
        // Recall User: {name (1 .. 19 characters), [region, position, world]}: the GM's place
        // (or the one of the request) goes to the shard manager.
        std::string strName;
        *pMsg >> strName;
        if (strName.size() && (WORD)strName.size() < 0x14)
        {
            GOBJ_PLACE place = GetPlace();
            DWORD dwWorldLayer = MAKELONG(1, 1);
            if (pMsg->m_wWritePos - pMsg->m_wReadPos)
            {
                *pMsg >> place.wRegionID;
                pMsg->Read(*(GM_POS*)&place.x);
                *pMsg >> *(WORD*)&dwWorldLayer;
            }
            else
            {
                GOBJ_POSITION pos;
                dwWorldLayer = *(const DWORD*)GetWorldID(&pos);
            }
            CMsg* pRelay = NewGMRelay(this, wCommand);
            *pRelay << strName.c_str();
            pRelay->WriteBytes(&place.wRegionID, 2);
            pRelay->WriteBytes(&place.x, 0x0C);
            pRelay->WriteBytes(&dwWorldLayer, 4);
            CMainProcess::SendToShardManager(pRelay);
        }
        if (GMFormat(szLog, GM_LOG_SIZE, "Recall User: %s", strName.c_str()))
            BSAssertFail();
        nEnd = GM_END_RELEASE;
        break;
    }
    case 18:
    {
        // Recall Guild: the guild of the name is recalled to the GM's place by the shard
        // manager.
        std::string strName;
        *pMsg >> strName;
        void* pGuild = GetSingleton_CGuildManager()->FindGuildByName(strName);
        if (pGuild)
        {
            bAnswer = FALSE;
            CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
            pRelay->SetOpcode(MSG_SHARD_GM_RELAY);
            DWORD dwGuildID = ((CGuildCommon*)(CGuild*)pGuild)->GetID();
            DWORD dwJID = GetJID();
            WORD wKind = GM_RELAY_KIND;
            pRelay->WriteBytes(&wKind, 2);
            pRelay->WriteBytes(&dwJID, 4);
            pRelay->WriteBytes(&wCommand, 2);
            pRelay->WriteBytes(&dwGuildID, 4);
            pRelay->WriteBytes(&GetPlace().wRegionID, 2);
            pRelay->WriteBytes(&GetPlace().x, 0x0C);
            CMainProcess::SendToShardManager(pRelay);
            if (GMFormat(szLog, GM_LOG_SIZE, "Recall Guild: %s", strName.c_str()))
                BSAssertFail();
        }
        else
        {
            WriteResult(pAck, 2, GM_ERROR_NO_GUILD);
        }
        nEnd = GM_END_CHECK;
        break;
    }
    case 19:
    {
        // {world, instance}: instance 0 creates an instance world of the GM, another one is
        // entered.
        WORD wWorld = pMsg->ReadForwardOnly<WORD>();
        WORD wInstance = pMsg->ReadForwardOnly<WORD>();
        sGameWorldCreateParam param;
        param.m_dw0 = GetJID();
        param.m_b12 = 1;
        *(DWORD*)&param.m_b4 = 2;
        DWORD dwKey = GameWorld_MakeKey(wWorld, wInstance);
        WORD wResult;
        if (!wInstance)
            wResult = GetSingleton_CGameWorldMgr()->CreateInstanceWorld(this, &dwKey,
                                                                        &param);
        else
            wResult = GetSingleton_CGameWorldMgr()->Sub5F7520(this, &dwKey);
        BYTE byResult = wResult == 1 ? 1 : 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wCommand, 2);
        break;
    }
    case 20:
    {
        // KillMob: {game ID, BYTE}: a monster dies at once (BYTE set) or takes its HP from the
        // GM.
        DWORD dwGameID = pMsg->ReadForwardOnly<DWORD>();
        CGObj* pObj = CGame::FindObjectByID(dwGameID);
        // An unknown object or one that is not a monster leaves the handler; the answer packet is
        // released (the binary leaks it).
        if (!pObj || !pObj->IsMonster())
        {
            if (pAck)
                g_pBSNet->ReleaseMsg(pAck);
            return;
        }
        CGObjChar* pMob = (CGObjChar*)pObj;
        WriteResult(pAck, 1, wCommand);
        std::string strCodeName(pMob->GetCodeName() ? pMob->GetCodeName() : "Unknown");
        if (pMsg->ReadForwardOnly<BYTE>())
            pMob->SetLifeState(3, 0xFF, 0.0f);
        else
            pMob->TakeDamage((INT_PTR)this, pMob->GetMaxHP(), 0, 1, 0);
        GMFormat(szLog, GM_LOG_SIZE, "KillMob: [%s]", strCodeName.c_str());
        break;
    }
    case 21:
    {
        // A job of the event daemon from the request.
        ED_Job* pJob = new ED_Job;
        BOOL bRegistered = FALSE;
        if (pJob->Read(pMsg))
        {
            GOBJ_POSITION pos;
            DWORD dwWorldLayer = *(const DWORD*)GetWorldID(&pos);
            bRegistered = GetSingleton_CEventDaemonMgr()->CheckEventJobValidityWrap(pJob,
                                                                                   dwWorldLayer);
        }
        if (bRegistered)
        {
            GMFormat(szLog, GM_LOG_SIZE, "EventDaemon Registered: [%s]", pJob->m_strName.c_str());
            WriteResult(pAck, 1, wCommand);
        }
        else
        {
            delete pJob;
            WriteResult(pAck, 2, wCommand);
        }
        break;
    }
    case 22:
    {
        std::string strName;
        *pMsg >> strName;
        GetSingleton_CEventDaemonMgr()->UnregisterJob(strName);
        GMFormat(szLog, GM_LOG_SIZE, "EventDaemon Unregistered: [%s]", strName.c_str());
        WriteResult(pAck, 1, wCommand);
        break;
    }
    case 25:
    case 26:
        GMWho(pMsg, pAck, wCommand, szLog, &cchLog);
        break;
    case 27:
    case 28:
    case 29:
    case 30:
        GMQuestCommand(this, pMsg, pAck, s_aQuestCommand[wCommand - 27]);
        break;
    case 31:
        if (!GMMoveToNPC(pMsg, pAck, this, wCommand, &bAnswer))
            return;
        nEnd = GM_END_CHECK;
        break;
    case 32:
    {
        // The jobs 10, 11, 12 and 21 of the siege fortress manager.
        BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
        WriteResult(pAck, RunSiegeGMJob(pMsg, byKind) ? 1 : 2, wCommand);
        break;
    }
    case 33:
    {
        BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
        CMsg* pRelay = NewGMRelay(this, wCommand);
        pRelay->WriteBytes(&byValue, 1);
        CMainProcess::SendToShardManager(pRelay);
        WriteResult(pAck, 1, wCommand);
        break;
    }
    case 38:
    {
        // DropRentItem: {rent code, count}: the item of the rent code (the hash map +0xB0C of
        // the reference data) is dropped with its rent data.
        std::string strRentCode;
        BYTE byCount = 0;
        *pMsg >> strRentCode;
        *pMsg >> byCount;
        DWORD* pRent = (DWORD*)GetSingleton_CGameReferenceData()->FindRentItem(strRentCode.c_str());
        if (!pRent)
        {
            WriteResult(pAck, 2, wCommand);
            break;
        }
        const BYTE* pRefObj =
            (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(*pRent);
        if (!pRefObj || !RefObj_TypeIdIsClass0C(((const RefObjCommon*)pRefObj)->TypeID))
        {
            WriteResult(pAck, 2, wCommand);
            break;
        }
        BYTE byPlus;
        if (!GMDropItem(this, pRefObj, byCount, &byPlus, pRent, TRUE, 0x416))
        {
            WriteResult(pAck, 2, wCommand);
            break;
        }
        WriteResult(pAck, 1, wCommand);
        GMFormat(szLog, GM_LOG_SIZE, "DropRentItem: [%s] [RentCode:%s]",
                 ((const RefObjCommon*)pRefObj)->CodeName128.c_str(), strRentCode.c_str());
        break;
    }
    case 42:
        GMSend34BB(pAck, wCommand, 0);
        break;
    case 43:
        GMSend34BB(pAck, wCommand, 1);
        break;
    case 48:
    {
        // 0x74B0 {3, DWORD of the BYTE} to the shard manager.
        BYTE byValue = 0;
        *pMsg >> byValue;
        DWORD dwValue = byValue;
        CMsg* pShard = g_pBSNet->AllocMsg(FALSE);
        pShard->SetOpcode(MSG_SHARD_GM_74B0);
        BYTE byKind = 3;
        pShard->WriteBytes(&byKind, 1);
        pShard->WriteBytes(&dwValue, 4);
        CMainProcess::SendToShardManager(pShard);
        WriteResult(pAck, 1, wCommand);
        break;
    }
    case 50:
    {
        // {kind, mode below 4, [BYTE for the kinds 6 / 7]}: 0x74D0 {3, kind, ...} to the shard
        // manager; kind 6 adds the party ID (mode 1), the guild ID (mode 2) or the MaxLevel.
        BYTE byKind;
        BYTE byMode;
        *pMsg >> byKind;
        *pMsg >> byMode;
        if (byMode >= 4)
        {
            pMsg->SkipRemaining();
            WriteResult(pAck, 2, wCommand);
            break;
        }
        CMsg* pShard = g_pBSNet->AllocMsg(FALSE);
        pShard->SetOpcode(MSG_SHARD_GM_74D0);
        BYTE byThree = 3;
        pShard->WriteBytes(&byThree, 1);
        pShard->WriteBytes(&byKind, 1);
        if (byKind == 6 || byKind == 7)
        {
            BYTE byValue;
            *pMsg >> byValue;
            DWORD dwJID = GetJID();
            pShard->WriteBytes(&dwJID, 4);
            pShard->WriteBytes(&byMode, 1);
            pShard->WriteBytes(&byValue, 1);
            if (byKind == 6)
            {
                if (byMode == 1)
                {
                    DWORD dwPartyID = GetPartyID();
                    pShard->WriteBytes(&dwPartyID, 4);
                }
                else if (byMode == 2)
                {
                    DWORD dwGuildID = GetGuildID();
                    pShard->WriteBytes(&dwGuildID, 4);
                }
                else
                {
                    BYTE byMaxLevel = GetMaxLevel();
                    pShard->WriteBytes(&byMaxLevel, 1);
                }
            }
        }
        else
        {
            pShard->WriteBytes(&byMode, 1);
        }
        pMsg->SkipRemaining();
        CMainProcess::SendToShardManager(pShard);
        WriteResult(pAck, 1, wCommand);
        break;
    }
    case 55:
    {
        // {name}: sub_5F9A20 of the game world manager with the GM's world and JID.
        std::string strName;
        *pMsg >> strName;
        GOBJ_POSITION pos;
        DWORD dwWorldLayer = *(const DWORD*)GetWorldID(&pos);
        CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
        BYTE byResult =
            pWorldMgr->RunTriggerByCodeName(&strName, dwWorldLayer, GetJID()) == 1 ? 1 : 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wCommand, 2);
        break;
    }
    default:
        SendError(MSG_GM_COMMAND_ACK, GM_ERROR_STATE);
        break;
    }

    if (nEnd == GM_END_CHECK && bAnswer)
        nEnd = GM_END_SEND;
    if (nEnd != GM_END_SEND)
    {
        if (!pAck)
            nEnd = GM_END_SEND;
        else
            g_pBSNet->ReleaseMsg(pAck);
    }
    if (nEnd == GM_END_SEND)
        SendMsgToPeer(pAck);
    pMsg->SkipRemaining();
    std::string strLog(szLog, strlen(szLog));
    LogGMCommand(&strLog);
}

ED_Job::~ED_Job()
{
    Clear();
}

BOOL ED_Job::Write(CMsg* pMsg, DWORD dwVersion)
{
    pMsg->WriteBytes(&dwVersion, 4);
    *pMsg << m_strName.c_str();
    pMsg->WriteBytes(&m_by20, 1);
    pMsg->WriteBytes(&m_dw24, 4);
    pMsg->WriteBytes(&m_dw28, 4);
    pMsg->WriteBytes(&m_dw2C, 4);
    if (m_vecAction.size() >= 0xFF)
        BSAssertFail();
    BYTE byCount = (BYTE)m_vecAction.size();
    pMsg->WriteBytes(&byCount, 1);
    for (unsigned int i = 0; (int)i < byCount; ++i)
    {
        ED_Action* pAction = m_vecAction[i];
        BYTE byType = (BYTE)pAction->m_nType;
        pMsg->WriteBytes(&byType, 1);
        if (!pAction->Write(pMsg))
            return FALSE;
    }
    return TRUE;
}

BOOL ED_Job::Read(CMsg* pMsg)
{
    DWORD dwVersion = 0;
    *pMsg >> dwVersion;
    if (dwVersion != ED_JOB_VERSION)
    {
        pMsg->m_wReadPos = pMsg->m_wWritePos;
        return FALSE;
    }

    *pMsg >> m_strName;
    *pMsg >> m_by20;
    *pMsg >> m_dw24;
    *pMsg >> m_dw28;
    *pMsg >> m_dw2C;
    if (!m_vecAction.empty())
        BSAssertFail();
    int nCount = pMsg->ReadForwardOnly<BYTE>();
    m_vecAction.resize(nCount);
    for (unsigned int i = 0; (int)i < nCount; ++i)
    {
        BYTE byType = pMsg->ReadForwardOnly<BYTE>();
        ED_Action* pAction;
        if (byType == ED_ACTION_SPAWN_GOBJ)
        {
            pAction = new EDA_SpawnGObj;
            pAction->m_nType = ED_ACTION_SPAWN_GOBJ;
        }
        else if (byType == ED_ACTION_SHOW_MSG)
        {
            pAction = new EDA_ShowMsg;
            pAction->m_nType = ED_ACTION_SHOW_MSG;
        }
        else
        {
            BSAssertFail();
            return FALSE;
        }

        if (!pAction->Read(pMsg))
        {
            pMsg->m_wReadPos = pMsg->m_wWritePos;
            EDA_Delete(pAction);
            Clear();
            return FALSE;
        }
        m_vecAction[i] = pAction;
    }
    return TRUE;
}
