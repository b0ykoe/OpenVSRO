#include "SR_GameServer/TrainingCamp.h"

#include <stdlib.h>
#include <string.h>
#include <strsafe.h>

#include <map>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/DateTimeUtil.h"        // GM_GetLocalTimestamp
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/RefRecords.h"        // RefSkill
#include "ServerCommon/ShardDB.h"           // CShardDB::CheckSqlInjection
#include "SR_GameServer/AsyncQuery.h"          // AQ_TrainingCampQuery
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/GItemMonsterCapsule.h" // CReferenceData::FindSkillByCodeName
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPCTokenMap.h"      // Timestamp_GetSpanToNow
#include "SR_GameServer/MainProcess.h"

#include "SR_GameServer/Messenger.h"
#include <string>
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // AQ_CharDataLoader
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/Transaction.h"         // Transaction_NewMsg7C00
#include <set>
#include <vector>
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/InstanceItem.h"         // CGObjPC::GetRecord
#include "SR_GameServer/FleaMarket.h"          // CGObj::SendToRegion
#include "SR_GameServer/Game.h"                // CGame::FindPCByName
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGuildManager
#include "SR_GameServer/GameWorldExtern.h"     // CGame::FindPCByName
#include "SR_GameServer/GItemExpendable.h"     // CGObjPC::RegisterTimedJob
#include "SR_GameServer/TJ_PremiumKeeper.h"
#include "SR_GameServer/TimedJobManager.h"
#include "SR_GameServer/TradeMgr.h"            // trs_wait_response::Post
#include "SR_GameServer/AgentMsg.h"            // CAgentMsg
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"        // CGuildManager::CheckAllianceInvite
#include "SR_GameServer/Vote.h"

namespace
{

const WORD MSG_CAMP_B478_ACK = 0xB478;

// The errors of the camp requests (the checks of GObjPC.cpp use the same codes).
const WORD CAMP_ERROR_NOT_ALIVE     = 0x6807;

const WORD CAMP_ERROR_NO_CAMP       = 0x680B;

const WORD CAMP_ERROR_NOT_LEADER    = 0x6816;

const WORD CAMP_ERROR_BAD_NOTICE    = 0x6817;

}  // namespace

// sub_5E1110, sub_5E10B0, sub_5E10E0, sub_5E12A0, sub_5E12D0, sub_5E1300, sub_5E1330, sub_5E1360
template void WaitResponse_SendError<0xB471>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendErrorByParam2<0xB474, 0xB473>(trs_wait_response* pJob,
                                                             WORD wError);

template void WaitResponse_SendErrorByParam2<0xB475, 0xB476>(trs_wait_response* pJob,
                                                             WORD wError);

template void WaitResponse_SendError<0xB477>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB47A>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB47B>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB47C>(trs_wait_response* pJob, WORD wError);

template void WaitResponse_SendError<0xB47D>(trs_wait_response* pJob, WORD wError);

namespace
{

// ---------------------------------------------------------------------------------------------
// CTrainingCamp


const WORD MSG_CAMP_NOTIFY              = 0x3C80;

const WORD MSG_CAMP_CHAT_LOCAL          = 0x3026;

const WORD MSG_CAMP_B47E_ACK            = 0xB47E;

// The 0x3C80 kinds and the member fields of kind 5.
const BYTE CAMP_NOTIFY_MEMBER_JOINED    = 2;

const BYTE CAMP_NOTIFY_MEMBER_INFO      = 5;

const BYTE CAMP_NOTIFY_COMMENT          = 7;

const BYTE CAMP_MEMBER_STATUS           = 1;

const BYTE CAMP_MEMBER_MAX_LEVEL        = 2;

const BYTE CAMP_MEMBER_HONOR_POINT      = 3;

const BYTE CAMP_MEMBER_NAME             = 5;

const BYTE CAMP_MEMBER_CUR_LEVEL        = 6;

const BYTE CAMP_MEMBER_REFOBJID         = 7;

// The kinds of AQ_TrainingCampQuery.
const int CAMP_QUERY_HONOR_RANKS        = 0;

const int CAMP_QUERY_SAVE_UP_BUFF       = 1;

// The job state of a player whose name is his character name (else his nickname is shown).
const BYTE JOB_STATE_CHAR_NAME          = 4;

inline void Msg_WriteByte(CMsg* pMsg, BYTE byValue)
{
    pMsg->WriteBytes(&byValue, 1);
}

// The skill of an honor buff code: the skill (RefSkill) of the code name, NULL when the code
// is unknown or the entry holds none.
const RefSkill* FindHonorBuffSkill(const std::string& strCode)
{
    // The map find (sub_4956E0) of CReferenceData::FindSkillByCodeName, inlined here.
    const RefSkill* pSkill =
        GetSingleton_CGameReferenceData()->FindSkillByCodeName(strCode);
    return pSkill;
}

// The member keeps the player's world / layer, region and truncated position.
void StoreMemberPosition(TrainingCampMember* pMember, CGObjPC* pPC)
{
    const Vector3* pPos = pPC->GetPos();
    float x = pPos->x;
    float y = pPos->y;
    float z = pPos->z;
    WORD wRegionID = GObj_Cast(pPC)->m_WorldContext.m_wRegionID;
    GOBJ_POSITION pos;
    pMember->m_dw08 = *(DWORD*)GObj_Cast(pPC)->GetWorldID(&pos);
    pMember->m_aw0C[0] = wRegionID;
    pMember->m_aw0C[1] = (WORD)(int)x;
    pMember->m_aw0C[2] = (WORD)(int)y;
    pMember->m_aw0C[3] = (WORD)(int)z;
}

void WriteMemberPosition(CMsg* pMsg, TrainingCampMember* pMember)
{
    pMsg->WriteBytes(&pMember->m_dw08, 4);
    for (int i = 0; i < 4; ++i)
        pMsg->WriteBytes(&pMember->m_aw0C[i], 2);
}

// ---------------------------------------------------------------------------------------------
// Friend / Memo (the same code as SR_ShardManager's)


const unsigned int TABLE_FRIEND         = 0x14;

const unsigned int TABLE_MEMO           = 0x15;

}  // namespace

void Memo::WriteToMsg(CMsg* pMsg) const
{
    *pMsg << m_pRecord->FromCharName.c_str();
    pMsg->WriteBytes(&m_pRecord->RefObjID, 4);
    pMsg->WriteBytes(&m_dwNo, 4);
    pMsg->WriteBytes(&m_pRecord->Status, 1);
}

void Friend::ReleaseRecord()
{
    m_pPC = NULL;
    m_nState = 1;
    if (m_pRecord)
    {
        if (g_pShardDB)
            g_pShardDB->GetTable(TABLE_FRIEND)->FreeRecord(m_pRecord);
        m_pRecord = NULL;
    }
}

void Friend::WriteToMsg(CMsg* pMsg) const
{
    *pMsg << m_pRecord->FriendCharID << m_pRecord->FriendCharName.c_str()
          << m_pRecord->RefObjID << (BYTE)m_nState;
}

// sub_5DB200
void Friend::ReadFromMsg(CMsg* pMsg)
{
    CInstanceFriend* pRecord = m_pRecord;
    *pMsg >> pRecord->FriendCharID;
    *pMsg >> pRecord->FriendCharName;
    *pMsg >> pRecord->RefObjID;
    BYTE byState;
    *pMsg >> byState;
    m_nState = byState;
}

// Friend::vf00 (0x5DB0E0): the in-use byte (+8) cleared, ReleaseRecord (ResetForPool), back to
// the pool; else logged "Friend" and asserted.
void Friend::Release()
{
    PoolObject_Release(this, "Friend");
}

// Memo::vf00 (0x5DB160)
void Memo::Release()
{
    PoolObject_Release(this, "Memo");
}

void Memo::ReleaseRecord()
{
    if (m_pRecord)
    {
        if (g_pShardDB)
            g_pShardDB->GetTable(TABLE_MEMO)->FreeRecord(m_pRecord);
        m_pRecord = NULL;
    }
}

// sub_ACC430: the four rank codes, then the empty one. In the binary the first string is not
// put in its empty state before its assign (its capacity stays 0 from the zeroed data, so the
// assign allocates); the others are. The strings are the same.
std::string g_astrTrainingCampHonorBuffSkill[TRAINING_CAMP_HONOR_BUFF_COUNT] =
{
    "SKILL_TC_CROWN_BUFF_01",
    "SKILL_TC_GOLD_BUFF_01",
    "SKILL_TC_SILVER_BUFF_01",
    "SKILL_TC_COPPER_BUFF_01",
    ""
};

// sub_5DE6C0: the camp ID by sub_5E4390 as in SendChat.
void CTrainingCamp::SendMemberChanged(CTrainingCampCommon* pCamp, DWORD dwCharID, int nKind,
                                      DWORD dwValue)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C81);
    DWORD dwCampID = ((CGuildCommon*)(CGuild*)pCamp)->GetID();
    BYTE byOp = 5;
    BYTE byKind = (BYTE)nKind;
    pMsg->WriteBytes(&byOp, 1);
    pMsg->WriteBytes(&dwCampID, 4);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwValue, 4);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5DE760: the camp ID is read by the guild's sub_5E4390 (the record at +4, its ID +0x18).
void CTrainingCamp::SendChat(const std::string& strText, const std::string& strName,
                             CTrainingCampCommon* pCamp)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C81);
    DWORD dwCampID = ((CGuildCommon*)(CGuild*)pCamp)->GetID();
    BYTE byKind = 6;
    BYTE byValue = 16;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwCampID, 4);
    pMsg->WriteBytes(&byValue, 1);
    *pMsg << strName.c_str();
    *pMsg << strText.c_str();
    CMainProcess::SendToShardManager(pMsg);
}

TrainingCampMember* CTrainingCamp::FindMemberByName(CTrainingCampCommon* pCamp, const char* pszName)
{
    if (!pszName || lstrlenA(pszName) < 2)
        return NULL;

    for (TrainingCampMemberMap::iterator it = pCamp->m_mapMember.begin();
         it != pCamp->m_mapMember.end(); ++it)
    {
        TrainingCampMember* pMember = it->second;
        const char* pszMember = pMember->m_pRecord->CharName.c_str();
        int nLen = lstrlenA(pszName);
        if (CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszMember,
                           lstrlenA(pszMember), pszName, nLen) == CSTR_EQUAL)
            return pMember;
    }
    return NULL;
}

void CGObjPC::TrainingCampSub5DEE80()
{
    if (!this)
        return;
    CTrainingCampCommon* pCamp = m_pTrainingCamp;
    if (!pCamp)
        return;
    // Slot 224 (GetID64): its low DWORD is the CharID.
    TrainingCampMember* pMember = pCamp->FindMember((DWORD)GetID64());
    if (pMember)
        pMember->m_pUser = NULL;
}

