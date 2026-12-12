#include "SR_GameServer/Guild.h"

#include "ServerCommon/ReferenceData.h"            // CStreamBuffer

#include <math.h>
#include <stdio.h>
#include <set>
#include <string>
#include <vector>

#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/TimeSpan.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/InstanceItem.h"         // CGObjPC::GetRecord
#include "SR_GameServer/FleaMarket.h"          // CGObj::SendToRegion
#include "SR_GameServer/Game.h"                // CGame::FindPCByName
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGuildManager
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameWorldExtern.h"     // CGame::FindPCByName
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GItemExpendable.h"     // CGObjPC::RegisterTimedJob
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/TJ_PremiumKeeper.h"
#include "SR_GameServer/TimedJobManager.h"
#include "SR_GameServer/TradeMgr.h"            // trs_wait_response::Post
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // CGObjPC::GetGuildID
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"        // CGuildManager::CheckAllianceInvite
#include "SR_GameServer/TriggeredActor.h"          // CFlagWorldManager::HasWorld
#include "SR_GameServer/EventArg.h"                // CGameWorldMgr::Sub5F6C90
#include "SR_GameServer/AsyncQuery.h"              // AQ_GuildQuery
#include "SR_GameServer/InstanceItem.h"            // GameDBJob_Post
#include "SR_GameServer/TradeMgr.h"                // trs_wait_response::Post
#include "NavMesh_new/RegionID.h"                  // RegionID::GetOffset
#include "SR_GameServer/Vote.h"

#include "BSLib/DB/Database.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"         // CDBObjectList_DetachAndClear
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/SiegeFortressMgr.h"   // CSiegeFortressMgr::FindFortressOfGuild
#include "SR_GameServer/GObjPCProvidedB.h"    // g_GuildDataBuffer
#include "SR_GameServer/PCClientConfig.h"     // g_PCDataStream
#include "SR_GameServer/AgentMsg.h"           // CAgentMsg (CGuild::BroadcastToLocalMember)
#include "SR_ShardManager/PackedDateTime.h"   // PackedDateTime_GetLocal (game server copy)
#include "SR_GameServer/SiegeFortressCommon.h"
#include "SR_GameServer/ZoeZoeRnd.h"             // CGCharSkillBlock::UseSkill (sub_61F580)

// GuildManagerMsg.cpp: the guild manager's answers to the shard manager's guild messages and
// the readers of the records they carry (Guild.h).

namespace
{

const WORD MSG_GUILD_B114_ACK           = 0xB114;

const WORD GUILD_ERROR_FAILED           = 2;

const WORD GUILD_ERROR_NO_GUILD         = 0x4C0D;

const WORD GUILD_ERROR_NO_BOOTY         = 0x4C45;

const WORD GUILD_ERROR_NOT_ENOUGH_GOLD  = 0x4C31;

const WORD GUILD_ERROR_NOT_ENOUGH_GP    = 0x4C32;

// The guild level-up costs (0xADE910: __int64 gold, 0xADE8EC: GP) by the current level; index 0
// is never read (the binary's tables overlap other data there).
const __int64 GUILD_LEVEL_UP_GOLD[5] = { 0, 3000000, 9000000, 15000000, 21000000 };

const int GUILD_LEVEL_UP_GP[5] = { 0, 5400, 50400, 135000, 378000 };

}  // namespace

template <WORD wOpcode>
void WaitResponse_SendFailure(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(wOpcode);
        BYTE byResult = 2;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&wError, 2);
        pPC->SendMsgToPeer(pMsg);
    }
}

// sub_5CCFB0 / sub_5CD260 / sub_5CD2D0 / sub_5CD340
template void WaitResponse_SendFailure<0xB256>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendFailure<0xB258>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendFailure<0xB259>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendFailure<0xB0FF>(trs_wait_response* pJob, WORD wError);

// sub_5CCB20, sub_5CCAF0, sub_5CCD30, sub_5CCD60, sub_5CCD90, sub_5CCDC0, sub_5CCDF0, sub_5CCE20
template void WaitResponse_SendError<0xB0F1>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendErrorByParam2<0xB0F2, 0xB0F4>(trs_wait_response* pJob,
                                                             WORD wError);

template void WaitResponse_SendError<0xB0FC>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB0FD>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB103>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB104>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB113>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB115>(trs_wait_response* pJob, WORD wError);

// sub_5CCC70, sub_5CCCA0, sub_5CCCD0, sub_5CCD00
template void WaitResponse_SendError<0xB0FA>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB0F9>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB0FB>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB110>(trs_wait_response* pJob, WORD wError);

// sub_5C5C90 (Guild.obj 0x5C3210 .. 0x5CFE30 in files.tsv). The binary destroys the name map
// (sub_5C5C40) before it clears g_pGuildManager, then runs the base destructor (sub_5D1750);
// nothing reads the pointer in between.
CGuildManager::~CGuildManager()
{
}

// sub_5CCC60 (error in eax, player in edx, opcode in ecx)
void CGuildManager::SendErrorIfOnline(CGObjPC* pPC, WORD wOpcode, WORD wError)
{
    if (pPC)
        pPC->SendError(wOpcode, wError);
}

// sub_5CCBD0 (kind in eax, job in ecx, error pushed): kind 1 finds the requester (+2C) and the
// target (+30) by JID, else by object ID. The failure is logged (operation 69) for the CharID of
// the first parameter, then the requester gets 0xB0F3 and the target 0xB0F8.
void CGuildManager::SendJoinFailed(DWORD dwKind, trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pRequester;
    CGObjPC* pTarget;
    if (dwKind == 1)
    {
        pRequester = CGame::FindPCByJID(pJob->m_dwRequester);
        pTarget = CGame::FindPCByJID(pJob->m_dwTarget);
    }
    else
    {
        pRequester = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwRequester);
        pTarget = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwTarget);
    }
    GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 69, wError, dwKind);
    if (pRequester)
        pRequester->SendError(0xB0F3, wError);
    SendErrorIfOnline(pTarget, 0xB0F8, wError);
}

// sub_5C8510 (__stdcall job, answer): the answer of the target (+30) to a guild question of the
// requester (+2C), both found by object ID. 5: the guild invitation (job 2), 6: the alliance
// invitation (job 11), 10: the guild war declaration (job 50; the gold of +50 is checked on both
// and taken from both when the job started). Every other query type is only asserted.
void CGuildManager::OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer)
{
    CGObjPC* pRequester = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwRequester);
    CGObjPC* pTarget = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwTarget);
    WORD wError = 2;
    switch (pJob->m_byQueryType)
    {
    case 5:
        if (!pRequester)
        {
            SendJoinFailed(0, pJob, 0x4C0E);
            return;
        }
        if (!pTarget)
        {
            SendJoinFailed(0, pJob, 3);
            return;
        }
        if (byAnswer != 1)
        {
            SendJoinFailed(0, pJob, 0x4C16);
            return;
        }
        if (SendGuildJobReq(0, pTarget, pRequester, 2, 0) != 1)
            SendJoinFailed(0, pJob, 2);
        return;

    case 6:
        if (pRequester && pTarget)
        {
            if (byAnswer == 1)
            {
                DWORD dwTargetID = (DWORD)pTarget->GetID64();
                if (SendGuildJobReq(pTarget->GetGuildID(), NULL, pRequester, 11, dwTargetID) != 1)
                    WaitResponse_SendError<0xB0FB>(pJob, 2);
                return;
            }
            wError = 0x4C2E;
        }
        WaitResponse_SendError<0xB0FB>(pJob, wError);
        return;

    case 10:
    {
        if (!pRequester)
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C0E);
            return;
        }
        if (!pTarget)
        {
            WaitResponse_SendError<0xB110>(pJob, 3);
            return;
        }
        // Both must be the masters of their guilds (the guild's master record +1C against the
        // 64-bit ID).
        // A player who left his guild while the question was open is no master either.
        CGuild* pRequesterGuild = pRequester->m_pGuildMember;
        CGuild* pTargetGuild = pTarget->m_pGuildMember;
        if (!pRequesterGuild
            || (__int64)(DWORD)pRequesterGuild->m_pMasterRecord->CharID != pRequester->GetID64())
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C1E);
            return;
        }
        if (!pTargetGuild
            || (__int64)(DWORD)pTargetGuild->m_pMasterRecord->CharID != pTarget->GetID64())
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C24);
            return;
        }
        if (byAnswer != 1)
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C16);
            return;
        }
        DWORD dwGold = pJob->m_GuildJob.m_dw08;
        if (pTarget->GetRecord()->RemainGold < (__int64)dwGold)
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C0C);
            return;
        }
        if (pRequester->GetRecord()->RemainGold < (__int64)dwGold)
        {
            WaitResponse_SendError<0xB110>(pJob, 0x4C43);
            return;
        }
        int nResult = SendGuildJobReq((DWORD_PTR)&pJob->m_GuildJob, pTarget, pRequester, 50, 0);
        if (nResult != 1)
        {
            WaitResponse_SendError<0xB110>(pJob, 2);
            return;
        }
        pRequester->OffsetGold(-(__int64)dwGold, 10, nResult, 0);
        pTarget->OffsetGold(-(__int64)pJob->m_GuildJob.m_dw08, 10, 1, 0);
        return;
    }

    default:
        BSAssertFail();
        return;
    }
}

namespace
{

// ---------------------------------------------------------------------------------------------
// CGuild

const WORD MSG_GUILD_NOTIFY             = 0x38F5;

const WORD MSG_VOTE_NOTIFY              = 0x3908;

// 0x30EF {0: at war / 1: no longer at war, guild ID} to the regions of the members.
const WORD MSG_GUILD_WAR_STATE_REGION   = 0x30EF;

// 0x3257 {1: guild / 2: alliance, ID, name(s), crest revision} to the regions of the members.
const WORD MSG_CREST_CHANGED_REGION     = 0x3257;

const WORD MSG_GUILD_ALLIANCE_INFO      = 0x3102;

const WORD MSG_GUILD_CHAT_LOCAL         = 0x3026;

const WORD MSG_SM_GUILD                 = 0x78FE;

const WORD MSG_GUILD_LEFT_REGION        = 0x3100;

const WORD MSG_GUILD_SIEGE_AUTH_REGION  = 0x3103;

// The 0x38F5 kinds.
const BYTE GUILD_NOTIFY_DISBANDED       = 1;

const BYTE GUILD_NOTIFY_MEMBER_JOINED   = 2;

const BYTE GUILD_NOTIFY_MEMBER_LEFT     = 3;

const BYTE GUILD_NOTIFY_GUILD_INFO      = 5;

const BYTE GUILD_NOTIFY_MEMBER_INFO     = 6;

const BYTE GUILD_NOTIFY_ALLY_JOINED     = 13;

const BYTE GUILD_NOTIFY_ALLIANCE_LEFT   = 18;

const BYTE GUILD_NOTIFY_MEMBER_LIST     = 22;

const BYTE GUILD_NOTIFY_HOSTILE_RENAMED = 35;

const BYTE GUILD_NOTIFY_ALLY_INFO       = 14;

// 0xCECF60: the agent message of the guild broadcasts.
CAgentMsg s_GuildAgentMsg;

// The member fields of the 0x38F5 member info / list (the guild info uses the GuildRecord
// masks).
const BYTE GUILD_MEMBER_CLASS           = 0x04;

const BYTE GUILD_MEMBER_DONATION        = 0x08;

const BYTE GUILD_MEMBER_PERMISSION      = 0x10;

const BYTE GUILD_MEMBER_NAME            = 0x20;

const BYTE GUILD_MEMBER_SIEGE_AUTHORITY = 0x40;

const BYTE GUILD_INFO_GATHERED_SP       = 0x08;

const BYTE GUILD_MASTER_CLASS           = 0;

const BYTE GUILD_MEMBER_CLASS_DEFAULT   = 10;

const DWORD GUILD_PERMISSION_LOCKABLE   = 4;

const size_t GUILD_MAX_LOCKABLE_MEMBERS = 12;

// The guild timed job of a member who left (kind 2): three days.
const DWORD GUILD_LEAVE_JOB_SECONDS     = 259200;

// The guild chest size by guild level (0xC6B5F0).
const int g_anGuildChestSize[6] = { 0, 0, 30, 60, 90, 120 };

// The player of an online member (+0x10; CUser* in the shared class).
inline CGObjPC* Member_PC(const GuildMember* pMember)
{
    return (CGObjPC*)pMember->m_pUser;
}

inline void Msg_WriteByte(CMsg* pMsg, BYTE byValue)
{
    pMsg->WriteBytes(&byValue, 1);
}

inline void Msg_WriteDword(CMsg* pMsg, DWORD dwValue)
{
    pMsg->WriteBytes(&dwValue, 4);
}

// 0x3103 {guild ID, member name, authority} to the region of the member's player.
void SendSiegeAuthorityToRegion(CGuild* pGuild, GuildMember* pMember, CGObjPC* pPC,
                                BYTE byAuthority)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_SIEGE_AUTH_REGION);
    Msg_WriteDword(pMsg, ((CGuildCommon*)pGuild)->GetID());
    *pMsg << pMember->GetCharName();
    Msg_WriteByte(pMsg, byAuthority);
    CGObj::SendToRegion((CGObjChar*)pPC, pMsg);
}

// ---------------------------------------------------------------------------------------------
// The alliance invitation check (0xB0FB)

const BYTE TRS_QUERY_ALLIANCE_INVITE    = 6;

const BYTE GUILD_LEVEL_FOR_ALLIANCE     = 2;

const BYTE GUILD_NOTIFY_PERMISSIONS     = 20;

const BYTE GUILD_NOTIFY_WAR_BEGUN       = 25;

const BYTE GUILD_NOTIFY_WAR_SURRENDERED = 26;

const BYTE GUILD_NOTIFY_WAR_WON         = 27;

const BYTE GUILD_NOTIFY_WAR_WON_RESULT  = 28;

const BYTE GUILD_NOTIFY_WAR_KILL        = 29;

const BYTE GUILD_NOTIFY_WAR_TIME_LEFT   = 31;

const BYTE GUILD_CHAT_ALLIANCE          = 11;

const BYTE ALLIANCE_CHANGE_DISBANDED    = 3;

// The instance tables of the records the messages carry.
const unsigned int TABLE_GUILD_MEMBER   = 0x0C;

const unsigned int TABLE_ALLIED_CLAN    = 0x0D;

const unsigned int TABLE_GUILD_WAR      = 0x0E;

const unsigned int TABLE_GP_HISTORY     = 0x0F;

// The packed local time (PackedDateTime.h) as a point in time.
CDateTime PackedDateTime_ToDateTime(DWORD dwPacked)
{
    return CDateTime((dwPacked & 0x3F) + 2000, (dwPacked >> 6) & 0xF, (dwPacked >> 10) & 0x1F,
                     (dwPacked >> 15) & 0x1F, (dwPacked >> 20) & 0x3F, dwPacked >> 26);
}

CDateTime Timestamp_ToDateTime(const TIMESTAMP_STRUCT& t)
{
    return CDateTime(t.year, t.month, t.day, t.hour, t.minute, t.second);
}

// A guild war message {kind, war ID, value} to the local members of a guild.
void SendWarValue(CGuild* pGuild, BYTE byKind, const DWORD* pdwWarID, const void* pValue)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, byKind);
    pMsg->WriteBytes(pdwWarID, 4);
    if (pValue)
        pMsg->WriteBytes(pValue, 4);
    pGuild->BroadcastToLocalMember(pMsg, 0);
}

// The other guild's name of 0x38F5 kind 29: an extra empty string before a name from the packet
// (see GS-1734), else the member's name.
void WriteWarKillName(CMsg* pMsg, const std::string& strUnused, const std::string& strName,
                      GuildMember* pMember)
{
    if (strName.size())
    {
        // BUG(GS-1734): the never read string goes first.
        *pMsg << strUnused.c_str();
        *pMsg << strName.c_str();
    }
    else
    {
        *pMsg << pMember->GetCharName();
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The readers

// sub_5CFC20
void CInstanceGuild::ReadFromMsg(BYTE byMask, CMsg* pMsg)
{
    if (byMask & 0x01)
        *pMsg >> ID;
    if (byMask & 0x02)
        *pMsg >> Name;
    if (byMask & 0x04)
        *pMsg >> Lvl;
    if (byMask & 0x08)
        *pMsg >> GatheredSP;
    if (byMask & 0x10)
    {
        *pMsg >> MasterCommentTitle;
        *pMsg >> MasterComment;
    }
    if (byMask & 0x20)
        *pMsg >> CurCrestRev;
    if (byMask & 0x40)
        *pMsg >> MercenaryAttr;
}

// sub_5CF940
void CInstanceGuildMember::ReadFromMsg(CMsg* pMsg)
{
    *pMsg >> CharID;
    *pMsg >> CharName;
    *pMsg >> MemberClass;
    *pMsg >> CharLevel;
    *pMsg >> GP_Donation;
    *pMsg >> Permission;
    *pMsg >> Contribution;
    *pMsg >> GuildWarKill;
    *pMsg >> GuildWarKilled;
    *pMsg >> Nickname;
    *pMsg >> RefObjID;
    *pMsg >> SiegeAuthority;
}

// sub_5CF600
void CInstanceGPHistory::ReadFromMsg(CMsg* pMsg)
{
    *pMsg >> ID;
    *pMsg >> GuildID;
    DWORD dwTime = 0;
    *pMsg >> dwTime;
    *pMsg >> CharName;
    *pMsg >> UsedGP;
    *pMsg >> Reason;
    CDateTime dt((__time32_t)dwTime);
    TIMESTAMP_STRUCT& t = UsedTime;
    t.year = (SQLSMALLINT)dt.GetYear();
    t.month = (SQLUSMALLINT)dt.GetMonth();
    t.day = (SQLUSMALLINT)dt.GetDay();
    t.hour = (SQLUSMALLINT)dt.GetHour();
    t.minute = (SQLUSMALLINT)dt.GetMinute();
    t.second = (SQLUSMALLINT)dt.GetSecond();
    t.fraction = 0;
}

// sub_5CF7D0
void CInstanceGuildWar::ReadFromMsg(CMsg* pMsg)
{
    *pMsg >> ID;
    DWORD dwPackedEnd = 0;
    *pMsg >> dwPackedEnd;
    *pMsg >> VictoryPointIndex;
    *pMsg >> LodgedGold;
    *pMsg >> Guild[0];
    *pMsg >> Guild[1];
    *pMsg >> PointGain[0];
    *pMsg >> PointGain[1];
    if (dwPackedEnd)
    {
        PackedDateTime_ToTimestamp(&WarEndTime, &dwPackedEnd);
        return;
    }
    TIMESTAMP_STRUCT& t = WarEndTime;
    t.second = 0;
    t.minute = 0;
    t.hour = 0;
    t.day = 0;
    t.month = 0;
    t.year = 0;
}

// sub_5CF8E0
TIMESTAMP_STRUCT* PackedDateTime_ToTimestamp(TIMESTAMP_STRUCT* pTime, const DWORD* pdwPacked)
{
    DWORD dwPacked = *pdwPacked;
    pTime->year = (SQLSMALLINT)((dwPacked & 0x3F) + 2000);
    pTime->month = (SQLUSMALLINT)((dwPacked >> 6) & 0xF);
    pTime->day = (SQLUSMALLINT)((dwPacked >> 10) & 0x1F);
    pTime->hour = (SQLUSMALLINT)((dwPacked >> 15) & 0x1F);
    pTime->minute = (SQLUSMALLINT)((dwPacked >> 20) & 0x3F);
    pTime->second = (SQLUSMALLINT)(dwPacked >> 26);
    pTime->fraction = 0;
    return pTime;
}

// sub_5CD020
void CGuildManager::LogGuildCrestRegisterFailed(trs_wait_response* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
    {
        std::string strGuild;
        pPC->GetGuildName(&strGuild);
        LogPrintf(0x1000000, "Failed to register guild crest for [%s] guild", strGuild.c_str());
    }
}

// sub_5CD100
void CGuildManager::LogGuildCrestUnregisterFailed(trs_wait_response* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
    {
        std::string strGuild;
        pPC->GetGuildName(&strGuild);
        LogPrintf(0x1000000, "Failed to unregister guild crest for [%s] guild",
                  strGuild.c_str());
    }
}

// ---------------------------------------------------------------------------------------------
// CGuildManager

// CGuildManager::vf01
BOOL CGuildManager::Load()
{
    return CGuildMgrCommon::Load();
}

// CGuildManager::vf03
BOOL CGuildManager::Reset()
{
    m_hashGuildByName.clear();
    if (!CGuildMgrCommon::Reset())
        exit(0);
    return 1;
}

// CGuildManager::vf04
CGuildCommon* CGuildManager::CreateGuild(CInstanceGuild* pRecord)
{
    if (!pRecord)
        return NULL;
    CGuild* pGuild = new CGuild;
    if (!pGuild->Initialize(pRecord))
    {
        delete pGuild;
        return NULL;
    }
    if (m_mapGuild.find((DWORD)pRecord->ID) != m_mapGuild.end())
        BSAssertFail();
    if (m_hashGuildByName.find(pRecord->Name) != m_hashGuildByName.end())
        BSAssertFail();
    m_mapGuild.insert(GuildMap::value_type((DWORD)pRecord->ID, pGuild));
    m_hashGuildByName.insert(GuildNameHashMap::value_type(pRecord->Name, pGuild));
    return pGuild;
}

// CGuildManager::vf05: the war count byte is read before and after the (unchecked) add.
BOOL CGuildManager::AddHostileGuilds(CInstanceGuildWar* pWar)
{
    if (!pWar)
    {
        BSAssertFail();
        return 0;
    }
    for (int i = 0; ; ++i)
    {
        CGuild* pGuild = FindGuild((DWORD)pWar->Guild[i]);
        if (!pGuild)
            return 0;
        BYTE byOldCount = pGuild->GetByte44();
        pGuild->AddHostileGuild(pWar);
        if (pGuild->GetByte44() == 1 && !byOldCount)
        {
            CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_WAR_STATE_REGION);
            BYTE byState = 0;
            DWORD dwGuildID = pGuild->GetID();
            pMsg->WriteBytes(&byState, 1);
            pMsg->WriteBytes(&dwGuildID, 4);
            pGuild->BroadcastToMemberRegions(pMsg);
        }
        if (i + 1 >= 2)
            return 1;
    }
}

// CGuildManager::vf06
BOOL CGuildManager::RemoveHostileGuilds(CInstanceGuildWar* pWar)
{
    for (int i = 0; ; ++i)
    {
        CGuild* pGuild = FindGuild((DWORD)pWar->Guild[i]);
        if (!pGuild || !pGuild->RemoveHostileGuild(pWar))
            return 0;
        if (!pGuild->GetByte44())
        {
            CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_WAR_STATE_REGION);
            BYTE byState = 1;
            DWORD dwGuildID = pGuild->GetID();
            pMsg->WriteBytes(&byState, 1);
            pMsg->WriteBytes(&dwGuildID, 4);
            pGuild->BroadcastToMemberRegions(pMsg);
        }
        if (i + 1 >= 2)
            return 1;
    }
}

