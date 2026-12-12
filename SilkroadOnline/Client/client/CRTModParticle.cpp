#include "CRTModParticle.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CRTSkeleton.h"  // the context skeleton: FindBranch (0xBF0580)
#include "CRTBranch.h"    // FindSocket (0xC2C820): the attachment socket
#include "CRTSocket.h"    // the attachment socket's pose matrices
#include "ModDataParticle.h"          // ParticleKeyframe = the per-source descriptor records (m_keyframes)
#include "EngineCommon/MemPool.h"     // CMemPool: g_modParticlePool
#include "EngineCommon/AllocPool.h"   // CAllocPool: the real engine pool that backs the entry objects
#include <new>                         // placement new over the pool block (the mapped entry ctor)
#include <string.h>
#include <d3dx9math.h>                 // D3DXMatrixMultiply (the operator* COMDAT 0x55EBD0)
#include "CEffectParticle.h"            // CEffectParticle::ReleaseRuntime (0xC80EF0)
#include "CCompoundObj.h"               // CCompoundObj::AddAttachmentCallback (the detach sink)
#include "CRTDunBlock.h"                // BuildEulerRotationMatrix (0xC67500)

// ==================================================================================================
// Foreign subsystem views reached from here. The particle-effect runtime at entry+0x54, the particle
// context, the attachment set/collection/frame, and the shared render context at 0x1112FB0 belong to
// classes that are not yet ported, so each is modelled as the minimal typed view the recovered bodies
// touch and its virtuals/accessors are reached through named __thiscall thunks (VC2005 forbids a free
// __thiscall declaration, so the receiver is the first pointer parameter). They are unresolved externs
// in the FAST client_lib (a .lib with no exe link) and resolve when their owners land.
// ==================================================================================================

// (foreign-subsystem views live at file scope, as in CRTModDriver.cpp)

// --- the particle-effect runtime (entry+0x54). Only its vtable is used; byte offsets, not slot order. --
struct SParticleRuntime;
typedef int           (__thiscall* FnRtUpdate)   (SParticleRuntime*, DWORD updateArgument); // +0x00
typedef int           (__thiscall* FnRtRender)   (SParticleRuntime*);                        // +0x04
typedef int           (__thiscall* FnRtStop)     (SParticleRuntime*);                        // +0x08
typedef void          (__thiscall* FnRtNotify)   (SParticleRuntime*, int enabled);           // +0x10
typedef unsigned char (__thiscall* FnRtStatus)   (SParticleRuntime*);                        // +0x14
typedef int           (__thiscall* FnRtForward)  (SParticleRuntime*, DWORD argument);        // +0x18
typedef int           (__thiscall* FnRtTransform)(SParticleRuntime*, const float* world);    // +0x1C
typedef void          (__thiscall* FnRtScale)    (SParticleRuntime*, float scale);           // +0x28
typedef int           (__thiscall* FnRtSetValue) (SParticleRuntime*, DWORD value);           // +0x30
struct SParticleRuntimeVtbl
{
    FnRtUpdate    Update;     // +0x00
    FnRtRender    Render;     // +0x04
    FnRtStop      Stop;       // +0x08
    void*         _slot0C;    // +0x0C
    FnRtNotify    Notify;     // +0x10
    FnRtStatus    Status;     // +0x14
    FnRtForward   Forward;    // +0x18
    FnRtTransform Transform;  // +0x1C
    void*         _slot20;    // +0x20
    void*         _slot24;    // +0x24
    FnRtScale     Scale;      // +0x28
    void*         _slot2C;    // +0x2C
    FnRtSetValue  SetValue;   // +0x30
};
struct SParticleRuntime { SParticleRuntimeVtbl* vtbl; };
C_ASSERT(offsetof(SParticleRuntimeVtbl, Notify)   == 0x10);
C_ASSERT(offsetof(SParticleRuntimeVtbl, Scale)    == 0x28);
C_ASSERT(offsetof(SParticleRuntimeVtbl, SetValue) == 0x30);

