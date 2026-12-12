#pragma once
#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/TrainingCamp.h"
#include "BSLib/SingletonT.h"

// Messenger.h: the game server's messenger data (the friends and memos of a character; manager
// 0xD6A998, GetSingleton_CMessengerMgr). The classes mirror SR_ShardManager's (SR_ShardManager\
// Messenger.h) with the player instead of the user; the memo carries one more DWORD. The pools
// (s_Pool, their dynamic initializers) come with chunk 25, the block allocations with chunk 86,
// the Release slots with chunk 46.

class CGObjPC;
struct transaction;              // Transaction.h
struct trs_wait_response;
struct trs_sm_messengerjob;

// ---------------------------------------------------------------------------------------------
// CMessenger (vftable 0xAFED64, 2 slots, 0x28 bytes, pooled): the friends and memos of a player.
// The constructor / destructor (0x5D6230 / 0x5D6300) are SR_ShardManager's code; the slots and
// the requests come with chunks 75 / 86 / 107.

typedef std::map<DWORD, Friend*> FriendMap;       // FriendCharID -> friend

class CMessenger : public CMessengerCommon
{
public:
    CMessenger();                                                   // 0x5D6230
    virtual ~CMessenger();                                          // 0 (0x5D6300)
    // CMessenger::vf01 (0x5D6200, chunk 107; Messenger.cpp): back to the pool, or logged
    // "CMessenger" and asserted when it is not taken.
    virtual void Release();                                         // 1
    // sub_5D6BC0 (messenger in eax, packet pushed; sub_5D7820): the memo count (BYTE), then
    // every memo (Memo::WriteToMsg).
    void WriteMemoList(CMsg* pMsg);

    // sub_5D61E0 (pointer in esi, ecx passed to the pool; sub_5D7410, sub_5D7580): a taken
    // messenger goes back to the pool (no reset), the pointer is cleared.
    static void FreePtr(CMessenger*& pMessenger);

    // sub_5D6380 (player in eax, messenger in ecx; sub_5D7410): binds the player and posts an
    // AQ_CharDataLoader (target 3) for it on the first overlap task; 1, or 0 (asserted, the job
    // goes back to its pool) when it cannot be posted (al).
    BYTE Load(CGObjPC* pPC);
    // sub_5D6400 (__stdcall; sub_5D7410, sub_5D7580): every friend and memo releases its record
    // and goes back to its pool, the containers are emptied, the player is cleared.
    void Clear();
    // sub_5D6550 (packet in eax, messenger pushed; sub_5D7D20): the friend count (at most 20) and
    // per friend a new record of the friend table read from the packet (state from the packet),
    // inserted by FriendCharID; then SendFriendList.
    void ReadFriendList(CMsg* pMsg);
    // sub_5D6650 (messenger in ebx; CharID, name, RefObjID pushed; sub_5D7D20): a new friend
    // record (the player's CharID, the friend's CharID, name and RefObjID), AddFriendEntry and
    // 0x3B07 {2, CharID, name, RefObjID} to the player; 1, or 2 (asserted) without the friend
    // table (al).
    BYTE AddFriend(DWORD dwFriendCharID, const std::string& strName, int nRefObjID);
    // sub_5D6830 (messenger in eax, CharID pushed; sub_5D69B0, sub_5D77D0): NULL when unknown.
    Friend* FindFriend(DWORD dwFriendCharID);
    // sub_5D6890 (__fastcall, ecx unused, messenger in edx, name pushed; sub_5D7620): the friend
    // whose record name equals the name (case sensitive), NULL when there is none.
    Friend* FindFriendByName(const char* pszName);
    // sub_5D6970 (record in esi, messenger pushed; sub_5D6650): an online friend (state 0, no
    // player) for the record, inserted by FriendCharID (nothing when the CharID is known: the
    // friend stays taken). Returns 1 (al).
    BYTE AddFriendEntry(CInstanceFriend* pRecord);
    // sub_5D69B0 (messenger in edi; CharID, state pushed; sub_5D7D20): the friend's state and
    // 0x3B07 {4, CharID, state} to the player; nothing for an unknown friend.
    void SetFriendState(DWORD dwFriendCharID, BYTE byState);
    // sub_5D6A30 (messenger in eax, CharID pushed; OnShardMsg kind 3): an unknown friend is
    // asserted; else 0x3B07 {3, CharID} to the player, the friend releases its record and goes
    // back to its pool and leaves the map.
    void RemoveFriend(DWORD dwFriendCharID);
    // sub_5D6B10 (messenger in ebx; sub_5D6550): with a player and at most 20 friends, 0x3305
    // {count, the friends} to the player.
    void SendFriendList();

