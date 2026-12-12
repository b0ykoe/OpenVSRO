// CWFileManager.cpp: the plain file system implementation of IFileManager (CWFileManager.h).
// Names are taken relative to m_szCwd (Win32 current directory switched to it first); the open
// files are the DLL's own ids (NewFileId) mapped to CreateFileA handles in m_openFiles.

#include "CWFileManager.h"
#include "FMMessageBox.h"

#include <io.h>
#include <stdlib.h>
#include <string.h>

#include "GFXFileManager/JArchiveFm.h"
#include "FMExePath.h"
#include "FMInfo.h"
#include "SPackObj.h"

// Message texts (CP949, kept byte for byte).
// 0x10032884: "invalid file object."
static const char s_szInvalidFileObject[] =
    "\xC0\xAF\xC8\xBF\xC7\xCF\xC1\xF6 \xBE\xCA\xC0\xBA \xC6\xC4\xC0\xCF \xB0\xB4\xC3\xBC "
    "\xC0\xCC\xB4\xD9.";
// 0x10032C5C: "changing the folder failed."
static const char s_szFolderChangeFailed[] = "\xC6\xFA\xB4\xF5 \xBA\xAF\xB0\xE6 \xBD\xC7\xC6\xD0.";
// 0x10032D54: "opening the file failed."
static const char s_szFileOpenFailed[] = "\xC6\xC4\xC0\xCF \xBF\xAD\xB1\xE2 \xBD\xC7\xC6\xD0.";

enum
{
    CW_CONFIG_LOWER_CASE = 2,       // SetConfig key: refuse names with upper case letters
    CW_FILE_ID_LIMIT     = 0x7FFFFFFF,
    CW_PATH_BUFFER_SIZE  = 520,     // m_szCwd + a name
};

// The error report of every slot: the callback (type 1) first; a message box when there is none
// or it returns 0.
static void ReportError(PFN_FM_CALLBACK pfnCallback, HWND hWnd, const char* pszText,
                        const char* pszCallbackCaption, const char* pszBoxCaption)
{
    if (pfnCallback == NULL || !pfnCallback(1, pszText, pszCallbackCaption))
        FMMessageBox(hWnd, pszText, pszBoxCaption, 0);
}

// m_szCwd after GetCurrentDirectoryA: a trailing backslash added when missing.
static void AddTrailingBackslash(char* pszPath)
{
    if (pszPath[strlen(pszPath) - 1] != '\\')
        strcat(pszPath, "\\");
}

// The original reports a failed Open on the debug output and keeps the name as the caption of
// later messages.
static void ReportOpenFailure(const char* pszDebugName, const char* pszName)
{
    char szDebug[512];
    wsprintfA(szDebug, "FM File(%s)\n", pszDebugName);
    OutputDebugStringA(szDebug);
    strcpy(g_szLastName, pszName);
}

// 0x1000F842
CWFileManager::CWFileManager()
    : m_pInfo(NULL)
{
    InitExePath();
    m_szRoot[0] = '\0';
    m_szCwd[0] = '\0';
    m_pfnCallback = NULL;
    m_nNextFileId = 0;
    m_openFiles.clear();
    m_hWnd = NULL;
    m_bLowerCase = 0;
}

// 0x1000F8B5 (scalar deleting destructor, slot 55); body 0x1000F3E1 (FLIRT-misnamed ~call<...>)
CWFileManager::~CWFileManager()
{
    CloseAllFiles();
    CloseContainer();
}

// 0x1000BDC6
int CWFileManager::GetType()
{
    return 2;
}

// 0x1000BDCA
BOOL CWFileManager::SetConfig(int nKey, int nValue)
{
    if (nKey == CW_CONFIG_LOWER_CASE)
        m_bLowerCase = (nValue != 0);
    return FALSE;
}

// 0x1000BDE5
BOOL CWFileManager::GetConfig(int nKey, int* pnValue)
{
    return FALSE;
}

// 0x1000BDEA
BOOL CWFileManager::CreateContainer(const char* pszName, const char* pszKey)
{
    m_pInfo = RegisterFMInfo(pszName);
    return TRUE;
}

