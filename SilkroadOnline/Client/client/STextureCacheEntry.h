#pragma once

#include <windows.h>
#include <stddef.h>          // offsetof
#include <d3d9.h>            // IDirect3DTexture9
#include "BSLib/PoolStl.h"   // LString / LList

// STextureCacheEntry: the mapped value of CTextureCache's name map (map node 0x3C = 0x0C links +
// 0x1C LString key + this 0x10 value + colour/nil bytes). No RTTI; name ours.
struct STextureCacheEntry
{
    DWORD                                          dwRefCount;   // +0x00 0: parked in the LRU list
    IDirect3DTexture9*                             pTexture;     // +0x04 the loaded texture
    LList<const LString*>::Type::iterator          itLru;        // +0x08 position in the LRU list (8 B, checked iterator)
};
// VC++ 2005 layout: C_ASSERT(sizeof(STextureCacheEntry) == 0x10);
C_ASSERT(offsetof(STextureCacheEntry, pTexture) == 0x04);
C_ASSERT(offsetof(STextureCacheEntry, itLru)    == 0x08);