// CGuildManager::vf07
WORD CGuildManager::OnCombatResult(CInstanceGuildWar* /*pWar*/, GuildMember* /*pKiller*/,
                                   GuildMember* /*pVictim*/, int /*nPoint*/,
                                   const std::string& /*strKillerName*/,
                                   const std::string& /*strVictimName*/)
{
    BSAssertFail();
    return 1;
}

// sub_5C9BD0
void CGuildManager::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 0:  OnGuildCreated(pMsg); break;
    case 1:  OnGuildDisbanded(pMsg); break;
    case 2:  OnMemberJoined(pMsg); break;
    case 3:  OnMemberLeft(pMsg); break;
    case 6:  OnMemberValueChanged(pMsg); break;
    case 7:  OnChat(pMsg); break;
    case 8:  OnDonateGP(pMsg); break;
    case 9:
    case 10: OnInfoChanged(pMsg); break;
    case 11: OnAllianceCreated(pMsg); break;
    case 13: OnAllianceGuildJoined(pMsg); break;
    case 18: OnAllianceChanged(pMsg); break;
    case 19: OnMasterChanged(pMsg); break;
    case 20: OnPermissionsChanged(pMsg); break;
    case 25: OnGuildWarBegun(pMsg); break;
    case 26: OnGuildWarSurrendered(pMsg); break;
    case 28: OnGuildWarWon(pMsg); break;
    case 29: OnGuildWarKill(pMsg); break;
    case 30: OnBootyPaid(pMsg); break;
    case 31: OnWarRemainingTimes(pMsg); break;
    case 32:
        if (Reset() == 1)
            LogPrintf(0, "Guild Information Reloaded!!");
        break;
    case 33: OnGuildRenamed(pMsg); break;
    case 34: OnMemberNameUpdated(pMsg); break;
    case 36: OnLockChanged(pMsg); break;
    case 37: OnMemberCharRenamed(pMsg); break;
    case 38:
    case 39: OnGuildCrestChanged(pMsg); break;
    case 40:
    case 41: OnAllianceCrestChanged(pMsg); break;
    case 43: OnMercenaryAttrChanged(pMsg); break;
    case 44: OnGatheredSPChanged(pMsg); break;
    case 46: OnSiegeAuthorityChanged(pMsg); break;
    case 47: OnSiegeAuthoritiesReset(pMsg); break;
    case 53: OnGPHistoryAdded(pMsg); break;
    case 54: OnGPHistoryPopped(pMsg); break;
    default:
        BSAssertFail();
        break;
    }
    pMsg->SkipRemaining();
}

// sub_5CC330
BOOL CGuildManager::OnGuildCrestChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    int nCrestRev;
    *pMsg >> dwGuildID;
    *pMsg >> nCrestRev;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
        return BSAssertFail();
    pGuild->SetCurCrestRev(nCrestRev);
    std::string strName;
    pGuild->GetName(strName);
    CMsg* pOut = GameMsg_Alloc(MSG_CREST_CHANGED_REGION);
    BYTE byKind = 1;
    pOut->WriteBytes(&byKind, 1);
    pOut->WriteBytes(&dwGuildID, 4);
    *pOut << strName.c_str();
    pOut->WriteBytes(&nCrestRev, 4);
    pGuild->BroadcastToMemberRegions(pOut);
    return 0;
}

// sub_5CC4B0
void CGuildManager::OnAllianceCrestChanged(CMsg* pMsg)
{
    DWORD dwAllianceID;
    int nCrestRev;
    *pMsg >> dwAllianceID;
    *pMsg >> nCrestRev;
    CAlliance* pAlliance = FindAlliance(dwAllianceID);
    if (!pAlliance)
    {
        BSAssertFail();
        return;
    }
    pAlliance->SetCurCrestRev(nCrestRev);
    CMsg* pOut = GameMsg_Alloc(MSG_CREST_CHANGED_REGION);
    BYTE byKind = 2;
    pOut->WriteBytes(&byKind, 1);
    pOut->WriteBytes(&dwAllianceID, 4);
    pAlliance->WriteGuildNames(pOut);
    pOut->WriteBytes(&nCrestRev, 4);
    pAlliance->BroadcastToMemberRegions(pOut);
}

// sub_5CA040
void CGuildManager::OnChat(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
        return;
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    std::string strName;
    std::string strText;
    *pMsg >> strName;
    *pMsg >> strText;
    if (byType == GUILD_CHAT_ALLIANCE)
    {
        CAlliance* pAlliance = FindAlliance(pGuild->GetAllianceIDChecked());
        if (!pAlliance)
            return;
        pAlliance->SendChatToLocal(GUILD_CHAT_ALLIANCE, strName, strText);
    }
    else
    {
        pGuild->SendChatToLocal(strText, strName, byType);
    }
}

// sub_5CA1B0
void CGuildManager::OnGuildDisbanded(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    GuildMap::iterator itGuild = m_mapGuild.find(dwGuildID);
    if (itGuild == m_mapGuild.end())
        return;
    CGuild* pGuild = static_cast<CGuild*>(itGuild->second);
    std::string strName;
    pGuild->GetName(strName);
    pGuild->OnDisbanded();
    GuildNameHashMap::iterator itName = m_hashGuildByName.find(strName);
    if (itName == m_hashGuildByName.end())
        BSAssertFail();
    if (itName != m_hashGuildByName.end())
        m_hashGuildByName.erase(itName);
    if (pGuild)
        delete pGuild;
    m_mapGuild.erase(itGuild);
}

// sub_5CA3F0
void CGuildManager::OnMemberJoined(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
        return;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_GUILD_MEMBER);
    CInstanceGuildMember* pRecord = (CInstanceGuildMember*)pTable->CreateRecord();
    pRecord->ReadFromMsg(pMsg);
    pGuild->AddMemberAndNotify(pRecord);
}

// sub_5CA480
void CGuildManager::OnMemberValueChanged(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->OnMemberValueChanged(pMsg);
}

// sub_5CA4B0
void CGuildManager::OnInfoChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    *pMsg >> dwGuildID;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->OnInfoChanged(pMsg);
}

// sub_5CA500
void CGuildManager::OnDonateGP(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwCharID;
    DWORD dwGP;
    *pMsg >> dwGuildID;
    *pMsg >> dwCharID;
    *pMsg >> dwGP;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->OnDonateGP((int)dwGP, dwCharID);
}

// sub_5CA5A0 (packet in eax, manager in ecx): alliance ID, the two guild IDs. The new record
// (table 0x0D) gets its slot 5 (InitData) and the ID.
void CGuildManager::OnAllianceCreated(CMsg* pMsg)
{
    DWORD dwAllianceID;
    DWORD dwGuildID1;
    DWORD dwGuildID2;
    *pMsg >> dwAllianceID;
    *pMsg >> dwGuildID1;
    *pMsg >> dwGuildID2;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_ALLIED_CLAN);
    if (!pTable)
    {
        BSAssertFail();
        return;
    }
    CInstanceAlliedClan* pRecord = (CInstanceAlliedClan*)pTable->CreateRecord();
    pRecord->InitData();
    pRecord->SetColumn(&InstanceAlliedClanData::ID, (int)dwAllianceID);
    CGuild* pGuild1 = FindGuild(dwGuildID1);
    CGuild* pGuild2 = FindGuild(dwGuildID2);
    if (!pGuild1 || !pGuild2)
    {
        BSAssertFail();
        pTable->FreeRecord(pRecord);
        return;
    }
    CAlliance* pAlliance = GetSingleton_CGuildManager()->AddAlliance(pRecord);
    if (!pAlliance)
    {
        BSAssertFail();
        pTable->FreeRecord(pRecord);
        return;
    }
    pAlliance->SetGuild(dwGuildID1, 0);
    pAlliance->SetGuild(dwGuildID2, 1);
    pGuild1->SetAlliance(pAlliance);
    pGuild2->SetAlliance(pAlliance);
}

// sub_5CA740 (packet in eax, manager pushed): alliance ID, guild ID, slot.
void CGuildManager::OnAllianceGuildJoined(CMsg* pMsg)
{
    DWORD dwAllianceID;
    DWORD dwGuildID;
    BYTE bySlot;
    *pMsg >> dwAllianceID;
    *pMsg >> dwGuildID;
    *pMsg >> bySlot;
    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(dwAllianceID);
    if (!pAlliance)
    {
        BSAssertFail();
        LogPrintf(0x1000000, "Alliance Update handling error!! alliance is not exists!! ID[%d]",
                  dwAllianceID);
        return;
    }
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        LogPrintf(0x1000000, "No Guild!! ID[%d]", dwGuildID);
        return;
    }
    pAlliance->SetGuild(dwGuildID, bySlot);
    pGuild->SetAlliance(pAlliance);
    pAlliance->NotifyGuildJoined(pGuild);
}

// sub_5CA850
BYTE CGuildManager::OnAllianceChanged(CMsg* pMsg)
{
    BYTE byKind;
    DWORD dwAllianceID;
    *pMsg >> byKind;
    *pMsg >> dwAllianceID;
    if (byKind == ALLIANCE_CHANGE_DISBANDED)
        return GetSingleton_CGuildManager()->DisbandAlliance(dwAllianceID);
    DWORD dwGuildID;
    *pMsg >> dwGuildID;
    GetSingleton_CGuildManager();
    return RemoveAllianceGuild(dwAllianceID, dwGuildID, byKind);
}

// sub_5CD3B0
BYTE CGuildManager::RemoveAllianceGuild(DWORD dwAllianceID, DWORD dwGuildID, BYTE byReason)
{
    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(dwAllianceID);
    if (!pAlliance)
    {
        BSAssertFail();
        return 0;
    }
    pAlliance->RemoveGuild(dwGuildID, byReason);
    return 1;
}

// sub_5CD400
BYTE CGuildManager::DisbandAlliance(DWORD dwAllianceID)
{
    CAlliance* pAlliance = FindAlliance(dwAllianceID);
    if (!pAlliance)
    {
        BSAssertFail();
        return 0;
    }
    pAlliance->Disband();
    RemoveAlliance(dwAllianceID);
    return 1;
}

// sub_5CA910
void CGuildManager::OnMasterChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwNewMasterID;
    DWORD dwOldMasterID;
    *pMsg >> dwGuildID;
    *pMsg >> dwNewMasterID;
    *pMsg >> dwOldMasterID;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
        return;
    pGuild->ChangeMaster(dwNewMasterID, dwOldMasterID);
    if (!pGuild->GetAllianceIDChecked())
        return;
    CAlliance* pAlliance =
        GetSingleton_CGuildManager()->FindAlliance(pGuild->GetAllianceIDChecked());
    if (pAlliance)
    {
        pAlliance->NotifyGuildInfo(pGuild, 4);
    }
    else
    {
        BSAssertFail();
        DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
        LogPrintf(0x2000001, "Ooops!! Alliance is invalid!!! GUILD[%d], ALLIANCE[%d]",
                  ((CGuildCommon*)pGuild)->GetID(), dwAllianceID);
    }
}

// sub_5CAA20
void CGuildManager::OnPermissionsChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    BYTE byCount;
    *pMsg >> dwGuildID;
    *pMsg >> byCount;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
        return;
    GuildValuePairVector vecChange(byCount);
    for (BYTE i = 0; i < byCount; ++i)
    {
        *pMsg >> vecChange[i].first;
        *pMsg >> vecChange[i].second;
    }
    pGuild->ApplyPermissions(vecChange);

    CMsg* pNotify = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pNotify, GUILD_NOTIFY_PERMISSIONS);
    pNotify->WriteBytes(&byCount, 1);
    for (GuildValuePairVector::iterator it = vecChange.begin(); it != vecChange.end(); ++it)
    {
        pNotify->WriteBytes(&it->first, 4);
        pNotify->WriteBytes(&it->second, 4);
    }
    pGuild->BroadcastToLocalMember(pNotify, 0);
}

// sub_5CAC40
void CGuildManager::OnGuildWarSurrendered(CMsg* pMsg)
{
    DWORD dwWarID;
    DWORD dwGuildID;
    *pMsg >> dwWarID;
    *pMsg >> dwGuildID;
    CInstanceGuildWar* pWar = FindGuildWar(dwWarID);
    if (!pWar)
    {
        BSAssertFail();
        return;
    }
    CGuild* pGuild = FindGuild(dwGuildID);
    DWORD dwOtherID = (DWORD)pWar->Guild[0];
    if (dwOtherID == dwGuildID)
        dwOtherID = (DWORD)pWar->Guild[1];
    CGuild* pOther = FindGuild(dwOtherID);
    if (!pOther || !pGuild)
    {
        BSAssertFail();
        return;
    }
    SendWarValue(pGuild, GUILD_NOTIFY_WAR_SURRENDERED, &dwWarID, NULL);
    SendWarValue(pOther, GUILD_NOTIFY_WAR_WON, &dwWarID, NULL);
    // Log 76 takes the war record and the surrendering guild's ID.
    DWORD dwMasterID = pGuild->m_pMasterRecord->CharID;
    GetSingleton_CLogBuilder()->LogCharByID(NULL, dwMasterID, 76, (DWORD_PTR)pWar,
                                            ((CGuildCommon*)pGuild)->GetID());
    dwMasterID = pOther->m_pMasterRecord->CharID;
    GetSingleton_CLogBuilder()->LogCharByID(NULL, dwMasterID, 76, (DWORD_PTR)pWar,
                                            ((CGuildCommon*)pGuild)->GetID());
}

// sub_5CADE0
void CGuildManager::OnGuildWarBegun(CMsg* pMsg)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_GUILD_WAR);
    CInstanceGuildWar* pWar = (CInstanceGuildWar*)pTable->CreateRecord();
    pWar->InitData();
    pWar->ReadFromMsg(pMsg);
    DWORD dwPackedNow = 0;
    *pMsg >> dwPackedNow;

    CGuild* pGuild1 = FindGuild(pWar->Guild[0]);
    CGuild* pGuild2 = FindGuild(pWar->Guild[1]);
    if (pGuild1 == pGuild2)
        BSAssertFail();
    if (!pGuild1 || !pGuild2)
    {
        BSAssertFail();
        pTable->FreeRecord(pWar);
        return;
    }
    if (!AddGuildWar(pWar))
    {
        BSAssertFail();
        LogPrintf(0x2000001, "OnGuildWarBegun can't AddGuildWar Failed!!! WARID[%d]", pWar->ID);
        pTable->FreeRecord(pWar);
        return;
    }

    CGObjPC* pMaster1 =
        GetSingleton_CGame()->FindPCByName(pGuild1->m_pMasterRecord->CharName.c_str());
    CGObjPC* pMaster2 =
        GetSingleton_CGame()->FindPCByName(pGuild2->m_pMasterRecord->CharName.c_str());
    std::string strName1;
    std::string strName2;
    pGuild1->GetName(strName1);
    pGuild2->GetName(strName2);

    int nSecondsLeft = 0x7FFFFFFF;
    const TIMESTAMP_STRUCT& tEnd = pWar->WarEndTime;
    if (tEnd.year || tEnd.month || tEnd.day)
    {
        CDateTime dtNow = PackedDateTime_ToDateTime(dwPackedNow);
        CDateTime dtEnd = Timestamp_ToDateTime(tEnd);
        nSecondsLeft = (dtEnd - dtNow).GetTotalSeconds();
    }

    CMsg* pNotify1 = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pNotify1, GUILD_NOTIFY_WAR_BEGUN);
    pWar->WriteToMsg(pNotify1, nSecondsLeft);
    *pNotify1 << strName2.c_str();
    pGuild1->BroadcastToLocalMember(pNotify1, 0);

    CMsg* pNotify2 = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pNotify2, GUILD_NOTIFY_WAR_BEGUN);
    pWar->WriteToMsg(pNotify2, nSecondsLeft);
    *pNotify2 << strName1.c_str();
    pGuild2->BroadcastToLocalMember(pNotify2, 0);

    // Log 75 takes the war record.
    if (pMaster1)
    {
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        pLog->LogCharByID(NULL, (DWORD)pMaster1->GetID64(), 75, (DWORD_PTR)pWar, 0);
    }
    if (pMaster2)
    {
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        pLog->LogCharByID(NULL, (DWORD)pMaster2->GetID64(), 75, (DWORD_PTR)pWar, 0);
    }
}