// 0x1000BE04
BOOL CWFileManager::OpenContainer(const char* pszName, const char* pszKey, BYTE nMode)
{
    m_pInfo = RegisterFMInfo(pszName);
    return TRUE;
}

// 0x1000BE1E
BOOL CWFileManager::CloseContainer()
{
    UnregisterFMInfo(m_pInfo);
    m_pInfo = NULL;
    return TRUE;
}

// 0x1000BE35
BOOL CWFileManager::IsOpen()
{
    return TRUE;
}

// 0x1000D794
BOOL CWFileManager::CloseAllFiles()
{
    while (m_openFiles.begin() != m_openFiles.end())
        Close(IntToPtr(m_openFiles.begin()->second.nId));
    return TRUE;
}

// 0x1000CDDF
int CWFileManager::GetOpenFileCount()
{
    return (int)m_openFiles.size();
}

// 0x1000BE39
HANDLE CWFileManager::OpenFindData(FM_FIND_DATA* pData)
{
    return INVALID_HANDLE_VALUE;
}

// 0x1000CDE6
BOOL CWFileManager::OpenArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwAccess,
                                DWORD dwSize)
{
    pArchive->m_bOwnHandle = true;
    pArchive->m_pFileManager = this;
    HANDLE hFile = Open(pszName, dwAccess, dwSize);
    pArchive->m_hFile = hFile;
    pArchive->m_bWrite = (dwAccess & GENERIC_WRITE) != 0;
    // Writing: the buffer is empty; reading: nothing buffered yet.
    pArchive->m_pCur = pArchive->m_bWrite ? pArchive->m_abBuffer : pArchive->m_pEnd;
    return hFile != INVALID_HANDLE_VALUE;
}

// 0x1000F96C
HANDLE CWFileManager::Open(const char* pszName, DWORD dwAccess, DWORD dwSize)
{
    char szFileName[CW_PATH_BUFFER_SIZE];
    strcpy(szFileName, m_szCwd);
    strcat(szFileName, pszName);

    if (m_bLowerCase)
    {
        for (const char* pch = pszName; *pch != '\0'; ++pch)
        {
            if (*pch >= 'A' && *pch <= 'Z')
            {
                ReportOpenFailure(szFileName, pszName);
                return INVALID_HANDLE_VALUE;
            }
        }
    }

    // A double backslash anywhere but at the start (UNC) is refused.
    for (int i = 0; szFileName[i] != '\0'; ++i)
    {
        if (i != 0 && szFileName[i] == '\\' && szFileName[i + 1] == '\\')
        {
            ReportOpenFailure(szFileName, pszName);
            return INVALID_HANDLE_VALUE;
        }
    }

    DWORD dwShareMode = 0;
    DWORD dwCreation;
    if (dwAccess == GENERIC_WRITE)
    {
        dwCreation = CREATE_ALWAYS;
    }
    else
    {
        dwCreation = OPEN_EXISTING;
        dwShareMode = (dwAccess == GENERIC_READ) ? FILE_SHARE_READ : 0;
    }

    HANDLE hFile = CreateFileA(szFileName, dwAccess, dwShareMode, NULL, dwCreation,
                               FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        // Only the first failure of a name is reported.
        if (m_missingFiles.find(std::string(pszName)) == m_missingFiles.end())
        {
            m_missingFiles.insert(std::string(pszName));
            strcpy(g_szLastName, pszName);
            char szDebug[512];
            wsprintfA(szDebug, "FM File(%s)\n", pszName);
            OutputDebugStringA(szDebug);
        }
        return INVALID_HANDLE_VALUE;
    }

    int nId = NewFileId();
    if (nId == -1)
    {
        ReportError(m_pfnCallback, m_hWnd, s_szFileOpenFailed, "false", "");
        CloseHandle(hFile);
        return INVALID_HANDLE_VALUE;
    }

    SOpenFileW& file = m_openFiles[nId];
    file.hFile = hFile;
    // The name below the root (m_szCwd starts with m_szRoot).
    strcpy(file.szName, szFileName + strlen(m_szRoot));
    ++m_pInfo->nOpenFiles;
    return IntToPtr(nId);
}

// 0x1000F427
HANDLE CWFileManager::OpenStub()
{
    return INVALID_HANDLE_VALUE;
}

