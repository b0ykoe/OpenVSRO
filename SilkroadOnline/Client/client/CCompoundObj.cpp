#include "CCompoundObj.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the texture-stage cache of the render passes
#include "BSLib/BSDebug.h"   // BSAssertDialog (0x49E490)
#include "EngineCommon/AllocPool.h"   // CAllocPool: the transform-matrix pool (0x1112F10)
#include "CRTModParticle.h"                    // the m_paletteModifiers values (pooled particle modifiers)
#include "CFrustum.h"                          // g_matrixPool64_1112F10 (the 64-byte matrix pool)
#include "EngineCommon/MemPool.h"     // CMemPool<tag,T,count,flag>: geometry/skeleton/driver/palette pools
#include "GFXFileManager/FileManager.h" // IFileManager (archive seek slot 38) for Load/SaveCompoundArchive
#include "GFXFileManager/JArchiveFm.h"  // CJArchiveFm: the ported buffered file reader/writer
#include "ResourceMgr.h"                // CResourceMgr: the resource-object cache
#include "CResObject.h"                 // the resource objects (cache reference count)
#include "CPrimMtrl.h"                  // a resource material's texture readiness
#include "FogParameter.h"               // the fog of a fog-override model (ApplyFogState)
#include "IObjRenderer.h"               // the renderer's fog (ApplyFogState)
#include "IResObject.h"
#include "SAttachmentInfo.h"              // GetAttachmentInfo (the attachment kind)
#include "CPrimAnimation.h"               // a resource's animations (m_loaded)
#include "CAniMixer.h"                   // m_pMixer (g_poolAniMixer)
#include "CRTAniCyclic.h"
#include "CRTAniOneShot.h"
#include "CPrimNode.h"
#include "CRTBone.h"
#include "SCompoundFileHeader.h"        // the .cpd header; ReadAndValidateCompoundHeader (0xC27FD0)
#include "JmxvFileHeader.h"             // ReadJmxvFileHeader: the shared header check
#include "ClothSimulation.h"            // UpdateAllClothInObject (0xC0D720): the cloth step
#include "EngineCommon/EngineMath.h"    // NavTriangle: the face triangles of IntersectsSegment
#include <new>                        // placement new over a pooled block (inlined by CMemPool::New)
#include <string.h>                   // memset / memcpy / _stricmp (CRT, re-inlined)
#include <stdlib.h>                   // free (CRT) for the raw-allocated trail blocks
#include <math.h>                     // cos / sin for SetYaw
#include <mbstring.h>                 // _mbstrlen: the archive writers' character count

// ==================================================================================================
// CCompoundObj: the base compound-object. Ported from the G920 seed bodies. The owned STL containers
// are the real pooled types, so their inlined construct/insert/find/erase/destroy machinery is
// re-inlined by the compiler. Pooled game objects go through the typed pools / wrappers below.
//
// WAVE SCOPE: this file ports the whole base compound object. The earlier base-port wave left the
// 17 heavy methods below declared-only; they are now written (afterimage spline subsystem, archive
// readers/writers, resource-rebuild/animation-create helpers):
//   RefreshGeometryAndAnimation 0xC306C0, RemoveResource 0xC307F0, RebuildResourceBuffers 0xC2B0C0,
//   CreateResourceBuffer 0xC2B050, ApplyGeneralInfo 0xC2F460, FindOrCreateAnimation 0xC2BBB0,
//   SetGeometryAnimation 0xC2BC30, ConfigurePaletteModifier 0xC30C20, UpdateNodeRotations 0xC2F850,
//   BindAfterimageEndpoints 0xC2F4C0, StartAfterimage 0xC2FCF0, StartFirstAfterimage 0xC30CF0,
//   StartSecondAfterimage 0xC30D20, UpdateAfterimageChannel 0xC328A0, UpdateAfterimages 0xC331F0,
//   LoadCompoundArchive 0xC2FA70, SaveCompoundArchive 0xC2CBB0.
// Their foreign callees (resource-manager cache loader, animation mixer, spline helpers, general-info
// writer) stay typed __thiscall externs, unresolved in the FAST client_lib until their owners land.
// ==================================================================================================

// --------------------------------------------------------------------------------------------------
// Foreign subobject views (only the accessed offsets are modelled; these are view sizes, not claims
// about the full foreign allocation).
// --------------------------------------------------------------------------------------------------

// The bounds of a resource as the compound's box type (CResObject +0x284 min / +0x290 max).
static SCompoundBounds ResourceBounds(const CResObject* pResource)
{
    SCompoundBounds bounds;
    bounds.min.x = pResource->m_vBoundMin.x; bounds.min.y = pResource->m_vBoundMin.y; bounds.min.z = pResource->m_vBoundMin.z;
    bounds.max.x = pResource->m_vBoundMax.x; bounds.max.y = pResource->m_vBoundMax.y; bounds.max.z = pResource->m_vBoundMax.z;
    return bounds;
}

// The byte CCompoundObj filters the geometries by: +0x84 of the geometry, the low byte of the end
// pointer of its fourth material slot list.
static BYTE FilterClass(const CRTGeometry* pGeometry)
{
    return reinterpret_cast<const BYTE*>(&pGeometry->m_materialSlots[3])[3 * sizeof(void*)];
}

// --------------------------------------------------------------------------------------------------
// Foreign virtual-call interfaces (reinterpret_cast the borrowed pointer to call through its vtable;
// never instantiated, so no vtable is emitted for these).
// --------------------------------------------------------------------------------------------------

struct IAttachmentCallback
{
    virtual char Poll(DWORD tick) = 0;                // +0x00
    virtual void OnReady() = 0;                       // +0x04
    virtual void Cancel() = 0;                        // +0x08
    virtual void Vf0C() = 0;
    virtual void Vf10() = 0;
    virtual void Vf14() = 0;
    virtual void OnRegionShift(const D3DXVECTOR3* pOffset) = 0;  // +0x18
};

struct IMixerCallback
{
    virtual int Invoke(int event, int reserved1, int reserved2) = 0; // +0x00
};

// --------------------------------------------------------------------------------------------------
// Pools. Geometry / skeleton / mod-driver / mod-palette element types are complete, so the real
// CMemPool globals re-inline New()/Delete(); the animation mixer is still opaque, so it goes through
// typed __thiscall wrappers on its raw pool block.
// --------------------------------------------------------------------------------------------------
// The runtime-object pools (static initialisers 0xD79CF0 / 0xD79D40 / 0xD79DC0).
CMemPool<0x5330303030320000ui64, CRTGeometry,   1000, 1> g_geometryPool;   // 0x11140F8 "S00002"
CMemPool<0x5330303030330000ui64, CRTSkeleton,   1000, 1> g_skeletonPool;   // 0x1114158 "S00003"
CMemPool<0x5330303030350000ui64, CRTModDriver,  1000, 1> g_modDriverPool;  // 0x1114208 "S00005"
// The particle modifiers of m_paletteModifiers: g_modParticlePool (CRTModParticle.h; Delete inlined in
// 0xC2BD20 / 0xC29050).


// --------------------------------------------------------------------------------------------------
// Other foreign bindings (typed __thiscall function pointers; the raw pool-return/manager helpers are
// reached by their address). The FAST client_lib leaves them unresolved; they resolve when the owners
// land. Exact calling conventions are a runtime concern, not a build one.
// --------------------------------------------------------------------------------------------------







// Queued-command dispatch helpers (transitive through ProcessQueuedCommands). Types 0/1/6/7 take the
// compound object as receiver; types 2/3/5 take the animation mixer.

// --------------------------------------------------------------------------------------------------
// Additional foreign bindings used by the 17 heavy methods below.
// --------------------------------------------------------------------------------------------------

// Animation mixer creation / binding (receiver m_pMixer).


// Afterimage trail construction + spline helpers (receiver the raw trail block / the spline sub-object).



// The global registry of live compound objects (20-byte set nodes @0x111414C; the constructor inserts,
// the destructor erases; CResourceMgr::NotifyAllRegisteredObjects walks it).
LSet<CCompoundObj*>::Type g_liveCompounds;   // 0x111414C

// Node name tables / math used by the (deferred) rotation integrator live with those bodies.

// The default animation name the constructor/Clear assign to each of the four slots.
// 0xC25510 (a free function of CompoundObj.cpp): move *pValue toward fTarget by at most fStep; 1 once it
// is there (it is then set exactly), else 0.
static int AdvanceFloatTowardTarget(float* pValue, float fTarget, float fStep)
{
    if (fTarget == *pValue)
        return 1;
    const float fDelta = fTarget - *pValue;
    const float fDistance = fDelta < 0.0f ? -fDelta : fDelta;
    if (fStep < fDistance)
    {
        *pValue = fDelta >= 0.0f ? *pValue + fStep : *pValue - fStep;
        return 0;
    }
    *pValue = fTarget;
    return 1;
}

static const char DEFAULT_ANIM_NAME[] = "default";

// Source file name for the original's assert path.
static const char s_szCompoundFile[] =
    "d:\\project\\silkroadonline\\tools & plugins\\simpleviewer\\objengine\\CompoundObj.cpp";

// ==================================================================================================
// Lifecycle
// ==================================================================================================

// 0xC32E50. The STL members, the four animation-name strings and the FX manager construct themselves
// (the original's inlined sentinel/head allocations). This body sets the explicit defaults, installs
// the general-info vptr, allocates the transform matrix, registers this object globally and calls
// Clear(). The sizeof is 0x270.
CCompoundObj::CCompoundObj()
{
    // Empty bounds (min +1e38, max -1e38).
    m_bounds.min.x = m_bounds.min.y = m_bounds.min.z = 9.9999997e37f;
    m_bounds.max.x = m_bounds.max.y = m_bounds.max.z = -9.9999997e37f;

    // General info: the compound kind (the member's constructor set the rest).
    m_generalInfo.packedType = 0x3FFFF;

    // Register this object in the global live-compound set.
    g_liveCompounds.insert(this);

    m_emptyType = 0;
    m_forward.x = 0.0f;
    m_forward.y = 0.0f;
    m_forward.z = -1.0f;
    m_pEmptyTypeSource = NULL;
    m_pSkeleton = NULL;
    m_pMixer = NULL;
    m_pModDriver = NULL;
    m_byte114 = 0;
    m_packedColor = 0xFF000000;

    // Transform matrix from the pool (identity written here and again in Clear()).
    m_pTransform = static_cast<SCompoundMatrix*>(g_matrixPool64_1112F10.Alloc());
    memset(m_pTransform, 0, sizeof(SCompoundMatrix));

    // Material: diffuse 0.6/0.6/0.6, alpha 1; the other material groups start at zero.
    m_material.rgba[1].x = 0.6f;   // +0x14  red
    m_material.rgba[1].y = 0.6f;   // +0x18  green
    m_material.rgba[1].z = 0.6f;   // +0x1C  blue
    m_material.rgba[1].w = 1.0f;   // +0x20  alpha
    m_material.rgba[2].x = 0.0f;   // +0x34
    m_material.rgba[2].y = 0.0f;   // +0x38
    m_material.rgba[2].z = 0.0f;   // +0x3C
    m_material.rgba[2].w = 0.0f;   // +0x40

    m_pEmissionDirection = NULL;
    m_emissionRemainder = 0;
    m_behaviorByte = 1;

    m_trailEnabled[0] = m_trailEnabled[1] = 0;
    m_trailPositionActive[0] = m_trailPositionActive[1] = 0;
    m_pTrails[0] = NULL;
    m_pTrails[1] = NULL;

    m_moveCurrent.w = 1.0f;
    m_auxScalar = 1.0f;
    m_savedLod = 1.0f;
    m_animationSpeed = 1.0f;

    m_yaw = 0.0f;
    m_auxiliaryValue = 0;
    m_flags = 0;
    m_dwLightmapColorOp = 5;
    m_emptyParameter = 0;

    Clear();
}

// 0xC323E0. Reinstall own vptr (compiler-emitted), unregister from the global set, cancel/drain the
// attachment callbacks, Clear(), release the transform block. Member destruction (containers, strings,
// FX manager) and the base-vptr restore are compiler-emitted in reverse order.
CCompoundObj::~CCompoundObj()
{
    g_liveCompounds.erase(this);
    DrainAttachedCallbacks();
    Clear();
    if (m_pTransform)
    {
        g_matrixPool64_1112F10.Free(m_pTransform);   // 0xBC0970
        m_pTransform = NULL;
    }
}