// --- the particle context (desc.context and owner.m_context08). Vtable virtuals +0x18/+0x20/+0x60/
//     +0x120; data pointer to the attachment set at +0xF4. ------------------------------------------
struct SParticleContext;
typedef const float* (__thiscall* FnCtxGetMatrix) (SParticleContext*);                    // +0x18
typedef float        (__thiscall* FnCtxGetScale)  (SParticleContext*);                    // +0x20 (x87)
typedef int          (__thiscall* FnCtxNotifyName)(SParticleContext*, const LString*);    // +0x60
typedef int          (__thiscall* FnCtxQuery)     (SParticleContext*);                    // +0x120
struct SParticleContextVtbl
{
    void*          _pad00[6];     // +0x00..+0x17
    FnCtxGetMatrix GetMatrix;     // +0x18
    void*          _pad1C;        // +0x1C
    FnCtxGetScale  GetScale;      // +0x20
    void*          _pad24[15];    // +0x24..+0x5F
    FnCtxNotifyName NotifyName;   // +0x60
    void*          _pad64[47];    // +0x64..+0x11F
    FnCtxQuery     Query;         // +0x120
};
C_ASSERT(offsetof(SParticleContextVtbl, GetMatrix)  == 0x18);
C_ASSERT(offsetof(SParticleContextVtbl, GetScale)   == 0x20);
C_ASSERT(offsetof(SParticleContextVtbl, NotifyName) == 0x60);
C_ASSERT(offsetof(SParticleContextVtbl, Query)      == 0x120);
struct SParticleContext
{
    SParticleContextVtbl* vtbl;        // +0x00

    // +0xF4: the context's skeleton (0 when the context has none).
    CRTSkeleton* Skeleton() { return reinterpret_cast<CCompoundObj*>(this)->m_pSkeleton; }
};


// --- the particle factory (render-context +0x24). -------------------------------------------------
struct SParticleFactory;
typedef int (__thiscall* FnFactoryCreate)(SParticleFactory*, const LString* effect, SParticleRuntime** out); // +0x08
struct SParticleFactoryVtbl { void* _slot00; void* _slot04; FnFactoryCreate Create; };  // +0x08
struct SParticleFactory { SParticleFactoryVtbl* vtbl; };
C_ASSERT(offsetof(SParticleFactoryVtbl, Create) == 0x08);


// --- the pooled entry allocator (the CAllocPool global at 0x1114830). Only its address is taken; the
//     accessed layout is the real CAllocPool view. -------------------------------------------------
CMemPool<0x5330303035310000ui64, CEffectParticle, 1000, 1> g_particleEntryPool;   // 0x1114830 "S00051" (static initialiser 0xD7A920)

// --- the render switches the per-entry render gate reads are CGlobalObj fields: the particles are
//     drawn (+0x1B0, 0x1113160), the occlusion query exists (+0x1AC, 0x111315C) and the occlusion test
//     of the flare particles is on (+0x1A4, 0x1113154). --------------------------------------------



static void MakeIdentityMatrix(float m[16])
{
    memset(m, 0, 16 * sizeof(float));
    m[0] = 1.0f;
    m[5] = 1.0f;
    m[10] = 1.0f;
    m[15] = 1.0f;
}

// ==================================================================================================
// ParticleEntry: a readable field-named view of the 0xD0 entry object (the same storage the ported
// CEffectParticle occupies). CRTModParticle stores the entries as the real CEffectParticle* (so the
// pool runs the real mapped ctor/dtor); this view only renames the fields the per-entry operations
// touch so those operations read as real code instead of raw offsets. The effect descriptor it is
// built from is the nested ParticleDescriptor at +0x5C.
// ==================================================================================================



struct ParticleDescriptor
{
    SParticleContext* context;          // +0x00
    LString           effectName;       // +0x04
    float             offsetX;          // +0x20
    float             offsetY;          // +0x24
    float             offsetZ;          // +0x28
    DWORD             field2C;          // +0x2C
    DWORD             registryKey;      // +0x30
    BYTE              deferredRender;   // +0x34
    BYTE              requireRenderGate;// +0x35
    BYTE              _pad36[2];        // +0x36  (not copied by Assign)