// 0x1000F42B
int CWFileManager::QueryStub()
{
    return 0;
}

// 0x1000CE77
BOOL CWFileManager::CreateWriteArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwSize)
{
    pArchive->m_bOwnHandle = true;
    pArchive->m_pFileManager = this;
    pArchive->m_bWrite = true;
    HANDLE hFile = CreateWriteFile(pszName, dwSize);
    pArchive->m_hFile = hFile;
    pArchive->m_pCur = pArchive->m_bWrite ? pArchive->m_abBuffer : pArchive->m_pEnd;
    return hFile != INVALID_HANDLE_VALUE;
}

// 0x1000EB28
HANDLE CWFileManager::CreateWriteFile(const char* pszName, DWORD dwSize)
{
    if (!CreateParentDirectories(pszName))
        return INVALID_HANDLE_VALUE;
    return Open(pszName, GENERIC_WRITE, dwSize);
}

// 0x1000BE3F
BOOL CWFileManager::DeleteFile(const char* pszName)
{
    return FALSE;
}

// 0x1000DA37
BOOL CWFileManager::Close(HANDLE hFile)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }

    HANDLE hWin32File = it->second.hFile;
    m_openFiles.erase(it);
    --m_pInfo->nOpenFiles;
    return CloseHandle(hWin32File);
}

// 0x1000DAFA
BOOL CWFileManager::Read(HANDLE hFile, void* pBuffer, DWORD dwSize, DWORD* pdwRead)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        *pdwRead = 0;
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }

    BOOL bResult = ReadFile(it->second.hFile, pBuffer, dwSize, pdwRead, NULL);
    m_pInfo->qwBytesTransferred += *pdwRead;
    return bResult;
}

// 0x1000DBC4
BOOL CWFileManager::Write(HANDLE hFile, const void* pBuffer, DWORD dwSize, DWORD* pdwWritten)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        *pdwWritten = 0;
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }

    BOOL bResult = WriteFile(it->second.hFile, pBuffer, dwSize, pdwWritten, NULL);
    m_pInfo->qwBytesTransferred += *pdwWritten;
    return bResult;
}

// 0x1000BE44
const char* CWFileManager::GetExeDirectory()
{
    return g_szExeDir;
}

// 0x1000BE4A
const char* CWFileManager::GetExeFileName()
{
    return g_szExeName;
}

// 0x1000BE50
LARGE_INTEGER* CWFileManager::GetCurrentDirectoryPos(LARGE_INTEGER* pPos)
{
    pPos->QuadPart = 0;
    return pPos;
}

// 0x1000BE5E
BOOL CWFileManager::SetCurrentDirectoryPos(LARGE_INTEGER pos)
{
    return FALSE;
}

// 0x1000BE63
BOOL CWFileManager::CreateDirectory(const char* pszName)
{
    ::SetCurrentDirectoryA(m_szCwd);
    return ::CreateDirectoryA(pszName, NULL);
}

// 0x1000BE7F
BOOL CWFileManager::RemoveDirectory(const char* pszName)
{
    ::SetCurrentDirectoryA(m_szCwd);
    return ::RemoveDirectoryA(pszName);
}

// 0x1000BE92
BOOL CWFileManager::ResetDirectory()
{
    BOOL bResult = ::SetCurrentDirectoryA(m_szRoot);
    ::GetCurrentDirectoryA(MAX_PATH, m_szCwd);
    AddTrailingBackslash(m_szCwd);

    if (!bResult)
        ReportError(m_pfnCallback, m_hWnd, s_szFolderChangeFailed, "0", "");
    return bResult;
}

// 0x1000BF33
BOOL CWFileManager::SetCurrentDirectory(const char* pszName)
{
    if (*pszName == '\0')
        return TRUE;

    ::SetCurrentDirectoryA(m_szCwd);
    BOOL bResult = ::SetCurrentDirectoryA(pszName);
    ::GetCurrentDirectoryA(MAX_PATH, m_szCwd);
    AddTrailingBackslash(m_szCwd);

    if (!bResult)
        ReportError(m_pfnCallback, m_hWnd, s_szFolderChangeFailed, "0", "");
    return bResult;
}