// sub_5DD350: the creation date plus seven days minus now, in seconds (the CDateTime library
// of CTimeSpan / CDateTime); a negative span gives 0.
DWORD CTrainingCampCommon::GetFirstWeekSecondsLeft()
{
    CInstanceTrainingCamp* pCamp = m_pCamp;
    if (!pCamp)
        return 0;
    CTimeSpan week(604800);
    const TIMESTAMP_STRUCT& ts = pCamp->CreationDate;
    CDateTime dtEnd(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
    dtEnd += week;
    CDateTime dtNow = CDateTime::GetCurrent();
    LONG nSeconds = (dtEnd - dtNow).GetTotalSeconds();
    return nSeconds <= 0 ? 0 : (DWORD)nSeconds;
}

// sub_5DD3F0 (sub_5DD490 is a jump to it): the join date plus one day is not after now.
BOOL TrainingCampMember::IsPastFirstDay()
{
    if (!this || !m_pRecord)
        return FALSE;
    CTimeSpan day(86400);
    const TIMESTAMP_STRUCT& ts = m_pRecord->JoinDate;
    CDateTime dtEnd(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
    dtEnd += day;
    CDateTime dtNow = CDateTime::GetCurrent();
    return (dtEnd - dtNow).GetTotalSeconds() <= 0;
}

// sub_5DCB70
CTrainingCampCommon* CTrainingCampManager::FindCampByChar(DWORD dwCharID)
{
    TrainingCampCharMap::iterator it = m_mapCampByChar.find(dwCharID);
    if (it == m_mapCampByChar.end())
        return NULL;
    return it->second;
}

// sub_5E1860 (CharID in eax, manager pushed): FindCampByChar.
CTrainingCampCommon* CTrainingCampManager::FindCampByCharID(DWORD dwCharID)
{
    return FindCampByChar(dwCharID);
}

// sub_5DEDC0: the text buffer has 0x200 bytes.
WORD CTrainingCampManager::RequestCreate(CGObjPC* pPC)
{
    char szText[0x200];
    if (StringCchPrintfA(szText, 0x200, "CharName: %s (CurGold: %I64d)", pPC->GetCharName(),
                         pPC->GetRecord()->RemainGold))
    {
        BSAssertFail();
        return 2;
    }
    GetSingleton_CLogBuilder()->LogChar(szText, pPC, 103, 0, 0);
    return SendJobReq(0, pPC, NULL, 0, 0, 0) == 1 ? 1 : 2;
}

// sub_5DEEB0
WORD CTrainingCampManager::RequestRemoveMember(CGObjPC* pPC, TrainingCampMember* pMember,
                                               BYTE byKind)
{
    if (!pPC)
        return 2;
    if (!pPC->m_pTrainingCamp)
        return CAMP_ERROR_NO_CAMP;
    DWORD dwCharID = pMember->GetCharID();
    TrainingCampMember* pFound = pPC->m_pTrainingCamp->FindMember(dwCharID);
    if (!pFound)
        return 3;
    BOOL bTrainee = pFound->IsTrainee();
    return SendJobReq(3, pPC, pMember, dwCharID, byKind, bTrainee) == 1 ? 1 : 2;
}

// sub_5DEF20
WORD CTrainingCampManager::RequestGraduate(CGObjPC* pPC, TrainingCampMember* pMember,
                                           BYTE byKind, int nValue)
{
    if (!pPC)
        return 2;
    if (!pPC->m_pTrainingCamp)
        return CAMP_ERROR_NO_CAMP;
    DWORD dwCharID = pMember->GetCharID();
    if (byKind == 1)
    {
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 111, 0, 0);
    }
    else if (byKind == 0)
    {
        GetSingleton_CLogBuilder()->LogChar(pMember->GetName(), pPC, 112, 1, 0);
        GetSingleton_CLogBuilder()->LogCharByID(NULL, dwCharID, 112, 0, 0);
    }
    else
    {
        BSAssertFail();
        return 2;
    }
    return SendJobReq(4, pPC, pMember, dwCharID, byKind, nValue) == 1 ? 1 : 2;
}

// sub_5DF010
WORD CTrainingCampManager::SendRecruitBoard(CGObjPC* pPC)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_CAMP_B478_ACK);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->CopyPayloadFrom(m_pBoardMsg, 0);
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

// sub_5DF070: the strings go to the job as pointers to their characters.
WORD CTrainingCampManager::RequestNotice(CGObjPC* pPC, std::string* pText, std::string* pTitle)
{
    if (!pPC)
        return 2;
    if (pPC->GetLifeState() != 1)
        return CAMP_ERROR_NOT_ALIVE;
    CTrainingCampCommon* pCamp = pPC->m_pTrainingCamp;
    if (!pCamp)
        return CAMP_ERROR_NO_CAMP;
    if (!pCamp->IsMemberLeader((DWORD)pPC->GetID64()))
        return CAMP_ERROR_NOT_LEADER;
    size_t nTitle = pTitle->size();
    if (!nTitle || nTitle > 0x80)
        return CAMP_ERROR_BAD_NOTICE;
    size_t nText = pText->size();
    if (!nText || nText > 0x800)
        return CAMP_ERROR_BAD_NOTICE;
    return SendJobReq(7, pPC, NULL, (DWORD_PTR)pTitle->c_str(), (DWORD_PTR)pText->c_str(), 0) != 0
               ? 1 : 2;
}

// sub_5DF140
WORD CTrainingCampManager::RequestB471(CGObjPC* pPC)
{
    if (!pPC)
        return 2;
    CTrainingCampCommon* pCamp = pPC->m_pTrainingCamp;
    if (!pCamp)
        return CAMP_ERROR_NO_CAMP;
    if (!pCamp->IsMemberLeader((DWORD)pPC->GetID64()))
        return CAMP_ERROR_NOT_LEADER;
    return SendJobReq(1, pPC, NULL, pCamp->GetID(), 0, 0) == 1 ? 1 : 2;
}

// sub_5DF1B0
WORD CTrainingCampManager::RegisterBoardEntry(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckCampLeaderAction();
    if (wResult == 1)
        return SendBoardJob(pMsg, pPC, 16) != 0 ? 1 : 2;
    return wResult;
}

// sub_5DF1E0
WORD CTrainingCampManager::ChangeBoardEntry(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckCampLeader();
    if (wResult == 1)
        return SendBoardJob(pMsg, pPC, 17) != 0 ? 1 : 2;
    return wResult;
}

// sub_5DF210
WORD CTrainingCampManager::RemoveBoardEntry(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckCampLeader2();
    if (wResult == 1)
        return SendBoardJob(pMsg, pPC, 18) != 0 ? 1 : 2;
    return wResult;
}

// sub_5DF240
WORD CTrainingCampManager::AnswerApplication(CGObjPC* pPC, CMsg* pMsg)
{
    return SendBoardJob(pMsg, pPC, 19) != 0 ? 1 : 2;
}

// sub_5DF260
WORD CTrainingCampManager::Apply(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckCampApply();
    if (wResult != 1)
        return wResult;
    TrainingCampBoardRequest req;
    req.m_dw00 = pMsg->ReadForwardOnly<DWORD>();
    req.m_by08 = pPC->GetLevel();
    req.m_by09 = pPC->GetMaxLevel();
    const char* pszName = pPC->GetCharName();
    req.m_strText.assign(pszName, strlen(pszName));
    req.m_dw0C = pPC->GetRefObjID();
    req.m_dw04 = pPC->GetJID();
    return SendApplication(pPC, &req) ? 1 : 2;
}

// sMentorJobData_Write (0x5E2C80)
void TrainingCampBoardRequest::Write(CMsg* pMsg) const
{
    const char* pszText = m_strText.c_str();
    pMsg->WriteBytes(&m_dw00, 4);
    pMsg->WriteBytes(&m_dw04, 4);
    pMsg->WriteBytes(&m_by08, 1);
    pMsg->WriteBytes(&m_by09, 1);
    pMsg->WriteBytes(&m_dw0C, 4);
    *pMsg << pszText;
}

// sub_5DF3F0
BYTE CTrainingCampManager::SendApplication(CGObjPC* pPC, const TrainingCampBoardRequest* pReq)
{
    GetSingleton_COverlappedJobMgr();       // only asserted
    CMsg* pMsg = Transaction_NewMsg7C00(pPC->GetJID(), 0x747E);
    pReq->Write(pMsg);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_5DF430: the binary would write through the NULL result of a failed operator new.
int CTrainingCampManager::SendBoardJob(CMsg* pMsg, CGObjPC* pPC, BYTE byQueryType)
{
    if (!pPC)
        BSAssertFail();
    trs_sm_trainingcampjob* pJob = new trs_sm_trainingcampjob(pPC->m_dwGameID);
    pJob->m_byQueryType = byQueryType;
    pJob->m_dwRequester = pPC->GetJID();
    pJob->m_dwTarget = 0;
    pJob->m_dwParam1 = 0;
    switch (byQueryType)
    {
    case 16:
        pJob->m_RegInfo.ReadFromMsg(pMsg);
        pJob->m_RegInfo.m_dwID = 0xFFFFFFFF;
        pJob->m_RegInfo.m_dw04 = pPC->GetTrainingCampID();
        break;
    case 17:
        pJob->m_RegInfo.ReadFromMsg(pMsg);
        pJob->m_dwSubjectID = pJob->m_RegInfo.m_dwID;
        pJob->m_RegInfo.m_dw04 = pPC->GetTrainingCampID();
        break;
    case 18:
        pMsg->ReadDword(pJob->m_dwSubjectID);
        break;
    case 19:
        // The answer byte is read into the query type parameter, as in the binary.
        pMsg->Read(byQueryType);
        pJob->m_dwParam1 = byQueryType;
        pJob->m_dwSubjectID = pPC->GetJID();
        break;
    default:
        BSAssertFail();
        break;
    }
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult != 1)
    {
        pJob->OnFailure(2);
        delete pJob;
        return 0;
    }
    return nResult;
}

// The log texts of SendJobReq.
static const char* const CAMP_JOB_NO_CAMP_TO_JOIN =
    "can't find training camp to join! (CTrainingCampMamager::"
    "SendOlappedTrainingCampJobReqToSM())";

static const char* const CAMP_JOB_NO_CAMP_TO_LEAVE =
    "can't find training camp to leave! (maybe dismissed) (CTrainingCampMamager::"
    "SendOlappedTrainingCampJobReqToSM())";

static const char* const CAMP_JOB_NO_MEMBER =
    "invalid training camp member ptr! (CTrainingCampMamager::"
    "SendOlappedTrainingCampJobReqToSM())";

// sub_5DF5C0: the binary would write through the NULL result of a failed operator new.
int CTrainingCampManager::SendJobReq(BYTE byQueryType, CGObjPC* pPC, void* pArg,
                                     DWORD_PTR dwValue1, DWORD_PTR dwValue2, DWORD dwValue3)
{
    trs_sm_trainingcampjob* pJob = new trs_sm_trainingcampjob(pPC->m_dwGameID);
    pJob->m_byQueryType = byQueryType;
    CTrainingCampCommon* pCamp;
    TrainingCampMember* pMember = (TrainingCampMember*)pArg;
    CGObjPC* pUser;
    switch (byQueryType)
    {
    case 0:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        break;
    case 1:
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = dwValue1;
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        break;
    case 2:
    {
        pCamp = pPC->m_pTrainingCamp;
        if (!pCamp)
        {
            LogPrintf(0x1000000, CAMP_JOB_NO_CAMP_TO_JOIN);
            delete pJob;
            return 0;
        }
        CGObjPC* pTarget = (CGObjPC*)pArg;
        if (!pTarget->IsPC())
            BSAssertFail();
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwTarget = pTarget->GetJID();
        pJob->m_dwSubjectID = pCamp->GetID();
        pJob->m_dwParam1 = (DWORD)pPC->GetID64();
        pJob->m_dwParam2 = (DWORD)pTarget->GetID64();
        break;
    }
    case 3:
    case 4:
        pCamp = pPC->m_pTrainingCamp;
        if (!pCamp)
        {
            LogPrintf(0x1000000, CAMP_JOB_NO_CAMP_TO_LEAVE);
            delete pJob;
            return 0;
        }
        if (!pMember)
        {
            LogPrintf(0x1000000, CAMP_JOB_NO_MEMBER);
            delete pJob;
            return 0;
        }
        // The member's user slot holds the player in the game server.
        pUser = (CGObjPC*)pMember->m_pUser;
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwTarget = pUser ? pUser->GetJID() : 0;
        pJob->m_dwSubjectID = pCamp->GetID();
        pJob->m_dwParam3 = dwValue3;
        pJob->m_dwParam1 = dwValue1;
        pJob->m_dwParam2 = dwValue2;
        if (byQueryType == 3)
            pJob->m_strText.assign(pMember->GetName());
        else
            pJob->m_dwParam4 = pMember->IsTrainee();
        break;
    case 7:
        pCamp = pPC->m_pTrainingCamp;
        if (!pCamp)
        {
            LogPrintf(0x1000000, CAMP_JOB_NO_CAMP_TO_LEAVE);
            delete pJob;
            return 0;
        }
        pJob->m_dwRequester = pPC->GetJID();
        pJob->m_dwSubjectID = pCamp->GetID();
        pJob->m_dwParam1 = dwValue1;
        pJob->m_dwParam2 = dwValue2;
        break;
    default:
        delete pJob;
        return 0;
    }
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult != 1)
    {
        pJob->OnFailure(2);
        delete pJob;
        return 0;
    }
    return nResult;
}