// 0xC2EDC0. Release the resources through the manager, pool-destroy the geometries, reset bounds, clear
// palettes (virtual slot 52), reset LOD/key, set the transform to identity, assign the four default
// animation names, zero the flag aggregates, clear the command list, release the controllers, free the
// trails, stop movement and clear the rotations. Member sentinels, the transform and the callbacks are
// retained.
void CCompoundObj::Clear()
{
    m_resourceState = 0;

    // Release each resource reference through the resource manager, then empty the map.
    {
        CResourceMgr* pResourceMgr = g_GlobalObj.GetResourceManager();
        for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
            pResourceMgr->ReleaseResObjectRef(it->second);
        m_resources.clear();
    }

    // Pool-destroy each runtime geometry, then empty the map.
    {
        for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
            g_geometryPool.Delete(it->second);
        m_geometry.clear();
    }

    // Empty bounds.
    m_bounds.min.x = m_bounds.min.y = m_bounds.min.z = 9.9999997e37f;
    m_bounds.max.x = m_bounds.max.y = m_bounds.max.z = -9.9999997e37f;

    // Destroy and pool-release the palette modifiers (own virtual slot 52).
    ClearPaletteModifiers();

    // Identity transform, LOD/key reset.
    m_lodNormalized = 0.0f;
    m_lodIndex = 0;
    m_nextResourceKey = 0;
    memset(m_pTransform, 0, sizeof(SCompoundMatrix));
    m_pTransform->m[0]  = 1.0f;
    m_pTransform->m[5]  = 1.0f;
    m_pTransform->m[10] = 1.0f;
    m_pTransform->m[15] = 1.0f;

    // Four default animation names.
    for (int i = 0; i < 4; ++i)
        m_animationNames[i].assign(DEFAULT_ANIM_NAME, 7);

    m_resourceFlags0 = 0;
    m_resourceFlags1 = 0;

    // Clear the queued commands.
    m_commands.clear();

    // Release the animation controllers.
    if (m_pSkeleton)
    {
        g_skeletonPool.Delete(m_pSkeleton);
        m_pSkeleton = NULL;
    }
    if (m_pMixer)
    {
        g_poolAniMixer.Delete(m_pMixer);
        m_pMixer = NULL;
    }
    if (m_pModDriver)
    {
        g_modDriverPool.Delete(m_pModDriver);
        m_pModDriver = NULL;
    }

    // Free both afterimage trails (vertex array, both spline point lists incl. their sentinels, trail).
    for (int t = 0; t < 2; ++t)
    {
        SCCompoundObjAfterimageElem* trail = m_pTrails[t];
        if (!trail)
            continue;
        if (trail->vertices)
        {
            free(trail->vertices);
            trail->vertices = NULL;
        }
        trail->~SCCompoundObjAfterimageElem();
        free(trail);   // operator new maps to malloc in this CRT
        m_pTrails[t] = NULL;
    }

    // Stop movement, clear the rotation map.
    m_movementEnabled = 0;
    m_dwSavedStage1ColorOp = 0;
    m_rotations.clear();
}

// ==================================================================================================
// Leaf accessors / setters
// ==================================================================================================

// slot 4 (0xC1F0A0)
void* CCompoundObj::GetBounds() { return &m_bounds; }
// slot 6 (0xC1F0B0)
void* CCompoundObj::GetTransform() { return m_pTransform; }
// slot 8 (0xC1F0C0)
float CCompoundObj::GetAnimationSpeed() { return m_animationSpeed; }
// slot 53 (0xC1F130)
float CCompoundObj::GetYaw() { return m_yaw; }
// slot 57 (0xC1F150)
char CCompoundObj::GetBehaviorByte() { return (char)m_behaviorByte; }
// slot 58 (0xC1F160)
char CCompoundObj::SetBehaviorByte(char value) { m_behaviorByte = (BYTE)value; return value; }
// slot 25 (0xC1F120)
int CCompoundObj::SetAuxiliaryValue(int value) { m_auxiliaryValue = (DWORD)value; return value; }
// slot 75 (0xC1F140)
int CCompoundObj::ReturnNoSpecialObject() { return 0; }
// slot 68 (0xC1F0F0)
void* CCompoundObj::GetGeometryStorage() { return &m_geometry; }
// slot 69 (0xC1F100)
LMap<DWORD, CResObject*>::Type* CCompoundObj::GetResourceStorage() { return &m_resources; }
// slot 72 (0xC1F110)
CRTModDriver* CCompoundObj::GetModDriver() { return m_pModDriver; }
// slot 66 (0xC25930) - returns the raw mask, not a normalized bool.
int CCompoundObj::GetAfterimageFlag() { return m_flags & 0x10; }

// slot 5 (0xC25590). BUG(CL-pack-opacity): discards the lower RGB bits, storing opacity<<24 only.
int CCompoundObj::SetPackedOpacity(unsigned char opacity)
{
    int packed = opacity << 24;
    m_packedColor = (DWORD)packed;
    return packed;
}

// slot 16 (0xC253F0)
void CCompoundObj::SetPrimaryFlag(int enable)
{
    if (enable) m_flags |= 0x1u; else m_flags &= ~0x1u;
}

// 0xC25410 (nonvirtual). Bit 3 = alternate.
void CCompoundObj::SetAlternateFlag(int on)
{
    if (on) m_flags |= 0x8u; else m_flags &= ~0x8u;
}

// slot 20 (0xC1F2C0). Transform translation = m[12..14].
float* CCompoundObj::GetPosition(float* out)
{
    out[0] = m_pTransform->m[12];
    out[1] = m_pTransform->m[13];
    out[2] = m_pTransform->m[14];
    return out;
}

// slot 21 (0xC255E0). Material diffuse RGB.
void CCompoundObj::SetColorComponents(float red, float green, float blue)
{
    m_material.rgba[1].x = red;
    m_material.rgba[1].y = green;
    m_material.rgba[1].z = blue;
}

// slot 10 (0xC26E50). Copy xyz into the transform translation; return the translation address.
void* CCompoundObj::SetPosition(const void* position)
{
    const SCompoundVec3* src = reinterpret_cast<const SCompoundVec3*>(position);
    m_pTransform->m[12] = src->x;
    m_pTransform->m[13] = src->y;
    m_pTransform->m[14] = src->z;
    return &m_pTransform->m[12];
}

// slot 3 (0xC26F50). Copy the 0x40 matrix in, recompute the negative third-row forward (stored yaw is
// left unchanged - BUG(CL-settransform-yaw)).
void CCompoundObj::SetTransform(const void* matrix)
{
    const SCompoundMatrix* src = reinterpret_cast<const SCompoundMatrix*>(matrix);
    memcpy(m_pTransform, src, sizeof(SCompoundMatrix));
    m_forward.x = -m_pTransform->m[8];
    m_forward.y = -m_pTransform->m[9];
    m_forward.z = -m_pTransform->m[10];
}

// slot 12 (0xC26E70). Write the Y-yaw rotation entries, recompute the forward vector, store the yaw.
void CCompoundObj::SetYaw(float yaw)
{
    float c = (float)cos((double)yaw);
    float s = (float)sin((double)yaw);
    m_pTransform->m[0]  = c;
    m_pTransform->m[2]  = s;    // 0xC26EB6: _13 = sin
    m_pTransform->m[8]  = -s;   // 0xC26EC1: _31 = -sin (the Matrix44_RotationY layout)
    m_pTransform->m[10] = c;
    m_forward.x = -m_pTransform->m[8];
    m_forward.y = -m_pTransform->m[9];
    m_forward.z = -m_pTransform->m[10];
    m_yaw = yaw;
}

// slot 2 (0xC25620). Clamp LOD to [0,1]; store the float and trunc(x*4) when forced or changed; notify
// the mixer's lookup state.
void CCompoundObj::SetNormalizedLod(float normalized, int forced)
{
    float clamped = normalized;
    if (clamped < 0.0f) clamped = 0.0f;
    if (clamped > 1.0f) clamped = 1.0f;
    if (forced || clamped != m_lodNormalized)
    {
        m_lodNormalized = clamped;
        m_lodIndex = (int)(clamped * 4.0f);
        if (m_pMixer)
            m_pMixer->SetFrameSkipLevel(m_lodIndex);   // 0xC52A70
    }
}

// 0xC256A0
void CCompoundObj::SetAnimationRate(CRTAnimation* pAnimation, float fRate)
{
    if (m_pMixer && pAnimation)
        pAnimation->SetPlaybackRate(fRate);   // 0xC72FD0
}

// 0xC256D0
BOOL CCompoundObj::PlayCyclicAnimationInState(int nState, CRTAniCyclic* pAnimation, float fWeight,
                                              DWORD dwBlendTime, float fRate, DWORD bMovement)
{
    if (!m_pMixer)
        return FALSE;
    CRTAnimation* pPlaying = m_pMixer->PlayCyclic(pAnimation, fWeight, dwBlendTime, fRate);   // 0xC55360
    if (!pPlaying)
        return FALSE;
    pPlaying->m_field3C = bMovement;
    if (nState != 1)
        pPlaying->SetState(1);   // 0xC73140
    return TRUE;
}

// 0xC25730
BOOL CCompoundObj::PlayCyclicAnimation(CRTAniCyclic* pAnimation, float fWeight, DWORD dwBlendTime, float fRate,
                                       DWORD bMovement)
{
    if (!m_pMixer)
        return FALSE;
    CRTAnimation* pPlaying = m_pMixer->PlayCyclic(pAnimation, fWeight, dwBlendTime, fRate);   // 0xC55360
    if (!pPlaying)
        return FALSE;
    pPlaying->m_field3C = bMovement;
    return TRUE;
}

// 0xC25780
BOOL CCompoundObj::PlayOneShotAnimation(CRTAniOneShot* pAnimation, DWORD dwFadeInTime, DWORD dwFadeOutTime,
                                        float fRate, DWORD bMovement)
{
    if (!m_pMixer)
        return FALSE;
    CRTAnimation* pPlaying = m_pMixer->PlayOneShot(pAnimation, dwFadeInTime, dwFadeOutTime);   // 0xC554E0
    if (!pPlaying)
        return FALSE;
    pPlaying->SetPlaybackRate(fRate);   // 0xC72FD0
    pPlaying->m_field3C = bMovement;
    return TRUE;
}

// slot 26 (0xC259D0). Store the empty-type source; set/clear emptyType bit 0.
FogParameter* CCompoundObj::SetEmptyTypeSource(FogParameter* source)
{
    m_pEmptyTypeSource = source;
    if (source) m_emptyType |= 0x1u; else m_emptyType &= ~0x1u;
    return source;
}

// 0xC259F0 (nonvirtual). Assert emptyType>0 then store.
void CCompoundObj::SetEmptyTypeParameter(int value)
{
    m_emptyParameter = (DWORD)value;
}

// slot 25 is above; slot 13 (0xC1F0D0): resource(1) info DWORD+0x28 (no null check in the original).
int CCompoundObj::GetResourceInfoFlags()
{
    CResObject* res = FindResourceByKey(1);
    return res->GetGeneralInfo()->fieldB;
}

// slot 39 (0xC253B0). resource(1)'s serialized-mesh flag (+0x310), FALSE without resource 1.
BOOL CCompoundObj::HasResourceSerializedMesh()
{
    CResObject* res = FindResourceByKey(1);
    if (!res) return FALSE;
    return res->m_bHasSerializedMesh;
}

// slot 56 (0xC25600). resource(1)'s cache key (+0x258), NULL without resource 1.
const LString* CCompoundObj::GetResourceCacheKey()
{
    CResObject* res = FindResourceByKey(1);
    if (!res) return NULL;
    return &res->m_strCacheKey;
}

// slot 23 (0xC25490). Forward to the mod driver's ActivateModSet; EAX undefined if absent.
int CCompoundObj::ActivateModSet(const LString* pName, DWORD dwValue)
{
    if (m_pModDriver)
        return m_pModDriver->ActivateModSet(*pName, dwValue);
    return 0;
}

// slot 24 (0xC254B0). Forward to the mod driver's DeactivateModSet (0xC46130); EAX undefined if absent.
int CCompoundObj::DeactivateModSet(const LString* pName)
{
    if (m_pModDriver)
        return m_pModDriver->DeactivateModSet(*pName);
    return 0;
}

// slot 9 (0xC25460). Store the animation speed; propagate to the primary skeleton branch (+0xA4).
void CCompoundObj::SetAnimationSpeed(float speed)
{
    m_animationSpeed = speed;
    if (m_pSkeleton)
    {
        CRTBranch* branch = m_pSkeleton->m_roots.empty() ? NULL : m_pSkeleton->m_roots.front();
        if (branch)
            branch->m_scale = speed;
    }
}

// slot 7 (0xC255C0). Store the mixer callback when the mixer exists; EAX undefined otherwise.
void CCompoundObj::SetAttachedCallback(void* callback)
{
    if (m_pMixer)
        m_pMixer->m_pEventSink = static_cast<SRTAnimationApplySink*>(callback);
}

// slot 28 (0xC255A0). Attached operation index, or -1.
int CCompoundObj::GetAttachedOperationIndex(void* entry)
{
    if (m_pMixer && entry)
        return static_cast<CRTAnimation*>(entry)->m_animationKind;
    return -1;
}

// 0xC257D0 (nonvirtual). Invoke the separate mixer callback virtual +0 (event,0,0), else 0.
int CCompoundObj::InvokeAttachedCallback(int event)
{
    if (m_pMixer)
    {
        void* callback = m_pMixer->m_pEventSink;
        if (callback)
            return reinterpret_cast<IMixerCallback*>(callback)->Invoke(event, 0, 0);
    }
    return 0;
}

// ==================================================================================================
// Afterimage flag helpers (the heavy spline subsystem itself is deferred)
// ==================================================================================================

// 0xC25910 (nonvirtual).
int CCompoundObj::HasAnyTrailSource() { return m_trailEnabled[0] || m_trailEnabled[1]; }

