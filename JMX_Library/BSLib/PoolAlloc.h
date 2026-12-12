#pragma once

#include <stddef.h>
#include <stdlib.h>

#include "BSLib/PoolSpinLock.h"

// Pooled small-block allocator behind the launcher's STL containers. Only the containers'
// allocation helpers call it; plain new / delete stay with the CRT's operator new (0x453625).
// It is the SGI / STLport node allocator: requests up to 128 bytes come from 16 free lists of
// 8-byte size classes, refilled 20 objects at a time from chunks taken with malloc and guarded
// by a spin lock; larger requests go to malloc / free directly. The chunks are counted and all
// of them are freed when the number of live small blocks drops back to 0.
// Like SGI's __default_alloc_template<threads, inst>, each instance has its own free lists and
// chunks; bThreads selects the spin lock. The launcher links only the locked instance. The game
// client (sro_client) links both: CPoolAlloc<false> behind std::allocator_nonthread (Allocate
// 0x401ED0, Refill 0x4021B0, ChunkAlloc 0x402220, Deallocate 0x402AE0; data 0x115E904..) and
// CPoolAlloc<true> behind its std::allocator (Allocate 0x406700, Refill 0x40C190, ChunkAlloc
// 0x40CAB0, Deallocate 0x40F7B0; data 0x115E95C..0x115E9B4; this build's client uses the
// standard std::allocator instead, targets.py). The code of
// the two is the same apart from the lock. The class name is ours (no RTTI). Like SGI's template the
// members are defined here: sro_client has the locked instance among the RTNavMeshTerrain.cpp code
// (0x402B70..0x40D110), the unlocked one in the first object of the link.
template <bool bThreads>
class CPoolAlloc
{
public:
    enum
    {
        ALIGN       = 8,
        MAX_BYTES   = 128,
        NFREELISTS  = MAX_BYTES / ALIGN,
        REFILL_OBJS = 20
    };

    // 0x4031f0
    static void* Allocate(size_t cb);
    // 0x406020
    static void Deallocate(void* p, size_t cb);

private:
    union FreeObj
    {
        FreeObj*    pNext;
        char        aData[1];
    };

    // Holds the spin lock for the scope; the original releases it from an unwind handler.
    struct CLockGuard
    {
        CLockGuard()
        {
            if (bThreads)
            {
                s_Lock.Acquire();
            }
        }

        // 0x406420
        ~CLockGuard()
        {
            if (bThreads)
            {
                s_Lock.Release();
            }
        }
    };

    // 0x405710: called with the size rounded up to the class size.
    static void* Refill(size_t cb);
    // 0x405780: carves nObjs objects of cb bytes; lowers nObjs when only fewer fit.
    static char* ChunkAlloc(size_t cb, int& nObjs);

    static size_t FreeListIndex(size_t cb)
    {
        return (cb + ALIGN - 1) / ALIGN;
    }

