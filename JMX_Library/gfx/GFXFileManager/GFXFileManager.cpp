#include "CPFileManager.h"
#include "FMMessageBox.h"

#include <string.h>

#include "GFXFileManager/GFXFileManager.h"
#include "CWFileManager.h"
#include "FMInfo.h"

// GFXFileManager.cpp: the three exports of GFXFileManager.dll (GFXFileManager.def, ordinals 1-3;
// extern "C" __stdcall for the undecorated .def names) and DllMain. All three return 0.

// 0x10001A5B (ordinal 1)
extern "C" int __stdcall GFXDllCreateObject(DWORD dwType, IFileManager** ppObject, DWORD dwVersion)
{
    if (dwVersion != GFXDLL_INTERFACE_VERSION)
    {
        *ppObject = NULL;
        char szText[256];
        wsprintfA(szText, "Dll Version(%x)\nNecessary Version(%x)", GFXDLL_INTERFACE_VERSION,
                  dwVersion);
        FMMessageBox(NULL, szText, "Invalid Version(GFXFileManager.dll)", 0);
        return 0;
    }

    IFileManager* pObject = NULL;
    if (dwType == 1)
        pObject = new CPFileManager;
    else if (dwType == 2)
        pObject = new CWFileManager;
    *ppObject = pObject;
    return 0;
}

// 0x10001B02 (ordinal 2)
extern "C" int __stdcall GFXDllReleaseObject(IFileManager* pObject)
{
    // Only the two own types; slot 55 is the scalar deleting destructor of both classes
    // (IFileManager itself has no virtual destructor).
    switch (pObject->GetType())
    {
    case 1:
        delete static_cast<CPFileManager*>(pObject);
        break;
    case 2:
        delete static_cast<CWFileManager*>(pObject);
        break;
    }
    return 0;
}

// 0x10001B25 (ordinal 3)
extern "C" int __stdcall GFXFMInfo(SFMInfo* pOut, int nIndex)
{
    // Original: nIndex is not checked.
    const SFMInfo& info = g_FMInfo[nIndex];
    if (info.bUsed)
        *pOut = info;
    else
        memset(pOut, 0, sizeof(*pOut));
    return 0;
}

// 0x10019A68
BOOL WINAPI DllMain(HINSTANCE /*hInstance*/, DWORD /*dwReason*/, LPVOID /*pReserved*/)
{
    return TRUE;
}