// sub_5CB430
void CGuildManager::OnGuildWarKill(CMsg* pMsg)
{
    std::string strKillerName;
    std::string strVictimName;
    std::string strUnused;
    DWORD dwWarID;
    int nPoint;
    DWORD dwKillerGuildID;
    DWORD dwKillerCharID;
    DWORD dwVictimGuildID;
    DWORD dwVictimCharID;
    *pMsg >> dwWarID;
    *pMsg >> nPoint;
    *pMsg >> dwKillerGuildID;
    *pMsg >> dwKillerCharID;
    *pMsg >> strKillerName;
    *pMsg >> dwVictimGuildID;
    *pMsg >> dwVictimCharID;
    *pMsg >> strVictimName;

    CInstanceGuildWar* pWar = FindGuildWar(dwWarID);
    if (!pWar)
    {
        BSAssertFail();
        return;
    }
    CGuild* pKillerGuild = FindGuild(dwKillerGuildID);
    CGuild* pVictimGuild = FindGuild(dwVictimGuildID);
    if (!pKillerGuild || !pVictimGuild)
    {
        BSAssertFail();
        return;
    }
    GuildMember* pKiller = pKillerGuild->FindMember(dwKillerCharID);
    GuildMember* pVictim = pVictimGuild->FindMember(dwVictimCharID);
    if (!pKiller || !pVictim)
    {
        BSAssertFail();
        return;
    }

    DWORD nSide = (pWar->Guild[0] != (int)dwKillerGuildID) ? 1 : 0;
    pWar->SetPointGain(nSide, nPoint + pWar->PointGain[nSide]);
    CInstanceGuildMember* pKillerRecord = pKiller->m_pRecord;
    pKillerRecord->SetColumn(&InstanceGuildMemberData::Contribution,
                             nPoint + pKillerRecord->Contribution);
    pKillerRecord->SetColumn(&InstanceGuildMemberData::GuildWarKill,
                             pKillerRecord->GuildWarKill + 1);
    CInstanceGuildMember* pVictimRecord = pVictim->m_pRecord;
    pVictimRecord->SetColumn(&InstanceGuildMemberData::GuildWarKilled,
                             pVictimRecord->GuildWarKilled + 1);

    CMsg* pKillerMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pKillerMsg, GUILD_NOTIFY_WAR_KILL);
    Msg_WriteByte(pKillerMsg, 1);
    pKillerMsg->WriteBytes(&dwWarID, 4);
    pKillerMsg->WriteBytes(&nPoint, 4);
    pKillerMsg->WriteBytes(&dwKillerCharID, 4);
    WriteWarKillName(pKillerMsg, strUnused, strVictimName, pVictim);
    pKillerGuild->BroadcastToLocalMember(pKillerMsg, 0);

    CMsg* pVictimMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pVictimMsg, GUILD_NOTIFY_WAR_KILL);
    Msg_WriteByte(pVictimMsg, 2);
    pVictimMsg->WriteBytes(&dwWarID, 4);
    pVictimMsg->WriteBytes(&nPoint, 4);
    pVictimMsg->WriteBytes(&dwVictimCharID, 4);
    WriteWarKillName(pVictimMsg, strUnused, strKillerName, pKiller);
    pVictimGuild->BroadcastToLocalMember(pVictimMsg, 0);
}

// sub_5CB9A0
void CGuildManager::OnBootyPaid(CMsg* pMsg)
{
    if (!GetSingleton_CShardDB()->GetTable(TABLE_GUILD_WAR))
    {
        BSAssertFail();
        return;
    }
    DWORD dwGuildID;
    DWORD dwAmount;
    *pMsg >> dwGuildID;
    *pMsg >> dwAmount;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    pGuild->SubBooty((int)dwAmount);
    GuildMember* pMaster = pGuild->FindMember(pGuild->m_pMasterRecord->CharID);
    CGObjPC* pPC = (CGObjPC*)pMaster->m_pUser;
    if (pPC)
        pPC->OffsetGold((__int64)dwAmount, 11, 1, 0);
}

// sub_5CBAB0
void CGuildManager::OnWarRemainingTimes(CMsg* pMsg)
{
    DWORD dwPackedNow = 0;
    *pMsg >> dwPackedNow;
    NotifyWarRemainingTimes(dwPackedNow);
}

// sub_5C7D10
void CGuildManager::NotifyWarRemainingTimes(DWORD dwPackedNow)
{
    CDateTime dtNow = PackedDateTime_ToDateTime(dwPackedNow);
    for (GuildWarMap::iterator it = m_mapGuildWar.begin(); it != m_mapGuildWar.end(); ++it)
    {
        CInstanceGuildWar* pWar = it->second;
        const TIMESTAMP_STRUCT& tEnd = pWar->WarEndTime;
        if (!tEnd.year && !tEnd.month && !tEnd.day && !tEnd.hour && !tEnd.minute &&
            !tEnd.second)
        {
            continue;
        }
        CDateTime dtEnd = Timestamp_ToDateTime(tEnd);
        int nSecondsLeft = (dtEnd - dtNow).GetTotalSeconds();
        if (nSecondsLeft <= 0)
            continue;
        CGuild* pGuild1 = FindGuild(pWar->Guild[0]);
        CGuild* pGuild2 = FindGuild(pWar->Guild[1]);
        if (!pGuild1 || !pGuild2)
            continue;
        const DWORD* pdwWarID = (const DWORD*)&pWar->ID;
        SendWarValue(pGuild1, GUILD_NOTIFY_WAR_TIME_LEFT, pdwWarID, &nSecondsLeft);
        SendWarValue(pGuild2, GUILD_NOTIFY_WAR_TIME_LEFT, pdwWarID, &nSecondsLeft);
    }
}

// sub_5CBFD0
void CGuildManager::OnLockChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwCharID;
    BYTE byKind;
    *pMsg >> dwGuildID;
    *pMsg >> dwCharID;
    *pMsg >> byKind;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->OnLockChanged(byKind, dwCharID);
    else
        BSAssertFail();
}

// sub_5CC590
void CGuildManager::OnMercenaryAttrChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    BYTE byAttr;
    DWORD dwGP;
    *pMsg >> dwGuildID;
    *pMsg >> byAttr;
    *pMsg >> dwGP;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->SetMercenaryAttr((int)dwGP, byAttr);
    else
        BSAssertFail();
}

// sub_5CC630
void CGuildManager::OnGatheredSPChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwGP;
    *pMsg >> dwGuildID;
    *pMsg >> dwGP;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->SetGatheredSP((int)dwGP);
    else
        BSAssertFail();
}

// sub_5CC6B0
void CGuildManager::OnSiegeAuthorityChanged(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwCharID;
    BYTE byAuthority;
    *pMsg >> dwGuildID;
    *pMsg >> dwCharID;
    *pMsg >> byAuthority;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->SetSiegeAuthority(dwCharID, byAuthority);
    else
        BSAssertFail();
}

// sub_5CC7A0
void CGuildManager::OnGPHistoryAdded(CMsg* pMsg)
{
    if (!pMsg || !pMsg->GetUnreadSize())
    {
        BSAssertFail();
        return;
    }
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_GP_HISTORY);
    CInstanceGPHistory* pRecord = dynamic_cast<CInstanceGPHistory*>(pTable->CreateRecord());
    if (pRecord)
    {
        pRecord->ReadFromMsg(pMsg);
        CGuild* pGuild = FindGuild(pRecord->GuildID);
        if (pGuild)
        {
            pGuild->AddGPHistory(pRecord, 1);
            return;
        }
        pTable->FreeRecord(pRecord);            // a guild that is not loaded here
    }
    BSAssertFail();
}

// sub_5CC750
void CGuildManager::OnSiegeAuthoritiesReset(CMsg* pMsg)
{
    DWORD dwGuildID;
    *pMsg >> dwGuildID;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->ResetSiegeAuthorities();
    else
        BSAssertFail();
}

// sub_5CC840
void CGuildManager::OnGPHistoryPopped(CMsg* pMsg)
{
    if (!pMsg)
    {
        BSAssertFail();
        return;
    }
    DWORD dwGuildID = 0;
    BYTE byCount = 0;
    *pMsg >> dwGuildID;
    *pMsg >> byCount;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->PopGPHistory(byCount);
}

// sub_5CA3B0
void CGuildManager::OnGuildCreated(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    CInstanceGuild* pRecord = LoadGuildById(dwGuildID);
    if (pRecord)
        CreateGuild(pRecord);
    else
        LogPrintf(0x2000001, "LoadGuild Data Failed!! GUILDID[%d]", dwGuildID);
}

// sub_5CA360
void CGuildManager::OnMemberLeft(CMsg* pMsg)
{
    DWORD dwGuildID = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwCharID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byReason = pMsg->ReadForwardOnly<BYTE>();
    CGuild* pGuild = FindGuild(dwGuildID);
    if (pGuild)
        pGuild->RemoveMember(dwCharID, byReason);
}

// sub_5CB1E0
void CGuildManager::OnGuildWarWon(CMsg* pMsg)
{
    DWORD dwWarID;
    DWORD dwWinnerID;
    *pMsg >> dwWarID;
    *pMsg >> dwWinnerID;
    CInstanceGuildWar* pWar = FindGuildWar(dwWarID);
    if (!pWar)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "GAME-SERVER HAS NO INFORMATION ABOUT GUILDWAR!![%d]", dwWarID);
        return;
    }
    CGuild* pWinner = FindGuild(dwWinnerID);
    if (!pWinner)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "WINNER GUILD IS NOT EXISTS!!! WARID[%d] GUILDID[%d]", dwWarID,
                  dwWinnerID);
        return;
    }
    pWinner->AddBooty(pWar->LodgedGold);
    std::string strWinnerName;
    pWinner->GetName(strWinnerName);
    for (int i = 0; i < 2; ++i)
    {
        CMsg* pNotify = GameMsg_Alloc(MSG_GUILD_NOTIFY);
        Msg_WriteByte(pNotify, GUILD_NOTIFY_WAR_WON_RESULT);
        pNotify->WriteBytes(&dwWarID, 4);
        pNotify->WriteBytes(&dwWinnerID, 4);
        CGuild* pGuild;
        if ((DWORD)pWar->Guild[i] == dwWinnerID)
            pGuild = pWinner;
        else
            pGuild = FindGuild(pWar->Guild[i]);
        if (pGuild)
        {
            pGuild->BroadcastToLocalMember(pNotify, 0);
            DWORD dwMasterID = pGuild->m_pMasterRecord->CharID;
            GetSingleton_CLogBuilder()->LogCharByID(NULL, dwMasterID, 77, (DWORD_PTR)pWar,
                                                    (DWORD_PTR)strWinnerName.c_str());
        }
        else
            g_pBSNet->ReleaseMsg(pNotify);      // a guild that is not loaded here
    }
    RemoveGuildWar(pWar);
}

// sub_5CBB00
void CGuildManager::OnGuildRenamed(CMsg* pMsg)
{
    DWORD dwGuildID;
    std::string strName;
    *pMsg >> dwGuildID;
    *pMsg >> strName;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    std::string strOldName;
    pGuild->GetName(strOldName);
    GuildNameHashMap::iterator it = m_hashGuildByName.find(strOldName);
    if (it == m_hashGuildByName.end())
        BSAssertFail();
    if (it != m_hashGuildByName.end())
        m_hashGuildByName.erase(it);
    m_hashGuildByName.insert(GuildNameHashMap::value_type(strName, pGuild));
    pGuild->Rename(strName);
}

// sub_5CBDD0
void CGuildManager::OnMemberNameUpdated(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwCharID;
    std::string strName;
    *pMsg >> dwGuildID;
    *pMsg >> dwCharID;
    *pMsg >> strName;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    pGuild->SetMemberName(dwCharID, strName);
}

// sub_5CC070
void CGuildManager::OnMemberCharRenamed(CMsg* pMsg)
{
    DWORD dwGuildID;
    DWORD dwCharID;
    std::string strName;
    *pMsg >> dwGuildID;
    *pMsg >> dwCharID;
    *pMsg >> strName;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    pGuild->SetMemberCharName(dwCharID, strName);
    GuildMember* pMember = pGuild->FindMember(dwCharID);
    if (!pMember)
        BSAssertFail();

    CMsg* pNotify = GameMsg_Alloc(0x3256);
    pNotify->WriteBytes(&dwGuildID, 4);
    *pNotify << pMember->GetCharName();
    *pNotify << strName.c_str();
    pGuild->BroadcastToLocalMember(pNotify, 0);
    CUser* pUser = pMember->m_pUser;
    if (pUser)
    {
        pNotify = GameMsg_Alloc(0x3256);
        pNotify->WriteBytes(&dwGuildID, 4);
        *pNotify << pMember->GetCharName();
        *pNotify << strName.c_str();
        CGObj::SendToRegion((CGObjChar*)pUser, pNotify);
    }
}

// ---------------------------------------------------------------------------------------------
// The guild and its record

BYTE CGuild::GetLevelChecked(CGuildCommon* pGuild)
{
    if (!pGuild->m_pRecord)
        return 0;
    return pGuild->m_pRecord->Lvl;
}

DWORD CGuild::GetAllianceIDChecked()
{
    const CInstanceGuild* pRecord = ((CGuildCommon*)this)->m_pRecord;
    if (!pRecord)
        return 0;
    return pRecord->Alliance;
}

DWORD GuildMember_GetGuildID(CGuildMemberGS* pMember)
{
    // The same function (sub_5E4390): the record pointer at +4, its ID at +0x18.
    return ((CGuildCommon*)(CGuild*)pMember)->GetID();
}

// sub_5D0F80
BOOL CGuild::HasPermission(DWORD dwCharID, CGuildCommon* pGuild, DWORD dwPermission)
{
    GuildMember* pMember = pGuild->FindMember(dwCharID);
    if (!pMember)
        return FALSE;
    CInstanceGuildMember* pRecord = pMember->m_pRecord;
    if (!pRecord)
    {
        BSAssertFail();
        return FALSE;
    }
    return (dwPermission & (DWORD)pRecord->Permission) == dwPermission;
}

// sub_5C36C0
void CGuild::SendChat(const std::string& strText, const std::string& strName, int nType)
{
    CGuildCommon* pGuild = this;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x78FE);
    BYTE byKind = 7;
    pMsg->WriteBytes(&byKind, 1);
    DWORD dwGuildID = ((CGuildCommon*)(CGuild*)pGuild)->GetID();
    BYTE byType = (BYTE)nType;
    pMsg->WriteBytes(&dwGuildID, 4);
    pMsg->WriteBytes(&byType, 1);
    *pMsg << strName.c_str();
    *pMsg << strText.c_str();
    CMainProcess::SendToShardManager(pMsg);
}

GuildMember* CGuild::FindMemberByName(const char* pszName, CGuildCommon* pGuild)
{
    if (!pszName || lstrlenA(pszName) < 2)
        return NULL;

    for (GuildMemberMap::iterator it = pGuild->m_mapMember.begin();
         it != pGuild->m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        const char* pszMember = pMember->m_pRecord->CharName.c_str();
        int nLen = lstrlenA(pszName);
        if (CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszMember,
                           lstrlenA(pszMember), pszName, nLen) == CSTR_EQUAL)
            return pMember;
    }
    return NULL;
}

DWORD* CGuild::GetMercenaryAttrCost(DWORD* pdwGP, BYTE byAttr, DWORD* pdwGold)
{
    switch (byAttr)
    {
    case 0:
        *pdwGold = 500000;
        *pdwGP = 10000;
        break;
    case 1:
    case 2:
    case 4:
    case 8:
    case 0x10:
        *pdwGold = 500000;
        *pdwGP = 50000;
        break;
    default:
        *pdwGold = 100000000;
        *pdwGP = 100000000;
        break;
    }
    return pdwGP;
}

// sub_5CFD30
void CInstanceGuildWar::WriteToMsg(CMsg* pMsg, DWORD dwSecondsLeft) const
{
    pMsg->WriteBytes(&ID, 4);
    pMsg->WriteBytes(&dwSecondsLeft, 4);
    pMsg->WriteBytes(&VictoryPointIndex, 1);
    pMsg->WriteBytes(&LodgedGold, 4);
    pMsg->WriteBytes(&Guild[0], 4);
    pMsg->WriteBytes(&Guild[1], 4);
    pMsg->WriteBytes(&PointGain[0], 4);
    pMsg->WriteBytes(&PointGain[1], 4);
}

// ---------------------------------------------------------------------------------------------
// The members

BOOL GuildMember::IsSiegeCommander()
{
    return GetSiegeAuthority() == 1;
}

BOOL GuildMember::IsSiegeDeputy()
{
    return GetSiegeAuthority() == 2;
}

BOOL GuildMember::IsSiegeAuthority4()
{
    return GetSiegeAuthority() == 4;
}

void CGObjPC::GuildSub5C6080()
{
    if (!this)
        return;
    CGuildCommon* pGuild = Guild();
    if (!pGuild)
        return;
    // Slot 224 (GetID64): its low DWORD is the CharID.
    GuildMember* pMember = pGuild->FindMember((DWORD)GetID64());
    if (pMember)
        pMember->m_pUser = NULL;
}

// ---------------------------------------------------------------------------------------------
// The guild manager

WORD CGuildManager::Sub5C72A0(CGObjPC* pPC)
{
    if (!pPC)
        return GUILD_ERROR_FAILED;
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return GUILD_ERROR_NO_GUILD;
    DWORD dwBooty = pGuild->m_pRecord->Booty;
    if (!dwBooty)
        return GUILD_ERROR_NO_BOOTY;

    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_GUILD_B114_ACK);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&dwBooty, 4);
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

void CGuildManager::LogCrestRegisterFailed(trs_wait_response* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
        LogPrintf(0x1000000, "Failed to register alliance crest by char [%s]",
                  pPC->GetCharName());
}

void CGuildManager::LogCrestUnregisterFailed(trs_wait_response* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
        LogPrintf(0x1000000, "Failed to unregister alliance crest by char [%s]",
                  pPC->GetCharName());
}

// sub_5C6240
WORD CGuild::CheckLevelUpCost(CGObjPC* pPC, BYTE byLevel)
{
    if (!pPC)
    {
        BSAssertFail();
        return GUILD_ERROR_FAILED;
    }
    __int64 nGold = pPC->GetRecord()->RemainGold;
    int nGP = pPC->Guild()->m_pRecord->GatheredSP;
    switch (byLevel)
    {
    case 1:
    case 2:
    case 3:
    case 4:
        if (nGold < GUILD_LEVEL_UP_GOLD[byLevel])
            return GUILD_ERROR_NOT_ENOUGH_GOLD;
        if (nGP < GUILD_LEVEL_UP_GP[byLevel])
            return GUILD_ERROR_NOT_ENOUGH_GP;
        break;
    default:
        BSAssertFail();
        break;
    }
    return 1;
}

// sub_5C34D0
BOOL CGuild::SendChatToLocal(const std::string& strText, const std::string& strName, BYTE byType)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_CHAT_LOCAL);
    pMsg->WriteBytes(&byType, 1);
    *pMsg << strName.c_str();
    *pMsg << strText.c_str();
    return BroadcastToLocalMember(pMsg, 0);
}

// sub_5C3540
void CGuild::OnMemberLevel(DWORD dwCharID, DWORD dwLevel)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SM_GUILD);
    Msg_WriteByte(pMsg, 6);
    Msg_WriteDword(pMsg, ((CGuildCommon*)this)->GetID());
    pMsg->WriteBytes(&dwCharID, 4);
    Msg_WriteByte(pMsg, 1);
    pMsg->WriteBytes(&dwLevel, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5C35E0
void CGuild::Recall(const Vector3* pPos, DWORD* pdwWorldRegion, WORD wRegionID)
{
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        const char* pszName = it->second->m_pRecord->CharName.c_str();
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(pszName);
        if (pPC)
            pPC->MoveTo(pdwWorldRegion, wRegionID, pPos->x, pPos->y, pPos->z, 2);
    }
}

