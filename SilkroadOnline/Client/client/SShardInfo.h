#pragma once

#include <windows.h>
#include <stddef.h>   // offsetof
#include <string>     // std::string (the client's pooled std::allocator, BSLib/allocator.h)

// SShardInfo: one shard (game server) of the gateway's shard list (packet 0xA101, kept by the unported
// client network object; g_pClientNet slot 15 returns the list). No RTTI, no name in the binary: struct
// and member names are ours. 0x28 bytes. CPSTitle::SServerEntry extends it (its copy constructor
// 0x866B50 runs this struct's implicit copy constructor 0x8664D0 first). The narrow name is a plain
// std::string: it frees through the client's locked pool (0x40F7B0), not the LString pool.
struct SShardInfo
{
    WORD        wShardId;        // +0x00 the id the login request (g_pClientNet slot 4) names
    std::string strName;         // +0x04 server name (narrow); CPSTitle matches it with the recent server
    WORD        wCurrentUsers;   // +0x20 the server list's load = current / max
    WORD        wMaxUsers;       // +0x22
    BYTE        bOperating;      // +0x24 0: the list shows UIO_STT_SERVER_TEST
    BYTE        byFarmId;        // +0x25 key of the ping server (0xA106 list) whose latency the list shows

    // The zeroed temporaries of CPSTitle::PopulateServerList (inline).
    SShardInfo()
        : wShardId(0)
        , wCurrentUsers(0)
        , wMaxUsers(0)
        , bOperating(0)
        , byFarmId(0)
    {
    }
    // 0x8664D0: the implicit member-wise copy constructor.
};

C_ASSERT(sizeof(SShardInfo) == 0x28);
C_ASSERT(offsetof(SShardInfo, strName)       == 0x04);
C_ASSERT(offsetof(SShardInfo, wCurrentUsers) == 0x20);
C_ASSERT(offsetof(SShardInfo, wMaxUsers)     == 0x22);
C_ASSERT(offsetof(SShardInfo, bOperating)    == 0x24);
C_ASSERT(offsetof(SShardInfo, byFarmId)      == 0x25);
