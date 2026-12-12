#pragma once

#include <windows.h>
#include <stddef.h>            // offsetof
#include "BSLib/PoolStl.h"     // LMap / LList / LVector / LString : the client's pooled STL
#include "ICompoundObj.h"      // the 67-slot abstract base (shared +0 vptr)
#include "CRTGeometry.h"       // ported: runtime-geometry node (m_geometry values, AddResource)
#include "CRTSkeleton.h"       // ported: skeleton branch-tree (m_pSkeleton)
#include "CRTModDriver.h"      // ported: named modifier-set activation (m_pModDriver)
#include "CFxModManager.h"     // ported: per-object palette registry (m_fxManager) + CRTModPalette
#include "SSplinePath.h"       // the afterimage trails' splines
#include "ObjGeneralInfo.h"     // ported: the embedded general info (m_generalInfo)

// CCompoundObj (RTTI .?AVCCompoundObj@@, vftable 0xE0D4F4, 80 slots). Direct base ICompoundObj at +0
// (shared vptr). It overrides interface slots 0..58 and 62..66 (inheriting the three
// return-0 resource slots 59..61 unchanged) and introduces 13 new slots 67..79. sizeof 0x270.
//
// The owned STL containers are the real pooled types, so the decompiler's inlined construct / insert /
// find / erase / destroy machinery (the ~45 std:: template thunks in the dump) is re-inlined by the
// compiler and never written by hand. Pooled game objects (geometry / skeleton / mixer / mod driver /
// mod palette) are built and released through the typed pool wrappers declared in the .cpp.

class CResObject;   // foreign resource descriptor (unported); only borrowed pointers are stored here
class CAniMixer;    // foreign animation mixer (unported); pool-owned, stored at +0xF8
class CRTModParticle; // the particle render modifier (m_paletteModifiers values)
class CRTAnimation; // a runtime animation of the mixer; returned by FindOrCreateAnimation
class CRTAniCyclic;
class CRTAniOneShot;
// The archive parameter of Load/SaveCompoundArchive is the ported CJArchiveFm; those two slots are
// deferred, so the signature carries it as void* here to avoid pulling the file-manager header until
// their bodies (which use the real CJArchiveFm) land.

// --------------------------------------------------------------------------------------------------
// Small POD records inside the object.
// --------------------------------------------------------------------------------------------------
struct SCompoundVec3 { float x, y, z; };
struct SCompoundVec4 { float x, y, z, w; };
struct SCompoundMatrix { float m[16]; };
struct SCompoundBounds
{
    SCompoundVec3 min, max;
    // 0x9F74C0 (index BoundingBoxExpand): grow this box to contain pt.
    void Expand(const SCompoundVec3& pt);
    // 0x9FC580 (index BoundingBoxIntersectsSegment): the segment pA .. pB touches this box: an end
    // inside it, or a crossing of one of the 12 triangles of its faces.
    bool IntersectsSegment(const D3DXVECTOR3* pA, const D3DXVECTOR3* pB) const;
    // 0xC26A40: grow this box to contain src.
    void Merge(const SCompoundBounds& src);
};
struct SCompoundMaterial { SCompoundVec4 rgba[4]; float power; };
C_ASSERT(sizeof(SCompoundVec3) == 0xC);
C_ASSERT(sizeof(SCompoundVec4) == 0x10);
C_ASSERT(sizeof(SCompoundMatrix) == 0x40);
C_ASSERT(sizeof(SCompoundBounds) == 0x18);
C_ASSERT(sizeof(SCompoundMaterial) == 0x44);

// Borrowed attachment callback (foreign; only the vptr is read here). Virtuals: +0 Poll(DWORD tick),
// +4 OnReady(), +8 Cancel(), +0x18 OnRegionShift(const D3DXVECTOR3*).
// Borrowed polymorphic interface object: vptr is its virtual table, not a second object pointer.
struct SCompoundCallbackView { void** vptr; };

// --------------------------------------------------------------------------------------------------
// Owned container element value types.
// --------------------------------------------------------------------------------------------------