    // 0xC81670: copy context, the effect name (real string assign), the five scalar words and the two
    // flag bytes; the two padding bytes are deliberately not copied.
    void Assign(const ParticleDescriptor* source);
};
C_ASSERT(offsetof(ParticleDescriptor, effectName)        == 0x04);
C_ASSERT(offsetof(ParticleDescriptor, offsetX)           == 0x20);
C_ASSERT(offsetof(ParticleDescriptor, registryKey)       == 0x30);
C_ASSERT(offsetof(ParticleDescriptor, requireRenderGate) == 0x35);
C_ASSERT(sizeof(ParticleDescriptor) == 0x38);

struct ParticleEntry
{
    void*              vftable;          // +0x00
    CRTModParticle*    owner;            // +0x04
    BYTE               hasRotation;      // +0x08
    BYTE               _pad09[3];        // +0x09
    float              rotation[16];     // +0x0C  pre-built euler rotation matrix
    BYTE               _field4C;         // +0x4C
    BYTE               _pad4D[3];        // +0x4D
    CRTSocket* attachment;               // +0x50  resolved attachment socket (null => free/direct entry)
    SParticleRuntime*    runtime;        // +0x54  the foreign particle-effect runtime
    const float*       contextMatrix;    // +0x58  cached context bind matrix
    ParticleDescriptor desc;             // +0x5C..+0x93
    float              localOffset[3];   // +0x94
    float              worldPosition[3]; // +0xA0
    DWORD              _fieldAC;         // +0xAC
    DWORD              active;           // +0xB0
    DWORD              enabled;          // +0xB4
    DWORD              startStamp;       // +0xB8
    DWORD              _fieldBC;         // +0xBC
    float              scale;            // +0xC0
    DWORD              delayRemaining;   // +0xC4
    DWORD              runtimeValue;     // +0xC8
    DWORD              registryKey;      // +0xCC

    // Per-entry operations (CEffectParticle methods the index files under the particle modifier), ported
    // here against the runtime/context/attachment views above (the runtime release 0xC80EF0 is
    // CEffectParticle::ReleaseRuntime).
    int  SetRuntimeValue(DWORD value);                        // 0xC80ED0
    void StopRuntime();                                       // 0xC80FA0
    void ReleaseIfDisabled();                                 // 0xC80FE0
    int  UpdateRuntime();                                     // 0xC80FF0
    int  RuntimeStatus();                                     // 0xC81040
    BOOL IsActive();                                          // 0xC81060
    void ForwardRuntime(DWORD argument);                     // 0xC81150
    void ReleaseOrDetach();                                   // 0xC80F60
    void TickDelay(UINT delta);                               // 0xC81410
    void Render();                                            // 0xC81450
    int  SetEnabled(int enable, int forceNotify);            // 0xC81510
    int  Notify(int create);                                  // 0xC81350
    void UpdateTransform();                                   // 0xC81190
    BOOL InitDirect(const ParticleDescriptor* source, DWORD delay);                               // 0xC81820
    BOOL InitAttached(int selector, const LString* attachment, const ParticleDescriptor* source, DWORD delay); // 0xC818C0
    BOOL InitRuntimeEffect(int selector, const LString* effect, const LString* attachment, const float* xyz,
                           int enabled, float scale, DWORD delay);                               // 0xC816C0
};
C_ASSERT(offsetof(ParticleEntry, owner)          == 0x04);
C_ASSERT(offsetof(ParticleEntry, rotation)       == 0x0C);
C_ASSERT(offsetof(ParticleEntry, attachment)     == 0x50);
C_ASSERT(offsetof(ParticleEntry, runtime)        == 0x54);
C_ASSERT(offsetof(ParticleEntry, contextMatrix)  == 0x58);
C_ASSERT(offsetof(ParticleEntry, desc)           == 0x5C);
C_ASSERT(offsetof(ParticleEntry, localOffset)    == 0x94);
C_ASSERT(offsetof(ParticleEntry, worldPosition)  == 0xA0);
C_ASSERT(offsetof(ParticleEntry, active)         == 0xB0);
C_ASSERT(offsetof(ParticleEntry, enabled)        == 0xB4);
C_ASSERT(offsetof(ParticleEntry, scale)          == 0xC0);
C_ASSERT(offsetof(ParticleEntry, delayRemaining) == 0xC4);
C_ASSERT(offsetof(ParticleEntry, runtimeValue)   == 0xC8);
C_ASSERT(offsetof(ParticleEntry, registryKey)    == 0xCC);
C_ASSERT(sizeof(ParticleEntry) == 0xD0);
BS_WIRE_ASSERT(sizeof(ParticleEntry) == sizeof(CEffectParticle));
BS_WIRE_ASSERT(offsetof(ParticleEntry, desc) + offsetof(ParticleDescriptor, effectName) == offsetof(CEffectParticle, m_name));
BS_WIRE_ASSERT(offsetof(ParticleEntry, worldPosition) == offsetof(CEffectParticle, m_worldPosition));