    // The memos (chunk 75).
    // sub_5D6ED0 (__thiscall: ecx only passed to the pool; messenger, record, number pointer
    // pushed): a memo from the pool bound to the record and the number goes to the back of the
    // memo list. 1 (al).
    BYTE AddMemo(CInstanceMemo* pRecord, const DWORD* pdwNo);
    // sub_5D6F00 (list in esi, messenger pushed; AQ_CharDataLoader target 4): every record of the
    // list (front first) becomes a memo numbered by its packed Date and leaves the list. true
    // when the list is empty at the end; false at a NULL record (the rest stays in the list).
    bool TakeMemos(CDBRecordList* pList);
    // sub_5D71C0 (messenger in eax; index, remove pushed): the memo at the index (below the
    // count; a count above 20 asserts), with bRemove 1 also erased from the list. NULL without
    // one.
    Memo* GetMemo(BYTE byIndex, BYTE bRemove);
    // sub_5D7270 (__thiscall): the number of memos whose Status is 0 (al).
    BYTE CountUnreadMemos() const;
    // sub_5D6C50 (messenger in edi; AQ_CharDataLoader target 4): with unread memos, 0x3B07 {9, the
    // count} to the player (slots 158 / 159; nothing when the allocation fails).
    void NotifyUnreadMemos();
    // sub_5D6F80 (memo in esi, messenger pushed; CMessengerMgr::ReadMemo): asserts a messenger
    // without player. 1 for a memo already read; else Status becomes 1 (the setter, dirty group
    // 2) and its update statement (group 2) is posted (AQ_BrutalQuery): 1, or 2 when no
    // statement was built.
    WORD MarkMemoRead(Memo* pMemo);
    // sub_5D70A0 (index in cl, edx unused, messenger pushed; CMessengerMgr::DeleteMemo): the memo
    // at the index leaves the list (0x6412 without one); "{CALL _Memo_Delete (%I64d)}" with its
    // ID64 is posted (AQ_BrutalQuery), the record released and the memo freed. 1; 2 (asserted)
    // when the statement does not fit (the memo stays in the list then).
    WORD DeleteMemo(BYTE byIndex);
    // sub_5D6CC0 (__stdcall messenger, ID64 pointer, sender name, RefObjID, text, number pointer;
    // a new memo from the shard manager): a new record of the memo table (0x15; asserted twice
    // when the table vector is shorter, once without the table) gets ID64 (no update group),
    // FromCharName, Message, Status 0 and RefObjID; AddMemo; then 0x3B07 {8, sender name,
    // RefObjID, number} to the player (not checked for NULL). The send's result.
    BOOL ReceiveMemo(const __int64* pnID64, const std::string* pFromCharName, int nRefObjID,
                     const std::string* pMessage, const DWORD* pdwNo);

public:
    BYTE                m_bInUse;       // +0x04
    CGObjPC*            m_pPC;          // +0x08
    FriendMap           m_mapFriend;    // +0x0C
    std::vector<Memo*>  m_vecMemo;      // +0x18

    static CChunkAllocatorST<CMessenger> s_Pool;    // 0x5D9310: Free

public:
    // Former free functions (R4b, CMessenger placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CMessenger.
    // sub_5D75C0 (player in edi; sub_5D7D20): 0x7B06 {6, the player's JID} to the shard manager.
    static void SendShardRequest6(CGObjPC* pPC);            // 0x5D75C0
    // sub_5D7620 (player in ecx, name in ebx; the friend request 0x7302 of CGObjPC::OnMessengerReqB302,
    // which asserts the messenger manager 0xD6A998 without passing it): 2 without a player or for a
    // name of 0 or more than 32 characters, 0x6407 without a messenger, 3 for the player's own name
    // or a name CheckSqlInjection refuses, 0x6409 for a friend's name, 0x6408 with 20 friends,
    // 0x640E when the request fails, else 1 after CMessenger::SendFriendRequest. The binary returns
    // ax (the upper half of eax is left over).
    static WORD RequestAddFriend(CGObjPC* pPC, const std::string& strName); // 0x5D7620
    // sub_5D7CC0 (player in eax, name pushed; sub_5D7620): asserts the overlapped job manager, then
    // 0x7C00 (the player's JID, 0x7302) {the name, the player's name} to the shard manager.
    // Returns 1 (al).
    static BYTE SendFriendRequest(CGObjPC* pPC, const char* pszName); // 0x5D7CC0
};