// CGuild::vf05 (0x5C37A0): the base's guild data, the candidate count (BYTE) and per master vote
// candidate its CVote::Serialize. The count is the low byte of the vector size; the index is
// range checked against the full size.
void CGuild::Serialize(CByteStream* pStream, BYTE bFlag)
{
    CGuildCommon::Serialize(pStream, bFlag);
    BYTE byCount = (BYTE)m_vecCandidate.size();
    pStream->Write<BYTE>(byCount);
    for (BYTE i = 0; i < byCount; ++i)
        m_vecCandidate.at(i)->Serialize(pStream);
}

// CGuild::vf04 (0x5C3820): the same into a packet (CVote::WriteInfo).
void CGuild::WriteToMsg(CMsg* pMsg, BYTE bFlag)
{
    CGuildCommon::WriteToMsg(pMsg, bFlag);
    BYTE byCount = (BYTE)m_vecCandidate.size();
    pMsg->WriteBytes(&byCount, 1);
    for (BYTE i = 0; i < byCount; ++i)
        m_vecCandidate.at(i)->WriteInfo(pMsg);
}

// CGuild::vf08 (0x5C38A0): the hostile count (low byte of the map size), then per hostile entry
// the war (CInstanceGuildWar::WriteToMsg with the seconds until its end: 0x7FFFFFFF when all six
// fields of the end time are 0, negative values as 0) and the other guild's name. An unknown
// other guild gives a DWORD 0 instead of both. The name string is reused between the entries.
void CGuild::WriteHostileWars(CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_mapHostile.size();
    pMsg->WriteBytes(&byCount, 1);
    std::string strName;
    DWORD dwPackedNow = 0;
    PackedDateTime_GetLocal(&dwPackedNow);
    CDateTime dtNow = PackedDateTime_ToDateTime(dwPackedNow);

    for (GuildHostileMap::iterator it = m_mapHostile.begin(); it != m_mapHostile.end(); ++it)
    {
        CInstanceGuildWar* pWar = it->second.pWar;
        DWORD dwOtherID = pWar->Guild[0];
        if (dwOtherID == ((CGuildCommon*)this)->GetID())
            dwOtherID = pWar->Guild[1];
        CGuild* pOther = GetSingleton_CGuildManager()->FindGuild(dwOtherID);
        if (!pOther)
        {
            // BUG(GS-2590): only a DWORD 0 stands for the entry; the count includes it.
            DWORD dwZero = 0;
            pMsg->WriteBytes(&dwZero, 4);
            continue;
        }
        pOther->GetName(strName);
        const TIMESTAMP_STRUCT& tEnd = pWar->WarEndTime;
        int nSecondsLeft;
        if (tEnd.year || tEnd.month || tEnd.day || tEnd.hour || tEnd.minute || tEnd.second)
        {
            CDateTime dtEnd = Timestamp_ToDateTime(tEnd);
            nSecondsLeft = (dtEnd - dtNow).GetTotalSeconds();
            if (nSecondsLeft < 0)
                nSecondsLeft = 0;
        }
        else
        {
            nSecondsLeft = 0x7FFFFFFF;
        }
        pWar->WriteToMsg(pMsg, nSecondsLeft);
        *pMsg << strName.c_str();
    }
}

// CGuild::BroadcastToLocalMember (0x5C4260): the agent message 0xCECF60 collects the client of
// every online member (except the CharID); it is sent when there is at least one, then the
// packet is rewound and released. The release's result.
BOOL CGuild::BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptCharID)
{
    s_GuildAgentMsg.Reset();
    int nCount = 0;
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        CGObjPC* pPC = Member_PC(pMember);
        if (!pPC)
            continue;
        if (dwExceptCharID && pMember->GetCharID() == dwExceptCharID)
            continue;
        if (pPC->GetClientContext())
        {
            s_GuildAgentMsg.AddTargetClient(pPC->GetClientContext());
            ++nCount;
        }
        else
        {
            LogPrintf(0x2000001,
                      "CGuild::BroadcastToLocalMember() - Cant get client context from PC!!!");
        }
    }
    if (nCount > 0)
        s_GuildAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    return g_pBSNet->ReleaseMsg(pMsg);
}

// sub_5C4350: the copy loop works on the member map in order; the copy is sent through the
// player's region (CGObj::SendToRegion releases it).
BOOL CGuild::BroadcastToMemberRegions(CMsg* pMsg)
{
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        CGObjPC* pPC = Member_PC(it->second);
        if (!pPC)
            continue;
        CMsg* pCopy = g_pBSNet->AllocMsg(FALSE);
        pCopy->SetOpcode(pMsg->GetOpcode());
        pCopy->CopyPayloadFrom(pMsg, 0);
        CGObj::SendToRegion(pPC, pCopy);
    }
    return g_pBSNet->ReleaseMsg(pMsg);
}

// sub_5C4FA0
BOOL CGuild::OnVoteNotify(CVote* pVote, BYTE byKind, BYTE byFlag, DWORD dwValue)
{
    if (!pVote)
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(MSG_VOTE_NOTIFY);
    pMsg->WriteBytes(&byKind, 1);
    switch (byKind)
    {
    case 1:
        PushCandidate(pVote);
        pVote->WriteInfo(pMsg);
        return BroadcastToLocalMember(pMsg, 0);
    case 3:
        RemoveMasterCandidate(pVote->m_dwID);
        Msg_WriteDword(pMsg, pVote->m_dwID);
        pMsg->WriteBytes(&byFlag, 1);
        if (byFlag == 1)
            Msg_WriteDword(pMsg, dwValue);
        return BroadcastToLocalMember(pMsg, 0);
    case 5:
        Msg_WriteDword(pMsg, pVote->m_dwID);
        Msg_WriteDword(pMsg, pVote->m_dw14);
        return BroadcastToLocalMember(pMsg, 0);
    default:
        g_pBSNet->ReleaseMsg(pMsg);
        return BSAssertFail();
    }
}

// CGuild::vf09 (0x5C4490)
BOOL CGuild::NotifyAllyInfo(CGuildCommon* pAlly, BYTE byMask)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_ALLY_INFO);
    pMsg->WriteBytes(&byMask, 1);
    pAlly->WriteInfo(pMsg, byMask);
    return BroadcastToLocalMember(pMsg, 0);
}

// CGuild::vf10 (0x5C4DC0): the new master (when his permission has bit 0x10000000) gets 0x38F5
// {22, member count - 2, 0x10, (CharID, permission) of every other member} through his own
// player, unless there is an old master and at most two members. Fewer than two members assert
// and go on. eax: the send result, else what the binary leaves (the assert's result or the new
// master's record pointer).
INT_PTR CGuild::OnMasterChanged(GuildMember* pNewMaster, GuildMember* pOldMaster)
{
    if (!pNewMaster)
        return BSAssertFail();
    INT_PTR nResult = (INT_PTR)pNewMaster->m_pRecord;
    if (!(pNewMaster->m_pRecord->Permission & 0x10000000))
        return nResult;
    if (m_mapMember.size() < 2)
        nResult = BSAssertFail();
    if (pOldMaster && m_mapMember.size() <= 2)
        return nResult;
    CGObjPC* pPC = Member_PC(pNewMaster);
    if (!pPC)
        return nResult;

    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_GUILD_NOTIFY);
    BYTE byKind = GUILD_NOTIFY_MEMBER_LIST;
    BYTE byCount = (BYTE)(m_mapMember.size() - 2);
    BYTE byField = GUILD_MEMBER_PERMISSION;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byCount, 1);
    pMsg->WriteBytes(&byField, 1);
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        if (pMember == pNewMaster || pMember == pOldMaster)
            continue;
        DWORD dwCharID = pMember->GetCharID();
        pMsg->WriteBytes(&dwCharID, 4);
        pMsg->WriteBytes(&pMember->m_pRecord->Permission, 4);
    }
    return pPC->SendMsgToPeer(pMsg);
}

// sub_5C3D80
void CGuild::OnDisbanded()
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_DISBANDED);
    BroadcastToLocalMember(pMsg, 0);
    if ((BYTE)m_mapHostile.size())
        BSAssertFail();

    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        BOOL bMaster = pMember->IsMaster();
        pLog->LogCharByID(NULL, pMember->GetCharID(), 63, bMaster, 0);
        CGObjPC* pPC = Member_PC(pMember);
        if (pPC)
        {
            pPC->SetGuild(NULL);
            CMsg* pLeft = GameMsg_Alloc(MSG_GUILD_LEFT_REGION);
            Msg_WriteDword(pLeft, pPC->m_dwGameID);
            CGObj::SendToRegion((CGObjChar*)pPC, pLeft);
        }
    }
}

// sub_5C4070
void CGuild::AddMemberAndNotify(CInstanceGuildMember* pRecord)
{
    AddMember(1, pRecord, NULL);
    GuildMember* pMember = FindMember(pRecord->CharID);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_JOINED);
    pMember->WriteToMsg(pMsg);
    BroadcastToLocalMember(pMsg, pRecord->CharID);

    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(m_pRecord->Alliance);
    if (pAlliance)
        pAlliance->NotifyGuildInfo(this, 8);
}

// sub_5C4110
void CGuild::OnDonateGP(int nGP, DWORD dwCharID)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return;
    m_pRecord->SetColumn(&InstanceGuildData::GatheredSP, m_pRecord->GatheredSP + nGP);
    CInstanceGuildMember* pMemberRecord = pMember->m_pRecord;
    pMemberRecord->SetColumn(&InstanceGuildMemberData::GP_Donation,
                             pMemberRecord->GP_Donation + nGP);

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_GUILD_INFO);
    Msg_WriteByte(pMsg, GUILD_INFO_GATHERED_SP);
    pMsg->WriteBytes(&m_pRecord->GatheredSP, 4);
    BroadcastToLocalMember(pMsg, 0);

    CMsg* pMemberMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    DWORD dwDonation = pMember->m_pRecord->GP_Donation;
    Msg_WriteByte(pMemberMsg, GUILD_NOTIFY_MEMBER_INFO);
    pMemberMsg->WriteBytes(&dwCharID, 4);
    Msg_WriteByte(pMemberMsg, GUILD_MEMBER_DONATION);
    pMemberMsg->WriteBytes(&dwDonation, 4);
    BroadcastToLocalMember(pMemberMsg, 0);
}

// sub_5C44F0
void CGuild::NotifyAllyJoined(CGuild* pAlly)
{
    if (!pAlly)
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_ALLY_JOINED);
    pAlly->WriteInfo(pMsg, 0xFF);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C4550 (alliance in eax, guild in esi): the record is written without a check (the
// callers pass guilds with records).
void CGuild::SetAlliance(CAlliance* pAlliance)
{
    DBRecord_SetColumn(m_pRecord, CInstanceGuild::s_TableInfo, m_pRecord->Alliance,
                       pAlliance->m_pRecord->ID, 4);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_ALLIANCE_INFO);
    pAlliance->WriteToMsg(pMsg);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C45B0
void CGuild::OnAllianceGuildRemoved(DWORD dwGuildID, BYTE byReason)
{
    if (!m_pRecord)
        return;
    if (dwGuildID == ((CGuildCommon*)this)->GetID())
        m_pRecord->SetColumn(&InstanceGuildData::Alliance, 0);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_ALLIANCE_LEFT);
    pMsg->WriteBytes(&byReason, 1);
    pMsg->WriteBytes(&dwGuildID, 4);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C4650
void CGuild::OnAllianceDisbanded()
{
    CInstanceGuild* pRecord = m_pRecord;
    if (!pRecord || !pRecord->Alliance)
    {
        BSAssertFail();
        return;
    }
    pRecord->SetColumn(&InstanceGuildData::Alliance, 0);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_ALLIANCE_LEFT);
    Msg_WriteByte(pMsg, 3);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C46E0
void CGuild::ChangeMaster(DWORD dwNewMasterID, DWORD dwOldMasterID)
{
    if (!m_pRecord)
        return;
    GuildMember* pNew = FindMember(dwNewMasterID);
    GuildMember* pOld = FindMember(dwOldMasterID);
    if (!pNew || !pOld)
    {
        BSAssertFail();
        return;
    }
    m_pMasterRecord = pNew->m_pRecord;
    pNew->m_pRecord->SetColumn(&InstanceGuildMemberData::MemberClass, GUILD_MASTER_CLASS);
    pNew->m_pRecord->SetColumn(&InstanceGuildMemberData::Permission, -1);
    pOld->m_pRecord->SetColumn(&InstanceGuildMemberData::MemberClass, GUILD_MEMBER_CLASS_DEFAULT);
    pOld->m_pRecord->SetColumn(&InstanceGuildMemberData::Permission, 0);
    pOld->m_pRecord->SetColumn(&InstanceGuildMemberData::SiegeAuthority, (BYTE)0);
    pNew->m_pRecord->SetColumn(&InstanceGuildMemberData::SiegeAuthority, (BYTE)1);

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_LIST);
    Msg_WriteByte(pMsg, 2);
    Msg_WriteByte(pMsg, GUILD_MEMBER_CLASS | GUILD_MEMBER_PERMISSION |
                        GUILD_MEMBER_SIEGE_AUTHORITY);
    pMsg->WriteBytes(&dwNewMasterID, 4);
    Msg_WriteByte(pMsg, GUILD_MASTER_CLASS);
    pMsg->WriteBytes(&pNew->m_pRecord->Permission, 4);
    Msg_WriteByte(pMsg, 1);
    pMsg->WriteBytes(&dwOldMasterID, 4);
    Msg_WriteByte(pMsg, GUILD_MEMBER_CLASS_DEFAULT);
    pMsg->WriteBytes(&pOld->m_pRecord->Permission, 4);
    Msg_WriteByte(pMsg, 0);
    BroadcastToLocalMember(pMsg, 0);
    OnMasterChanged(pNew, pOld);
}

// sub_5C4910
void CGuild::SetGatheredSP(int nGP)
{
    m_pRecord->SetColumn(&InstanceGuildData::GatheredSP, nGP);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_GUILD_INFO);
    Msg_WriteByte(pMsg, GUILD_INFO_GATHERED_SP);
    pMsg->WriteBytes(&m_pRecord->GatheredSP, 4);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C49A0
BOOL CGuild::CanApplyPermissions(const GuildValuePairVector& vecChange)
{
    std::set<DWORD> setLockable;
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        DWORD dwCharID = it->first;
        if (HasPermission(dwCharID, this, GUILD_PERMISSION_LOCKABLE))
            setLockable.insert(dwCharID);
    }
    int nCount = (int)vecChange.size();
    for (int i = 0; i < nCount; ++i)
    {
        const std::pair<DWORD, DWORD>& change = vecChange[i];
        std::set<DWORD>::iterator it = setLockable.find(change.first);
        if (it == setLockable.end())
        {
            if (change.second & GUILD_PERMISSION_LOCKABLE)
                setLockable.insert(change.first);
        }
        else if (!(change.second & GUILD_PERMISSION_LOCKABLE))
        {
            setLockable.erase(it);
        }
    }
    return setLockable.size() <= GUILD_MAX_LOCKABLE_MEMBERS;
}

// sub_5C4BA0
int CGuild::GetChestSize()
{
    return g_anGuildChestSize[GetLevelChecked(this)];
}

// sub_5C4BB0
void CGuild::ApplyPermissions(const GuildValuePairVector& vecChange)
{
    if (!m_pRecord)
        return;
    GuildMember* pMaster = FindMember(m_pMasterRecord->CharID);
    if (!pMaster)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pMasterPC = Member_PC(pMaster);
    CMsg* pList = NULL;
    if (pMasterPC)
    {
        pList = pMasterPC->AllocMsgForPeer(MSG_GUILD_NOTIFY);
        Msg_WriteByte(pList, GUILD_NOTIFY_MEMBER_LIST);
        Msg_WriteByte(pList, (BYTE)vecChange.size());
        Msg_WriteByte(pList, GUILD_MEMBER_PERMISSION);
    }
    for (GuildValuePairVector::const_iterator it = vecChange.begin(); it != vecChange.end(); ++it)
    {
        GuildMember* pMember = FindMember(it->first);
        if (!pMember)
        {
            // BUG(GS-1730): the list for the master is neither sent nor freed.
            BSAssertFail();
            return;
        }
        pMember->m_pRecord->SetColumn(&InstanceGuildMemberData::Permission, (int)it->second);
        if (pList)
        {
            pList->WriteBytes(&it->first, 4);
            pList->WriteBytes(&it->second, 4);
        }
        CGObjPC* pPC = Member_PC(pMember);
        if (pPC)
        {
            CMsg* pMsg = pPC->AllocMsgForPeer(MSG_GUILD_NOTIFY);
            Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_INFO);
            pMsg->WriteBytes(&it->first, 4);
            Msg_WriteByte(pMsg, GUILD_MEMBER_PERMISSION);
            pMsg->WriteBytes(&it->second, 4);
            pPC->SendMsgToPeer(pMsg);
        }
    }
    if (pList)
        pMasterPC->SendMsgToPeer(pList);
}

// sub_5C4F20
void CGuild::AddBooty(int nAmount)
{
    m_pRecord->SetColumn(&InstanceGuildData::Booty, m_pRecord->Booty + nAmount);
}

// sub_5C4F60
void CGuild::SubBooty(int nAmount)
{
    m_pRecord->SetColumn(&InstanceGuildData::Booty, m_pRecord->Booty - nAmount);
}

// sub_5C5490
void CGuild::NotifyAllyRenamed(CGuild* pAlly)
{
    if (pAlly)
        NotifyAllyInfo(pAlly, 1);
    else
        BSAssertFail();
}

// sub_5C54B0
void CGuild::NotifyHostileRenamed(const std::string& strName, DWORD dwGuildID)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_HOSTILE_RENAMED);
    pMsg->WriteBytes(&dwGuildID, 4);
    *pMsg << strName.c_str();
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C5510
void CGuild::OnLockChanged(BYTE byKind, DWORD dwCharID)
{
    switch (byKind)
    {
    case 1:
        SetLockMember(dwCharID);
        break;
    case 2:
        // Without a lock member there is nothing to release (the original reads through NULL).
        if (m_pLockMember && m_pLockMember->GetCharID() == dwCharID)
        {
            CGObjPC* pPC = Member_PC(m_pLockMember);
            if (pPC)
            {
                pPC->m_GuildChest.Clear();
                pPC->m_nGuildChestGold = 0;
            }
            ResetLockMember();
        }
        break;
    }
}

// sub_5C5590
void CGuild::SetCurCrestRev(int nCrestRev)
{
    if (!m_pRecord)
        BSAssertFail();
    m_pRecord->SetColumn(&InstanceGuildData::CurCrestRev, nCrestRev);
    if (!nCrestRev)
        m_pRecord->SetColumn(&InstanceGuildData::LastCrestRev, 0);
}

// sub_5C5600
void CGuild::SetMercenaryAttr(int nGP, BYTE byAttr)
{
    m_pRecord->SetColumn(&InstanceGuildData::MercenaryAttr, byAttr);
    m_pRecord->SetColumn(&InstanceGuildData::GatheredSP, nGP);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    const BYTE byMask = 0x48;
    Msg_WriteByte(pMsg, GUILD_NOTIFY_GUILD_INFO);
    Msg_WriteByte(pMsg, byMask);
    m_pRecord->WriteToMsg(pMsg, byMask);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C57C0
void CGuild::SetSiegeAuthority(DWORD dwCharID, BYTE byAuthority)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return;
    pMember->SetSiegeAuthority(byAuthority);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_INFO);
    pMsg->WriteBytes(&dwCharID, 4);
    Msg_WriteByte(pMsg, GUILD_MEMBER_SIEGE_AUTHORITY);
    pMsg->WriteBytes(&byAuthority, 1);
    BroadcastToLocalMember(pMsg, 0);
    CGObjPC* pPC = Member_PC(pMember);
    if (pPC)
        SendSiegeAuthorityToRegion(this, pMember, pPC, byAuthority);
}

