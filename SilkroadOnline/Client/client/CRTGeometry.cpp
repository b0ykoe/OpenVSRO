#include "CRTGeometry.h"
#include "EngineCommon/MemPool.h"   // CMemPool: the pools defined here
#include "SMaterialTextureSource.h"
#include "CCompoundObj.h"    // m_owner->m_lodIndex (GetIndexBufferVariant)
#include "CResObject.h"      // m_resource: the meshes, material sets, render buffers and batch slots
#include "CIBStatic.h"       // CIBStatic<unsigned short> : IIndexBuffer (the resource index buffers)
#include "CPrimMesh.h"       // the resource's mesh primitives
#include "CRTMeshDynamic.h"  // g_poolRTMeshDynamic / g_poolRTMesh (the runtime mesh pools)
#include "PrimGroup.h"       // the resource's mesh groups
#include "CPrimMtrlSet.h"    // CResObject::GetMaterialCount
#include "CPrimMtrl.h"       // the resource materials
#include "CPrimTexture.h"    // SCRTGeometryRangeElem::GetLightmapTexture
#include "ModDataFactory.h"   // CreateModData / DestroyModData (0xC0B460 / 0xC061E0)
#include "ModDataProgEquipPow.h" // m_effectData: the owned equipment-glow modifier
#include "CGlobalObj.h"      // g_GlobalObj (0x01112FB0): the dynamic batching switch
#include "ModDataFactory.h"  // CreateModData / DestroyModData (0xC0B460 / 0xC061E0)
#include "ModDataProgEquipPow.h"   // m_effectData: the equipment glow
#include "BSLib/BSDebug.h"   // BSAssertDialog (0x49E490)
#include "EngineCommon/AllocPool.h"   // CAllocPool: the real engine pools backing the meshes/batches/caches
#include <new>                        // placement new over a pool block (the mapped object ctors)
#include <string.h>                   // memcpy
#include <stdlib.h>                   // free
#include <intrin.h>                   // __debugbreak

// The material-set bounds assert dialog used by the original (0x49E490, AL = continue/stop); declared
// locally as in CGWndBase.cpp rather than via BSDebug.h (whose BSAssertDialog is the 0x411480 variant).

// ==================================================================================================
// Foreign subsystem bindings reached from here. CCompoundObj is ported but these entries are not in
// its header; the resource/primitive/material record classes and the batch CPU-buffer / cache helpers
// are not yet ported. Each is reached through a named __thiscall function pointer (VC2005 forbids a
// free __thiscall declaration, so the ECX receiver is the first pointer parameter) or, for the two
// __cdecl factory/release helpers, a plain extern. They are unresolved externs in the FAST client_lib
// (a .lib with no exe link) and resolve when their owners land.
// ==================================================================================================

// --- the four pooled allocators (CAllocPool globals). Only their addresses are taken; the accessed
//     layout is the real CAllocPool view (EngineCommon/AllocPool.h). -------------------------------
// The batch and cache pools (RTTI CMemPool<"S00048",MtlMeshBatch,1000,1> / <"S00049",CRTAniGroup,1000,1>;
// static initialisers 0xD7A4E0 / 0xD7A530).
CMemPool<0x5330303034380000ui64, SCRTGeometryBatchElem, 1000, 1> g_geometryBatchPool;   // 0x1114310
CMemPool<0x5330303034390000ui64, SCRTGeometryCacheElem, 1000, 1> g_geometryCachePool;   // 0x1114368


// ResObject.h assert path reproduced from the original material-set bounds check.
static const char s_szResObjectFile[] =
    "d:\\project\\silkroadonline\\tools & plugins\\simpleviewer\\objengine\\ResObject.h";

// --------------------------------------------------------------------------------------------------
// Pooled object helpers (the inlined tails of the original's pool pop / push-free paths).
// --------------------------------------------------------------------------------------------------

// 0xC38F20 (a free function of RTGeometry.cpp): return a runtime mesh to its pool - the dynamic pool
// when its m_flag1C is set (CRTMeshDynamic sets it), else the plain one.
static void ReleaseRuntimeMesh(CRTMesh* mesh)
{
    if (mesh->m_flag1C)
        g_poolRTMeshDynamic.Delete(static_cast<CRTMeshDynamic*>(mesh));
    else
        g_poolRTMesh.Delete(mesh);
}
static CAllocPool* BatchPool()       { return &g_geometryBatchPool; }
static CAllocPool* CachePool()       { return &g_geometryCachePool; }

