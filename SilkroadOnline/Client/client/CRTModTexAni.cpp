#include "CRTModTexAni.h"
#include "CGlobalObj.h"   // g_GlobalObj (0x01112FB0): the render context
#include "CRStateMgr.h"   // g_RStateMgr (0x01112428): the render-state cache and the D3D9 device
#include "ICompoundObj.h" // the owner the context pointer names
#include "CCompoundObj.h"
#include "CAniMixer.h"
#include "CRTModSet.h"
#include <string.h>

// The context object CRTMod::m_context08 points to is the owning compound object (ICompoundObj);
// Reserved04 reads its world transform (interface slot 6).

// The animated mesh/material subobject m_field04 points to. Only the fields the callbacks touch are
// modelled; a 4x4-aligned scroll block holds the per-tick texture-matrix velocities.
struct TexAniMeshView
{
    void* _vftable;        // +0x00
    BYTE  _r04[0x10];
    int   id;             // +0x14  matched against the render-pass id
    BYTE  _r18[0x08];
    BYTE  startFrame;     // +0x20  first cell
    BYTE  endFrame;       // +0x21  last cell
    BYTE  flags;          // +0x22  bit1 = ping-pong, bit0 = wrap/repeat
    BYTE  _r23;
    int   renderFlag;     // +0x24  0 = plain, 1 = alternate render path
    int   updateSelector; // +0x28  picks m_pUpdate[0|1]
    int   frameRate;      // +0x2C  cells per second
    int   rows;           // +0x30  sprite-sheet rows
    int   cols;           // +0x34  sprite-sheet columns
    float scrollM00;      // +0x38  texture-matrix velocities
    float scrollM01;      // +0x3C
    BYTE  _r40[0x08];
    float scrollM10;      // +0x48
    float scrollM11;      // +0x4C
    BYTE  _r50[0x08];
    float scrollM20;      // +0x58
    float scrollM21;      // +0x5C
};
C_ASSERT(offsetof(TexAniMeshView, id)         == 0x14);
C_ASSERT(offsetof(TexAniMeshView, startFrame) == 0x20);
C_ASSERT(offsetof(TexAniMeshView, frameRate)  == 0x2C);
C_ASSERT(offsetof(TexAniMeshView, scrollM20)  == 0x58);

// The event sink reached through m_context08 when a one-shot animation finishes (m_context08+0xF8), keyed
// by m_field0C: its vtable slot 0 receives the finished notification.
struct TexAniEventVtbl { int (__thiscall* Notify)(void* self, int code, int param, int flag); };
struct TexAniEventSink { TexAniEventVtbl* vtbl; };

// 0xC82A00
CRTModTexAni::CRTModTexAni()
{
    // CRTMod::CRTMod ran first; the compiler installs the CRTModTexAni vftable.
    memset(m_texMatrix, 0, sizeof(m_texMatrix));
    m_texMatrix[0]  = 1.0f;   // identity diagonal
    m_texMatrix[5]  = 1.0f;
    m_texMatrix[10] = 1.0f;
    m_texMatrix[15] = 1.0f;
    m_active    = 1;
    m_dir       = 1;
    m_accumMs   = 0;
    m_frame     = 0;
    m_pUpdate[0] = &CRTModTexAni::TickFrames;
    m_pUpdate[1] = &CRTModTexAni::ScrollMatrix;
    m_field18   = 2;   // mod-type id
}

// 0xC825A0 (real dtor; scalar-deleting thunk 0xC82910 is slot 0).
CRTModTexAni::~CRTModTexAni() {}

// 0xC825B0 (vslot 1)
int CRTModTexAni::Initialize(int param0C, int context08, int param10, int param04, int param14)
{
    int result = CRTMod::Initialize(param0C, context08, param10, param04, param14);
    if (!result)
        return result;
    Reserved07();   // virtual Start (slot 7)
    return 1;
}

// 0xC82890 (vslot 2)
int CRTModTexAni::Reserved02(int deltaMs)
{
    int result = MeetsContextThreshold();
    if (!result)
        return result;
    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(m_field04);
    return m_pUpdate[mesh->updateSelector](this, deltaMs);
}

// 0xC825F0
int CRTModTexAni::UpdateCellUV()
{
    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(m_field04);
    int cols = mesh->cols;
    int row  = m_frame / cols;
    int col  = m_frame % cols;
    m_texMatrix[8] = static_cast<float>(col) * (1.0f / static_cast<float>(cols));
    m_texMatrix[9] = static_cast<float>(row) * (1.0f / static_cast<float>(mesh->rows));
    return row;
}

// 0xC82930 (vslot 7): start/restart from the mesh's first cell.
int CRTModTexAni::Reserved07()
{
    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(m_field04);
    m_active = 1;
    m_dir    = 1;
    m_frame  = mesh->startFrame;
    if (mesh->startFrame > mesh->endFrame)
        m_dir = -1;
    return UpdateCellUV();
}