// sub_5C58C0
void CGuild::ResetSiegeAuthorities()
{
    std::vector<DWORD> vecCharID;
    GuildMember* pLast = NULL;
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        pLast = it->second;
        if (!pLast)
            BSAssertFail();
        BYTE byAuthority = pLast->GetSiegeAuthority();
        if (byAuthority == 4 || byAuthority == 8 || byAuthority == 16)
        {
            pLast->SetSiegeAuthority(0);
            vecCharID.push_back(pLast->GetCharID());
        }
    }

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_LIST);
    Msg_WriteByte(pMsg, (BYTE)vecCharID.size());
    Msg_WriteByte(pMsg, GUILD_MEMBER_SIEGE_AUTHORITY);
    for (size_t i = 0; i < vecCharID.size(); ++i)
    {
        pMsg->WriteBytes(&vecCharID[i], 4);
        Msg_WriteByte(pMsg, 0);
    }
    BroadcastToLocalMember(pMsg, 0);

    for (size_t i = 0; i < vecCharID.size(); ++i)
    {
        GuildMember* pMember = FindMember(vecCharID[i]);
        // The original tests the last member of the first loop, not the one just found.
        if (pLast)
        {
            CGObjPC* pPC = Member_PC(pMember);
            if (pPC)
                SendSiegeAuthorityToRegion(this, pMember, pPC, 0);
        }
    }
}

// sub_5C52E0
void CGuild::SetMemberName(DWORD dwCharID, std::string strName)
{
    GuildMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
    {
        BSAssertFail();
        return;
    }
    CInstanceGuildMember* pRecord = it->second->m_pRecord;
    pRecord->SetColumn(&InstanceGuildMemberData::CharName, std::string(strName.c_str()));
    pRecord->ClearAllDirty();

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_INFO);
    pMsg->WriteBytes(&dwCharID, 4);
    Msg_WriteByte(pMsg, GUILD_MEMBER_NAME);
    *pMsg << strName.c_str();
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5C50B0
void CGuild::Rename(const std::string& strName)
{
    if (!m_pRecord)
        return;
    m_pRecord->SetColumn(&InstanceGuildData::Name, std::string(strName));
    m_pRecord->ClearAllDirty();

    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        CGObjPC* pPC = GetSingleton_CGame()->FindPCByName(pMember->GetCharName());
        if (Member_PC(pMember) != pPC)
            BSAssertFail();
        if (pPC)
            pPC->SendGuildInfo();
    }

    if (m_pRecord->Alliance)
    {
        CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(m_pRecord->Alliance);
        if (pAlliance)
            pAlliance->NotifyGuildRenamed(this);
    }

    for (GuildHostileMap::iterator it = m_mapHostile.begin(); it != m_mapHostile.end(); ++it)
    {
        const GUILD_HOSTILE_ENTRY& entry = it->second;
        DWORD dwOther = (DWORD)entry.pWar->Guild[(entry.dwSide + 1) % 2];
        CGuild* pOther = GetSingleton_CGuildManager()->FindGuild(dwOther);
        // A war whose other guild is not loaded is skipped (the original calls through NULL).
        if (!pOther)
            continue;
        pOther->NotifyHostileRenamed(strName, ((CGuildCommon*)this)->GetID());
    }
}

// sub_5C3B50
void CGuild::OnMemberValueChanged(CMsg* pMsg)
{
    DWORD dwCharID = pMsg->ReadForwardOnly<DWORD>();
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return;
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    DWORD dwValue = pMsg->ReadForwardOnly<DWORD>();

    CMsg* pNotify = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pNotify, GUILD_NOTIFY_MEMBER_INFO);
    pNotify->WriteBytes(&dwCharID, 4);
    pNotify->WriteBytes(&byKind, 1);
    switch (byKind)
    {
    case 1:
        pMember->m_pRecord->SetColumn(&InstanceGuildMemberData::CharLevel, (BYTE)dwValue);
        Msg_WriteByte(pNotify, (BYTE)dwValue);
        BroadcastToLocalMember(pNotify, 0);
        break;
    case 2:
        pMember->m_dwState = dwValue;
        Msg_WriteByte(pNotify, (BYTE)dwValue);
        BroadcastToLocalMember(pNotify, 0);
        break;
    case 4:
    case 8:
        BSAssertFail();
        BroadcastToLocalMember(pNotify, 0);
        break;
    default:
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotify);
        break;
    }
}

// sub_5C3C90
void CGuild::OnInfoChanged(CMsg* pMsg)
{
    BYTE byMask;
    *pMsg >> byMask;
    m_pRecord->ReadFromMsg(byMask, pMsg);
    CMsg* pNotify = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pNotify, GUILD_NOTIFY_GUILD_INFO);
    pNotify->WriteBytes(&byMask, 1);
    m_pRecord->WriteToMsg(pNotify, byMask);
    BroadcastToLocalMember(pNotify, 0);

    BYTE byAllyMask = 0;
    if (byMask & 2)
        byAllyMask = 1;
    if (byMask & 4)
        byAllyMask |= 2;
    if (byAllyMask)
    {
        CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(m_pRecord->Alliance);
        if (pAlliance)
            pAlliance->NotifyGuildInfo(this, byAllyMask);
    }
}

// sub_5D1350 / sub_5D13C0
BOOL CGuild::HasMemberWithSiegeAuthority(BYTE byAuthority)
{
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        if (it->second->GetSiegeAuthority() == byAuthority)
            return TRUE;
    }
    return FALSE;
}

// sub_5D1120
BOOL CGuild::IsCandidateOfMasterVote(DWORD dwCharID)
{
    for (std::vector<CVote*>::iterator it = m_vecCandidate.begin(); it != m_vecCandidate.end();
         ++it)
    {
        if (!(*it)->m_byKind)
            return (*it)->IsCandidate(dwCharID);
    }
    return FALSE;
}

// sub_5D0090
void GuildMember::SetCharName(const std::string& strName)
{
    if (!m_pRecord)
    {
        BSAssertFail();
        return;
    }
    m_pRecord->SetColumn(&InstanceGuildMemberData::CharName, std::string(strName));
}

// sub_5C5570
void CGuild::SetMemberCharName(DWORD dwCharID, const std::string& strName)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (pMember)
        pMember->SetCharName(strName);
}

// sub_5C3EA0
void CGuild::RemoveMember(DWORD dwCharID, BYTE byReason)
{
    GuildMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
        return;

    GuildMember* pMember = it->second;
    CGObjPC* pPC = Member_PC(pMember);
    if (pPC)
        pPC->SetGuild(NULL);

    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_NOTIFY);
    Msg_WriteByte(pMsg, GUILD_NOTIFY_MEMBER_LEFT);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&byReason, 1);
    BroadcastToLocalMember(pMsg, 0);

    if (pPC)
    {
        CMsg* pLeft = GameMsg_Alloc(MSG_GUILD_LEFT_REGION);
        Msg_WriteDword(pLeft, pPC->m_dwGameID);
        CGObj::SendToRegion((CGObjChar*)pPC, pLeft);
        pPC->RegisterTimedJob(2, 1, GUILD_LEAVE_JOB_SECONDS, 1, 0, 0, 0, 0, 0, 0);
    }
    else
    {
        for (GuildMemberMap::iterator itOnline = m_mapMember.begin();
             itOnline != m_mapMember.end(); ++itOnline)
        {
            CGObjPC* pOnline = Member_PC(itOnline->second);
            if (pOnline)
            {
                CTimedJobManager* pJobMgr = (CTimedJobManager*)pOnline->vf374();
                pJobMgr->AddGuildLeaveJob(dwCharID);
                break;
            }
        }
    }

    GuildMember::FreePtr(pMember);
    m_mapMember.erase(it);
    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(m_pRecord->Alliance);
    if (pAlliance)
        pAlliance->NotifyGuildInfo(this, 8);
    CountMembers();
}

// sub_5C3770. The member's user slot holds the player in the game server.
void CGuild::AttachPC(CGObjPC* pPC)
{
    if (!pPC)
        return;
    GuildMember* pMember = FindMember((DWORD)GObj_Cast(pPC)->GetID64());
    if (!pMember)
        return;
    pMember->m_pUser = (CUser*)pPC;
    pPC->SetGuild(this);
}

// sub_5C62E0
void CGuild::GatherSkillPoints(CGObjPC* pPC, int nPoints)
{
    if (!nPoints || !pPC)
        return;
    if (GObj_Cast(pPC)->GetLifeState() != 1)
        return;
    CGuild* pGuild = (CGuild*)pPC->m_pGuildMember;
    if (!pGuild)
        return;
    if (CGuild::GetLevelChecked(pGuild) > 5)
        return;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x78F7);
    DWORD dwCharID = (DWORD)GObj_Cast(pPC)->GetID64();
    DWORD dwGuildID = ((CGuildCommon*)pGuild)->GetID();
    BYTE byKind = 8;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwGuildID, 4);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&nPoints, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5C6550
WORD CGuildManager::CheckAllianceInvite(CGObjPC* pPC, DWORD dwTargetID)
{
    if (!pPC)
        return 2;
    if (pPC->GetLifeState() != 1)
        return 0x4C07;
    CGuild* pGuild = (CGuild*)pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    CGuildManager* pMgr = GetSingleton_CGuildManager();
    CAlliance* pAlliance = pMgr->FindAlliance(pGuild->GetAllianceIDChecked());
    if (pAlliance && pAlliance->GetMasterGuildID() != ((CGuildCommon*)pGuild)->GetID())
        return 0x4C1E;
    if (CGuild::GetLevelChecked(pGuild) < GUILD_LEVEL_FOR_ALLIANCE)
        return 0x4C2A;

    CGObjChar* pTarget = CGame::FindObjectByID(dwTargetID);
    if (!pTarget || pTarget->GetLifeState() != 1)
        return 3;
    // A target that is not a player is refused (the original reads any object as a player).
    if (!GObj_Cast(pTarget)->IsPC())
        return 3;
    CGuild* pTargetGuild = (CGuild*)((CGObjPC*)pTarget)->m_pGuildMember;
    if (!pTargetGuild)
        return 0x4C25;
    if (pGuild->IsHostileGuild(((CGuildCommon*)pTargetGuild)->GetID()) == TRUE)
        return 0x4C42;
    if (pGuild == pTargetGuild)
        return 0x4C26;
    if (CGuild::GetLevelChecked(pTargetGuild) < GUILD_LEVEL_FOR_ALLIANCE)
        return 0x4C2B;
    if (pTargetGuild->GetAllianceIDChecked())
        return 0x4C28;
    if (!pTargetGuild->IsMemberMaster((DWORD)pTarget->GetID64()))
        return 0x4C24;

    DWORD dwGuildID = pPC->GetGuildID();
    return trs_wait_response::Post(TRS_QUERY_ALLIANCE_INVITE, 0, pTarget, GObj_Cast(pPC)->m_dwGameID,
                                dwGuildID, 0, 0, 0) ? 1 : 3;
}

// sub_5C7A20
WORD CGuild::SendShardGuildJob45(DWORD dwValue1, DWORD dwValue2)
{
    BYTE byOne = 1;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x78F7);
    BYTE byKind = 45;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwValue1, 4);
    pMsg->WriteBytes(&dwValue2, 4);
    pMsg->WriteBytes(&byOne, 1);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_5C7AA0 (chunk 86)
WORD CGuildManager::SendGatheredSPChange(int nReason, DWORD dwGuildID, DWORD dwValue,
                                         int nPoints)
{
    BYTE byZero = 0;
    CGuild* pGuild = FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return 0x4C0D;
    }
    if (pGuild->m_pRecord->GatheredSP < nPoints)
    {
        BSAssertFail();
        return 0x4C11;
    }
    if (nReason >= 9)
    {
        BSAssertFail();
        return 0x4C0B;
    }
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
    {
        BSAssertFail();
        return 2;
    }
    pMsg->SetOpcode(0x78F7);
    BYTE byReason = (BYTE)nReason;
    BYTE byKind = 53;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwGuildID, 4);
    pMsg->WriteBytes(&dwValue, 4);
    pMsg->WriteBytes(&nPoints, 4);
    pMsg->WriteBytes(&byReason, 1);
    pMsg->WriteBytes(&byZero, 1);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 53: the guild job requests to the shard manager

// ---------------------------------------------------------------------------------------------
// Chunk 93: the guild requests of the message handlers, the hostile request, the answers of
// AQ_GuildQuery, the mercenary count and the GP history list

namespace
{

// sub_5C56C0's tables (0xADE900 / 0xADE93C, DWORDs read as bytes) by guild level. The binary
// reads the neighbouring data for a level above 5 (no such level exists).
const BYTE GUILD_MERCENARY_COUNT[6] = { 0, 0, 0, 1, 3, 6 };

const BYTE GUILD_MERCENARY_COUNT_ALLIANCE_MASTER[6] = { 0, 0, 0, 1, 5, 10 };

const WORD GUILD_ERROR_EMPTY_NAME       = 0x4C18;

const WORD GUILD_ERROR_NOT_MASTER       = 0x4C1E;

const WORD GUILD_ERROR_IS_MASTER        = 0x4C1F;

const WORD GUILD_ERROR_UNKNOWN_GUILD    = 0x4C25;

const WORD GUILD_ERROR_ELECTION         = 0x4C33;

const WORD GUILD_ERROR_KICK_SELF        = 0x4C36;

const WORD GUILD_ERROR_LEAVE_CANDIDATE  = 0x4C38;

const WORD GUILD_ERROR_KICK_CANDIDATE   = 0x4C39;

const WORD GUILD_ERROR_LOCKED           = 0x4C48;

const WORD MSG_GUILD_ELECTION_ACK       = 0xB105;

const BYTE GUILD_REMOVE_MODE_LEAVE      = 1;

const BYTE GUILD_REMOVE_MODE_KICK       = 2;

const int GUILD_ELECTION_RESULT_FAILED  = -1000;

inline WORD GuildReq_ResultOf(int nResult)
{
    return nResult == 1 ? 1 : 2;
}

}  // namespace

// sub_5C56C0
BYTE CGuild::GetMercenaryCount(CGuildCommon* pGuild)
{
    DWORD dwAllianceID = ((CGuild*)pGuild)->GetAllianceIDChecked();
    if (dwAllianceID)
    {
        CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(dwAllianceID);
        if (pAlliance && pAlliance->GetMasterGuildID() == pGuild->GetID())
            return GUILD_MERCENARY_COUNT_ALLIANCE_MASTER[pGuild->m_pRecord->Lvl];
    }
    return GUILD_MERCENARY_COUNT[pGuild->m_pRecord->Lvl];
}

// sub_5C5F90: the name and the gold go into a 0x200 buffer.
WORD CGuildManager::CreateGuild(CGObjPC* pPC, const std::string* pName)
{
    char szDesc[0x200];

    if (!pName->size())
        return GUILD_ERROR_EMPTY_NAME;
    __int64 nGold = pPC->GetRecord()->RemainGold;
    if (StringCchPrintfA(szDesc, 0x200, "Name: %s (CurGold: %I64d)", pName->c_str(), nGold))
    {
        BSAssertFail();
        return GUILD_ERROR_FAILED;
    }
    GetSingleton_CLogBuilder()->LogChar(szDesc, pPC, 60, 0, 0);
    return GuildReq_ResultOf(SendGuildJobReq(0, (void*)pName->c_str(), pPC, 0, 0));
}

// sub_5C60B0: the kick path asserts its mode a second time (always 2 there).
WORD CGuildManager::RemoveMember(CGObjPC* pPC, GuildMember* pMember, BYTE byMode)
{
    if (!pPC)
        return GUILD_ERROR_FAILED;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return GUILD_ERROR_NO_GUILD;
    DWORD dwCharID = pMember->GetCharID();
    GuildMember* pLock = pGuild->m_pLockMember;
    if (pLock && pLock->GetCharID() == dwCharID)
        return GUILD_ERROR_LOCKED;
    if (byMode == GUILD_REMOVE_MODE_LEAVE)
    {
        if (pGuild->IsCandidateOfMasterVote(dwCharID) == 1)
            return GUILD_ERROR_LEAVE_CANDIDATE;
        if ((DWORD)pPC->GetID64() != dwCharID)
            return 5;
        if (pMember->IsMaster() == 1)
            return GUILD_ERROR_IS_MASTER;
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 70, 0, 0);
    }
    else if (byMode == GUILD_REMOVE_MODE_KICK)
    {
        if (pGuild->IsCandidateOfMasterVote(dwCharID) == 1)
            return GUILD_ERROR_KICK_CANDIDATE;
        if (pPC->GetID64() == (__int64)dwCharID)
            return GUILD_ERROR_KICK_SELF;
        if (pMember->IsMaster() == 1)
            return GUILD_ERROR_IS_MASTER;
        if (byMode != GUILD_REMOVE_MODE_KICK)
            BSAssertFail();
        GetSingleton_CLogBuilder()->LogChar(pMember->GetCharName(), pPC, 71, 1, 0);
        GetSingleton_CLogBuilder()->LogCharByID(NULL, dwCharID, 71, 0, 0);
    }
    else
    {
        BSAssertFail();
        return GUILD_ERROR_FAILED;
    }
    return GuildReq_ResultOf(SendGuildJobReq(dwCharID, pMember, pPC, 3, byMode));
}

// sub_5C84B0: the log builder is asserted, not taken.
WORD CGuildManager::Invite(CGObjPC* pPC, CGObjPC* pTarget, CGuildCommon* pGuild)
{
    GetSingleton_CLogBuilder()->LogChar(pTarget->GetCharName(), pPC, 67, 0, 0);
    return GuildReq_ResultOf(trs_wait_response::Post(5, 0, pTarget, pPC->m_dwGameID,
                                                  pGuild->GetID(), 0, 0, 0));
}

// sub_5C7390: the other guild of the war is the one that is not the player's.
WORD CGuildManager::RequestWarHostile(CGObjPC* pPC, DWORD dwWarID)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return GUILD_ERROR_NO_GUILD;
    CInstanceGuildWar* pWar = FindGuildWar(dwWarID);
    if (!pWar)
        return GUILD_ERROR_FAILED;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return GUILD_ERROR_NOT_MASTER;
    DWORD dwOtherID = pWar->Guild[0];
    if (dwOtherID == pGuild->GetID())
        dwOtherID = pWar->Guild[1];
    if (!FindGuild(dwOtherID))
        return GUILD_ERROR_UNKNOWN_GUILD;
    return SendWarHostileRequest(pPC, dwWarID) ? 1 : 2;
}

// sub_5C8050
BOOL CGuildManager::SendWarHostileRequest(CGObjPC* pPC, DWORD dwWarID)
{
    if (!g_pOverlappedJobMgr)
        BSAssertFail();
    CMsg* pMsg = Transaction_NewMsg7C00(pPC->GetJID(), 0x7112);
    pMsg->WriteBytes(&dwWarID, 4);
    CMainProcess::SendToShardManager(pMsg);
    return TRUE;
}

// sub_5C7F10
void CGuildManager::OnQueryDone(AQ_GuildQuery* pJob, BOOL bSucceeded)
{
    if (pJob->m_nType != AQ_TYPE_GUILD_QUERY)
        BSAssertFail();
    if (bSucceeded == TRUE)
        OnElectionCheckDone(pJob);
    else
        OnElectionCheckFailed(pJob);
}