// One queued animation command (0x28), copied by value into m_commands. Only the fields of the matching
// `type` variant are consumed; the queue ctor copies all 40 bytes regardless (BUG(CL-queue-copy)).
struct SCCompoundObjCommandElem
{
    DWORD        resourceFilter;   // +0x00
    DWORD        type;             // +0x04  0,1,2,3,5,6,7
    CRTGeometry* geometry;         // +0x08
    DWORD        field0C;          // +0x0C
    DWORD        field10;          // +0x10
    float        range;            // +0x14
    DWORD        rangeMode;        // +0x18
    float        blendOrWeight;    // +0x1C
    DWORD        flags;            // +0x20
    int          stopFilter;       // +0x24
};
C_ASSERT(sizeof(SCCompoundObjCommandElem) == 0x28);
C_ASSERT(offsetof(SCCompoundObjCommandElem, geometry) == 8);
C_ASSERT(offsetof(SCCompoundObjCommandElem, blendOrWeight) == 0x1C);

// One element of the sized DWORD word vector (+0x1C8). No inserter/reader in the recovered bodies.
struct SCCompoundObjWordElem { DWORD field00; };
C_ASSERT(sizeof(SCCompoundObjWordElem) == 4);

// One node-rotation record (0x20), the mapped value of m_rotations (keyed by socket address).
struct SCCompoundObjRotationElem
{
    SCompoundVec3 current;        // +0x00  initially (0,0,0)
    SCompoundVec3 target;         // +0x0C
    float         speed;          // +0x18  step = speed*dt*0.001
    BYTE          stopWhenReached;// +0x1C
    BYTE          field1D[3];     // +0x1D  padding
};
C_ASSERT(sizeof(SCCompoundObjRotationElem) == 0x20);
C_ASSERT(offsetof(SCCompoundObjRotationElem, speed) == 0x18);
C_ASSERT(offsetof(SCCompoundObjRotationElem, stopWhenReached) == 0x1C);

// One owned afterimage trail object (0xB8), lazily new(0xB8)'d by StartAfterimage.
struct SCCompoundObjAfterimageElem
{
    DWORD pointLifetimeMs;                 // +0x00
    DWORD vertexCapacity;                  // +0x04
    DWORD primitiveCount;                  // +0x08
    void* vertices;                        // +0x0C  owned raw vertex array (20/28-byte stride)
    DWORD field10;                         // +0x10
    CRTSocket* startSocket;      // +0x14
    CRTSocket* endSocket;        // +0x18
    // 0xC2C970: both splines empty (default Catmull-Rom, unbounded), flags clear; the other members
    // are set by StartAfterimage.
    SCCompoundObjAfterimageElem() : flags(0) {}

    SSplinePath startSpline;               // +0x1C  knot flag = the point's remaining lifetime (ms)
    SSplinePath endSpline;                 // +0x60
    DWORD fieldA4, fieldA8;                // +0xA4
    int   subdivisions;                    // +0xAC
    DWORD flags;                           // +0xB0  bit0 selects 28-byte vertex format
    DWORD fieldB4;                         // +0xB4
};
C_ASSERT(offsetof(SCCompoundObjAfterimageElem, startSpline) == 0x1C);
C_ASSERT(offsetof(SCCompoundObjAfterimageElem, endSpline) == 0x60);
C_ASSERT(offsetof(SCCompoundObjAfterimageElem, flags) == 0xB0);
C_ASSERT(sizeof(SCCompoundObjAfterimageElem) == 0xB8);

// --------------------------------------------------------------------------------------------------

class CCompoundObj : public ICompoundObj
{
public:
    // Lifecycle (0xC32E50 ctor / 0xC323E0 dtor; scalar-deleting thunk 0xC331D0 is compiler-generated).
    CCompoundObj();
    virtual ~CCompoundObj();

