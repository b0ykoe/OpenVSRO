#pragma once

#include <windows.h>
#include <stddef.h>
#include "BSLib/PoolStl.h"   // LString : the client's pooled (allocator_nonthread) std::string
#include "SRTModRegistryEntry.h"   // CRTModRegistry: the runtime animation's event registry (slot 9)

// CRTMod (RTTI .?AVCRTMod@@, vftable 0x00E0DA84, 15 slots). Root class, no base. A render/animation
// modifier base: it holds five configuration words, a -1 sentinel, an embedded pooled narrow-string
// name (LString, 0x1C-byte VC2005 layout: proxy +0x1C, buffer +0x20, length +0x30, capacity +0x34),
// a float threshold, and a context back-pointer; its only live behaviour is construction/destruction,
// the virtual Initialize (slot 1) that stores five parameters, and the non-virtual MeetsContextThreshold
// float test. Slots 2..14 are empty reserved virtuals (each a bare `retn 4`). Object ends at +0x3C
// (the float), so 0x40 is the layout size.

// The context object CRTMod points to (via m_context08) is a foreign, unported class; only its float at
// +0x7C (MeetsContextThreshold) and the pass signature at +0x4C (the modifiers' render passes) are read.
// Model just those fields so the accesses are named, not raw offsets.
struct SRTModContext
{
    enum { SIGNATURE_RENDER = 0xFF000000 };   // the passes run only with this signature

#ifdef _WIN64
    BYTE  _reserved[0x50];   // CCompoundObj up to m_packedColor
#else
    BYTE  _reserved[0x4C];   // +0x00 unknown foreign state
#endif
    DWORD signature4C;       // +0x4C SIGNATURE_RENDER while the modifiers' passes apply
#ifdef _WIN64
    BYTE  _reserved50[0x3C]; // CCompoundObj up to m_lodNormalized
#else
    BYTE  _reserved50[0x2C]; // +0x50
#endif
    float compareValue;      // +0x7C the float compared against m_threshold
};
C_ASSERT(offsetof(SRTModContext, signature4C)  == 0x4C);
C_ASSERT(offsetof(SRTModContext, compareValue) == 0x7C);

class CRTMod
{
public:
    CRTMod();                                   // 0xC455B0
    // 0xC456C0 (real dtor; vslot 0 is the scalar deleting destructor 0xC45850 that calls this then frees).
    virtual ~CRTMod();
    // 0xC43750 (vslot 1): store five configuration parameters and return 1. `retn 14h`.
    virtual int Initialize(int param0C, int context08, int param10, int param04, int param14);

    // slots 2..14: thirteen reserved virtuals, each a bare `retn 4` in CRTMod (an undefined value left in
    // eax); slots 3, 7, 10 and 12 take NO argument (every caller pushes none and the CRTModParticle overrides
    // 0xC76BE0 / 0xC76A90 / 0xC76AF0 / 0xC76CB0 end in a bare `retn`). Typed so derived classes can bind a real body to a slot and return the value the generic
    // caller expects; the empty base bodies just return 0. Most slots carry a single int (e.g.
    // CRTModDyVertex slot 2 returns MeetsContextThreshold, the CRTModSound slots return channel/handle
    // results). Slots 4 and 5 carry the render-pass interface the env/bump modifiers override:
    //   slot 4  Render(id, param, pStateFlags*)  (CRTModEnvMap 0xC83690, CRTModBumpEnv 0xC83C30)
    //   slot 5  Unrender(id, pStateFlags*)        (CRTModEnvMap 0xC83910, CRTModBumpEnv 0xC83BA0)
    virtual int Reserved02(int); virtual int Reserved03();
    virtual int Reserved04(int id, int param2, int* pStateFlags);
    virtual int Reserved05(int id, int* pStateFlags);
    virtual int Reserved06(int); virtual int Reserved07();
    // slots 8..10: the runtime-animation event interface (CRTAnimation / CRTAniCyclic / CRTAniOneShot):
    //   slot 8   fire the registered event `index` (CRTAniCyclic / CRTAniOneShot FireRegisteredEvents)
    //   slot 9   register this modifier's events into the animation's registry (CRTAnimation::BindTargets)
    //   slot 10  reset (CRTAnimation::Reset / ResetRegisteredTargets); slot 7 is the refresh, no argument
    virtual int Reserved08(int index); virtual int Reserved09(CRTModRegistry* pRegistry); virtual int Reserved10();
    virtual int Reserved11(int); virtual int Reserved12(); virtual int Reserved13(int);
    virtual int Reserved14(int);

    // 0xC43780 (non-virtual): true when m_threshold >= the float at context+0x7C.
    BOOL MeetsContextThreshold();

public:
    DWORD            m_field04;      // +0x04  ctor 0, Initialize param04
    DWORD            m_context08;    // +0x08  ctor 0, Initialize context08; read by MeetsContextThreshold
    DWORD            m_field0C;      // +0x0C  ctor 0, Initialize param0C
    DWORD            m_field10;      // +0x10  ctor 0, Initialize param10
    DWORD            m_field14;      // +0x14  ctor 0, Initialize param14
    DWORD            m_field18;      // +0x18  ctor 0xFFFFFFFF
    LString          m_name;         // +0x1C  pooled narrow name (proxy +0x1C, buffer +0x20); the ctor
                                     //        leaves the proxy word untouched, as the original did
    DWORD            m_field38;      // +0x38  ctor 0
    float            m_threshold;    // +0x3C  ctor 0.5
};

C_ASSERT(offsetof(CRTMod, m_field04)   == 0x04);
C_ASSERT(offsetof(CRTMod, m_context08) == 0x08);
C_ASSERT(offsetof(CRTMod, m_field0C)   == 0x0C);
C_ASSERT(offsetof(CRTMod, m_field10)   == 0x10);
C_ASSERT(offsetof(CRTMod, m_field14)   == 0x14);
C_ASSERT(offsetof(CRTMod, m_field18)   == 0x18);
C_ASSERT(offsetof(CRTMod, m_name)      == 0x1C);
C_ASSERT(offsetof(CRTMod, m_field38)   == 0x38);
C_ASSERT(offsetof(CRTMod, m_threshold) == 0x3C);
C_ASSERT(sizeof(CRTMod) == 0x40);
