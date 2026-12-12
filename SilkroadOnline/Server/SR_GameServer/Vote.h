#pragma once

#include <winsock2.h>
#include <windows.h>

#include <map>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/TrainingCamp.h"
#include "BSLib/SingletonT.h"

// Vote.h: the game server's guild master vote (CVoteManager 0xD6A9A0, GetSingleton_CVoteManager). The game server's classes differ from
// SR_ShardManager's (SR_ShardManager\Vote.h): its CVote keeps the tally (BYTE per choice) at +0x24
// and the candidate CharIDs at +0x34.

class CGObjPC;

class CVote;

// ---------------------------------------------------------------------------------------------
// CVote (vftable 0xAFF410, 5 slots, 0x44 bytes, pooled; RTTI CVote): one master vote of a guild.
// The reset and the slots: chunk 86.

typedef std::map<DWORD, CVoteResult*> VoteResultMap;    // CharID -> ballot

class CVote
{
public:
    // sub_5E76E0 (the pool's blocks): the vftable, the ballot map and both vectors (empty); the
    // in-use byte and the values are left to the pool and the reset.
    CVote() {}
    // CVote::vf00 (0x5E7620): back to the pool after the reset ("why do you about to delete
    // already deleted !!! [CVote]" and an assert when it is not taken).
    virtual void Release();                                                 // 0
    // vector deleting dtor 0x5EA280
    virtual ~CVote() {}                                                     // 1
    // CVote::vf02 (0x5E7850): ID, kind, +0x10, +0x14; eax: the third argument.
    virtual DWORD Init(DWORD dwID, BYTE byKind, DWORD dw10, DWORD_PTR dw14);    // 2
    virtual void Slot03() {}                                                // 3 (nullsub_1)
    // CVote::vf04 (0x5E7870; CVoteManager::RemoveVote): every ballot back to its pool
    // (CVoteResult::FreePtr), then the map is emptied.
    virtual void ClearResults();                                            // 4

    // sub_5E74E0 (vote in edi; Release, FreePtr, CVoteManager::CreateVote): ID, kind, +0x10,
    // +0x14 0; the ballot map is emptied without giving its ballots back; the tally and the
    // candidates are erased.
    void Reset();
    // sub_5E75F0 (pointer in esi; CreateVote, RemoveVote): a vote in use is reset and goes back
    // to the pool; the pointer becomes NULL.
    static void FreePtr(CVote*& pVote);
    // sub_5E7A70 (vote in eax; CharID, choice pushed; CVoteManager::OnBallotMsg): the ballot of
    // the CharID (a new one from the pool joins the map) gets the choice and the tally moves
    // (asserted: an empty old tally, a full new one; at() on both). For a master vote (kind 0)
    // of a known guild (m_dw10) the guild's local members get 0x3908 {4, vote ID, old choice
    // (0xFF for a new ballot), choice, its tally} (a choice outside the tally is asserted).
    // Otherwise an assert (the ballot stays in the map).
    BOOL OnBallot(DWORD dwCharID, BYTE byChoice);

    // sub_5E7580 (vote in eax, CharID pushed; sub_5E7A70): the ballot of the CharID, NULL
    // without one.
    CVoteResult* FindResult(DWORD dwCharID);
    // sub_5E7920 (vote in esi, CharID pushed; sub_5E82C0): a candidate with a tally of 0.
    void AddCandidate(DWORD dwCharID);
    // sub_5E7950 (vote in eax, stream pushed; CGuild::Serialize): ID, kind (BYTE), m_dw14.
    void Serialize(CByteStream* pStream) const;
    // sub_5E7980 (vote in eax, packet in esi; CGuild::WriteToMsg): the same into a packet.
    void WriteInfo(CMsg* pMsg) const;
    // sub_5E79C0 (vote in edi, packet pushed; sub_5E7F00): m_dw14, the candidate count (BYTE)
    // and per candidate its CharID and its tally.
    void WriteCandidates(CMsg* pMsg) const;
    // 0x5E7C70 (vote in eax, value in ecx): returns the vote.
    CVote* Set14(DWORD dwValue);
    // sub_5E7C80 (vote in ecx, CharID in edi; sub_5D1120, sub_5E7EA0): the CharID is a candidate.
    BOOL IsCandidate(DWORD dwCharID) const;
    // sub_5E7FF0 (vote in edi; CharID, choice pushed; sub_5E7EA0): 0x7908 {2, the vote ID, the
    // kind, the CharID, the choice} to the shard manager. Returns 1 (the assert branch for
    // another first byte cannot be reached).
    int SendBallot(DWORD dwCharID, BYTE byChoice);

public:
    BYTE                m_bInUse;       // +04
    DWORD               m_dwID;         // +08
    BYTE                m_byKind;       // +0C 0: the master vote of the guild
    DWORD               m_dw10;         // +10
    DWORD               m_dw14;         // +14
    VoteResultMap       m_mapResult;    // +18
    std::vector<BYTE>   m_vecTally;     // +24
    std::vector<DWORD>  m_vecCandidate; // +34

    // The pool of the votes (Alloc 0x5E75E0, Free 0x5E8D10; dynamic initializer sub_5E8B30,
    // defined in Vote.cpp).
    static CChunkAllocatorST<CVote> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CVote, m_dwID) == 0x08);