// 0xC82640: advance the frame cursor by the elapsed milliseconds (m_pUpdate[0]).
int CRTModTexAni::TickFrames(CRTModTexAni* self, int deltaMs)
{
    if (deltaMs <= 0 || !self->m_active)
        return deltaMs;

    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(self->m_field04);
    self->m_accumMs += deltaMs;

    int msPerFrame = static_cast<int>(1000.0 / static_cast<double>(mesh->frameRate));
    int steps      = static_cast<int>(static_cast<double>(static_cast<unsigned>(self->m_accumMs))
                                      / static_cast<double>(static_cast<unsigned>(msPerFrame)));
    self->m_accumMs -= msPerFrame * steps;
    if (!steps)
        return deltaMs;

    int start = mesh->startFrame;
    int end   = mesh->endFrame;
    if ((BYTE)start == (BYTE)end)
    {
        self->m_active = 0;
        return start;
    }

    int dir = self->m_dir;
    self->m_frame += steps * dir;
    int frame = self->m_frame;
    int hi    = mesh->endFrame;
    int lo    = mesh->startFrame;
    BYTE flags = mesh->flags;

    if ((flags & 2) != 0)   // ping-pong
    {
        int bound = lo;
        bool reversed = false;
        if (dir * (bound - hi) > 0)
        {
            bound = hi;
            hi = lo;
            reversed = true;
        }
        if (dir * (frame - hi) > 0)
        {
            if ((mesh->flags & 1) != 0 || !reversed)
            {
                int ndir = -dir;
                self->m_frame = 2 * hi - frame;
                self->m_dir   = ndir;
                if (ndir * (2 * hi - frame - bound) > 0)
                {
                    self->m_frame = bound;
                    self->m_dir   = -ndir;
                }
            }
            else
            {
                self->m_frame = mesh->startFrame;
                self->m_active = 0;
            }
        }
    }
    else                    // one-shot / wrap
    {
        if (dir * (frame - hi) > 0)
        {
            if ((flags & 1) != 0)   // wrap
            {
                int wrapped = mesh->startFrame - mesh->endFrame - dir + frame;
                self->m_frame = wrapped;
                if (dir * (wrapped - mesh->endFrame) > 0)
                    self->m_frame = mesh->startFrame;
            }
            else                    // clamp and stop
            {
                self->m_frame  = hi;
                self->m_active = 0;
            }
        }
    }

    int result = self->UpdateCellUV();
    if (!self->m_active)
    {
        // notify the owning context that this one-shot animation finished.
        const CAniMixer* pMixer = reinterpret_cast<const CCompoundObj*>(self->m_context08)->m_pMixer;
        if (pMixer && self->m_field0C)
        {
            TexAniEventSink* sink = reinterpret_cast<TexAniEventSink*>(pMixer->m_pEventSink);
            if (sink)
                result = sink->vtbl->Notify(sink, 104, (int)(INT_PTR)&reinterpret_cast<CRTModSet*>(self->m_field0C)->m_str0, 0);
        }
    }
    return result;
}

// 0xC82830: scroll the texture matrix by the mesh velocities (m_pUpdate[1]).
int CRTModTexAni::ScrollMatrix(CRTModTexAni* self, int deltaMs)
{
    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(self->m_field04);
    float dt = static_cast<float>(deltaMs) / 1000.0f;
    self->m_texMatrix[0] += mesh->scrollM00 * dt;
    self->m_texMatrix[1] += mesh->scrollM01 * dt;
    self->m_texMatrix[4] += mesh->scrollM10 * dt;
    self->m_texMatrix[5] += mesh->scrollM11 * dt;
    self->m_texMatrix[8] += mesh->scrollM20 * dt;
    self->m_texMatrix[9] += mesh->scrollM21 * dt;
    return reinterpret_cast<int>(mesh);
}

// 0xC82970 (vslot 4): render pass.
int CRTModTexAni::Reserved04(int id, int /*param2*/, int* pStateFlags)
{
    if ((*pStateFlags & 0x80000) != 0 || !MeetsContextThreshold())
        return 0;

    const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(m_field04);
    if (mesh->id != id)
        return 0;

    if (mesh->renderFlag == 1)
        *pStateFlags |= 0x400000u;
    else
        *pStateFlags |= 0x8000000u;

    // 0xAA37F1 = D3DXMatrixMultiply, 0xAA3AFE = D3DXMatrixTranspose (d3dx9 dispatch thunks).
    // The original computes world * view and never uses the product.
    ICompoundObj* pOwner = reinterpret_cast<ICompoundObj*>(m_context08);
    D3DXMATRIX matWorldView;
    D3DXMatrixMultiply(&matWorldView, static_cast<const D3DXMATRIX*>(pOwner->GetTransform()),
                       g_GlobalObj.GetView());   // 0x01113174 (g_GlobalObj + 0x1C4)
    D3DXMATRIX matTexT;
    const D3DXMATRIX* pTexT = D3DXMatrixTranspose(&matTexT, reinterpret_cast<const D3DXMATRIX*>(m_texMatrix));
    g_RStateMgr.m_pDevice->SetVertexShaderConstantF(23, *pTexT, 3);
    return 0;
}

// 0xC828C0 (vslot 5): render teardown.
int CRTModTexAni::Reserved05(int id, int* pStateFlags)
{
    int result = reinterpret_cast<int>(pStateFlags);
    if ((*pStateFlags & 0x80000) == 0 && MeetsContextThreshold())
    {
        const TexAniMeshView* mesh = reinterpret_cast<const TexAniMeshView*>(m_field04);
        if (mesh->id == id && mesh->renderFlag == 0)
        {
            // The renderer's environment texture matrix back on stage 0 (IObjRenderer slot 11).
            g_GlobalObj.GetRenderer()->ApplyTextureTransform(0);   // 0xBC1030
            return 0;   // quirk: the original returns the slot's leftover eax
        }
    }
    return result;
}
