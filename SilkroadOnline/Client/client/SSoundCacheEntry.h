#pragma once

#include <windows.h>
#include <stddef.h>          // offsetof
#include "BSLib/PoolStl.h"   // LString / LList

class IPrimSound;

// SSoundCacheEntry: the mapped value of CSoundCache's name map (map node 0x3C = 0x0C links + 0x1C
// LString key + this 0x10 value + colour/nil bytes). No RTTI; name ours. Same shape as
// STextureCacheEntry.
struct SSoundCacheEntry
{
    DWORD                                   dwRefCount;   // +0x00 0: parked in the LRU list
    IPrimSound*                             pSound;       // +0x04 the loaded sound
    LList<const LString*>::Type::iterator   itLru;        // +0x08 position in the LRU list (8 B, checked iterator)
};
// VC++ 2005 layout: C_ASSERT(sizeof(SSoundCacheEntry) == 0x10);
C_ASSERT(offsetof(SSoundCacheEntry, pSound) == 0x04);
C_ASSERT(offsetof(SSoundCacheEntry, itLru)  == 0x08);