static ParticleEntry* AsEntry(CEffectParticle* raw) { return reinterpret_cast<ParticleEntry*>(raw); }

// 0xC764B0: take a raw block from the entry pool and run the mapped CEffectParticle constructor on it.
static CEffectParticle* CreateParticleEntry()
{
    CAllocPool* pool = &g_particleEntryPool;
    void* block = pool->Alloc();
    if (!block)
        return NULL;
    return new (block) CEffectParticle();
}

// 0xC76860: run the entry's non-deleting destructor, then return its block to the pool's FIFO free list
// (inlined tail of CAllocPool::PushFree), releasing the whole pool once the last live entry goes away.
static void DestroyParticleEntry(CEffectParticle* entry)
{
    CAllocPool* pool = &g_particleEntryPool;

    pool->CheckFree(entry);
    entry->~CEffectParticle();                     // vtable slot 0 with flags 0 = non-deleting destructor

    pool->PushFree(entry);
}

// ---------------------------------------------- ParticleDescriptor ----------------------------------

void ParticleDescriptor::Assign(const ParticleDescriptor* source)
{
    context           = source->context;
    effectName        = source->effectName;        // real string assign (StringAssignSubstring, full copy)
    offsetX           = source->offsetX;
    offsetY           = source->offsetY;
    offsetZ           = source->offsetZ;
    field2C           = source->field2C;
    registryKey       = source->registryKey;
    deferredRender    = source->deferredRender;
    requireRenderGate = source->requireRenderGate;
}

// ------------------------------------------------ ParticleEntry -------------------------------------

// 0xC80ED0
int ParticleEntry::SetRuntimeValue(DWORD value)
{
    runtimeValue = value;
    if (runtime)
        return runtime->vtbl->SetValue(runtime, value);
    return static_cast<int>(value);
}

// 0xC80FA0
void ParticleEntry::StopRuntime()
{
    if (runtime)
    {
        active = 0;
        runtime->vtbl->Stop(runtime);
        runtime = NULL;
    }
}

// 0xC80FE0
void ParticleEntry::ReleaseIfDisabled()
{
    if (!enabled)
        ReleaseOrDetach();
}

// 0xC80F60
void ParticleEntry::ReleaseOrDetach()
{
    if (runtime)
    {
        if (runtime->vtbl->Status(runtime) == 1)
            runtime->vtbl->Stop(runtime);
        else
            reinterpret_cast<CCompoundObj*>(owner->m_context08)->AddAttachmentCallback(reinterpret_cast<SCompoundCallbackView*>(runtime));
        runtime = NULL;
    }
}

// 0xC81040
int ParticleEntry::RuntimeStatus()
{
    if (runtime)
        return runtime->vtbl->Status(runtime);
    return 0;
}

// 0xC81060
BOOL ParticleEntry::IsActive()
{
    return active == 1 && runtime != NULL;
}

// 0xC81150
void ParticleEntry::ForwardRuntime(DWORD argument)
{
    if (runtime)
        runtime->vtbl->Forward(runtime, argument);
}

// 0xC80FF0: advance the runtime; a false result tears it down and, when the owner requests it, notifies
// the owner context (optionally with the owner's name). BUG: assumes runtime is non-null on entry.
int ParticleEntry::UpdateRuntime()
{
    DWORD updateArgument = g_GlobalObj.GetEffectTime();
    int result = runtime->vtbl->Update(runtime, updateArgument);
    if (!static_cast<BYTE>(result))
    {
        runtime = NULL;
        active = 0;
        if (owner)
        {
            if ((owner->m_field38 & 1) != 0)
            {
                SParticleContext* context = reinterpret_cast<SParticleContext*>(owner->m_context08);
                result = context->vtbl->Query(context);
                if (result)
                    return context->vtbl->NotifyName(context, &owner->m_name);
            }
        }
    }
    return result;
}

