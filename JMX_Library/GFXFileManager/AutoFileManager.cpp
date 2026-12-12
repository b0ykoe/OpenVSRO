#include "GFXFileManager/AutoFileManager.h"

#include "BSLib/BSDebug.h"
#include "GFXFileManager/GFXFileManager.h"

// The launcher build (AUTOFILEMANAGER_LAUNCHER) and the server build differ as AutoFileManager.h
// says; the bodies are the same otherwise.

// Not in the original: the file manager shows its errors in a message box when nobody handles
// them. A server without a window gives every manager this handler: logged, and handled.
static int __cdecl LogFileManagerError(int, const char* pszText, const char* pszCaption)
{
    BSMessageBox(NULL, pszText, pszCaption, 0);
    return 1;
}

#ifdef AUTOFILEMANAGER_LAUNCHER

bool CAutoFileManager::LoadDll(AUTOFM_STRING strPath)
{
    if (!FreeDll())
        return false;
    m_hDll = LoadLibraryA(strPath.c_str());
    return m_hDll != NULL;
}

bool CAutoFileManager::FreeDll()
{
    if (m_hDll)
    {
        if (m_nRef)
        {
            BSMessageBox(NULL, "Ref != 0", "FreeDll Fail!", MB_OK);
            return false;
        }
        FreeLibrary(m_hDll);
        m_hDll = NULL;
    }
    return true;
}

IFileManager* CAutoFileManager::CreateObject(AUTOFM_STRING strName, DWORD dwType, int nMode,
                                                DWORD dwOption, const char* pszKey)
{
    if (!m_hDll)
        return NULL;

    IFileManager* pObject = NULL;
    PFN_GFXDLL_CREATE_OBJECT pfnCreate =
        (PFN_GFXDLL_CREATE_OBJECT)GetProcAddress(m_hDll, "GFXDllCreateObject");
    pfnCreate(dwType, &pObject, GFXDLL_INTERFACE_VERSION);
    if (dwOption)
        pObject->SetCallback((PFN_FM_CALLBACK)(DWORD_PTR)dwOption);   // slot 41
    else if (pObject && BSDebugIsHeadless())
        pObject->SetCallback(LogFileManagerError);
    ++m_nRef;

    if (pObject->OpenContainer(strName.c_str(), pszKey, nMode))
        return pObject;

    if (m_hDll && pObject)
        ReleaseObject(pObject);
    return NULL;
}

void CAutoFileManager::ReleaseObject(IFileManager* pObject)
{
    if (m_hDll)
    {
        PFN_GFXDLL_RELEASE_OBJECT pfnRelease =
            (PFN_GFXDLL_RELEASE_OBJECT)GetProcAddress(m_hDll, "GFXDllReleaseObject");
        pfnRelease(pObject);
        --m_nRef;
    }
}

#else // server

// CAutoFileManager::scalar_deleting_dtor (0x9B2DC0): the body of FreeDll without its result.
CAutoFileManager::~CAutoFileManager()
{
    if (m_hDll)
    {
        if (m_nRef)
        {
            BSMessageBox(NULL, "Ref != 0", "FreeDll Fail!", MB_OK);
        }
        else
        {
            FreeLibrary(m_hDll);
            m_hDll = NULL;
        }
    }
}

bool CAutoFileManager::LoadDll(AUTOFM_STRING strPath)
{
    if (m_hDll)
    {
        if (m_nRef)
        {
            BSMessageBox(NULL, "Ref != 0", "FreeDll Fail!", MB_OK);
            return false;
        }
        FreeLibrary(m_hDll);
        m_hDll = NULL;
    }
    m_hDll = LoadLibraryA(strPath.c_str());
    return m_hDll != NULL;
}

IFileManager* CAutoFileManager::CreateObject(DWORD dwOption, AUTOFM_STRING strName,
                                                DWORD dwType, int nMode, const char* pszKey)
{
    if (!m_hDll)
        return NULL;

    IFileManager* pObject = NULL;
    PFN_GFXDLL_CREATE_OBJECT pfnCreate =
        (PFN_GFXDLL_CREATE_OBJECT)GetProcAddress(m_hDll, "GFXDllCreateObject");
    pfnCreate(dwType, &pObject, GFXDLL_INTERFACE_VERSION);
    if (dwOption)
        pObject->SetCallback((PFN_FM_CALLBACK)(DWORD_PTR)dwOption);   // slot 41
    else if (pObject && BSDebugIsHeadless())
        pObject->SetCallback(LogFileManagerError);
    ++m_nRef;
    if (pObject->OpenContainer(strName.c_str(), pszKey, nMode))
        return pObject;

    if (m_hDll && pObject)
    {
        PFN_GFXDLL_RELEASE_OBJECT pfnRelease =
            (PFN_GFXDLL_RELEASE_OBJECT)GetProcAddress(m_hDll, "GFXDllReleaseObject");
        pfnRelease(pObject);
        --m_nRef;
    }
    return NULL;
}

#ifdef SRO_CLIENT
bool CAutoFileManager::FreeDll()
{
    if (m_hDll)
    {
        if (m_nRef)
        {
            BSMessageBox(NULL, "Ref != 0", "FreeDll Fail!", MB_OK);
            return false;
        }
        FreeLibrary(m_hDll);
        m_hDll = NULL;
    }
    return true;
}

void CAutoFileManager::ReleaseObject(IFileManager* pObject)
{
    if (m_hDll)
    {
        PFN_GFXDLL_RELEASE_OBJECT pfnRelease =
            (PFN_GFXDLL_RELEASE_OBJECT)GetProcAddress(m_hDll, "GFXDllReleaseObject");
        pfnRelease(pObject);
        --m_nRef;
    }
}
#endif

#endif
