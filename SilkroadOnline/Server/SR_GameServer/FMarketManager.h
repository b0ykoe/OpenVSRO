#pragma once
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <vector>
#include "BSLib/StdextHash.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/FleaMarket.h"
#include "BSLib/SingletonT.h"

class CMsg;

class CGObjPC;

// The flea market manager (0xCCECC8, a static object of FleaMarket.cpp; g_pFMarketManager
// 0xD6A954): the stalls are pool objects (CChunkAllocatorST, 500 per block, "FleaMarket"), the map
// finds them by the object ID of their owner.
class CFMarketManager : public CSingletonT<CFMarketManager>
{
public:
    typedef stdext::hash_map<DWORD, CFleaMarket*> MarketMap;

    // sub_473D20 (the static initializer of 0xCCECC8): the pool, the map and the suffixes of the
    // generated stall titles (g_vecFMarketTitleSuffix).
    CFMarketManager();
    // sub_4741A0 (atexit): the map, then the pool.
    ~CFMarketManager() {}

    // sub_474210 (owner in eax; manager, request, stall pointer pushed): 0x3C14 when the owner
    // has a stall already; otherwise a stall from the pool (*ppMarket asserted to be NULL) is
    // opened (CFleaMarket::Open). On success it goes into the map; on failure it is cleared
    // and freed (*ppMarket keeps pointing to it). The result of CFleaMarket::Open.
    WORD Open(CGObjPC* pOwner, CMsg* pMsg, CFleaMarket** ppMarket);
    // sub_474320 (__stdcall): the stall of the owner ID closes with the reason, is cleared and
    // goes back to the pool (no NULL assert). Nothing when there is none.
    void Close(DWORD dwOwnerID, WORD wReason);
    // sub_4743E0 / sub_474430 (manager in edi): CFleaMarket::OnSold / OnBought of the stall of
    // the owner ID, nothing when there is none.
    void OnSold(DWORD dwOwnerID);
    void OnBought(DWORD dwOwnerID);

public:
    CChunkAllocatorST<CFleaMarket>  m_Pool;         // +00
    MarketMap                       m_mapMarket;    // +5C
};

C_ASSERT(FIELD_OFFSET(CFMarketManager, m_mapMarket) == 0x5C);