// 0xC81410: without a runtime, saturating delay countdown; firing Notify(1) when it reaches zero.
void ParticleEntry::TickDelay(UINT delta)
{
    if (!runtime)
    {
        UINT remaining = delayRemaining;
        if (remaining)
        {
            if (remaining > delta)
            {
                delayRemaining = remaining - delta;
            }
            else
            {
                delayRemaining = 0;
                Notify(1);
            }
        }
    }
}

// 0xC81510
int ParticleEntry::SetEnabled(int enable, int forceNotify)
{
    enabled = static_cast<DWORD>(enable);
    if (enable || forceNotify)
        return Notify(1);
    return enable;
}

// 0xC81350: create (create!=0) or release (create==0) the runtime effect through the factory, refresh
// the transform, and forward the cached runtime value.
int ParticleEntry::Notify(int create)
{
    SParticleFactory* factory = reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager());
    int result = reinterpret_cast<int>(factory);
    if (factory && !delayRemaining)
    {
        if (create)
        {
            ReleaseOrDetach();
            startStamp = g_GlobalObj.GetOption188();
            factory = reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager());
            result = factory->vtbl->Create(factory, &desc.effectName, &runtime);
            if (runtime)
            {
                if (enabled)
                    runtime->vtbl->Notify(runtime, 1);
                active = 1;
                UpdateTransform();   // original stored UpdateTransform's incidental result here
            }
        }
        else if (runtime)
        {
            result = runtime->vtbl->Stop(runtime);
            runtime = NULL;
        }
        if (runtime)
            return runtime->vtbl->SetValue(runtime, runtimeValue);
    }
    return result;
}

// 0xC81190: compose the entry's world matrix (attached frame bind matrix, or scaled local offset) by the
// context matrix, cache the world translation, optionally fold in the euler rotation, then push scale +
// transform to the runtime. BUG: the Y local offset is pre-scaled at init and scaled again here.
void ParticleEntry::UpdateTransform()
{
    float worldMatrix[16];
    float product[16];
    MakeIdentityMatrix(worldMatrix);

    if (attachment)
    {
        const float* contextMat = desc.context->vtbl->GetMatrix(desc.context);
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(product), &attachment->m_pPose[1],   // the socket's second pose matrix
                           reinterpret_cast<const D3DXMATRIX*>(contextMat));
    }
    else
    {
        float localMatrix[16];
        MakeIdentityMatrix(localMatrix);
        localMatrix[12] = scale * localOffset[0];
        localMatrix[13] = scale * localOffset[1];
        localMatrix[14] = scale * localOffset[2];
        const float* contextMat = desc.context->vtbl->GetMatrix(desc.context);
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(product), reinterpret_cast<const D3DXMATRIX*>(localMatrix),
                           reinterpret_cast<const D3DXMATRIX*>(contextMat));
    }
    memcpy(worldMatrix, product, sizeof(worldMatrix));

    worldPosition[0] = worldMatrix[12];
    worldPosition[1] = worldMatrix[13];
    worldPosition[2] = worldMatrix[14];

    if (hasRotation)
    {
        float savedX = worldMatrix[12];
        float savedY = worldMatrix[13];
        float savedZ = worldMatrix[14];
        worldMatrix[12] = 0.0f;
        worldMatrix[13] = 0.0f;
        worldMatrix[14] = 0.0f;
        D3DXMatrixMultiply(reinterpret_cast<D3DXMATRIX*>(product), reinterpret_cast<const D3DXMATRIX*>(rotation),
                           reinterpret_cast<const D3DXMATRIX*>(worldMatrix));
        memcpy(worldMatrix, product, sizeof(worldMatrix));
        worldMatrix[12] = savedX;
        worldMatrix[13] = savedY;
        worldMatrix[14] = savedZ;
    }

    if (runtime)
    {
        runtime->vtbl->Scale(runtime, scale);
        runtime->vtbl->Transform(runtime, worldMatrix);
    }
}

