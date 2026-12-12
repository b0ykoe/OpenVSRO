#include "CRTModMultiTexRev.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "ResourceMgr.h"   // CResourceMgr::AcquirePrimitive / ReleasePrimitiveRef
#include "CPrimTexture.h"  // the detail texture (its runtime texture)
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device
#include <string.h>

extern int g_renderPassCounter_11143BC;   // 0x11143BC  running stage-token counter



// The detail-texture mesh/material subobject m_field04 points to.
struct MultiTexRevMeshView
{
    void*   _vftable;     // +0x00
    BYTE    _r04[0x10];
    int     id;           // +0x14  matched against the render-pass id
    BYTE    _r18[0x0C];
    int     selector;     // +0x24  picks m_pApply[0|1] / m_pTeardown[0|1]
    LString name;         // +0x28  detail-texture name
    int     colorFactor;  // +0x44  D3DRS_TEXTUREFACTOR value for the apply pass
};
C_ASSERT(offsetof(MultiTexRevMeshView, id)          == 0x14);
C_ASSERT(offsetof(MultiTexRevMeshView, selector)    == 0x24);
C_ASSERT(offsetof(MultiTexRevMeshView, name)        == 0x28);
C_ASSERT(offsetof(MultiTexRevMeshView, colorFactor) == 0x44);

// 0xC83350
CRTModMultiTexRev::CRTModMultiTexRev()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModMultiTexRev vftable and constructs m_name2.
    m_stage          = 1;
    m_pDetailTexture = 0;
    m_pApply[0]      = &CRTModMultiTexRev::ApplyPass0;
    m_pApply[1]      = &CRTModMultiTexRev::ApplyPass1;
    m_pTeardown[0]   = &CRTModMultiTexRev::TeardownPass0;
    m_pTeardown[1]   = &CRTModMultiTexRev::TeardownPass1;
    m_field18        = 10;   // mod-type id
}

// 0xC831E0 (real dtor; scalar-deleting thunk 0xC83270). Releases the texture; m_name2 and CRTMod::~CRTMod
// are torn down by the compiler-generated epilogue.
CRTModMultiTexRev::~CRTModMultiTexRev()
{
    ReleaseResource();
}

// 0xC83290 (vslot 1)
int CRTModMultiTexRev::Initialize(int param0C, int context08, int param10, int param04, int param14)
{
    int result = CRTMod::Initialize(param0C, context08, param10, param04, param14);
    if (!result)
        return result;
    m_pDetailTexture = 0;
    const char* src = reinterpret_cast<const MultiTexRevMeshView*>(param04)->name.c_str();
    m_name2.assign(src, strlen(src));
    return 1;
}

// 0xC82F10
void CRTModMultiTexRev::ReleaseResource()
{
    if (m_pDetailTexture)
    {
        g_GlobalObj.GetResourceManager()->ReleasePrimitiveRef(m_pDetailTexture);
        m_pDetailTexture = 0;
    }
}

// 0xC83130
int CRTModMultiTexRev::AcquireResource()
{
    BYTE byLoadContext;     // the original's empty constructor (0xBC49B0) leaves it unset
    CPrim* pTexture = 0;
    int result = g_GlobalObj.GetResourceManager()->AcquirePrimitive(4, m_name2, &byLoadContext, &pTexture);
    m_pDetailTexture = static_cast<CPrimTexture*>(pTexture);
    return result;
}

// 0xC83160 (vslot 4)
int CRTModMultiTexRev::Reserved04(int id, int /*param2*/, int* pStateFlags)
{
    if ((*pStateFlags & 0x40000) == 0 && MeetsContextThreshold())
    {
        const MultiTexRevMeshView* mesh = reinterpret_cast<const MultiTexRevMeshView*>(m_field04);
        if (mesh->id == id)
        {
            *pStateFlags |= 0x200000u;
            m_stage = ++g_renderPassCounter_11143BC;
            if (m_pDetailTexture == 0)
                AcquireResource();
            m_pApply[mesh->selector](this);
            g_RStateMgr.SetTexture(0, m_pDetailTexture->m_runtime.GetTexture());
            *pStateFlags |= 0x80000000u;
        }
    }
    return 0;
}

// 0xC83020 (vslot 5)
int CRTModMultiTexRev::Reserved05(int id, int* pStateFlags)
{
    int result = reinterpret_cast<int>(pStateFlags);
    if ((*pStateFlags & 0x40000) == 0 && MeetsContextThreshold())
    {
        const MultiTexRevMeshView* mesh = reinterpret_cast<const MultiTexRevMeshView*>(m_field04);
        if (mesh->id == id)
        {
            g_RStateMgr.SetTexture(m_stage, 0);
            m_pTeardown[mesh->selector](this);
            result = --g_renderPassCounter_11143BC;
            m_stage = result;
        }
    }
    return result;
}

// 0xC83300
int CRTModMultiTexRev::ApplyPass0(CRTModMultiTexRev* self)
{
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLOROP, 14);
    const MultiTexRevMeshView* mesh = reinterpret_cast<const MultiTexRevMeshView*>(self->m_field04);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, mesh->colorFactor);
    return 16;
}

// 0xC82F40 (m_pApply[1]): blend the stage's texture over the current colour by its alpha; no alpha stage.
int CRTModMultiTexRev::ApplyPass1(CRTModMultiTexRev* self)
{
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLORARG2, D3DTA_CURRENT);
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    return 32;
}

// 0xC83080
int CRTModMultiTexRev::TeardownPass0(CRTModMultiTexRev* self)
{
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLOROP, 1);
    return 16;
}

// 0xC830C0
int CRTModMultiTexRev::TeardownPass1(CRTModMultiTexRev* self)
{
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_COLOROP, 1);
    g_RStateMgr.SetTextureStageState(self->m_stage, D3DTSS_ALPHAOP, 1);
    return 32;
}
