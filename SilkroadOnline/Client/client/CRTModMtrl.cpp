#include "CRTModMtrl.h"
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device
#include "CCompoundObj.h" // the context model: its runtime geometries (slot 68 GetGeometryStorage)
#include "CRTGeometry.h"  // a runtime geometry's material batches
#include <string.h>

// The context object m_context08 points to (the CCompoundObj the modifier animates). Reserved04 reads a
// "lighting disabled" byte at +0x1EC.

// The colour block Initialize copies from a batch: diffuse, ambient, specular, emissive (16 floats),
// then the specular power.
C_ASSERT(offsetof(SCRTGeometryBatchElem, field44)  == offsetof(SCRTGeometryBatchElem, diffuse) + 0x10);
C_ASSERT(offsetof(SCRTGeometryBatchElem, specular) == offsetof(SCRTGeometryBatchElem, diffuse) + 0x20);
C_ASSERT(offsetof(SCRTGeometryBatchElem, field64)  == offsetof(SCRTGeometryBatchElem, diffuse) + 0x30);

// The mesh's colour / specular-power keyframe records.
struct ColorKey { unsigned key; float c1, c2, c3, c4; };   // 0x14 stride
struct PowerKey { unsigned key; float value; };            // 0x08 stride

// The animated material mesh subobject m_field04 points to.
struct MtrlMeshView
{
    void* _vftable;        // +0x00
    BYTE  _r04[0x10];
    int   id;                 // +0x14  matched against the render-pass id
    BYTE  _r18[0x0C];
    int   period;             // +0x24  frame-advance period
    int   flags;              // +0x28  bit0/1 colour target, bit2 two-sided
    int   advanceMode;        // +0x2C  picks m_pAdvance[0..2]
    const void* _colorProxy;  // +0x30  colour keyframe vector proxy
    const ColorKey* colorKeyFirst;  // +0x34
    const ColorKey* colorKeyLast;   // +0x38
    const void* _colorEnd;    // +0x3C  colour vector end-cap
    const void* _powerProxy;  // +0x40  power vector proxy
    const PowerKey* powerKeyFirst;  // +0x44
    const PowerKey* powerKeyLast;   // +0x48
    const void* _powerEnd;    // +0x4C
    int   lightingEnable;     // +0x50
    int   fogBlock;           // +0x54
    int   blendEnable;        // +0x58
    int   alphaAnimEnable;    // +0x5C
    BYTE  state19;            // +0x60
    BYTE  state20;            // +0x61
    BYTE  stageArg[6];        // +0x62..+0x67
    BYTE  state24;            // +0x68
    BYTE  state25;            // +0x69
    BYTE  minAlpha;           // +0x6A
    BYTE  maxAlpha;           // +0x6B
    float alphaSpeed;         // +0x6C
    int   zwriteMode;         // +0x70
};
C_ASSERT(offsetof(MtrlMeshView, period)        == 0x24);
C_ASSERT(offsetof(MtrlMeshView, flags)         == 0x28);
C_ASSERT(offsetof(MtrlMeshView, colorKeyFirst) == 0x34);
C_ASSERT(offsetof(MtrlMeshView, powerKeyFirst) == 0x44);
C_ASSERT(offsetof(MtrlMeshView, lightingEnable)== 0x50);
C_ASSERT(offsetof(MtrlMeshView, state19)       == 0x60);
C_ASSERT(offsetof(MtrlMeshView, alphaSpeed)    == 0x6C);
C_ASSERT(offsetof(MtrlMeshView, zwriteMode)    == 0x70);

// Output material block written by the render pass.
struct MtrlMaterialOut
{
    float diffuse[4];    // +0x00
    float ambient[4];    // +0x10  (copy of diffuse when the mesh asks for it)
    float specular[4];   // +0x20
    BYTE  _r30[0x10];
    float power;         // +0x40
};
C_ASSERT(offsetof(MtrlMaterialOut, power) == 0x40);