C_ASSERT(FIELD_OFFSET(CMessenger, m_pPC) == 0x08);

C_ASSERT(FIELD_OFFSET(CMessenger, m_mapFriend) == 0x0C);

C_ASSERT(FIELD_OFFSET(CMessenger, m_vecMemo) == 0x18);

C_ASSERT(sizeof(CMessenger) == 0x28);

// ---------------------------------------------------------------------------------------------
// CMessengerMgr (vftable 0xAFED70, 0x10 bytes; the object 0xD6A998, GetSingleton_CMessengerMgr;
// formerly CManager_D6A998): the messengers of the logged-in players by JID. The constructor,
// the destructor and the shard manager's messages come with later chunks.

typedef std::map<DWORD, CMessenger*> MessengerMap;      // JID -> messenger

class CMessengerMgr : public CSingletonT<CMessengerMgr>
{
public:
    // Inlined in sub_5D72C0 (chunk 107): the singleton step, the vftable, the map.
    CMessengerMgr();
    // sub_5D73B0 (deleting destructor vf00): the map, then g_pMessengerMgr 0.
    virtual ~CMessengerMgr();                                       // 0
    // sub_5D82F0 (job in eax, manager in ecx, packet pushed; was Manager_D6A998_OnJobResult):
    // the answer of a trs_sm_messengerjob: query type 2 0xB304 {1, CharID} after RemoveFriend,
    // 3 0xB309 {1}, 7 OnGroupMemoResult; another type (and no requester / messenger) asserts.
    void OnJobResult(trs_sm_messengerjob* pJob, CMsg* pMsg);               // 0x5D82F0
    // sub_5D7820 (player in esi; no manager): 0xB30B {1, the memo list}; 2 (asserted) without a
    // player, 0x6407 without a messenger, else 1.
    static WORD SendMemoList(CGObjPC* pPC);                                 // 0x5D7820
    // sub_5D7580 (__thiscall player, manager pushed; was GObjPC_MessengerSub5D7580): the
    // player's messenger leaves the map, is cleared and freed.
    void Logout(CGObjPC* pPC);                                              // 0x5D7580

    // sub_5D74F0 (manager in eax; JID, remove pushed; AQ_CharDataLoader, sub_5D7580): the
    // messenger of the JID, NULL without one; with bRemove 1 it also leaves the map.
    CMessenger* FindMessenger(DWORD dwJID, BYTE bRemove);
    // sub_5D7410 (player in eax, manager in ecx, result pushed): a player that has a messenger
    // already is asserted. A JID in the map: "Messenger LOGIN USER DUPLICATED!!! CharName[%s]",
    // 0x6417 and NULL. Else a messenger from the pool loads for the player (CMessenger::Load):
    // 1 and the messenger, now in the map; else asserted, cleared and freed, 2 and NULL.
    CMessenger* Login(CGObjPC* pPC, WORD* pwResult);
    // sub_5D79C0 (player in ebx, index pushed; CGObjPC::OnMessengerReqB308, formerly
    // MessengerMgr_Sub5D79C0; no manager): 2 without a player, 0x6411 for an index from 20,
    // 0x6407 without a messenger, 0x6412 without the memo, else MarkMemoRead; when that gives 1,
    // 0xB308 {1, index, the text} to the player and 1.
    static WORD ReadMemo(CGObjPC* pPC, BYTE byIndex);
    // sub_5D7A90 (player in esi, index pushed, edx passed on unused; CGObjPC::OnMessengerReqB30A,
    // formerly MessengerMgr_Sub5D7A90; no manager): the same checks, CMessenger::DeleteMemo; when
    // that gives 1, 0xB30A {1, index} to the player and 1.
    static WORD DeleteMemo(CGObjPC* pPC, BYTE byIndex);