// Return a pooled object's block to its pool's FIFO free list (inlined tail of CAllocPool::PushFree),
// releasing the whole pool once the last live object is returned.
static void PoolPushFree(CAllocPool* pool, void* object)
{
    pool->PushFree(object);
}

// 0xC3A5B0 wrapper: check, destroy the data stream, return the block (used by ClearRuntimeMeshes).
static void ReleaseGeometryBatch(SCRTGeometryBatchElem* batch)
{
    CAllocPool* pool = BatchPool();
    pool->CheckFree(batch);
    batch->~SCRTGeometryBatchElem();   // 0xC3A5B0
    PoolPushFree(pool, batch);
}

// The named-cache release path used by Clear (CheckFree + C3BAE0 + pool push-free).
static void ReleaseDualHashCache(SCRTGeometryCacheElem* cache)
{
    CAllocPool* pool = CachePool();
    pool->CheckFree(cache);
    cache->~SCRTGeometryCacheElem();   // 0xC3BAE0 (compiler-generated)
    PoolPushFree(pool, cache);
}

// 0xC401C0: a raw block from the cache pool with the two hash maps constructed over it (0xC40150).
static SCRTGeometryCacheElem* AllocateDualHashCache()
{
    CAllocPool* pool = CachePool();
    void* block = pool->Alloc();
    if (!block)
        return NULL;
    return new (block) SCRTGeometryCacheElem();
}

// --------------------------------------------------------------------------------------------------
// Lifecycle
// --------------------------------------------------------------------------------------------------

// 0xC40620
CRTGeometry::CRTGeometry()
{
    // The vptr and the container members (m_meshes, m_batches, m_namedCaches, m_materialSlots[5],
    // m_materialOverrides) are compiler-constructed here, matching the original's inlined
    // vector / string-tree / hash-map construction. Only the scalars are set explicitly.
    m_owner = NULL;
    m_resource = NULL;
    m_materialSet = 0;
    m_alternateMesh = NULL;
    m_hasGeometryData = 0;
    m_materialCoverageBuilt = 0;
    m_field98 = 1;
    m_effectData = NULL;
}

// 0xC40910 (reached from the slot-0 deleting thunk 0xC40F80, which the compiler generates).
CRTGeometry::~CRTGeometry()
{
    Clear();
    // m_materialOverrides, m_materialSlots[5], m_namedCaches, m_batches and m_meshes tear themselves
    // down here (compiler-generated reverse member destruction), matching the original's inlined
    // bucket / string-tree / vector teardown.
}

// 0xC3ACF0
void CRTGeometry::ClearRuntimeMeshes()
{
    // Batches first (they borrow the meshes), then the meshes themselves.
    for (LVector<SCRTGeometryBatchElem*>::Type::iterator it = m_batches.begin(); it != m_batches.end(); ++it)
        ReleaseGeometryBatch(*it);
    m_batches.clear();

    for (LVector<CRTMesh*>::Type::iterator mit = m_meshes.begin(); mit != m_meshes.end(); ++mit)
        ReleaseRuntimeMesh(*mit);
    m_meshes.clear();
}

// 0xC405C0
void CRTGeometry::ClearMaterialCoverage()
{
    for (int variant = 0; variant < 5; ++variant)
        m_materialSlots[variant].clear();
    m_materialCoverageBuilt = 0;
}

// 0xC40710
void CRTGeometry::Clear()
{
    ClearRuntimeMeshes();

    // Release each named cache's pooled record in key order, then drop the map entries.
    for (LMap<LString, SCRTGeometryCacheElem*>::Type::iterator it = m_namedCaches.begin();
         it != m_namedCaches.end(); ++it)
        ReleaseDualHashCache(it->second);
    m_namedCaches.clear();

    ClearMaterialCoverage();

    // The override hash map clears its internal list and resets its nine bucket boundaries here.
    m_materialOverrides.clear();

    // BUG: Clear leaves m_alternateMesh dangling at a released mesh and does not reset
    // m_hasGeometryData (that is reset only by RebuildGeometryDataStreams).
    if (m_effectData)
    {
        DestroyModData(m_effectData);
        m_effectData = NULL;
    }
}

// --------------------------------------------------------------------------------------------------
// Runtime geometry build
// --------------------------------------------------------------------------------------------------