// 0xC81CB0
CRTModMtrl::CRTModMtrl()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModMtrl vftable.
    m_frameMode   = 1;
    m_phase       = 0;
    m_flags48     = 0x205;   // 517
    m_colors[0] = 0.6f; m_colors[1] = 0.6f; m_colors[2]  = 0.6f; m_colors[3]  = 1.0f;
    m_colors[4] = 0.6f; m_colors[5] = 0.6f; m_colors[6]  = 0.6f; m_colors[7]  = 1.0f;
    m_colors[8] = 0.6f; m_colors[9] = 0.6f; m_colors[10] = 0.6f; m_colors[11] = 1.0f;
    m_colors[12] = 0.0f; m_colors[13] = 0.0f; m_colors[14] = 0.0f; m_colors[15] = 1.0f;
    m_power       = 10.0f;
    m_packedAlpha = 0;
    m_alpha       = 0.0f;
    m_alphaDir    = 1;
    m_pAdvance[0] = &CRTModMtrl::FrameAdvanceWrap;
    m_pAdvance[1] = &CRTModMtrl::FrameAdvancePingPong;
    m_pAdvance[2] = &CRTModMtrl::FrameAdvanceClamp;
}

// 0xC81A50 (real dtor; scalar-deleting thunk 0xC81D60).
CRTModMtrl::~CRTModMtrl() {}

// 0xC82590 (orphan accessor, no call sites).
char* CRTModMtrl::GetNameStorage()
{
    return reinterpret_cast<char*>(&m_name);
}

// 0xC82050 (vslot 1)
int CRTModMtrl::Initialize(int param0C, int context08, int param10, int param04, int param14)
{
    int result = CRTMod::Initialize(param0C, context08, param10, param04, param14);
    if (!result)
        return result;

    // The runtime geometry param10 of the context model (map find 0xC1F6B0).
    CCompoundObj* pModel = reinterpret_cast<CCompoundObj*>(context08);
    LMap<DWORD, CRTGeometry*>::Type* pGeometries =
        static_cast<LMap<DWORD, CRTGeometry*>::Type*>(pModel->GetGeometryStorage());
    LMap<DWORD, CRTGeometry*>::Type::iterator itGeometry = pGeometries->find((DWORD)param10);
    if (itGeometry == pGeometries->end())
        return 0;   // no geometry for this id

    const LVector<SCRTGeometryBatchElem*>::Type& batches = itGeometry->second->m_batches;
    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    DWORD dwMaterialId = (mesh->id != -1) ? (DWORD)mesh->id : 0;

    for (LVector<SCRTGeometryBatchElem*>::Type::const_iterator it = batches.begin(); it != batches.end(); ++it)
    {
        const SCRTGeometryBatchElem* pBatch = *it;
        if (pBatch->materialId == dwMaterialId || (dwMaterialId == 0 && it == batches.begin()))
        {
            m_flags48 = (int)pBatch->dwMaterialFlags;
            memcpy(m_colors, pBatch->diffuse, sizeof(m_colors));   // 16 colour floats
            m_power = pBatch->power;
        }
    }

    m_alpha = static_cast<float>(mesh->minAlpha);
    return 1;
}

// 0xC821A0 (vslot 2)
int CRTModMtrl::Reserved02(int deltaMs)
{
    int result = MeetsContextThreshold();
    if (!result)
        return result;

    int dt = (deltaMs < 0) ? 0 : deltaMs;
    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    if (mesh->flags)
        m_pAdvance[mesh->advanceMode](this, dt);
    UpdateAlpha(dt);
    return UpdateColorKeyframes(dt);
}

// 0xC81A60
void CRTModMtrl::UpdateAlpha(int deltaMs)
{
    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    if (!mesh->alphaAnimEnable)
        return;

    bool fadingDown = (m_alphaDir == 0);
    m_packedAlpha = static_cast<int>(static_cast<BYTE>(static_cast<int>(m_alpha))) << 24;

    float step = mesh->alphaSpeed * static_cast<float>(deltaMs) * 0.01f;
    if (fadingDown)
        m_alpha = m_alpha - step;
    else
        m_alpha = step + m_alpha;

    int lo = mesh->minAlpha;
    if (static_cast<double>(lo) <= m_alpha)
    {
        int hi = mesh->maxAlpha;
        if (static_cast<double>(hi) < m_alpha)
        {
            m_alphaDir = 0;
            m_alpha = static_cast<float>(hi);
        }
    }
    else
    {
        m_alphaDir = 1;
        m_alpha = static_cast<float>(lo);
    }
}