    // --- overrides of ICompoundObj interface slots (neutral signatures match the base) ---
    virtual void   QueueFilteredStopCommand(int resourceFilter, int stopFilter);          // slot 1
    virtual void   SetNormalizedLod(float normalized, int forced);                        // slot 2
    virtual void   SetTransform(const void* matrix);                                      // slot 3
    virtual void*  GetBounds();                                                           // slot 4
    virtual int    SetPackedOpacity(unsigned char opacity);                               // slot 5
    virtual void*  GetTransform();                                                        // slot 6
    virtual void   SetAttachedCallback(void* callback);                                   // slot 7
    virtual float  GetAnimationSpeed();                                                   // slot 8
    virtual void   SetAnimationSpeed(float speed);                                        // slot 9
    virtual void*  SetPosition(const void* position);                                     // slot 10
    virtual void   OnRegionShift(const D3DXVECTOR3* pOffset);                             // slot 11
    virtual void   SetYaw(float yaw);                                                     // slot 12
    virtual int    GetResourceInfoFlags();                                                // slot 13
    virtual double Update(int dt, int active, float emissionScale);                       // slot 14
    virtual int    DispatchResourceOperation(void* resource, int lod, int flags);         // slot 15
    virtual void   SetPrimaryFlag(int enable);                                            // slot 16
    virtual void*  FindNodeTransform(const LString& name);                                // slot 17
    virtual DWORD  StartMovementInterpolation(const void* start, const void* end, DWORD duration); // slot 18
    virtual void   StopMovementInterpolation();                                           // slot 19
    virtual float* GetPosition(float* out);                                               // slot 20
    virtual void   SetColorComponents(float red, float green, float blue);                // slot 21
    virtual void   SetAttachmentVisibility(int filter, int suppress);                     // slot 22
    virtual int    ActivateModSet(const LString* pName, DWORD dwValue);                   // slot 23
    virtual int    DeactivateModSet(const LString* pName);                                // slot 24
    virtual int    SetAuxiliaryValue(int value);                                          // slot 25
    virtual FogParameter* SetEmptyTypeSource(FogParameter* source);                       // slot 26
    virtual void   RefreshGeometryAndAnimation();                                         // slot 27 (DEFERRED)
    virtual int    GetAttachedOperationIndex(void* entry);                                // slot 28
    virtual int    QueueGeometryCommandTypeZero(void* geometry, float range, DWORD mode, float blend, DWORD flags); // slot 29
    virtual int    QueueGeometryCommandTypeOne(void* geometry, DWORD arg3, DWORD arg4, float blend, DWORD flags);       // slot 30
    virtual int    SetNodeRotation(const LString& name, float x, float y, float z, float speed);                   // slot 31
    virtual int    StopNodeRotation(const LString& name, int immediate);                  // slot 32
    virtual int    StartFirstAfterimage(DWORD key, DWORD lifetime, DWORD arg4, DWORD arg5, DWORD arg6, int colored);     // slot 33 (DEFERRED)
    virtual int    StartSecondAfterimage(DWORD key, DWORD lifetime, DWORD arg4, DWORD arg5, DWORD arg6, int colored);    // slot 34 (DEFERRED)
    virtual void   ClearAllAfterimagePositions();                                         // slot 35
    virtual void   ClearFirstAfterimagePosition();                                        // slot 36
    virtual void   ClearSecondAfterimagePosition();                                       // slot 37
    virtual int    AreAllGeometryBuffersReady();                                          // slot 38
    virtual BOOL   HasResourceSerializedMesh();                                          // slot 39
    virtual int    TestGeometryIntersection(int a, int b, int c);                         // slot 40
    virtual int    ApplyGeneralInfo(const void* info);                                    // slot 41 (DEFERRED)
    virtual void*  FindOrCreateAnimation(DWORD key, const LString& name, int arg4);         // slot 42 (DEFERRED)
    virtual void*  SetGeometryAnimation(DWORD key, void* primitive);                      // slot 43 (DEFERRED)
    virtual void   RebuildResourceBuffers();                                              // slot 44
    virtual void   ResetResourceAndGeometryBuffers();                                     // slot 45
    virtual void   QueueGeometryCommandTypeTwo(void* geometry, DWORD parameter);          // slot 46
    virtual void   QueueGeometryCommandTypeFive(void* geometry, DWORD parameter);         // slot 47
    virtual int    QueueWeightCommand(void* geometry, float weight);                      // slot 48
    virtual void   SetIndexedNodeWeight(unsigned int index, float weight);                // slot 49
    virtual int    ConfigureGeometryEffect(int nKey, const float* pScroll, const LString* pTexture, DWORD dwStage0ColorOp,
                                           DWORD dwStage1ColorOp, const float* pColorFrom, const float* pColorTo,
                                           DWORD dwPulsePeriod, BOOL bAlphaTest); // slot 50
    virtual int    ConfigurePaletteModifier(int arg2, int arg3, int arg4, int arg5, int arg6, float arg7, int arg8);               // slot 51 (DEFERRED)
    virtual void   ClearPaletteModifiers();                                               // slot 52
    virtual float  GetYaw();                                                              // slot 53
    virtual void   ResetAllResources();                                                   // slot 54
    virtual int    QueueResourceCommandTypeSeven(DWORD resource, void* geometry, float range, DWORD mode, float blend, DWORD flags); // slot 55
    virtual const LString* GetResourceCacheKey();                                             // slot 56
    virtual char   GetBehaviorByte();                                                     // slot 57
    virtual char   SetBehaviorByte(char value);                                           // slot 58
    virtual int    CountGeometryPrimitives();                                             // slot 62
    virtual int    CountGeometryVertices();                                               // slot 63
    virtual void   RefreshResourceAnimations();                                           // slot 64
    virtual int    QueryGeometryTransform(DWORD key, DWORD arg3, DWORD arg4, DWORD arg5);        // slot 65
    virtual int    GetAfterimageFlag();                                                   // slot 66