// sub_5DF8B0
WORD CTrainingCampManager::Invite(CGObjPC* pTarget, CGObjPC* pPC, CTrainingCampCommon* pCamp)
{
    CLogBuilder* pLog = GetSingleton_CLogBuilder();
    pLog->LogChar(pTarget->GetCharName(), pPC, 107, 0, 0);
    if (trs_wait_response::Post(9, 0, pTarget, pPC->m_dwGameID, pCamp->GetID(), 0, 0, 0) != 1)
        return 2;
    return 1;
}

// sub_5E11B0
void CTrainingCampManager::SendJoinFailed(DWORD dwKind, trs_wait_response* pJob, WORD wError)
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
    GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 108, wError, dwKind);
    if (pRequester)
        pRequester->SendError(0xB472, wError);
    if (pTarget)
    {
        CMsg* pMsg = pTarget->AllocMsgForPeer(0x3C80);
        BYTE byKind = 10;
        BYTE byResult = 2;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&wError, 2);
        pTarget->SendMsgToPeer(pMsg);
    }
}

// sub_5DF910
void CTrainingCampManager::OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer)
{
    CGObjPC* pRequester = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwRequester);
    CGObjPC* pTarget = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwTarget);
    if (pJob->m_byQueryType != 9)
    {
        BSAssertFail();
        return;
    }
    if (!pRequester || !pTarget)
    {
        SendJoinFailed(0, pJob, pRequester != NULL ? 3 : 0x680C);
        return;
    }
    if (byAnswer == 1)
    {
        if (SendJobReq(2, pRequester, pTarget, 0, 0, 0) != 1)
            SendJoinFailed(0, pJob, 2);
    }
    else
    {
        SendJoinFailed(0, pJob, 0x6811);
    }
}

// sub_5DD8F0
void CTrainingCamp::CancelHonorBuffs(CGObjPC* pPC)
{
    for (int i = 0; i < TRAINING_CAMP_HONOR_BUFF_COUNT; ++i)
    {
        const std::string& strCode = g_astrTrainingCampHonorBuffSkill[i];
        const RefSkill* pSkill = reinterpret_cast<const RefSkill*>(FindHonorBuffSkill(strCode));
        if (pSkill)
        {
            pPC->m_SkillBlock.EndBuff(pSkill->ID);
        }
        else if (strCode.size())
        {
            LogPrintf(0x2000001, "[CancelHonorBuffSkill] pOfferingSkill is NULL!! (%s)",
                      strCode.c_str());
        }
    }
}

// sub_5DD9B0
BYTE CTrainingCamp::EngageHonorBuffs(CGObjPC* pPC)
{
    if (!m_pCamp)
        return (BYTE)LogPrintf(0x2000001, "m_pTrainingCampData is NULL!!");
    BYTE byRank = m_pCamp->Rank;
    for (int i = TRAINING_CAMP_HONOR_BUFF_COUNT - 1; i >= 0; --i)
    {
        const std::string& strCode = g_astrTrainingCampHonorBuffSkill[i];
        const RefSkill* pSkill = FindHonorBuffSkill(strCode);
        if (pSkill)
        {
            if (!pPC->m_SkillBlock.UseSkill(pSkill, 0, 0))
            {
                const RefSkill* pRef = pSkill;
                LogPrintf(0x2000001, "EngageBuffSkill Failed (%s)", pRef->Basic_Code.c_str());
            }
        }
        else if (strCode.size())
        {
            LogPrintf(0x2000001, "[EngageHonorBuffSkill] pOfferingSkill is NULL!! (%s)",
                      strCode.c_str());
        }
        if (byRank == i + 1)
            return byRank;
    }
    // The low byte of the address the loop ends at (the table 0xC67418).
    return 0x18;
}

// sub_5DE080
void CTrainingCamp::AddMemberAndNotify(CInstanceTrainingCampMember* pRecord,
                                       CDBRecordList* pBuffs)
{
    AddMember(1, pRecord, NULL, pBuffs);
    TrainingCampMember* pMember = FindMember(pRecord->CharID);
    CMsg* pMsg = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    Msg_WriteByte(pMsg, CAMP_NOTIFY_MEMBER_JOINED);
    pMember->WriteToMsg(pMsg);
    std::string strName;
    CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
    if (pPC)
    {
        const char* pszName;
        if (pPC->GetJobState() == JOB_STATE_CHAR_NAME)
            pszName = pPC->GetCharName();
        else
            pszName = pPC->GetNickName();
        strName.assign(pszName, strlen(pszName));
    }
    *pMsg << strName.c_str();
    BroadcastToLocalMember(pMsg, pRecord->CharID);
}

// sub_5DE2D0
BOOL CTrainingCamp::SendChatToLocal(const std::string& strText, const std::string& strName,
                                    BYTE byType)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_CAMP_CHAT_LOCAL);
    pMsg->WriteBytes(&byType, 1);
    *pMsg << strName.c_str();
    *pMsg << strText.c_str();
    return BroadcastToLocalMember(pMsg, 0);
}

// sub_5DD660
void CTrainingCamp::OnCommentChanged(CMsg* pMsg)
{
    std::string strTitle;
    std::string strComment;
    *pMsg >> strTitle;
    *pMsg >> strComment;
    TrainingCampRecord_SetCommentTitle(m_pCamp, std::string(strTitle));     // sub_5E3100
    TrainingCampRecord_SetComment(m_pCamp, std::string(strComment));        // sub_5E3050
    CMsg* pNotify = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    Msg_WriteByte(pNotify, CAMP_NOTIFY_COMMENT);
    *pNotify << strTitle.c_str();
    *pNotify << strComment.c_str();
    BroadcastToLocalMember(pNotify, 0);
}

// sub_5DD4F0
void CTrainingCamp::OnMemberValueChanged(CMsg* pMsg)
{
    DWORD dwCharID = pMsg->ReadForwardOnly<DWORD>();
    TrainingCampMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return;
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    CMsg* pNotify = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    Msg_WriteByte(pNotify, CAMP_NOTIFY_MEMBER_INFO);
    pNotify->WriteBytes(&dwCharID, 4);
    pNotify->WriteBytes(&byKind, 1);
    switch (byKind)
    {
    case CAMP_MEMBER_STATUS:
    {
        BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
        pMember->m_dwStatus = byValue;
        pNotify->WriteBytes(&byValue, 1);
        break;
    }
    case CAMP_MEMBER_MAX_LEVEL:
    {
        BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
        TrainingCampMemberRecord_SetMaxLevel(pMember->m_pRecord, byValue);  // sub_5E3280
        pNotify->WriteBytes(&byValue, 1);
        break;
    }
    case CAMP_MEMBER_HONOR_POINT:
    {
        int nValue = (int)pMsg->ReadForwardOnly<DWORD>();                   // sub_5E3200
        TrainingCampMemberRecord_SetHonorPoint(pMember->m_pRecord, nValue);
        pNotify->WriteBytes(&nValue, 4);
        break;
    }
    case CAMP_MEMBER_CUR_LEVEL:
    {
        BYTE byValue = pMsg->ReadForwardOnly<BYTE>();
        TrainingCampMemberRecord_SetCurLevel(pMember->m_pRecord, byValue);  // sub_5E3250
        pNotify->WriteBytes(&byValue, 1);
        break;
    }
    case CAMP_MEMBER_REFOBJID:
    {
        int nValue = (int)pMsg->ReadForwardOnly<DWORD>();
        TrainingCampMemberRecord_SetRefObjID(pMember->m_pRecord, nValue);   // sub_5E31B0
        pNotify->WriteBytes(&nValue, 4);
        break;
    }
    default:
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pNotify);
        return;
    }
    BroadcastToLocalMember(pNotify, 0);
}