// 0xC81E40
int CRTModMtrl::UpdateColorKeyframes(int deltaMs)
{
    (void)deltaMs;   // the original reads only the stored phase, not the delta
    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    int flags = mesh->flags;
    int result = flags;

    if ((flags & 3) != 0)
    {
        const ColorKey* lower = 0;
        const ColorKey* upper = 0;
        const ColorKey* p = mesh->colorKeyFirst;
        for (;;)
        {
            if (p == mesh->colorKeyLast) { upper = lower; break; }
            if (static_cast<unsigned>(m_phase) < p->key) { upper = p; if (!lower) lower = p; break; }
            lower = p;
            ++p;
        }

        float t = (upper->key == lower->key)
                ? 0.0f
                : static_cast<float>(static_cast<unsigned>(m_phase) - lower->key)
                      / static_cast<float>(upper->key - lower->key);
        float oneMinusT = 1.0f - t;
        float r = upper->c1 * t + lower->c1 * oneMinusT;
        float g = upper->c2 * t + lower->c2 * oneMinusT;
        float b = t * upper->c3 + oneMinusT * lower->c3;
        float a = 1.0f;

        if ((flags & 1) != 0) { m_colors[4] = r; m_colors[5] = g; m_colors[6]  = b; m_colors[7]  = a; }
        if ((flags & 2) != 0) { m_colors[0] = r; m_colors[1] = g; m_colors[2]  = b; m_colors[3]  = a; }
    }

    if ((flags & 4) != 0)
    {
        const PowerKey* lower = 0;
        const PowerKey* upper = mesh->powerKeyFirst;
        for (;;)
        {
            if (upper == mesh->powerKeyLast) { upper = lower; break; }
            if (static_cast<unsigned>(m_phase) < upper->key) break;
            lower = upper;
            ++upper;
        }
        if (!lower) lower = upper;

        result = static_cast<int>(lower->key);
        float t = (upper->key == lower->key)
                ? 0.0f
                : static_cast<float>(static_cast<unsigned>(m_phase) - lower->key)
                      / static_cast<float>(upper->key - lower->key);
        m_power = t * upper->value + (1.0f - t) * lower->value;
    }

    return result;
}

// 0xC81B50: wrap the frame phase (m_pAdvance[0]).
unsigned CRTModMtrl::FrameAdvanceWrap(CRTModMtrl* self, int dt)
{
    self->m_phase += dt;
    unsigned result = self->m_phase;
    unsigned period = static_cast<unsigned>(reinterpret_cast<const MtrlMeshView*>(self->m_field04)->period);
    if (result >= period && period)
    {
        self->m_phase = result % period;
        result /= period;
    }
    return result;
}

// 0xC81B80: ping-pong the frame phase (m_pAdvance[1]).
unsigned CRTModMtrl::FrameAdvancePingPong(CRTModMtrl* self, int dt)
{
    unsigned period = static_cast<unsigned>(reinterpret_cast<const MtrlMeshView*>(self->m_field04)->period);
    unsigned result;
    if (self->m_frameMode == 1)
    {
        self->m_phase += dt;
        result = period;
        if (static_cast<unsigned>(self->m_phase) >= period)
        {
            self->m_phase = period;
            self->m_frameMode = 0;
        }
    }
    else
    {
        result = self->m_phase;
        if (result <= static_cast<unsigned>(dt))
        {
            self->m_phase = 0;
            self->m_frameMode = 1;
        }
        else
        {
            result -= static_cast<unsigned>(dt);
            self->m_phase = result;
        }
    }
    return result;
}

// 0xC81BD0: clamp the frame phase (m_pAdvance[2]).
unsigned CRTModMtrl::FrameAdvanceClamp(CRTModMtrl* self, int dt)
{
    unsigned result = self->m_phase;
    unsigned period = static_cast<unsigned>(reinterpret_cast<const MtrlMeshView*>(self->m_field04)->period);
    if (result < period)
    {
        result += dt;
        self->m_phase = result;
    }
    else
    {
        self->m_phase = period;
    }
    return result;
}

