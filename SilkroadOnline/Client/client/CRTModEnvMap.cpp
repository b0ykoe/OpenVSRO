#include "CRTModEnvMap.h"
#include "CCompoundObj.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device

// The render-context fields this modifier reads: the detail level (+0x194, 0x1113144) switches its
// passes on. With no colour source the texture factor is the object light colour (CGlobalObj +0x1E0, 0x1113190).

// The animated mesh/material subobject m_field04 points to. Only the fields the passes touch are modeled.
struct EnvMapMeshView
{
    void* _vftable;        // +0x00
    BYTE  _r04[0x10];
    int   id;              // +0x14  matched against the render-pass id
    BYTE  _r18[0x04];
    BYTE  flags1C;         // +0x1C  bit0 selects direct vs. callback path, bit1 enables alpha states
    BYTE  _r1D[0x07];
    int   textureHandle;   // +0x24  (-1 => no texture-factor source)
    BYTE  _r28[0x04];
    int   applySelector;   // +0x2C  picks m_pApply[0|1]
    int   colorFactor;     // +0x30  packed ARGB / factor written to the stages
};
C_ASSERT(offsetof(EnvMapMeshView, id) == 0x14);
C_ASSERT(offsetof(EnvMapMeshView, flags1C) == 0x1C);
C_ASSERT(offsetof(EnvMapMeshView, textureHandle) == 0x24);
C_ASSERT(offsetof(EnvMapMeshView, applySelector) == 0x2C);
C_ASSERT(offsetof(EnvMapMeshView, colorFactor) == 0x30);

// The context object m_context08 points to (the same object whose +0x7C compareValue the base tests).
struct EnvMapColorSourceView
{
    BYTE  _r00[0x14];
    float f14;    // +0x14
    float f18;    // +0x18  (alpha)
};
// (the CCompoundObj: m_packedColor has to be 0xFF000000, m_auxiliaryValue is the colour source or null)

// 0xC83A90
CRTModEnvMap::CRTModEnvMap()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModEnvMap vftable.
    m_pApply[0] = &CRTModEnvMap::ApplyPass0;
    m_pApply[1] = &CRTModEnvMap::ApplyPass1;
    m_field18   = 3;    // mod-type id
    m_passToken = 1;
}

// 0xC833A0 (real dtor; scalar-deleting thunk 0xC833D0 is compiler-generated).
CRTModEnvMap::~CRTModEnvMap() {}

// 0xC83690 (vslot 4)
int CRTModEnvMap::Reserved04(int id, int /*param2*/, int* pStateFlags)
{
    int result = *pStateFlags;
    if ((result & 0x10000) != 0)
        return result;

    *pStateFlags = result | 0x60000000;

    const EnvMapMeshView* pMesh = reinterpret_cast<const EnvMapMeshView*>(m_field04);
    if ((pMesh->flags1C & 2) != 0)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, 1);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAFUNC, 7);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAREF, 1);
    }
    else
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
    }

    result = MeetsContextThreshold();
    if (!result)
        return result;
    if (!g_GlobalObj.GetDetailLevel())
        return result;

    const CCompoundObj* pCtx = reinterpret_cast<const CCompoundObj*>(m_context08);
    result = static_cast<int>(m_context08);   // original leaves the context pointer in the result register
    if (pCtx->m_packedColor != 0xFF000000 || pMesh->id != id)
        return result;

    *pStateFlags |= 0x1000000;
    bool directPath = (pMesh->flags1C & 1) == 0;
    m_passToken = 0;
    if (directPath)
    {
        *pStateFlags |= 0x90000000;
        m_pApply[pMesh->applySelector](this);
    }
    else
    {
        *pStateFlags |= 0x80000000;
        const EnvMapColorSourceView* pColor = reinterpret_cast<const EnvMapColorSourceView*>(pCtx->m_auxiliaryValue);
        if (pColor)
        {
            // Pack the float color source into the 0xFFrrggbb texture factor exactly as the original x87
            // code does (alpha forced to 0xFF via the | 0xFFFFFF00 term).
            int alpha = static_cast<int>(pColor->f18 * 255.0);
            int packed = static_cast<unsigned char>(alpha)
                       | (((static_cast<unsigned char>(alpha)
                          | ((static_cast<int>(255.0 * pColor->f14) | 0xFFFFFF00) << 8)) << 8));
            g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, packed);
        }
        else
        {
            g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, g_GlobalObj.GetObjectLightColor());
        }
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, 4);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, 2);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, 3);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, 2);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, 2);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, 18);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, 2);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, 1);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, 2);
        g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, 2);
        g_RStateMgr.SetTexture(2, 0);
        g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, 5);
        g_RStateMgr.SetTextureStageState(2, D3DTSS_COLORARG1, 0);
        g_RStateMgr.SetTextureStageState(2, D3DTSS_COLORARG2, 1);
    }

    if (pMesh->textureHandle == -1)
        return g_RStateMgr.SetTexture(m_passToken, 0);

    // The renderer's sphere-map environment texture (IObjRenderer slot 9).
    return g_RStateMgr.SetTexture(m_passToken, g_GlobalObj.GetRenderer()->GetEnvironmentTexture(pMesh->textureHandle));   // 0xBC1030
}