// sub_5DE510
void CTrainingCamp::SetMemberName(DWORD dwCharID, std::string strName)
{
    TrainingCampMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
    {
        BSAssertFail();
        return;
    }
    CInstanceTrainingCampMember* pRecord = it->second->m_pRecord;
    pRecord->SetColumn(&InstanceTrainingCampMemberData::CharName,
                       std::string(strName.c_str()));                       // sub_5E2F90
    pRecord->ClearAllDirty();
    CMsg* pMsg = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    Msg_WriteByte(pMsg, CAMP_NOTIFY_MEMBER_INFO);
    pMsg->WriteBytes(&dwCharID, 4);
    Msg_WriteByte(pMsg, CAMP_MEMBER_NAME);
    *pMsg << strName.c_str();
    BroadcastToLocalMember(pMsg, 0);
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the slots of CTrainingCamp and its local broadcast

namespace
{

// 0xCF7150: the agent message of CTrainingCamp::BroadcastToLocalMember.
CAgentMsg s_CampAgentMsg;

}  // namespace

// CTrainingCamp::vf04 (0x5DD1B0): a jump to the base's slot.
void CTrainingCamp::WriteToMsg(CMsg* pMsg, BYTE byMask)
{
    CTrainingCampCommon::WriteToMsg(pMsg, byMask);
}

// CTrainingCamp::vf05 (0x5DD010): the member count (BYTE), then per member its data and the
// online player's name (GetCharName in job state 4, else GetNickName; empty when offline).
void CTrainingCamp::WriteMembersToMsg(CMsg* pMsg)
{
    BYTE byCount = (BYTE)m_mapMember.size();
    pMsg->WriteBytes(&byCount, 1);
    for (TrainingCampMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        TrainingCampMember* pMember = it->second;
        pMember->WriteToMsg(pMsg);
        std::string strName;
        CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
        if (pPC)
        {
            const char* pszName;
            if (pPC->GetJobState() == 4)
                pszName = pPC->GetCharName();
            else
                pszName = pPC->GetNickName();
            strName.assign(pszName, strlen(pszName));
        }
        *pMsg << strName.c_str();
    }
}

// CTrainingCamp::BroadcastToLocalMember (0x5DE1E0, __stdcall; the camp in a register): the
// agent message 0xCF7150 collects the client of every online member except the CharID; it is
// sent when there is at least one, then the packet is rewound and released. The release's
// result.
BOOL CTrainingCamp::BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptCharID)
{
    s_CampAgentMsg.Reset();
    int nCount = 0;
    for (TrainingCampMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        TrainingCampMember* pMember = it->second;
        CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
        if (!pPC)
            continue;
        if (dwExceptCharID && pMember->GetCharID() == dwExceptCharID)
            continue;
        if (pPC->GetClientContext())
        {
            s_CampAgentMsg.AddTargetClient(pPC->GetClientContext());
            ++nCount;
        }
        else
        {
            LogPrintf(0x2000001,
                      "CTrainingCamp::BroadcastToLocalMember() - Cant get client context "
                      "from PC!!!");
        }
    }
    if (nCount > 0)
        s_CampAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    return g_pBSNet->ReleaseMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// CTrainingCampManager

// sub_5DCAF0
void CTrainingCampManager::AddCampByChar(DWORD dwCharID, CTrainingCampCommon* pCamp)
{
    m_mapCampByChar.insert(TrainingCampCharMap::value_type(dwCharID, pCamp));
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the slots of CTrainingCampManager

// sub_5DEA20 (deleting destructor vf00 0x5DE9B0): the maps +0x20 / +0x14 go (sub_5DE9D0) before
// g_pTrainingCampManager is cleared; then ~CTrainingCampMgrCommon (sub_5E4680: its map +4).
// Nothing reads the pointer in between.
CTrainingCampManager::~CTrainingCampManager()
{
}

// CTrainingCampManager::vf01 (0x5DEAA0): the recruit board packet (opcode 0xFFFF; asserted when
// there is one), the base's Load and the honor rank query; then every member of every camp goes
// into the map +0x20.
BOOL CTrainingCampManager::Load()
{
    if (m_pBoardMsg)
        BSAssertFail();
    m_pBoardMsg = g_pBSNet->AllocMsg(FALSE);
    m_pBoardMsg->SetOpcode(0xFFFF);
    if (!CTrainingCampMgrCommon::Load() || !PostHonorRankQuery())
        return FALSE;
    for (std::map<DWORD, void*>::iterator it = m_mapCampByID.begin(); it != m_mapCampByID.end();
         ++it)
    {
        CTrainingCampCommon* pCamp = (CTrainingCampCommon*)it->second;
        for (TrainingCampMemberMap::iterator itMember = pCamp->m_mapMember.begin();
             itMember != pCamp->m_mapMember.end(); ++itMember)
        {
            m_mapCampByChar.insert(TrainingCampCharMap::value_type(itMember->first, pCamp));
        }
    }
    return TRUE;
}

// CTrainingCampManager::vf02 (0x5DEC40): the board packet is released, both maps are emptied
// (the camps are not freed; the base's Clear is not called).
void CTrainingCampManager::Clear()
{
    // BUG(GS-2790): the camps of the map +0x14 are dropped, not deleted.
    if (m_pBoardMsg)
    {
        g_pBSNet->ReleaseMsg(m_pBoardMsg);
        m_pBoardMsg = NULL;
    }
    m_mapCampByID.clear();
    m_mapCampByChar.clear();
}

// CTrainingCampManager::vf03 (0x5DEBD0): both maps emptied (the camps are not freed), then
// ClearAndLoad (0x441900, shared body); the process ends when that fails.
BOOL CTrainingCampManager::Reload()
{
    // BUG(GS-2790): the camps of the map +0x14 are dropped, not deleted.
    m_mapCampByID.clear();
    m_mapCampByChar.clear();
    if (!ClearAndLoad())
        exit(0);
    return TRUE;
}

// CTrainingCampManager::vf04 (0x5DECC0): a new CTrainingCamp loads the record (deleted on
// failure); an ID already in the map +0x14 is asserted (and kept); the camp joins the map. NULL
// for no record or a failed load. A failed operator new is not tested (the binary calls slot 1
// through NULL).
CTrainingCampCommon* CTrainingCampManager::AddCamp(CInstanceTrainingCamp* pCamp)
{
    if (!pCamp)
        return NULL;
    CTrainingCamp* pNew = new CTrainingCamp;
    if (!pNew->Load(pCamp))
    {
        delete pNew;
        return NULL;
    }
    // 0x5A2090 (named STL_tree_LowerBound_3 in the database) is a find.
    if (m_mapCampByID.find(pCamp->ID) != m_mapCampByID.end())
        BSAssertFail();
    m_mapCampByID.insert(std::map<DWORD, void*>::value_type(pCamp->ID, pNew));
    return pNew;
}

// sub_5E0E80
BOOL CTrainingCampManager::PostHonorRankQuery()
{
    AQ_TrainingCampQuery* pJob = AQ_TrainingCampQuery::Alloc();         // sub_441480
    BOOL bInitFailed;
    {
        std::string str("");
        bInitFailed = !pJob->Init(CAMP_QUERY_HONOR_RANKS, 0, 0, 0, &str, -1);
    }
    if (!bInitFailed)
    {
        CMainProcess* pMain = GetSingleton_CMainProcess();
        CTask* pTask = pMain->m_apOverlapTask[0];
        if (!pTask)
            BSAssertFail();
        else if (pMain->PostJobToTask(pJob, pTask))
            return TRUE;
        else
            pJob = NULL;                        // PostJobToTask released it
    }
    if (pJob)
        pJob->ReturnToPool();
    LogPrintf(0x1000000, "Failed TO Post AQ_TrainingCamp!");
    return FALSE;
}

// sub_5E1870
BOOL CTrainingCampManager::OnSaveUpBuffChanged(DWORD dwCharID, BYTE byKind)
{
    CTrainingCampCommon* pCamp = FindCampByCharID(dwCharID);
    if (!pCamp)
        return FALSE;
    TrainingCampMember* pMember = pCamp->FindMember(dwCharID);
    if (!pMember || !pMember->IsTrainee())
        return FALSE;

    DWORD dwOn;
    if (!byKind)
    {
        if (pMember->m_dwBuffType12 == 1)
            return FALSE;
        dwOn = 1;
    }
    else
    {
        if (!pMember->m_dwBuffType12)
            return FALSE;
        dwOn = (byKind == 1 || byKind == 7) ? 1 : 0;
    }
    pMember->m_dwBuffType12 = dwOn;
    if (byKind == 1 || !pMember->m_pRecord)
        return TRUE;

    TIMESTAMP_STRUCT tsStart;
    if (dwOn == 1)
    {
        GM_GetLocalTimestamp(&tsStart);
    }
    else
    {
        tsStart.year = 2000;
        tsStart.month = 1;
        tsStart.day = 1;
        tsStart.hour = 0;
        tsStart.minute = 0;
        tsStart.second = 0;
        // Not set by the binary (stack garbage); only copied into the record.
        tsStart.fraction = 0;
    }
    TrainingCampMemberBuffData* pBuff = pMember->m_vecBuff.at(0);
    if (!pBuff || !pBuff->m_pRecord)
        return FALSE;

    BYTE byBuffType = 0;
    switch (byKind)
    {
    case 0:
        byBuffType = 1;
        break;
    case 5:
    case 8:
    case 9:
        byBuffType = 0;
        break;
    case 7:
        byBuffType = 2;
        break;
    default:
        BSAssertFail();
        break;
    }
    CInstanceTrainingCampMember* pLeader = pCamp->m_pLeader;
    if (!pLeader)
        BSAssertFail();
    CInstanceTrainingCampBuffStatus* pStatus = pBuff->m_pRecord;
    int nOldPoint = pStatus->RemainBuffPoint;
    if (byBuffType == 0 || byBuffType == 1)
    {
        int nDonor = (byBuffType == 1) ? pLeader->CharID : 0;
        pStatus->SetColumn(&InstanceTrainingCampBuffStatusData::DonorCharID, nDonor);   // sub_44A330
        pStatus->SetColumn(&InstanceTrainingCampBuffStatusData::StartingTime, tsStart); // sub_5E2D90
        pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::RemainBuffPoint,
                                    0);                                                 // sub_44A300
    }
    pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::BuffType,
                                byBuffType);                                            // sub_5E2D60

    BOOL bPosted = FALSE;
    AQ_TrainingCampQuery* pJob;
    {
        char szPoint[0x10] = { 0 };
        // BUG(GS-1752): the string is the one character _itoa_s returns (0), not szPoint.
        std::string strPoint;
        strPoint.assign(1, (char)_itoa_s(nOldPoint, szPoint, sizeof(szPoint), 10)); // sub_5E25A0
        pJob = AQ_TrainingCampQuery::Alloc();                           // sub_441480
        if (pJob->Init(CAMP_QUERY_SAVE_UP_BUFF, dwCharID, 0, byKind, &strPoint, -1))
        {
            CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
            if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
                bPosted = TRUE;
            else
                pJob = NULL;                    // PostJobToTask released it
        }
        if (!bPosted)
            BSAssertFail();
    }
    if (bPosted)
        return TRUE;
    if (pJob)
        pJob->ReturnToPool();
    LogPrintf(0x1000000, "Failed TO Post AQ_TrainingCamp!");
    return FALSE;
}

// sub_5E03C0
void CTrainingCampManager::OnChat(CMsg* pMsg)
{
    CTrainingCamp* pCamp = FindCampByID(pMsg->ReadForwardOnly<DWORD>());
    if (!pCamp)
    {
        pMsg->SkipRemaining();
        return;
    }
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    std::string strName;
    std::string strText;
    *pMsg >> strName;
    *pMsg >> strText;
    pCamp->SendChatToLocal(strText, strName, byType);
}

// sub_5E0940
void CTrainingCampManager::OnRequestAnswer(CMsg* pMsg)
{
    DWORD dwJID;
    BYTE byValue1;
    BYTE byValue2;
    *pMsg >> dwJID;
    *pMsg >> byValue1;
    *pMsg >> byValue2;
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC)
    {
        CMsg* pAck = pPC->AllocMsgForPeer(MSG_CAMP_B47E_ACK);
        pAck->WriteBytes(&byValue1, 1);
        pAck->WriteBytes(&byValue2, 1);
        pPC->SendMsgToPeer(pAck);
    }
    pMsg->SkipRemaining();
}

// sub_5E0900
void CTrainingCampManager::OnCommentChanged(CMsg* pMsg)
{
    CTrainingCamp* pCamp = FindCampByID(pMsg->ReadForwardOnly<DWORD>());
    if (pCamp)
        pCamp->OnCommentChanged(pMsg);
    else
        pMsg->SkipRemaining();
}

// sub_5E0C40
void CTrainingCampManager::OnMemberValueChanged(CMsg* pMsg)
{
    CTrainingCamp* pCamp = FindCampByID(pMsg->ReadForwardOnly<DWORD>());
    if (pCamp)
        pCamp->OnMemberValueChanged(pMsg);
    else
        pMsg->SkipRemaining();
}

// sub_5E04F0 (packet in eax, manager pushed; sub_5E0190): camp ID (forward only). The members
// leave the map +0x20 (by CharID), the camp tells its members (NotifyDisbanded), is deleted
// (slot 0, flag 1) and leaves the map +0x14. Nothing for an unknown camp.
void CTrainingCampManager::OnCampDisbanded(CMsg* pMsg)
{
    DWORD dwCampID = pMsg->ReadForwardOnly<DWORD>();
    std::map<DWORD, void*>::iterator itCamp = m_mapCampByID.find(dwCampID);
    if (itCamp == m_mapCampByID.end())
        return;
    CTrainingCamp* pCamp = (CTrainingCamp*)itCamp->second;
    for (TrainingCampMemberMap::iterator it = pCamp->m_mapMember.begin();
         it != pCamp->m_mapMember.end(); ++it)
    {
        TrainingCampCharMap::iterator itChar = m_mapCampByChar.find(it->first);
        if (itChar != m_mapCampByChar.end())
            m_mapCampByChar.erase(itChar);
    }
    pCamp->NotifyDisbanded();
    if (pCamp)
        delete pCamp;
    m_mapCampByID.erase(itCamp);
}

// sub_5E08C0 (packet in eax, manager pushed; sub_5E0190): camp ID (forward only); the camp's
// OnMemberPosition, or the rest of the packet is skipped.
void CTrainingCampManager::OnMemberPosition(CMsg* pMsg)
{
    CTrainingCamp* pCamp = FindCampByID(pMsg->ReadForwardOnly<DWORD>());
    if (pCamp)
        pCamp->OnMemberPosition(pMsg);
    else
        pMsg->SkipRemaining();
}