// 0xC81450: the per-entry render gate and dispatch (deferred renderer submission or direct runtime
// render). BUG: a deferred submission can still run after UpdateRuntime nulled the runtime.
void ParticleEntry::Render()
{
    SParticleFactory* factory = reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager());
    if (!factory
        || !g_GlobalObj.IsParticleRenderEnabled()
        || !(active || enabled)
        || !runtime
        || delayRemaining)
        return;

    if ((desc.requireRenderGate & 1) != 0)
    {
        if (!g_GlobalObj.GetOption1A8())
            return;
        if (!runtime)
        {
            Notify(1);
            if (!runtime)
                return;
        }
    }
    if (!runtime)
        return;

    UpdateTransform();
    UpdateRuntime();

    if (desc.deferredRender && g_GlobalObj.IsOcclusionQueryAvailable() && g_GlobalObj.IsParticleOcclusionTestEnabled())
    {
        // The renderer occlusion-tests the flare before it is drawn (IObjRenderer slot 13).
        g_GlobalObj.GetRenderer()->QueueVisibilityCheck(reinterpret_cast<CEffectParticle*>(this));
    }
    else if (runtime)
    {
        runtime->vtbl->Render(runtime);
    }
}

// 0xC81820: build a free (unattached) effect directly from a descriptor.
BOOL ParticleEntry::InitDirect(const ParticleDescriptor* source, DWORD delay)
{
    if (!reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager()))
        return FALSE;

    desc.Assign(source);
    localOffset[0] = source->offsetX;
    localOffset[1] = source->offsetY;
    localOffset[2] = source->offsetZ;

    // UpdateTransform scales the offset (the original also pre-scales Y here, so Y is scaled twice).
    scale = desc.context->vtbl->GetScale(desc.context);
    contextMatrix = source->context->vtbl->GetMatrix(source->context);
    registryKey = source->registryKey;
    startStamp = g_GlobalObj.GetOption188();
    delayRemaining = delay;
    return TRUE;
}

// 0xC818C0: build an attached effect by resolving the context's attachment set by selector + name.
BOOL ParticleEntry::InitAttached(int selector, const LString* attachmentName,
                                 const ParticleDescriptor* source, DWORD delay)
{
    if (!reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager()))
        return FALSE;

    desc.Assign(source);
    if (!source->context->Skeleton())
        return FALSE;

    // An unknown branch has no socket (the original calls FindSocket on its NULL).
    CRTBranch* pBranch = source->context->Skeleton()->FindBranch(static_cast<char>(selector));
    attachment = pBranch ? pBranch->FindSocket(*attachmentName) : NULL;
    if (!attachment)
    {
        reinterpret_cast<CEffectParticle*>(this)->ReleaseRuntime();
        return FALSE;
    }

    scale = desc.context->vtbl->GetScale(desc.context);
    contextMatrix = source->context->vtbl->GetMatrix(source->context);
    registryKey = source->registryKey;
    startStamp = g_GlobalObj.GetOption188();
    delayRemaining = delay;
    return TRUE;
}

// 0xC816C0: build an effect from explicit values (CRTModParticle::CreateParticleRuntimeEffect): no
// attachment name (or "none") places it at the scaled local offset, else it follows the named attachment
// of the context's attachment set.
BOOL ParticleEntry::InitRuntimeEffect(int selector, const LString* effectName, const LString* attachmentName,
                                      const float* xyz, int enabledFlag, float scaleValue, DWORD delay)
{
    if (!g_GlobalObj.GetEffectManager())
        return FALSE;

    desc.context = reinterpret_cast<SParticleContext*>(owner->m_context08);
    desc.effectName.assign(*effectName, 0, LString::npos);
    desc.field2C = enabledFlag;
    desc.registryKey = 0;
    desc.deferredRender = 0;
    desc.offsetX = xyz[0];
    desc.offsetY = xyz[1];
    desc.offsetZ = xyz[2];
    scale = scaleValue;
    desc.requireRenderGate = 0;
    enabled = enabledFlag;

    // CompareStringA flags 0x10001: NORM_IGNORECASE | NORM_IGNOREKANATYPE, the user locale.
    static const char s_szNone[] = "none";
    if (attachmentName->empty()
        || CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE, attachmentName->c_str(),
                          lstrlenA(attachmentName->c_str()), s_szNone, lstrlenA(s_szNone)) == CSTR_EQUAL)
    {
        localOffset[0] = xyz[0];
        localOffset[1] = xyz[1];
        localOffset[2] = xyz[2];
        // UpdateTransform scales the offset (the original also scales Y alone by the context scale).
    }
    else
    {
        if (!desc.context->Skeleton())
            return FALSE;
        // An unknown branch has no socket (as in InitAttached).
        CRTBranch* pBranch = desc.context->Skeleton()->FindBranch(static_cast<char>(selector));
        attachment = pBranch ? pBranch->FindSocket(*attachmentName) : NULL;
        if (!attachment)
            return FALSE;
    }
    contextMatrix = desc.context->vtbl->GetMatrix(desc.context);
    startStamp = g_GlobalObj.GetOption188();
    delayRemaining = delay;
    return TRUE;
}