// 0xC3FF50
BOOL CRTGeometry::InitializeRuntimeGeometry(CCompoundObj* owner, CResObject* resource, int materialSet)
{
    m_owner = owner;
    m_resource = resource;
    m_materialSet = materialSet;
    return BuildRuntimeGeometry();
}

// 0xC3F970
BOOL CRTGeometry::BuildRuntimeGeometry()
{
    ClearRuntimeMeshes();

    const int dynamicBatchEnabled = g_GlobalObj.IsDynamicBatchEnabled();   // 0x0111314C (g_GlobalObj + 0x19C)

    for (CResObject::MeshGroupVector::iterator bit = m_resource->m_vecMeshGroups.begin();
         bit != m_resource->m_vecMeshGroups.end(); ++bit)
    {
        PrimGroup* group = *bit;
        for (LVector<CPrimMesh*>::Type::iterator pit = group->vecMeshes.begin();
             pit != group->vecMeshes.end(); ++pit)
        {
            CPrimMesh* primitive = *pit;

            // Eligible for dynamic batching when the global switch is on and the mesh carries cloth data
            // (both cloth vectors).
            bool eligible = dynamicBatchEnabled != 0 && primitive->HasClothData();

            // Allocate the runtime mesh from the matching pool. BUG: a failed pool Alloc is used
            // unchecked by the original (the vtable call below would then fault).
            CRTMesh* mesh;
            if (eligible)
                mesh = g_poolRTMeshDynamic.New();         // CRTMeshDynamic ctor 0xC80590
            else
                mesh = g_poolRTMesh.New();                // CRTMesh ctor 0xC336F0

            // Virtual slot 1 = Initialize(primitive); the dynamic override is dispatched for a dynamic
            // mesh. On failure release only this mesh (BUG: earlier appended meshes/batches are kept).
            if (!mesh->Initialize(primitive))
            {
                ReleaseRuntimeMesh(mesh);
                return FALSE;
            }

            // A mesh with a navigation sub-mesh on a resource with a skeleton.
            if (primitive->m_node254 && m_resource->m_pSkeleton)
            {
                m_alternateMesh = mesh;
                m_owner->SetAlternateFlag(1);
            }
            m_meshes.push_back(mesh);

            if (!eligible)
                continue;

            // Group the mesh into the batch sharing its primitive's material id.
            DWORD materialId = static_cast<DWORD>(primitive->m_nMaterialIndex);   // mesh->m_primitive is it

            SCRTGeometryBatchElem* batch = NULL;
            for (LVector<SCRTGeometryBatchElem*>::Type::iterator batchIt = m_batches.begin();
                 batchIt != m_batches.end(); ++batchIt)
            {
                if ((*batchIt)->materialId == materialId)
                {
                    batch = *batchIt;
                    break;
                }
            }

            if (!batch)
            {
                void* block = BatchPool()->Alloc();
                batch = block ? new (block) SCRTGeometryBatchElem() : NULL;   // 0xC3E490

                // BUG: the material lookup and handle results are assumed non-null before dereference.
                CPrimMtrl* material = m_resource->GetMaterial(m_materialSet, materialId);
                IDirect3DTexture9* pTexture = material->GetTexture();   // 0xBF8280

                batch->materialId = materialId;
                batch->dwMaterialFlags = material->m_data.dwFlags;
                batch->pTexture = pTexture;
                batch->diffuse[0] = material->m_data.material.Diffuse.r;
                batch->diffuse[1] = material->m_data.material.Diffuse.g;
                batch->diffuse[2] = material->m_data.material.Diffuse.b;
                batch->diffuse[3] = material->m_data.material.Diffuse.a;
                batch->specular[0] = material->m_data.material.Specular.r;
                batch->specular[1] = material->m_data.material.Specular.g;
                batch->specular[2] = material->m_data.material.Specular.b;
                batch->specular[3] = material->m_data.material.Specular.a;
                batch->power = material->m_data.material.Power;

                m_batches.push_back(batch);
            }

            batch->meshes.push_back(mesh);
        }
    }

    return TRUE;
}

