#pragma once

#include <winsock2.h>
#include <windows.h>

#include <new>

// AllocPool.h: CAllocPool, the base of the engine library's object pools
// (jmx_library\enginecommon\IMemory.h; RTTI .?AVCAllocPool@@, 0x50 bytes). It hands out fixed-size
// items from blocks it mallocs; an item is a header of two pointers (next free item, owning pool)
// followed by the object. The typed pools on top of it (one RTTI class per instantiation, the
// template arguments from the mangled names):
//   CMemPool<tag,T,count,flag>              EngineCommon\MemPool.h
//   CInstPool<tag,T,count,flag>             EngineCommon\InstPool.h
//   CAllocPoolAlign16<tag,size,count,flag>  EngineCommon\AllocPoolAlign16.h (sro_client only)
//   CMemPoolManager                         EngineCommon\MemPoolManager.h (sro_client only)
// tag is the 8-character type name as an unsigned __int64 (most significant byte first, "NVM001"
// = 0x4E564D3030310000), count the items per block, flag a value the pool code of neither binary
// reads (1 in every instantiation).
//
// SR_GameServer (d:\work2005 source) and sro_client (d:\vss-od source) differ here: the client's
// constructor takes the flag and a 16-byte alignment switch, FreeAll takes an (unread) argument,
// the vftable has a second slot (an empty notification the client's CMemPool overrides), the
// assert lines moved and the memory dump takes the bytes per line (SRO_CLIENT below).

class CAllocPool
{
public:
#ifdef SRO_CLIENT
    // 0x43BE40 (__thiscall, six stack DWORDs): the type name (must not be empty), the object
    // size, the items per block (-1: 1 / 50 / 100 by the block count), the flag (not read) and
    // the alignment switch: nonzero rounds the item stride up to 16 bytes (CAllocPoolAlign16).
    CAllocPool(unsigned __int64 qwTypeName, int nObjSize, int nGrow, int nFlag, BOOL bAlign16);
#else
    // sub_9B26E0 (pool in esi): the type name (8 characters, most significant byte first, must
    // not be empty), the object size and the items per block (-1: 1 / 50 / 100 by the block
    // count). The navigation pools pass "NVM001" .. "NVM006" (0x4E564D3030310000 ...).
    CAllocPool(unsigned __int64 qwTypeName, int nObjSize, int nGrow);
#endif
    // FreeAll (CAllocPool::scalar_deleting_dtor 0x9B26B0; client dtor 0x43BE00 / scalar
    // 0x43BE10 with FreeAll(TRUE)). The typed pools' destructors reset the vftable and end here.
    virtual ~CAllocPool();                                                      // 0
#ifdef SRO_CLIENT
    // 0x43BD60: empty (ret 4). CMemPool<..> overrides it (calls its m_pfnNotify).
    virtual void Notify(void* pArg) {}                                          // 1
#endif

    // sub_996DB0 (pool in eax; client 0x425400): an item from the free list (one more block when
    // it is empty); the in-use count goes up, the header gets the pool; the guard is checked in
    // debug mode. A failed malloc in Grow leaves the free list empty and the header write crashes.
    void* Alloc();
    // sub_996E10 (pool in esi; client 0x425470): mallocs a block of m_nGrow items (+48 bytes for
    // the block header and the 16-byte alignment) and puts its items on the free list (guard 0xCE
    // x16 behind each object in debug mode).
    void Grow();
    // sub_996EE0 (pool in eax, object in ebx; client 0x4255A0): debug mode only, the 16 guard
    // bytes behind the object must still be 0xCE (assert 357, client 365).
    void CheckGuard(void* pObj);
    // sub_997100 (out in eax, pool in ecx, address in esi; client 0x425830, __thiscall in this
    // order): the object of the item the address falls into (0 when none) and the block holding
    // the address (*ppBlock, NULL when none).
    BYTE* FindItem(const BYTE* pAddr, DWORD_PTR** ppBlock);
    // sub_996FB0 (object in ecx, pool in edi; client 0x4256E0): the item header must name this
    // pool. A cleared header asserts "already freed" (451, client 469); another pool asserts with
    // a dump of the item found near the address (461 / 479) or of the address itself (466 / 484).
    // Then the guard (debug mode).
    void CheckFree(void* pObj);
#ifdef SRO_CLIENT
    // 0x425670 (__thiscall, one stack argument it never reads: TRUE from the destructors, FALSE
    // when the last item in use came back): frees every block and clears the counters.
    void FreeAll(BOOL bArg);
#else
    // 0x996D70 (pool in edi; "_free_wrap" in IDA): frees every block and clears the counters.
    void FreeAll();
#endif
    // The asserts of CInstPool<..>::Free (inline there) for an instance not marked in use: a
    // cleared mark asserts "already freed" (783) with a dump of the object; another value
    // asserts with a dump of the item found near the instance's header (793) or of the object
    // itself (798). nObjSize: the dumped size (sizeof(T)).
    void ReportBadInstanceFree(void* pObj, int nObjSize);

#ifdef SRO_CLIENT
    // 0x4258B0 (__cdecl, this order): pszHeader, then " %02X" per byte with a line break after
    // every nPerLine-th (none when 0), as long as the text fits into cchOut.
    static void DumpMemory(char* pszOut, size_t cchOut, const char* pszHeader, const BYTE* pData,
                           int nCount, int nPerLine);
#else
    // sub_997180 (data in ecx, text in edx): pszHeader, then " %02X" per byte with a line break
    // after every 16th, as long as the text fits into cchOut.
    static void DumpMemory(char* pszOut, size_t cchOut, const char* pszHeader, const BYTE* pData,
                           int nCount);
#endif

    // The tail of every typed Delete (inline): the object is poisoned (0xFEEEFEEE), its item
    // goes back to the free list, and the last item in use frees all blocks.
    void PushFree(void* pObj);
    // The same without the poisoning (inline in CInstPool<..>::~CInstPool, sub_9AE300; the
    // client's CAllocPoolAlign16<..>::Free and CMemPoolManager::Free).
    void ReleaseItem(void* pObj);

    DWORD   m_dw04;            // +04
    DWORD   m_dw08;             // +08
    int     m_nAlloc;           // +0C items in use
    DWORD   m_dw10;             // +10
    int     m_nObjSize;         // +14 also the offset of the debug guard
    int     m_nStride;          // +18 object size + 8 (client aligned: (size + 23) & ~15)
    int     m_nGrow;            // +1C items per block, -1 automatic
    int     m_nObjOffset;       // +20 0
    int     m_nObjSize2;        // +24
    char    m_chTypeName[12];   // +28
    BOOL    m_bDebug;           // +34 guard bytes behind the objects
    DWORD_PTR* m_pFirstBlock;      // +38 block: next, item count, offset of the first item - 16
    DWORD_PTR* m_pLastBlock;       // +3C
    int     m_nBlock;           // +40
    DWORD_PTR* m_pFreeHead;        // +44 item: next, owning pool, object
    DWORD_PTR* m_pFreeTail;        // +48
    int     m_nFree;            // +4C
};

C_ASSERT(FIELD_OFFSET(CAllocPool, m_chTypeName) == 0x28);
C_ASSERT(FIELD_OFFSET(CAllocPool, m_nFree) == 0x4C);
C_ASSERT(sizeof(CAllocPool) == 0x50);