// 0xC83910 (vslot 5)
int CRTModEnvMap::Reserved05(int id, int* pStateFlags)
{
    int result = reinterpret_cast<int>(pStateFlags);
    if ((*pStateFlags & 0x10000) != 0)
        return result;

    const EnvMapMeshView* pMesh = reinterpret_cast<const EnvMapMeshView*>(m_field04);
    if ((pMesh->flags1C & 2) != 0)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAREF, 128);
    }

    result = MeetsContextThreshold();
    if (result && g_GlobalObj.GetDetailLevel()
        && reinterpret_cast<const CCompoundObj*>(m_context08)->m_packedColor == 0xFF000000)
    {
        result = static_cast<int>(m_field04);
        if (pMesh->id == id)
        {
            g_RStateMgr.SetTexture(0, 0);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, 1);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, 2);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, 1);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, 1);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, 2);
            g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG2, 1);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, 5);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, 2);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, 0);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, 2);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, 2);
            g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, 0);
            g_RStateMgr.SetTextureStageState(2, D3DTSS_COLOROP, 1);
            return g_RStateMgr.SetTexture(1, 0);
        }
    }
    return result;
}

// 0xC83520: apply-states callback for material selector 0 (stored at m_pApply[0]).
void CRTModEnvMap::ApplyPass0(CRTModEnvMap* self)
{
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, 18);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, 2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, 3);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, 1);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, 7);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, 2);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, 1);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, 2);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, 2);
    const EnvMapMeshView* pMesh = reinterpret_cast<const EnvMapMeshView*>(self->m_field04);
    g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, pMesh->colorFactor);
}

// 0xC833F0: apply-states callback for material selector 1 (stored at m_pApply[1]).
void CRTModEnvMap::ApplyPass1(CRTModEnvMap* self)
{
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, 2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, 2);
    g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, 1);
    const EnvMapMeshView* pMesh = reinterpret_cast<const EnvMapMeshView*>(self->m_field04);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLOROP, pMesh->colorFactor);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG1, 2);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_COLORARG2, 1);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAOP, 2);
    g_RStateMgr.SetTextureStageState(1, D3DTSS_ALPHAARG1, 2);
}

// 0xC833B0 / 0xC833C0: orphan accessors with no call sites. They read dwords at +0x194 and +0x1E0, far
// past the end of the object the constructor builds (it only fills to +0x48). The real owner/size that
// makes those offsets valid is unresolved, so model them through an offset view instead of inflating the
// class; faithful to the single `mov eax,[ecx+offset]; retn` each compiles to.
struct CRTModEnvMapExtendedView
{
    BYTE _r00[0x194];
    int  field194;    // +0x194
    BYTE _r198[0x1E0 - 0x198];
    int  field1E0;    // +0x1E0
};
C_ASSERT(offsetof(CRTModEnvMapExtendedView, field194) == 0x194);
C_ASSERT(offsetof(CRTModEnvMapExtendedView, field1E0) == 0x1E0);

int CRTModEnvMap::GetField194() const
{
    return reinterpret_cast<const CRTModEnvMapExtendedView*>(this)->field194;
}

int CRTModEnvMap::GetField1E0() const
{
    return reinterpret_cast<const CRTModEnvMapExtendedView*>(this)->field1E0;
}
