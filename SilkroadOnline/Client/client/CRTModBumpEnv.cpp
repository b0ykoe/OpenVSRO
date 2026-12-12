#include "CRTModBumpEnv.h"
#include "CPrimTexture.h"
#include "SBumpTexture.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device

extern "C" void __cdecl _invalid_parameter_noinfo(void);   // CRT: _SECURE_SCL range-check trap

// Module globals (addresses in comments; named, not raw g_dword_).
extern int g_renderPassCounter_11143BC;    // 0x11143BC  running stage-token allocation counter

// A pooled pointer-vector image ({proxy, first, last}); used by VectorAt's range check.
struct CheckedVec
{
    void* proxy;    // +0x00
    char* first;    // +0x04
    char* last;     // +0x08
};

// The animated mesh/material subobject m_field04 points to. Only the fields the passes touch are modeled.
struct BumpMeshView
{
    void*      _vftable;        // +0x00
    BYTE       _r04[0x10];
    int        id;              // +0x14  matched against the render-pass id
    BYTE       _r18[0x0C];
    int        textureHandle;   // +0x24  resolved to a stage index
    int        field28;         // +0x28  stage-11 argument for the second token
    int        applySelector;   // +0x2C  picks m_pApply[0|1]
    int        colorFactor;     // +0x30  factor written by the apply callbacks
    int        bump34;          // +0x34  bump stage args (types 7..10)
    int        bump38;          // +0x38
    int        bump3C;          // +0x3C
    int        bump40;          // +0x40
    BYTE       _r44[0x08];
    CheckedVec vec4C;           // +0x4C  per-id binding vector, indexed by the render id
};
C_ASSERT(offsetof(BumpMeshView, id) == 0x14);
C_ASSERT(offsetof(BumpMeshView, textureHandle) == 0x24);
C_ASSERT(offsetof(BumpMeshView, bump34) == 0x34);
C_ASSERT(offsetof(BumpMeshView, vec4C) == 0x4C);

// The bump texture's runtime (CPrimTexture::m_runtime): slot 2 resolves the bump texture stage.
struct BumpBindingVtbl
{
    void* _slot0;
    void* _slot1;
    int (__thiscall* ResolveBumpStage)(void* self, int param);   // slot 2 (+0x08)
};
struct BumpBindingObj
{
    BumpBindingVtbl* vtbl;    // +0x00
};

// 0xC83E20
CRTModBumpEnv::CRTModBumpEnv()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModBumpEnv vftable.
    m_stage0 = 1;
    m_stage1 = 2;
    m_pApply[0] = &CRTModBumpEnv::ApplyBumpPass0;
    m_pApply[1] = &CRTModBumpEnv::ApplyBumpPass1;
    m_field18   = 4;    // mod-type id
}

// 0xC83AC0 (real dtor; scalar-deleting thunk 0xC83AE0 is compiler-generated).
CRTModBumpEnv::~CRTModBumpEnv() {}

// 0xC83C30 (vslot 4)
int CRTModBumpEnv::Reserved04(int id, int param2, int* /*pStateFlags*/)
{
    int result = MeetsContextThreshold();
    if (!result || !g_GlobalObj.IsBumpMappingEnabled())
        return result;

    const BumpMeshView* pMesh = reinterpret_cast<const BumpMeshView*>(m_field04);
    if (pMesh->id != id)
        return result;

    m_stage0 = ++g_renderPassCounter_11143BC;
    m_stage1 = ++g_renderPassCounter_11143BC;

    void** ppElem = reinterpret_cast<void**>(VectorAt(const_cast<CheckedVec*>(&pMesh->vec4C), id));
    if (!*ppElem)
        return result;

    CPrimTexture* pTexture = static_cast<SBumpTexture*>(*ppElem)->pTexture;
    if (!pTexture)
        return result;

    BumpBindingObj* pBinding = reinterpret_cast<BumpBindingObj*>(&pTexture->m_runtime);
    int bumpStage = pBinding->vtbl->ResolveBumpStage(pBinding, param2);
    g_RStateMgr.SetTexture(m_stage0, reinterpret_cast<IDirect3DBaseTexture9*>(bumpStage));
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_TEXCOORDINDEX, 0);
    if (g_GlobalObj.GetBumpMapFormat() == D3DFMT_V8U8)   // 0xBC10F0
        g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_COLOROP, 22);
    else
        g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_COLOROP, 23);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_COLORARG1, 2);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_COLORARG2, 1);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_BUMPENVMAT00, pMesh->bump34);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_BUMPENVMAT01, pMesh->bump38);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_BUMPENVMAT10, pMesh->bump3C);
    g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_BUMPENVMAT11, pMesh->bump40);

    // The renderer's sphere-map environment texture (IObjRenderer slot 9).
    g_RStateMgr.SetTexture(m_stage1, g_GlobalObj.GetRenderer()->GetEnvironmentTexture(pMesh->textureHandle));   // 0xBC1030
    g_RStateMgr.SetTextureStageState(m_stage1, D3DTSS_TEXCOORDINDEX, pMesh->field28);

    return m_pApply[pMesh->applySelector](this);
}