// 0xC38F50
void CRTGeometry::RebuildGeometryDataStreams()
{
    m_hasGeometryData = 0;
    for (LVector<SCRTGeometryBatchElem*>::Type::iterator it = m_batches.begin(); it != m_batches.end(); ++it)
    {
        SCRTGeometryBatchElem* batch = *it;
        batch->AllocateCpuBuffers();                        // capacity sized from all meshes

        DWORD cpuVertexOffset = 0;
        int   cpuIndexOffset = 0;
        for (LVector<CRTMesh*>::Type::iterator mit = batch->meshes.begin(); mit != batch->meshes.end(); ++mit)
        {
            CRTMesh* mesh = *mit;
            if (mesh->m_field10)                            // mesh enabled (+0x10)
                batch->AppendMeshGeometry(mesh, &cpuVertexOffset, &cpuIndexOffset);
        }
        if (batch->usedIndexCount > 0)
            m_hasGeometryData = 1;
    }
}

// --------------------------------------------------------------------------------------------------
// Queries
// --------------------------------------------------------------------------------------------------

// 0xC39050
int CRTGeometry::CountGeometryTriangles() const
{
    int total = 0;
    for (LVector<SCRTGeometryBatchElem*>::Type::const_iterator it = m_batches.begin();
         it != m_batches.end(); ++it)
        total += (*it)->usedIndexCount / 3;   // signed division, per batch
    return total;
}

// 0xC390C0
int CRTGeometry::CountGeometryVertices() const
{
    int total = 0;
    for (LVector<SCRTGeometryBatchElem*>::Type::const_iterator it = m_batches.begin();
         it != m_batches.end(); ++it)
        total += (*it)->usedVertexCount;
    return total;
}

// 0xC391E0
void CRTGeometry::CalculateTransformedBounds(float* pOutBounds, const SCompoundMatrix* pMatrix)
{
    const float kBoundsEmpty = 9.9999997e37f;
    pOutBounds[0] = kBoundsEmpty;
    pOutBounds[1] = kBoundsEmpty;
    pOutBounds[3] = -kBoundsEmpty;
    pOutBounds[2] = kBoundsEmpty;
    pOutBounds[4] = -kBoundsEmpty;
    pOutBounds[5] = -kBoundsEmpty;
    for (LVector<CRTMesh*>::Type::iterator it = m_meshes.begin(); it != m_meshes.end(); ++it)
        (*it)->TransformVerticesIntoBounds(reinterpret_cast<SCompoundBounds*>(pOutBounds), pMatrix);   // the six floats
}

// 0xC392A0
void CRTGeometry::ApplyMeshState(int enabled)
{
    for (LVector<CRTMesh*>::Type::iterator it = m_meshes.begin(); it != m_meshes.end(); ++it)
        (*it)->SetState(enabled);             // no rebuild
}

// 0xC39F70
IDirect3DBaseTexture9* CRTGeometry::GetMaterialTexture(DWORD dwMaterialId)
{
    if (!m_materialOverrides.empty())
    {
        const DWORD dwKey = ((DWORD)(WORD)m_materialSet << 16) | (WORD)dwMaterialId;
        LHashMap<DWORD, DWORD>::Type::iterator it = m_materialOverrides.find(dwKey);
        if (it != m_materialOverrides.end())
        {
            // The payload is the override object (stored as a DWORD).
            SMaterialTextureSource* pSource = reinterpret_cast<SMaterialTextureSource*>(it->second);
            if (pSource->vfptr->GetTexture(pSource))
                return pSource->vfptr->GetTexture(pSource);
        }
    }
    CPrimMtrl* pMaterial = m_resource->GetMaterial(m_materialSet, dwMaterialId);
    if (!pMaterial)
        return NULL;
    return pMaterial->GetTexture();   // 0xBF8280
}

// 0xC337F0
BOOL CRTGeometry::IntersectSegment(const D3DXVECTOR3* pStart, const D3DXVECTOR3* pEnd, SSegmentHit* pHit,
                                   int /*nUnused*/)
{
    return m_resource->IntersectSegment(pStart, pEnd, pHit);
}

// 0xC35050
void CRTGeometry::SetMeshState(int nIndex, int enabled)
{
    if (nIndex >= 0 && nIndex < (int)m_meshes.size())
        m_meshes[nIndex]->SetState(enabled);
}

// 0xC39300
CRTMesh* CRTGeometry::FindMeshByPrimitive(CPrimMesh* primitive) const
{
    for (LVector<CRTMesh*>::Type::const_iterator it = m_meshes.begin(); it != m_meshes.end(); ++it)
    {
        CRTMesh* mesh = *it;
        if (mesh->m_primitive == primitive)
            return mesh;
    }
    return NULL;
}