C_ASSERT(FIELD_OFFSET(CVote, m_byKind) == 0x0C);

C_ASSERT(FIELD_OFFSET(CVote, m_mapResult) == 0x18);

C_ASSERT(FIELD_OFFSET(CVote, m_vecTally) == 0x24);

C_ASSERT(FIELD_OFFSET(CVote, m_vecCandidate) == 0x34);

C_ASSERT(sizeof(CVote) == 0x44);

// ---------------------------------------------------------------------------------------------
// CVoteManager (vftable 0xAFF434, 1 slot; g_pVoteManager 0xD6A9A0, the static object
// 0xD01304): the votes by ID.

typedef std::map<DWORD, CVote*> VoteMap;

class CVoteManager : public CSingletonT<CVoteManager>
{
public:
    // Inlined in sub_5E7CC0 (the dynamic initializer of 0xD01304): the singleton step (an
    // existing g_pVoteManager asserts), the vftable, the map (sub_5E8710), then s_dwC8257C 0.
    CVoteManager();
    // sub_5E7DC0 (deleting destructor vf00 0x5E7D50): the vftable, the map (sub_5E7D70), then
    // g_pVoteManager 0.
    virtual ~CVoteManager();                                                // 0

    // sub_5E7F90 (manager in eax, ID pushed; the folded copy of SR_ShardManager 0x6BEE00): the
    // vote of the ID, NULL without one.
    CVote* FindVote(DWORD dwVoteID)
    {
        VoteMap::iterator it = m_mapVote.find(dwVoteID);
        if (it == m_mapVote.end())
            return NULL;
        return it->second;
    }

    // sub_5E7F00 (vote ID in eax, player in ebx, manager pushed): 0xB106 {1, the vote ID, the
    // candidates} to the player; 0x5006 for an unknown vote, else 1 (ax).
    WORD SendCandidates(DWORD dwVoteID, CGObjPC* pPC);
    // sub_5E7EA0 (vote ID in eax, CharID in ecx; manager, choice pushed; the guild vote request):
    // 0x5006 for an unknown vote, 0x5008 when the CharID is no candidate, else the ballot goes to
    // the shard manager and 1 (ax).
    WORD Vote(DWORD dwVoteID, DWORD dwCharID, BYTE byChoice);
    // sub_5E84E0 (packet in eax, manager pushed; chunk 75): vote ID, value; the vote's m_dw14
    // becomes the value; a master vote (kind 0) of a known guild (m_dw10) then goes to the
    // guild as CGuild::OnVoteNotify kind 5. An unknown vote, another kind or an unknown guild
    // asserts.
    void OnVoteValueChanged(CMsg* pMsg);

    // Chunk 86.
    // sub_5E7E20 (ID in eax, pool in ecx; manager, kind, guild ID pushed): a vote from the pool
    // (reset); a kind other than 0 asserts and gives it back (NULL); else Init (ID, kind 0, the
    // guild ID, 600000) and it joins the map (insert, no replacement). eax: the vote.
    CVote* CreateVote(DWORD dwVoteID, BYTE byKind, DWORD dwGuildID);
    // sub_5E80B0 (__thiscall manager, vote; CGuildCommon::Clear, OnVoteFinishedMsg): a vote not
    // in the map (find by its ID) is asserted and goes back to its pool; else its ballots are
    // given back (slot 4), it goes back to its pool and leaves the map.
    void RemoveVote(CVote* pVote);
    // The answers of the shard manager's vote message (OnShardMsg):
    // sub_5E82C0 (packet in edi, manager pushed; kind 1): vote ID, kind, guild ID, candidate
    // count, the candidate CharIDs (AddCandidate); a failed CreateVote asserts and stops (the
    // candidates stay unread); then a master vote of a known guild goes to the guild
    // (CGuild::OnVoteNotify kind 1); else an assert.
    void OnVoteCreatedMsg(CMsg* pMsg);
    // sub_5E8210 (packet in esi, manager pushed; kind 2): vote ID, CharID, choice; OnBallot of a
    // known vote, else an assert.
    void OnBallotMsg(CMsg* pMsg);
    // sub_5E8400 (packet in edi, manager pushed; kind 3): vote ID, result (forward only); for a
    // known master vote of a known guild CGuild::OnVoteNotify kind 3 (result, and with result 1
    // a DWORD read), then RemoveVote. Asserted: an unknown vote (nothing else), another kind
    // (RemoveVote), an unknown guild (RemoveVote once).
    void OnVoteFinishedMsg(CMsg* pMsg);
    // sub_5E8140 (packet in eax, manager in ecx; CGame's 0x3908): the kind BYTE: 1
    // OnVoteCreatedMsg, 2 OnBallotMsg, 3 OnVoteFinishedMsg, 5 OnVoteValueChanged; another kind
    // asserts. The rest of the packet is skipped afterwards.
    void OnShardMsg(CMsg* pMsg);

public:
    VoteMap     m_mapVote;      // +04

    // 0xC8257C: set to 0 by the constructor; nothing else in the binary uses it.
    static DWORD s_dwC8257C;
};

// 0xD01304: the static object (dynamic initializer sub_5E7CC0).
extern CVoteManager g_VoteManager;

C_ASSERT(FIELD_OFFSET(CVoteManager, m_mapVote) == 0x04);