// 0xC83BA0 (vslot 5)
int CRTModBumpEnv::Reserved05(int id, int* /*pStateFlags*/)
{
    int result = MeetsContextThreshold();
    if (result && g_GlobalObj.IsBumpMappingEnabled())
    {
        const BumpMeshView* pMesh = reinterpret_cast<const BumpMeshView*>(m_field04);
        if (pMesh->id == id)
        {
            g_RStateMgr.SetTexture(m_stage0, 0);
            g_RStateMgr.SetTexture(m_stage1, 0);
            g_RStateMgr.SetTextureStageState(m_stage1, D3DTSS_TEXCOORDINDEX, 1);
            g_RStateMgr.SetTextureStageState(m_stage0, D3DTSS_COLOROP, 1);
            g_RStateMgr.SetTextureStageState(m_stage1, D3DTSS_COLOROP, 1);
            g_renderPassCounter_11143BC -= 2;
            m_stage0 -= 2;
            m_stage1 -= 2;
            return -2;
        }
    }
    return result;
}

// 0xC83DD0: apply-states callback for material selector 0 (stored at m_pApply[0]).
int CRTModBumpEnv::ApplyBumpPass0(CRTModBumpEnv* self)
{
    g_RStateMgr.SetTextureStageState(self->m_stage1, D3DTSS_COLOROP, 14);
    const BumpMeshView* pMesh = reinterpret_cast<const BumpMeshView*>(self->m_field04);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, pMesh->colorFactor);
    return 0;   // the original returns what SetRenderState leaves in eax (no defined value)
}

// 0xC83B00: apply-states callback for material selector 1 (stored at m_pApply[1]): the mesh's value
// as the colour operation, texture * current as its arguments.
int CRTModBumpEnv::ApplyBumpPass1(CRTModBumpEnv* self)
{
    const BumpMeshView* pMesh = reinterpret_cast<const BumpMeshView*>(self->m_field04);
    g_RStateMgr.SetTextureStageState(self->m_stage1, D3DTSS_COLOROP, pMesh->colorFactor);
    g_RStateMgr.SetTextureStageState(self->m_stage1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(self->m_stage1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    return 0;   // the original returns the last state-cache slot address (no defined value)
}

// 0xC5AEE0
int CRTModBumpEnv::VectorAt(void* pVec, unsigned int index)
{
    const CheckedVec* v = reinterpret_cast<const CheckedVec*>(pVec);
    if (!v->first || index >= static_cast<unsigned int>((v->last - v->first) / sizeof(void*)))
        _invalid_parameter_noinfo();
    return reinterpret_cast<int>(v->first) + (int)sizeof(void*) * static_cast<int>(index);
}

// 0xC83AD0: orphan accessor, no call sites; reads a dword at +0x198 past the constructed object. Modeled
// through an offset view (see the matching note in CRTModEnvMap.cpp).
struct CRTModBumpEnvExtendedView
{
    BYTE _r00[0x198];
    int  field198;    // +0x198
};
C_ASSERT(offsetof(CRTModBumpEnvExtendedView, field198) == 0x198);

int CRTModBumpEnv::GetField198() const
{
    return reinterpret_cast<const CRTModBumpEnvExtendedView*>(this)->field198;
}