// 0xC337C0
int CRTGeometry::GetIndexBufferVariant() const
{
    WORD wClassification = m_resource->GetClassification();
    if (wClassification < 2 || wClassification == 5)
        return m_owner->m_lodIndex;
    return 0;
}

// 0xC35030
IIndexBuffer<unsigned short>* CRTGeometry::GetLightmapIndexBuffer() const
{
    if (m_resource->m_pLightmapIndexBuffer)
        return m_resource->m_pLightmapIndexBuffer;
    int nVariant = GetIndexBufferVariant();
    if (!m_resource->m_apIndexBuffer[nVariant])
        nVariant = 0;
    return m_resource->m_apIndexBuffer[nVariant];
}

// --------------------------------------------------------------------------------------------------
// Named dual-hash cache access
// --------------------------------------------------------------------------------------------------

// 0xC3A970
DWORD CRTGeometry::FindNamedGeometryValueA(const LString& name, DWORD key)
{
    LMap<LString, SCRTGeometryCacheElem*>::Type::iterator it = m_namedCaches.find(name);
    if (it == m_namedCaches.end())
        return 0;
    SCRTGeometryCacheElem* cache = it->second;
    LHashMap<DWORD, DWORD>::Type::iterator found = cache->valuesA.find(key);
    return (found != cache->valuesA.end()) ? found->second : 0;
}

// 0xC3A9E0
DWORD CRTGeometry::FindNamedGeometryValueB(const LString& name, DWORD key)
{
    LMap<LString, SCRTGeometryCacheElem*>::Type::iterator it = m_namedCaches.find(name);
    if (it == m_namedCaches.end())
        return 0;
    SCRTGeometryCacheElem* cache = it->second;
    LHashMap<DWORD, DWORD>::Type::iterator found = cache->valuesB.find(key);
    return (found != cache->valuesB.end()) ? found->second : 0;
}

// 0xC40230
DWORD* CRTGeometry::SetNamedGeometryCacheValueA(const LString& name, DWORD key, DWORD value)
{
    LMap<LString, SCRTGeometryCacheElem*>::Type::iterator it = m_namedCaches.find(name);
    SCRTGeometryCacheElem* cache;
    if (it == m_namedCaches.end())
    {
        cache = AllocateDualHashCache();
        m_namedCaches.insert(std::make_pair(name, cache));
    }
    else
    {
        cache = it->second;
    }
    DWORD& slot = cache->valuesA[key];    // hash_map::operator[] inserts the key if absent
    slot = value;
    return &slot;
}

// 0xC40340
DWORD* CRTGeometry::SetNamedGeometryCacheValueB(const LString& name, DWORD key, DWORD value)
{
    LMap<LString, SCRTGeometryCacheElem*>::Type::iterator it = m_namedCaches.find(name);
    SCRTGeometryCacheElem* cache;
    if (it == m_namedCaches.end())
    {
        cache = AllocateDualHashCache();
        m_namedCaches.insert(std::make_pair(name, cache));
    }
    else
    {
        cache = it->second;
    }
    DWORD& slot = cache->valuesB[key];
    slot = value;
    return &slot;
}

// --------------------------------------------------------------------------------------------------
// Material-pair overrides and effect modifier data
// --------------------------------------------------------------------------------------------------

// 0xC3F880
BOOL CRTGeometry::SetMaterialPairOverride(unsigned first, unsigned second, DWORD value)
{
    // Override material indices run 0..17; anything larger is rejected.
    if (first > 0x11 || second > 0x11)
        return FALSE;

    DWORD packedPair = ((first & 0xFFFF) << 16) | (second & 0xFFFF);   // first high WORD, second low WORD
    LHashMap<DWORD, DWORD>::Type::iterator it = m_materialOverrides.find(packedPair);
    if (it == m_materialOverrides.end())
    {
        // Not present: a nonzero payload inserts; a zero payload is a no-op but still succeeds.
        if (value)
            m_materialOverrides.insert(std::make_pair(packedPair, value));
    }
    else
    {
        // Present: a nonzero payload updates in place; a zero payload erases the override.
        if (value)
            it->second = value;
        else
            m_materialOverrides.erase(it);
    }
    return TRUE;
}