    static size_t RoundUp(size_t cb)
    {
        return (cb + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    }

    // Free list heads indexed by (cb + 7) / 8. Slot 0 (0x50cfec) served the original's zero-byte
    // requests and stays empty; slots 1..16 (0x50cff0) are the size classes 8..128.
    static FreeObj* volatile s_apFreeList[NFREELISTS + 1];
    static char*    s_pStartFree;       // 0x50d030
    static char*    s_pEndFree;         // 0x50d034
    static size_t   s_cbHeapSize;       // 0x50d038
    static FreeObj* s_pChunks;          // 0x50d03c  every chunk, linked through its first dword
    static size_t   s_nAllocCount;      // 0x50d040  live small blocks
    static CPoolSpinLock s_Lock;        // 0x50d044  (bThreads only)
};

template <bool bThreads>
typename CPoolAlloc<bThreads>::FreeObj* volatile CPoolAlloc<bThreads>::s_apFreeList[CPoolAlloc<bThreads>::NFREELISTS + 1] = { NULL };
template <bool bThreads>
char* CPoolAlloc<bThreads>::s_pStartFree = NULL;
template <bool bThreads>
char* CPoolAlloc<bThreads>::s_pEndFree = NULL;
template <bool bThreads>
size_t CPoolAlloc<bThreads>::s_cbHeapSize = 0;
template <bool bThreads>
typename CPoolAlloc<bThreads>::FreeObj* CPoolAlloc<bThreads>::s_pChunks = NULL;
template <bool bThreads>
size_t CPoolAlloc<bThreads>::s_nAllocCount = 0;
template <bool bThreads>
CPoolSpinLock CPoolAlloc<bThreads>::s_Lock;

// SRO_CLIENT: the game client's copy of the pool (sro_client 0x401ED0 Allocate, 0x4021B0 Refill,
// 0x402220 ChunkAlloc, 0x402AE0 Deallocate) takes no lock; the rest of the code is the same.
// That copy is CPoolAlloc<false>; the client's locked copy (0x406700 ..) is CPoolAlloc<true>.

template <bool bThreads>
void* CPoolAlloc<bThreads>::Allocate(size_t cb)
{
    if (cb > MAX_BYTES)
    {
        return malloc(cb);
    }

    // A zero-byte request takes a block of the smallest class (slot 0 would get the start of the
    // free region, which the next small block shares).
    if (cb == 0)
    {
        cb = 1;
    }
    FreeObj* volatile* ppList = s_apFreeList + FreeListIndex(cb);
    CLockGuard guard;
    FreeObj* pResult = *ppList;
    if (pResult == NULL)
    {
        pResult = static_cast<FreeObj*>(Refill(RoundUp(cb)));
    }
    else
    {
        *ppList = pResult->pNext;
    }
    if (pResult != NULL)
    {
        ++s_nAllocCount;
    }
    return pResult;
}

template <bool bThreads>
void CPoolAlloc<bThreads>::Deallocate(void* p, size_t cb)
{
    if (cb > MAX_BYTES)
    {
        free(p);
        return;
    }

    if (cb == 0)
    {
        cb = 1;
    }
    FreeObj* volatile* ppList = s_apFreeList + FreeListIndex(cb);
    CLockGuard guard;
    if (--s_nAllocCount == 0)
    {
        // No small block is live any more: give every chunk back and start over.
        FreeObj* pChunk = s_pChunks;
        while (pChunk != NULL)
        {
            FreeObj* pNext = pChunk->pNext;
            free(pChunk);
            pChunk = pNext;
        }
        s_pChunks = NULL;
        for (int i = 1; i <= NFREELISTS; ++i)
        {
            s_apFreeList[i] = NULL;
        }
        s_pStartFree = NULL;
        s_pEndFree = NULL;
        s_cbHeapSize = 0;
    }
    else
    {
        FreeObj* pObj = static_cast<FreeObj*>(p);
        pObj->pNext = *ppList;
        *ppList = pObj;
    }
}

template <bool bThreads>
void* CPoolAlloc<bThreads>::Refill(size_t cb)
{
    int nObjs = REFILL_OBJS;
    char* pChunk = ChunkAlloc(cb, nObjs);
    if (pChunk == NULL || nObjs == 1)
    {
        return pChunk;
    }

    // The first object goes to the caller, the others onto the free list.
    FreeObj* pNext = reinterpret_cast<FreeObj*>(pChunk + cb);
    s_apFreeList[FreeListIndex(cb)] = pNext;
    for (int i = 1; ; ++i)
    {
        FreeObj* pCur = pNext;
        pNext = reinterpret_cast<FreeObj*>(reinterpret_cast<char*>(pNext) + cb);
        if (nObjs - 1 == i)
        {
            pCur->pNext = NULL;
            break;
        }
        pCur->pNext = pNext;
    }
    return pChunk;
}

template <bool bThreads>
char* CPoolAlloc<bThreads>::ChunkAlloc(size_t cb, int& nObjs)
{
    size_t cbTotal = cb * nObjs;
    size_t cbLeft = s_pEndFree - s_pStartFree;
    while (cbLeft < cbTotal)
    {
        if (cbLeft >= cb)
        {
            // Hand out as many whole objects as are left.
            nObjs = (int)(cbLeft / cb);
            cbTotal = cb * nObjs;
            char* pResult = s_pStartFree;
            s_pStartFree += cbTotal;
            return pResult;
        }

        size_t cbToGet = 2 * cbTotal + RoundUp(s_cbHeapSize >> 4);
        if (cbLeft > 0)
        {
            // Keep the remainder of the old chunk on its free list.
            FreeObj* volatile* ppList = s_apFreeList + FreeListIndex(cbLeft);
            reinterpret_cast<FreeObj*>(s_pStartFree)->pNext = *ppList;
            *ppList = reinterpret_cast<FreeObj*>(s_pStartFree);
        }

        FreeObj* pNewChunk = static_cast<FreeObj*>(malloc(cbToGet + sizeof(FreeObj)));
        s_pStartFree = reinterpret_cast<char*>(pNewChunk);
        char* pStart;
        if (pNewChunk != NULL)
        {
            pNewChunk->pNext = s_pChunks;
            s_pChunks = pNewChunk;
            pStart = reinterpret_cast<char*>(pNewChunk) + sizeof(FreeObj);
        }
        else
        {
            // Out of memory: use a free block of this or a larger class as the new region.
            FreeObj* pFound = NULL;
            size_t cbFound = 0;
            for (size_t i = cb; i <= MAX_BYTES; i += ALIGN)
            {
                FreeObj* volatile* ppList = s_apFreeList + FreeListIndex(i);
                FreeObj* p = *ppList;
                if (p != NULL)
                {
                    *ppList = p->pNext;
                    pFound = p;
                    cbFound = i;
                    break;
                }
            }
            if (pFound != NULL)
            {
                s_pEndFree = reinterpret_cast<char*>(pFound) + cbFound;
                s_pStartFree = reinterpret_cast<char*>(pFound);
                cbLeft = s_pEndFree - s_pStartFree;
                continue;
            }

            s_pEndFree = NULL;
            pNewChunk = static_cast<FreeObj*>(malloc(cbToGet + sizeof(FreeObj)));
            if (pNewChunk == NULL)
            {
                s_pStartFree = NULL;
                return NULL;
            }
            pNewChunk->pNext = s_pChunks;
            s_pChunks = pNewChunk;
            pStart = reinterpret_cast<char*>(pNewChunk) + sizeof(FreeObj);
        }
        s_cbHeapSize += cbToGet;
        s_pEndFree = pStart + cbToGet;
        s_pStartFree = pStart;
        cbLeft = s_pEndFree - s_pStartFree;
    }

    char* pResult = s_pStartFree;
    s_pStartFree += cbTotal;
    return pResult;
}