// 0x1000BFE7
DWORD CWFileManager::GetCurrentDirectory(DWORD cchOut, char* pszOut)
{
    strcpy(pszOut, m_szCwd);
    return (DWORD)strlen(pszOut);
}

// 0x1000C010
BOOL CWFileManager::SetRootDirectory(const char* pszPath)
{
    strcpy(m_szRoot, pszPath);
    strcpy(m_szCwd, pszPath);
    return TRUE;
}

// 0x1000C041
BOOL CWFileManager::GetRootDirectory(char* pszOut)
{
    strcpy(pszOut, m_szRoot);
    return TRUE;
}

// 0x1000C05A
void CWFileManager::ConvertFindData(FM_FIND_DATA* pData)
{
    // The name is cut to szName (90 characters), which ends where findData begins.
    size_t nLength = strlen(pData->findData.cFileName);
    if (nLength >= sizeof(pData->szName))
        nLength = sizeof(pData->szName) - 1;
    memmove(pData->szName, pData->findData.cFileName, nLength);
    pData->szName[nLength] = '\0';

    pData->qwDataPos = 0;
    pData->qwEntryPos = 0;
    pData->dwSize = pData->findData.nFileSizeLow;
    pData->ftCreate = pData->findData.ftCreationTime;
    pData->ftModify = pData->findData.ftLastWriteTime;
    pData->byType = (pData->findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                        ? PACK_OBJ_DIRECTORY : PACK_OBJ_FILE;
}

// 0x1000C0C6
FM_FIND_HANDLE* CWFileManager::FindFirstFile(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                             FM_FIND_DATA* pData)
{
    ::SetCurrentDirectoryA(m_szCwd);
    pHandle->hFind = ::FindFirstFileA(pszPattern, &pData->findData);
    if (pHandle->hFind == INVALID_HANDLE_VALUE)
    {
        pHandle->bFound = 0;
    }
    else
    {
        pHandle->bFound = 1;
        ConvertFindData(pData);
    }
    return pHandle;
}

// 0x1000C12C
BOOL CWFileManager::FindNextFile(FM_FIND_HANDLE* pHandle, FM_FIND_DATA* pData)
{
    if (::FindNextFileA(pHandle->hFind, &pData->findData))
    {
        ConvertFindData(pData);
        return TRUE;
    }

    pHandle->bFound = 0;
    return FALSE;
}

// 0x1000C177
BOOL CWFileManager::FindClose(FM_FIND_HANDLE* pHandle)
{
    ::FindClose(pHandle->hFind);
    return TRUE;
}

// 0x1000DC8E
BOOL CWFileManager::GetFileName(HANDLE hFile, char* pszOut, DWORD cchOut)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }

    const char* pszName = it->second.szName;
    if (strlen(pszName) >= cchOut)
        return FALSE;
    strcpy(pszOut, pszName);
    return TRUE;
}

// 0x1000DD53
DWORD CWFileManager::GetFileSize(HANDLE hFile, DWORD* pdwSizeHigh)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return 0;
    }
    return ::GetFileSize(it->second.hFile, pdwSizeHigh);
}

// 0x1000DDFA
BOOL CWFileManager::GetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }
    return ::GetFileTime(it->second.hFile, pftCreation, NULL, pftLastWrite);
}

// 0x1000DEA6
BOOL CWFileManager::SetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return FALSE;
    }
    return ::SetFileTime(it->second.hFile, pftCreation, NULL, pftLastWrite);
}

// 0x1000DF52
DWORD CWFileManager::Seek(HANDLE hFile, LONG lDistance, DWORD dwMoveMethod)
{
    stdext::hash_map<int, SOpenFileW>::iterator it = m_openFiles.find(PtrToInt(hFile));
    if (it == m_openFiles.end())
    {
        ReportError(m_pfnCallback, m_hWnd, s_szInvalidFileObject, "false", g_szLastName);
        return 0;
    }
    return SetFilePointer(it->second.hFile, lDistance, NULL, dwMoveMethod);
}

// 0x1000C1B6
HWND CWFileManager::GetHwnd()
{
    return m_hWnd;
}