// 0xC350A0
BOOL CRTGeometry::ConfigureGeometryEffectData(int modifierKey, const float* pScroll, const LString* pTexture,
                                              DWORD dwStage0ColorOp, DWORD dwStage1ColorOp, const float* pColorFrom,
                                              const float* pColorTo, DWORD dwPulsePeriod, BOOL bAlphaTest)
{
    // BUG: the old effect is released before the replacement is known to load/install successfully.
    if (m_effectData)
    {
        DestroyModData(m_effectData);
        m_effectData = NULL;
    }

    // BUG: the factory result is dereferenced without a null check.
    ModDataProgEquipPow* effect = static_cast<ModDataProgEquipPow*>(CreateModData(PROG_EQUIP_POW_CLASS_ID));
    effect->m_header = PROG_EQUIP_POW_CLASS_ID;
    effect->m_fScrollU = pScroll[0];
    effect->m_fScrollV = pScroll[1];

    if (!effect->LoadTexture(pTexture))
    {
        DestroyModData(effect);
        return FALSE;
    }

    effect->m_dwStage0ColorOp = dwStage0ColorOp;
    effect->m_dwStage1ColorOp = dwStage1ColorOp;
    effect->m_afColorFrom[0] = pColorFrom[0];
    effect->m_afColorFrom[1] = pColorFrom[1];
    effect->m_afColorFrom[2] = pColorFrom[2];
    effect->m_afColorTo[0] = pColorTo[0];
    effect->m_afColorTo[1] = pColorTo[1];
    effect->m_afColorTo[2] = pColorTo[2];
    effect->m_dwPulsePeriod = dwPulsePeriod;
    effect->m_bAlphaTest = bAlphaTest;

    if (!m_owner->SetResourceModifier((DWORD)modifierKey, PROG_EQUIP_POW_CLASS_ID, effect))
    {
        DestroyModData(effect);
        return FALSE;
    }

    m_effectData = effect;
    return TRUE;
}

// --------------------------------------------------------------------------------------------------
// Material coverage
// --------------------------------------------------------------------------------------------------

