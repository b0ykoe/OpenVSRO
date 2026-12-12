#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <set>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "SR_ShardManager/User.h"
#include "BSLib/SingletonT.h"

class CMsg;
namespace ServerFramework { class CMassiveMsg; }
struct SERVER_CORD;
struct SERVER_BODY;

// Result codes of the login and character lobby requests (0x6204, 0x7001, 0x7007).
enum
{
    SHARD_RESULT_OK                     = 0x401,
    SHARD_ERR_INVALID_NAME              = 0x402,
    SHARD_ERR_INVALID_CREATE_DATA       = 0x403,
    SHARD_ERR_NO_CREATE_DATA            = 0x404,
    SHARD_ERR_TOO_MANY_CHARS            = 0x405,
    SHARD_ERR_CREATE_FAILED             = 0x406,
    SHARD_ERR_NO_USER                   = 0x407,
    SHARD_ERR_NO_CHARACTER              = 0x40B,
    SHARD_ERR_BUSY                      = 0x40E,
    SHARD_ERR_PREPARE_BODY              = 0x40F,
    SHARD_ERR_PREPARE_DUPLICATED        = 0x411,
    SHARD_ERR_PREPARE_CREATE            = 0x412,
    SHARD_ERR_PREPARE_MAX_USER          = 0x414,
};

// The users of the shard (CMainProcess + 0x421B8, 0x140 bytes; g_pClientManager 0x85884C).
// The constructor and OnPrepareUser are in ClientManager.cpp; the lookups, the user life cycle
// and the server shutdown handling in ClientManagerWorld1.cpp.
class CClientManager : public CSingletonT<CClientManager>
{
public:
    // CClientManager::ctor (0x40bbd0): asserts that there is no other instance and becomes
    // g_pClientManager.
    CClientManager();
    // CClientManager::dtor (vf00 0x40bd60 is the deleting destructor)
    virtual ~CClientManager();

    // 0x404380 / 0x4043f0
    CUser* FindUserByJID(DWORD dwJID);
    CUser* FindUserByCharName(const std::string& strName);
    // The CharID -> user hash_map at +0x10C (filled by RegisterCharacter), inlined in the
    // original. NULL when not found.
    CUser* FindUserByCharID(DWORD dwCharID)
    {
        stdext::hash_map<DWORD, CUser*>::iterator it = m_hmapUserByCharID.find(dwCharID);
        if (it == m_hmapUserByCharID.end())
            return NULL;
        return it->second;
    }
    // CClientManager::OnPrepareUser (0x404450): the 0x6204 request; returns a result code and
    // the JID.
    WORD OnPrepareUser(CMsg* pMsg, DWORD* pdwJID);
    // CClientManager::RegisterCharacter: selects the character for the 0x7802 enter.
    BOOL RegisterCharacter(CUser* pUser, const char* pszCharName, BYTE byMode, CMsg* pExtra,
                           WORD* pwResult);
    // CClientManager::RemoveUserByJID (0x404e60)
    BOOL RemoveUserByJID(DWORD dwJID);
    // CClientManager::ReleaseUser (0x404ee0): out of the name, CharID and user maps and back to
    // the pool (the JID map entry stays with the caller).
    void ReleaseUser(CUser* pUser);
    // CClientManager::TickUserTimeouts (0x405850, every 5 seconds)
    void TickUserTimeouts();
    // ForEachUser_42AC20 (0x405a50): play time of every user advanced by bySeconds.
    void AddPlayTime(BYTE bySeconds);
    // ForEachUser_Set231F (0x4059e0)
    void SetPlayTimeFlag(WORD wFlag);
    // CClientManager::OnServerDisconnected (0x405110, CMainProcess::vf42)
    void OnServerDisconnected(SERVER_CORD* pCord, SERVER_BODY* pPeer);
    // 0x405150 / 0x405670
    void OnGameServerDown(SERVER_CORD* pCord);
    void OnAgentServerDown(SERVER_CORD* pCord);
    // GetUserField244ByJID: the character count, -1 without user.
    int GetCharCountByJID(DWORD dwJID);
    // UserCall_42A6A0 (CUser::DeleteCharTemporal of the user).
    BOOL DeleteCharTemporal(DWORD dwJID, const char* pszCharName);
    // CClientManager::SerializeUserList (0x4058f0, CMainProcess::vf43): the users for the
    // GlobalManager's 0x620C; false when there is nothing to send.
    bool SerializeUserList(ServerFramework::CMassiveMsg* pMsg);

public:
    CChunkAllocatorST<CCharacter>               m_CharPool;         // +004
    CChunkAllocatorST<CUser>                    m_UserPool;         // +060
    stdext::hash_map<DWORD, CUser*>             m_hmapUserByJID;    // +0BC
    stdext::hash_map<std::string, CUser*>       m_hmapUserByName;   // +0E4
    stdext::hash_map<DWORD, CUser*>             m_hmapUserByCharID; // +10C
    std::set<CUser*>                            m_setUser;          // +134 every user
};

// 0x85884C
#define g_pClientManager (CSingletonT<CClientManager>::ms_pInstance)

// GetSingleton_CClientManager (0x417c00): g_pClientManager, asserted.
inline CClientManager* GetSingleton_CClientManager()
{
    if (!g_pClientManager)
        BSAssertFail();
    return g_pClientManager;
}
