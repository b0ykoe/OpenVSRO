#pragma once

#include <windows.h>
#include <stddef.h>
#include "BSLib/PoolStl.h"   // LString : the client's pooled (allocator_nonthread) std::string

// CEffectParticle (RTTI .?AVCEffectParticle@@, primary vftable 0xE0E6F0 with one slot - the scalar
// deleting destructor). Root class, no base. It carries a 4x4 transform, a pooled narrow-string name
// (LString, 0x1C-byte VC2005 layout: proxy +0x60, buffer +0x64), a referenced foreign object at +0x54,
// and several scalar state words. Proven extent 0xD0; the exact allocation size is unproven. Field
// names for unestablished words are offset-based.

class CEffectParticle
{
public:
    CEffectParticle();                           // 0x0C815B0
    virtual ~CEffectParticle();                  // 0x0C81530 (scalar deleting dtor 0x0C81650 = vftable slot 0)

    // 0xC80EF0: the entry disabled, its particle-effect runtime stopped (runtime slot 2) and dropped, the
    // context matrix and the attachment cleared.
    void ReleaseRuntime();
    // 0xC81080: the occlusion fade -- the alpha (m_flag4C) rises while visible and falls while hidden
    // (dropping to 0 at once when the particle was not drawn in the previous frame); the runtime gets
    // the alpha (slot 9) and the frame is stamped (m_fieldB8). m_fieldBC keeps the visible flag.
    void UpdateVisibilityAlpha(BOOL bVisible);
    // 0xC81130: draw the runtime (slot 1) while the alpha is not 0.
    void RenderVisibleRuntime();
    // 0xC81180: UpdateVisibilityAlpha with the last visible flag.
    void TickVisibilityAlpha();

    // vptr occupies +0x00.
    void*          m_field04;        // +0x04 - the owning CRTModParticle
    unsigned char  m_flag08;         // +0x08
    unsigned char  gap_09[3];        // +0x09
    float          m_transform[16];  // +0x0C - 4x4 matrix, constructed to identity
    unsigned char  m_flag4C;         // +0x4C
    unsigned char  gap_4D[3];        // +0x4D
    void*          m_field50;        // +0x50 - the attachment socket
    void*          m_field54;        // +0x54 - referenced foreign object (released in the destructor)
    void*          gap_58;           // +0x58 - the context matrix
    void*          m_field5C;        // +0x5C - the context (the CCompoundObj)
    LString        m_name;           // +0x60 - pooled narrow name (proxy +0x60, buffer +0x64); proxy
                                     //         word left untouched by the ctor, as the original did
    float          m_offset[3];      // +0x7C - descriptor offset (CRTModParticle's ParticleEntry view)
    int            m_field88;        // +0x88
    int            m_field8C;        // +0x8C - descriptor registry key
    unsigned char  m_byDeferredRender;    // +0x90 - drawn through the renderer's occlusion test
                                          //         (CObjRenderer pulls the test point by this - 1)
    unsigned char  m_byRequireRenderGate; // +0x91 - bit 0: only with CGlobalObj's night option
    unsigned char  gap_92[2];        // +0x92
    float          m_localOffset[3]; // +0x94
    float          m_worldPosition[3];   // +0xA0
    int            m_fieldAC;        // +0xAC
    int            m_fieldB0;        // +0xB0
    int            m_fieldB4;        // +0xB4
    int            m_fieldB8;        // +0xB8
    int            m_fieldBC;        // +0xBC
    int            gap_C0;           // +0xC0
    int            m_fieldC4;        // +0xC4
    int            m_fieldC8;        // +0xC8
    int            m_fieldCC;        // +0xCC
};

C_ASSERT(offsetof(CEffectParticle, m_transform) == 0x0C);
C_ASSERT(offsetof(CEffectParticle, m_field54)   == 0x54);
C_ASSERT(offsetof(CEffectParticle, m_field5C)   == 0x5C);
C_ASSERT(offsetof(CEffectParticle, m_name)      == 0x60);
C_ASSERT(offsetof(CEffectParticle, m_byDeferredRender)    == 0x90);
C_ASSERT(offsetof(CEffectParticle, m_byRequireRenderGate) == 0x91);
C_ASSERT(offsetof(CEffectParticle, m_worldPosition)       == 0xA0);
C_ASSERT(offsetof(CEffectParticle, m_fieldAC)   == 0xAC);
C_ASSERT(offsetof(CEffectParticle, m_fieldCC)   == 0xCC);
C_ASSERT(sizeof(CEffectParticle) == 0xD0);
