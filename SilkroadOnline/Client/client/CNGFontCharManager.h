#pragma once

#include <windows.h>                 // HDC, HFONT, TEXTMETRICA, DWORD, WORD, C_ASSERT
#include <stddef.h>                  // offsetof
#include "EngineCommon/MemPool.h"    // CMemPool<tag,T,count,flag>
#include "BSLib/PoolStl.h"           // LVector/LList/LMap::Type, LString
#include "STexDescEG.h"              // the glyph's atlas strip

// ---------------------------------------------------------------------------
// CNGFontCharManager  (sro_client.exe, "GNFontChar")
//   - singleton global g_NGFontCharManager @0x115E170, sizeof 0xF0, vftable 0xE1926C
//     (slot 0 = scalar deleting destructor 0x492A90).
//   - rasterises wide glyphs through GDI into a texture atlas, caches them in an
//     embedded LRU glyph cache, and draws glyph quads through the D3D9 device.
//   - built by a static initialiser (0x492980 from 0xD64DC0) and torn down by an
//     atexit stub (0xD7BBE0 -> dtor 0x492B00); never heap-allocated.
// The glyph record's +0x0C atlas-slot sub-object is the texture page manager's
// STexDescEG (CTextureMgr); the SNGFont font-face record has no RTTI.
// ---------------------------------------------------------------------------

class CNGFontCharManager;            // for the cache callback typedefs

// ---- SNGFontChar (0x3C): pooled glyph record --------------------------------
struct SNGFontChar
{
    WORD           wAdvance;         // +0x00  slot width + gmCellIncX - gmBlackBoxX - origin.x
    WORD           pad02;            // +0x02
    DWORD          dwState;          // +0x04  loader sets 1
    DWORD          dwChar;           // +0x08  key word (whole DWORD incl. flags; see quirk)
    STexDescEG     tex;              // +0x0C
    float          uMin;             // +0x28  u0 (left)
    float          vMin;             // +0x2C  v0 (top)
    float          uMax;             // +0x30  u1 (right)
    float          vMax;             // +0x34  v1 (bottom)
    WORD           wOriginX;         // +0x38  gmptGlyphOrigin.x
    WORD           pad3A;            // +0x3A

    // Pool New()/Delete() drive the tex sub-object's ctor/dtor (0xBBDC20/0xBBDC30).
    SNGFontChar();
    ~SNGFontChar();
};
C_ASSERT(sizeof(SNGFontChar) == 0x3C);
C_ASSERT(offsetof(SNGFontChar, tex)      == 0x0C);
C_ASSERT(offsetof(SNGFontChar, uMin)     == 0x28);
C_ASSERT(offsetof(SNGFontChar, wOriginX) == 0x38);

// ---- SNGFont (0x118): heap font-face record (no vtable), m_fonts element -----
// The faces are built by CreateFaces (GDI CreateFontIndirect x4 + GetTextMetrics into the engine DC).
struct SNGFont
{
    int         height;              // +0x00
    int         pointSize;           // +0x04
    LString     name;                // +0x08  (sizeof 0x1C)
    BYTE        curStyle;            // +0x24  index into hFont[]/tm[]
    BYTE        pad25[3];            // +0x25
    HFONT       hFont[4];            // +0x28  normal / italic / bold / underline
    TEXTMETRICA tm[4];               // +0x38  (4 * 0x38 = 0xE0)

    // 0xBA9F80: DeleteObject each created HFONT and clear it. TRUE. (Called by CGFXMainFrame's destructor
    // before its NULL test of the face, so the original runs it on a NULL face too.)
    BOOL ReleaseFonts();
    // 0xBAA110 (index name InitFontSet): the height / point size / face name, then the faces: regular
    // always, italic / bold (weight 600) / underline when asked (an empty slot is NULL), each with its
    // text metrics. TRUE.
    BOOL CreateFaces(int nHeight, int nPointSize, const char* pszName, BYTE bItalic, BYTE bBold,
                     BYTE bUnderline);
    // 0xBAA0C0: the GDI extent of *pText in the face nStyle (selected into the engine DC).
    SIZE* MeasureWideString(SIZE* pOut, const LWString* pText, int nStyle);

    enum { STYLE_REGULAR = 0, STYLE_ITALIC = 1, STYLE_BOLD = 2, STYLE_UNDERLINE = 3, STYLE_COUNT = 4 };
};
C_ASSERT(sizeof(SNGFont)          == 0x118);
C_ASSERT(offsetof(SNGFont, name)  == 0x08);
C_ASSERT(offsetof(SNGFont, hFont) == 0x28);
C_ASSERT(offsetof(SNGFont, tm)    == 0x38);

// ---- SNGFontVertex (0x18): XYZRHW + 1 texcoord ------------------------------
struct SNGFontVertex
{
    float x, y, z, rhw;
    float u, v;
};
C_ASSERT(sizeof(SNGFontVertex) == 0x18);