// sub_5C7F40
void CGuildManager::OnElectionCheckDone(AQ_GuildQuery* pJob)
{
    if (pJob->m_nKind != 0)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dw30);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    int nResult = pJob->m_nResult;
    if (nResult == GUILD_ELECTION_RESULT_FAILED)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "AsyncQuery GUILD FAILED!! QUERY TYPE[%d], RESULT[%d]", pJob->m_nKind,
                  pJob->m_nResult);
        pPC->SendError(MSG_GUILD_ELECTION_ACK, GUILD_ERROR_FAILED);
        return;
    }
    if (nResult == 0)
    {
        pPC->SendError(MSG_GUILD_ELECTION_ACK, GUILD_ERROR_ELECTION);
        return;
    }
    if (nResult != 1)
    {
        BSAssertFail();
        return;
    }
    if (SendGuildJobReq(pPC->GetGuildID(), NULL, pPC, 21, 0))
        return;
    LogPrintf(0x2000001, "SendOlappedGuildJobReqToSM FAILED!! JOBID[%d], REQUEST GUILD[%d]", 21,
              pPC->GetGuildID());
    pPC->SendError(MSG_GUILD_ELECTION_ACK, GUILD_ERROR_FAILED);
}

// sub_5C8000
void CGuildManager::OnElectionCheckFailed(AQ_GuildQuery* pJob)
{
    if (pJob->m_nKind != 0)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dw30);
    if (!pPC)
        BSAssertFail();
    else
        pPC->SendError(MSG_GUILD_ELECTION_ACK, GUILD_ERROR_FAILED);
}

// sub_5D1560 (files.tsv: ServerCommon\GuildCommon.cpp, the game server copy; defined here because
// the entries are written by CInstanceGPHistory::WriteToMsgShort). The size goes as a BYTE.
void CGuildCommon::WriteGPHistoryList(CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_listGPHistory.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::list<CInstanceGPHistory*>::iterator it = m_listGPHistory.begin();
         it != m_listGPHistory.end(); ++it)
    {
        (*it)->WriteToMsgShort(pMsg);
    }
}

// sub_5C5730
BOOL CGuild::HasFortress(CGuildCommon* pGuild)
{
    CSiegeFortressMgr* pMgr = GetSingleton_CSiegeFortressMgr();
    return pMgr->FindFortressOfGuild(pGuild->GetID()) != NULL;
}

// sub_5C80A0. The fields by query type (jump table 0x5C8470): +2C the player's slot 2 (JID)
// for every type; 0 the name (pArg) and +34 the player's ID; 1 +24 the value, +34 value 2; 2
// (pArg a player, asserted) +30 its JID, +24 the guild ID, +34 / +38 the IDs; 3 (pArg a guild
// member) +30 the JID of its object (0 without one), +24 the guild ID, +34 the value, +38
// value 2; 9 / 21 / 39 +24 the player's guild ID; 10 / 11 / 17 (and 42 / 44 / 46 with a guild)
// +24 the guild ID, +34 the value, +38 value 2; 43 the same with +3C pArg; 16 / 19 / 20 / 30 /
// 33 +24 the guild ID, +34 the value; 36 +24, +34 the player's ID, +38 the value; 37 +24, +30
// the value, the text (value 2 is a std::string*); 38 / 40 +24 the guild / alliance ID and the
// 0x100-byte block (pArg); 41 +24 the alliance ID; 50 +34 / +38 the guild IDs of the player and
// of pArg (a player), the war data from the three DWORDs the value points to.
int CGuildManager::SendGuildJobReq(DWORD_PTR dwValue, void* pArg, CGObjPC* pPC, BYTE byQueryType,
                                   DWORD_PTR dwValue2)
{
    trs_sm_guildjob* pJob = new trs_sm_guildjob(pPC->m_dwGameID);
    pJob->m_byQueryType = byQueryType;
    CGuildCommon* pGuild;
    switch (byQueryType)
    {
    case 50:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam1 = pPC->GetGuildID();
        pJob->m_dwParam2 = ((CGObjPC*)pArg)->GetGuildID();
        pJob->m_WarData = *(const sGuildJobData*)dwValue;
        break;
    case 0:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        pJob->m_strName.assign((const char*)pArg);
        break;
    case 2:
        pGuild = pPC->Guild();
        if (!pGuild)
        {
            LogPrintf(0x1000000, "can't find guild to join! (CGuildMamager::"
                                 "SendOlappedGuildJobReqToSM())");
            delete pJob;
            return 0;
        }
        if (!((CGObjPC*)pArg)->IsPC())
            BSAssertFail();
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwTarget = ((CGObjPC*)pArg)->GetJID();
        pJob->m_dwSubjectID = pGuild->GetID();
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        pJob->m_dwParam2 = (DWORD)((CGObjPC*)pArg)->GetID64();
        break;
    case 3:
    {
        pGuild = pPC->Guild();
        if (!pGuild)
        {
            LogPrintf(0x1000000, "can't find guild to leave! (maybe dismissed) (CGuildMamager::"
                                 "SendOlappedGuildJobReqToSM())");
            delete pJob;
            return 0;
        }
        if (!pArg)
        {
            LogPrintf(0x1000000, "invalid guild member ptr! (CGuildMamager::"
                                 "SendOlappedGuildJobReqToSM())");
            delete pJob;
            return 0;
        }
        CGObj* pMemberObj = (CGObj*)((GuildMember*)pArg)->m_pUser;
        pJob->m_dwRequester = pPC->GetJID();
        if (pMemberObj)
            pJob->m_dwTarget = pMemberObj->GetJID();
        else
            pJob->m_dwTarget = 0;
        pJob->m_dwParam2 = dwValue2;
        pJob->m_dwParam1 = dwValue;
        pJob->m_dwSubjectID = pGuild->GetID();
        break;
    }
    case 1:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = dwValue;
        pJob->m_dwParam1 = dwValue2;
        break;
    case 9:
    case 21:
    case 39:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = pPC->GetGuildID();
        break;
    case 16:
    case 19:
    case 20:
    case 30:
    case 33:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam1 = dwValue;
        pJob->m_dwSubjectID = pPC->GetGuildID();
        break;
    case 36:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = pPC->GetGuildID();
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        pJob->m_dwParam2 = dwValue;
        break;
    case 37:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = pPC->GetGuildID();
        pJob->m_dwTarget = (DWORD)dwValue;
        pJob->m_strText.assign(*(const std::string*)dwValue2, 0, std::string::npos);
        break;
    case 38:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = pPC->GetGuildID();
        memcpy(pJob->m_abData, pArg, sizeof(pJob->m_abData));
        break;
    case 40:
        pGuild = pPC->Guild();
        if (!pGuild)
        {
            delete pJob;
            return 0;
        }
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = ((CGuild*)pGuild)->GetAllianceIDChecked();
        memcpy(pJob->m_abData, pArg, sizeof(pJob->m_abData));
        break;
    case 41:
        pGuild = pPC->Guild();
        if (!pGuild)
        {
            delete pJob;
            return 0;
        }
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = ((CGuild*)pGuild)->GetAllianceIDChecked();
        break;
    case 43:
        if (!pPC->Guild())
        {
            delete pJob;
            return 0;
        }
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam3 = (DWORD_PTR)pArg;
        pJob->m_dwParam2 = dwValue2;
        pJob->m_dwParam1 = dwValue;
        pJob->m_dwSubjectID = pPC->GetGuildID();
        break;
    case 42:
    case 44:
    case 46:
        if (!pPC->Guild())
        {
            delete pJob;
            return 0;
        }
        // fall through
    case 10:
    case 11:
    case 17:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam2 = dwValue2;
        pJob->m_dwParam1 = dwValue;
        pJob->m_dwSubjectID = pPC->GetGuildID();
        break;
    default:
        delete pJob;
        return 0;
    }
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult == 1)
        return nResult;
    pJob->OnFailure(2);
    delete pJob;
    return 0;
}

// sub_5C7000: the strings are built (victim first) before the IDs are read; the stack strings
// are constructed from the nicknames, an empty text for job state 4.
void CGuildManager::SendWarKill(CInstanceGuildWar* pWar, CGObjPC* pKiller, CGObjPC* pVictim,
                                CGObjChar* pAttacker)
{
    if (!pWar || !pVictim || !pKiller || !pAttacker)
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x78FE);
    BYTE byKind = 29;
    pMsg->WriteBytes(&byKind, 1);
    std::string strVictim(pVictim->GetJobState() == 4 ? "" : pVictim->GetNickName());
    std::string strKiller(pKiller->GetJobState() == 4 ? "" : pKiller->GetNickName());
    DWORD dwKillerID = (DWORD)pKiller->GetID64();
    DWORD dwKillerGuildID = pKiller->GetGuildID();
    DWORD dwVictimID = (DWORD)pVictim->GetID64();
    DWORD dwVictimGuildID = pVictim->GetGuildID();
    pMsg->WriteBytes(&pWar->ID, 4);
    pMsg->WriteBytes(&dwVictimGuildID, 4);
    pMsg->WriteBytes(&dwVictimID, 4);
    *pMsg << strVictim.c_str();
    pMsg->WriteBytes(&dwKillerGuildID, 4);
    pMsg->WriteBytes(&dwKillerID, 4);
    *pMsg << strKiller.c_str();
    int nPoints = 1;
    CGObjChar* pLevelSource = pAttacker->IsCOS() ? pAttacker : (CGObjChar*)pKiller;
    int nDiff = (int)pLevelSource->GetLevel() - (int)pVictim->GetLevel();
    if (nDiff > -6)
    {
        if (nDiff <= 10)
            nPoints = 15 * nDiff + 100;
        else
            nPoints = 251;
    }
    pMsg->WriteBytes(&nPoints, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5C7CC0
void CGuildManager::ToItemResult(WORD wResult, WORD* pwResult)
{
    switch (wResult)
    {
    case 1:
        *pwResult = 1;
        break;
    case 0x4C0D:
        *pwResult = 0x18BA;
        break;
    case 0x4C1E:
        *pwResult = 0x18BC;
        break;
    case 0x4C2F:
        *pwResult = 0x18BD;
        break;
    case 0x4C4A:
        *pwResult = 0x18BB;
        break;
    default:
        *pwResult = 2;
        break;
    }
}

namespace
{

// The common head of the NPC and crest requests: the guild of the player, or the error.
CGuildCommon* GuildReq_GetMasterGuild(CGObjPC* pPC, BYTE byMinLevel, WORD wLevelError,
                                      WORD* pwError)
{
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
    {
        *pwError = 0x4C0D;
        return NULL;
    }
    if (byMinLevel && CGuild::GetLevelChecked(pGuild) < byMinLevel)
    {
        *pwError = wLevelError;
        return NULL;
    }
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
    {
        *pwError = 0x4C1E;
        return NULL;
    }
    return pGuild;
}

// 1 when the job started, 2 when not (neg / sbb / add 2 of the binary).
inline WORD GuildReq_Result(int nStarted)
{
    return nStarted ? 1 : 2;
}

}  // namespace

// sub_5C7330: the booty is compared unsigned (ja).
WORD CGuildManager::RequestB113(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 0, 0, &wError);
    if (!pGuild)
        return wError;
    DWORD dwBooty = (DWORD)pGuild->m_pRecord->Booty;
    if (!dwBooty)
        return 0x4C45;
    return GuildReq_Result(SendGuildJobReq(dwBooty, NULL, pPC, 30, 0));
}

namespace
{

// sub_5C7440 / sub_5C74D0
WORD GuildReq_Job36(CGObjPC* pPC, DWORD dwValue)
{
    if (!pPC)
        return 2;
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return 0x4C0D;
    if (CGuild::GetLevelChecked(pGuild) < 2)
        return 0x4C4A;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()) &&
        !CGuild::HasPermission((DWORD)pPC->GetID64(), pGuild, 8))
    {
        return 0x4C1E;
    }
    return GuildReq_Result(CGuildManager::SendGuildJobReq(dwValue, NULL, pPC, 36, 0));
}

}  // namespace

// sub_5C7440
WORD CGuildManager::RequestB250(CGObjPC* pPC)
{
    return GuildReq_Job36(pPC, 1);
}

// sub_5C74D0
WORD CGuildManager::RequestB251(CGObjPC* pPC)
{
    return GuildReq_Job36(pPC, 2);
}

// sub_5C7560: the game singleton is asserted before the name check.
WORD CGuildManager::RequestB256(const std::string* pName, CGObjPC* pPC, DWORD dwValue)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 4, 0x4C51, &wError);
    if (!pGuild)
        return wError;
    if (pName->size() > 12 || !GetSingleton_CGame()->IsValidCharName(*pName))
        return 0x4C4D;
    return GuildReq_Result(SendGuildJobReq(dwValue, NULL, pPC, 37, (DWORD_PTR)pName));
}

// sub_5C7600
WORD CGuildManager::RegisterGuildCrest(CGObjPC* pPC, const BYTE* pCrest)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 4, 0x4C4A, &wError);
    if (!pGuild)
        return wError;
    if (pGuild->m_pRecord->CurCrestRev)
        return 0x4C4E;
    GetSingleton_CGuildManager();
    return GuildReq_Result(SendGuildJobReq(0, (void*)pCrest, pPC, 38, 0));
}

// sub_5C7690
WORD CGuildManager::UnregisterGuildCrest(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 4, 0x4C4A, &wError);
    if (!pGuild)
        return wError;
    if (!pGuild->m_pRecord->CurCrestRev)
        return 0x4C4F;
    GetSingleton_CGuildManager();
    return GuildReq_Result(SendGuildJobReq(0, NULL, pPC, 39, 0));
}

// sub_5C7710
WORD CGuildManager::RegisterAllianceCrest(CGObjPC* pPC, const BYTE* pCrest)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 5, 0x4C4A, &wError);
    if (!pGuild)
        return wError;
    CAlliance* pAlliance = FindAlliance(((CGuild*)pGuild)->GetAllianceIDChecked());
    if (!pAlliance)
        return 0x4C2F;
    if (pAlliance->GetMasterGuildID() != pPC->GetGuildID())
        return 0x4C1E;
    if (pAlliance->GetCurCrestRevChecked())
        return 0x4C4E;
    GetSingleton_CGuildManager();
    return GuildReq_Result(SendGuildJobReq(0, (void*)pCrest, pPC, 40, 0));
}

// sub_5C77D0
WORD CGuildManager::UnregisterAllianceCrest(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    WORD wError;
    CGuildCommon* pGuild = GuildReq_GetMasterGuild(pPC, 5, 0x4C4A, &wError);
    if (!pGuild)
        return wError;
    CAlliance* pAlliance = FindAlliance(((CGuild*)pGuild)->GetAllianceIDChecked());
    if (!pAlliance)
        return 0x4C2F;
    if (pAlliance->GetMasterGuildID() != pPC->GetGuildID())
        return 0x4C1E;
    if (!pAlliance->GetCurCrestRevChecked())
        return 0x4C4F;
    GetSingleton_CGuildManager();
    return GuildReq_Result(SendGuildJobReq(0, NULL, pPC, 41, 0));
}

// ---------------------------------------------------------------------------------------------
// The answers to the guild jobs (CGuildManager::OnJobResult)

namespace
{

// The guild jobs' answer with the single byte 1 (every handler below starts with it).
void GuildJob_SendAck(CGObjPC* pPC, WORD wOpcode)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(wOpcode);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pPC->SendMsgToPeer(pMsg);
}

// The shared body of sub_5C9210 / sub_5C9270 / sub_5C9530 / sub_5C9590 / sub_5C95F0.
template <WORD wOpcode>
void GuildJob_AckRequester(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
        GuildJob_SendAck(pPC, wOpcode);
    else
        BSAssertFail();
}

}  // namespace

// sub_5C8990: the switch is the binary's jump table over the query type byte.
void CGuildManager::OnJobResult(trs_sm_guildjob* pJob)
{
    switch (pJob->m_byQueryType)
    {
    case 0:
        OnGuildCreated(pJob);
        break;
    case 1:
        OnGuildLeft(pJob);
        break;
    case 2:
        OnGuildJoined(pJob);
        break;
    case 3:
        OnMemberRemoved(pJob);
        break;
    case 9:
        OnGuildLevelUp(pJob);
        break;
    case 10:
        OnJobAckB0F9(pJob);
        break;
    case 11:
    case 13:
    case 30:
    case 38:
    case 39:
    case 40:
    case 41:
    case 44:
    case 50:
        return;
    case 16:
        OnJobAckB0FC(pJob);
        break;
    case 17:
        OnJobAckB0FD(pJob);
        break;
    case 19:
        OnMasterTransferred(pJob);
        break;
    case 20:
        OnJobAckB104(pJob);
        break;
    case 21:
        OnJobAckB105(pJob);
        break;
    case 33:
        OnJobAckB115(pJob);
        break;
    case 36:
        OnRequestB250Done(pJob);
        break;
    case 37:
        OnNicknameUpdated(pJob);
        break;
    case 42:
        OnSPDonated(pJob);
        break;
    case 43:
        OnMercenaryAttrPaid(pJob);
        break;
    case 46:
        OnSiegeAuthorityUpdated(pJob);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_5C8BF0: the gold before the fee is read from the record, then the fee is paid
// (CGObjPC::PayGold500000) and the record's gold read again.
void CGuildManager::OnGuildCreated(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 61, 0, 0);
        return;
    }
    __int64 nGoldBefore = pPC->GetPCRecord()->RemainGold;
    pPC->PayGold500000();
    char szDesc[0x104];
    if (StringCchPrintfA(szDesc, 0x100, "Gold: %I64d ==> %I64d", nGoldBefore,
                         pPC->GetPCRecord()->RemainGold))
    {
        BSAssertFail();
    }
    GetSingleton_CLogBuilder()->LogChar(szDesc, pPC, 61, 1, 0);
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0F0);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    CGuild* pGuild = FindGuild((DWORD)pJob->m_dwParam2);
    if (pGuild)
    {
        pGuild->AttachPC(pPC);
        pGuild->WriteToMsg(pMsg, 0xFF);
    }
    else
    {
        BSAssertFail();
    }
    pPC->SendMsgToPeer(pMsg);
    if (pGuild)
        pPC->SendGuildInfo();
}

// sub_5C8B00
void CGuildManager::OnGuildLeft(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    if (pPC->vf374())
    {
        CTimedJobManager* pTimedJobMgr = reinterpret_cast<CTimedJobManager*>(pPC->vf374());
        pTimedJobMgr->AddJob(2, 1, 259200, 1, 0, 0, 0, 0, 0, 0);
    }
    GuildJob_SendAck(pPC, 0xB0F1);
}

// sub_5C8D40. The log text is the address of the name's inline buffer (the guild names are
// shorter than 16 characters, so it is the name).
void CGuildManager::OnGuildJoined(trs_sm_guildjob* pJob)
{
    CGuild* pGuild = FindGuild((DWORD)pJob->m_dwSubjectID);
    if (!pGuild)
        return;
    std::string strGuild;
    pGuild->GetName(strGuild);
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwTarget);
    if (!pPC)
    {
        GetSingleton_CLogBuilder()->LogCharByID(strGuild.c_str(), pJob->m_dwParam2, 68, 0, 0);
        return;
    }
    GetSingleton_CLogBuilder()->LogChar(strGuild.c_str(), pPC, 68, 0, 0);
    pGuild->AttachPC(pPC);
    pPC->SendMsgToPeer(pPC->AllocMsgForPeer(0x34B3));
    g_GuildDataBuffer.m_nWritePos = 0;
    g_GuildDataBuffer.m_nReadPos = 0;
    CMsgStream& stream = g_PCDataStream;
    stream.AttachBuffer(&g_GuildDataBuffer);
    pGuild->Serialize(&stream, 0xFF);
    stream.DetachBuffer(&g_GuildDataBuffer);
    pPC->SendBufferSplit(&g_GuildDataBuffer, 0x3101);
    pPC->SendMsgToPeer(pPC->AllocMsgForPeer(0x34B4));
    CAlliance* pAlliance =
        GetSingleton_CGuildManager()->FindAlliance(pGuild->GetAllianceIDChecked());
    if (pAlliance)
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(0x3102);
        pAlliance->WriteToMsg(pMsg);
        pPC->SendMsgToPeer(pMsg);
    }
    if (pGuild->GetByte44())
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(0x3109);
        pGuild->WriteHostileWars(pMsg);
        pPC->SendMsgToPeer(pMsg);
    }
    pPC->SendGuildInfo();
}

