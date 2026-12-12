#include "SR_GameServer/Vote.h"

#include <vector>

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/MainProcess.h"
#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGuildManager
#include "SR_GameServer/Guild.h"               // CGuild::OnVoteNotify (OnVoteValueChanged)
#include "ServerCommon/PoolObject.h"         // PoolObject_Alloc
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/GObjRelationMgr.h"     // GameMsg_Alloc

namespace
{

const WORD MSG_VOTE_CANDIDATES_ACK  = 0xB106;
const WORD MSG_SM_VOTE              = 0x7908;

const WORD VOTE_ERROR_NO_VOTE       = 0x5006;
const WORD VOTE_ERROR_NO_CANDIDATE  = 0x5008;

const BYTE SM_VOTE_BALLOT           = 2;

} // namespace

// sub_5E8B30 / sub_5E8DB0: the dynamic initializers of the two pools (500 per chunk; the names
// are set by the inlined SetName 0x5E9490 / 0x5E9610).
CChunkAllocatorST<CVote> CVote::s_Pool(NULL, 0, 500, "CVote");
CChunkAllocatorST<CVoteResult> CVoteResult::s_Pool(NULL, 0, 500, "CVoteResult");

// CVoteResult::vf00 (0x5E76A0): the Free is a tail jump; eax is not read by the callers.
void CVoteResult::Release()
{
    if (m_bInUse)
    {
        m_bInUse = 0;
        m_dwVoteID = 0;
        m_dwCharID = 0;
        m_byChoice = 0xFF;
        s_Pool.Free(this);
    }
    else
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]", "CVoteResult");
        BSAssertFail();
    }
}

// ---------------------------------------------------------------------------------------------
// CVoteManager: the object (chunk 107)

// 0xD6A9A0

// 0xC8257C
DWORD CVoteManager::s_dwC8257C;

CVoteManager::CVoteManager()
{
    s_dwC8257C = 0;
}

// sub_5E7DC0: the map is destroyed before the pointer is cleared.
CVoteManager::~CVoteManager()
{
    m_mapVote.clear();
}

// 0xD01304
CVoteManager g_VoteManager;

// ---------------------------------------------------------------------------------------------
// CVote

// sub_5E7580
CVoteResult* CVote::FindResult(DWORD dwCharID)
{
    VoteResultMap::iterator it = m_mapResult.find(dwCharID);
    if (it == m_mapResult.end())
        return NULL;
    return it->second;
}

// sub_5E7920
void CVote::AddCandidate(DWORD dwCharID)
{
    m_vecTally.push_back(0);
    m_vecCandidate.push_back(dwCharID);
}

// sub_5E7950
void CVote::Serialize(CByteStream* pStream) const
{
    pStream->Write<DWORD>(m_dwID).Write<BYTE>(m_byKind).Write<DWORD>(m_dw14);
}

// sub_5E7980
void CVote::WriteInfo(CMsg* pMsg) const
{
    pMsg->WriteBytes(&m_dwID, 4);
    pMsg->WriteBytes(&m_byKind, 1);
    pMsg->WriteBytes(&m_dw14, 4);
}

// sub_5E79C0
void CVote::WriteCandidates(CMsg* pMsg) const
{
    pMsg->WriteBytes(&m_dw14, 4);
    BYTE byCount = (BYTE)m_vecCandidate.size();
    pMsg->WriteBytes(&byCount, 1);
    for (BYTE i = 0; i < byCount; ++i)
    {
        pMsg->WriteBytes(&m_vecCandidate.at(i), 4);
        pMsg->WriteBytes(&m_vecTally.at(i), 1);
    }
}

// 0x5E7C70
CVote* CVote::Set14(DWORD dwValue)
{
    m_dw14 = dwValue;
    return this;
}

// sub_5E7C80
BOOL CVote::IsCandidate(DWORD dwCharID) const
{
    for (std::vector<DWORD>::const_iterator it = m_vecCandidate.begin();
         it != m_vecCandidate.end(); ++it)
    {
        if (dwCharID == *it)
            return TRUE;
    }
    return FALSE;
}

// sub_5E7FF0
int CVote::SendBallot(DWORD dwCharID, BYTE byChoice)
{
    BYTE byType = SM_VOTE_BALLOT;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SM_VOTE);
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&m_dwID, 4);
    pMsg->WriteBytes(&m_byKind, 1);
    pMsg->WriteBytes(&dwCharID, 4);
    pMsg->WriteBytes(&byChoice, 1);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CVoteManager