    // --- new CCompoundObj slots 67..79 ---
    virtual int           AddResource(CResObject* resource, int lod, int flags);          // slot 67
    virtual void*         GetGeometryStorage();                                           // slot 68
    virtual LMap<DWORD, CResObject*>::Type* GetResourceStorage();                         // slot 69
    virtual CResObject*   FindResourceByKey(DWORD key);                                   // slot 70
    virtual CResObject*   FindResourceByName(const LString& name, DWORD* outKey);         // slot 71
    virtual CRTModDriver* GetModDriver();                                                 // slot 72
    virtual void          Clear();                                                        // slot 73
    virtual int           DispatchAnimationOperation();                                   // slot 74
    virtual int           ReturnNoSpecialObject();                                        // slot 75
    virtual int           LoadCompoundArchive(void* archive, int lod, const void* header); // slot 76 (DEFERRED)
    virtual int           SaveCompoundArchive(void* archive);                             // slot 77 (DEFERRED)
    virtual int           EnsureAnimationControllers(CResObject* resource);              // slot 78
    virtual int           ReleaseEmptyAnimationControllers();                             // slot 79

    enum
    {
        // The CObjRendererVS pass flag ApplyLightingTextureState / RestoreTextureState test: stage 0 passes
        // the diffuse colour and stage 1 modulates the texture with it (2x).
        MODFLAG_TEXTURE_ON_STAGE1 = 0x00100000
    };