// sub_5C8B90
void CGuildManager::OnMemberRemoved(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    GuildJob_SendAck(pPC, pJob->m_dwParam2 == 1 ? 0xB0F2 : 0xB0F4);
}

// sub_5C8FD0: the fee table is GUILD_LEVEL_UP_GOLD by the level before the level-up (the
// binary indexes 0xADE918 by the new level - 2).
void CGuildManager::OnGuildLevelUp(trs_sm_guildjob* pJob)
{
    DWORD_PTR dwGuildID = pJob->m_dwSubjectID;
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    CGuild* pGuild;
    if (!pPC || !(pGuild = FindGuild((DWORD)dwGuildID)))
    {
        BSAssertFail();
        return;
    }
    BYTE byLevel = CGuild::GetLevelChecked(pGuild);
    if (byLevel < 2 || byLevel > 5)
        BSAssertFail();
    if (byLevel < 2)
        byLevel = 2;
    else if (byLevel >= 5)
        byLevel = 5;
    pPC->OffsetGold(-GUILD_LEVEL_UP_GOLD[byLevel - 1], 5, 1, 0);
    pPC->BackupData(0x80, 0);
    GuildJob_SendAck(pPC, 0xB0FA);
    std::string strGuild;
    pGuild->GetName(strGuild);
    GetSingleton_CLogBuilder()->LogCharByID(strGuild.c_str(), (DWORD)GObj_Cast(pPC)->GetID64(),
                                            65, dwGuildID, byLevel);
}

// sub_5C91A0
void CGuildManager::OnJobAckB0F9(trs_sm_guildjob* pJob)
{
    DWORD_PTR dwGuildID = pJob->m_dwSubjectID;
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC || !FindGuild((DWORD)dwGuildID))
    {
        BSAssertFail();
        return;
    }
    GuildJob_SendAck(pPC, 0xB0F9);
}

// sub_5C9210
void CGuildManager::OnJobAckB0FC(trs_sm_guildjob* pJob)
{
    GuildJob_AckRequester<0xB0FC>(pJob);
}

// sub_5C9270
void CGuildManager::OnJobAckB0FD(trs_sm_guildjob* pJob)
{
    GuildJob_AckRequester<0xB0FD>(pJob);
}

// sub_5C9530
void CGuildManager::OnJobAckB104(trs_sm_guildjob* pJob)
{
    GuildJob_AckRequester<0xB104>(pJob);
}

// sub_5C9590
void CGuildManager::OnJobAckB105(trs_sm_guildjob* pJob)
{
    GuildJob_AckRequester<0xB105>(pJob);
}

// sub_5C95F0
void CGuildManager::OnJobAckB115(trs_sm_guildjob* pJob)
{
    GuildJob_AckRequester<0xB115>(pJob);
}

// sub_5C92D0: the strings are copied in the order guild name, master record name, player
// name; the text names the guild, the player and then the master record's name.
void CGuildManager::OnMasterTransferred(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    GuildJob_SendAck(pPC, 0xB103);
    CGuild* pGuild = FindGuild((DWORD)pJob->m_dwSubjectID);
    if (!pGuild)
        return;
    std::string strGuild;
    pGuild->GetName(strGuild);
    std::string strMaster(pGuild->m_pMasterRecord->CharName.c_str());
    std::string strPC(pPC->GetCharName());
    char szDesc[0x100];
    if (StringCchPrintfA(szDesc, 0x100, "[Guild : %s]GuildMaster : %s =====> %s",
                         strGuild.c_str(), strPC.c_str(), strMaster.c_str()))
    {
        BSAssertFail();
    }
    GetSingleton_CLogBuilder()->LogChar(szDesc, pPC, 85, 0, 0);
    CGObjPC* pMaster = GetSingleton_CGame()->FindPCByName(strMaster.c_str());
    if (pMaster)
        GetSingleton_CLogBuilder()->LogChar(szDesc, pMaster, 85, 0, 0);
}

// sub_5C9650: the guild ID is read before the CharID (the push order of the log call).
void CGuildManager::OnRequestB250Done(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    WORD wOpcode;
    BYTE byOperation;
    if (pJob->m_dwParam2 == 1)
    {
        wOpcode = 0xB250;
        byOperation = 78;
    }
    else
    {
        wOpcode = 0xB251;
        byOperation = 79;
    }
    GuildJob_SendAck(pPC, wOpcode);
    CGuild* pGuild = FindGuild((DWORD)pJob->m_dwSubjectID);
    if (!pGuild)
        return;
    std::string strGuild;
    pGuild->GetName(strGuild);
    DWORD dwGuildID = pPC->GetGuildID();
    GetSingleton_CLogBuilder()->LogCharByID(strGuild.c_str(), (DWORD)GObj_Cast(pPC)->GetID64(),
                                            byOperation, dwGuildID, 0);
}

// sub_5C97C0
void CGuildManager::OnNicknameUpdated(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB256);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteDword(pJob->m_dwSubjectID);
    pMsg->WriteBytes(&pJob->m_dwTarget, 4);
    *pMsg << pJob->m_strText.c_str();
    pPC->SendMsgToPeer(pMsg);
    char szDesc[0x404];
    sprintf_s(szDesc, 0x400, "GuildNick Updated to [%s] by [%s]", pJob->m_strText.c_str(),
              pPC->GetCharName());
    GetSingleton_CLogBuilder()->LogCharByID(szDesc, pJob->m_dwTarget, 80, 0, 0);
}

// sub_5C98E0
void CGuildManager::OnSPDonated(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    DWORD_PTR dwSP = pJob->m_dwParam2;
    pPC->OffsetSkillPoint((DWORD)-(int)dwSP, 0);
    pPC->BackupData(0x80, 0);
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB258);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteDword(dwSP);
    pPC->SendMsgToPeer(pMsg);
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 73, dwSP, 0);
}

// sub_5C99A0
void CGuildManager::OnMercenaryAttrPaid(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    CGuild* pGuild;
    if (!pPC || !(pGuild = pPC->m_pGuildMember))
    {
        BSAssertFail();
        return;
    }
    if (pGuild->IsMemberMaster((DWORD)GObj_Cast(pPC)->GetID64()) != 1)
        BSAssertFail();
    pPC->OffsetGold(-(__int64)pJob->m_dwParam1, 15, 1, 0);
    pPC->BackupData(0x80, 0);
    pPC->ApplyMercenaryGuildBonus();
    BYTE byAttr = (BYTE)pJob->m_dwParam3;
    BYTE byGuildAttr = pGuild->m_pRecord->MercenaryAttr;
    GetSingleton_CLogBuilder()->LogCharByID(NULL, (DWORD)GObj_Cast(pPC)->GetID64(), 84, byAttr,
                                            byGuildAttr);
}

// sub_5C9A80
void CGuildManager::OnSiegeAuthorityUpdated(trs_sm_guildjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    CGuild* pGuild;
    if (!pPC || !(pGuild = pPC->m_pGuildMember))
    {
        BSAssertFail();
        return;
    }
    if (pGuild->IsMemberMaster((DWORD)GObj_Cast(pPC)->GetID64()) != 1)
        BSAssertFail();
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB0FF);
    BYTE byAuthority = (BYTE)pJob->m_dwParam2;
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteDword(pJob->m_dwSubjectID);
    pMsg->WriteDword(pJob->m_dwParam1);
    pMsg->WriteBytes(&byAuthority, 1);
    pPC->SendMsgToPeer(pMsg);
    char szDesc[0x404];
    sprintf_s(szDesc, 0x400, "Guild Member[DBID: %d] Authority Updated to [%d] by [%s]",
              (DWORD)pJob->m_dwParam1, (DWORD)pJob->m_dwParam2, pPC->GetCharName());
    GetSingleton_CLogBuilder()->LogCharByID(szDesc, (DWORD)GObj_Cast(pPC)->GetID64(), 230, 0, 0);
}

// ---------------------------------------------------------------------------------------------
// Chunk 66: the guild requests of a player (0x5C63D0 .. 0x5C6FB0)

// sub_5C63D0
WORD CGuildManager::RequestLevelUp(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    if (pPC->GetLifeState() != 1)
        return 0x4C07;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    BYTE byLevel = CGuild::GetLevelChecked(pGuild);
    if (byLevel >= 5)
        return 0x4C21;
    WORD wResult = CGuild::CheckLevelUpCost(pPC, byLevel);
    if (wResult != 1)
        return wResult;
    return GuildReq_Result(SendGuildJobReq(0, NULL, pPC, 9, 0));
}

// sub_5C6480
WORD CGuildManager::RequestNotice(CGObjPC* pPC, const std::string* pTitle,
                                  const std::string* pText)
{
    if (!pPC)
        return 2;
    if (pPC->GetLifeState() != 1)
        return 0x4C07;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!CGuild::HasPermission((DWORD)pPC->GetID64(), pGuild, 16))
        return 0x4C1E;
    if (!pTitle->size() || pTitle->size() > 0x80)
        return 0x4C22;
    if (!pText->size() || pText->size() > 0x800)
        return 0x4C23;
    return GuildReq_Result(SendGuildJobReq((DWORD_PTR)pTitle->c_str(), NULL, pPC, 10,
                                           (DWORD_PTR)pText->c_str()));
}

// sub_5C6710
WORD CGuildManager::RequestLeaveAlliance(CGObjPC* pPC)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
    if (!dwAllianceID)
        return 0x4C2F;
    if (!GetSingleton_CGuildManager()->FindAlliance(dwAllianceID))
        return 0x4C2F;
    return GuildReq_Result(SendGuildJobReq((DWORD)pPC->GetID64(), NULL, pPC, 16, 0));
}

// sub_5C67A0
WORD CGuildManager::RequestKickAllianceGuild(CGObjPC* pPC, DWORD dwGuildID)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    DWORD dwAllianceID = pGuild->GetAllianceIDChecked();
    if (!dwAllianceID)
        return 0x4C2F;
    CAlliance* pAlliance = GetSingleton_CGuildManager()->FindAlliance(dwAllianceID);
    if (!pAlliance)
        return 0x4C2F;
    if (pGuild->GetID() != pAlliance->GetMasterGuildID())
        return 0x4C1E;
    if (!pAlliance->HasGuild(dwGuildID))
        return 0x4C30;
    return GuildReq_Result(SendGuildJobReq((DWORD)pPC->GetID64(), NULL, pPC, 17, dwGuildID));
}

// sub_5C6870. The hostile count is the low byte of the map's size.
WORD CGuildManager::RequestDisband(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    if ((BYTE)pGuild->m_mapHostile.size())
        return 0x4C46;
    if (pGuild->m_pLockMember)
        return 0x4C48;
    DWORD dwGuildID = pGuild->GetID();
    return GuildReq_Result(SendGuildJobReq(dwGuildID, NULL, pPC, 1, (DWORD)pPC->GetID64()));
}

// sub_5C69F0. The pairs go to the job as the value (a pointer).
WORD CGuildManager::RequestPermissions(GuildValuePairVector* pPairs, CGObjPC* pPC)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    if (!pGuild->CanApplyPermissions(*pPairs))
        return 0x4C4B;
    if (pGuild->m_pLockMember)
    {
        for (size_t i = 0; i < pPairs->size(); ++i)
        {
            if (pPairs->at(i).first == pGuild->m_dwLockCharID && !(pPairs->at(i).second & 8))
                return 0x4C4C;
        }
    }
    return GuildReq_Result(SendGuildJobReq((DWORD_PTR)pPairs, NULL, pPC, 20, 0));
}

// sub_5C6AC0
WORD CGuildManager::RequestMasterElection(CGObjPC* pPC)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (pGuild->HasMasterCandidate(0) == 1)                             // sub_5D1060
        return 0x4C37;
    GuildMember* pMaster = pGuild->FindMember(pGuild->m_pMasterRecord->CharID);
    if (!pMaster)
    {
        BSAssertFail();
        return 0x4C33;
    }
    if (!pMaster->m_dwState)
        return 0x4C33;
    AQ_GuildQuery* pJob = AQ_GuildQuery::Alloc();                       // sub_441900
    pJob->InitElectionCheck((CGuildMemberGS*)pGuild, pPC->GetJID());
    // GameDBJob_Post gives a job it cannot post back to its pool itself (the original returns
    // it a second time).
    if (GameDBJob_Post(pJob, 0))
        return 1;
    return 2;
}