// 0xC25940 (nonvirtual). Clear the afterimage flag only if neither active sampling channel has a trail
// whose flags bit 0 is set.
unsigned int CCompoundObj::RefreshAfterimageFlag()
{
    for (int channel = 0; channel < 2; ++channel)
    {
        if (m_trailPositionActive[channel] && m_pTrails[channel] && (m_pTrails[channel]->flags & 0x1))
            return m_flags;
    }
    m_flags &= ~0x10u;
    return m_flags;
}

// 0xC25990 (nonvirtual). Assert channel<2, clear that sampling channel only.
void CCompoundObj::ClearAfterimagePosition(unsigned int channel)
{
    if (channel >= 2)
        BSAssertDialog(0, s_szCompoundFile, "channel < 2");
    else
        m_trailPositionActive[channel] = 0;
}

// slot 35 (0xC275A0).
void CCompoundObj::ClearAllAfterimagePositions()
{
    ClearAfterimagePosition(0);
    ClearAfterimagePosition(1);
}
// slot 36 (0xC275C0).
void CCompoundObj::ClearFirstAfterimagePosition() { ClearAfterimagePosition(0); }
// slot 37 (0xC275D0).
void CCompoundObj::ClearSecondAfterimagePosition() { ClearAfterimagePosition(1); }

// ==================================================================================================
// Movement
// ==================================================================================================

// slot 18 (0xC25800). Enable movement; set start/end/duration, elapsed=0, forward=1; copy start into
// the current/copy vec4.
DWORD CCompoundObj::StartMovementInterpolation(const void* start, const void* end, DWORD duration)
{
    const SCompoundVec3* s = reinterpret_cast<const SCompoundVec3*>(start);
    const SCompoundVec3* e = reinterpret_cast<const SCompoundVec3*>(end);
    m_movementEnabled = 1;
    m_moveStart = *s;
    m_moveEnd = *e;
    m_moveDuration = duration;
    m_moveElapsed = 0;
    m_moveForward = 1;
    m_moveCurrent.x = s->x;
    m_moveCurrent.y = s->y;
    m_moveCurrent.z = s->z;
    m_moveCopy = m_moveCurrent;
    return duration;
}

// slot 19 (0xC258B0).
void CCompoundObj::StopMovementInterpolation() { m_movementEnabled = 0; }

// 0xC26FF0 (nonvirtual). Evaluate the current position from the PREVIOUS elapsed time, copy the current
// vec4, then advance/reverse elapsed (direction flips only on strict elapsed > duration).
// BUG(CL-move-order): evaluation precedes the elapsed update by design.
void CCompoundObj::UpdateMovementInterpolation(DWORD dt)
{
    if (!m_moveDuration)
        return;

    float t = (float)m_moveElapsed / (float)m_moveDuration;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float u = m_moveForward ? t : (1.0f - t);

    m_moveCurrent.x = m_moveStart.x + (m_moveEnd.x - m_moveStart.x) * u;
    m_moveCurrent.y = m_moveStart.y + (m_moveEnd.y - m_moveStart.y) * u;
    m_moveCurrent.z = m_moveStart.z + (m_moveEnd.z - m_moveStart.z) * u;
    m_moveCopy = m_moveCurrent;

    m_moveElapsed += dt;
    if (m_moveElapsed > m_moveDuration)
    {
        m_moveElapsed = 0;
        m_moveForward = (BYTE)(m_moveForward ? 0 : 1);
    }
}

// 0xC27180 (nonvirtual). The shader colours of the pulse: c11 = colour * light 0 diffuse, c10 = the
// copied colour * light 0 ambient, c14 = colour * light 1 diffuse; then the colour stages: with
// MODFLAG_TEXTURE_ON_STAGE1 stage 0 passes the diffuse colour and stage 1 (its colour operation saved in
// m_dwSavedStage1ColorOp) modulates the texture 2x, else stage 0 is texture * diffuse 2x.
void CCompoundObj::ApplyLightingTextureState(const DWORD* pModifierFlags)
{
    const D3DXVECTOR4 vDiffuse(g_RStateMgr.m_light0Diffuse.r * m_moveCurrent.x, m_moveCurrent.y * g_RStateMgr.m_light0Diffuse.g,
                               m_moveCurrent.z * g_RStateMgr.m_light0Diffuse.b, 1.0f);
    const D3DXVECTOR4 vAmbient(m_moveCopy.x * g_RStateMgr.m_light0Ambient.r, m_moveCopy.y * g_RStateMgr.m_light0Ambient.g,
                               m_moveCopy.z * g_RStateMgr.m_light0Ambient.b, 1.0f);
    const D3DXVECTOR4 vPointLight(g_RStateMgr.m_light1Diffuse.r * m_moveCurrent.x, m_moveCurrent.y * g_RStateMgr.m_light1Diffuse.g,
                                  m_moveCurrent.z * g_RStateMgr.m_light1Diffuse.b, 1.0f);
    g_RStateMgr.m_pDevice->SetVertexShaderConstantF(11, vDiffuse, 1);     // CObjRendererVS::VSC_MATERIAL_COLOR2
    g_RStateMgr.m_pDevice->SetVertexShaderConstantF(10, vAmbient, 1);     // VSC_MATERIAL_COLOR
    g_RStateMgr.m_pDevice->SetVertexShaderConstantF(14, vPointLight, 1);
    if (*pModifierFlags & MODFLAG_TEXTURE_ON_STAGE1)
    {
        // The stage-1 colour operation is saved from the cache (from the device while it is unknown).
        const DWORD dwCached = g_RStateMgr.GetCachedTextureStageState(1, D3DTSS_COLOROP);
        m_dwSavedStage1ColorOp = dwCached;
        if (dwCached == CRStateMgr::kInvalidState)
            g_RStateMgr.m_pDevice->GetTextureStageState(1, D3DTSS_COLOROP, &m_dwSavedStage1ColorOp);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    }
    else
    {
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    }
}

// 0xC27410 (nonvirtual). Stage 0 back to texture * current 2x; with MODFLAG_TEXTURE_ON_STAGE1 also the
// factor as colour argument 2, alpha off, and stage 1's saved colour operation over texture * current.
void CCompoundObj::RestoreTextureState(const DWORD* pModifierFlags)
{
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    if (*pModifierFlags & MODFLAG_TEXTURE_ON_STAGE1)
    {
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, m_dwSavedStage1ColorOp);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    }
}

// ==================================================================================================
// Resource lookup / controllers
// ==================================================================================================

// 0xC1F720 (nonvirtual). Unsigned key lookup over m_geometry.
CRTGeometry* CCompoundObj::FindRuntimeGeometry(DWORD key)
{
    LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.find(key);
    return it == m_geometry.end() ? NULL : it->second;
}

// slot 70 (0xC2BB40). Unsigned resource key lookup.
CResObject* CCompoundObj::FindResourceByKey(DWORD key)
{
    LMap<DWORD, CResObject*>::Type::iterator it = m_resources.find(key);
    return it == m_resources.end() ? NULL : it->second;
}

// slot 71 (0xC2A2B0). Case-insensitive resource-name match; write the key only on success.
CResObject* CCompoundObj::FindResourceByName(const LString& name, DWORD* outKey)
{
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
    {
        const char* resName = it->second->m_generalInfo.name.c_str();
        if (_stricmp(resName, name.c_str()) == 0)
        {
            if (outKey) *outKey = it->first;
            return it->second;
        }
    }
    return NULL;
}

// slot 72 above. 0xC2A060 (nonvirtual). Allocate the mod driver and bind its FX manager / mixer
// sources; on bind failure release and null it. The original has no null test after allocation.
BOOL CCompoundObj::CreateModDriver()
{
    m_pModDriver = g_modDriverPool.New();
    if (!m_pModDriver->SetModDriverSources(&m_fxManager, m_pMixer))
    {
        g_modDriverPool.Delete(m_pModDriver);
        m_pModDriver = NULL;
        return FALSE;
    }
    return TRUE;
}

// slot 78 (0xC2B930). Ensure skeleton / mixer / mod driver as required by the resource; aggregate the
// resource flags. BUG(CL-skeleton-null): a skeleton setup failure releases but does not null m_pSkeleton.
int CCompoundObj::EnsureAnimationControllers(CResObject* resource)
{
    if (resource->m_pSkeleton)
    {
        if (!m_pSkeleton)
        {
            m_pSkeleton = g_skeletonPool.New();
            if (!m_pSkeleton->SetOwner((DWORD)this))
            {
                g_skeletonPool.Delete(m_pSkeleton);
                return 0;
            }
        }
    }

    const CResObject::PrimitiveVector& vecAnimations = resource->m_avecPrimitives[CResObject::PRIMLIST_ANIMATION];
    bool needMixer = !vecAnimations.empty() && resource->m_pSkeleton && !m_pMixer;
    if (needMixer)
    {
        m_pMixer = g_poolAniMixer.New();
        m_pMixer->BindCompoundObject(this);
        // The original treats init failure as the only path that releases the mixer; the recovered
        // helper has no distinct false return in the dump body, so initialization is taken to succeed.
    }

    if (g_GlobalObj.IsDynamicBatchEnabled())
    {
        m_resourceFlags0 |= (DWORD)resource->HasWeightedGeometry(0);
        m_resourceFlags1 |= (DWORD)resource->HasWeightedGeometry(1);
    }
    else
    {
        m_resourceFlags0 = 0;
        m_resourceFlags1 = 0;
    }
    return resource->HasResourceRenderEntries() != 1 || m_pModDriver || CreateModDriver();
}

// slot 79 (0xC2A000). Release the skeleton if it has no branches, the mixer if the skeleton is gone,
// then refresh the resource flags.
int CCompoundObj::ReleaseEmptyAnimationControllers()
{
    if (m_pSkeleton && m_pSkeleton->m_branches.empty())
    {
        g_skeletonPool.Delete(m_pSkeleton);
        m_pSkeleton = NULL;
    }
    if (m_pMixer && !m_pSkeleton)
    {
        g_poolAniMixer.Delete(m_pMixer);
        m_pMixer = NULL;
    }
    RefreshResourceFlags();
    return 0;
}

// 0xC29F60 (nonvirtual). Zero the flag aggregates; OR both resource query modes when globally enabled.
void CCompoundObj::RefreshResourceFlags()
{
    m_resourceFlags0 = 0;
    m_resourceFlags1 = 0;
    if (!g_GlobalObj.IsDynamicBatchEnabled())
        return;
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
    {
        m_resourceFlags0 |= (DWORD)it->second->HasWeightedGeometry(0);
        m_resourceFlags1 |= (DWORD)it->second->HasWeightedGeometry(1);
    }
}

// slot 54 (0xC2A850). Invoke each resource's reset virtual (+0x10).
void CCompoundObj::ResetAllResources()
{
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
        it->second->ResetAnimations();
}

// slot 45 (0xC29AE0). Reset every resource buffer; when a skeleton exists reset each geometry too.
void CCompoundObj::ResetResourceAndGeometryBuffers()
{
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
        it->second->ReleaseRenderBuffers(0);
    if (m_pSkeleton)
    {
        for (LMap<DWORD, CRTGeometry*>::Type::iterator g = m_geometry.begin(); g != m_geometry.end(); ++g)
            g->second->ClearMaterialCoverage();
    }
}

// slot 67 (0xC32680). Prepare the resource/controllers/bounds/key/branch/buffer/geometry/FX, insert the
// pointers, return the key or -1. BUG(CL-addresource-nontransactional): failures leave earlier work in
// place (geometry can already be inserted when the FX step fails).
int CCompoundObj::AddResource(CResObject* resource, int lod, int flags)
{
    // The resource's packed type (slot 1); the original discards the result.
    resource->GetPackedType();

    // Validate the LOD, falling back to 0.
    if (!resource->LoadMaterialSet(lod, 0))      // 0xBD04E0
    {
        lod = 0;
        resource->LoadMaterialSet(0, 0);
    }

    // Save the current LOD and force it to 0 while the resource set changes.
    m_savedLod = m_lodNormalized;
    SetNormalizedLod(0.0f, 0);

    // Ensure the animation controllers for this resource (own virtual slot 78).
    EnsureAnimationControllers(resource);

    // First resource copies the AABB; later ones merge only when the primary resource's info type allows.
    if (!m_resources.empty())
    {
        CResObject* primary = FindResourceByKey(1);
        if (static_cast<WORD>(primary->GetGeneralInfo()->packedType))
        {
            SCompoundBounds bounds = ResourceBounds(resource);
            m_bounds.Merge(bounds);
        }
    }
    else
    {
        m_bounds = ResourceBounds(resource);
    }

    // Allocate an unused, nonzero resource key: the counter is advanced first and its new value is the
    // key (the first resource of a cleared compound gets 1); past 0xFFFFFFFF it wraps to 1.
    DWORD key;
    do
    {
        const DWORD previous = m_nextResourceKey++;
        if (previous == 0xFFFFFFFFu)
            m_nextResourceKey = 1;
        key = m_nextResourceKey;
    }
    while (FindResourceByKey(key));

    // Create the skeleton branch when the resource carries skeleton data.
    if (resource->m_pSkeleton && m_pSkeleton)
        m_pSkeleton->CreateBranch((int)key, resource->m_pSkeleton);

    // Build the resource buffer (own helper).
    CreateResourceBuffer(key, resource, flags);

    // Create the runtime geometry when the resource has meshes.
    if (!resource->m_avecPrimitives[CResObject::PRIMLIST_MESH].empty())
    {
        CRTGeometry* geom = g_geometryPool.New();
        if (!geom->InitializeRuntimeGeometry(this, resource, lod))
        {
            g_geometryPool.Delete(geom);
            return -1;
        }
        m_geometry[key] = geom;
    }

    // Ensure the FX-manager runtime palette for this resource.
    if (!m_fxManager.EnsureRuntimeModPalette(key, resource))
        return -1;

    // Finally publish the resource pointer and return the key.
    m_resources[key] = resource;
    return (int)key;
}