// 0x1000C1BD
HWND CWFileManager::SetHwnd(HWND hWnd)
{
    m_hWnd = hWnd;
    return hWnd;
}

// 0x1000C1CA
PFN_FM_CALLBACK CWFileManager::SetCallback(PFN_FM_CALLBACK pfnCallback)
{
    m_pfnCallback = pfnCallback;
    return pfnCallback;
}

// 0x1000C1D7
BOOL CWFileManager::ImportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                    const char* pszName, BYTE bOverwrite)
{
    return FALSE;
}

// 0x1000C1DC
BOOL CWFileManager::ImportFile(const char* pszSrcDir, const char* pszDstDir,
                               const char* pszFileName, BYTE bOverwrite)
{
    return FALSE;
}

// 0x1000C1E1
BOOL CWFileManager::ExportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                    const char* pszName, BYTE bOverwrite)
{
    return FALSE;
}

// 0x1000C1E6
BOOL CWFileManager::ExportFile(const char* pszSrcDir, const char* pszDstDir,
                               const char* pszFileName, BYTE bOverwrite)
{
    return FALSE;
}

// 0x1000C1EB
int CWFileManager::Access(const char* pszName, int nMode)
{
    char szFileName[CW_PATH_BUFFER_SIZE];
    strcpy(szFileName, m_szCwd);
    strcat(szFileName, pszName);
    return _access(szFileName, nMode);
}

// 0x1000C266
BOOL CWFileManager::RefreshCurrentDirectory()
{
    return FALSE;
}

// 0x1000C269
int CWFileManager::OptionStub(DWORD dwOption)
{
    return 0;
}

// 0x1000C26E
BOOL CWFileManager::LockDirectory(DWORD dwParam)
{
    return FALSE;
}

// 0x1000C273
BOOL CWFileManager::UnlockDirectory()
{
    return FALSE;
}

// 0x1000E322
BOOL CWFileManager::CreateParentDirectories(const char* pszFile)
{
    char szSavedDir[512];
    ::GetCurrentDirectoryA(sizeof(szSavedDir), szSavedDir);

    char szTokens[512];
    char szDirPath[512];
    memset(szTokens, 0, sizeof(szTokens));
    memset(szDirPath, 0, sizeof(szDirPath));

    // The directory part of m_szRoot + pszFile.
    std::string strPath(m_szRoot);
    strPath += pszFile;
    std::string::size_type nSlash = strPath.rfind('\\');
    if (nSlash != std::string::npos)
        strPath = strPath.substr(0, nSlash);

    strcpy(szTokens, strPath.c_str());
    strcpy(szDirPath, strPath.c_str());
    strPath.clear();

    const char szDelimiter[] = "\\";
    char* pszToken = strtok(szTokens, szDelimiter);
    if (pszToken != NULL && strlen(szTokens) > 2 && szTokens[0] == '\\' && szTokens[1] == '\\')
    {
        // UNC: "\\server\share\" is entered, not created.
        strPath += szTokens;
        strPath += '\\';
        pszToken = strtok(NULL, szDelimiter);
        if (pszToken != NULL)
        {
            strPath += pszToken;
            strPath += '\\';
        }

        if (::SetCurrentDirectoryA(strPath.c_str()))
            pszToken = strtok(NULL, szDelimiter);
        else
            pszToken = NULL;
    }

    while (pszToken != NULL)
    {
        strPath += pszToken;
        ::CreateDirectoryA(strPath.c_str(), NULL);
        strPath += "\\";
        pszToken = strtok(NULL, szDelimiter);
    }

    BOOL bExists = ::SetCurrentDirectoryA(szDirPath);
    ::SetCurrentDirectoryA(szSavedDir);
    return bExists;
}

// 0x1000F8D1
int CWFileManager::NewFileId()
{
    do
    {
        if (++m_nNextFileId >= CW_FILE_ID_LIMIT)
            m_nNextFileId = 1;
    } while (m_openFiles.find(m_nNextFileId) != m_openFiles.end());

    // The original copies an uninitialised stack block with only the id set.
    SOpenFileW file;
    memset(&file, 0, sizeof(file));
    file.nId = m_nNextFileId;
    m_openFiles[m_nNextFileId] = file;
    return m_nNextFileId;
}