// ==================================================================================================
// CRTModParticle
// ==================================================================================================

// 0x11149E8 ("S00013", static ctor 0xD7AA90): the pool of the compound objects' particle modifiers
// (CCompoundObj::m_paletteModifiers; New 0xC28360).
CMemPool<0x5330303031330000ui64, CRTModParticle, 1000, 1> g_modParticlePool;

// 0xC779C0
CRTModParticle::CRTModParticle()
{
    // CRTMod() runs first; the compiler installs this class's vptr and default-constructs m_entries
    // empty. Only the two derived scalars remain.
    m_threshold = 0.89999998f;
    m_field18 = 5;
}

// 0xC77140: destroy the live entries, then m_entries releases its storage (member destructor) and the
// base CRTMod destructor runs - both compiler-emitted.
CRTModParticle::~CRTModParticle()
{
    DestroyEntries();
}

// 0xC76F40: pool-destroy every live entry, then clear the pointer vector (retaining its capacity).
void CRTModParticle::DestroyEntries()
{
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
    {
        CEffectParticle* entry = *it;
        if (entry)
            DestroyParticleEntry(entry);
    }
    m_entries.clear();
}

// slot 1 (0xC77A20): base-init, then one entry per source keyframe. BUG: resize precedes creation, so a
// mid-way failure leaves earlier entries and trailing null slots; the forwarding loops do not null-check.
int CRTModParticle::Initialize(int param0C, int context08, int param10, int param04, int param14)
{
    if (!CRTMod::Initialize(param0C, context08, param10, param04, param14))
        return 0;
    if (!reinterpret_cast<SParticleFactory*>(g_GlobalObj.GetEffectManager()))
        return 0;

    ModDataParticle* data = reinterpret_cast<ModDataParticle*>(param04);
    if (!data)
        return 0;

    m_entries.resize(data->m_keyframes.size(), static_cast<CEffectParticle*>(NULL));

    LVector<CEffectParticle*>::Type::iterator slot = m_entries.begin();
    for (LVector<ParticleKeyframe>::Type::iterator src = data->m_keyframes.begin();
         src != data->m_keyframes.end(); ++src, ++slot)
    {
        const ParticleKeyframe& source = *src;

        ParticleDescriptor desc;
        desc.context           = reinterpret_cast<SParticleContext*>(m_context08);
        desc.effectName        = source.m_nameA;
        desc.offsetX           = source.m_f3C;
        desc.offsetY           = source.m_f40;
        desc.offsetZ           = source.m_f44;
        desc.field2C           = source.m_scratch48;
        desc.registryKey       = source.m_dw4C;
        desc.deferredRender    = source.m_b50;
        desc.requireRenderGate = source.m_b51;

        CEffectParticle* raw = CreateParticleEntry();
        ParticleEntry* entry = AsEntry(raw);
        entry->owner = this;

        BOOL ok;
        if (source.m_id != 0)                                  // directMode
            ok = entry->InitDirect(&desc, 0);
        else
            ok = entry->InitAttached(m_field10, &source.m_nameB, &desc, 0);

        if (!ok)
        {
            DestroyParticleEntry(raw);
            return 0;
        }

        if (source.m_hasExtra)                                 // hasRotation
        {
            entry->hasRotation = 1;
            BuildEulerRotationMatrix(reinterpret_cast<D3DXMATRIX*>(entry->rotation), reinterpret_cast<const D3DXVECTOR3*>(&source.m_dw54));
        }

        *slot = raw;
        if (param14)                                           // enabled
            entry->SetEnabled(param14, 0);
    }
    return 1;
}