// ---- SNGGlyphCache (0x28): embedded LRU / refcount glyph cache --------------
// No RTTI (hand-composed). lru holds the keys of parked (refcount 0) glyphs; map
// holds every live glyph. Reacquiring a parked glyph unlinks it from lru; releasing
// the last reference parks it and evicts the oldest while over maxEntries.
// Cache callbacks route to the owning manager (load = 0x492BC0, free = 0x4930D0).
typedef int  (*NGCacheLoadFn)(CNGFontCharManager* owner, const DWORD* key, SNGFontChar** out);
typedef void (*NGCacheFreeFn)(CNGFontCharManager* owner, SNGFontChar* glyph);

struct SNGGlyphCacheValue            // map mapped_type, 0x10 (pair = 0x14, map node = 0x24)
{
    DWORD        refCount;                       // +0x00
    SNGFontChar* pChar;                          // +0x04
    LList<DWORD>::Type::iterator lruPos;         // +0x08  position in lru (8 B, checked iterator)
};
// VC++ 2005 layout: C_ASSERT(sizeof(SNGGlyphCacheValue) == 0x10);

struct SNGGlyphCache
{
    LList<DWORD>::Type                    lru;        // +0x00  (0xC) LRU key list
    LMap<DWORD, SNGGlyphCacheValue>::Type map;        // +0x0C  (0xC) key -> value
    CNGFontCharManager*                   pOwner;     // +0x18
    NGCacheLoadFn                         pfnLoad;    // +0x1C  0x492BC0
    NGCacheFreeFn                         pfnFree;    // +0x20  0x4930D0
    DWORD                                 maxEntries; // +0x24  4096

    SNGGlyphCache();                                  // 0x493B30
    // ~SNGGlyphCache() (0x493BB0): map then lru tear down via member dtors.

    void         SetCallbacks(CNGFontCharManager* owner, NGCacheLoadFn load, NGCacheFreeFn free); // 0x493C20
    SNGFontChar* Acquire(const DWORD* key);           // 0x493C30  find-or-load, ++refcount
    int          Release(const DWORD* key);           // 0x493D20  --refcount, park/evict
    void         DrainAll();                          // 0x493E90  free every parked glyph
};
C_ASSERT(sizeof(SNGGlyphCache)             == 0x28);
C_ASSERT(offsetof(SNGGlyphCache, map)      == 0x0C);
C_ASSERT(offsetof(SNGGlyphCache, pOwner)   == 0x18);
C_ASSERT(offsetof(SNGGlyphCache, maxEntries) == 0x24);

// ---- CNGFontCharManager (0xF0) ----------------------------------------------
class CNGFontCharManager
{
public:
    CNGFontCharManager();            // 0x492980 (static init)
    virtual ~CNGFontCharManager();   // 0x492B00 ; vslot 0 = scalar deleting dtor 0x492A90

    // Build one font face and register it in m_fonts (called 9x at startup).
    int  CreateAndRegisterFont(const char* name, int height, short pointSize);  // 0x4927B0
    // Destroy every SNGFont face and empty m_fonts (index name "ClearGlyphResources").
    void DestroyFonts();                                                        // 0x4928B0

    // Cache load/free callbacks (operate on the owning manager).
    int  LoadGlyph(const DWORD* key, SNGFontChar** out);   // 0x492BC0
    void FreeGlyph(SNGFontChar* glyph);                    // 0x4930D0

    // Draw one cached glyph quad through the D3D9 device.
    void DrawGlyphQuad(SNGFontChar* glyph, float x, float y, float right);                       // 0x493150
    void DrawScaledGlyph(DWORD color, SNGFontChar* glyph, float x, float y, int shadow, float scale); // 0x493460

public:
    CMemPool<0x474E464F4E540000ui64, SNGFontChar, 100, 1> m_poolChar;  // +0x04  tag "GNFONT\0\0"
    SNGGlyphCache                                         m_cache;     // +0x58
    LVector<SNGFont*>::Type                               m_fonts;     // +0x80
    SNGFontVertex                                         m_quad[4];   // +0x90  glyph quad scratch
};
C_ASSERT(sizeof(CNGFontCharManager)              == 0xF0);
C_ASSERT(sizeof(CMemPool<0x474E464F4E540000ui64, SNGFontChar, 100, 1>) == 0x54);
C_ASSERT(offsetof(CNGFontCharManager, m_poolChar) == 0x04);
C_ASSERT(offsetof(CNGFontCharManager, m_cache)    == 0x58);
C_ASSERT(offsetof(CNGFontCharManager, m_fonts)    == 0x80);
C_ASSERT(offsetof(CNGFontCharManager, m_quad)     == 0x90);

extern CNGFontCharManager g_NGFontCharManager;   // 0x115E170

// The memory DC the font faces are measured in (0x110FAB0) and its two free helpers of the SNGFont
// translation unit (0xBA9F40 / 0xBA9F60; CGame creates it at start-up and releases it at shut-down).
extern HDC g_hEngineDC_110FAB0;
bool CreateEngineDC();
BOOL ReleaseEngineDC();

