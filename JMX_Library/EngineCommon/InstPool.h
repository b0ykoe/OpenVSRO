#pragma once

#include "EngineCommon/AllocPool.h"

// CInstPool<qwTypeName, T, nCount, nFlag> (IMemory.h): a CAllocPool of items holding one T behind a
// 12-byte header (padded up to the alignment of T: 16 for the 8-aligned CEFGroup / CEFEffect); freed instances are not destroyed but reset and kept on a list of their own for
// reuse (their vftable saved in the header, the object poisoned). One RTTI class per
// instantiation, e.g. .?AV?$CInstPool@$0EOFGENDADADBAAAA@VCRTNavMeshTerrain@@$09$00@@
// = CInstPool<0x4E564D3030310000 ("NVM001"), CRTNavMeshTerrain, 10, 1>.
// SR_GameServer: vftables CInstPool<.., CRTNavMeshTerrain, ..> 0xB43AC4 and <.., CRTNavMeshObj, ..>
// 0xB43ACC (one slot), the pools defined in NavMesh_new\MapLoader.cpp (static constructors
// 0x9AC3F0 / 0x9AC5C0). sro_client: the same layout and code (e.g. CInstPool<"MAP001",
// SBlockCache, 500, 1>: constructor 0xA01F20, destructor 0xA090C0, body 0xA057B0), the base
// constructed with (.., nFlag, FALSE) and the second (empty) slot of CAllocPool.
template <unsigned __int64 qwTypeName, class T, int nCount, int nFlag>
class CInstPool : public CAllocPool
{
public:
    // The item header (12 bytes before the instance).
    struct Item
    {
        Item*   pNext;      // +00 the next freed instance
        BYTE    byInUse;    // +04 1 while handed out
        BYTE    ab05[3];    // +05
        DWORD_PTR dwVftable;  // +08 the vftable of the freed instance
    };

    // The object follows the header at the alignment of T: +0C for the 4-aligned (and the packed)
    // objects, +10 for the 8-aligned ones (CEFGroup 0x78 -> item 0x88, CEFEffect 0x2A8 -> item
    // 0x2B8; CEFElement 0x23C stays at +0C -> item 0x248; pool constructors 0xC855A0 / 0xC85640 /
    // 0xC855F0 store the header size in m_nObjOffset and Alloc returns item + 0x10 / + 0x0C).
    // A function, not a class-scope constant: the pools are members of CEFChunkObj<T>, a base of T, so
    // the class is instantiated while T is still incomplete, where __alignof(T) is 0 and a constant
    // came out as 0 (the header then overlapped the object's vptr). Function bodies are instantiated
    // where T is complete.
    static size_t ObjOffset()
    {
        return (sizeof(Item) + __alignof(T) - 1) & ~(__alignof(T) - 1);
    }

    // The instance inside an item and back.
    static T* ObjectOf(Item* pItem)
    {
        return reinterpret_cast<T*>(reinterpret_cast<BYTE*>(pItem) + ObjOffset());
    }
    static Item* ItemOf(T* p)
    {
        return reinterpret_cast<Item*>(reinterpret_cast<BYTE*>(p) - ObjOffset());
    }

    // 0x9AC5F1 (inline in the static constructor; client 0xA01F20): items of the header and the
    // object. The client rounds the item size up to 8 (SWorld's pools: SBlockCache 12 + 3300 =
    // 3312, SIsBig 12 + 219 -> 232 (header still 12, 0xA01FC0), SRegionCache 12 + 11139 -> 11152;
    // CEFGroup 16 + 120 = 136).
    CInstPool()
#ifdef SRO_CLIENT
        : CAllocPool(qwTypeName, (ObjOffset() + sizeof(T) + 7) & ~7, nCount, nFlag, FALSE)
#else
        : CAllocPool(qwTypeName, (int)(ObjOffset() + sizeof(T)), nCount)
#endif
    {
        m_pInstTail = NULL;
        m_pInstHead = NULL;
        m_nInst = 0;
        m_nObjOffset = (int)ObjOffset();
        m_nObjSize2 = sizeof(T);
    }