    // Chunk 86: the messenger requests of a player (formerly MessengerMgr_Sub5D77D0 / 5D7890 /
    // SendGuildMail; no manager) and the shard manager's messenger message.
    // sub_5D7B30 (player in edi, first argument in ecx; query type, second argument pushed): a
    // trs_sm_messengerjob (0x7B06) of the player (requester his JID): 2 remove friend (m_dwParam1
    // the friend's CharID pArg), 3 memo (m_strTo pArg, m_strText pszText, m_dwParam1 his
    // RefObjID), 7 group memo (m_strText pszText, m_vecName the names pArg, m_dwParam1 his
    // RefObjID); another type asserts: 0. Started in the overlapped job manager: 1; else the
    // job's OnFailure(2), it is deleted, 0 (al).
    static BYTE SendJob(CGObjPC* pPC, BYTE byQueryType, const void* pArg, const char* pszText);
    // sub_5D77D0 (player in eax, CharID in esi; CGObjPC::OnMessengerReqB304): 2 without a player
    // or CharID, 0x6407 without a messenger, 3 for an unknown friend, else SendJob 2: 1, or 2
    // when it did not start (ax).
    static WORD RequestRemoveFriend(CGObjPC* pPC, DWORD_PTR dwFriendCharID);       // 0x5D77D0
    // sub_5D7890 (player in ecx, the recipient in edx, the text in eax; CGObjPC::
    // OnMessengerReqB309): 2 without a player, 3 for an empty recipient, 0x6410 for a text of 0
    // or more than 1000 characters, else SendJob 3: 1 or 2.
    static WORD RequestSendMemo(CGObjPC* pPC, const std::string* pTo,
                                const std::string* pText);                    // 0x5D7890
    // sub_5D7900 (names in eax; player, text pushed; CGObjPC::OnGuildMailReq): 2 without a
    // player, 3 without names or with an empty name, 0x6410 for a text of 0 or more than 1000
    // characters, else SendJob 7: 1 or 2.
    static WORD SendGuildMail(const std::vector<std::string>* pNames, CGObjPC* pPC,
                              const std::string* pText);                      // 0x5D7900
    // sub_5D7D20 (__fastcall packet; CGame's 0x3B07; the manager is taken as the singleton): the
    // kind BYTE: 1 the login of the player of the JID (Login; the player keeps the messenger
    // (asserted empty before) and SendShardRequest6; else "%s Failed to Create Messenger!!
    // error_code[%d]. JID : %d, CharID : %d"), 2 AddFriend, 3 RemoveFriend, 4 SetFriendState, 5
    // 0xB302 {2, WORD 0x640B, BYTE, name} to the player, 6 0x3B07 {6, DWORD, name} to the
    // player, 7 ReadFriendList, 8 ReceiveMemo. The rest of the packet is skipped after a handled
    // kind and for an unknown one; a missing player or messenger returns at once.
    static void OnShardMsg(CMsg* pMsg);                                         // 0x5D7D20

    // Chunk 80: the answers of trs_sm_messengerjob (0x7B06 / 0xBB06; Transaction.h).
    // sub_5D82B0 (job in esi, error in edi; slots 1 / 3 of the job; this unused): asserts that
    // the job answers 0xBB06; query type 2 / 3 / 7 sends the error to the requester (0xB304 with
    // an assert when he is offline, 0xB309, 0xB30C); another type asserts. Former placeholder
    // Manager_D6A998_OnTrsFailed.
    void OnTrsFailed(transaction* pJob, WORD wError);                      // 0x5D82B0
    // sub_5D8470 (__fastcall manager, packet; job pushed; sub_5D82F0, query type 7): the
    // requester (asserted online; his messenger asserted to be the manager's) gets 0xB30C {1,
    // count, (name, WORD) per entry} copied from the packet {count, (name, WORD)...}. eax: the
    // send's result (the asserts' when he is offline or has no messenger).
    BOOL OnGroupMemoResult(CMsg* pMsg, trs_sm_messengerjob* pJob);          // 0x5D8470
    // sub_5D8640 / sub_5D8670 / sub_5D86A0 (job in eax, error pushed): the error answer 0xB304 /
    // 0xB309 / 0xB30C to the requester (+2C); only 0xB304 asserts when he is offline.
    static BOOL SendFailB304(trs_wait_response* pJob, WORD wError);         // 0x5D8640
    static BOOL SendFailB309(trs_wait_response* pJob, WORD wError);         // 0x5D8670
    static BOOL SendFailB30C(trs_wait_response* pJob, WORD wError);         // 0x5D86A0

public:
    MessengerMap    m_mapMessenger;     // +0x04
};

C_ASSERT(FIELD_OFFSET(CMessengerMgr, m_mapMessenger) == 0x04);

C_ASSERT(sizeof(CMessengerMgr) == 0x10);

// 0xCF707C: the static object (dynamic initializer sub_5D72C0).
extern CMessengerMgr g_MessengerMgr;