// slot 15 (0xC25430). Tail-forward to AddResource. BUG(CL-dispatch-resource): the index prototype is 0-arg.
int CCompoundObj::DispatchResourceOperation(void* resource, int lod, int flags)
{
    return AddResource(reinterpret_cast<CResObject*>(resource), lod, flags);
}

// slot 74 (0xC253A0). BUG(CL-dispatch-anim): despite the historical name it tail-calls Clear (slot 73).
int CCompoundObj::DispatchAnimationOperation()
{
    Clear();
    return 0;
}

// ==================================================================================================
// Geometry queries
// ==================================================================================================

// slot 62 (0xC2A1B0). BUG(CL-count-swap): sums CountGeometryVertices (concrete callee 0xC390C0).
int CCompoundObj::CountGeometryPrimitives()
{
    int total = 0;
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
        total += it->second->CountGeometryVertices();
    return total;
}

// slot 63 (0xC2A230). BUG(CL-count-swap): sums CountGeometryTriangles (concrete callee 0xC39050).
int CCompoundObj::CountGeometryVertices()
{
    int total = 0;
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
        total += it->second->CountGeometryTriangles();
    return total;
}

// 0xC299A0 (nonvirtual). Ungated geometry intersection: first hit wins.
int CCompoundObj::IntersectGeometry(DWORD a, DWORD b, DWORD c, DWORD d)
{
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
    {
        if (it->second->IntersectSegment(reinterpret_cast<const D3DXVECTOR3*>(a), reinterpret_cast<const D3DXVECTOR3*>(b),
                                         reinterpret_cast<SSegmentHit*>(c), (int)d) == 1)
            return 1;
    }
    return 0;
}

// slot 40 (0xC29A40). Gated geometry intersection: require the geometry resource's auxiliary handle
// (+0x310) then the intersection helper with d=1.
int CCompoundObj::TestGeometryIntersection(int a, int b, int c)
{
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
    {
        CRTGeometry* gv = it->second;
        if (!gv->m_resource)
            continue;
        if (!gv->m_resource->m_bHasSerializedMesh)
            continue;
        if (it->second->IntersectSegment(reinterpret_cast<const D3DXVECTOR3*>(a), reinterpret_cast<const D3DXVECTOR3*>(b),
                                         reinterpret_cast<SSegmentHit*>(c), 1) == 1)
            return 1;
    }
    return 0;
}

// 0xC29E20 (nonvirtual). BUG(CL-bounds-overwrite): ComputeTransformedBounds re-initializes *outBounds
// every call, so with multiple geometries only the LAST one's bounds survive.
void CCompoundObj::ComputeGeometryBounds(float* outBounds)
{
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
        it->second->CalculateTransformedBounds(outBounds, m_pTransform);
}

// slot 38 (0xC2A8C0). FALSE while any material of any geometry's material set still waits for its texture.
int CCompoundObj::AreAllGeometryBuffersReady()
{
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
    {
        CRTGeometry* geom = it->second;
        for (int nMaterial = 0; nMaterial < geom->m_resource->GetMaterialCount(geom->m_materialSet); ++nMaterial)
        {
            if (!geom->m_resource->GetMaterial(geom->m_materialSet, nMaterial)->IsTextureReady())   // 0xBF82A0
                return 0;
        }
    }
    return 1;
}

// slot 65 (0xC2B1D0). Find geometry then forward three words to SetMaterialPairOverride.
int CCompoundObj::QueryGeometryTransform(DWORD key, DWORD first, DWORD second, DWORD value)
{
    CRTGeometry* geom = FindRuntimeGeometry(key);
    if (!geom)
        return 0;
    return geom->SetMaterialPairOverride((unsigned)first, (unsigned)second, value);
}

// slot 50 (0xC2B260). Find the geometry of nKey, then hand all nine arguments (the key included: it is
// also the modifier key) to ConfigureGeometryEffectData.
int CCompoundObj::ConfigureGeometryEffect(int nKey, const float* pScroll, const LString* pTexture,
                                          DWORD dwStage0ColorOp, DWORD dwStage1ColorOp, const float* pColorFrom,
                                          const float* pColorTo, DWORD dwPulsePeriod, BOOL bAlphaTest)
{
    CRTGeometry* geom = FindRuntimeGeometry((DWORD)nKey);
    if (!geom)
        return 0;
    return geom->ConfigureGeometryEffectData(nKey, pScroll, pTexture, dwStage0ColorOp, dwStage1ColorOp,
                                             pColorFrom, pColorTo, dwPulsePeriod, bAlphaTest);
}

// slot 22 (0xC29BD0). Clear trail positions when suppressing; filter the resource category and set
// geometry visible = !suppress; notify the driver.
void CCompoundObj::SetAttachmentVisibility(int filter, int suppress)
{
    if (suppress)
        ClearAllAfterimagePositions();
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
    {
        CRTGeometry* gv = it->second;
        if (filter && FilterClass(gv) != (BYTE)filter)
            continue;
        gv->m_field98 = suppress ? 0u : 1u;
    }
    if (m_pModDriver)
        m_pModDriver->ReactivateAllModSets();
}

// slot 64 (0xC2B870). Refresh the flag aggregates; for every geometry whose resource has cloth meshes,
// recompute the resource's mesh passes, rebuild its render buffers and the runtime geometry.
void CCompoundObj::RefreshResourceAnimations()
{
    RefreshResourceFlags();
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
    {
        CRTGeometry* gv = it->second;
        CResObject* resource = gv->m_resource;
        if (resource->m_bHasClothMesh)
        {
            resource->UpdateMeshKinds();                    // 0xBD2CD0
            CreateResourceBuffer(it->first, resource, 0);   // 0xC2B050
            it->second->BuildRuntimeGeometry();             // 0xC3F970
        }
    }
}

// ==================================================================================================
// Resource-modifier bridge (called from CRTGeometry)
// ==================================================================================================

// 0xC2B200 (nonvirtual). With no effect pointer, deactivate through the driver; else ensure a driver and
// activate the program modifier set.
int CCompoundObj::SetResourceModifier(DWORD key, DWORD deactivateParam, void* effect)
{
    if (!effect)
        return m_pModDriver ? m_pModDriver->DeactivateProgramModSet(key, deactivateParam) : 0;
    if (!m_pModDriver && !CreateModDriver())
        return 0;
    return m_pModDriver->ActivateProgramModSet(key, (DWORD)effect) != 0;
}

// ==================================================================================================
// Command queue
// ==================================================================================================

// 0xC2A4F0 (nonvirtual). Drain the queued commands in FIFO order (only when a mixer exists), dispatching
// by type, then clear the list.
void CCompoundObj::ProcessQueuedCommands()
{
    if (!m_pMixer)
        return;
    for (LList<SCCompoundObjCommandElem>::Type::iterator it = m_commands.begin(); it != m_commands.end(); ++it)
    {
        const SCCompoundObjCommandElem& c = *it;
        switch (c.type)
        {
        case 0: PlayCyclicAnimation(reinterpret_cast<CRTAniCyclic*>(c.geometry), c.range, c.rangeMode, c.blendOrWeight, c.flags); break;
        case 1: PlayOneShotAnimation(reinterpret_cast<CRTAniOneShot*>(c.geometry), c.field0C, c.field10, c.blendOrWeight, c.flags); break;
        // Commands 2 and 5 carry the animation in the geometry slot.
        case 2: m_pMixer->SyncToCycleAndFadeOut(reinterpret_cast<CRTAniCyclic*>(c.geometry), c.field0C); break;
        case 3: m_pMixer->StopAnimations(c.stopFilter, c.resourceFilter); break;
        case 5: m_pMixer->StopOneShot(reinterpret_cast<CRTAnimation*>(c.geometry), c.field0C); break;
        case 6: SetAnimationRate(reinterpret_cast<CRTAnimation*>(c.geometry), c.blendOrWeight); break;
        case 7: PlayCyclicAnimationInState((int)c.resourceFilter, reinterpret_cast<CRTAniCyclic*>(c.geometry), c.range, c.rangeMode, c.blendOrWeight, c.flags); break;
        default: break;
        }
    }
    m_commands.clear();
}

// 0xC2A370 (nonvirtual). Erase every queued command referencing this geometry.
void CCompoundObj::RemoveQueuedCommandsForGeometry(CRTGeometry* geometry)
{
    for (LList<SCCompoundObjCommandElem>::Type::iterator it = m_commands.begin(); it != m_commands.end(); )
    {
        if (it->geometry == geometry)
            it = m_commands.erase(it);
        else
            ++it;
    }
}

// 0xC2A410 (nonvirtual). Erase commands matching an optional resource/pointer filter and a mode
// (-1 all, 1 nonzero class, 2 zero class) tested against the geometry's filter class (+0x84).
void CCompoundObj::RemoveQueuedCommandsByFilter(int filter, int mode)
{
    for (LList<SCCompoundObjCommandElem>::Type::iterator it = m_commands.begin(); it != m_commands.end(); )
    {
        bool remove = false;
        CRTGeometry* geom = it->geometry;
        if (geom)
        {
            CRTGeometry* gv = geom;
            bool filterMatch = (filter == 0) ||
                               (it->resourceFilter == (DWORD)filter) ||
                               (reinterpret_cast<DWORD>(gv->m_resource) == (DWORD)filter);
            if (filterMatch)
            {
                if (mode == -1)
                    remove = true;
                else if (mode == 1)
                    remove = (FilterClass(gv) != 0);
                else if (mode == 2)
                    remove = (FilterClass(gv) == 0);
            }
        }
        if (remove)
            it = m_commands.erase(it);
        else
            ++it;
    }
}

// 0xC29EB0 (index CCompChar; really a CCompoundObj member). Erase queued commands matching a resource
// filter / geometry pointer.
void CCompoundObj::RemoveQueuedCommandsForResource(DWORD resourceFilter, void* geometry)
{
    for (LList<SCCompoundObjCommandElem>::Type::iterator it = m_commands.begin(); it != m_commands.end(); )
    {
        if (it->resourceFilter == resourceFilter || it->geometry == (CRTGeometry*)geometry)
            it = m_commands.erase(it);
        else
            ++it;
    }
}

// Command appenders (FIFO: insert before end()). Each initializes only its variant's words; the original
// copies the whole 0x28 record regardless (BUG(CL-queue-copy)).

// slot 48 (0xC31C20) type6.
int CCompoundObj::QueueWeightCommand(void* geometry, float weight)
{
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.type = 6;
        cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
        cmd.blendOrWeight = weight;
        m_commands.push_back(cmd);
    }
    return 0;
}

// slot 46 (0xC31C90) type2.
void CCompoundObj::QueueGeometryCommandTypeTwo(void* geometry, DWORD parameter)
{
    RemoveQueuedCommandsForGeometry(reinterpret_cast<CRTGeometry*>(geometry));
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.type = 2;
        cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
        cmd.field0C = parameter;
        m_commands.push_back(cmd);
    }
}

// slot 47 (0xC31D00) type5.
void CCompoundObj::QueueGeometryCommandTypeFive(void* geometry, DWORD parameter)
{
    RemoveQueuedCommandsForGeometry(reinterpret_cast<CRTGeometry*>(geometry));
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.type = 5;
        cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
        cmd.field0C = parameter;
        m_commands.push_back(cmd);
    }
}

// slot 1 (0xC31D70) type3.
void CCompoundObj::QueueFilteredStopCommand(int resourceFilter, int stopFilter)
{
    RemoveQueuedCommandsForResource((DWORD)resourceFilter, NULL);
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.resourceFilter = (DWORD)resourceFilter;
        cmd.type = 3;
        cmd.stopFilter = stopFilter;
        m_commands.push_back(cmd);
    }
}

// slot 30 (0xC31DE0) type1.
int CCompoundObj::QueueGeometryCommandTypeOne(void* geometry, DWORD param0, DWORD param1, float blend, DWORD flags)
{
    if (!m_pMixer)
        return 0;
    SCCompoundObjCommandElem cmd = {0};
    cmd.type = 1;
    cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
    cmd.field0C = param0;
    cmd.field10 = param1;
    cmd.blendOrWeight = blend;
    cmd.flags = flags;
    m_commands.push_back(cmd);
    return 1;
}