// 0xC40A50
void CRTGeometry::BuildMaterialCoverage()
{
    // The resource's classification (virtual slot 1, the packed type read as 16 bits) gates coverage:
    // nonzero means "skip".
    if (static_cast<unsigned short>(m_resource->GetPackedType()))
        return;

    m_materialCoverageBuilt = 0;

    if (m_materialSet > 4 &&
        !BSAssertDialog(495, s_szResObjectFile, "(iMtrlID >= 0) && (iMtrlID < MATERIALSET_MAXCOUNTMAX)"))
        __debugbreak();

    // Require the selected material-set pointer and a nonempty resource descriptor vector.
    if (!m_resource->m_apMaterialSets[m_materialSet])
        return;
    if (m_resource->m_avecPrimitives[CResObject::PRIMLIST_MESH].empty())
        return;

    int slotCount = m_resource->GetMaterialCount(m_materialSet);
    if (slotCount <= 0)
        return;

    // Detection: scan source variant 0; only slots with a nonzero triangle count participate. The run
    // is rebuilt only if at least one of their primitives maps to a disabled runtime mesh.
    bool disabledFound = false;
    LVector<SCRTGeometryMaterialSlotElem>::Type& sourceSlots0 = m_resource->m_avecBatches[0];
    for (int slotIndex = 0; slotIndex < slotCount && !disabledFound; ++slotIndex)
    {
        SCRTGeometryMaterialSlotElem& sourceSlot = sourceSlots0[slotIndex];
        if (!sourceSlot.triangleCount)
            continue;
        for (LVector<CPrimMesh*>::Type::iterator pit = sourceSlot.primitives.begin();
             pit != sourceSlot.primitives.end(); ++pit)
        {
            // BUG: FindMeshByPrimitive result is dereferenced (+0x10) without a null check.
            CRTMesh* mesh = FindMeshByPrimitive(*pit);
            if (!mesh->m_field10)                 // a disabled mesh forces a rebuild
            {
                disabledFound = true;
                break;
            }
        }
    }

    if (!disabledFound)
        return;

    // Rebuild the accepted index runs for all five material variants.
    for (int variant = 0; variant < 5; ++variant)
    {
        LVector<SCRTGeometryMaterialSlotElem>::Type& outputSlots = m_materialSlots[variant];
        // BUG: resized only when empty; a stale nonempty vector shorter than slotCount faults below.
        if (outputSlots.empty())
            outputSlots.resize(slotCount);

        LVector<SCRTGeometryMaterialSlotElem>::Type& sourceSlots = m_resource->m_avecBatches[variant];

        // The 56-byte range accumulator is shared across all output slots of this variant; its nested
        // vectors stay empty in this path. firstIndex/indexCount and runningIndex carry across slots.
        SCRTGeometryRangeElem tempRange;
        tempRange.firstIndex = 0;
        tempRange.indexCount = 0;
        tempRange.baseVertex = 0;
        tempRange.vertexCount = 0;
        tempRange.pLightmapTexture = NULL;
        tempRange.sourceRange = NULL;
        int runningIndex = 0;

        for (int slotIndex = 0; slotIndex < slotCount; ++slotIndex)
        {
            SCRTGeometryMaterialSlotElem& outputSlot = outputSlots[slotIndex];
            outputSlot.Clear();

            SCRTGeometryMaterialSlotElem& sourceSlot = sourceSlots[slotIndex];
            outputSlot.field18 = sourceSlot.field18;
            outputSlot.field14 = sourceSlot.field14;
            if (!sourceSlot.triangleCount)
                continue;

            for (LVector<SCRTGeometryRangeElem>::Type::iterator rit = sourceSlot.ranges.begin();
                 rit != sourceSlot.ranges.end(); ++rit)
            {
                SCRTGeometryRangeElem& sourceRange = *rit;
                tempRange.baseVertex = sourceRange.baseVertex;
                tempRange.vertexCount = sourceRange.vertexCount;
                tempRange.sourceRange = &sourceRange;

                for (LVector<CPrimMesh*>::Type::iterator ppit = sourceRange.primitives.begin();
                     ppit != sourceRange.primitives.end(); ++ppit)
                {
                    CPrimMesh* primitive = *ppit;
                    // BUG: result dereferenced (+0x10) without a null check.
                    CRTMesh* mesh = FindMeshByPrimitive(primitive);

                    int nIndices;
                    if (primitive->HasClothData())
                        nIndices = 3 * static_cast<int>(primitive->m_vec6a.size());     // cloth: the 6-byte triangles
                    else
                        nIndices = static_cast<int>(primitive->m_wideVec[variant].size()); // the level's WORD indices

                    if (mesh->m_field10)          // enabled: extend the current run
                    {
                        tempRange.indexCount += nIndices;
                    }
                    else                          // disabled: flush any pending run and skip this span
                    {
                        if (tempRange.indexCount > 0)
                            outputSlot.ranges.push_back(tempRange);
                        tempRange.firstIndex = runningIndex + nIndices;
                        tempRange.indexCount = 0;
                    }
                    runningIndex += nIndices;
                }

                // Flush any run reaching the end of this source range; runs never merge across ranges.
                if (tempRange.indexCount > 0)
                {
                    outputSlot.ranges.push_back(tempRange);
                    tempRange.firstIndex = runningIndex;
                    tempRange.indexCount = 0;
                }
            }

            outputSlot.RecountTriangles();
        }
    }

    m_materialCoverageBuilt = 1;
}

// 0xBC7F60
IDirect3DTexture9* SCRTGeometryRangeElem::GetLightmapTexture() const
{
    if (!pLightmapTexture)
        return NULL;
    return pLightmapTexture->m_runtime.GetTexture();
}

// ==================================================================================================
// SCRTGeometryBatchElem: the CPU geometry data stream (objengine\RTGeomDS.cpp)
// ==================================================================================================

static const char s_szRTGeomDSFile[] =
    "D:\\Project\\SilkroadOnline\\TOOLS & PLUGINS\\SimpleViewer\\objengine\\RTGeomDS.cpp";

// 0xC3A5B0
SCRTGeometryBatchElem::~SCRTGeometryBatchElem()
{
    meshes.clear();
    ReleaseCpuBuffers();
    // meshes then frees its storage (member destructor).
}