// sub_5E0C80
void CTrainingCampManager::OnMemberNameUpdated(CMsg* pMsg)
{
    DWORD dwCampID;
    DWORD dwCharID;
    std::string strName;
    *pMsg >> dwCampID;
    *pMsg >> dwCharID;
    *pMsg >> strName;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
    {
        pMsg->SkipRemaining();
        return;
    }
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    if (!pCamp)
    {
        BSAssertFail();
        return;
    }
    pCamp->SetMemberName(dwCharID, strName);
}

// sub_5E06D0
void CTrainingCampManager::OnCampCreated(CMsg* pMsg)
{
    DWORD dwCampID = pMsg->ReadForwardOnly<DWORD>();
    CInstanceTrainingCamp* pRecord = CTrainingCamp::DBLoadCamp(dwCampID);    // sub_5E4970
    if (!pRecord)
    {
        LogPrintf(0x2000001, "LoadTrainingCamp Data Failed!! TrainingCampID[%d]", dwCampID);
        return;
    }
    AddCamp(pRecord);
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    for (TrainingCampMemberMap::iterator it = pCamp->m_mapMember.begin();
         it != pCamp->m_mapMember.end(); ++it)
    {
        m_mapCampByChar.insert(TrainingCampCharMap::value_type(it->first, pCamp));
    }
}

// sub_5DCDE0. The member's user slot holds the player in the game server.
void CTrainingCamp::AttachPC(CGObjPC* pPC)
{
    if (!pPC)
        return;
    TrainingCampMember* pMember = FindMember((DWORD)GObj_Cast(pPC)->GetID64());
    if (!pMember)
        return;
    pMember->m_pUser = (CUser*)pPC;
    pPC->m_pTrainingCamp = this;
    StoreMemberPosition(pMember, pPC);
}

// sub_5DD4A0 (packet in eax, camp in ebx; sub_5E08C0): CharID, world / layer, region and the
// three WORD coordinates (all forward only) into the member, then BroadcastMemberPosition.
// Nothing for an unknown member (the rest of the packet stays unread).
void CTrainingCamp::OnMemberPosition(CMsg* pMsg)
{
    TrainingCampMember* pMember = FindMember(pMsg->ReadForwardOnly<DWORD>());
    if (!pMember)
        return;
    pMember->m_dw08 = pMsg->ReadForwardOnly<DWORD>();
    pMember->m_aw0C[0] = pMsg->ReadForwardOnly<WORD>();
    pMember->m_aw0C[1] = pMsg->ReadForwardOnly<WORD>();
    pMember->m_aw0C[2] = pMsg->ReadForwardOnly<WORD>();
    pMember->m_aw0C[3] = pMsg->ReadForwardOnly<WORD>();
    BroadcastMemberPosition(pMember);
}

// sub_5DDAF0 (camp in eax; sub_5E04F0): 0x3C80 {1} to the local members, then for every
// member the log 102 (CharID, leader flag) and its online player loses the camp (+0x1CCC; a
// leader also its honor buffs). The member is asserted only after the log has read it.
void CTrainingCamp::NotifyDisbanded()
{
    CMsg* pMsg = GameMsg_Alloc(0x3C80);
    BYTE byKind = 1;
    pMsg->WriteBytes(&byKind, 1);
    BroadcastToLocalMember(pMsg, 0);
    for (TrainingCampMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        TrainingCampMember* pMember = it->second;
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        DWORD dwRank0 = pMember->IsLeader();
        pLog->LogCharByID(NULL, pMember->GetCharID(), 102, dwRank0, 0);
        if (!pMember)
        {
            BSAssertFail();
            continue;
        }
        CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
        if (pPC)
        {
            pPC->m_pTrainingCamp = NULL;
            if (pMember->IsLeader())
                CancelHonorBuffs(pPC);
        }
    }
}

// sub_5DCE80
void CTrainingCamp::OnMemberMoved(CGObjPC* pPC)
{
    if (!pPC)
        return;
    TrainingCampMember* pMember = FindMember((DWORD)GObj_Cast(pPC)->GetID64());
    if (!pMember)
        return;
    StoreMemberPosition(pMember, pPC);
    BroadcastMemberPosition(pMember);
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x7C81);
    DWORD dwCharID = pMember->GetCharID();
    DWORD dwCampID = GetID();
    BYTE byKind = 13;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwCampID, 4);
    pMsg->WriteBytes(&dwCharID, 4);
    WriteMemberPosition(pMsg, pMember);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5DE340
void CTrainingCamp::BroadcastMemberPosition(TrainingCampMember* pMember)
{
    if (!pMember)
    {
        BSAssertFail();
        return;
    }
    std::string strName;
    CGObjChar* pChar = (CGObjChar*)pMember->m_pUser;
    if (pChar)
    {
        const char* pszName = GObj_Cast(pChar)->GetJobState() == 4
                                  ? GObj_Cast(pChar)->GetCharName()
                                  : GObj_Cast(pChar)->GetNickName();
        strName.assign(pszName, strlen(pszName));
    }
    CMsg* pMsg = GameMsg_Alloc(0x3C80);
    DWORD dwCharID = pMember->GetCharID();
    BYTE byKind = 13;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwCharID, 4);
    *pMsg << strName.c_str();
    WriteMemberPosition(pMsg, pMember);
    BroadcastToLocalMember(pMsg, pMember->GetCharID());
}

// sub_5DE820
int CTrainingCamp::ReloadMemberBuffs(DWORD dwCharID)
{
    CDBRecordList listBuffs;
    TrainingCampMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return 0;
    if (!pMember->IsMentor())
    {
        if (!DBLoadMemberBuffs(GetID(), &listBuffs, dwCharID))
            BSAssertFail();
    }
    pMember->LoadBuffs(&listBuffs);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// TrainingCampMember (the game server's members)

// sub_5E3A20
int TrainingCampMember::CountDonorBuffs()
{
    int nCount = 0;
    DWORD nSize = (DWORD)m_vecBuff.size();
    if (nSize <= 1)
        return nCount;
    for (DWORD i = 1; i < nSize; ++i)
    {
        TrainingCampMemberBuffData* pBuff = m_vecBuff.at(i);
        if (!pBuff)
        {
            LogPrintf(0x2000000, "Invalid TrainingCampMemberBuffData Ptr");
            return -1;
        }
        CInstanceTrainingCampBuffStatus* pRecord = pBuff->m_pRecord;
        if (!pRecord)
        {
            LogPrintf(0x2000000, "Invalid CInstanceTrainingCampBuffStatus Ptr");
            return -1;
        }
        if (pRecord->BuffType == 4 && pRecord->DonorCharID)
            ++nCount;
    }
    return nCount;
}

// 0x5E3AB0
BOOL TrainingCampMember::IsSaveUpBuffType2()
{
    TrainingCampMemberBuffData* pBuff = GetSaveUpBuff();
    if (!pBuff)
        return 0;
    return pBuff->m_pRecord->BuffType == 2;
}


// ---------------------------------------------------------------------------------------------
// Chunk 59: the answers of the shard manager to the camp jobs (0x5DF9B0 .. 0x5E0180)

namespace
{

// The answer packet {1} of a camp job to the player.
CMsg* CampJob_NewAnswer(CGObjPC* pPC, WORD wOpcode)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(wOpcode);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    return pMsg;
}

}  // namespace

// sub_5DCBD0
CMsg* CTrainingCampManager::NewCampNotify18()
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_CAMP_NOTIFY);
    BYTE byKind = 18;
    pMsg->WriteBytes(&byKind, 1);
    return pMsg;
}

// sub_5DF9B0
void CTrainingCampManager::OnJobResult(trs_sm_trainingcampjob* pJob)
{
    switch (pJob->m_byQueryType)
    {
    case 0:
        OnCampCreated(pJob);
        break;
    case 1:
        OnJoinRequested(pJob);
        break;
    case 2:
        OnMemberJoined(pJob);
        break;
    case 3:
        OnMemberLeft(pJob);
        break;
    case 4:
        OnGraduated(pJob);
        break;
    case 7:
        OnCampLeft(pJob);
        break;
    case 0x10:
        OnBoardRegistered(pJob);
        break;
    case 0x11:
        OnBoardChanged(pJob);
        break;
    case 0x12:
        OnBoardRemoved(pJob);
        break;
    case 0x13:
        OnApplicationAnswered(pJob);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_5DFCC0: the text buffer has 260 bytes, the format is limited to 0x100.
void CTrainingCampManager::OnCampCreated(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 104, 0, 0);
        return;
    }
    __int64 nOldGold = pPC->GetRecord()->RemainGold;
    pPC->PayGold100000();
    char szText[260];
    if (StringCchPrintfA(szText, 0x100, "Gold: %I64d ==> %I64d", nOldGold,
                         pPC->GetRecord()->RemainGold))
        BSAssertFail();
    GetSingleton_CLogBuilder()->LogChar(szText, pPC, 104, 1, 0);
    CMsg* pMsg = CampJob_NewAnswer(pPC, 0xB470);
    CTrainingCamp* pCamp = FindCampByID((DWORD)pJob->m_dwParam2);
    if (pCamp)
    {
        pCamp->AttachPC(pPC);
        pCamp->WriteToMsg(pMsg, 0xFF);
    }
    else
    {
        BSAssertFail();
    }
    pPC->SendMsgToPeer(pMsg);
}

// sub_5DFA80
void CTrainingCampManager::OnJoinRequested(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    if (pPC->vf374())
        reinterpret_cast<CTimedJobManager*>(pPC->vf374())->AddJob(2, 7, 0, 0, 0, 0, 0, 0, 0, 0);
    pPC->SendMsgToPeer(CampJob_NewAnswer(pPC, 0xB471));
}

// sub_5DFE10
void CTrainingCampManager::OnMemberJoined(trs_sm_trainingcampjob* pJob)
{
    DWORD_PTR dwCampID = pJob->m_dwSubjectID;
    CTrainingCamp* pCamp = FindCampByID((DWORD)dwCampID);
    if (!pCamp)
        return;
    CGObjPC* pTarget = CGame::FindPCByJID(pJob->m_dwTarget);
    if (!pTarget)
    {
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam2, 106, dwCampID, 0);
        return;
    }
    GetSingleton_CLogBuilder()->LogChar(NULL, pTarget, 106, dwCampID, 0);
    CMsg* pMsg = pTarget->AllocMsgForPeer(MSG_CAMP_NOTIFY);
    BYTE byKind = 10;
    BYTE byResult = 1;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byResult, 1);
    pCamp->AttachPC(pTarget);
    pCamp->WriteToMsg(pMsg, 0xFF);
    pTarget->SendMsgToPeer(pMsg);
    pCamp->OnMemberMoved(pTarget);
}

// sub_5DFB10
void CTrainingCampManager::OnMemberLeft(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg;
    if (pJob->m_dwParam2 == 1)
    {
        pMsg = CampJob_NewAnswer(pPC, 0xB474);
    }
    else
    {
        if (pJob->m_dwParam3 == 1)
            pPC->RegisterTimedJob(2, 8, 0, 0, 0, 0, 0, 0, 0, 0);
        pMsg = CampJob_NewAnswer(pPC, 0xB473);
    }
    pPC->SendMsgToPeer(pMsg);
    if (pJob->m_dwParam2 == 1)
    {
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 109, 0, 0);
    }
    else if (pJob->m_dwParam2 == 2)
    {
        GetSingleton_CLogBuilder()->LogChar(pJob->m_strText.c_str(), pPC, 110, 1, 0);
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 110, 0, 0);
    }
    else
    {
        BSAssertFail();
    }
}