    // --- nonvirtual members (not in the vtable) ---
    void         AddAttachmentCallback(SCompoundCallbackView* callback); // 0xC31F80
    CRTGeometry* FindRuntimeGeometry(DWORD key);                      // 0xC1F720
    void         SetAlternateFlag(int on);                            // 0xC25410
    // The mixer commands (queued command 6 / 7 / 0 / 1; nothing without a mixer). bMovement goes to the
    // animation's +0x3C (its curve samples count as the object's movement).
    void         SetAnimationRate(CRTAnimation* pAnimation, float fRate);                        // 0xC256A0
    BOOL         PlayCyclicAnimationInState(int nState, CRTAniCyclic* pAnimation, float fWeight,
                                            DWORD dwBlendTime, float fRate, DWORD bMovement);    // 0xC256D0
    BOOL         PlayCyclicAnimation(CRTAniCyclic* pAnimation, float fWeight, DWORD dwBlendTime,
                                     float fRate, DWORD bMovement);                               // 0xC25730
    BOOL         PlayOneShotAnimation(CRTAniOneShot* pAnimation, DWORD dwFadeInTime, DWORD dwFadeOutTime,
                                      float fRate, DWORD bMovement);                             // 0xC25780
    int          InvokeAttachedCallback(int event);                   // 0xC257D0
    int          HasAnyTrailSource();                                 // 0xC25910
    unsigned int RefreshAfterimageFlag();                             // 0xC25940
    void         ClearAfterimagePosition(unsigned int channel);      // 0xC25990
    void         SetEmptyTypeParameter(int value);                    // 0xC259F0
    int          IntersectGeometry(DWORD a, DWORD b, DWORD c, DWORD d); // 0xC299A0
    void         ComputeGeometryBounds(float* outBounds);             // 0xC29E20
    void         RefreshResourceFlags();                              // 0xC29F60
    BOOL         CreateModDriver();                                   // 0xC2A060
    void         ProcessQueuedCommands();                             // 0xC2A4F0
    void         DrainAttachedCallbacks();                            // 0xC2A670
    void         ProcessAttachedCallbacks();                          // 0xC2A700
    void         UpdatePaletteModifiers(int dt);                      // 0xC2A7D0
    void         RemoveQueuedCommandsForGeometry(CRTGeometry* geometry);        // 0xC2A370
    void         RemoveQueuedCommandsByFilter(int filter, int mode);            // 0xC2A410
    void         RemoveQueuedCommandsForResource(DWORD resourceFilter, void* geometry); // 0xC29EB0
    int          CreateResourceBuffer(DWORD key, CResObject* resource, int force);       // 0xC2B050 (DEFERRED)
    int          SetResourceModifier(DWORD key, DWORD arg3, void* effect);        // 0xC2B200
    void         ResetActivePaletteModifiers();                       // 0xC2BC80
    void         SetNamedNodeWeight(const LString& name, float weight);         // 0xC2CA50
    BOOL         RemovePaletteModifier(DWORD key);                    // 0xC2FC60
    void         UpdateNodeRotations(int dt);                         // 0xC2F850 (DEFERRED)
    void         BindAfterimageEndpoints();                           // 0xC2F4C0 (DEFERRED)
    int          RemoveResource(DWORD dwKey);                                   // 0xC307F0
    // The afterimage draws (CObjRendererVS): the projected (28-byte, flags bit 0) trails with screen-space
    // second texture coordinates, then the plain (20-byte) trails with their own render states.
    void         RenderProjectedOverlays();                           // 0xC30D50
    void         RenderOverlays();                                    // 0xC30FA0
    // A fog-override model (m_emptyType bit 0): apply its fog to the device and the renderer;
    // *pFogParameter receives m_emptyParameter either way.
    void         ApplyFogState(DWORD* pFogParameter);                 // 0xC31450
    BOOL         StartAfterimage(unsigned channel, DWORD resourceKey, DWORD lifetime, DWORD arg5, DWORD arg6, DWORD arg7, int colored); // 0xC2FCF0 (DEFERRED)
    unsigned int UpdateAfterimageChannel(unsigned int channel, unsigned int dt); // 0xC328A0 (DEFERRED)
    unsigned int UpdateAfterimages(unsigned int dt);                  // 0xC331F0 (DEFERRED)
    void         UpdateMovementInterpolation(DWORD dt);               // 0xC26FF0
    // The model's own pulsing colour in the CObjRendererVS mesh passes (while m_movementEnabled; the
    // "movement" interpolates m_moveCurrent / m_moveCopy as colours). pModifierFlags: the pass's flags
    // (CObjRenderer::m_dwModifierFlags); see MODFLAG_TEXTURE_ON_STAGE1.
    void         ApplyLightingTextureState(const DWORD* pModifierFlags);  // 0xC27180
    void         RestoreTextureState(const DWORD* pModifierFlags);        // 0xC27410

public:
    // Exact object layout (sizeof 0x270). The +0 vptr is the ICompoundObj subobject.
    SCompoundMaterial    m_material;            // +0x04
    DWORD                m_flags;               // +0x48  bit0 primary, bit3 alternate, bit4 afterimage
    DWORD                m_packedColor;         // +0x4C  ctor 0xFF000000
    LString              m_name;                // +0x50
    BYTE                 m_resourceState;       // +0x6C
    BYTE                 m_pad6D[3];            // +0x6D
    DWORD                m_emptyType;           // +0x70  bit0 tracks empty source
    DWORD                m_emptyParameter;      // +0x74
    DWORD                m_nextResourceKey;     // +0x78
    float                m_lodNormalized;       // +0x7C
    int                  m_lodIndex;            // +0x80
    float                m_savedLod;            // +0x84  ctor 1
    LMap<DWORD, CResObject*>::Type   m_resources;   // +0x88
    LMap<DWORD, CRTGeometry*>::Type  m_geometry;    // +0x94
    SCompoundVec3        m_forward;             // +0xA0  ctor (0,0,-1)
    SCompoundMatrix*     m_pTransform;          // +0xAC  pooled 0x40-byte matrix
    SCompoundBounds      m_bounds;              // +0xB0  +/-1e38 empty bounds
    ObjGeneralInfo       m_generalInfo;         // +0xC8
    CRTSkeleton*         m_pSkeleton;           // +0xF4  pool-owned
    CAniMixer*           m_pMixer;              // +0xF8  pool-owned; callback at pointee+0x14
    CFxModManager        m_fxManager;           // +0xFC
    CRTModDriver*        m_pModDriver;          // +0x110 pool-owned
    BYTE                 m_byte114;             // +0x114 ctor 0
    BYTE                 m_pad115[3];           // +0x115
    DWORD                m_resourceFlags0;      // +0x118
    DWORD                m_resourceFlags1;      // +0x11C
    LString              m_animationNames[4];   // +0x120 default "default"
    SCompoundVec3*       m_pEmissionDirection;  // +0x190 optional override
    int                  m_emissionRemainder;   // +0x194 50 ms accumulator
    LList<SCompoundCallbackView*>::Type m_callbacks;       // +0x198
    LMap<DWORD, CRTModParticle*>::Type  m_paletteModifiers;// +0x1A4 the per-resource particle modifiers (pool 0x11149E8)
    float                m_animationSpeed;      // +0x1B0 ctor 1
    float                m_yaw;                 // +0x1B4
    BYTE                 m_behaviorByte;        // +0x1B8 ctor 1
    BYTE                 m_pad1B9[3];           // +0x1B9
    LList<SCCompoundObjCommandElem>::Type m_commands;      // +0x1BC
    LVector<SCCompoundObjWordElem>::Type  m_values1C8;     // +0x1C8
    BYTE                 m_trailEnabled[2];     // +0x1D8
    BYTE                 m_trailPositionActive[2];         // +0x1DA
    SCCompoundObjAfterimageElem* m_pTrails[2];  // +0x1DC lazy new(0xB8)
    DWORD                m_auxiliaryValue;      // +0x1E4
    FogParameter*        m_pEmptyTypeSource;    // +0x1E8 the fog of a fog-override model (m_emptyType bit 0)
    BYTE                 m_movementEnabled;     // +0x1EC
    BYTE                 m_pad1ED[3];           // +0x1ED
    DWORD                m_field1F0;            // +0x1F0
    SCompoundVec4        m_moveCurrent;         // +0x1F4 w ctor 1
    SCompoundVec4        m_moveCopy;            // +0x204
    float                m_auxFloats[8];        // +0x214
    float                m_auxScalar;           // +0x234 ctor 1
    SCompoundVec3        m_moveStart;           // +0x238
    SCompoundVec3        m_moveEnd;             // +0x244
    DWORD                m_moveDuration;        // +0x250
    DWORD                m_moveElapsed;         // +0x254
    BYTE                 m_moveForward;         // +0x258
    BYTE                 m_pad259[3];           // +0x259
    DWORD                m_dwSavedStage1ColorOp; // +0x25C ApplyLightingTextureState's saved stage-1 D3DTSS_COLOROP
    DWORD                m_dwLightmapColorOp;   // +0x260 ctor 5 (D3DTOP_MODULATE2X): the lightmap stage's colour op
    LMap<DWORD, SCCompoundObjRotationElem>::Type m_rotations; // +0x264
};