// 0xC77CA0 (non-virtual): build one runtime effect directly, notify it on success, and append it.
int CRTModParticle::CreateParticleRuntimeEffect(int selector, const LString* effect, const LString* attachment,
                                                const float* xyz, int enabled, float scale, unsigned int delay)
{
    CEffectParticle* raw = CreateParticleEntry();
    AsEntry(raw)->owner = this;

    if (AsEntry(raw)->InitRuntimeEffect(selector, effect, attachment, xyz, enabled, scale, delay))
    {
        AsEntry(raw)->Notify(1);
        m_entries.push_back(raw);
        return 1;
    }

    DestroyParticleEntry(raw);
    return 0;
}

// slot 2 (0xC76B70): threshold-gated per-entry delay tick.
int CRTModParticle::Reserved02(int delta)
{
    if (MeetsContextThreshold())
    {
        for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
            AsEntry(*it)->TickDelay(static_cast<UINT>(delta));
    }
    return 0;
}

// slot 3 (0xC76BE0): threshold-gated per-entry render.
int CRTModParticle::Reserved03()
{
    if (MeetsContextThreshold())
    {
        for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
            AsEntry(*it)->Render();
    }
    return 0;
}

// slot 6 (0xC76C40): push the owner enable/disable state onto every entry (no threshold gate).
int CRTModParticle::Reserved06(int)
{
    int enable = (m_field38 & 1) == 0;
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
        AsEntry(*it)->SetEnabled(enable, 1);
    return 0;
}

// slot 7 (0xC76A90): release every entry that has become disabled.
int CRTModParticle::Reserved07()
{
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
        AsEntry(*it)->ReleaseIfDisabled();
    return 0;
}

// slot 8 (0xC76470): threshold-gated, bounds-checked per-index notify.
int CRTModParticle::Reserved08(int index)
{
    if (!MeetsContextThreshold())
        return 0;
    CEffectParticle* raw = m_entries[index];    // _SECURE_SCL checked access, matching the original trap
    return AsEntry(raw)->Notify(1);
}

// slot 9 (0xC778A0): register {entry.registryKey, this, index} for every entry into the external tree.
int CRTModParticle::Reserved09(CRTModRegistry* pRegistry)
{
    DWORD index = 0;
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it, ++index)
    {
        SRTModRegistryEntry entry;
        entry.modifier = this;
        entry.index = index;
        pRegistry->insert(CRTModRegistry::value_type(AsEntry(*it)->registryKey, entry));   // 0xC77470
    }
    return 0;
}

// slot 10 (0xC76AF0): threshold-gated; release/detach every active, unattached entry.
int CRTModParticle::Reserved10()
{
    if (MeetsContextThreshold())
    {
        for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
        {
            ParticleEntry* entry = AsEntry(*it);
            if (entry->IsActive() && entry->attachment == NULL)
                entry->ReleaseOrDetach();
        }
    }
    return 0;
}

// slot 12 (0xC76CB0): stop every entry whose runtime is not already finished.
int CRTModParticle::Reserved12()
{
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
    {
        ParticleEntry* entry = AsEntry(*it);
        if (!entry->RuntimeStatus())
            entry->StopRuntime();
    }
    return 0;
}

// slot 13 (0xC76D80): forward an argument to every entry's runtime.
int CRTModParticle::Reserved13(int argument)
{
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
        AsEntry(*it)->ForwardRuntime(static_cast<DWORD>(argument));
    return 0;
}

// slot 14 (0xC76D20): push a runtime value onto every entry.
int CRTModParticle::Reserved14(int value)
{
    for (LVector<CEffectParticle*>::Type::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
        AsEntry(*it)->SetRuntimeValue(static_cast<DWORD>(value));
    return 0;
}