// sub_5DFC30
void CTrainingCampManager::OnGraduated(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg;
    if (pJob->m_dwParam2 == 1)
    {
        if (pJob->m_dwParam4 == 1)
            pPC->OffsetExpPoint(0, 2000000, 0, 0, 0, 0);
        pMsg = CampJob_NewAnswer(pPC, 0xB475);
    }
    else
    {
        pMsg = CampJob_NewAnswer(pPC, 0xB476);
    }
    pPC->SendMsgToPeer(pMsg);
}

// sub_5DFF00
void CTrainingCampManager::OnCampLeft(trs_sm_trainingcampjob* pJob)
{
    DWORD_PTR dwCampID = pJob->m_dwSubjectID;
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC || !FindCampByID((DWORD)dwCampID))
    {
        BSAssertFail();
        return;
    }
    pPC->SendMsgToPeer(CampJob_NewAnswer(pPC, 0xB477));
}

// sub_5DFF70
void CTrainingCampManager::OnBoardRegistered(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        CMsg* pMsg = NewCampNotify18();
        pMsg->WriteDword(pJob->m_dwSubjectID);
        CMainProcess::SendToShardManager(pMsg);
        return;
    }
    CMsg* pMsg = CampJob_NewAnswer(pPC, 0xB47A);
    pJob->m_RegInfo.WriteToMsg(pMsg);
    CTrainingCampCommon* pCamp = pPC->m_pTrainingCamp;
    if (!pCamp)
        BSAssertFail();
    int nGraduateCount = pCamp->GetGraduateCount();
    pMsg->WriteBytes(&nGraduateCount, 4);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5E0020
void CTrainingCampManager::OnBoardChanged(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        CMsg* pMsg = NewCampNotify18();
        pMsg->WriteDword(pJob->m_dwSubjectID);
        CMainProcess::SendToShardManager(pMsg);
        return;
    }
    CMsg* pMsg = CampJob_NewAnswer(pPC, 0xB47B);
    pJob->m_RegInfo.WriteToMsg(pMsg);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5E00B0
void CTrainingCampManager::OnBoardRemoved(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg = CampJob_NewAnswer(pPC, 0xB47C);
    pMsg->WriteDword(pJob->m_dwSubjectID);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5E0120
void CTrainingCampManager::OnApplicationAnswered(trs_sm_trainingcampjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg = CampJob_NewAnswer(pPC, 0xB47D);
    pMsg->CopyPayloadFrom(&pJob->m_Msg, 1);
    pPC->SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// CTrainingCampCommon (the game server's member)

// sub_5E44E0 (camp in esi): the record is asserted, then read anyway.
int CTrainingCampCommon::GetGraduateCount()
{
    if (!m_pCamp)
        BSAssertFail();
    return m_pCamp->GraduateCount;
}

// sub_5E3760: the sum is tested before the record setter (TrainingCampMemberRecord_
// SetHonorPoint, dirty group 3); a negative sum asserts and leaves the record unchanged.
int TrainingCampMember::AddHonorPoint(int nOffset)
{
    if (!m_pRecord)
    {
        BSAssertFail();
        return 0;
    }
    if (m_pRecord->HonorPoint + nOffset < 0)
        BSAssertFail();
    else
        TrainingCampMemberRecord_SetHonorPoint(m_pRecord, m_pRecord->HonorPoint + nOffset);
    return m_pRecord->HonorPoint;
}

// sub_5E43A0
BYTE CTrainingCampCommon::GetRank()
{
    if (m_pCamp)
        return m_pCamp->Rank;
    return 5;
}

// ---------------------------------------------------------------------------------------------
// Chunk 62

// sub_5DCC10
CGuildCommon* CGuildManager::FindGuildByMember(DWORD dwCharID)
{
    if (!dwCharID)
        return NULL;
    for (GuildMap::iterator it = m_mapGuild.begin(); it != m_mapGuild.end(); ++it)
    {
        CGuildCommon* pGuild = it->second;
        if (pGuild && pGuild->FindMember(dwCharID))
            return pGuild;
    }
    return NULL;
}

// sub_5DD1C0
void CTrainingCamp::WriteRankingEntry(CMsg* pMsg, DWORD dwRank, BYTE byValue)
{
    if (!m_pCamp)
        BSAssertFail();
    CInstanceTrainingCampMember* pLeader = m_pLeader;
    std::string strGuildName;
    CGuildCommon* pGuild = GetSingleton_CGuildManager()->FindGuildByMember(pLeader->CharID);
    if (pGuild)
        pGuild->GetName(strGuildName);
    if (pLeader->CharName.size() > 12)
        BSAssertFail();
    if (strGuildName.size() > 12)
        BSAssertFail();
    pMsg->WriteBytes(&dwRank, 4);
    pMsg->WriteBytes(&byValue, 1);
    *pMsg << pLeader->CharName.c_str();
    pMsg->WriteBytes(&pLeader->CharCurLevel, 1);
    pMsg->WriteBytes(&pLeader->CharMaxLevel, 1);
    pMsg->WriteBytes(&m_pCamp->GraduateCount, 4);
    *pMsg << strGuildName.c_str();
}

// sub_5E13C0
void AQ_TrainingCampQuery::LogUpdateFailure()
{
    switch (m_nKind)
    {
    case 0:
        LogPrintf(0x1000000,
                  "Failed To Update Training Camp Honor Ranking, AQ_TrainingCampQuery failed!");
        break;
    case 1:
        LogPrintf(0x1000000,
                  "Failed To Update Training Camp Exp Saveup Data, AQ_TrainingCampQuery failed!");
        break;
    case 2:
        LogPrintf(0x1000000,
                  "Failed To Update Training Camp Exp Buff Data, AQ_TrainingCampQuery failed!");
        break;
    }
}

// sub_5E1E90
BOOL TrainingCamp_IsBuffWithoutDonor(BYTE byBuffType)
{
    return byBuffType == 8 || byBuffType == 5 || byBuffType == 9;
}

// sub_5E38A0
TrainingCampMemberBuffData* TrainingCampMember::FindFreeBuff()
{
    DWORD nSlotCount = (DWORD)GetBuffSlotCount();
    if (nSlotCount <= 1)
        return NULL;
    for (DWORD i = 1; i < nSlotCount; ++i)
    {
        TrainingCampMemberBuffData* pBuff = m_vecBuff.at(i);
        if (!pBuff->m_pRecord->DonorCharID)
            return pBuff;
    }
    return NULL;
}

// sub_5E3900
TrainingCampMemberBuffData* TrainingCampMember::FindDonorBuff()
{
    for (DWORD i = 1; i < (DWORD)m_vecBuff.size(); ++i)
    {
        TrainingCampMemberBuffData* pBuff = m_vecBuff[i];
        if (pBuff->m_pRecord && pBuff->m_pRecord->BuffType == 4)
            return pBuff;
    }
    return NULL;
}

// sub_5E3980
TrainingCampMemberBuffData* TrainingCampMember::FindBuffByDonor(DWORD dwDonorCharID)
{
    for (DWORD i = 1; i < (DWORD)m_vecBuff.size(); ++i)
    {
        TrainingCampMemberBuffData* pBuff = m_vecBuff[i];
        if (pBuff->m_pRecord && pBuff->m_pRecord->DonorCharID == dwDonorCharID)
            return pBuff;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// Chunk 66: the members that leave or graduate, and their exp buffs (0x5DCB20 .. 0x5E1B10)

namespace
{

const BYTE CAMP_NOTIFY_MEMBER_DELETED   = 3;

const BYTE CAMP_NOTIFY_MEMBER_GRADUATED = 4;

const BYTE CAMP_NOTIFY_MEMBER_VALUE     = 5;

const BYTE CAMP_MEMBER_VALUE_HONOR      = 3;

const int CAMP_QUERY_EXP_BUFF           = 2;

const BYTE EXP_BUFF_KIND_GRADUATED      = 8;

const BYTE EXP_BUFF_KIND_DELETED        = 9;

}  // namespace

// sub_5DCB20
void CTrainingCampManager::RemoveCampByChar(DWORD dwCharID)
{
    TrainingCampCharMap::iterator it = m_mapCampByChar.find(dwCharID);
    if (it != m_mapCampByChar.end())
        m_mapCampByChar.erase(it);
}

// sub_5DDBE0
void CTrainingCamp::OnMemberDeleted(DWORD dwCharID, BYTE byReason)
{
    TrainingCampMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
        return;
    TrainingCampMember* pMember = it->second;
    CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
    if (pPC)
        pPC->m_pTrainingCamp = NULL;
    CMsg* pMsg = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    BYTE byKind = CAMP_NOTIFY_MEMBER_DELETED;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&byReason, 1);
    BroadcastToLocalMember(pMsg, 0);
    DWORD dwLeaderCharID = m_pLeader->CharID;
    DWORD dwRemain = 0;
    CTrainingCampManager* pMgr = GetSingleton_CTrainingCampManager();
    if (!pMgr->UpdateExpBuff(NULL, dwLeaderCharID, EXP_BUFF_KIND_DELETED, 0, dwCharID,
                             &dwRemain))
    {
        LogPrintf(0x2000001,
                  "CTrainingCamp::MemberDeleted Mentor's ExpBuff Deactivate Failed!! (%d / %d)",
                  dwLeaderCharID, dwCharID);
    }
    if (pPC && byReason == 1)
        pPC->RegisterTimedJob(2, pMember->IsTrainee() ? 9 : 10, 0, 0, 0, 0, 0, 0, 0, 0);
    PoolObject_FreePtr(pMember);                                       // TrainingCampMember::Release
    m_mapMember.erase(it);
}

// sub_5DDD50. The graduate count goes through the column setter (group 3; asserted when the
// table is not ready). The honor loop runs after the graduate left the map.
void CTrainingCamp::OnMemberGraduated(DWORD dwCharID, BYTE byFlag)
{
    TrainingCampMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
        return;
    TrainingCampMember* pMember = it->second;
    CMsg* pMsg = GameMsg_Alloc(MSG_CAMP_NOTIFY);
    BYTE byKind = CAMP_NOTIFY_MEMBER_GRADUATED;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&byFlag, 1);
    BroadcastToLocalMember(pMsg, 0);
    DWORD dwLeaderCharID = m_pLeader->CharID;
    DWORD dwRemain = 0;
    CTrainingCampManager* pMgr = GetSingleton_CTrainingCampManager();
    if (!pMgr->UpdateExpBuff(NULL, dwLeaderCharID, EXP_BUFF_KIND_GRADUATED, 0, dwCharID,
                             &dwRemain))
    {
        LogPrintf(0x2000001,
                  "CTrainingCamp::MemberGraduated Mentor's ExpBuff Deactivate Failed!! (%d / %d)",
                  dwLeaderCharID, dwCharID);
    }
    if (!pMember->IsTrainee())
    {
        if (pMember->m_pUser)
            ((CGObjPC*)pMember->m_pUser)->m_pTrainingCamp = NULL;
        PoolObject_FreePtr(pMember);                                   // TrainingCampMember::Release
        m_mapMember.erase(it);
        return;
    }

    TrainingCampRecord_SetGraduateCount(m_pCamp, m_pCamp->GraduateCount + 1);
    int nHonor = 0;
    int nMentorHonor = 0;
    BYTE byJoinedLevel = pMember->m_pRecord->CharJoinedLevel;
    if (byJoinedLevel <= 30)
    {
        nHonor = pMember->GetGraduateHonor();                          // IsTraineeBelowLv31
        nMentorHonor = (int)(__int64)((double)nHonor * (double)0.1f);
    }
    if (pMember->m_pUser)
        ((CGObjPC*)pMember->m_pUser)->m_pTrainingCamp = NULL;
    PoolObject_FreePtr(pMember);                                       // TrainingCampMember::Release
    m_mapMember.erase(it);
    if (byJoinedLevel > 30 || !nHonor)
        return;
    for (it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        TrainingCampMember* pOther = it->second;
        if (!pOther)
            continue;
        int nGain;
        if (pOther->IsLeader())
            nGain = nHonor;
        else if (pOther->IsMentor())
            nGain = nMentorHonor;
        else
            continue;
        if (!nGain)
            continue;
        TrainingCampMemberRecord_SetHonorPoint(pOther->m_pRecord,
                                               nGain + pOther->m_pRecord->HonorPoint);
        CMsg* pNotice = GameMsg_Alloc(MSG_CAMP_NOTIFY);
        BYTE byNoticeKind = CAMP_NOTIFY_MEMBER_VALUE;
        BYTE byValueKind = CAMP_MEMBER_VALUE_HONOR;
        DWORD dwOtherCharID = pOther->GetCharID();
        pNotice->WriteBytes(&byNoticeKind, 1);
        pNotice->WriteBytes(&dwOtherCharID, 4);
        pNotice->WriteBytes(&byValueKind, 1);
        pNotice->WriteBytes(&pOther->m_pRecord->HonorPoint, 4);
        BroadcastToLocalMember(pNotice, 0);
    }
}

// sub_5E0630
void CTrainingCampManager::OnMemberDeletedMsg(CMsg* pMsg)
{
    DWORD dwCampID = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwCharID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byReason = pMsg->ReadForwardOnly<BYTE>();
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    if (!pCamp)
        return;
    pCamp->OnMemberDeleted(dwCharID, byReason);
    RemoveCampByChar(dwCharID);
}

// sub_5E0680
void CTrainingCampManager::OnMemberGraduatedMsg(CMsg* pMsg)
{
    DWORD dwCampID = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwCharID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byFlag = pMsg->ReadForwardOnly<BYTE>();
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    if (!pCamp)
        return;
    pCamp->OnMemberGraduated(dwCharID, byFlag);
    RemoveCampByChar(dwCharID);
}

// ---------------------------------------------------------------------------------------------
// Chunk 85: the new members of the shard manager's camp messages and their dispatcher

namespace
{

// The member record table of the shard (TrainingCamp member, slot 0x17).
const unsigned int TABLE_TRAINING_CAMP_MEMBER = 0x17;

// sub_5E2E10 (packet in eax, record in edi): the counterpart of
// TrainingCampMemberRecord_WriteToMsg.
void TrainingCampMemberRecord_ReadFromMsg(CMsg* pMsg, CInstanceTrainingCampMember* pRecord)
{
    *pMsg >> pRecord->CampID;
    *pMsg >> pRecord->CharID;
    *pMsg >> pRecord->RefObjID;
    *pMsg >> pRecord->CharName;
    *pMsg >> pRecord->MemberClass;
    *pMsg >> pRecord->CharJoinedLevel;
    *pMsg >> pRecord->JoinDate;
    *pMsg >> pRecord->CharCurLevel;
    *pMsg >> pRecord->CharMaxLevel;
    *pMsg >> pRecord->HonorPoint;
}

// A new member record of the packet (the shard's table asserted, a missing table asserted and
// used as NULL), its buffs from the DB unless it is a mentor (class 1).
CInstanceTrainingCampMember* NewMemberRecord(CMsg* pMsg, DWORD dwCampID,
                                             CDBRecordList* pBuffs)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(TABLE_TRAINING_CAMP_MEMBER);
    CInstanceTrainingCampMember* pRecord =
        (CInstanceTrainingCampMember*)pTable->CreateRecord();
    TrainingCampMemberRecord_ReadFromMsg(pMsg, pRecord);
    if (pRecord->MemberClass != 1)
        CTrainingCamp::DBLoadMemberBuffs(dwCampID, pBuffs, pRecord->CharID);
    return pRecord;
}

}  // namespace

// sub_5E0790 (__thiscall packet, manager pushed): camp ID (forward only); an unknown camp skips
// the packet.
void CTrainingCampManager::OnMemberAddedMsg(CMsg* pMsg)
{
    DWORD dwCampID = pMsg->ReadForwardOnly<DWORD>();
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    if (!pCamp)
    {
        pMsg->SkipRemaining();
        return;
    }
    CDBRecordList listBuffs;
    CInstanceTrainingCampMember* pRecord = NewMemberRecord(pMsg, dwCampID, &listBuffs);
    pCamp->AddMemberAndNotify(pRecord, &listBuffs);
    AddCampByChar(pRecord->CharID, pCamp);
}

// sub_5E0A30 (__thiscall packet, manager pushed): camp ID; nothing for an unknown camp. The
// buff list is emptied after AddMemberAndNotify and again at the end.
void CTrainingCampManager::OnMemberJoinedMsg(CMsg* pMsg)
{
    DWORD dwCampID;
    *pMsg >> dwCampID;
    CTrainingCamp* pCamp = FindCampByID(dwCampID);
    if (!pCamp)
        return;
    CDBRecordList listBuffs;
    CInstanceTrainingCampMember* pRecord = NewMemberRecord(pMsg, dwCampID, &listBuffs);
    pCamp->AddMemberAndNotify(pRecord, &listBuffs);
    listBuffs.clear();
    m_mapCampByChar.insert(TrainingCampCharMap::value_type(pRecord->CharID, pCamp));
    CGObjPC* pPC = CGame::FindPCByCharID(pRecord->CharID);
    if (pPC)
    {
        pCamp->AttachPC(pPC);
        CMsg* pNotify = pPC->AllocMsgForPeer(MSG_CAMP_NOTIFY);
        BYTE byKind = 10;
        BYTE byResult = 1;
        pNotify->WriteBytes(&byKind, 1);
        pNotify->WriteBytes(&byResult, 1);
        pCamp->WriteToMsg(pNotify, 0xFF);
        pPC->SendMsgToPeer(pNotify);
        pCamp->OnMemberMoved(pPC);
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 106, dwCampID, 0);
    }
    listBuffs.clear();
}

