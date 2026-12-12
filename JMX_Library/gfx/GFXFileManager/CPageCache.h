#pragma once

#include <windows.h>

#include <list>
#include "BSLib/StdextHash.h"

#include "SCachePage.h"

class CPFileManager;

// CPageCache.h: the 4 KB page cache of a pack container (name ours, no vtable / RTTI; 0x3C bytes,
// CPFileManager::m_cache at +4535). Every raw read / write of the container (header, entries, file
// data) goes through it (CPFileManager::ReadRaw / WriteRaw); dirty pages are written back through
// the owner (CPFileManager::WriteCachePage) when evicted, by Clear and by FlushDirty. The default
// limit is 10 pages (CPFileManager ctor), IFileManager::SetConfig(1, n) changes it.

class CPageCache
{
public:
    // 0x1000ACFD (the members only; the owner sets m_pOwner and the limit).
    CPageCache();

    // 0x10002E82: every page written back when dirty and freed, both containers emptied.
    void Clear();
    // 0x10002F10: m_nLimit = nPages (at least 1); the least recently used pages beyond it are
    // written back when dirty and freed.
    void SetLimit(int nPages);
    // 0x10002FB0: the cached page nIndex or NULL.
    SCachePage* FindPage(int nIndex);
    // 0x10002FFC: every dirty page written back.
    BOOL FlushDirty();
    // 0x100039E2: a page object for nIndex (a new one while below the limit, else the least
    // recently used one, written back when dirty), registered and made the most recent.
    SCachePage* AcquirePage(int nIndex);

public:
    int                                 m_nLimit;   // +00 maximum page count
    stdext::hash_map<int, SCachePage*>  m_pages;    // +04 page number -> page
    std::list<int>                      m_lru;      // +2C page numbers, least recently used first
    CPFileManager*                      m_pOwner;   // +38 the container (writes the pages back)
};

C_ASSERT(FIELD_OFFSET(CPageCache, m_pages) == 4);
C_ASSERT(FIELD_OFFSET(CPageCache, m_lru) == 44);
C_ASSERT(FIELD_OFFSET(CPageCache, m_pOwner) == 56);
C_ASSERT(sizeof(CPageCache) == 0x3C);