// sub_5C6B60. The gold is compared as a signed 64-bit value with the zero-extended DWORD.
WORD CGuildManager::RequestWar(const std::string* pGuildName, CGObjPC* pPC,
                               const GUILD_WAR_REQUEST* pRequest)
{
    CGuild* pTarget = (CGuild*)GetSingleton_CGuildManager()->FindGuildByName(*pGuildName);
    if (!pTarget)
        return 0x4C25;
    CInstanceGuildMember* pMasterRecord = pTarget->m_pMasterRecord;
    if (!pMasterRecord)
        BSAssertFail();
    GuildMember* pMasterMember = pTarget->FindMember(pMasterRecord->CharID);
    if (!pMasterMember)
        BSAssertFail();
    CGObjPC* pMaster = (CGObjPC*)pMasterMember->m_pUser;
    if (!pMaster)
        return 0x4C60;
    CGObj* pMasterObj = GObj_Cast(pMaster);
    CGObj* pObj = GObj_Cast(pPC);
    Vector3 vMaster = { pMasterObj->m_WorldContext.m_fX, pMasterObj->m_WorldContext.m_fY,
                        pMasterObj->m_WorldContext.m_fZ };
    Vector3 vPC = { pObj->m_WorldContext.m_fX, pObj->m_WorldContext.m_fY,
                    pObj->m_WorldContext.m_fZ };
    WORD wMasterRegion;
    WORD wRegion;
    const WORD* pMasterRegion = pMasterObj->GetRegionID(&wMasterRegion);
    const WORD* pRegion = pObj->GetRegionID(&wRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vMaster, &vPC, pRegion, pMasterRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    if (!(sqrt((double)fSquare) <= 300.0))
        return 0x4C60;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return 0x4C0D;
    if (!pRequest || pRequest->bVictoryPointIndex >= 8)
        return 2;
    DWORD dwDuration = pRequest->dwDuration;
    if (dwDuration < 0x7FFFFFFF &&
        ((dwDuration & 0x7C00) > 0x7800 || (dwDuration & 0xF8000) > 0xB8000 ||
         (dwDuration & 0x3F00000) > 0x3200000))
    {
        return 2;
    }
    std::string strName;
    pGuild->GetName(strName);                                           // sub_5D0E60
    if (*pGuildName == strName)
        return 3;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    DWORD dwLodgedGold = pRequest->dwLodgedGold;
    if (pPC->GetRecord()->RemainGold < (__int64)dwLodgedGold)
        return 0x4C43;
    if (dwLodgedGold > 500000000)
        return 0x4C5E;
    if ((BYTE)pGuild->m_mapHostile.size() >= 50)
        return 0x4C3E;
    if ((BYTE)pTarget->m_mapHostile.size() >= 50)
        return 0x4C3F;
    if (pGuild->IsHostileGuild(pTarget->GetID()) == 1)
        return 0x4C3A;
    if (pGuild->GetAllianceIDChecked() &&
        pGuild->GetAllianceIDChecked() == pTarget->GetAllianceIDChecked())
    {
        return 0x4C41;
    }
    GOBJ_POSITION pos;
    if (GetSingleton_CFlagWorldManager()->HasWorld((const DWORD*)pPC->GetWorldID(&pos)) &&
        GetSingleton_CFlagWorldManager()->HasWorld((const DWORD*)pMaster->GetWorldID(&pos)))
    {
        return 0x4C79;
    }
    if (GetSingleton_CGameWorldMgr()->Sub5F6C90(*(DWORD*)pPC->GetWorldID(&pos)) ||
        GetSingleton_CGameWorldMgr()->Sub5F6C90(*(DWORD*)pMaster->GetWorldID(&pos)))
    {
        return 0x4C7A;
    }
    if (!trs_wait_response::Post(10, (DWORD_PTR)pRequest, pMaster, pPC->m_dwGameID,
                              pPC->GetGuildID(), 0, 0, 0))
    {
        return 3;
    }
    return 1;
}

// sub_5C6FB0
WORD CGuildManager::OnWarKill(CGObjChar* pAttacker, CGObjPC* pVictim, CGObjPC* pKiller)
{
    if (!pKiller || !pVictim || !pAttacker)
        return 2;
    CGuild* pKillerGuild = pKiller->m_pGuildMember;
    CGuild* pVictimGuild = pVictim->m_pGuildMember;
    if (!pKillerGuild || !pVictimGuild)
        return 2;
    GUILD_HOSTILE_ENTRY* pEntry = pVictimGuild->FindHostileEntry(pKillerGuild->GetID());
    if (!pEntry)
        return 0x4C40;
    SendWarKill(pEntry->pWar, pKiller, pVictim, pAttacker);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 86: the game server's part of the shared guild classes (ServerCommon\GuildCommon.h):
// the functions that use the shard DB tables or the game server's vote manager. The same source
// as SR_ShardManager's GuildCommonShard.cpp; in the binary linked inside GuildCommon.obj
// (CGuildCommon::vf01 0x5D05E0, vf02 0x5D0340).

namespace
{

// The shard's tables of the guild code.
const int GUILD_TABLE_GUILD         = 0x0B;
const int GUILD_TABLE_GUILDMEMBER   = 0x0C;
const int GUILD_TABLE_GPHISTORY     = 0x0F;

// Connections of the guild statements: 7 for procedures, 6 for selects.
const int GUILD_DB_CONN             = 7;
const int GUILD_DB_SELECT_CONN      = 6;

CDBTable* ShardTable(int nIndex)
{
    if (!g_pShardDB)
        BSAssertFail();
    return g_pShardDB->GetTable(nIndex);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CGuildCommon

// CGuildCommon::vf01 (0x5D05E0)
BOOL CGuildCommon::Initialize(CInstanceGuild* pRecord)
{
    if (m_pRecord || !pRecord->ID)
    {
        BSAssertFail();
        return FALSE;
    }
    m_pRecord = pRecord;

    CDBRecordList list;
    CDBTable* pMemberTable = ShardTable(GUILD_TABLE_GUILDMEMBER);
    if (!pMemberTable)
    {
        BSAssertFail();
        return FALSE;
    }
    char szSql[0xC00];
    if (StringCchPrintfA(szSql, 0xC00, "WHERE GuildID = %d", m_pRecord->ID))
    {
        BSAssertFail();
        return FALSE;
    }
    if (!pMemberTable->SelectWhere(szSql, GUILD_DB_SELECT_CONN, &list, 0))
    {
        CDBObjectList_DetachAndClear(&list, pMemberTable);
        return FALSE;
    }
    for (CDBRecordList::iterator it = list.begin(); it != list.end(); ++it)
    {
        CInstanceGuildMember* pMember = static_cast<CInstanceGuildMember*>(*it);
        AddMember(1, pMember, NULL);
        if (pMember->MemberClass == 0)
        {
            if (m_pMasterRecord)
                BSAssertFail();
            m_pMasterRecord = pMember;
        }
    }
    memset(szSql, 0, sizeof(szSql));
    list.clear();

    CDBTable* pHistoryTable = ShardTable(GUILD_TABLE_GPHISTORY);
    if (!pHistoryTable)
    {
        BSAssertFail();
        return FALSE;
    }
    if (StringCchPrintfA(szSql, 0xC00, "{?=CALL _DeleteGPHistory (%d)}", m_pRecord->ID))
    {
        BSAssertFail();
        return FALSE;
    }
    __int64 llValue = 0;
    int nExec = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(),
                                                     GUILD_DB_CONN, szSql,
                                                     DBEXEC_RETURN_INT | 1, &llValue);
    if (nExec & ~1)
    {
        BSAssertFail();
        return FALSE;
    }
    // BUG(SM-202): the same code as SR_ShardManager's: the result is zero-extended from its low
    // byte before it is compared with -3 and -1, so neither failure is ever logged.
    int nResult = (BYTE)llValue;
    if (nResult == -3)
    {
        LogPrintf(0x2000001, "Failed to delete gp history. Unknown DB Error[%d]. GuildID[%d]",
                  nExec, m_pRecord->ID);
        BSAssertFail();
        return FALSE;
    }
    if (nResult == -1)
    {
        LogPrintf(0x2000001, "Failed to delete gp history. Not found guild[%d]", m_pRecord->ID);
        BSAssertFail();
        return FALSE;
    }
    memset(szSql, 0, sizeof(szSql));
    if (StringCchPrintfA(szSql, 0xC00, "SELECT TOP 100 * FROM _GPHistory WHERE GuildID = %d AND "
                         "UsedTime >= ( GETDATE() - 30 ) ORDER BY ID DESC", m_pRecord->ID))
    {
        BSAssertFail();
        return FALSE;
    }
    if (!pHistoryTable->SelectCustom(std::string(szSql), GUILD_DB_SELECT_CONN, &list, 0))
    {
        CDBObjectList_DetachAndClear(&list, pHistoryTable);
        BSAssertFail();
        return FALSE;
    }
    for (CDBRecordList::iterator it = list.begin(); it != list.end(); ++it)
    {
        CInstanceGPHistory* pHistory = dynamic_cast<CInstanceGPHistory*>(*it);
        if (!pHistory || !AddGPHistory(pHistory, 0))
        {
            // The records already added to the history are released as well.
            CDBObjectList_DetachAndClear(&list, pHistoryTable);
            BSAssertFail();
            return FALSE;
        }
    }
    memset(szSql, 0, sizeof(szSql));
    list.clear();
    return TRUE;
}

// CGuildCommon::vf02 (0x5D0340): nothing without the shard DB. The candidate votes go back
// through the game server's vote manager (CVoteManager::RemoveVote, asserted singleton).
void CGuildCommon::Clear()
{
    if (!g_pShardDB)
        return;
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        GuildMember* pMember = it->second;
        GuildMember::FreePtr(pMember);
    }
    m_mapMember.clear();
    for (std::vector<CVote*>::iterator it = m_vecCandidate.begin(); it != m_vecCandidate.end();
         ++it)
    {
        GetSingleton_CVoteManager()->RemoveVote(*it);
    }
    m_vecCandidate.clear();
    m_mapHostile.clear();
    for (std::list<CInstanceGPHistory*>::iterator it = m_listGPHistory.begin();
         it != m_listGPHistory.end(); ++it)
    {
        ShardTable(GUILD_TABLE_GPHISTORY)->FreeRecord(*it);
    }
    m_listGPHistory.clear();
    if (m_pRecord)
    {
        ShardTable(GUILD_TABLE_GUILD)->FreeRecord(m_pRecord);
        m_pRecord = NULL;
    }
}

// CGuildCommon::HasMasterCandidate (0x5D1060): a candidate vote of the kind. The game server's
// copy takes no argument: every caller passes 0 and the binary compares the kind with 0.
BOOL CGuildCommon::HasMasterCandidate(BYTE bKey)
{
    for (std::vector<CVote*>::iterator it = m_vecCandidate.begin(); it != m_vecCandidate.end();
         ++it)
    {
        if ((*it)->m_byKind == bKey)
            return TRUE;
    }
    return FALSE;
}

// CGuildCommon::RemoveMasterCandidate (0x5D10B0; guild in eax, vote ID in edi): the first
// candidate vote with that ID.
void CGuildCommon::RemoveMasterCandidate(DWORD dwVoteID)
{
    for (std::vector<CVote*>::iterator it = m_vecCandidate.begin(); it != m_vecCandidate.end();
         ++it)
    {
        if ((*it)->m_dwID == dwVoteID)
        {
            m_vecCandidate.erase(it);
            return;
        }
    }
}

// CGuildCommon::PopGPHistory (0x5D1490): releases the bCount oldest entries (the back). The
// whole list size is tested for 0, its low byte against bCount.
void CGuildCommon::PopGPHistory(BYTE bCount)
{
    if (!bCount)
    {
        BSAssertFail();
        return;
    }
    size_t nSize = m_listGPHistory.size();
    if (!nSize || bCount > (BYTE)nSize)
    {
        BSAssertFail();
        return;
    }
    for (BYTE i = 0; i < bCount; ++i)
    {
        ShardTable(GUILD_TABLE_GPHISTORY)->FreeRecord(m_listGPHistory.back());
        m_listGPHistory.pop_back();
    }
}

// ---------------------------------------------------------------------------------------------
// GuildMember

// GuildMember::ReleaseRecord (0x5CFF00; member in edi): clears the user and the state and
// returns the record to the guild member table (nothing without the shard DB, the record
// pointer is cleared anyway).
void GuildMember::ReleaseRecord()
{
    m_pUser = NULL;
    m_dwState = (DWORD)-1;
    if (!m_pRecord)
        return;
    if (g_pShardDB)
        g_pShardDB->GetTable(GUILD_TABLE_GUILDMEMBER)->FreeRecord(m_pRecord);
    m_pRecord = NULL;
}

// ---------------------------------------------------------------------------------------------
// Chunk 107: the guild manager object, the last guild requests and the failed guild jobs

// 0xD6A994

// Inlined in sub_5C5B90 (the dynamic initializer of 0xCF6F68): the base (sub_5D15C0), the
// singleton step (an existing g_pGuildManager asserts), the vftable and the name map
// (sub_5CDAA0).
CGuildManager::CGuildManager()
{
}

// 0xCF6F68
CGuildManager g_GuildManager;

// sub_5C5760 (guild in esi; CGObjPC's siege world mask, the guild requests): while a siege runs
// (the siege manager asserted) TRUE for a guild that holds a fortress or has a request at one.
BOOL CGuild::IsInSiege(CGuildCommon* pGuild)
{
    CSiegeFortressMgr* pSiegeMgr = GetSingleton_CSiegeFortressMgr();
    if (!pSiegeMgr->IsSiegeRunning())
        return FALSE;
    if (HasFortress(pGuild))
        return TRUE;
    return GetSingleton_CSiegeFortressMgr()->FindRequestOfGuild(pGuild->GetID()) != NULL;
}

// sub_5D0FF0 (guild in eax; sub_5C7900): the guild has two of the five mercenary attributes
// (bits 0 .. 4 of MercenaryAttr); more than two asserts (and count).
BOOL CGuild::HasTwoMercenaryAttrs(CGuildCommon* pGuild)
{
    BYTE byAttr = pGuild->m_pRecord->MercenaryAttr;
    int nCount = (byAttr & 1) != 0;
    if (byAttr & 2)
        ++nCount;
    if (byAttr & 4)
        ++nCount;
    if (byAttr & 8)
        ++nCount;
    if (byAttr & 0x10)
        ++nCount;
    if (nCount > 2)
        BSAssertFail();
    return nCount >= 2;
}

// sub_5C6900 (player in edi, CharID pushed; 0xB103): 2 without a player, 3 for the player's
// own CharID (the 64-bit ID), 0x4C0D without a guild, 0x4C1E with a master vote running or
// when the player is not the master, 0x4C5D while the guild is in a siege, 0x4C55 while the
// player holds the entry kind 2 / 4, 0x4C1D for a CharID that is no member; else query type 19
// with the CharID.
WORD CGuildManager::RequestB103(CGObjPC* pPC, DWORD dwCharID)
{
    if (!pPC)
        return 2;
    if (pPC->GetID64() == (__int64)dwCharID)
        return 3;
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return 0x4C0D;
    if (pGuild->HasMasterCandidate(0) == 1)
        return 0x4C1E;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    if (CGuild::IsInSiege(pGuild))
        return 0x4C5D;
    if (pPC->HasTimedJob(TIMED_JOB_PENALTY, 4) == 1)
        return 0x4C55;
    if (!pGuild->FindMember(dwCharID))
        return 0x4C1D;
    return SendGuildJobReq(dwCharID, NULL, pPC, 19, 0) ? 1 : 2;
}

// sub_5C7880 (amount in edi, player in esi; 0xB258): skill points for the guild: 2 for no
// amount or no player, 0x4C07 for a player who is not alive, 0x4C0D without a guild, 2 above
// guild level 5, 0x4C32 for more than the player's remaining skill points; else query type 42
// with the player's CharID and the amount.
WORD CGuildManager::RequestB258(DWORD dwAmount, CGObjPC* pPC)
{
    if (!dwAmount || !pPC)
        return 2;
    if (pPC->GetLifeState() != 1)
        return 0x4C07;
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return 0x4C0D;
    if (CGuild::GetLevelChecked(pGuild) > 5)
        return 2;
    if (dwAmount > (DWORD)pPC->GetRemainSkillPoint())
        return 0x4C32;
    return SendGuildJobReq((DWORD)pPC->GetID64(), NULL, pPC, 42, dwAmount) ? 1 : 2;
}

// sub_5C7900 (attribute in bl, player in esi; 0xB259): the mercenary attribute of the guild:
// 0x4C0D without a guild, 0x4C52 below guild level 4, 0x4C1E when the player is not the
// master, 0x4C0C with less gold or 0x4C32 with fewer gathered GP than the attribute costs
// (GetMercenaryAttrCost), 2 for the attribute the guild has; a new bit: 0x4C54 when the bits
// overlap, 2 with two attributes already. Else query type 43 with the CharID, the old
// attributes and the new one.
WORD CGuildManager::RequestB259(BYTE byAttr, CGObjPC* pPC)
{
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return 0x4C0D;
    if (CGuild::GetLevelChecked(pGuild) < 4)
        return 0x4C52;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    DWORD dwGP;
    DWORD dwGold;
    CGuild::GetMercenaryAttrCost(&dwGP, byAttr, &dwGold);
    if (pPC->GetPCRecord()->RemainGold < (__int64)dwGold)
        return 0x4C0C;
    if ((DWORD)pGuild->m_pRecord->GatheredSP < dwGP)
        return 0x4C32;
    BYTE byCur = pGuild->m_pRecord->MercenaryAttr;
    if (byCur == byAttr)
        return 2;
    if (byAttr)
    {
        if (byCur & byAttr)
            return 0x4C54;
        if (CGuild::HasTwoMercenaryAttrs(pGuild) || byCur == (BYTE)(byAttr | byCur))
            return 2;
    }
    BYTE byOld = pGuild->m_pRecord->MercenaryAttr;
    return SendGuildJobReq((DWORD)pPC->GetID64(), (void*)byOld, pPC, 43, byAttr)
               ? 1 : 2;
}

// sub_5C7BB0 (authority in bl; player, CharID pushed; 0xB0FF): the siege authority of a
// member: 0x4C0D without a guild, 0x4C1E when the player is not the master, 0x4C5D while the
// guild is in a siege, 3 for an unknown member (0xFF). A new authority: 0x4C5A when the member
// has one, 0x4C58 for 1 (the commander), 0x4C5B for one other than 2 / 32 without a fortress,
// 0x4C59 when the guild has the limit (1; 2: 4, 32: 10) of it. Authority 0 (taken away):
// 0x4C58 from the commander, 0x4C5C from a member without one. Else query type 46.
WORD CGuildManager::RequestB0FF(BYTE byAuthority, CGObjPC* pPC, DWORD dwCharID)
{
    CGuildCommon* pGuild = pPC->Guild();
    if (!pGuild)
        return 0x4C0D;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x4C1E;
    if (CGuild::IsInSiege(pGuild))
        return 0x4C5D;
    BYTE byCur = pGuild->GetMemberSiegeAuthority(dwCharID);
    if (byCur == 0xFF)
        return 3;
    if (byAuthority)
    {
        if (byCur)
            return 0x4C5A;
        if (byAuthority == 1)
            return 0x4C58;
        if (byAuthority != 2 && byAuthority != 32 && !CGuild::HasFortress(pGuild))
            return 0x4C5B;
        DWORD dwLimit = 1;
        if (byAuthority == 2)
            dwLimit = 4;
        else if (byAuthority == 32)
            dwLimit = 10;
        if (pGuild->CountMembersWithSiegeAuthority(byAuthority) >= dwLimit)
            return 0x4C59;
    }
    else
    {
        if (byCur == 1)
            return 0x4C58;
        if (!byCur)
            return 0x4C5C;
    }
    return SendGuildJobReq(dwCharID, NULL, pPC, 46, byAuthority) ? 1 : 2;
}

// sub_5CCB50 (error in eax, job in ebx; query type 0): the failed guild creation: 0xB0F0 with
// the error to the requester (+2C, a JID) when he is online, then the char log 62 (the error)
// of the player or, when he is gone, of the CharID +34.
void CGuildManager::SendCreateFailed(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    SendErrorIfOnline(pPC, 0xB0F0, wError);
    if (pPC)
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 62, wError, 0);
    else
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 62, wError, 0);
}

// sub_5CCE50 (job in ecx, error pushed; query type 36): 0xB250 {2, error} to the requester when
// he is online; with 0x4C48 (the guild is locked) also the CharName of the member who holds
// the lock of the guild +24 (empty without the guild or the lock). eax: the send's result, or
// NULL without the player.
void CGuildManager::SendB250Failure(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB250);
    BYTE byResult = 2;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&wError, 2);
    if (wError == 0x4C48)
    {
        std::string strName;
        CGuildCommon* pGuild = GetSingleton_CGuildManager()->FindGuild((DWORD)pJob->m_dwSubjectID);
        if (pGuild && pGuild->m_pLockMember)
            strName.assign(pGuild->m_pLockMember->m_pRecord->CharName, 0, std::string::npos);
        *pMsg << strName.c_str();
    }
    pPC->SendMsgToPeer(pMsg);
}

// sub_5CC8D0 (error in ax, job in ecx; trs_wait_response::Fail with query types 5 / 6 / 10,
// trs_sm_guildjob's timeout / failure; was GuildManager_OnTrsFailed): the failed guild
// transaction answers the requester by its opcode and query type. 0x3080 (the questions): 5
// SendJoinFailed kind 0, 6 0xB0FB, 10 0xB110. 0xB8F7 (the shard manager's guild jobs): see
// the cases. Any other pair asserts.
void CGuildManager::OnTrsFailed(trs_wait_response* pJob, WORD wError)
{
    if (pJob->m_wOpcode == 0x3080)
    {
        switch (pJob->m_byQueryType)
        {
        case 5:
            SendJoinFailed(0, pJob, wError);
            break;
        case 6:
            WaitResponse_SendError<0xB0FB>(pJob, wError);
            break;
        case 10:
            WaitResponse_SendError<0xB110>(pJob, wError);
            break;
        default:
            BSAssertFail();
            break;
        }
        return;
    }
    if (pJob->m_wOpcode != 0xB8F7)
    {
        BSAssertFail();
        return;
    }
    switch (pJob->m_byQueryType)
    {
    case 0:
        SendCreateFailed(pJob, wError);
        break;
    case 1:
        WaitResponse_SendError<0xB0F1>(pJob, wError);
        break;
    case 2:
        SendJoinFailed(1, pJob, wError);
        break;
    case 3:
        WaitResponse_SendErrorByParam2<0xB0F2, 0xB0F4>(pJob, wError);
        break;
    case 9:
        WaitResponse_SendError<0xB0FA>(pJob, wError);
        break;
    case 10:
        WaitResponse_SendError<0xB0F9>(pJob, wError);
        break;
    case 11:
        WaitResponse_SendError<0xB0FB>(pJob, wError);
        break;
    case 16:
        WaitResponse_SendError<0xB0FC>(pJob, wError);
        break;
    case 17:
        WaitResponse_SendError<0xB0FD>(pJob, wError);
        break;
    case 19:
        WaitResponse_SendError<0xB103>(pJob, wError);
        break;
    case 20:
        WaitResponse_SendError<0xB104>(pJob, wError);
        break;
    case 30:
        WaitResponse_SendError<0xB113>(pJob, wError);
        break;
    case 33:
        WaitResponse_SendError<0xB115>(pJob, wError);
        break;
    case 36:
        SendB250Failure(pJob, wError);
        break;
    case 37:
        WaitResponse_SendFailure<0xB256>(pJob, wError);
        break;
    case 38:
        LogGuildCrestRegisterFailed(pJob);
        break;
    case 39:
        LogGuildCrestUnregisterFailed(pJob);
        break;
    case 40:
        LogCrestRegisterFailed(pJob);
        break;
    case 41:
        LogCrestUnregisterFailed(pJob);
        break;
    case 42:
        WaitResponse_SendFailure<0xB258>(pJob, wError);
        break;
    case 43:
        WaitResponse_SendFailure<0xB259>(pJob, wError);
        break;
    case 44:
        break;
    case 46:
        WaitResponse_SendFailure<0xB0FF>(pJob, wError);
        break;
    case 50:
        WaitResponse_SendError<0xB110>(pJob, wError);
        break;
    default:
        BSAssertFail();
        break;
    }
}

namespace
{

// The record of the fortress (+0x04; the callers assert it before each read).
inline CInstanceSiegeFortress* AssertedRecord(CInstanceSiegeFortress* pRecord)
{
    if (!pRecord)
        BSAssertFail();
    return pRecord;
}

}  // namespace

// sub_5C32B0
DWORD CSiegeFortressCommon::GetTempGuildID()
{
    return (DWORD)AssertedRecord(m_pRecord)->TempGuildID;
}

// sub_5C32D0
CSiegeFortress* CSiegeFortressMgr::FindFortressOfGuild(DWORD dwGuildID)
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
        if (!pRecord)
            BSAssertFail();
        BOOL bMatch;
        if (pFortress->GetRecord()->TempGuildID)
        {
            if (!pFortress->GetRecord())
                BSAssertFail();
            bMatch = (DWORD)pFortress->GetRecord()->TempGuildID == dwGuildID;
        }
        else
        {
            if (!pFortress->GetRecord())
                BSAssertFail();
            bMatch = (DWORD)pFortress->GetRecord()->GuildID == dwGuildID;
        }
        if (bMatch)
            return pFortress;
    }
    return NULL;
}

// sub_5C3380 (manager in eax, guild ID in ebx; the jobs of the kinds 6 / 7 / 8): the request of
// the guild at the first fortress that has one (each fortress asserted), NULL without one. The
// checked tree iterators are walked as plain iterators.
SiegeFortressRequest* CSiegeFortressMgr::FindRequestOfGuild(DWORD dwGuildID)
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress)
            BSAssertFail();
        SiegeFortressRequest* pRequest = pFortress->FindRequest(dwGuildID);
        if (pRequest)
            return pRequest;
    }
    return NULL;
}