// slot 55 (0xC31E70) type7.
int CCompoundObj::QueueResourceCommandTypeSeven(DWORD resource, void* geometry, float range, DWORD mode, float blend, DWORD flags)
{
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.resourceFilter = resource;
        cmd.type = 7;
        cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
        cmd.range = range;
        cmd.rangeMode = mode;
        cmd.blendOrWeight = blend;
        cmd.flags = flags;
        m_commands.push_back(cmd);
    }
    return 0;
}

// slot 29 (0xC31F00) type0.
int CCompoundObj::QueueGeometryCommandTypeZero(void* geometry, float range, DWORD mode, float blend, DWORD flags)
{
    if (m_pMixer)
    {
        SCCompoundObjCommandElem cmd = {0};
        cmd.type = 0;
        cmd.geometry = reinterpret_cast<CRTGeometry*>(geometry);
        cmd.range = range;
        cmd.rangeMode = mode;
        cmd.blendOrWeight = blend;
        cmd.flags = flags;
        m_commands.push_back(cmd);
    }
    return 0;
}

// ==================================================================================================
// Attachment callbacks
// ==================================================================================================

// 0xC31F80 (nonvirtual). Append a non-null callback pointer.
void CCompoundObj::AddAttachmentCallback(SCompoundCallbackView* callback)
{
    if (callback)
        m_callbacks.push_back(callback);
}

// 0xC2A700 (nonvirtual). Poll each callback with the current manager tick; OnReady + retain on true,
// erase the node (without deleting the pointee) on false.
void CCompoundObj::ProcessAttachedCallbacks()
{
    for (LList<SCompoundCallbackView*>::Type::iterator it = m_callbacks.begin(); it != m_callbacks.end(); )
    {
        IAttachmentCallback* cb = reinterpret_cast<IAttachmentCallback*>(*it);
        if (cb->Poll(g_GlobalObj.GetEffectTime()))   // 0xC2A75D..0xC2A76D: tick per entry, byte result
        {
            cb->OnReady();
            ++it;
        }
        else
        {
            it = m_callbacks.erase(it);
        }
    }
}

// 0xC2A670 (nonvirtual). Cancel each callback then clear the list (pointees are not deleted).
void CCompoundObj::DrainAttachedCallbacks()
{
    for (LList<SCompoundCallbackView*>::Type::iterator it = m_callbacks.begin(); it != m_callbacks.end(); ++it)
        reinterpret_cast<IAttachmentCallback*>(*it)->Cancel();
    m_callbacks.clear();
}

// ==================================================================================================
// Palette modifiers
// ==================================================================================================

// 0xC2A7D0 (nonvirtual). Invoke each palette's Update virtual (+0x08).
void CCompoundObj::UpdatePaletteModifiers(int dt)
{
    for (LMap<DWORD, CRTModParticle*>::Type::iterator it = m_paletteModifiers.begin(); it != m_paletteModifiers.end(); ++it)
        it->second->Reserved02(dt);   // slot 2: the per-entry delay tick
}

// 0xC2BC80 (nonvirtual). Reset palettes whose associated geometry is visible (virtual +0x0C).
// BUG(CL-palette-reset-null): the geometry lookup is dereferenced without a null check.
void CCompoundObj::ResetActivePaletteModifiers()
{
    for (LMap<DWORD, CRTModParticle*>::Type::iterator it = m_paletteModifiers.begin(); it != m_paletteModifiers.end(); ++it)
    {
        CRTGeometry* geom = FindRuntimeGeometry(it->first);
        if (geom->m_field98)
            it->second->Reserved03();   // slot 3: render the entries
    }
}

// slot 52 (0xC2BD20). Destroy and pool-release the palette pointees, then clear the tree (retain sentinel).
void CCompoundObj::ClearPaletteModifiers()
{
    for (LMap<DWORD, CRTModParticle*>::Type::iterator it = m_paletteModifiers.begin(); it != m_paletteModifiers.end(); ++it)
        g_modParticlePool.Delete(it->second);
    m_paletteModifiers.clear();
}

// 0xC2FC60 (nonvirtual). Release the pointee and erase the entry; return whether it was found.
BOOL CCompoundObj::RemovePaletteModifier(DWORD key)
{
    LMap<DWORD, CRTModParticle*>::Type::iterator it = m_paletteModifiers.find(key);
    if (it == m_paletteModifiers.end())
        return FALSE;
    g_modParticlePool.Delete(it->second);
    m_paletteModifiers.erase(it);
    return TRUE;
}

// slot 11 (0xC2A980). Propagate the region-change offset to the driver, callbacks (+0x18) and
// palettes (+0x34).
void CCompoundObj::OnRegionShift(const D3DXVECTOR3* pOffset)
{
    if (m_pModDriver)
        m_pModDriver->OnRegionShift(pOffset);
    for (LList<SCompoundCallbackView*>::Type::iterator c = m_callbacks.begin(); c != m_callbacks.end(); ++c)
        reinterpret_cast<IAttachmentCallback*>(*c)->OnRegionShift(pOffset);
    for (LMap<DWORD, CRTModParticle*>::Type::iterator p = m_paletteModifiers.begin(); p != m_paletteModifiers.end(); ++p)
        p->second->Reserved13(reinterpret_cast<int>(pOffset));   // slot 13: forwarded to every entry's runtime
}

// ==================================================================================================
// Node weights (rotation integrator itself is deferred)
// ==================================================================================================

// 0xC2CA50 (nonvirtual). Find the branch/socket by name and set the branch node weight if found.
void CCompoundObj::SetNamedNodeWeight(const LString& name, float weight)
{
    if (!m_pSkeleton)
        return;
    CRTSocket* socket = NULL;
    CRTBranch* branch = m_pSkeleton->FindBranchContainingSocket(name, &socket);
    if (branch)
        branch->m_scale = weight;
}

// slot 49 (0xC2CA90). For index<38 set the weight using the global 28-byte name table. The name table
// and the branch weight path land with the rotation wave; model the bounds check here.
void CCompoundObj::SetIndexedNodeWeight(unsigned int index, float weight)
{
    if (index >= 38)
        BSAssertDialog(0, s_szCompoundFile, "index < 38");
}

// slot 17 (0xC2CB00). Require a non-empty name + skeleton, find the socket, return the second matrix of its pose buffer.
void* CCompoundObj::FindNodeTransform(const LString& name)
{
    if (name.empty() || !m_pSkeleton)
        return NULL;
    CRTSocket* socket = NULL;
    if (!m_pSkeleton->FindBranchContainingSocket(name, &socket) || !socket)
        return NULL;
    return &socket->m_pPose[1];   // 0xC2CB80 reads socket +0x80 before adding 0x40
}

// slot 31 (0xC30AD0). Resolve the socket; insert a zero-current target/speed/stop=0 record, or update the
// target/speed of an existing record while retaining its current value.
int CCompoundObj::SetNodeRotation(const LString& name, float x, float y, float z, float speed)
{
    if (!m_pSkeleton)
        return FALSE;
    CRTSocket* socket = NULL;
    if (!m_pSkeleton->FindBranchContainingSocket(name, &socket) || !socket)
        return FALSE;

    DWORD socketKey = reinterpret_cast<DWORD>(socket);
    LMap<DWORD, SCCompoundObjRotationElem>::Type::iterator it = m_rotations.find(socketKey);
    if (it == m_rotations.end())
    {
        SCCompoundObjRotationElem rot;
        memset(&rot, 0, sizeof(rot));
        rot.current.x = rot.current.y = rot.current.z = 0.0f;
        rot.target.x = x; rot.target.y = y; rot.target.z = z;
        rot.speed = speed;
        rot.stopWhenReached = 0;
        m_rotations[socketKey] = rot;
    }
    else
    {
        it->second.target.x = x;
        it->second.target.y = y;
        it->second.target.z = z;
        it->second.speed = speed;
    }
    return TRUE;
}

// slot 32 (0xC2F770). Find the rotation by socket; erase immediately or target zero with stopWhenReached=1.
int CCompoundObj::StopNodeRotation(const LString& name, int immediate)
{
    if (!m_pSkeleton)
        return FALSE;
    CRTSocket* socket = NULL;
    if (!m_pSkeleton->FindBranchContainingSocket(name, &socket) || !socket)
        return FALSE;

    LMap<DWORD, SCCompoundObjRotationElem>::Type::iterator it =
        m_rotations.find(reinterpret_cast<DWORD>(socket));
    if (it == m_rotations.end())
        return FALSE;
    if (immediate)
    {
        m_rotations.erase(it);
    }
    else
    {
        it->second.target.x = it->second.target.y = it->second.target.z = 0.0f;
        it->second.stopWhenReached = 1;
    }
    return TRUE;
}

// ==================================================================================================
// Update
// ==================================================================================================

// slot 14 (0xC33230). Drain commands, substep the mixer/trails, update the driver/emission/movement/
// palettes (active) or run the inactive driver path and drain callbacks. Returns the accumulated mixer
// delta (double ABI; the float accessors stay float).
double CCompoundObj::Update(int dt, int active, float emissionScale)
{
    ProcessQueuedCommands();

    int remaining = dt;
    double accumulated = 0.0;
    int chunk = 0;
    int leftover = 0;

    if (dt > 20 && (m_trailEnabled[0] || m_trailEnabled[1]))
    {
        int steps = (dt + 19) / 20;
        int cap = (m_flags & 0x1) ? 5 : 3;
        if (steps < 0) steps = 0;
        else if (steps >= cap) steps = cap;
        leftover = (steps + dt - 1) % steps;
        chunk = (steps + dt - 1) / steps;
    }

    if (dt)
    {
        for (;;)
        {
            DWORD step;
            int intermediate;
            int nextRemaining;
            if (chunk <= 0 || remaining <= chunk)
            {
                step = (DWORD)remaining;
                intermediate = 0;
                nextRemaining = 0;
            }
            else
            {
                nextRemaining = remaining - chunk;
                step = (DWORD)chunk;
                intermediate = 1;
            }

            double stepDelta = 0.0;
            if (m_pMixer)
            {
                stepDelta = (double)m_pMixer->Update(step);
                if (active)
                {
                    m_pMixer->ApplyAnimations(step, intermediate);
                    UpdateAfterimages(step);
                }
            }
            else if (active)
            {
                UpdateAfterimages(step);
            }

            accumulated += stepDelta;
            if (!nextRemaining)
            {
                remaining = dt;
                break;
            }
            remaining = nextRemaining;
        }
    }

    if (active)
    {
        if (m_pModDriver)
            m_pModDriver->RefreshActiveMods((DWORD)remaining);
        if (g_GlobalObj.IsDynamicBatchEnabled())
        {
            BOOL belowThreshold = (m_lodIndex < g_GlobalObj.GetBlendLodThreshold());
            if (m_resourceFlags0 == 1 && m_pSkeleton)
                UpdateMeshBlendedVertices(this, belowThreshold);
            if (belowThreshold && (m_resourceFlags1 || m_resourceFlags0))
            {
                m_emissionRemainder += remaining;
                if (m_emissionRemainder < 50)
                {
                    if (m_emissionRemainder < 0)
                        m_emissionRemainder = 0;
                }
                else
                {
                    if (m_emissionRemainder > 200)
                        m_emissionRemainder = 200;
                    int emitCount = m_emissionRemainder / 50;
                    m_emissionRemainder %= 50;
                    if (emitCount > 0)
                        UpdateAllClothInObject(emitCount, this, &m_geometry, 0, emissionScale);   // 0xC0D720
                }
            }
        }
        if (m_movementEnabled)
            UpdateMovementInterpolation((DWORD)remaining);
        UpdatePaletteModifiers(remaining);
        return accumulated;
    }

    if (m_pModDriver)
        m_pModDriver->StopUnfinishedParticles();   // 0xC45080
    DrainAttachedCallbacks();
    return accumulated;
}

// ==================================================================================================
// Resource buffers / rebuild
// ==================================================================================================

// 0xC2B050 (nonvirtual). Choose the requested skeleton branch (else the primary branch), rebuild the
// resource's render data for it, and assert on failure.
int CCompoundObj::CreateResourceBuffer(DWORD key, CResObject* resource, int force)
{
    CRTBranch* branch = NULL;
    if (m_pSkeleton)
    {
        branch = m_pSkeleton->FindBranch(key);
        if (!branch)
            branch = m_pSkeleton->GetPrimaryBranch();
    }
    int ok = resource->BuildRenderBuffers(branch, force);
    if (!ok)
    {
        const LString& name = resource->m_generalInfo.name;
        if (!BSAssertDialog(392, s_szCompoundFile, "[%s] Buffer Create Error.", name.c_str()))
            __debugbreak();
    }
    return ok;
}

// slot 44 (0xC2B0C0). Force-rebuild every resource buffer; then reset the primary geometry alone, or
// rebuild its material coverage when more than one geometry exists. No arguments (plain retn; the
// quick party slot calls it with none after a device reset).
void CCompoundObj::RebuildResourceBuffers()
{
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
        CreateResourceBuffer(it->first, it->second, 1);

    CRTGeometry* primary = FindRuntimeGeometry(1);
    if (primary)
    {
        if (m_geometry.size() == 1)
            primary->ClearMaterialCoverage();
        else if (m_geometry.size() > 1)
            primary->BuildMaterialCoverage();
    }
}