// sub_5E7F00
WORD CVoteManager::SendCandidates(DWORD dwVoteID, CGObjPC* pPC)
{
    CVote* pVote = FindVote(dwVoteID);
    if (!pVote)
        return VOTE_ERROR_NO_VOTE;
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_VOTE_CANDIDATES_ACK);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&pVote->m_dwID, 4);
    pVote->WriteCandidates(pMsg);
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

// sub_5E7EA0
WORD CVoteManager::Vote(DWORD dwVoteID, DWORD dwCharID, BYTE byChoice)
{
    CVote* pVote = FindVote(dwVoteID);
    if (!pVote)
        return VOTE_ERROR_NO_VOTE;
    if (!pVote->IsCandidate(dwCharID))
        return VOTE_ERROR_NO_CANDIDATE;
    pVote->SendBallot(dwCharID, byChoice);
    return 1;
}

// sub_5E84E0
void CVoteManager::OnVoteValueChanged(CMsg* pMsg)
{
    DWORD dwVoteID;
    DWORD dwValue;
    *pMsg >> dwVoteID;
    *pMsg >> dwValue;
    CVote* pVote = FindVote(dwVoteID);
    if (!pVote)
    {
        BSAssertFail();
        return;
    }
    pVote->m_dw14 = dwValue;
    if (pVote->m_byKind)
    {
        BSAssertFail();
        return;
    }
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pVote->m_dw10);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    pGuild->OnVoteNotify(pVote, 5, 0, 0);
}

// ---------------------------------------------------------------------------------------------
// Chunk 86

namespace
{

const WORD MSG_GUILD_VOTE_NOTIFY    = 0x3908;

}  // namespace

// sub_5E74E0
void CVote::Reset()
{
    m_dwID = 0;
    m_byKind = 0;
    m_dw10 = 0;
    m_dw14 = 0;
    m_mapResult.clear();
    m_vecTally.erase(m_vecTally.begin(), m_vecTally.end());
    m_vecCandidate.erase(m_vecCandidate.begin(), m_vecCandidate.end());
}

// CVote::vf00 (0x5E7620)
void CVote::Release()
{
    if (m_bInUse)
    {
        m_bInUse = 0;
        Reset();
        s_Pool.Free(this);
    }
    else
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]", "CVote");
        BSAssertFail();
    }
}

// sub_5E75F0
void CVote::FreePtr(CVote*& pVote)
{
    if (!pVote)
        return;
    if (pVote->m_bInUse)
    {
        pVote->m_bInUse = 0;
        pVote->Reset();
        s_Pool.Free(pVote);
    }
    pVote = NULL;
}

// sub_5E7670
void CVoteResult::FreePtr(CVoteResult*& pResult)
{
    if (!pResult)
        return;
    if (pResult->m_bInUse)
    {
        pResult->m_bInUse = 0;
        pResult->m_dwVoteID = 0;
        pResult->m_dwCharID = 0;
        pResult->m_byChoice = 0xFF;
        s_Pool.Free(pResult);
    }
    pResult = NULL;
}

// CVote::vf02 (0x5E7850)
DWORD CVote::Init(DWORD dwID, BYTE byKind, DWORD dw10, DWORD_PTR dw14)
{
    m_dwID = dwID;
    m_byKind = byKind;
    m_dw10 = dw10;
    m_dw14 = (DWORD)dw14;
    return dw10;
}

// CVote::vf04 (0x5E7870): each ballot is given back through a copy of its pointer; the map
// keeps the stale pointers until it is emptied.
void CVote::ClearResults()
{
    for (VoteResultMap::iterator it = m_mapResult.begin(); it != m_mapResult.end(); ++it)
    {
        CVoteResult* pResult = it->second;
        CVoteResult::FreePtr(pResult);
    }
    m_mapResult.clear();
}