// sub_5E0190 (packet in eax, manager in ecx; CGame's 0x3C80): the kind BYTE, then the handler;
// every kind skips the rest of the packet afterwards.
void CTrainingCampManager::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 0:
        OnCampCreated(pMsg);
        break;
    case 1:
        OnCampDisbanded(pMsg);
        break;
    case 2:
        OnMemberAddedMsg(pMsg);
        break;
    case 3:
        OnMemberDeletedMsg(pMsg);
        break;
    case 4:
        OnMemberGraduatedMsg(pMsg);
        break;
    case 5:
        OnMemberValueChanged(pMsg);
        break;
    case 6:
        OnChat(pMsg);
        break;
    case 7:
        OnCommentChanged(pMsg);
        break;
    case 8:
        if (Reload() == 1)
            LogPrintf(0, "TrainingCamp Information Reloaded!!");
        break;
    case 9:
        OnMemberNameUpdated(pMsg);
        break;
    case 11:
        PostHonorRankQuery();
        break;
    case 13:
        OnMemberPosition(pMsg);
        break;
    case 20:
        OnRequestAnswer(pMsg);
        break;
    case 21:
        OnMemberJoinedMsg(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
    pMsg->SkipRemaining();
}

// sub_5E1B10
int CTrainingCampManager::UpdateExpBuff(CGObjPC* pPC, DWORD dwCharID, BYTE byKind, int nValue,
                                        DWORD dwDonorCharID, DWORD* pnRemain)
{
    if (!dwDonorCharID)
        return 0;
    CTrainingCampCommon* pCamp = FindCampByCharID(dwCharID);
    if (!pCamp)
        return 0;
    TrainingCampMember* pMember = pCamp->FindMember(dwCharID);
    if (!pMember || pMember->IsMentor() == 1)
        return 0;
    if (pMember->IsLeader() == 1 && pMember->CountDonorBuffs() > 6)
        return 0;
    if (pMember->IsTrainee() == 1 && pMember->CountDonorBuffs() > 2)
        return 0;
    if (!pMember->m_pRecord)
        return 0;

    TrainingCampMemberBuffData* pBuff;
    if (byKind)
    {
        pBuff = pMember->FindBuffByDonor(dwDonorCharID);
    }
    else
    {
        if (pMember->IsTrainee() == 1)
        {
            if (pPC)
                pPC->Sub4E4410(5);
            else
                OnSaveUpBuffChanged(dwCharID, 5);
        }
        pBuff = pMember->FindBuffByDonor(dwDonorCharID);
        if (!pBuff)
            pBuff = pMember->FindFreeBuff();
    }
    if (!pBuff)
    {
        LogPrintf(0x2000000, "pMember->GetExpBuffData( dwDonorCharID ) / NULL == pBuff");
        return 0;
    }
    if (!pBuff->m_pRecord)
    {
        LogPrintf(0x2000000,
                  "pMember->GetExpBuffData( dwDonorCharID ) / NULL == pBuff->m_pBuffData");
        return 0;
    }

    TIMESTAMP_STRUCT tsStart;
    if (!byKind)
    {
        GM_GetLocalTimestamp(&tsStart);
        pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::BuffType,
                                    (BYTE)4);                                       // sub_5E2D60
        pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::StartingTime,
                                    tsStart);                                       // sub_5E2D90
    }
    else if (TrainingCamp_IsBuffWithoutDonor(byKind) == 1)
    {
        tsStart.year = 2000;
        tsStart.month = 1;
        tsStart.day = 1;
        tsStart.hour = 0;
        tsStart.minute = 0;
        tsStart.second = 0;
        // Not set by the binary (stack garbage); only copied into the record.
        tsStart.fraction = 0;
        pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::BuffType,
                                    (BYTE)3);                                       // sub_5E2D60
        pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::StartingTime,
                                    tsStart);                                       // sub_5E2D90
    }
    TIMESTAMP_STRUCT tsBuff = pBuff->m_pRecord->StartingTime;
    LONG nSpan = Timestamp_GetSpanToNow(2, &tsBuff);
    *pnRemain = nSpan < 1440 ? 1440 - nSpan : 0;
    if (TrainingCamp_IsBuffWithoutDonor(byKind) == 1)
        *pnRemain = 0;

    BOOL bPosted = FALSE;
    AQ_TrainingCampQuery* pJob;
    {
        char szValue[0x10] = { 0 };
        // BUG(GS-1752): the same one-character string (_itoa_s's result) as in
        // OnSaveUpBuffChanged.
        std::string strValue;
        strValue.assign(1, (char)_itoa_s(nValue, szValue, sizeof(szValue), 10));   // sub_5E25A0
        pJob = AQ_TrainingCampQuery::Alloc();                           // sub_441480
        if (pJob->Init(CAMP_QUERY_EXP_BUFF, dwCharID, dwDonorCharID, byKind, &strValue, nValue))
        {
            CTask* pTask = GetSingleton_CMainProcess()->m_apOverlapTask[1];
            if (GetSingleton_CMainProcess()->PostJobToTask(pJob, pTask))
                bPosted = TRUE;
            else
                pJob = NULL;                    // PostJobToTask released it
        }
        if (!bPosted)
            BSAssertFail();
    }
    if (bPosted)
        return 1;
    if (pJob)
        pJob->ReturnToPool();
    LogPrintf(0x1000000, "Failed TO Post AQ_TrainingCamp!");
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Chunk 107: the honor ranks, the manager object and the failed camp jobs