// slot 27 (0xC306C0). Rebuild each geometry's data streams; reset the primary geometry alone or rebuild
// its coverage; restore the saved LOD; rebind the mixer animation sockets and the afterimage endpoints;
// re-activate the driver's modifier sets.
void CCompoundObj::RefreshGeometryAndAnimation()
{
    for (LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.begin(); it != m_geometry.end(); ++it)
        it->second->RebuildGeometryDataStreams();

    CRTGeometry* primary = FindRuntimeGeometry(1);
    if (primary)
    {
        if (m_geometry.size() == 1)
            primary->ClearMaterialCoverage();
        else if (m_geometry.size() > 1)
            primary->BuildMaterialCoverage();
    }

    SetNormalizedLod(m_savedLod, 1);

    if (m_pSkeleton && m_pMixer)
        m_pMixer->BindAnimationTargets(m_pSkeleton);

    BindAfterimageEndpoints();

    if (m_pModDriver)
        m_pModDriver->ReactivateAllModSets();
}

// 0xC307F0 (nonvirtual; ECX=this, one stack key: `retn 4`). Remove the geometry/branch/animation links
// keyed by dwKey, release the mapped resource, recompute the remaining bounds and remove the palette
// and FX entry of the same key.
int CCompoundObj::RemoveResource(DWORD dwKey)
{
    CResObject* resource = FindResourceByKey(dwKey);
    if (!resource)
        return 0;

    // Save and force the LOD. (The original passes the resolved resource pointer as the forced flag;
    // it is always nonzero here. BUG(CL-remove-lod-forced).)
    m_savedLod = m_lodNormalized;
    SetNormalizedLod(0.0f, 1);

    // Remove the runtime geometry registered under the geometry key.
    {
        LMap<DWORD, CRTGeometry*>::Type::iterator it = m_geometry.find(dwKey);
        if (it != m_geometry.end())
        {
            g_geometryPool.Delete(it->second);
            m_geometry.erase(it);
        }
    }

    // Remove the skeleton branch for the geometry key.
    if (m_pSkeleton)
        m_pSkeleton->RemoveBranch(dwKey);

    // Drop queued commands and mixer animations for every animation this resource drives.
    if (m_pMixer)
    {
        const CResObject::PrimitiveVector& vecAnimations = resource->m_avecPrimitives[CResObject::PRIMLIST_ANIMATION];
        for (CResObject::PrimitiveVector::const_iterator p = vecAnimations.begin(); p != vecAnimations.end(); ++p)
        {
            CPrimAnimation* animation = static_cast<CPrimAnimation*>(*p);
            if (animation->m_loaded)
            {
                RemoveQueuedCommandsForResource(dwKey, animation);
                m_pMixer->RemoveAnimation(dwKey, animation);
            }
        }
    }

    // Release the resource reference mapped under the geometry key and erase it from the resource map.
    {
        LMap<DWORD, CResObject*>::Type::iterator it = m_resources.find(dwKey);
        if (it != m_resources.end())
        {
            g_GlobalObj.GetResourceManager()->ReleaseResObjectRef(it->second);
            m_resources.erase(it);
        }
    }

    ReleaseEmptyAnimationControllers();

    // Recompute the AABB over the remaining resources. The original's early-exit flag is nonzero on both
    // paths, so only the first (primary) resource contributes. BUG(CL-remove-bounds-primary-only).
    CResObject* primary = FindResourceByKey(1);
    bool primaryBoundsOnly = true;
    if (primary)
    {
        if (static_cast<WORD>(primary->GetGeneralInfo()->packedType) == 0)
            primaryBoundsOnly = true;
    }
    m_bounds.min.x = m_bounds.min.y = m_bounds.min.z = 9.9999997e37f;
    m_bounds.max.x = m_bounds.max.y = m_bounds.max.z = -9.9999997e37f;
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
    {
        SCompoundBounds bounds = ResourceBounds(it->second);
        m_bounds.Merge(bounds);
        if (primaryBoundsOnly)
            break;
    }

    RemovePaletteModifier(dwKey);
    return m_fxManager.RemovePalette(dwKey);
}

// ==================================================================================================
// Animation create / general info
// ==================================================================================================

// slot 42 (0xC2BBB0). Require a mixer and the keyed geometry; return the geometry's cached named
// animation, else create one through the mixer and cache it on the geometry.
void* CCompoundObj::FindOrCreateAnimation(DWORD key, const LString& name, int arg4)
{
    if (!m_pMixer)
        return NULL;
    CRTGeometry* geom = FindRuntimeGeometry(key);
    if (!geom)
        return NULL;

    DWORD animation = geom->FindNamedGeometryValueA(name, (DWORD)arg4);
    if (!animation)
    {
        animation = reinterpret_cast<DWORD>(m_pMixer->CreateAnimation(key, name, (DWORD)arg4, m_pSkeleton));
        if (animation)
            geom->SetNamedGeometryCacheValueA(name, (DWORD)arg4, animation);
    }
    return reinterpret_cast<void*>(animation);
}

// slot 43 (0xC2BC30). Require a mixer, a primitive and the keyed geometry; create an animation from the
// primitive through the mixer and skeleton.
void* CCompoundObj::SetGeometryAnimation(DWORD key, void* primitive)
{
    if (!m_pMixer || !primitive)
        return NULL;
    CRTGeometry* geom = FindRuntimeGeometry(key);
    if (!geom)
        return NULL;
    return m_pMixer->CreatePrimitiveAnimation(key, static_cast<CPrimAnimation*>(primitive), m_pSkeleton);
}

// slot 41 (0xC2F460). Clear, copy the general-info fields (flags, name, two ints), then initialize the
// embedded FX manager; return whether initialization succeeded.
int CCompoundObj::ApplyGeneralInfo(const void* info)
{
    const ObjGeneralInfo* src = static_cast<const ObjGeneralInfo*>(info);
    Clear();
    m_generalInfo.packedType = src->packedType;
    m_generalInfo.name.assign(src->name, 0, LString::npos);
    m_generalInfo.fieldA = src->fieldA;
    m_generalInfo.fieldB = src->fieldB;
    return m_fxManager.InitializeFxModManager(this) != 0;
}

// A float render-state value (D3DRS_FOG*) as the DWORD the device takes.
static DWORD RenderStateFloatBits(float fValue)
{
    DWORD dwBits;
    memcpy(&dwBits, &fValue, sizeof(dwBits));
    return dwBits;
}

// The two afterimage vertex formats (SCCompoundObjAfterimageElem::vertices, flags bit 0 selects).
struct STrailVertex20                  // D3DFVF_XYZ | D3DFVF_TEX1
{
    float pos[3];                      // +0x00
    float u, v;                        // +0x0C
};
C_ASSERT(sizeof(STrailVertex20) == 20);
struct STrailVertex28                  // the projected trail: a second, screen-space texture coordinate
{
    float pos[3];                      // +0x00
    float u, v;                        // +0x0C
    float screenU, screenV;            // +0x14  rebuilt by RenderProjectedOverlays every draw
};
C_ASSERT(sizeof(STrailVertex28) == 28);

// 0xC30D50
void CCompoundObj::RenderProjectedOverlays()
{
    for (int channel = 0; channel < 2; ++channel)
    {
        if (!m_trailEnabled[channel])
            continue;
        SCCompoundObjAfterimageElem* trail = m_pTrails[channel];
        if (!trail || !(trail->flags & 1) || !trail->primitiveCount)
            continue;

        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, trail->fieldA8);       // 0x471360
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, trail->fieldA4);
        g_RStateMgr.SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(trail->field10));   // the trail texture

        // World transform, then world * view-projection into the global scratch matrix.
        STrailVertex28* vertex = static_cast<STrailVertex28*>(trail->vertices);
        D3DXMATRIX* pWorldViewProjection = static_cast<D3DXMATRIX*>(g_GlobalObj.m_pBlock192);
        const D3DXMATRIX* pWorld = static_cast<const D3DXMATRIX*>(GetTransform());   // slot 6
        g_RStateMgr.m_pTransformCache->matWorld = *pWorld;
        g_RStateMgr.m_pDevice->SetTransform(D3DTS_WORLD, pWorld);
        D3DXMatrixMultiply(pWorldViewProjection, static_cast<const D3DXMATRIX*>(GetTransform()),
                           g_GlobalObj.m_pViewProjection);   // 0xAA37F1

        // Each strip vertex gets its projected screen position (scaled by 0.9) as texture coordinates.
        const D3DXMATRIX& m = *pWorldViewProjection;
        for (DWORD i = 0; i < trail->primitiveCount + 2; ++i, ++vertex)
        {
            const float x = m._11 * vertex->pos[0] + m._21 * vertex->pos[1] + m._31 * vertex->pos[2] + m._41;
            const float y = m._22 * vertex->pos[1] + vertex->pos[0] * m._12 + vertex->pos[2] * m._32 + m._42;
            const float w = m._13 * vertex->pos[0] + m._23 * vertex->pos[1] + vertex->pos[2] * m._33 + m._43;
            const float sx = x / w * 0.9f;
            const float sy = y / w * 0.9f;
            vertex->screenU = sx * 0.5f + 0.5f;
            vertex->screenV = 1.0f - (sy * 0.5f + 0.5f);
        }

        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, trail->primitiveCount, trail->vertices,
                                    sizeof(STrailVertex28));   // 0x478620
    }
}