C_ASSERT(offsetof(CCompoundObj, m_material)        == 0x004);
C_ASSERT(offsetof(CCompoundObj, m_flags)           == 0x048);
C_ASSERT(offsetof(CCompoundObj, m_packedColor)     == 0x04C);
C_ASSERT(offsetof(CCompoundObj, m_name)            == 0x050);
C_ASSERT(offsetof(CCompoundObj, m_resourceState)   == 0x06C);
C_ASSERT(offsetof(CCompoundObj, m_emptyType)       == 0x070);
C_ASSERT(offsetof(CCompoundObj, m_nextResourceKey) == 0x078);
C_ASSERT(offsetof(CCompoundObj, m_savedLod)        == 0x084);
C_ASSERT(offsetof(CCompoundObj, m_resources)       == 0x088);
C_ASSERT(offsetof(CCompoundObj, m_geometry)        == 0x094);
C_ASSERT(offsetof(CCompoundObj, m_forward)         == 0x0A0);
C_ASSERT(offsetof(CCompoundObj, m_pTransform)      == 0x0AC);
C_ASSERT(offsetof(CCompoundObj, m_bounds)          == 0x0B0);
C_ASSERT(offsetof(CCompoundObj, m_generalInfo)     == 0x0C8);
C_ASSERT(offsetof(CCompoundObj, m_pSkeleton)       == 0x0F4);
C_ASSERT(offsetof(CCompoundObj, m_pMixer)          == 0x0F8);
C_ASSERT(offsetof(CCompoundObj, m_fxManager)       == 0x0FC);
C_ASSERT(offsetof(CCompoundObj, m_pModDriver)      == 0x110);
C_ASSERT(offsetof(CCompoundObj, m_resourceFlags0)  == 0x118);
C_ASSERT(offsetof(CCompoundObj, m_animationNames)  == 0x120);
C_ASSERT(offsetof(CCompoundObj, m_pEmissionDirection) == 0x190);
C_ASSERT(offsetof(CCompoundObj, m_callbacks)       == 0x198);
C_ASSERT(offsetof(CCompoundObj, m_paletteModifiers) == 0x1A4);
C_ASSERT(offsetof(CCompoundObj, m_animationSpeed)  == 0x1B0);
C_ASSERT(offsetof(CCompoundObj, m_behaviorByte)    == 0x1B8);
C_ASSERT(offsetof(CCompoundObj, m_commands)        == 0x1BC);
C_ASSERT(offsetof(CCompoundObj, m_values1C8)       == 0x1C8);
C_ASSERT(offsetof(CCompoundObj, m_trailEnabled)    == 0x1D8);
C_ASSERT(offsetof(CCompoundObj, m_pTrails)         == 0x1DC);
C_ASSERT(offsetof(CCompoundObj, m_auxiliaryValue)  == 0x1E4);
C_ASSERT(offsetof(CCompoundObj, m_movementEnabled) == 0x1EC);
C_ASSERT(offsetof(CCompoundObj, m_moveCurrent)     == 0x1F4);
C_ASSERT(offsetof(CCompoundObj, m_moveCopy)        == 0x204);
C_ASSERT(offsetof(CCompoundObj, m_auxFloats)       == 0x214);
C_ASSERT(offsetof(CCompoundObj, m_auxScalar)       == 0x234);
C_ASSERT(offsetof(CCompoundObj, m_moveStart)       == 0x238);
C_ASSERT(offsetof(CCompoundObj, m_moveEnd)         == 0x244);
C_ASSERT(offsetof(CCompoundObj, m_moveDuration)    == 0x250);
C_ASSERT(offsetof(CCompoundObj, m_dwSavedStage1ColorOp)        == 0x25C);
C_ASSERT(offsetof(CCompoundObj, m_dwLightmapColorOp)        == 0x260);
C_ASSERT(offsetof(CCompoundObj, m_rotations)       == 0x264);
C_ASSERT(sizeof(CCompoundObj) == 0x270);

// The registry of every live compound object (0x111414C; CCompoundObj.cpp).
extern LSet<CCompoundObj*>::Type g_liveCompounds;

C_ASSERT((sizeof(LMap<DWORD, CResObject*>::Type) == 0xC));
C_ASSERT((sizeof(LMap<DWORD, CRTGeometry*>::Type) == 0xC));
C_ASSERT((sizeof(LMap<DWORD, CRTModParticle*>::Type) == 0xC));
C_ASSERT(sizeof(LList<SCompoundCallbackView*>::Type) == 0xC);
C_ASSERT(sizeof(LList<SCCompoundObjCommandElem>::Type) == 0xC);
C_ASSERT(sizeof(LVector<SCCompoundObjWordElem>::Type) == 0x10);
C_ASSERT((sizeof(LMap<DWORD, SCCompoundObjRotationElem>::Type) == 0xC));
