#pragma once

#include <winsock2.h>
#include <windows.h>

#include <memory>
#include <string>

#include "Common/Framework/ClientNetDataBase.h"
#include "Common/Framework/PeerTable.h"
#include "client/SShardInfo.h"

// The client network object's strings and containers are plain std::string / std::list /
// std::vector / std::map (the original's std::allocator allocated from the locked pool; this
// build uses the standard std::allocator, targets.py).
typedef std::string ClientNetString;

// A farm of the shard list of 0xA101 (0x20 bytes).
struct SClientFarm : public SClientFarmBase<std::string>
{
};

C_ASSERT(sizeof(SClientFarm) == 0x20);

// A notice of 0xA104 (0x48 bytes).
struct SClientNotice : public SClientNoticeBase<std::string>
{
};

C_ASSERT(FIELD_OFFSET(SClientNotice, Date) == 0x38);
C_ASSERT(sizeof(SClientNotice) == 0x48);

// The framework part of the state; the shards are SShardInfo.
typedef CClientNetDataBase<std::allocator, SClientFarm, SShardInfo, SClientNotice>
    CClientNetDataBaseClient;

typedef CClientNetDataBaseClient::PatchFileList ClientPatchFileList;
typedef CClientNetDataBaseClient::FarmList ClientFarmList;
typedef CClientNetDataBaseClient::ShardList ClientShardList;
typedef CClientNetDataBaseClient::NoticeVector ClientNoticeVector;

// State of the client's connection (0x29C bytes, g_pClientNetData 0x115B0BC), created by the
// CClientNet constructor: the framework part (+0..+0x208), then the peer state (there is no
// login flag byte in front of it). Fields the constructor leaves alone are marked.
class CClientNetData : public CClientNetDataBaseClient
{
public:
    // 0x4C7E20
    CClientNetData();
    // 0x4C8040: deletes the pair table, then (framework part) the entries of the containers.
    ~CClientNetData();

public:
    sockaddr_in             m_ServerAddr;       // +208 datagram address of slot 0
    DWORD                   m_dw21C;            // +218
    DWORD                   m_dwLocalIP;        // +21C
    ClientNetString         m_strLocalHostName; // +220
    WORD                    m_wPeerParam;       // +23C from 0x2012
    BYTE                    m_bySelfSlot;       // +23E
    PEER_PAIR_TABLE*        m_pPairTable;       // +240
    CPeerTable              m_PeerTable;        // +244
};

C_ASSERT(FIELD_OFFSET(CClientNetData, m_dwLoginToken) == 0x38);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_strServerHost) == 0x7C);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_listPatchFiles) == 0xDC);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_FileTransMgr) == 0x104);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_strClientPath) == 0x13C);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_RecvQueue) == 0x15C);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_vecNotices) == 0x1BC);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_bUseMsgQueue) == 0x1CC);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_ServerAddr) == 0x208);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_dwLocalIP) == 0x21C);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_strLocalHostName) == 0x220);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_bySelfSlot) == 0x23E);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_pPairTable) == 0x240);
C_ASSERT(FIELD_OFFSET(CClientNetData, m_PeerTable) == 0x244);
C_ASSERT(sizeof(CClientNetData) == 0x29C);

// 0x115B0BC
extern CClientNetData* g_pClientNetData;