// 0xC3E490
SCRTGeometryBatchElem::SCRTGeometryBatchElem()
    : vertexBlendParam(0xFFFFFFFF), field04(0), vertexCapacity(0), indexCapacity(0), vertexBuffer(NULL),
      indexBuffer(NULL), usedVertexCount(0), usedIndexCount(0), materialId(0xFFFFFFFF), power(10.0f),
      pTexture(NULL), dwMaterialFlags(0)
{
    for (int i = 0; i < 3; ++i)
    {
        diffuse[i]  = 0.6f;
        field44[i]  = 0.6f;
        specular[i] = 0.6f;
        field64[i]  = 0.0f;
    }
    diffuse[3]  = 1.0f;
    field44[3]  = 1.0f;
    specular[3] = 1.0f;
    field64[3]  = 1.0f;
}

// 0xC647B0
void SCRTGeometryBatchElem::ReleaseCpuBuffers()
{
    // The buffers come from operator new (malloc in this CRT); the original frees them with free.
    if (vertexBuffer)
    {
        free(vertexBuffer);
        vertexBuffer = NULL;
    }
    if (indexBuffer)
    {
        free(indexBuffer);
        indexBuffer = NULL;
    }
    usedIndexCount = 0;
    usedVertexCount = 0;
}

// 0xC64860
int SCRTGeometryBatchElem::AllocateCpuBuffers()
{
    if (vertexBuffer || indexBuffer)
        ReleaseCpuBuffers();

    int nVertexCount = 0;
    int nFaceCount = 0;
    for (LVector<CRTMesh*>::Type::const_iterator it = meshes.begin(); it != meshes.end(); ++it)
    {
        const MeshBlock& block = (*it)->m_primitive->m_meshBlock;
        nVertexCount += static_cast<int>(block.m_verts.size());
        nFaceCount   += static_cast<int>(block.m_indices.size() / 3);
    }
    field04 = 0;
    vertexBlendParam = 0;   // D3DVBF_DISABLE
    if ((nVertexCount <= 0 || nFaceCount <= 0)
        && !BSAssertDialog(400, s_szRTGeomDSFile, "(nVCount > 0) && (nFCount > 0)"))
        __debugbreak();

    indexCapacity  = 3 * nFaceCount;
    vertexCapacity = nVertexCount;
    vertexBuffer = static_cast<SCRTGeometryCpuVertexElem*>(::operator new(sizeof(SCRTGeometryCpuVertexElem) * nVertexCount));
    indexBuffer  = static_cast<WORD*>(::operator new(sizeof(WORD) * indexCapacity));
    return 1;
}

// 0xC649A0
void SCRTGeometryBatchElem::AppendMeshGeometry(CRTMesh* pMesh, DWORD* pVertexOffset, int* pIndexOffset)
{
    MeshBlock& block = pMesh->m_primitive->m_meshBlock;
    pMesh->m_field0C = *pVertexOffset;   // the mesh's first vertex in the stream
    block.m_field08 = *pVertexOffset;
    block.m_field0C = *pIndexOffset;

    if (vertexBlendParam && !BSAssertDialog(427, s_szRTGeomDSFile, "VBlendParam == D3DVBF_DISABLE"))
        __debugbreak();

    const DWORD nVertices = static_cast<DWORD>(block.m_verts.size());
    if (nVertices + *pVertexOffset > vertexCapacity
        && !BSAssertDialog(433, s_szRTGeomDSFile, "(nVOffset+Vs.size()) <= (DWORD)m_iCountVB"))
        __debugbreak();
    if (nVertices)
        memcpy(vertexBuffer + *pVertexOffset, &block.m_verts[0], sizeof(SCRTGeometryCpuVertexElem) * nVertices);

    const DWORD nIndices = static_cast<DWORD>(block.m_indices.size());
    if (nIndices + *pIndexOffset > indexCapacity
        && !BSAssertDialog(438, s_szRTGeomDSFile, "(nIOffset+Is.size()) <= (DWORD)m_iCountIB"))
        __debugbreak();
    WORD* pDst = indexBuffer + *pIndexOffset;
    if (*pVertexOffset)
    {
        // Rebase the mesh's indices onto its first vertex in the stream.
        for (LVector<unsigned short>::Type::const_iterator it = block.m_indices.begin(); it != block.m_indices.end(); ++it)
            *pDst++ = static_cast<WORD>(*pVertexOffset + *it);
    }
    else if (nIndices)
    {
        memcpy(pDst, &block.m_indices[0], sizeof(WORD) * nIndices);
    }

    *pVertexOffset += nVertices;
    *pIndexOffset  += 3 * (nIndices / 3);
    usedVertexCount = *pVertexOffset;
    usedIndexCount  = *pIndexOffset;
}