// sub_5E7A70. On the failure path the ballot stays in the vote's map (ClearResults frees it).
BOOL CVote::OnBallot(DWORD dwCharID, BYTE byChoice)
{
    BYTE byOldChoice = 0xFF;
    CVoteResult* pResult = FindResult(dwCharID);
    if (pResult)
    {
        byOldChoice = pResult->m_byChoice;
        pResult->m_byChoice = byChoice;
        if (!m_vecTally.at(byOldChoice))
            BSAssertFail();
        if (m_vecTally.at(byChoice) == 0xFF)
            BSAssertFail();
        --m_vecTally.at(byOldChoice);
        ++m_vecTally.at(byChoice);
    }
    else
    {
        pResult = PoolObject_Alloc<CVoteResult>();
        pResult->m_dwVoteID = 0;
        pResult->m_dwCharID = 0;
        pResult->m_byChoice = 0xFF;
        pResult->m_dwVoteID = m_dwID;
        pResult->m_dwCharID = dwCharID;
        pResult->m_byChoice = byChoice;
        ++m_vecTally.at(byChoice);
        m_mapResult.insert(VoteResultMap::value_type(dwCharID, pResult));
    }
    CGuild* pGuild = NULL;
    if (!m_byKind)
        pGuild = GetSingleton_CGuildManager()->FindGuild(m_dw10);
    if (!pGuild)
    {
        BSAssertFail();
        return FALSE;
    }
    if (byChoice >= m_vecTally.size())
        BSAssertFail();
    BYTE byTally = m_vecTally.at(byChoice);
    CMsg* pMsg = GameMsg_Alloc(MSG_GUILD_VOTE_NOTIFY);
    BYTE byKind = 4;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&m_dwID, 4);
    pMsg->WriteBytes(&byOldChoice, 1);
    pMsg->WriteBytes(&byChoice, 1);
    pMsg->WriteBytes(&byTally, 1);
    return pGuild->BroadcastToLocalMember(pMsg, 0);
}

// sub_5E7E20
CVote* CVoteManager::CreateVote(DWORD dwVoteID, BYTE byKind, DWORD dwGuildID)
{
    CVote* pVote = PoolObject_Alloc<CVote>();
    pVote->Reset();
    if (byKind)
    {
        BSAssertFail();
        CVote::FreePtr(pVote);
        return NULL;
    }
    pVote->Init(dwVoteID, 0, dwGuildID, 600000);
    m_mapVote.insert(VoteMap::value_type(dwVoteID, pVote));
    return pVote;
}

// sub_5E80B0
void CVoteManager::RemoveVote(CVote* pVote)
{
    VoteMap::iterator it = m_mapVote.find(pVote->m_dwID);
    if (it == m_mapVote.end())
    {
        BSAssertFail();
        CVote::FreePtr(pVote);
        return;
    }
    pVote->ClearResults();
    CVote::FreePtr(pVote);
    m_mapVote.erase(it);
}

// sub_5E82C0
void CVoteManager::OnVoteCreatedMsg(CMsg* pMsg)
{
    DWORD dwVoteID;
    BYTE byKind;
    DWORD dwGuildID;
    BYTE byCount;
    *pMsg >> dwVoteID;
    *pMsg >> byKind;
    *pMsg >> dwGuildID;
    *pMsg >> byCount;
    CVote* pVote = CreateVote(dwVoteID, byKind, dwGuildID);
    if (!pVote)
    {
        BSAssertFail();
        return;
    }
    DWORD dwCharID = 0;
    for (BYTE i = byCount; i; --i)
    {
        *pMsg >> dwCharID;
        pVote->AddCandidate(dwCharID);
    }
    if (byKind)
    {
        BSAssertFail();
        return;
    }
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        return;
    }
    pGuild->OnVoteNotify(pVote, 1, 0, 0);
}

// sub_5E8210
void CVoteManager::OnBallotMsg(CMsg* pMsg)
{
    DWORD dwVoteID;
    DWORD dwCharID;
    BYTE byChoice;
    *pMsg >> dwVoteID;
    *pMsg >> dwCharID;
    *pMsg >> byChoice;
    CVote* pVote = FindVote(dwVoteID);
    if (!pVote)
    {
        BSAssertFail();
        return;
    }
    pVote->OnBallot(dwCharID, byChoice);
}

// sub_5E8400
// An unknown guild removes the vote once (the binary removes it twice; the second call looks up
// the reset vote, ID 0, and only asserts).
void CVoteManager::OnVoteFinishedMsg(CMsg* pMsg)
{
    DWORD dwVoteID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byResult = pMsg->ReadForwardOnly<BYTE>();
    CVote* pVote = FindVote(dwVoteID);
    if (!pVote)
    {
        BSAssertFail();
        return;
    }
    if (pVote->m_byKind)
    {
        BSAssertFail();
        RemoveVote(pVote);
        return;
    }
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pVote->m_dw10);
    if (!pGuild)
    {
        RemoveVote(pVote);
        BSAssertFail();
        return;
    }
    DWORD dwValue = 0;
    if (byResult == 1)
        *pMsg >> dwValue;
    pGuild->OnVoteNotify(pVote, 3, byResult, dwValue);
    RemoveVote(pVote);
}

// sub_5E8140
void CVoteManager::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 1:
        OnVoteCreatedMsg(pMsg);
        break;
    case 2:
        OnBallotMsg(pMsg);
        break;
    case 3:
        OnVoteFinishedMsg(pMsg);
        break;
    case 5:
        OnVoteValueChanged(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
    pMsg->SkipRemaining();
}