// 0xC30FA0
void CCompoundObj::RenderOverlays()
{
    BOOL bDrawn = FALSE;
    for (int channel = 0; channel < 2; ++channel)
    {
        if (!m_trailEnabled[channel])
            continue;
        SCCompoundObjAfterimageElem* trail = m_pTrails[channel];
        if (!trail || (trail->flags & 1) || !trail->primitiveCount)
            continue;

        bDrawn = TRUE;
        g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_RStateMgr.SetRenderState(D3DRS_LIGHTING, FALSE);
        g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, FALSE);
        g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        g_RStateMgr.SetRenderState(D3DRS_ZENABLE, FALSE);
        g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_RStateMgr.SetTexture(0, reinterpret_cast<IDirect3DBaseTexture9*>(trail->field10));   // the trail texture
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, trail->fieldA8);
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, trail->fieldA4);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
        g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, trail->primitiveCount, trail->vertices,
                                    sizeof(STrailVertex20));   // 0x478620
    }

    if (!bDrawn)
        return;

    // Back to the mesh passes' states.
    g_RStateMgr.SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
    g_RStateMgr.SetRenderState(D3DRS_LIGHTING, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_RStateMgr.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_RStateMgr.SetRenderState(D3DRS_ZENABLE, TRUE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_RStateMgr.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_RStateMgr.SetTexture(0, NULL);
    g_RStateMgr.SetTexture(1, NULL);
}

// 0xC31450
void CCompoundObj::ApplyFogState(DWORD* pFogParameter)
{
    if (m_emptyType & 1)
    {
        const FogParameter* pFog = m_pEmptyTypeSource;
        g_RStateMgr.SetRenderState(D3DRS_FOGCOLOR, pFog->dwColor);
        g_RStateMgr.SetRenderState(D3DRS_FOGSTART, RenderStateFloatBits(pFog->fNear));
        g_RStateMgr.SetRenderState(D3DRS_FOGEND, RenderStateFloatBits(pFog->fFar));
        g_RStateMgr.SetRenderState(D3DRS_FOGDENSITY, RenderStateFloatBits(pFog->fDensity));
        g_GlobalObj.GetRenderer()->SetFog(pFog->fNear, pFog->fFar, pFog->fDensity);   // slot 14
        if (pFog->bEnable)
            g_GlobalObj.GetRenderer()->SetHeightFog(pFog->afExtra[0], pFog->afExtra[1], pFog->afExtra[2],
                                                    pFog->afExtra[3]);   // slot 15
        else
            g_GlobalObj.GetRenderer()->SetHeightFog(0.0f, 999999.0f, 1.0f, 0.0f);
    }
    *pFogParameter = m_emptyParameter;
}

// slot 51 (0xC30C20). Find or pool-create the palette for the resource id (initializing a new one),
// then create/configure its particle runtime effect.
int CCompoundObj::ConfigurePaletteModifier(int arg2, int arg3, int arg4, int arg5, int arg6, float arg7, int arg8)
{
    CRTModParticle* pParticles;
    LMap<DWORD, CRTModParticle*>::Type::iterator it = m_paletteModifiers.find((DWORD)arg2);
    if (it == m_paletteModifiers.end())
    {
        pParticles = g_modParticlePool.New();
        m_paletteModifiers[(DWORD)arg2] = pParticles;
        pParticles->Initialize(0, reinterpret_cast<int>(this), arg2, 0, 0);
    }
    else
    {
        pParticles = it->second;
    }
    // arg3 / arg4: the effect / attachment names (LString*), arg5 the xyz offset, arg6 enabled.
    return pParticles->CreateParticleRuntimeEffect(arg2, reinterpret_cast<const LString*>(arg3),
                                                   reinterpret_cast<const LString*>(arg4),
                                                   reinterpret_cast<const float*>(arg5), arg6, arg7,
                                                   static_cast<unsigned int>(arg8));
}

// ==================================================================================================
// Node rotations
// ==================================================================================================

// 0xC2F850 (nonvirtual). Integrate each node rotation toward its target, build a quaternion from the
// current angles and post-multiply it onto the socket's two rotation quaternions; initialize the socket
// pose from its descriptor when first driven; erase a stopped entry once all three axes have arrived.
void CCompoundObj::UpdateNodeRotations(int dt)
{
    if (!m_pSkeleton || !m_pSkeleton->GetPrimaryBranch() || m_rotations.empty())
        return;

    for (LMap<DWORD, SCCompoundObjRotationElem>::Type::iterator it = m_rotations.begin(); it != m_rotations.end(); )
    {
        CRTBone* socket = reinterpret_cast<CRTBone*>(it->first);   // (a dummy has no weights, m_kind is 2)
        SCCompoundObjRotationElem& rot = it->second;

        float step = rot.speed * (float)dt * 0.001000000047497451f;
        int doneX = AdvanceFloatTowardTarget(&rot.current.x, rot.target.x, step);
        int doneY = AdvanceFloatTowardTarget(&rot.current.y, rot.target.y, step);
        int doneZ = AdvanceFloatTowardTarget(&rot.current.z, rot.target.z, step);

        D3DXQUATERNION quat;
        D3DXQuaternionRotationYawPitchRoll(&quat, rot.current.x, rot.current.y, rot.current.z);   // 0xAA5553

        if (socket->m_kind == 1 && socket->m_pendingWeight == 0.0f)
        {
            socket->m_animWeight = 1.0f;
            socket->m_pendingWeight = 1.0f;
            socket->m_transformA.quat[3] = 1.0f;
            socket->m_transformA.quat[2] = 0.0f;
            socket->m_transformA.quat[1] = 0.0f;
            socket->m_transformA.quat[0] = 0.0f;
            const SCompoundMatrix* bind =
                reinterpret_cast<const SCompoundMatrix*>(static_cast<CPrimNode*>(socket->m_pPrimitive)->m_pPose);
            socket->m_transformA.trans[0] = bind->m[12];
            socket->m_transformA.trans[1] = bind->m[13];
            socket->m_transformA.trans[2] = bind->m[14];
        }

        D3DXQUATERNION* pRotation  = reinterpret_cast<D3DXQUATERNION*>(socket->m_transformA.quat);
        D3DXQUATERNION* pRotation2 = reinterpret_cast<D3DXQUATERNION*>(socket->m_transformB.quat);
        D3DXQuaternionMultiply(pRotation, pRotation, &quat);     // 0xAA563F
        D3DXQuaternionMultiply(pRotation2, pRotation2, &quat);

        if (rot.stopWhenReached && doneX && doneY && doneZ)
        {
            LMap<DWORD, SCCompoundObjRotationElem>::Type::iterator dead = it++;
            m_rotations.erase(dead);
        }
        else
        {
            ++it;
        }
    }
}

// ==================================================================================================
// Afterimage spline subsystem
// ==================================================================================================

// 0xC2F4C0 (nonvirtual). Refresh the skeleton roots, then invalidate the "ai_end" socket chain: for a
// single resource, on branch 1; otherwise on the right-hand ("Bip01 R HandMid") and left-hand
// ("Bip01 L HandMid2") branches identified by the category class of their resource (7 = right, 6 = left).
void CCompoundObj::BindAfterimageEndpoints()
{
    if (!m_pSkeleton)
        return;
    m_pSkeleton->RefreshBranchRoots();

    LString aiEnd;
    aiEnd.assign("ai_end", 6);

    if (m_resources.size() == 1)
    {
        CRTBranch* branch = m_pSkeleton->FindBranch(1);
        if (branch && branch->FindSocket(aiEnd))
            m_pSkeleton->InvalidateSocketChain(aiEnd, 1);
        return;
    }

    DWORD rightHandKey = 0;   // category class 7
    DWORD leftHandKey = 0;    // category class 6
    bool anyFound = false;
    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
    {
        DWORD key = it->first;
        if (key == 1)
            continue;
        const SAttachmentInfo* category = it->second->GetAttachmentInfo();
        if (!category)
            continue;
        DWORD classId = static_cast<DWORD>(category->nAttachKind);
        if (classId == 6)
        {
            CRTBranch* branch = m_pSkeleton->FindBranch(key);
            if (branch && branch->FindSocket(aiEnd))
            {
                leftHandKey = key;
                anyFound = true;
            }
        }
        else if (classId == 7)
        {
            CRTBranch* branch = m_pSkeleton->FindBranch(key);
            if (branch && branch->FindSocket(aiEnd))
            {
                rightHandKey = key;
                anyFound = true;
            }
        }
        if (leftHandKey && rightHandKey)
            break;
    }

    if (!anyFound)
        return;

    DWORD keys[2] = { rightHandKey, leftHandKey };
    for (int j = 0; j < 2; ++j)
    {
        if (!keys[j])
            continue;
        LString handName;
        if (j == 0)
            handName.assign("Bip01 R HandMid", 0xF);
        else
            handName.assign("Bip01 L HandMid2", 0x10);
        m_pSkeleton->InvalidateSocketChain(handName, 1);
        m_pSkeleton->InvalidateSocketChain(aiEnd, (int)keys[j]);
    }
}

// 0xC2FCF0 (nonvirtual). Validate the channel/resource branch and its "ai_start"/"ai_end" sockets, lazily
// allocate the 0xB8 trail, reset both splines, (re)allocate the vertex buffer for the selected format and
// seed its v-texcoords, and enable sampling. Returns FALSE when the branch or either socket is absent.
BOOL CCompoundObj::StartAfterimage(unsigned channel, DWORD resourceKey, DWORD lifetime,
                                   DWORD arg5, DWORD arg6, DWORD arg7, int colored)
{
    if (channel >= 2 && !BSAssertDialog(2740, s_szCompoundFile,
                                        "( nPos >= 0 ) && ( nPos < AFTERIMAGE_POS_NUM)"))
        __debugbreak();

    m_trailEnabled[channel] = 0;
    m_trailPositionActive[channel] = 0;

    LString aiStart; aiStart.assign("ai_start", 8);
    LString aiEnd;   aiEnd.assign("ai_end", 6);

    CRTBranch* branch = m_pSkeleton->FindBranch(resourceKey);
    if (!branch)
        return FALSE;
    CRTSocket* startSocket = branch->FindSocket(aiStart);
    CRTSocket* endSocket = branch->FindSocket(aiEnd);
    if (!startSocket || !endSocket)
        return FALSE;

    SCCompoundObjAfterimageElem* trail = m_pTrails[channel];
    if (!trail)
    {
        trail = new (::operator new(sizeof(SCCompoundObjAfterimageElem))) SCCompoundObjAfterimageElem;   // 0xC2C970
        m_pTrails[channel] = trail;
        trail->vertexCapacity = 0;
        trail->vertices = NULL;
        trail->startSocket = NULL;
        trail->endSocket = NULL;
    }

    trail->fieldB4 = 0;
    trail->startSpline.points.clear();
    trail->startSpline.cacheIndex = -1;   // invalidate the cached iterator
    trail->startSpline.pointCount = 0;
    trail->endSpline.points.clear();
    trail->endSpline.cacheIndex = -1;
    trail->endSpline.pointCount = 0;

    trail->fieldA4 = arg6;
    trail->fieldA8 = arg7;
    trail->field10 = arg5;
    trail->pointLifetimeMs = lifetime;
    trail->startSocket = startSocket;
    trail->primitiveCount = 0;
    trail->endSocket = endSocket;

    m_trailEnabled[channel] = 1;
    m_trailPositionActive[channel] = 1;

    trail->subdivisions = (m_flags & 0x1) ? 6 : 4;

    int stride;
    if (colored)
    {
        trail->fieldA8 = 6;
        m_flags |= 0x10u;
        if (trail->vertices && (trail->flags & 1) == 0)
        {
            free(trail->vertices);
            trail->vertices = NULL;
        }
        trail->flags = 1;
        stride = 28;
    }
    else
    {
        if (trail->vertices && (trail->flags & 1) != 0)
        {
            free(trail->vertices);
            trail->vertices = NULL;
        }
        trail->flags = 0;
        stride = 20;
    }

    if (!trail->vertices)
    {
        trail->vertexCapacity = 38 * (DWORD)trail->subdivisions + 40;
        trail->vertices = ::operator new(trail->vertexCapacity * (DWORD)stride);
    }

    // Seed the v-texcoord (+0x10) of every vertex, alternating 1 / 0 (u is rewritten each rebuild).
    if (trail->vertexCapacity)
    {
        BYTE* vb = reinterpret_cast<BYTE*>(trail->vertices);
        for (DWORD k = 0; k < trail->vertexCapacity; ++k)
            *reinterpret_cast<float*>(vb + k * stride + 0x10) = (k & 1) ? 0.0f : 1.0f;
    }
    return TRUE;
}

// slot 33 (0xC30CF0). StartAfterimage on channel 0.
int CCompoundObj::StartFirstAfterimage(DWORD key, DWORD lifetime, DWORD arg4, DWORD arg5, DWORD arg6, int colored)
{
    return StartAfterimage(0, key, lifetime, arg4, arg5, arg6, colored);
}
// slot 34 (0xC30D20). StartAfterimage on channel 1.
int CCompoundObj::StartSecondAfterimage(DWORD key, DWORD lifetime, DWORD arg4, DWORD arg5, DWORD arg6, int colored)
{
    return StartAfterimage(1, key, lifetime, arg4, arg5, arg6, colored);
}

// Emit one start/end vertex pair of the afterimage triangle strip: evaluate each spline, write the two
// positions and the shared u-texcoord (v was seeded in StartAfterimage). Both vertex formats keep the
// position at +0x00 and u at +0x0C, so one body serves the 20- and 28-byte strides.
static void EmitTrailVertexPair(BYTE* vertexBuffer, int stride, int pairIndex,
                                SSplinePath* startSpline, float startT, int startIndex,
                                SSplinePath* endSpline, float endT, int endIndex, float u)
{
    BYTE* startVertex = vertexBuffer + stride * (2 * pairIndex);
    BYTE* endVertex = vertexBuffer + stride * (2 * pairIndex + 1);

    const float* a = startSpline->Evaluate(startT, startIndex);
    *reinterpret_cast<float*>(startVertex + 0x0) = a[0];
    *reinterpret_cast<float*>(startVertex + 0x4) = a[1];
    *reinterpret_cast<float*>(startVertex + 0x8) = a[2];

    const float* b = endSpline->Evaluate(endT, endIndex);
    *reinterpret_cast<float*>(endVertex + 0x0) = b[0];
    *reinterpret_cast<float*>(endVertex + 0x4) = b[1];
    *reinterpret_cast<float*>(endVertex + 0x8) = b[2];

    *reinterpret_cast<float*>(startVertex + 0xC) = u;
    *reinterpret_cast<float*>(endVertex + 0xC) = u;
}

// 0xC328A0 (nonvirtual). Age the channel's paired spline points, discard expired leading pairs, sample
// the endpoint sockets while active, disable a drained inactive channel, then rebuild at most 20 history
// points into the triangle-strip vertex buffer.
unsigned int CCompoundObj::UpdateAfterimageChannel(unsigned int channel, unsigned int dt)
{
    unsigned int result = channel;
    if (!m_trailEnabled[channel])
        return result;

    SCCompoundObjAfterimageElem* trail = m_pTrails[channel];

    // Age every point by dt (saturating at zero); the end-spline point mirrors the start-spline point.
    for (int i = 0; i < (int)trail->startSpline.pointCount; ++i)
    {
        DWORD* startMs = &trail->startSpline.GetPoint(i)->flag;
        DWORD* endMs = (i < (int)trail->endSpline.pointCount)
                       ? &trail->endSpline.GetPoint(i)->flag : NULL;
        if (*startMs > dt)
        {
            DWORD left = *startMs - dt;
            *startMs = left;
            if (endMs)
                *endMs = left;
        }
        else
        {
            if (endMs)
                *endMs = 0;
            *startMs = 0;
        }
    }

    // Discard expired leading pairs.
    while (trail->startSpline.pointCount > 0)
    {
        SSplinePathPoint* head = trail->startSpline.GetPoint(0);
        if (!head || head->flag != 0)
            break;
        trail->startSpline.ErasePoint(0);
        trail->endSpline.ErasePoint(0);
    }

    result = channel;
    if (m_trailPositionActive[channel])
    {
        // Each socket's world matrix is the matrix after its transform (transform + 1).
        const SCompoundMatrix& startWorld = reinterpret_cast<const SCompoundMatrix*>(trail->startSocket->m_pPose)[1];
        Vector3 startPos;
        startPos.x = startWorld.m[12];
        startPos.y = startWorld.m[13];
        startPos.z = startWorld.m[14];
        trail->startSpline.AddPoint(startPos, (int)trail->pointLifetimeMs);

        const SCompoundMatrix& endWorld = reinterpret_cast<const SCompoundMatrix*>(trail->endSocket->m_pPose)[1];
        Vector3 endPos;
        endPos.x = endWorld.m[12];
        endPos.y = endWorld.m[13];
        endPos.z = endWorld.m[14];
        trail->endSpline.AddPoint(endPos, (int)trail->pointLifetimeMs);   // (its eax result is not modelled)
    }
    else if (trail->startSpline.pointCount == 0)
    {
        m_trailEnabled[channel] = 0;
        return RefreshAfterimageFlag();
    }

    int count = (int)trail->startSpline.pointCount;
    int used = count;
    if (count > 20)
    {
        used = 20;
    }
    else if (count <= 1)
    {
        trail->primitiveCount = 0;
        return result;
    }

    BYTE* vb = reinterpret_cast<BYTE*>(trail->vertices);
    int stride = (trail->flags & 1) ? 28 : 20;
    int subdivPlus1 = trail->subdivisions + 1;
    int segments = used - 1;
    int segVerts = subdivPlus1 * segments;
    float denom = (float)(segVerts + 1);
    trail->primitiveCount = 2 * (segVerts + 1) - 2;

    if (segments > 0)
    {
        int pair = 0;
        int outerIndex = count - 1;
        for (int seg = 0; seg < segments; ++seg)
        {
            EmitTrailVertexPair(vb, stride, pair,
                                &trail->startSpline, 0.0f, outerIndex,
                                &trail->endSpline, 0.0f, outerIndex,
                                (float)pair / denom);
            for (int j = 0; j < trail->subdivisions; ++j)
            {
                float t = 1.0f - ((float)j + 1.0f) / (float)subdivPlus1;
                int innerPair = pair + 1 + j;
                EmitTrailVertexPair(vb, stride, innerPair,
                                    &trail->startSpline, t, outerIndex - 1,
                                    &trail->endSpline, t, outerIndex - 1,
                                    (float)innerPair / denom);
            }
            pair += subdivPlus1;
            --outerIndex;
        }
    }

    // Final endpoint pair (u = 1).
    int finalIndex = count - used;
    BYTE* finalStart = vb + stride * (2 * segVerts);
    BYTE* finalEnd = vb + stride * (2 * segVerts + 1);
    const float* fa = trail->startSpline.Evaluate(0.0f, finalIndex);
    *reinterpret_cast<float*>(finalStart + 0x0) = fa[0];
    *reinterpret_cast<float*>(finalStart + 0x4) = fa[1];
    *reinterpret_cast<float*>(finalStart + 0x8) = fa[2];
    const float* fb = trail->endSpline.Evaluate(0.0f, finalIndex);
    *reinterpret_cast<float*>(finalEnd + 0x0) = fb[0];
    *reinterpret_cast<float*>(finalEnd + 0x4) = fb[1];
    *reinterpret_cast<float*>(finalEnd + 0x8) = fb[2];
    result = *reinterpret_cast<const unsigned int*>(&fb[2]);
    *reinterpret_cast<float*>(finalStart + 0xC) = 1.0f;
    *reinterpret_cast<float*>(finalEnd + 0xC) = 1.0f;
    return result;
}

// 0xC331F0 (nonvirtual). Update both enabled trail channels.
unsigned int CCompoundObj::UpdateAfterimages(unsigned int dt)
{
    unsigned int result = 0;   // undefined in the original when neither channel is enabled
    for (int channel = 0; channel < 2; ++channel)
    {
        if (m_trailEnabled[channel])
            result = UpdateAfterimageChannel((unsigned int)channel, dt);
    }
    return result;
}

// ==================================================================================================
// Archive (uses the real CJArchiveFm / IFileManager; buffer machinery collapses into its operations)
// ==================================================================================================

// slot 76 (0xC2FA70). Seek to the name and resource sections, read the object name, then read, resolve
// (cache or load) and AddResource each resource path; refresh on success, Clear on any failure.
int CCompoundObj::LoadCompoundArchive(void* archivePtr, int lod, const void* headerPtr)
{
    CJArchiveFm* archive = reinterpret_cast<CJArchiveFm*>(archivePtr);
    const SCompoundFileHeader* header = reinterpret_cast<const SCompoundFileHeader*>(headerPtr);

    int success = 1;

    // Object-name section.
    archive->Flush();
    archive->m_pFileManager->Seek(archive->m_hFile, (LONG)header->nameOffset, FILE_BEGIN);
    archive->ReadString(m_name);

    // Resource section: count, then each path.
    archive->Flush();
    archive->m_pFileManager->Seek(archive->m_hFile, (LONG)header->resourceOffset, FILE_BEGIN);
    DWORD resourceCount;
    archive->ReadValue(resourceCount);

    if ((int)resourceCount <= 0)
    {
        RefreshGeometryAndAnimation();
        return success;
    }

    for (DWORD loaded = 0; ; )
    {
        LString name;
        void* cacheAux = NULL;
        archive->ReadString(name);

        // The inlined AcquireResObject template of ResourceMgr.h (packed type -1).
        CResourceMgr* pResourceMgr = g_GlobalObj.GetResourceManager();
        IResObject* pFound = pResourceMgr->FindResObject(-1, name);
        if (!pFound)
        {
            pFound = pResourceMgr->LoadResObject(0xFFFFFFFF, name, &cacheAux);
            if (!pFound)
            {
                if (!BSAssertDialog(125,
                        "d:\\project\\silkroadonline\\tools & plugins\\simpleviewer\\objengine\\ResourceMgr.h",
                        "%s Loading Failed.", name.c_str()))
                    __debugbreak();
                Clear();
                return 0;
            }
        }
        CResObject* resource = static_cast<CResObject*>(pFound);
        ++resource->m_nCacheRefCount;     // 0xBE7C50
        if (AddResource(resource, lod, 0) < 0)
        {
            success = 0;
            Clear();
            return 0;
        }
        if (++loaded >= resourceCount)
        {
            RefreshGeometryAndAnimation();
            return success;
        }
    }
}

// slot 77 (0xC2CBB0). Reserve the 40-byte header, write the general info, object name, resource count
// and each resource archive path, then patch the header at the start and restore the end position.
int CCompoundObj::SaveCompoundArchive(void* archivePtr)
{
    CJArchiveFm* archive = reinterpret_cast<CJArchiveFm*>(archivePtr);

    SCompoundFileHeader header;
    memcpy(header.szSignature, "JMXVCPD 0101", 12);
    memset(&header.field14, 0, 20);   // the two section offsets are patched below

    // Reserve the 40-byte header.
    archive->Flush();
    archive->m_pFileManager->Seek(archive->m_hFile, 40, FILE_BEGIN);

    // General-info section (the embedded ObjGeneralInfo's virtual writer, vtable slot 0).
    m_generalInfo.Write(archive);

    // Object-name section.
    archive->Flush();
    header.nameOffset = archive->m_pFileManager->Seek(archive->m_hFile, 0, FILE_CURRENT);
    {
        const char* name = m_name.c_str();
        DWORD nameLen = (DWORD)_mbstrlen(name);
        archive->Write(reinterpret_cast<const char*>(&nameLen), 4);
        archive->Write(name, nameLen);
    }

    // Resource section: count, then each resource's archive path (at resource+0x258).
    archive->Flush();
    header.resourceOffset = archive->m_pFileManager->Seek(archive->m_hFile, 0, FILE_CURRENT);
    DWORD resourceCount = (DWORD)m_resources.size();
    archive->WriteValue(resourceCount);

    for (LMap<DWORD, CResObject*>::Type::iterator it = m_resources.begin(); it != m_resources.end(); ++it)
    {
        LString path;
        path.assign(it->second->m_strCacheKey, 0, (size_t)-1);
        const char* p = path.c_str();
        // BUG(CL-save-mbstrlen): writes _mbstrlen (character) count but that many BYTES.
        DWORD pathLen = (DWORD)_mbstrlen(p);
        archive->Write(reinterpret_cast<const char*>(&pathLen), 4);
        archive->Write(p, pathLen);
    }

    // Flush the buffer, capture the end, patch the header at the start, restore the end.
    archive->Flush();
    DWORD endPos = archive->m_pFileManager->Seek(archive->m_hFile, 0, FILE_CURRENT);
    archive->Flush();
    archive->m_pFileManager->Seek(archive->m_hFile, 0, FILE_BEGIN);
    WriteCompoundFileHeader(*archive, header);
    archive->Flush();
    archive->m_pFileManager->Seek(archive->m_hFile, (LONG)endPos, FILE_BEGIN);
    return 1;
}

// 0xC27FD0 (a loader-local free function of CompoundObj.cpp; the shared steps are ReadJmxvFileHeader):
// the .cpd header, "CPD " version "0101".
BOOL ReadAndValidateCompoundHeader(CJArchiveFm& ar, SCompoundFileHeader& header)
{
    static const SJmxvHeaderCheck s_check =
    {
        0x43504420, 0x30313031,     // "CPD ", "0101"
        "D:\\Project\\SilkroadOnline\\TOOLS & PLUGINS\\SimpleViewer\\objengine\\CompoundObj.cpp",
        2282, "\"%s\" Compound File Error.",
        2290, "\"%s\" Compound File Error.",
        // "\"%s\" File Version Error. [current version: %d - data file version: %d]" (CP949)
        2296, "\"%s\" File Version Error. [\xC7\xF6\xC0\xE7 \xB9\xF6\xC0\xFC: %d - Data \xC8\xAD\xC0\xCF \xB9\xF6\xC0\xFC: %d]",
    };
    return ReadJmxvFileHeader(ar, header, s_check);
}

// 0xC28930
CJArchiveFm& WriteCompoundFileHeader(CJArchiveFm& ar, const SCompoundFileHeader& header)
{
    ar.Write(header.szSignature, sizeof(header.szSignature));
    ar.WriteValue(header.nameOffset);
    ar.WriteValue(header.resourceOffset);
    for (int i = 0; i < 5; ++i)
        ar.WriteValue(header.field14[i]);
    return ar;
}

// 0x9F74C0
void SCompoundBounds::Expand(const SCompoundVec3& pt)
{
    if (pt.x < min.x) min.x = pt.x;
    if (pt.y < min.y) min.y = pt.y;
    if (pt.z < min.z) min.z = pt.z;
    if (pt.x > max.x) max.x = pt.x;
    if (pt.y > max.y) max.y = pt.y;
    if (pt.z > max.z) max.z = pt.z;
}

// 0x9FC580
bool SCompoundBounds::IntersectsSegment(const D3DXVECTOR3* pA, const D3DXVECTOR3* pB) const
{
    // Both ends beyond the same face: no contact.
    if ( (pA->x < min.x && pB->x < min.x) || (pA->y < min.y && pB->y < min.y) || (pA->z < min.z && pB->z < min.z) )
        return false;
    if ( (pA->x > max.x && pB->x > max.x) || (pA->y > max.y && pB->y > max.y) || (pA->z > max.z && pB->z > max.z) )
        return false;
    // An end inside the box.
    if ( pA->x >= min.x && max.x >= pA->x && pA->y >= min.y && max.y >= pA->y && pA->z >= min.z && max.z >= pA->z )
        return true;
    if ( pB->x >= min.x && max.x >= pB->x && pB->y >= min.y && max.y >= pB->y && pB->z >= min.z && max.z >= pB->z )
        return true;

    // The 12 face triangles over the 8 corners (cXYZ: 0 the min, 1 the max of that axis).
    const Vector3 c000 = { min.x, min.y, min.z };
    const Vector3 c111 = { max.x, max.y, max.z };
    const Vector3 c011 = { min.x, max.y, max.z };
    const Vector3 c110 = { max.x, max.y, min.z };
    const Vector3 c010 = { min.x, max.y, min.z };
    const Vector3 c001 = { min.x, min.y, max.z };
    const Vector3 c101 = { max.x, min.y, max.z };
    const Vector3 c100 = { max.x, min.y, min.z };
    const Vector3* const apFaces[12][3] =
    {
        { &c011, &c111, &c110 }, { &c011, &c110, &c010 },
        { &c110, &c111, &c101 }, { &c110, &c101, &c100 },
        { &c010, &c110, &c100 }, { &c010, &c100, &c000 },
        { &c011, &c010, &c000 }, { &c011, &c000, &c001 },
        { &c111, &c011, &c001 }, { &c111, &c001, &c101 },
        { &c000, &c100, &c101 }, { &c000, &c101, &c001 },
    };
    const Vector3* pEnd   = reinterpret_cast<const Vector3*>(pA);
    const Vector3* pStart = reinterpret_cast<const Vector3*>(pB);
    NavTriangle triangle;
    Vector3     vHit;
    for ( int i = 0; i < 12; ++i )
    {
        triangle.SetCorners(apFaces[i][0], apFaces[i][1], apFaces[i][2]);   // 0x45C3D0
        if ( triangle.IntersectSegment(&vHit, pEnd, pStart) )              // 0x45C750
            return true;
    }
    return false;
}

// 0xC26A40
void SCompoundBounds::Merge(const SCompoundBounds& src)
{
    if (src.min.x < min.x) min.x = src.min.x;
    if (src.min.y < min.y) min.y = src.min.y;
    if (src.min.z < min.z) min.z = src.min.z;
    if (src.max.x > max.x) max.x = src.max.x;
    if (src.max.y > max.y) max.y = src.max.y;
    if (src.max.z > max.z) max.z = src.max.z;
}