// 0xC821F0 (vslot 4)
int CRTModMtrl::Reserved04(int id, int param2, int* pStateFlags)
{
    int result = MeetsContextThreshold();
    if (!result)
        return result;

    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    result = mesh->id;
    if (result != id)
        return result;


    if (mesh->lightingEnable)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, 1);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAREF, mesh->state24);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAFUNC, mesh->state25);
    }
    if (mesh->fogBlock)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
        g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, mesh->state19);
        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, mesh->state20);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, mesh->stageArg[0]);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, mesh->stageArg[1]);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, mesh->stageArg[2]);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, mesh->stageArg[3]);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, mesh->stageArg[4]);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, mesh->stageArg[5]);
        if (mesh->alphaAnimEnable)
            g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, m_packedAlpha);
    }
    if (mesh->blendEnable)
        g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, 0);
    if ((mesh->flags & 4) != 0)
        g_RStateMgr.SetRenderState(D3DRS_SPECULARENABLE, 1);
    if (mesh->zwriteMode == 1)
        g_RStateMgr.SetRenderState(D3DRS_CULLMODE, 1);

    const CCompoundObj* ctx = reinterpret_cast<const CCompoundObj*>(m_context08);
    if (!ctx->m_movementEnabled)
    {
        float ambient[4];
        float light[4];
        ambient[0] = m_colors[0] * g_RStateMgr.m_light0Diffuse.r;
        ambient[1] = m_colors[1] * g_RStateMgr.m_light0Diffuse.g;
        ambient[2] = m_colors[2] * g_RStateMgr.m_light0Diffuse.b;
        ambient[3] = 1.0f;
        light[0] = m_colors[0] * g_RStateMgr.m_light1Diffuse.r;
        light[1] = m_colors[1] * g_RStateMgr.m_light1Diffuse.g;
        light[2] = m_colors[2] * g_RStateMgr.m_light1Diffuse.b;
        light[3] = 0.0f;   // the original leaves this slot indeterminate; the device ignores it
        g_RStateMgr.m_pDevice->SetVertexShaderConstantF(11, ambient, 1);
        g_RStateMgr.m_pDevice->SetVertexShaderConstantF(14, light, 1);

        MtrlMaterialOut* out = reinterpret_cast<MtrlMaterialOut*>(param2);
        out->diffuse[0] = m_colors[0];
        out->diffuse[1] = m_colors[1];
        out->diffuse[2] = m_colors[2];
        out->diffuse[3] = m_colors[3];
        out->specular[0] = m_colors[8];
        out->specular[1] = m_colors[9];
        out->specular[2] = m_colors[10];
        out->specular[3] = m_colors[11];
        if ((mesh->flags & 1) != 0)
        {
            out->ambient[0] = out->diffuse[0];
            out->ambient[1] = out->diffuse[1];
            out->ambient[2] = out->diffuse[2];
            out->ambient[3] = out->diffuse[3];
        }
        out->power = m_power;
    }

    *pStateFlags |= 0x10000000u;
    return reinterpret_cast<int>(pStateFlags);
}

// 0xC82450 (vslot 5)
int CRTModMtrl::Reserved05(int id, int* /*pStateFlags*/)
{
    int result = MeetsContextThreshold();
    if (!result)
        return result;

    const MtrlMeshView* mesh = reinterpret_cast<const MtrlMeshView*>(m_field04);
    result = mesh->id;
    if (result != id)
        return result;


    if (mesh->lightingEnable)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAREF, 128);
        g_RStateMgr.SetRenderState(D3DRS_ALPHAFUNC, 7);
    }
    if (mesh->fogBlock)
    {
        g_RStateMgr.SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
        g_RStateMgr.SetRenderState(D3DRS_SRCBLEND, 5);
        g_RStateMgr.SetRenderState(D3DRS_DESTBLEND, 6);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, 5);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, 2);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG2, 1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAOP, 2);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG1, 2);
        result = g_RStateMgr.SetTextureStageState(0, D3DTSS_ALPHAARG2, 0);
    }
    if (mesh->blendEnable)
        g_RStateMgr.SetRenderState(D3DRS_ZWRITEENABLE, 1);
    if ((mesh->flags & 4) != 0)
        g_RStateMgr.SetRenderState(D3DRS_SPECULARENABLE, 0);
    if (mesh->zwriteMode == 1)
        g_RStateMgr.SetRenderState(D3DRS_CULLMODE, 3);

    return result;
}