    // CInstPool<.., CRTNavMeshTerrain, ..>::Alloc (sub_9AC4F0) / <.., CRTNavMeshObj, ..>::Alloc
    // (sub_9AC6D0): a freed instance is taken first (its vftable restored when the object is
    // still poisoned; the guard checked in debug mode), else a new item is constructed; both
    // are marked in use, then T::ResetForPool(1).
    T* Alloc()
    {
        Item* pItem = m_pInstHead;
        T* p;
        if (pItem)
        {
            Item* pNext = pItem->pNext;
            m_pInstHead = pNext;
            if (!pNext)
                m_pInstTail = pNext;
            --m_nInst;
            p = ObjectOf(pItem);
            DWORD_PTR* pdwVftable = reinterpret_cast<DWORD_PTR*>(p);
            if (*pdwVftable == 0xFEEEFEEE)
                *pdwVftable = pItem->dwVftable;
            if (m_bDebug)
                CheckGuard(pItem);
            pItem->byInUse = 1;
            pItem->pNext = NULL;
        }
        else
        {
            // CAllocPool::Alloc never returns NULL (a failed block crashes there).
            pItem = static_cast<Item*>(CAllocPool::Alloc());
            pItem->byInUse = 1;
            pItem->pNext = NULL;
            p = new (ObjectOf(pItem)) T;
        }
        p->ResetForPool(1);
        return p;
    }

    // CInstPool<.., CRTNavMeshObj, ..>::Free (0x98E9A0) / <.., CRTNavMeshTerrain, ..>::Free
    // (sub_98E820; client 0x4163C0), __thiscall on the object: an instance not marked in use
    // asserts; then the mark is cleared, the object is reset (T::ResetForPool(0)), its item
    // checked against the pool and appended to the freed instances.
    void Free(T* p)
    {
        Item* pItem = ItemOf(p);
        if (pItem->byInUse != 1)
            ReportBadInstanceFree(p, sizeof(T));
        pItem->byInUse = 0;
        p->ResetForPool(0);
        CheckFree(pItem);
        ++m_nInst;
        pItem->pNext = NULL;
        if (m_pInstHead)
            m_pInstTail->pNext = pItem;
        else
            m_pInstHead = pItem;
        m_pInstTail = pItem;
        pItem->dwVftable = *reinterpret_cast<DWORD_PTR*>(p);
        *reinterpret_cast<DWORD_PTR*>(p) = 0xFEEEFEEE;
    }

    // CInstPool<.., CRTNavMeshTerrain, ..>::dtor (0x9AC480) / <.., CRTNavMeshObj, ..>::dtor
    // (0x9AC660; slot 0 0x9ACDF0 / 0x9ACE10), the body sub_9AE300 (pool in eax; client 0xA057B0):
    // every freed instance (CheckFree of its item first) gets its vftable back and is destroyed,
    // its item goes back to the free list (the last item in use frees all blocks); then the
    // list is empty and the base destructor frees the blocks (FreeAll).
    virtual ~CInstPool()
    {
        DestroyFreeInstances();
    }

    // The body of the destructor (sub_9AE300 / client 0xA057B0; called on its own by the EasyFx
    // shut-down, CEFSystem::Shutdown: 0xC85350 / 0xC852C0 / 0xC85470 / 0xC853E0 / 0xC851A0 / 0xC85230):
    // every freed instance (CheckFree of its item first) gets its vftable back and is destroyed, its
    // item goes back to the free list (the last item in use frees all blocks); the list is left empty.
    // Instances still handed out are not touched.
    void DestroyFreeInstances()
    {
        Item* pItem = m_pInstHead;
        while (pItem)
        {
            Item* pCur = pItem;
            pItem = pItem->pNext;
            CheckFree(pCur);
            T* p = ObjectOf(pCur);
            *reinterpret_cast<DWORD_PTR*>(p) = pCur->dwVftable;
            p->~T();
            ReleaseItem(pCur);
        }
        m_pInstTail = NULL;
        m_pInstHead = NULL;
        m_nInst = 0;
    }

public:
    Item*   m_pInstHead;    // +50
    Item*   m_pInstTail;    // +54
    int     m_nInst;        // +58 freed instances
};
