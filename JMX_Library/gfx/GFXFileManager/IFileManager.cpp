#include <winsock2.h>
#include <windows.h>

#include <string.h>

#include "GFXFileManager/GFXFileManager.h"
#include "FMMessageBox.h"
#include "CFMFile.h"
#include "FM_FILE_DIALOG.h"
#include "FM_FIND_DATA.h"
#include "FM_FIND_HANDLE.h"
#include "FileDialog.h"
#include "SPackObj.h"
#include "resource.h"

// IFileManager.cpp: the four IFileManager slots with a body in the interface itself (47, 48, 51,
// 52; the same functions in the CPFileManager and CWFileManager vtables). The interface is declared
// in GFXFileManager/FileManager.h.

// 0x100017E6 (cdecl): the subdirectories of the current directory, recursively (event 1 with the
// directory's record, then its contents, then event 2), then the files matching pszFilter (event 3);
// no files without a filter.
static void TraverseSubDirs(IFileManager* pManager, PFN_FM_TRAVERSE pfnTraverse,
                            const char* pszFilter, void* pUser)
{
    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;

    pManager->FindFirstFile(&findHandle, "*.*", &findData);
    if (findHandle.bFound)
    {
        do
        {
            if ((findData.byType & PACK_OBJ_DIRECTORY) && findData.szName[0] != '.')
            {
                pfnTraverse(1, &findData, pUser);
                if (pManager->SetCurrentDirectory(findData.szName))
                {
                    TraverseSubDirs(pManager, pfnTraverse, pszFilter, pUser);
                    pManager->SetCurrentDirectory("..");
                }
                pfnTraverse(2, NULL, pUser);
            }
            pManager->FindNextFile(&findHandle, &findData);
        }
        while (findHandle.bFound);
        pManager->FindClose(&findHandle);
    }

    if (pszFilter == NULL)
        return;
    pManager->FindFirstFile(&findHandle, pszFilter, &findData);
    if (findHandle.bFound)
    {
        do
        {
            if (!(findData.byType & PACK_OBJ_DIRECTORY))
                pfnTraverse(3, &findData, pUser);
            pManager->FindNextFile(&findHandle, &findData);
        }
        while (findHandle.bFound);
        pManager->FindClose(&findHandle);
    }
}

// 0x100016FC
BOOL IFileManager::ShowFileDialog(FM_FILE_DIALOG* pDialog)
{
#ifdef OPENVSRO_NO_UI
    (void)pDialog;
    return FALSE;
#else
    if (!IsOpen())
        return FALSE;

    LARGE_INTEGER savedPos;
    GetCurrentDirectoryPos(&savedPos);

    g_FMFile.m_pFM = this;
    g_FMFile.m_bOpen = pDialog->bOpen;
    g_FMFile.m_bAllowSubDir = pDialog->bAllowSubDir;
    g_FMFile.m_param = *pDialog;

    // The dialog procedure makes the dialog the owner of the manager's message boxes; the old
    // owner comes back afterwards.
    HMODULE hModule = GetModuleHandleA("GFXFileManager.dll");
    HWND hOldWnd = GetHwnd();
    INT_PTR nResult = DialogBoxParamA(hModule, MAKEINTRESOURCEA(IDD_FILE_DIALOG), pDialog->hOwner,
                                      DialogFunc, 0);
    SetHwnd(hOldWnd);
    g_FMFile.m_pFM = NULL;

    BOOL bChosen = FALSE;
    if (nResult == IDOK)
    {
        if (pDialog->pszOutDir != NULL)
            strcpy(pDialog->pszOutDir, g_FMFile.m_szDirPath);
        if (pDialog->pszOutFile != NULL)
            strcpy(pDialog->pszOutFile, g_FMFile.m_szFileName);
        bChosen = TRUE;
    }
    if (pDialog->bRestoreDir || !bChosen)
        SetCurrentDirectoryPos(savedPos);
    return bChosen;
#endif
}

// 0x10001950
BOOL IFileManager::TraverseDirectory(PFN_FM_TRAVERSE pfnTraverse, const char* pszFilter,
                                     void* pUser)
{
    LARGE_INTEGER savedPos;
    GetCurrentDirectoryPos(&savedPos);
    pfnTraverse(0, NULL, pUser);
    TraverseSubDirs(this, pfnTraverse, pszFilter, pUser);
    SetCurrentDirectoryPos(savedPos);
    return TRUE;
}

// 0x10001994
DWORD IFileManager::GetVersion()
{
    return GFXDLL_INTERFACE_VERSION;
}

// 0x1000199A
BOOL IFileManager::CheckVersion(DWORD dwVersion)
{
    if (dwVersion == GFXDLL_INTERFACE_VERSION)
        return TRUE;

    char szText[256];
    wsprintfA(szText, "Dll Version(%x)\nNecessary Version(%x)", GFXDLL_INTERFACE_VERSION,
              dwVersion);
    FMMessageBox(NULL, szText, "Invalid Version(GFXFileManager.dll(Check Version))", 0);
    return FALSE;
}
