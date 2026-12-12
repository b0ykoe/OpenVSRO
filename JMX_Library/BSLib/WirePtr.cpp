#include "BSLib/WirePtr.h"

#ifdef _WIN64

#include <map>

#include "BSLib/BSDebug.h"

namespace
{

// The addresses by handle - 1, in blocks that stay where they are: ToPtr reads without the lock.
const DWORD WIRE_PTR_BLOCK = 1024;
const DWORD WIRE_PTR_BLOCKS = 1024;

const void**    s_apBlock[WIRE_PTR_BLOCKS];
volatile LONG   s_nCount;

// Made on first use and never freed: static constructors and destructors may ask too.
struct WIRE_PTR_MAP
{
    WIRE_PTR_MAP()      { InitializeCriticalSection(&cs); }

    CRITICAL_SECTION                cs;
    std::map<const void*, DWORD>    mapHandle;
};

WIRE_PTR_MAP* Map()
{
    static WIRE_PTR_MAP* s_pMap = new WIRE_PTR_MAP;
    return s_pMap;
}

} // namespace

DWORD BSWireHandle_FromPtr(const void* p)
{
    if (!p)
        return 0;
    WIRE_PTR_MAP* pMap = Map();
    EnterCriticalSection(&pMap->cs);
    DWORD& dwHandle = pMap->mapHandle[p];
    if (!dwHandle)
    {
        DWORD dwIndex = (DWORD)s_nCount;
        DWORD dwBlock = dwIndex / WIRE_PTR_BLOCK;
        if (dwBlock < WIRE_PTR_BLOCKS)
        {
            if (!s_apBlock[dwBlock])
                s_apBlock[dwBlock] = new const void*[WIRE_PTR_BLOCK];
            s_apBlock[dwBlock][dwIndex % WIRE_PTR_BLOCK] = p;
            InterlockedIncrement(&s_nCount);
            dwHandle = dwIndex + 1;
        }
    }
    DWORD dwResult = dwHandle;
    LeaveCriticalSection(&pMap->cs);
    if (!dwResult)
        BSAssertFail();
    return dwResult;
}

void* BSWireHandle_ToPtr(DWORD dwHandle)
{
    if (!dwHandle || dwHandle > (DWORD)s_nCount)
        return NULL;
    --dwHandle;
    return (void*)s_apBlock[dwHandle / WIRE_PTR_BLOCK][dwHandle % WIRE_PTR_BLOCK];
}

#endif