// sub_5DD8B0 (camp in edi; the resurrection / world entry of a camp leader, the honor rank
// change; was TrainingCamp_5DD8B0): with a record and a leader record, the online player of
// the leader's member loses the honor buffs and gets those of the camp's rank again.
void CTrainingCamp::RefreshLeaderHonorBuffs()
{
    if (!m_pCamp || !m_pLeader)
        return;
    TrainingCampMember* pMember = FindMember((DWORD)m_pLeader->CharID);
    if (!pMember)
        return;
    CGObjPC* pPC = (CGObjPC*)pMember->m_pUser;
    if (!pPC)
        return;
    CancelHonorBuffs(pPC);
    EngageHonorBuffs(pPC);
}

// sub_5DD830 (camp in eax, rank pushed; UpdateHonorRanks): a new honor rank goes into the record
// (dirty group 2), the leader's honor buffs follow it and the local members get 0x3C80 {12,
// rank}.
void CTrainingCamp::SetHonorRank(BYTE byRank)
{
    CInstanceTrainingCamp* pRecord = m_pCamp;
    if (byRank == pRecord->Rank)
        return;
    DBRecord_SetColumn(pRecord, CInstanceTrainingCamp::s_TableInfo, pRecord->Rank, byRank, 2);
    RefreshLeaderHonorBuffs();
    CMsg* pMsg = GameMsg_Alloc(0x3C80);
    BYTE byKind = 12;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byRank, 1);
    BroadcastToLocalMember(pMsg, 0);
}

// sub_5E1410 (__stdcall manager, rank records; OnQueryDone kind 0): the camps that have a rank
// (GetRank below 5) are collected; every record sets its rank on its camp (a camp in the
// collection only when its rank changes, then it leaves the collection; another one by the
// map +0x14 when its ID is not 0); the camps left in the collection lose their rank (5). The
// checked iterators are walked as plain iterators.
void CTrainingCampManager::UpdateHonorRanks(CDBRecordList* pList)
{
    std::map<DWORD, CTrainingCampCommon*> mapRanked;
    for (std::map<DWORD, void*>::iterator it = m_mapCampByID.begin(); it != m_mapCampByID.end();
         ++it)
    {
        CTrainingCampCommon* pCamp = (CTrainingCampCommon*)it->second;
        if (pCamp && pCamp->GetRank() < 5)
            mapRanked.insert(std::make_pair(it->first, pCamp));
    }
    for (CDBRecordList::iterator it = pList->begin(); it != pList->end(); ++it)
    {
        CInstanceTrainingCampHonorRank* pRank = (CInstanceTrainingCampHonorRank*)*it;
        DWORD dwCampID = (DWORD)pRank->CampID;
        BYTE byRank = pRank->Rank;
        std::map<DWORD, CTrainingCampCommon*>::iterator itRanked = mapRanked.find(dwCampID);
        if (itRanked == mapRanked.end())
        {
            if (dwCampID)
            {
                std::map<DWORD, void*>::iterator itCamp = m_mapCampByID.find(dwCampID);
                if (itCamp != m_mapCampByID.end() && itCamp->second)
                    static_cast<CTrainingCamp*>((CTrainingCampCommon*)itCamp->second)
                        ->SetHonorRank(byRank);
            }
        }
        else
        {
            CTrainingCampCommon* pCamp = itRanked->second;
            if (pCamp && pCamp->GetRank() != byRank)
                static_cast<CTrainingCamp*>(pCamp)->SetHonorRank(byRank);
            mapRanked.erase(itRanked);
        }
    }
    for (std::map<DWORD, CTrainingCampCommon*>::iterator it = mapRanked.begin();
         it != mapRanked.end(); ++it)
    {
        CTrainingCampCommon* pCamp = it->second;
        if (pCamp && pCamp->GetRank() != 5)
            static_cast<CTrainingCamp*>(pCamp)->SetHonorRank(5);
    }
}

// sub_5E16A0 (job in eax, manager in ecx): the done training camp query. Kind 0 (the honor
// ranks): UpdateHonorRanks, then the ranking packet m_pBoardMsg is built again (the old one
// released): the count, then WriteRankingEntry per record of a known camp; when camps were
// missing, the count byte (payload byte 0; a capacity of 6 or less asserts) is set to the
// written ones. "TrainingCamp Ranking Updated!!"; more than 255 records are logged ("trainingcamp
// rank max count error [%d]") and asserted. Kinds 1 / 2 (the buff updates): the char log 114 /
// 115 of the CharID (the description m_str44, the buff type) unless the buff type is 10.
void CTrainingCampManager::OnQueryCompleted(AQ_TrainingCampQuery* pJob)
{
    if (!pJob)
        return;
    switch (pJob->m_nKind)
    {
    case 0:
    {
        CDBRecordList* pList = &pJob->m_listHonorRank;
        UpdateHonorRanks(pList);
        if (m_pBoardMsg)
        {
            g_pBSNet->ReleaseMsg(m_pBoardMsg);
            m_pBoardMsg = NULL;
        }
        DWORD dwCount = (DWORD)pList->size();
        if (dwCount > 0xFF)
        {
            LogPrintf(0x2000001, "trainingcamp rank max count error [%d]", dwCount);
            BSAssertFail();
            return;
        }
        BYTE byCount = (BYTE)dwCount;
        m_pBoardMsg = g_pBSNet->AllocMsg(FALSE);
        m_pBoardMsg->WriteBytes(&byCount, 1);
        for (CDBRecordList::iterator it = pList->begin(); it != pList->end(); ++it)
        {
            CInstanceTrainingCampHonorRank* pRank = (CInstanceTrainingCampHonorRank*)*it;
            if (!pRank)
                continue;
            CTrainingCampCommon* pCamp =
                (CTrainingCampCommon*)FindCampByID((DWORD)pRank->CampID);
            if (pCamp)
            {
                static_cast<CTrainingCamp*>(pCamp)->WriteRankingEntry(
                    m_pBoardMsg, (DWORD)pRank->Ranking, pRank->Rank);
            }
            else
            {
                --byCount;
            }
        }
        if (pList->size() != byCount)
        {
            CMsg* pMsg = m_pBoardMsg;
            if (pMsg->m_nCapacity <= 6)
                BSAssertFail();
            pMsg->m_pData[6] = byCount;
        }
        LogPrintf(0x1000000, "TrainingCamp Ranking Updated!!");
        break;
    }
    case 1:
        if (pJob->m_byBuffType != 10)
        {
            GetSingleton_CLogBuilder()->LogCharByID(pJob->m_str44.c_str(), pJob->m_dwCharID, 114,
                                                    pJob->m_byBuffType, 0);
        }
        break;
    case 2:
        if (pJob->m_byBuffType != 10)
        {
            GetSingleton_CLogBuilder()->LogCharByID(pJob->m_str44.c_str(), pJob->m_dwCharID, 115,
                                                    pJob->m_byBuffType, 0);
        }
        break;
    }
}

// sub_5E1390 (job in esi; manager, result pushed; AQ_TrainingCampQuery::OnComplete / OnFail, was
// TrainingCampManager_OnQueryDone): the job type 21 is asserted; OnQueryCompleted on success,
// else AQ_TrainingCampQuery::LogUpdateFailure.
void CTrainingCampManager::OnQueryDone(AQ_TrainingCampQuery* pJob, BOOL bSucceeded)
{
    if (pJob->m_nType != AQ_TYPE_TRAINING_CAMP_QUERY)
        BSAssertFail();
    if (bSucceeded == TRUE)
        OnQueryCompleted(pJob);
    else
        pJob->LogUpdateFailure();
}

// sub_5E1140 (error in eax, job in ebx; query type 0): the failed camp creation: an online
// requester gets 0xB470 with the error and the char log 105 (the error); without him the char
// log 105 of the CharID +34.
void CTrainingCampManager::SendCreateFailed(trs_wait_response* pJob, WORD wError)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (pPC)
    {
        pPC->SendError(0xB470, wError);
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 105, wError, 0);
    }
    else
    {
        GetSingleton_CLogBuilder()->LogCharByID(NULL, pJob->m_dwParam1, 105, wError, 0);
    }
}

// sub_5E0FA0 (error in ax, job in ecx; trs_wait_response::Fail with query type 9,
// trs_sm_trainingcampjob's timeout / failure; was TrainingCampManager_OnTrsFailed): 0x3080 type
// 9: SendJoinFailed kind 0; 0xBC80: 0 SendCreateFailed, 1 0xB471, 2 SendJoinFailed kind 1, 3
// 0xB474 / 0xB473, 4 0xB475 / 0xB476, 7 0xB477, 16 .. 19 0xB47A .. 0xB47D. Any other pair
// asserts.
void CTrainingCampManager::OnTrsFailed(trs_wait_response* pJob, WORD wError)
{
    if (pJob->m_wOpcode == 0x3080)
    {
        if (pJob->m_byQueryType == 9)
            SendJoinFailed(0, pJob, wError);
        else
            BSAssertFail();
        return;
    }
    if (pJob->m_wOpcode != 0xBC80)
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
        WaitResponse_SendError<0xB471>(pJob, wError);
        break;
    case 2:
        SendJoinFailed(1, pJob, wError);
        break;
    case 3:
        WaitResponse_SendErrorByParam2<0xB474, 0xB473>(pJob, wError);
        break;
    case 4:
        WaitResponse_SendErrorByParam2<0xB475, 0xB476>(pJob, wError);
        break;
    case 7:
        WaitResponse_SendError<0xB477>(pJob, wError);
        break;
    case 16:
        WaitResponse_SendError<0xB47A>(pJob, wError);
        break;
    case 17:
        WaitResponse_SendError<0xB47B>(pJob, wError);
        break;
    case 18:
        WaitResponse_SendError<0xB47C>(pJob, wError);
        break;
    case 19:
        WaitResponse_SendError<0xB47D>(pJob, wError);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_5E1E50 (player in esi; manager, kind, value, donor, out pushed; CGObjPC::UpdateTrainingCampExpBuff, was
// TrainingCampManager_Sub5E1E50): UpdateExpBuff for the player's CharID; 0 without a player.
int CTrainingCampManager::UpdateExpBuffOfPC(CGObjPC* pPC, int nKind, int nValue,
                                            DWORD dwDonorCharID, DWORD* pnRemain)
{
    if (!pPC)
        return 0;
    return UpdateExpBuff(pPC, (DWORD)pPC->GetID64(), (BYTE)nKind, nValue, dwDonorCharID,
                         pnRemain);
}

// 0xD6A99C

// Inlined in sub_5DE900 (the dynamic initializer of 0xD01154): the base (sub_5E45B0), the
// singleton step (an existing g_pTrainingCampManager asserts), the vftable, the two maps
// (sub_5E2180) and the ranking packet NULL.
CTrainingCampManager::CTrainingCampManager()
{
    m_pBoardMsg = NULL;
}

// 0xD01154
CTrainingCampManager g_TrainingCampManager;

// ---------------------------------------------------------------------------------------------
// The pools of the friends and memos (LINKGAP pass; the game server copies of SR_ShardManager's
// 0x44CB40 / 0x44CD70). The Friend pool is built by the pool ctor 0x5DB3B0 with an 8-byte
// init member pointer (the dynamic initializer 0xACC3F4 passes 0, 0), so its fields sit 4 bytes
// later than the Memo pool's; the values are the same: no init function, 500 per block, the
// name from SetName 0x5DB8F0 / 0x5DBA70.
CChunkAllocatorST<Friend> Friend::s_Pool(NULL, 0, 500,
    "Friend");                                                      // 0xCF7090, initializer 0x5DB3B0
CChunkAllocatorST<Memo> Memo::s_Pool(NULL, 0, 500,
    "Memo");                                                        // 0xCF70F0, initializer 0x5DB5E0
