#include "CPFileManager.h"
#include "FMMessageBox.h"

#include <stdlib.h>
#include <string.h>

#include "FMExePath.h"
#include "FMInfo.h"
#include "PackPath.h"
#include "CAlloc.h"
#include "GFXFileManager/JArchiveFm.h"
#include "SFMInfo.h"
#include "SLockEnumContext.h"

// CPFileManager.cpp: the pack container itself (create / open / close, header, entry I/O through
// the page cache), the directory and find members and the small IFileManager slots. The message
// texts are the original cp949 bytes (Korean), written as escapes; the comments give the English.
// Every error is first offered to m_pfnCallback (nType 1 = error message, 0 = assertion); when
// there is no callback or it returns 0 a MessageBoxA owned by m_hWnd shows it.

// 0x1000BAF0
CPFileManager::CPFileManager()
{
    // m_qwCurDirPos, m_qwIoPos, m_qwFileSize, m_bFreeMapDirty, m_dwFreeMapTick and the entry
    // reader / writer stay uninitialised as in the original: CreateContainer / OpenContainer set
    // them before any use.
    m_pInfo = NULL;
    InitExePath();
    m_hFile = INVALID_HANDLE_VALUE;
    m_bWritable = 0;
    m_bWriteFileOpen = 0;
    m_pfnCallback = NULL;
    m_nNextFileId = 0;
    m_openFiles.clear();
    m_cache.m_pOwner = this;
    m_cache.SetLimit(10);
    m_hWnd = NULL;
    m_bLocked = 0;
}

// 0x1000BBB1 (FLIRT-misnamed ~SchedulerBase); scalar deleting destructor 0x1000BCA8 (slot 55).
CPFileManager::~CPFileManager()
{
    CloseContainer();
}

// 0x10003B31
int CPFileManager::GetType()
{
    return 1;
}

// 0x10003FED
BOOL CPFileManager::SetConfig(int nKey, int nValue)
{
    if (nKey != 1)
        return FALSE;
    m_cache.SetLimit(nValue);
    return TRUE;
}

// 0x1000400D
BOOL CPFileManager::GetConfig(int nKey, int* pnValue)
{
    if (nKey != 1)
        return FALSE;
    *pnValue = m_cache.m_nLimit;
    return TRUE;
}

// 0x10005BD6
BOOL CPFileManager::CreateContainer(const char* pszName, const char* pszKey)
{
    CloseContainer();
    m_hFile = ::CreateFileA(pszName, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                            FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (m_hFile == INVALID_HANDLE_VALUE)
    {
        // "The pack file cannot be created."
        const char* pszText = "\xc6\xd1 \xc6\xc4\xc0\xcf\xc0\xbb \xb8\xb8\xb5\xe9\xbc\xf6 \xbe\xf8\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }
    WriteNewHeader(pszKey);
    m_pInfo = RegisterFMInfo(pszName);
    m_bWritable = 1;
    m_bWriteFileOpen = 0;
    return TRUE;
}

// 0x10005C7A
BOOL CPFileManager::OpenContainer(const char* pszName, const char* pszKey, BYTE nMode)
{
    CloseContainer();
    if (nMode)
        m_hFile = ::CreateFileA(pszName, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                                FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_ARCHIVE, NULL);
    else
        m_hFile = ::CreateFileA(pszName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (m_hFile == INVALID_HANDLE_VALUE)
    {
        // "The pack file cannot be opened." (the box caption is the container name)
        const char* pszText = "\xc6\xd1 \xc6\xc4\xc0\xcf\xc0\xbb \xbf\xad\xbc\xf6 \xbe\xf8\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, pszName, 0);
        return FALSE;
    }
    m_pInfo = RegisterFMInfo(pszName);
    if (!ReadHeader(pszKey))
    {
        CloseContainer();
        return FALSE;
    }
    m_bWritable = nMode;
    m_bWriteFileOpen = 0;
    return TRUE;
}

// 0x1000B1F2
BOOL CPFileManager::CloseContainer()
{
    ClearFreeSpaceMap();
    CloseAllFiles();
    m_cache.Clear();
    if (m_hFile != INVALID_HANDLE_VALUE)
    {
        UnregisterFMInfo(m_pInfo);
        m_pInfo = NULL;
        ::CloseHandle(m_hFile);
    }
    m_hFile = INVALID_HANDLE_VALUE;
    m_bLocked = 0;
    m_lockCache.clear();
    m_qwFileSize = 0;
    return TRUE;
}

// 0x1000402A
BOOL CPFileManager::IsOpen()
{
    return m_hFile != INVALID_HANDLE_VALUE;
}

// 0x10004037
const char* CPFileManager::GetExeDirectory()
{
    return g_szExeDir;
}

// 0x1000403D
const char* CPFileManager::GetExeFileName()
{
    return g_szExeName;
}

// 0x10004043
LARGE_INTEGER* CPFileManager::GetCurrentDirectoryPos(LARGE_INTEGER* pPos)
{
    pPos->QuadPart = m_qwCurDirPos;
    return pPos;
}

// 0x1000405B
BOOL CPFileManager::SetCurrentDirectoryPos(LARGE_INTEGER pos)
{
    m_qwCurDirPos = pos.QuadPart;
    return TRUE;
}

// 0x1000B899
BOOL CPFileManager::CreateDirectory(const char* pszName)
{
    if (!m_bWritable)
    {
        // "Opened in read mode: CreateDirectory is not possible."
        const char* pszText = "\xc0\xd0\xb1\xe2 \xb8\xf0\xb5\xe5\xb7\xce \xbf\xc0\xc7\xc2 \xc7\xcf\xb8\xe9 CreateDirectory \xc7\xd2\xbc\xf6 \xbe\xf8\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }
    if (strlen(pszName) >= PACK_NAME_MAX)
        return FALSE;
    if (pszName[0] == '.')
    {
        // ". characters cannot make a folder."
        const char* pszText = ". \xb9\xae\xc0\xda\xb4\xc2 \xc6\xfa\xb4\xf5 \xb8\xb8\xb5\xe9\xbc\xf6 \xbe\xf8\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, pszName, &findData);
    FindClose(&findHandle);
    if (findHandle.bFound)
    {
        // "A folder of the same name already exists."
        const char* pszText = "\xb0\xb0\xc0\xba \xc0\xcc\xb8\xa7\xc0\xc7 \xc6\xfa\xb4\xf5\xb0\xa1 \xc0\xcc\xb9\xcc \xc1\xb8\xc0\xe7 \xc7\xd1\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }

    // The free entry keeps its qwNextChain (it may be the last entry of its block).
    SPackObj obj;
    memset(&obj, 0, sizeof(obj));
    const unsigned __int64 qwEntryPos = AllocDirEntry(&obj);
    if (qwEntryPos == 0)
        return FALSE;

    FILETIME ftNow;
    GetSystemTimeAsFileTime(&ftNow);
    obj.ftCreate = ftNow;
    obj.ftModify = ftNow;
    obj.byType = PACK_OBJ_DIRECTORY;
    const unsigned __int64 qwBlockPos = AllocateSpace(PACK_DIR_BLOCK_SIZE);
    strcpy(obj.szName, pszName);
    m_qwIoPos = qwEntryPos;
    obj.qwPos = qwBlockPos;
    (this->*m_pfnWriteObj)(&obj);

    // The new block: ".", ".." and 18 empty entries.
    obj.qwNextChain = 0;
    m_qwIoPos = qwBlockPos;
    strcpy(obj.szName, ".");
    obj.qwPos = qwBlockPos;
    (this->*m_pfnWriteObj)(&obj);
    strcpy(obj.szName, "..");
    obj.qwPos = m_qwCurDirPos;
    (this->*m_pfnWriteObj)(&obj);
    memset(&obj, 0, sizeof(obj));
    for (int i = 0; i < PACK_DIR_ENTRIES - 2; ++i)
        (this->*m_pfnWriteObj)(&obj);
    return TRUE;
}

// 0x10005D3B
BOOL CPFileManager::RemoveDirectory(const char* pszName)
{
    if (!m_bWritable)
    {
        // "Opened in read mode, RemoveDirectory is not possible." (the original says "write mode")
        const char* pszText = "\xc0\xd0\xb1\xe2 \xb8\xf0\xb5\xe5\xb7\xce \xbf\xc0\xc7\xc2 \xc7\xcf\xb8\xe9 RemoveDirectory \xc7\xd2\xbc\xf6 \xbe\xf8\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }
    if (pszName[0] == '.')
        return FALSE;

    CAutoSavePath savePath(&m_qwCurDirPos);
    if (strcmp("*.*", pszName) == 0)
        return DeleteDirectoryContents();

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, pszName, &findData);
    FindClose(&findHandle);
    if (!findHandle.bFound)
    {
        // "Tried to remove a folder that does not exist."
        const char* pszText = "\xc1\xb8\xc0\xe7 \xc7\xcf\xc1\xf6 \xbe\xca\xb4\xc2 \xc6\xfa\xb4\xf5\xb8\xa6 \xc1\xf6\xbf\xef\xb7\xc1\xb0\xed \xbd\xc3\xb5\xb5 \xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }
    if (!SetCurrentDirectory(pszName))
    {
        // "Moving into the sub folder failed."
        const char* pszText = "\xc7\xcf\xc0\xa7 \xc6\xfa\xb4\xf5\xb7\xce \xc0\xcc\xb5\xbf \xbd\xc7\xc6\xd0.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "false", 0);
        return FALSE;
    }

    const BOOL bResult = DeleteDirectoryContents();
    if (bResult == TRUE)
    {
        // The directory's entry cleared; its blocks are not returned to the free-space map.
        SPackObj obj;
        memset(&obj, 0, sizeof(obj));
        m_qwIoPos = findData.qwEntryPos;
        (this->*m_pfnReadObj)(&obj);
        const unsigned __int64 qwNextChain = obj.qwNextChain;
        memset(&obj, 0, sizeof(obj));
        obj.qwNextChain = qwNextChain;
        m_qwIoPos = findData.qwEntryPos;
        (this->*m_pfnWriteObj)(&obj);
    }
    return bResult;
}

// 0x10004075
BOOL CPFileManager::ResetDirectory()
{
    m_qwCurDirPos = PACK_ROOT_DIR_POS;
    return TRUE;
}

// 0x1000408A
BOOL CPFileManager::SetCurrentDirectory(const char* pszName)
{
    if (m_bLocked)
    {
        // "Folder LOCK is set but SetCurrentDirectory was tried." (the original says "is not set")
        const char* pszText = "\xc6\xfa\xb4\xf5 LOCK \xc0\xcc \xb0\xc9\xb7\xc1 \xc0\xd6\xb4\xc2\xb5\xa5 SetCurrentDirectory \xbd\xc3\xb5\xb5 \xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }

    const unsigned __int64 qwSavedPos = m_qwCurDirPos;
    const char* pszRest = pszName;
    char szToken[MAX_PATH];
    for (;;)
    {
        NextPathToken(&pszRest, szToken);
        if (strlen(pszRest) == 0 && strlen(szToken) == 0)
            return TRUE;
        if (strlen(szToken) == 0)
            continue;
        if (_stricmp("Z:\\", szToken) == 0)
        {
            m_qwCurDirPos = PACK_ROOT_DIR_POS;
            continue;
        }

        FM_FIND_HANDLE findHandle;
        FM_FIND_DATA findData;
        FindFirstFile(&findHandle, szToken, &findData);
        FindClose(&findHandle);
        if (!findHandle.bFound || findData.byType != PACK_OBJ_DIRECTORY)
            break;
        m_qwCurDirPos = findData.qwDataPos;
    }

    m_qwCurDirPos = qwSavedPos;
    // "Changing the folder failed."
    const char* pszText = "\xc6\xfa\xb4\xf5 \xba\xaf\xb0\xe6 \xbd\xc7\xc6\xd0 \xc7\xdf\xb4\xd9.";
    if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
        FMMessageBox(m_hWnd, pszText, "", 0);
    return FALSE;
}

// 0x10004249
DWORD CPFileManager::GetCurrentDirectory(DWORD cchOut, char* pszOut)
{
    const unsigned __int64 qwSavedPos = m_qwCurDirPos;
    char szPath[MAX_PATH];
    char szTemp[MAX_PATH];
    szPath[0] = 0;

    // Up through the ".." entries; in each parent the entry whose block is the child's gives the
    // next name (prepended).
    for (;;)
    {
        const unsigned __int64 qwChildPos = m_qwCurDirPos;
        if (qwChildPos == PACK_ROOT_DIR_POS)
            break;
        if (!SetCurrentDirectory(".."))
            break;

        FM_FIND_HANDLE findHandle;
        FM_FIND_DATA findData;
        FindFirstFile(&findHandle, "*.*", &findData);
        while (findHandle.bFound)
        {
            if (findData.byType == PACK_OBJ_DIRECTORY && findData.qwDataPos == qwChildPos)
            {
                strcpy(szTemp, findData.szName);
                strcat(szTemp, "\\");
                strcat(szTemp, szPath);
                strcpy(szPath, szTemp);
                break;
            }
            FindNextFile(&findHandle, &findData);
        }
        FindClose(&findHandle);
    }

    strcpy(szTemp, "Z:\\");
    strcat(szTemp, szPath);
    strcpy(szPath, szTemp);

    DWORD cchPath = 0;
    if (strlen(szPath) >= cchOut)
    {
        if (cchOut)
            pszOut[0] = 0;
    }
    else
    {
        strcpy(pszOut, szPath);
        cchPath = (DWORD)strlen(szPath);
    }
    m_qwCurDirPos = qwSavedPos;
    return cchPath;
}

// 0x10004468
DWORD CPFileManager::GetDirectoryPath(DWORD cchOut, char* pszOut)
{
    const unsigned __int64 qwSavedPos = m_qwCurDirPos;
    char szPath[MAX_PATH];
    char szTemp[MAX_PATH + 1];
    szPath[0] = 0;

    // As GetCurrentDirectory, without the "Z:\" prefix.
    unsigned __int64 qwChildPos = m_qwCurDirPos;
    if (qwChildPos != PACK_ROOT_DIR_POS)
    {
        while (SetCurrentDirectory(".."))
        {
            FM_FIND_HANDLE findHandle;
            FM_FIND_DATA findData;
            FindFirstFile(&findHandle, "*.*", &findData);
            while (findHandle.bFound)
            {
                if (findData.byType == PACK_OBJ_DIRECTORY && findData.qwDataPos == qwChildPos)
                {
                    strcpy(szTemp, findData.szName);
                    strcat(szTemp, "\\");
                    strcat(szTemp, szPath);
                    strcpy(szPath, szTemp);
                    break;
                }
                FindNextFile(&findHandle, &findData);
            }
            FindClose(&findHandle);
            qwChildPos = m_qwCurDirPos;
            if (qwChildPos == PACK_ROOT_DIR_POS)
                break;
        }
    }

    DWORD cchPath = 0;
    if (strlen(szPath) >= cchOut)
    {
        if (cchOut)
            pszOut[0] = 0;
    }
    else
    {
        strcpy(pszOut, szPath);
        cchPath = (DWORD)strlen(szPath);
    }
    m_qwCurDirPos = qwSavedPos;
    return cchPath;
}

// 0x1000464A
BOOL CPFileManager::MakeDirectoryPath(const char* pszPath)
{
    const char* pszRest = pszPath;
    char szToken[MAX_PATH];
    const char* pszText = NULL;
    for (;;)
    {
        NextPathToken(&pszRest, szToken);
        if (strlen(pszRest) == 0 && strlen(szToken) == 0)
            return TRUE;
        if (strlen(szToken) == 0)
            continue;
        if (_stricmp("Z:\\", szToken) == 0)
        {
            m_qwCurDirPos = PACK_ROOT_DIR_POS;
            continue;
        }

        FM_FIND_HANDLE findHandle;
        FM_FIND_DATA findData;
        FindFirstFile(&findHandle, szToken, &findData);
        FindClose(&findHandle);
        if (findHandle.bFound)
        {
            if (findData.byType == PACK_OBJ_DIRECTORY)
            {
                m_qwCurDirPos = findData.qwDataPos;
                continue;
            }
            if (findData.byType != PACK_OBJ_FILE)
            {
                // "An entry of the same name cannot be used as a folder." (the original text is cut:
                // "Of the same name ... did.")
                pszText = "\xb0\xb0\xc0\xba \xc0\xcc\xb8\xa7\xc0\xc7 \xc7\xd7\xb8\xf1\xc0\xba \xc6\xfa\xb4\xf5\xb7\xce \xbe\xb5\xbc\xf6 \xbe\xf8\xb4\xd9.";
                break;
            }
            // A file stands where the directory goes: deleted first.
            if (!DeleteFile(szToken))
            {
                // "A file where the folder is to be made could not be deleted."
                pszText = "\xc6\xfa\xb4\xf5\xb7\xce \xb8\xb8\xb5\xe9\xbe\xee\xc1\xfa \xc6\xc4\xc0\xcf\xc0\xcc \xc0\xd6\xbe\xee\xbc\xad \xc1\xf6\xbf\xef\xb7\xc1\xb0\xed \xc7\xcf\xb4\xc2\xb5\xa5 \xbd\xc7\xc6\xd0.";
                break;
            }
        }
        if (!CreateDirectory(szToken))
        {
            // "Creating the folder failed."
            pszText = "\xc6\xfa\xb4\xf5 \xbb\xfd\xbc\xba \xbd\xc7\xc6\xd0.";
            break;
        }
        if (!SetCurrentDirectory(szToken))
        {
            // "Moving into the new folder failed!"
            pszText = "\xb8\xb8\xb5\xe7 \xc6\xfa\xb4\xf5\xb7\xce \xc0\xcc\xb5\xbf \xbd\xc7\xc6\xd0!";
            break;
        }
    }

    if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
        FMMessageBox(m_hWnd, pszText, "", 0);
    return FALSE;
}

// 0x1000484C
BOOL CPFileManager::SetRootDirectory(const char* pszPath)
{
    strcpy(m_szRootDir, pszPath);
    return TRUE;
}

// 0x10004868
BOOL CPFileManager::GetRootDirectory(char* pszOut)
{
    strcpy(pszOut, m_szRootDir);
    return TRUE;
}

// 0x1000490A
FM_FIND_HANDLE* CPFileManager::FindFirstFile(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                             FM_FIND_DATA* pData)
{
    pHandle->bFound = 1;
    pHandle->bMatchAll = 0;
    pHandle->qwDirPos = m_qwCurDirPos;
    pHandle->qwBlockStart = m_qwCurDirPos;
    pHandle->qwCursor = m_qwCurDirPos;
    strcpy(pHandle->szPattern, pszPattern);
    ParseFindPattern(pHandle->szPattern, &pHandle->pattern);
    FindNextFile(pHandle, pData);
    return pHandle;
}

// 0x10004884
FM_FIND_HANDLE* CPFileManager::InitFindHandle(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                              FM_FIND_DATA* pData)
{
    pHandle->bFound = 1;
    pHandle->bMatchAll = 1;
    pHandle->qwDirPos = m_qwCurDirPos;
    pHandle->qwBlockStart = m_qwCurDirPos;
    pHandle->qwCursor = m_qwCurDirPos;
    strcpy(pHandle->szPattern, pszPattern);
    ParseFindPattern(pHandle->szPattern, &pHandle->pattern);
    FindNextFile(pHandle, pData);
    return pHandle;
}

// 0x10005F89
BOOL CPFileManager::FindNextFile(FM_FIND_HANDLE* pHandle, FM_FIND_DATA* pData)
{
    pHandle->bChained = 0;
    if (!pHandle->bFound)
    {
        // "Tried again a search that has already ended."
        const char* pszText = "\xc0\xcc\xb9\xcc \xb3\xa1\xc0\xcc\xb3\xad \xb0\xcb\xbb\xf6\xc0\xbb \xb4\xd9\xbd\xc3 \xbd\xc3\xb5\xb5 \xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }
    pHandle->bFound = 0;
    if ((__int64)(pHandle->qwCursor - pHandle->qwBlockStart) >= PACK_DIR_BLOCK_SIZE)
        return FALSE;

    m_qwIoPos = pHandle->qwCursor;
    SPackObj obj;
    memset(&obj, 0, sizeof(obj));
    do
    {
        (this->*m_pfnReadObj)(&obj);
        if (obj.byType != PACK_OBJ_EMPTY)
        {
            SFindPattern entryName;
            ParseFindPattern(obj.szName, &entryName);
            if (MatchFindPattern(&pHandle->pattern, &entryName) == 0)
                pHandle->bFound = 1;
        }
        if (pHandle->bMatchAll)
            pHandle->bFound = 1;
        if (pHandle->bFound)
        {
            strcpy(pData->szName, obj.szName);
            pData->dwSize = obj.dwSize;
            pData->ftCreate = obj.ftCreate;
            pData->ftModify = obj.ftModify;
            pData->qwDataPos = obj.qwPos;
            pData->qwEntryPos = m_qwIoPos - sizeof(SPackObj);
            pData->byType = obj.byType;
        }

        // Past the last entry of the block: on to the next block of the directory.
        pHandle->qwCursor += sizeof(SPackObj);
        if ((__int64)(pHandle->qwCursor - pHandle->qwBlockStart) >= PACK_DIR_BLOCK_SIZE)
        {
            if (obj.qwNextChain == 0)
                return pHandle->bFound;
            pHandle->qwBlockStart = obj.qwNextChain;
            pHandle->qwCursor = obj.qwNextChain;
            pHandle->bChained = 1;
            m_qwIoPos = obj.qwNextChain;
        }
    }
    while (!pHandle->bFound);
    return pHandle->bFound;
}

// 0x10004990
BOOL CPFileManager::FindClose(FM_FIND_HANDLE* pHandle)
{
    return TRUE;
}

// 0x10003F21
BOOL CPFileManager::DeleteDirectoryContents()
{
    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, "*.*", &findData);
    while (findHandle.bFound)
    {
        if (findData.byType == PACK_OBJ_DIRECTORY)
        {
            if (findData.szName[0] != '.' && !RemoveDirectory(findData.szName))
            {
                FindClose(&findHandle);
                return FALSE;
            }
        }
        else if (findData.byType == PACK_OBJ_FILE && !DeleteFile(findData.szName))
        {
            FindClose(&findHandle);
            return FALSE;
        }
        FindNextFile(&findHandle, &findData);
    }
    FindClose(&findHandle);
    return TRUE;
}

// 0x10010804
HWND CPFileManager::GetHwnd()
{
    return m_hWnd;
}

// 0x1001080B
HWND CPFileManager::SetHwnd(HWND hWnd)
{
    m_hWnd = hWnd;
    return hWnd;
}

// 0x10010818
PFN_FM_CALLBACK CPFileManager::SetCallback(PFN_FM_CALLBACK pfnCallback)
{
    m_pfnCallback = pfnCallback;
    return pfnCallback;
}

// 0x10004996
int __cdecl CPFileManager::SilentCallback(int nType, const char* pszText, const char* pszCaption)
{
    return nType == 1;
}

// 0x100049A4
int CPFileManager::Access(const char* pszName, int nMode)
{
    const PFN_FM_CALLBACK pfnSaved = m_pfnCallback;
    SetCallback(&CPFileManager::SilentCallback);

    HANDLE hFile = INVALID_HANDLE_VALUE;
    switch (nMode)
    {
    case 0:
    case 2:
        hFile = Open(pszName, GENERIC_READ, 0);
        break;
    case 4:
        hFile = Open(pszName, GENERIC_WRITE, 0);
        break;
    case 6:
        hFile = Open(pszName, GENERIC_READ | GENERIC_WRITE, 0);
        break;
    }
    if (hFile != INVALID_HANDLE_VALUE)
        Close(hFile);

    m_pfnCallback = pfnSaved;
    return hFile != INVALID_HANDLE_VALUE ? 0 : -1;
}

// 0x100110FD
BOOL CPFileManager::RefreshCurrentDirectory()
{
    if (!IsOpen() || GetOpenFileCount())
        return FALSE;
    char szPath[MAX_PATH + 4];
    GetCurrentDirectory(MAX_PATH, szPath);
    SetCurrentDirectory(szPath);
    return TRUE;
}

// 0x1001115C
int CPFileManager::OptionStub(DWORD dwOption)
{
    return 0;
}

// --- header ----------------------------------------------------------------------------------

// 0x1000588D
BOOL CPFileManager::WriteNewHeader(const char* pszKey)
{
    ResetIoPos();
    memset(&m_header, 0, sizeof(m_header));
    strcpy(m_header.szSignature, "JoyMax File Manager!\n");
    m_header.dwVersion = PACK_VERSION;
    if (pszKey && strlen(pszKey))
    {
        m_header.bEncrypted = 1;
        m_blowFish.Initialize((const BYTE*)pszKey, (int)strlen(pszKey));
        BYTE abCheck[16];
        m_blowFish.Encode((const BYTE*)"Joymax Pak File", abCheck, sizeof(abCheck));
        memcpy(m_header.abKeyCheck, abCheck, sizeof(m_header.abKeyCheck));
        m_pfnReadObj = &CPFileManager::ReadObjEncrypted;
        m_pfnWriteObj = &CPFileManager::WriteObjEncrypted;
    }
    else
    {
        m_pfnReadObj = &CPFileManager::ReadObjPlain;
        m_pfnWriteObj = &CPFileManager::WriteObjPlain;
    }
    DWORD cbWritten;
    WriteRaw(&m_header, sizeof(m_header), &cbWritten);

    // The root block right after the header: "." and 19 empty entries.
    SPackObj obj;
    memset(&obj, 0, sizeof(obj));
    FILETIME ftNow;
    GetSystemTimeAsFileTime(&ftNow);
    obj.ftCreate = ftNow;
    obj.ftModify = ftNow;
    obj.byType = PACK_OBJ_DIRECTORY;
    strcpy(obj.szName, ".");
    obj.qwPos = PACK_ROOT_DIR_POS;
    (this->*m_pfnWriteObj)(&obj);
    memset(&obj, 0, sizeof(obj));
    for (int i = 0; i < PACK_DIR_ENTRIES - 1; ++i)
        (this->*m_pfnWriteObj)(&obj);

    ResetDirectory();
    return TRUE;
}

// 0x10005A01
BOOL CPFileManager::ReadHeader(const char* pszKey)
{
    ResetIoPos();
    memset(&m_header, 0, sizeof(m_header));
    DWORD cbRead;
    ReadRaw(&m_header, sizeof(m_header), &cbRead);

    const char* pszText = NULL;
    if (_stricmp("JoyMax File Manager!\n", m_header.szSignature) != 0)
    {
        // "The file ID is wrong, cannot open."
        pszText = "\xc6\xc4\xc0\xcf ID\xb0\xa1 \xc6\xb2\xb7\xc1\xbc\xad \xbf\xad\xbc\xf6 \xbe\xf8\xb4\xd9.";
    }
    else if (m_header.dwVersion != PACK_VERSION)
    {
        // "The file Version is wrong, cannot open."
        pszText = "\xc6\xc4\xc0\xcf Version\xb0\xa1 \xc6\xb2\xb7\xc1\xbc\xad \xbf\xad\xbc\xf6 \xbe\xf8\xb4\xd9.";
    }
    else if (m_header.bEncrypted)
    {
        if (pszKey == NULL || strlen(pszKey) == 0)
        {
            // "A password is needed."
            pszText = "\xbe\xcf\xc8\xa3\xb0\xa1 \xc7\xca\xbf\xe4 \xc7\xd5\xb4\xcf\xb4\xd9.";
        }
        else
        {
            m_blowFish.Initialize((const BYTE*)pszKey, (int)strlen(pszKey));
            BYTE abCheck[16];
            m_blowFish.Encode((const BYTE*)"Joymax Pak File", abCheck, sizeof(abCheck));
            if (memcmp(m_header.abKeyCheck, abCheck, sizeof(m_header.abKeyCheck)) != 0)
            {
                // "The password is wrong."
                pszText = "\xbe\xcf\xc8\xa3\xb0\xa1 \xc6\xb2\xb8\xb3\xb4\xcf\xb4\xd9.";
            }
            else
            {
                m_pfnReadObj = &CPFileManager::ReadObjEncrypted;
                m_pfnWriteObj = &CPFileManager::WriteObjEncrypted;
            }
        }
    }
    else
    {
        m_pfnReadObj = &CPFileManager::ReadObjPlain;
        m_pfnWriteObj = &CPFileManager::WriteObjPlain;
    }
    if (pszText)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, pszText, "false"))
            FMMessageBox(m_hWnd, pszText, "", 0);
        return FALSE;
    }

    ResetDirectory();
    ULARGE_INTEGER fileSize;
    fileSize.LowPart = ::GetFileSize(m_hFile, &fileSize.HighPart);
    m_qwFileSize = fileSize.QuadPart;
    return TRUE;
}

// --- directory entries -----------------------------------------------------------------------

// 0x10005665
void CPFileManager::ReadObjPlain(SPackObj* pObj)
{
    DWORD cbRead = 0;
    ReadRaw(pObj, sizeof(SPackObj), &cbRead);
    if (cbRead != sizeof(SPackObj))
    {
        // "Could not read a pack object's size."
        const char* pszText = "\xc6\xd1 \xbf\xc0\xba\xea\xc1\xa7\xc6\xae \xc5\xa9\xb1\xe2 \xb8\xb8\xc5\xad \xc0\xd0\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "dwRead == sizeof(SPackObj)"))
            FMMessageBox(m_hWnd, pszText, "dwRead == sizeof(SPackObj)", 0);
    }
}

// 0x100056C9
void CPFileManager::WriteObjPlain(const SPackObj* pObj)
{
    DWORD cbWritten = 0;
    WriteRaw(pObj, sizeof(SPackObj), &cbWritten);
    if (cbWritten != sizeof(SPackObj))
    {
        // "Could not write a pack object's size."
        const char* pszText = "\xc6\xd1 \xbf\xc0\xba\xea\xc1\xa7\xc6\xae \xc5\xa9\xb1\xe2 \xb8\xb8\xc5\xad \xbe\xb2\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "dwWrite == sizeof(SPackObj)"))
            FMMessageBox(m_hWnd, pszText, "dwWrite == sizeof(SPackObj)", 0);
    }
}

// 0x1000572D
void CPFileManager::ReadObjEncrypted(SPackObj* pObj)
{
    BYTE abCipher[sizeof(SPackObj)];
    memset(abCipher, 0, sizeof(abCipher));
    DWORD cbRead = 0;
    ReadRaw(abCipher, sizeof(abCipher), &cbRead);
    m_blowFish.Decode(abCipher, (BYTE*)pObj, sizeof(abCipher));
    if (cbRead != sizeof(SPackObj))
    {
        // "Could not read a pack object's size."
        const char* pszText = "\xc6\xd1 \xbf\xc0\xba\xea\xc1\xa7\xc6\xae \xc5\xa9\xb1\xe2 \xb8\xb8\xc5\xad \xc0\xd0\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "dwRead == sizeof(SPackObj)"))
            FMMessageBox(m_hWnd, pszText, "dwRead == sizeof(SPackObj)", 0);
    }
}

// 0x100057DD
void CPFileManager::WriteObjEncrypted(const SPackObj* pObj)
{
    BYTE abCipher[sizeof(SPackObj)];
    memset(abCipher, 0, sizeof(abCipher));
    m_blowFish.Encode((const BYTE*)pObj, abCipher, sizeof(abCipher));
    DWORD cbWritten = 0;
    WriteRaw(abCipher, sizeof(abCipher), &cbWritten);
    if (cbWritten != sizeof(SPackObj))
    {
        // "Could not write a pack object's size."
        const char* pszText = "\xc6\xd1 \xbf\xc0\xba\xea\xc1\xa7\xc6\xae \xc5\xa9\xb1\xe2 \xb8\xb8\xc5\xad \xbe\xb2\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "dwWrite == sizeof(SPackObj)"))
            FMMessageBox(m_hWnd, pszText, "dwWrite == sizeof(SPackObj)", 0);
    }
}

// --- raw I/O through the page cache ----------------------------------------------------------

// 0x10003B35
void CPFileManager::WriteCachePage(SCachePage* pPage)
{
    LARGE_INTEGER pagePos;
    pagePos.QuadPart = (__int64)(DWORD)pPage->nIndex << CACHE_PAGE_SHIFT;
    ::SetFilePointer(m_hFile, (LONG)pagePos.LowPart, &pagePos.HighPart, FILE_BEGIN);
    DWORD cbWritten;
    ::WriteFile(m_hFile, pPage->abData, CACHE_PAGE_SIZE, &cbWritten, NULL);
    if (cbWritten != CACHE_PAGE_SIZE)
    {
        // "Could not save to the file."
        const char* pszText = "\xc6\xc4\xc0\xcf\xbf\xa1 \xc0\xfa\xc0\xe5 \xc7\xcf\xc1\xf6 \xb8\xf8\xc7\xdf\xbd\xc0\xb4\xcf\xb4\xd9.";
        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "PAGE_SIZE == NumberOfBytesWritten"))
            FMMessageBox(m_hWnd, pszText, "PAGE_SIZE == NumberOfBytesWritten", 0);
    }
}

// 0x10003BC7
BOOL CPFileManager::ReadRaw(void* pBuffer, DWORD cb, DWORD* pcbRead)
{
    // Signed 64-bit arithmetic as the original (__alldiv / __allrem): for cb == 0 at position 0
    // the last byte is -1, which truncates to page 0 and an empty copy.
    const __int64 qwLast = (__int64)m_qwIoPos + cb - 1;
    const DWORD nLastPage = (DWORD)(qwLast / CACHE_PAGE_SIZE);
    const int nLastOffset = (int)(qwLast % CACHE_PAGE_SIZE);
    int nOffset = (int)((__int64)m_qwIoPos % CACHE_PAGE_SIZE);
    BYTE* pOut = (BYTE*)pBuffer;
    DWORD cbDone = 0;

    for (DWORD nPage = (DWORD)((__int64)m_qwIoPos / CACHE_PAGE_SIZE); nPage <= nLastPage; ++nPage)
    {
        SCachePage* pPage = m_cache.FindPage((int)nPage);
        if (pPage == NULL)
        {
            pPage = m_cache.AcquirePage((int)nPage);
            LARGE_INTEGER pagePos;
            pagePos.QuadPart = (__int64)nPage << CACHE_PAGE_SHIFT;
            ::SetFilePointer(m_hFile, (LONG)pagePos.LowPart, &pagePos.HighPart, FILE_BEGIN);
            DWORD cbRead;
            ::ReadFile(m_hFile, pPage->abData, CACHE_PAGE_SIZE, &cbRead, NULL);
            if (cbRead != CACHE_PAGE_SIZE)
            {
                // "Part of the pack file cannot be read."
                const char* pszText = "\xc6\xd1\xc6\xc4\xc0\xcf \xc0\xcf\xba\xce\xb8\xa6 \xc0\xd0\xc0\xbb\xbc\xf6 \xbe\xf8\xb4\xd9.";
                if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "false"))
                    FMMessageBox(m_hWnd, pszText, "false", 0);
                return FALSE;
            }
        }
        const DWORD cbCopy = (nPage == nLastPage) ? (DWORD)(nLastOffset - nOffset + 1)
                                                  : (DWORD)(CACHE_PAGE_SIZE - nOffset);
        memcpy(pOut, pPage->abData + nOffset, cbCopy);
        pOut += cbCopy;
        cbDone += cbCopy;
        nOffset = 0;
    }

    *pcbRead = cbDone;
    m_qwIoPos += cbDone;
    return TRUE;
}

// 0x10003D66
BOOL CPFileManager::WriteRaw(const void* pBuffer, DWORD cb, DWORD* pcbWritten)
{
    // As ReadRaw; a page read short (past the end of the file) is used as it is.
    const __int64 qwLast = (__int64)m_qwIoPos + cb - 1;
    const DWORD nLastPage = (DWORD)(qwLast / CACHE_PAGE_SIZE);
    const int nLastOffset = (int)(qwLast % CACHE_PAGE_SIZE);
    int nOffset = (int)((__int64)m_qwIoPos % CACHE_PAGE_SIZE);
    const BYTE* pIn = (const BYTE*)pBuffer;
    DWORD cbDone = 0;

    for (DWORD nPage = (DWORD)((__int64)m_qwIoPos / CACHE_PAGE_SIZE); nPage <= nLastPage; ++nPage)
    {
        SCachePage* pPage = m_cache.FindPage((int)nPage);
        if (pPage == NULL)
        {
            pPage = m_cache.AcquirePage((int)nPage);
            LARGE_INTEGER pagePos;
            pagePos.QuadPart = (__int64)nPage << CACHE_PAGE_SHIFT;
            ::SetFilePointer(m_hFile, (LONG)pagePos.LowPart, &pagePos.HighPart, FILE_BEGIN);
            DWORD cbRead;
            ::ReadFile(m_hFile, pPage->abData, CACHE_PAGE_SIZE, &cbRead, NULL);
        }
        pPage->bDirty = 1;
        const DWORD cbCopy = (nPage == nLastPage) ? (DWORD)(nLastOffset - nOffset + 1)
                                                  : (DWORD)(CACHE_PAGE_SIZE - nOffset);
        memcpy(pPage->abData + nOffset, pIn, cbCopy);
        pIn += cbCopy;
        cbDone += cbCopy;
        nOffset = 0;
    }

    *pcbWritten = cbDone;
    m_qwIoPos += cbDone;
    if (m_qwFileSize <= m_qwIoPos)
        m_qwFileSize = m_qwIoPos;
    return TRUE;
}

// 0x10003F12
void CPFileManager::ResetIoPos()
{
    m_qwIoPos = 0;
}

// Free-space management of the pack container. m_freeMap maps an extent size to the positions of the free
// extents of that size; AllocateSpace takes the best fit (the smallest size >= the request) and
// returns the rest. The map is rebuilt from the used extents (CAlloc) when marked dirty or older
// than 10 s; space appended at the end of the file is not entered (WriteRaw grows m_qwFileSize).

// 0x10007893
void CPFileManager::ClearFreeSpaceMap()
{
    m_bFreeMapDirty = TRUE;
    for (std::map<DWORD, std::list<unsigned __int64>*>::iterator it = m_freeMap.begin();
         it != m_freeMap.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_freeMap.clear();
}

// 0x1000A3AA
void CPFileManager::AddFreeSpace(DWORD cb, unsigned __int64 qwPos)
{
    std::list<unsigned __int64>* pPositions;
    std::map<DWORD, std::list<unsigned __int64>*>::iterator it = m_freeMap.find(cb);
    if (it == m_freeMap.end())
    {
        pPositions = new std::list<unsigned __int64>;
        m_freeMap[cb] = pPositions;
    }
    else
    {
        pPositions = it->second;
    }
    pPositions->push_back(qwPos);
}

// 0x1000AA05
void CPFileManager::EnumerateUsedSpace(CAlloc* pAlloc)
{
    pAlloc->Add(m_qwCurDirPos, PACK_DIR_BLOCK_SIZE, 2);

    // Every entry (also the empty ones) of the current directory, block by block.
    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    InitFindHandle(&findHandle, "*.*", &findData);
    while (findHandle.bFound)
    {
        if (findHandle.bChained)
            pAlloc->Add(findHandle.qwBlockStart, PACK_DIR_BLOCK_SIZE, 3);

        if (findData.byType == PACK_OBJ_DIRECTORY)
        {
            if (findData.szName[0] != '.')
            {
                if (SetCurrentDirectory(findData.szName))
                {
                    EnumerateUsedSpace(pAlloc);
                    if (!SetCurrentDirectory(".."))
                    {
                        // "Could not move to the parent folder."
                        const char* pszText = "\xbb\xf3\xc0\xa7 \xc6\xfa\xb4\xf5\xb8\xa6 \xc0\xcc\xb5\xbf \xc7\xcf\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
                        if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "false"))
                            FMMessageBox(m_hWnd, pszText, "false", 0);
                    }
                }
                else
                {
                    // "Could not move to the sub folder."
                    const char* pszText = "\xc7\xcf\xc0\xa7 \xc6\xfa\xb4\xf5\xb8\xa6 \xc0\xcc\xb5\xbf \xc7\xcf\xc1\xf6 \xb8\xf8\xc7\xdf\xb4\xd9.";
                    if (m_pfnCallback == NULL || !m_pfnCallback(0, pszText, "false"))
                        FMMessageBox(m_hWnd, pszText, "false", 0);
                }
            }
        }
        else if (findData.byType == PACK_OBJ_FILE && findData.dwSize != 0)
        {
            pAlloc->Add(findData.qwDataPos, findData.dwSize, 4);
        }
        FindNextFile(&findHandle, &findData);
    }
    FindClose(&findHandle);
}

// 0x1000AD2A
int CPFileManager::NewFileId()
{
    do
    {
        if ((DWORD)++m_nNextFileId >= 0x7FFFFFFF)
            m_nNextFileId = 1;
    }
    while (m_openFiles.find(m_nNextFileId) != m_openFiles.end());

    // Only nId is set here; OpenFile fills the rest (the original copies an uninitialised block).
    SOpenFile openFile;
    memset(&openFile, 0, sizeof(openFile));
    openFile.nId = m_nNextFileId;
    m_openFiles[m_nNextFileId] = openFile;
    return m_nNextFileId;
}

// 0x1000AD9D
void CPFileManager::RebuildFreeSpaceMap()
{
    ClearFreeSpaceMap();
    CAutoSavePath savePath(&m_qwCurDirPos);
    CAlloc alloc;
    alloc.Add(0, PACK_ROOT_DIR_POS, 1);     // the header
    ResetDirectory();
    EnumerateUsedSpace(&alloc);
    AlwaysTrue();

    // The gaps between consecutive used extents become free space.
    std::map<unsigned __int64, SAllocExtent>::iterator it = alloc.m_extents.begin();
    if (it != alloc.m_extents.end())
    {
        SAllocExtent prev = it->second;
        for (++it; it != alloc.m_extents.end(); ++it)
        {
            const SAllocExtent next = it->second;
            const unsigned __int64 qwPrevEnd = prev.qwPos + prev.dwSize;
            if ((__int64)qwPrevEnd < (__int64)next.qwPos)
                AddFreeSpace((DWORD)(next.qwPos - qwPrevEnd), qwPrevEnd);
            prev = next;
        }
    }

    m_bFreeMapDirty = FALSE;
    m_dwFreeMapTick = GetTickCount();
}

// 0x1000AEEA
unsigned __int64 CPFileManager::AllocateSpace(DWORD cb)
{
    unsigned __int64 qwPos = m_qwFileSize;
    if (cb == 0)
        return qwPos;

    if (GetTickCount() - m_dwFreeMapTick > 10000)
        m_bFreeMapDirty = TRUE;
    if (m_bFreeMapDirty)
        RebuildFreeSpaceMap();

    std::map<DWORD, std::list<unsigned __int64>*>::iterator it = m_freeMap.lower_bound(cb);
    if (it != m_freeMap.end())
    {
        const DWORD cbFree = it->first;
        std::list<unsigned __int64>* pPositions = it->second;
        qwPos = pPositions->front();
        pPositions->pop_front();
        if (pPositions->empty())
        {
            delete pPositions;
            m_freeMap.erase(it);
        }
        if (cbFree - cb)
            AddFreeSpace(cbFree - cb, qwPos + cb);
    }
    return qwPos;
}

// 0x1000B015
unsigned __int64 CPFileManager::AllocDirEntry(SPackObj* pOut)
{
    unsigned __int64 qwBlockStart = m_qwCurDirPos;
    unsigned __int64 qwCursor = m_qwCurDirPos;
    m_qwIoPos = qwCursor;

    SPackObj obj;
    memset(&obj, 0, sizeof(obj));
    for (;;)
    {
        (this->*m_pfnReadObj)(&obj);
        if (obj.byType == PACK_OBJ_EMPTY)
            break;

        qwCursor += sizeof(SPackObj);
        if ((__int64)(qwCursor - qwBlockStart) >= PACK_DIR_BLOCK_SIZE)
        {
            if (obj.qwNextChain)
            {
                qwBlockStart = obj.qwNextChain;
                qwCursor = obj.qwNextChain;
                m_qwIoPos = qwCursor;
            }
            else
            {
                // Every entry is used: a new zeroed block chained to the last entry.
                const unsigned __int64 qwNewBlock = AllocateSpace(PACK_DIR_BLOCK_SIZE);
                m_qwIoPos = qwCursor - sizeof(SPackObj);
                obj.qwNextChain = qwNewBlock;
                (this->*m_pfnWriteObj)(&obj);

                qwBlockStart = qwNewBlock;
                qwCursor = qwNewBlock;
                m_qwIoPos = qwNewBlock;
                SPackObj empty;
                memset(&empty, 0, sizeof(empty));
                for (int i = 0; i < PACK_DIR_ENTRIES; ++i)
                    (this->*m_pfnWriteObj)(&empty);
                m_qwIoPos = qwNewBlock;
            }
        }
    }

    memcpy(pOut, &obj, sizeof(SPackObj));
    return qwCursor;
}

// The open-file operations of CPFileManager (slots 7-19 and 34-38, OpenFile,
// OpenArchiveInternal). A file handle is the id of its SOpenFile in m_openFiles (NewFileId); every
// entry read / write goes through m_qwIoPos and m_pfnReadObj / m_pfnWriteObj. The message texts are
// the original's CP949 (Korean) texts, kept byte for byte; the English meaning is in the comment.
//

// The message box caption of most texts (0x100322B1, an empty string).
static const char s_szFilesNoCaption[] = "";

// 0x100327AC: "(%s) a file that is open cannot be deleted."
static const char s_szFilesDeleteOpen[] =
    "(%s)\xC0\xCC\xB9\xCC \xBF\xAD\xB7\xC1 \xC0\xD6\xB4\xC2 \xC6\xC4\xC0\xCF\xC0\xBA "
    "\xC1\xF6\xBF\xEF\xBC\xF6 \xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9.";
// 0x100327D8: "(%s) tried to delete a file that does not exist."
static const char s_szFilesDeleteMissing[] =
    "(%s)\xBE\xF8\xB4\xC2 \xC6\xC4\xC0\xCF\xC0\xBB \xC1\xF6\xBF\xEC\xB7\xC1\xB0\xED "
    "\xC7\xD5\xB4\xCF\xB4\xD9.";
// 0x100327FC: "opened in read mode: no DeleteFile."
static const char s_szFilesDeleteReadOnly[] =
    "\xC0\xD0\xB1\xE2 \xB8\xF0\xB5\xE5\xB7\xCE \xBF\xC0\xC7\xC2 \xC7\xCF\xB8\xE9 DeleteFile "
    "\xC7\xD2\xBC\xF6 \xBE\xF8\xB4\xD9.";
// 0x10032834: "the object to close does not exist."
static const char s_szFilesCloseUnknown[] =
    "\xB4\xDD\xB1\xE2 \xBD\xC3\xB5\xB5\xC7\xD1 \xB0\xB4\xC3\xBC\xB0\xA1 \xC1\xB8\xC0\xE7 "
    "\xC7\xCF\xC1\xF6 \xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9.";
// 0x1003285C: "file read failed! The file seems to be damaged."
static const char s_szFilesReadFailed[] =
    "\xC6\xC4\xC0\xCF\xC0\xD0\xB1\xE2 \xBD\xC7\xC6\xD0! \xC6\xC4\xC0\xCF\xC0\xCC "
    "\xBC\xD5\xBB\xF3 \xB5\xC8\xB5\xED\xC7\xCF\xB4\xD9.";
// 0x10032884: "invalid file object."
static const char s_szFilesBadHandle[] =
    "\xC0\xAF\xC8\xBF\xC7\xCF\xC1\xF6 \xBE\xCA\xC0\xBA \xC6\xC4\xC0\xCF \xB0\xB4\xC3\xBC "
    "\xC0\xCC\xB4\xD9.";
// 0x100328A4: "file write failed! The file seems to be damaged."
static const char s_szFilesWriteFailed[] =
    "\xC6\xC4\xC0\xCF\xBE\xB2\xB1\xE2 \xBD\xC7\xC6\xD0! \xC6\xC4\xC0\xCF\xC0\xCC "
    "\xBC\xD5\xBB\xF3 \xB5\xC8\xB5\xED\xC7\xCF\xB4\xD9.";
// 0x100328CC: "write attempted without opening in write mode."
static const char s_szFilesWriteReadHandle[] =
    "\xBE\xB2\xB1\xE2 \xB8\xF0\xB5\xE5\xB7\xCE \xBF\xAD\xC1\xF6 \xBE\xCA\xB0\xED\xBC\xAD "
    "\xBE\xB2\xB1\xE2 \xBD\xC3\xB5\xB5.";
// 0x100328F0: "the file pointer went past the end."
static const char s_szFilesSeekPastEnd[] =
    "\xC6\xC4\xC0\xCF \xC6\xF7\xC0\xCE\xC5\xCD\xB0\xA1 \xB3\xA1 \xC0\xA7\xC4\xA1\xB8\xA6 "
    "\xB9\xFE\xBE\xEE \xB3\xB5\xB4\xD9.";
// 0x10032914: "the file pointer went before the start."
static const char s_szFilesSeekBeforeStart[] =
    "\xC6\xC4\xC0\xCF \xC6\xF7\xC0\xCE\xC5\xCD\xB0\xA1 \xBD\xC3\xC0\xDB \xC0\xA7\xC4\xA1\xB8\xA6 "
    "\xB9\xFE\xBE\xEE \xB3\xB5\xB4\xD9.";
// 0x1003293C: "dwMoveMethod is an unknown value."
static const char s_szFilesSeekBadMethod[] =
    "dwMoveMethod \xB0\xA1 \xBE\xCB\xB7\xC1\xC1\xF6\xC1\xF6 \xBE\xCA\xC0\xBA \xB0\xAA\xC0\xCC"
    "\xB4\xD9.";
// 0x10032994: "deleting the existing file failed."
static const char s_szFilesReplaceFailed[] =
    "\xC0\xCC\xB9\xCC \xC1\xB8\xC0\xE7 \xC7\xCF\xB4\xC2 \xC6\xC4\xC0\xCF \xBB\xE8\xC1\xA6 "
    "\xBD\xC7\xC6\xD0.";
// 0x100329B4: "a folder cannot be turned into a file."
static const char s_szFilesFolderToFile[] =
    "\xC6\xFA\xB4\xF5\xB8\xA6 \xC6\xC4\xC0\xCF\xB7\xCE \xC0\xFC\xC8\xAF \xC7\xD2\xBC\xF6\xB4\xC2 "
    "\xBE\xF8\xB4\xD9.";
// 0x100329D4: "opened in read mode: no CreateWriteFile."
static const char s_szFilesCreateReadOnly[] =
    "\xC0\xD0\xB1\xE2 \xB8\xF0\xB5\xE5\xB7\xCE \xBF\xC0\xC7\xC2 \xC7\xCF\xB8\xE9 CreateWriteFile "
    "\xC7\xD2\xBC\xF6 \xBE\xF8\xB4\xD9.";
// 0x10032A50: "tried to open something that is not a file."
static const char s_szFilesNotAFile[] =
    "\xC6\xC4\xC0\xCF\xC0\xCC \xBE\xC6\xB4\xD1\xB5\xA5 \xBF\xAD\xB7\xC1\xB0\xED \xBD\xC3\xB5\xB5 "
    "\xC7\xDF\xB4\xD9.";
// 0x10032A70: "the folder does not exist."
static const char s_szFilesNoFolder[] =
    "\xC6\xFA\xB4\xF5\xB0\xA1 \xC1\xB8\xC0\xE7 \xC7\xCF\xC1\xF6 \xBE\xCA\xB4\xC2\xB4\xD9.";
// Not in the original (it shows s_szFilesNoFolder): "an unsupported access mode."
static const char s_szFilesBadAccess[] =
    "\xC1\xF6\xBF\xF8 \xC7\xCF\xC1\xF6 \xBE\xCA\xB4\xC2 \xC1\xA2\xB1\xD9 \xB8\xF0\xB5\xE5\xC0\xCC\xB4\xD9.";
// 0x10032A8C: "the file name is too long."
static const char s_szFilesNameTooLong[] =
    "\xC6\xC4\xC0\xCF \xC0\xCC\xB8\xA7\xC0\xCC \xB3\xCA\xB9\xAB \xB1\xE6\xB4\xD9.";
// 0x10032AA4: "the same name already exists."
static const char s_szFilesNameExists[] =
    "\xC0\xCC\xB9\xCC \xB0\xB0\xC0\xBA \xC0\xCC\xB8\xA7\xC0\xCC \xC1\xB8\xC0\xE7 \xC7\xD1\xB4\xD9.";
// 0x10032AC0: "only one write file is supported."
static const char s_szFilesOneWriteFile[] =
    "\xBE\xB2\xB1\xE2 \xC6\xC4\xC0\xCF\xC0\xBA 1\xB0\xB3\xB8\xB8 \xC1\xF6\xBF\xF8 "
    "\xC7\xD5\xB4\xCF\xB4\xD9.";
// 0x10032AE0: "write attempted on a pack opened in read mode."
static const char s_szFilesPackReadOnly[] =
    "\xC6\xD1\xC0\xBB \xC0\xD0\xB1\xE2 \xB8\xF0\xB5\xE5\xB7\xCE \xBF\xAD\xB0\xED\xBC\xAD "
    "\xBE\xB2\xB1\xE2 \xBD\xC3\xB5\xB5.";

// The id of an open-file handle (the key of m_openFiles).
static int FilesHandleToId(HANDLE hFile)
{
    return (int)(INT_PTR)hFile;
}

static HANDLE FilesIdToHandle(int nId)
{
    return (HANDLE)(INT_PTR)nId;
}

// 0x10007921
BOOL CPFileManager::CloseAllFiles()
{
    // Close erases the file from the map; a file Close refuses stays and is tried again.
    while (m_openFiles.begin() != m_openFiles.end())
        Close(FilesIdToHandle(m_openFiles.begin()->second.nId));
    return TRUE;
}

// 0x100069D4
int CPFileManager::GetOpenFileCount()
{
    return (int)m_openFiles.size();
}

// 0x1000B260
HANDLE CPFileManager::OpenFindData(FM_FIND_DATA* pData)
{
    if (pData->byType != PACK_OBJ_FILE)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesNotAFile, "false"))
            FMMessageBox(m_hWnd, s_szFilesNotAFile, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }

    int nId = NewFileId();
    SOpenFile& file = m_openFiles[nId];
    file.bWrite = 0;
    file.qwEntryPos = pData->qwEntryPos;
    file.qwDataPos = pData->qwDataPos;
    file.dwSize = pData->dwSize;
    file.qwCursor = pData->qwDataPos;
    file.dwCapacity = pData->dwSize;
    file.qwDirPos = m_qwCurDirPos;
    ++m_pInfo->nOpenFiles;
    return FilesIdToHandle(nId);
}

// 0x1000BC5D
BOOL CPFileManager::OpenArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwAccess,
                                DWORD dwSize)
{
    return OpenArchiveInternal(pArchive, std::string(pszName), dwAccess, dwSize);
}

// 0x1000BC16
HANDLE CPFileManager::Open(const char* pszName, DWORD dwAccess, DWORD dwSize)
{
    return OpenFile(std::string(pszName), dwAccess, dwSize);
}

// 0x1000BBAA
HANDLE CPFileManager::OpenStub()
{
    return INVALID_HANDLE_VALUE;
}

// 0x1000BBAE
int CPFileManager::QueryStub()
{
    return 0;
}

// 0x100069DB
BOOL CPFileManager::CreateWriteArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwSize)
{
    pArchive->m_bOwnHandle = true;
    pArchive->m_pFileManager = this;
    pArchive->m_bWrite = true;
    HANDLE hFile = CreateWriteFile(pszName, dwSize);
    pArchive->m_hFile = hFile;
    pArchive->m_pCur = pArchive->m_bWrite ? pArchive->m_abBuffer : pArchive->m_pEnd;
    return hFile != INVALID_HANDLE_VALUE;
}

// 0x10008D6B
HANDLE CPFileManager::CreateWriteFile(const char* pszName, DWORD dwSize)
{
    if (!m_bWritable)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesCreateReadOnly, "false"))
            FMMessageBox(m_hWnd, s_szFilesCreateReadOnly, s_szFilesNoCaption, 0);
        return NULL;
    }

    // The current directory is put back on every way out.
    CAutoSavePath savePath(&m_qwCurDirPos);

    char szDir[MAX_PATH];
    char szFile[MAX_PATH];
    SplitFullPath(pszName, szDir, szFile);
    if (!MakeDirectoryPath(szDir))
        return NULL;
    if (szFile[0] == '\0')
        return INVALID_HANDLE_VALUE;

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, szFile, &findData);
    FindClose(&findHandle);
    if (findHandle.bFound)
    {
        if (findData.byType == PACK_OBJ_DIRECTORY)
        {
            if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesFolderToFile, "false"))
                FMMessageBox(m_hWnd, s_szFilesFolderToFile, s_szFilesNoCaption, 0);
            return INVALID_HANDLE_VALUE;
        }
        if (findData.byType == PACK_OBJ_FILE && !DeleteFile(szFile))
        {
            if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesReplaceFailed, "false"))
                FMMessageBox(m_hWnd, s_szFilesReplaceFailed, s_szFilesNoCaption, 0);
            return INVALID_HANDLE_VALUE;
        }
    }
    return Open(szFile, GENERIC_WRITE, dwSize);
}

// 0x10007988
BOOL CPFileManager::DeleteFile(const char* pszName)
{
    if (!m_bWritable)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesDeleteReadOnly, "false"))
            FMMessageBox(m_hWnd, s_szFilesDeleteReadOnly, s_szFilesNoCaption, 0);
        return FALSE;
    }

    char szText[256];
    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, pszName, &findData);
    FindClose(&findHandle);
    if (findHandle.bFound)
    {
        stdext::hash_map<int, SOpenFile>::iterator it;
        for (it = m_openFiles.begin(); it != m_openFiles.end(); ++it)
        {
            if (it->second.qwEntryPos == findData.qwEntryPos)
                break;
        }
        if (it == m_openFiles.end())
        {
            // The entry cleared except its chain link (the last entry of a block keeps the
            // next block). Original: the file's data space is not returned to the free map.
            SPackObj obj;
            memset(&obj, 0, sizeof(obj));
            m_qwIoPos = findData.qwEntryPos;
            (this->*m_pfnReadObj)(&obj);
            unsigned __int64 qwNextChain = obj.qwNextChain;
            memset(&obj, 0, sizeof(obj));
            obj.qwNextChain = qwNextChain;
            m_qwIoPos = findData.qwEntryPos;
            (this->*m_pfnWriteObj)(&obj);
            return TRUE;
        }
        wsprintfA(szText, s_szFilesDeleteOpen, pszName);
    }
    else
    {
        wsprintfA(szText, s_szFilesDeleteMissing, pszName);
    }
    if (m_pfnCallback == NULL || !m_pfnCallback(1, szText, "false"))
        FMMessageBox(m_hWnd, szText, s_szFilesNoCaption, 0);
    return FALSE;
}

// 0x10007D38
BOOL CPFileManager::Close(HANDLE hFile)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesCloseUnknown, "false"))
            FMMessageBox(m_hWnd, s_szFilesCloseUnknown, s_szFilesNoCaption, 0);
        return FALSE;
    }

    SOpenFile& file = it->second;
    if (file.bWrite)
    {
        // The entry gets the size the writes reached; the dirty pages go to the disk.
        m_bWriteFileOpen = 0;
        SPackObj obj;
        m_qwIoPos = file.qwEntryPos;
        memset(&obj, 0, sizeof(obj));
        (this->*m_pfnReadObj)(&obj);
        m_qwIoPos = file.qwEntryPos;
        obj.dwSize = file.dwSize;
        (this->*m_pfnWriteObj)(&obj);
        m_cache.FlushDirty();
    }
    m_openFiles.erase(it);
    --m_pInfo->nOpenFiles;
    return TRUE;
}

// 0x10007E82
BOOL CPFileManager::Read(HANDLE hFile, void* pBuffer, DWORD dwSize, DWORD* pdwRead)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return FALSE;
    }

    SOpenFile& file = it->second;
    __int64 nRemaining = (__int64)(file.qwDataPos + file.dwSize - file.qwCursor);
    DWORD dwToRead = nRemaining >= (__int64)dwSize ? dwSize : (DWORD)nRemaining;
    if (dwToRead == 0)
    {
        *pdwRead = 0;
        return TRUE;
    }

    m_qwIoPos = file.qwCursor;
    if (ReadRaw(pBuffer, dwToRead, pdwRead))
    {
        file.qwCursor += *pdwRead;
        return TRUE;
    }
    ResetIoPos();
    if (m_pfnCallback == NULL || !m_pfnCallback(0, s_szFilesReadFailed, "false"))
        FMMessageBox(m_hWnd, s_szFilesReadFailed, "false", 0);
    return FALSE;
}

// 0x10007FCF
BOOL CPFileManager::Write(HANDLE hFile, const void* pBuffer, DWORD dwSize, DWORD* pdwWritten)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return FALSE;
    }

    SOpenFile& file = it->second;
    if (!file.bWrite)
    {
        *pdwWritten = 0;
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesWriteReadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesWriteReadHandle, s_szFilesNoCaption, 0);
        return FALSE;
    }

    // Clipped to the space reserved when the file was created (no clipping without one).
    DWORD dwToWrite = dwSize;
    if (file.dwCapacity != 0)
    {
        unsigned __int64 qwAvailable = file.qwDataPos - file.qwCursor + file.dwCapacity;
        if (dwSize >= qwAvailable)
            dwToWrite = (DWORD)qwAvailable;
    }

    m_qwIoPos = file.qwCursor;
    if (!WriteRaw(pBuffer, dwToWrite, pdwWritten))
    {
        ResetIoPos();
        if (m_pfnCallback == NULL || !m_pfnCallback(0, s_szFilesWriteFailed, "false"))
            FMMessageBox(m_hWnd, s_szFilesWriteFailed, "false", 0);
        return FALSE;
    }
    file.qwCursor += *pdwWritten;
    DWORD dwEnd = (DWORD)(file.qwCursor - file.qwDataPos);
    if (file.dwSize < dwEnd)
        file.dwSize = dwEnd;
    return TRUE;
}

// 0x10008179
BOOL CPFileManager::GetFileName(HANDLE hFile, char* pszOut, DWORD cchOut)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return FALSE;
    }

    SOpenFile& file = it->second;
    if (file.pszLockName != NULL)
    {
        // Opened through the lock cache (UnlockDirectory clears the pointer).
        lstrcpynA(pszOut, file.pszLockName, (int)cchOut);
    }
    else
    {
        // The path of the directory the file was opened in, then the entry's name.
        SPackObj obj;
        m_qwIoPos = file.qwEntryPos;
        memset(&obj, 0, sizeof(obj));
        (this->*m_pfnReadObj)(&obj);

        CAutoSavePath savePath(&m_qwCurDirPos);
        m_qwCurDirPos = file.qwDirPos;
        GetDirectoryPath(cchOut, pszOut);
        strcat(pszOut, obj.szName);
    }
    return TRUE;
}

// 0x10008320
DWORD CPFileManager::GetFileSize(HANDLE hFile, DWORD* pdwSizeHigh)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return 0;
    }
    if (pdwSizeHigh != NULL)
        *pdwSizeHigh = 0;
    return it->second.dwSize;
}

// 0x100083C8
BOOL CPFileManager::GetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return FALSE;
    }

    SPackObj obj;
    m_qwIoPos = it->second.qwEntryPos;
    memset(&obj, 0, sizeof(obj));
    (this->*m_pfnReadObj)(&obj);
    if (pftCreation != NULL)
        *pftCreation = obj.ftCreate;
    if (pftLastWrite != NULL)
        *pftLastWrite = obj.ftModify;
    return TRUE;
}

// 0x100084D9
BOOL CPFileManager::SetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return FALSE;
    }

    SOpenFile& file = it->second;
    SPackObj obj;
    m_qwIoPos = file.qwEntryPos;
    memset(&obj, 0, sizeof(obj));
    (this->*m_pfnReadObj)(&obj);
    if (pftCreation != NULL)
        obj.ftCreate = *pftCreation;
    if (pftLastWrite != NULL)
        obj.ftModify = *pftLastWrite;
    m_qwIoPos = file.qwEntryPos;
    (this->*m_pfnWriteObj)(&obj);
    return TRUE;
}

// 0x10008613
DWORD CPFileManager::Seek(HANDLE hFile, LONG lDistance, DWORD dwMoveMethod)
{
    stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.find(FilesHandleToId(hFile));
    if (it == m_openFiles.end())
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadHandle, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadHandle, g_szLastName, 0);
        return 0;
    }

    SOpenFile& file = it->second;
    __int64 nPos;
    switch (dwMoveMethod)
    {
    case FILE_BEGIN:
        nPos = lDistance;
        break;
    case FILE_CURRENT:
        nPos = (__int64)(file.qwCursor - file.qwDataPos) + lDistance;
        break;
    case FILE_END:
        nPos = (__int64)file.dwSize + lDistance;
        break;
    default:
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesSeekBadMethod, "false"))
            FMMessageBox(m_hWnd, s_szFilesSeekBadMethod, s_szFilesNoCaption, 0);
        return (DWORD)-1;
    }

    if (nPos < 0)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesSeekBeforeStart, "false"))
            FMMessageBox(m_hWnd, s_szFilesSeekBeforeStart, s_szFilesNoCaption, 0);
        return (DWORD)-1;
    }
    // Original: dwSize compared as a signed int.
    if (nPos > (int)file.dwSize)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesSeekPastEnd, "false"))
            FMMessageBox(m_hWnd, s_szFilesSeekPastEnd, s_szFilesNoCaption, 0);
        return (DWORD)-1;
    }
    file.qwCursor = file.qwDataPos + nPos;
    return (DWORD)nPos;
}

// 0x1000B30B
HANDLE CPFileManager::OpenFile(const std::string& strName, DWORD dwAccess, DWORD dwSize)
{
    if (m_bLocked)
    {
        // Locked: read only, the name resolved through the cache of LockDirectory.
        if (dwAccess != GENERIC_READ)
            return INVALID_HANDLE_VALUE;
        stdext::hash_map<std::string, unsigned __int64>::iterator itLock =
            m_lockCache.find(strName);
        if (itLock == m_lockCache.end())
        {
            strcpy(g_szLastName, strName.c_str());
            return INVALID_HANDLE_VALUE;
        }

        int nId = NewFileId();
        SOpenFile& file = m_openFiles[nId];
        SPackObj obj;
        m_qwIoPos = itLock->second;
        memset(&obj, 0, sizeof(obj));
        (this->*m_pfnReadObj)(&obj);
        file.bWrite = 0;
        file.qwDirPos = m_qwCurDirPos;
        file.qwEntryPos = itLock->second;
        file.qwDataPos = obj.qwPos;
        file.dwSize = obj.dwSize;
        file.qwCursor = obj.qwPos;
        file.dwCapacity = obj.dwSize;
        file.pszLockName = itLock->first.c_str();
        ++m_pInfo->nOpenFiles;
        return FilesIdToHandle(nId);
    }

    // The current directory is put back on every way out.
    CAutoSavePath savePath(&m_qwCurDirPos);

    char szDir[MAX_PATH];
    char szFile[MAX_PATH];
    SplitFullPath(strName.c_str(), szDir, szFile);
    if (!SetCurrentDirectory(szDir))
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesNoFolder, "false"))
            FMMessageBox(m_hWnd, s_szFilesNoFolder, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, szFile, &findData);
    FindClose(&findHandle);

    if (dwAccess == GENERIC_READ)
    {
        if (!findHandle.bFound)
        {
            strcpy(g_szLastName, strName.c_str());
            return INVALID_HANDLE_VALUE;
        }
        int nId = NewFileId();
        SOpenFile& file = m_openFiles[nId];
        file.bWrite = 0;
        file.qwDirPos = m_qwCurDirPos;
        file.qwEntryPos = findData.qwEntryPos;
        file.qwDataPos = findData.qwDataPos;
        file.dwSize = findData.dwSize;
        file.qwCursor = findData.qwDataPos;
        file.dwCapacity = findData.dwSize;
        ++m_pInfo->nOpenFiles;
        return FilesIdToHandle(nId);
    }

    if (dwAccess != GENERIC_WRITE)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesBadAccess, "false"))
            FMMessageBox(m_hWnd, s_szFilesBadAccess, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }
    if (!m_bWritable)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesPackReadOnly, "false"))
            FMMessageBox(m_hWnd, s_szFilesPackReadOnly, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }
    if (m_bWriteFileOpen == 1)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesOneWriteFile, "false"))
            FMMessageBox(m_hWnd, s_szFilesOneWriteFile, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }
    if (findHandle.bFound)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesNameExists, "false"))
            FMMessageBox(m_hWnd, s_szFilesNameExists, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }
    if (strlen(szFile) >= (size_t)PACK_NAME_MAX)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(1, s_szFilesNameTooLong, "false"))
            FMMessageBox(m_hWnd, s_szFilesNameTooLong, s_szFilesNoCaption, 0);
        return INVALID_HANDLE_VALUE;
    }

    // A new entry in the current directory with dwSize bytes of data space. Original: the
    // entry's dwSize stays as AllocDirEntry left it (Close writes the real size).
    SPackObj obj;
    memset(&obj, 0, sizeof(obj));
    unsigned __int64 qwEntryPos = AllocDirEntry(&obj);
    if (qwEntryPos == 0)
        return INVALID_HANDLE_VALUE;
    FILETIME ftNow;
    GetSystemTimeAsFileTime(&ftNow);
    obj.ftCreate = ftNow;
    obj.ftModify = ftNow;
    strcpy(obj.szName, szFile);
    obj.byType = PACK_OBJ_FILE;
    obj.qwPos = AllocateSpace(dwSize);
    m_qwIoPos = qwEntryPos;
    (this->*m_pfnWriteObj)(&obj);

    int nId = NewFileId();
    SOpenFile& file = m_openFiles[nId];
    file.bWrite = 1;
    file.qwDirPos = m_qwCurDirPos;
    file.qwEntryPos = qwEntryPos;
    file.qwDataPos = obj.qwPos;
    file.dwSize = 0;
    file.qwCursor = obj.qwPos;
    file.dwCapacity = dwSize;
    ++m_pInfo->nOpenFiles;
    m_bWriteFileOpen = 1;
    return FilesIdToHandle(nId);
}

// 0x1000B84F
BOOL CPFileManager::OpenArchiveInternal(CJArchiveFm* pArchive, const std::string& strName,
                                        DWORD dwAccess, DWORD dwSize)
{
    pArchive->m_bOwnHandle = true;
    pArchive->m_pFileManager = this;
    pArchive->m_bWrite = (dwAccess & GENERIC_WRITE) != 0;
    HANDLE hFile = OpenFile(strName, dwAccess, dwSize);
    pArchive->m_hFile = hFile;
    // Writing: the buffer is empty; reading: nothing buffered yet (the first read refills).
    pArchive->m_pCur = pArchive->m_bWrite ? pArchive->m_abBuffer : pArchive->m_pEnd;
    return hFile != INVALID_HANDLE_VALUE;
}

// Import / export between the plain file system and the pack (slots
// 42-45) and the directory LOCK (slots 53 / 54) of CPFileManager (CPFileManager.h).




// Message texts (CP949, kept byte for byte).
// 0x10032DB8: "the folder is not LOCKed, yet UNLOCK was tried."
static const char s_szLockNotSet[] =
    "\xC6\xFA\xB4\xF5 LOCK \xC0\xCC \xB0\xC9\xB7\xC1 \xC0\xD6\xC1\xF6 \xBE\xCA\xB4\xC2\xB5\xA5"
    "\xB5\xB5 UNLOCK \xBD\xC3\xB5\xB5 \xC7\xDF\xB4\xD9.";
// 0x10032E14: "the folder is already LOCKed, yet LOCK was tried again."
static const char s_szLockAlreadySet[] =
    "\xC0\xCC\xB9\xCC \xC6\xFA\xB4\xF5 LOCK \xC0\xCC \xB0\xC9\xB7\xC1 \xC0\xD6\xB4\xC2\xB5\xA5"
    "\xB5\xB5 \xB4\xD9\xBD\xC3 \xBD\xC3\xB5\xB5 \xC7\xDF\xB4\xD9.";
// 0x10032DEC: "opened in write mode, LOCK is not possible."
static const char s_szLockWritable[] =
    "\xBE\xB2\xB1\xE2 \xB8\xF0\xB5\xE5\xB7\xCE \xBF\xC0\xC7\xC2 \xC7\xCF\xB8\xE9 LOCK \xC7\xD2"
    "\xBC\xF6 \xBE\xF8\xB4\xD9.";

// Callback events of the import / export progress (PFN_FM_CALLBACK nType).
enum
{
    TRANSFER_CB_ERROR       = 1,    // an error text
    TRANSFER_CB_DIRECTORY   = 2,    // pszText = the source directory
    TRANSFER_CB_FILE        = 3,    // pszText = the file name
    TRANSFER_CB_PROGRESS    = 4,    // pszText = the progress 0..1000 (not a text)
    TRANSFER_PROGRESS_DONE  = 1000,
};

// TraverseDirectory events (PFN_FM_TRAVERSE nEvent).
enum
{
    LOCK_ENUM_START = 0,
    LOCK_ENUM_ENTER = 1,            // entering the directory pData
    LOCK_ENUM_LEAVE = 2,
    LOCK_ENUM_FILE  = 3,            // the file pData
};

// LockDirectory dwParam: the case of the cached names.
enum
{
    LOCK_CASE_UPPER = 1,
    LOCK_CASE_LOWER = 2,
};

// 0x1003B96C: directory depth of the running LOCK traversal.
static int  s_nLockEnumDepth;
// 0x1003B970: path of the directory being traversed, with a trailing backslash ("" = the start).
static char s_szLockEnumPath[MAX_PATH];

// The progress value travels in the text argument of the callback.
static void TransferReportProgress(PFN_FM_CALLBACK pfnCallback, int nPermille)
{
    pfnCallback(TRANSFER_CB_PROGRESS, static_cast<const char*>(IntToPtr(nPermille)), NULL);
}

// 0x10010825
BOOL CPFileManager::ImportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                    const char* pszName, BYTE bOverwrite)
{
    // "*.*" imports the contents of pszSrcDir into pszDstDir itself.
    const bool bContentsOnly = (strcmp(pszName, "*.*") == 0);

    char szSrcPath[MAX_PATH];
    strcpy(szSrcPath, pszSrcDir);
    if (!bContentsOnly)
    {
        strcat(szSrcPath, pszName);
        strcat(szSrcPath, "\\");
    }
    if (!::SetCurrentDirectoryA(szSrcPath))
        return FALSE;

    char szDstPath[MAX_PATH];
    strcpy(szDstPath, pszDstDir);
    if (!bContentsOnly)
    {
        strcat(szDstPath, pszName);
        strcat(szDstPath, "\\");
    }
    if (!SetCurrentDirectory(pszDstDir))
        return FALSE;

    PFN_FM_CALLBACK pfnSaved = m_pfnCallback;
    // 0x10004996: accepts every error text, so the probe below shows no message box.
    SetCallback(&CPFileManager::SilentCallback);
    if (!bContentsOnly)
    {
        // BUG(GFX-010): an existing directory is entered by the test itself; with bOverwrite the
        // original then creates and enters pszName once more below it.
        if (SetCurrentDirectory(pszName) && !bOverwrite)
        {
            m_pfnCallback = pfnSaved;
            return FALSE;
        }
        CreateDirectory(pszName);
    }
    m_pfnCallback = pfnSaved;

    if (!bContentsOnly && !SetCurrentDirectory(pszName))
        return FALSE;

    WIN32_FIND_DATAA findData;
    HANDLE hFind = ::FindFirstFileA("*.*", &findData);
    if (hFind == INVALID_HANDLE_VALUE)
        return FALSE;

    do
    {
        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (findData.cFileName[0] != '.')
            {
                ImportDirectory(szSrcPath, szDstPath, findData.cFileName, bOverwrite);
                ::SetCurrentDirectoryA("..");
                SetCurrentDirectory("..");
            }
        }
        else
        {
            ImportFile(szSrcPath, szDstPath, findData.cFileName, bOverwrite);
        }
    } while (::FindNextFileA(hFind, &findData));

    ::FindClose(hFind);
    return TRUE;
}

// 0x10010A6C
BOOL CPFileManager::ImportFile(const char* pszSrcDir, const char* pszDstDir,
                               const char* pszFileName, BYTE bOverwrite)
{
    if (strlen(pszFileName) >= PACK_NAME_MAX
        || !::SetCurrentDirectoryA(pszSrcDir)
        || !SetCurrentDirectory(pszDstDir))
    {
        return FALSE;
    }

    if (m_pfnCallback != NULL)
    {
        m_pfnCallback(TRANSFER_CB_DIRECTORY, pszSrcDir, NULL);
        m_pfnCallback(TRANSFER_CB_FILE, pszFileName, NULL);
        TransferReportProgress(m_pfnCallback, 0);
    }

    HANDLE hSrc = ::CreateFileA(pszFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (hSrc == INVALID_HANDLE_VALUE)
        return FALSE;

    const int nSize = (int)::SetFilePointer(hSrc, 0, NULL, FILE_END);
    ::SetFilePointer(hSrc, 0, NULL, FILE_BEGIN);

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, pszFileName, &findData);
    FindClose(&findHandle);

    if (findHandle.bFound)
    {
        if (!bOverwrite)
        {
            ::CloseHandle(hSrc);
            return FALSE;
        }

        BOOL bRemoved = TRUE;
        if (findData.byType == PACK_OBJ_DIRECTORY)
            bRemoved = RemoveDirectory(findData.szName);
        else if (findData.byType == PACK_OBJ_FILE)
            bRemoved = DeleteFile(findData.szName);

        if (!bRemoved)
        {
            ::CloseHandle(hSrc);
            return FALSE;
        }
    }

    HANDLE hDst = Open(pszFileName, GENERIC_WRITE, nSize);
    if (hDst == INVALID_HANDLE_VALUE)
    {
        ::CloseHandle(hSrc);
        return FALSE;
    }

    const int nBlocks = nSize / (int)sizeof(m_abCopyBuf);
    const DWORD dwRest = nSize % (int)sizeof(m_abCopyBuf);
    DWORD dwRead;
    DWORD dwWritten;

    for (int nBlock = 0; nBlock < nBlocks; ++nBlock)
    {
        ::ReadFile(hSrc, m_abCopyBuf, sizeof(m_abCopyBuf), &dwRead, NULL);
        Write(hDst, m_abCopyBuf, sizeof(m_abCopyBuf), &dwWritten);
        if (m_pfnCallback != NULL)
        {
            TransferReportProgress(m_pfnCallback,
                (int)((double)(nBlock + 1) * sizeof(m_abCopyBuf) * TRANSFER_PROGRESS_DONE
                      / (double)nSize));
        }
    }

    if (dwRest != 0)
    {
        ::ReadFile(hSrc, m_abCopyBuf, dwRest, &dwRead, NULL);
        Write(hDst, m_abCopyBuf, dwRest, &dwWritten);
        if (m_pfnCallback != NULL)
            TransferReportProgress(m_pfnCallback, TRANSFER_PROGRESS_DONE);
    }

    FILETIME ftCreation;
    FILETIME ftLastWrite;
    ::GetFileTime(hSrc, &ftCreation, NULL, &ftLastWrite);
    SetFileTime(hDst, &ftCreation, &ftLastWrite);
    ::CloseHandle(hSrc);
    Close(hDst);
    return TRUE;
}

// 0x10010D07
BOOL CPFileManager::ExportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                    const char* pszName, BYTE bOverwrite)
{
    char szSrcPath[MAX_PATH];
    strcpy(szSrcPath, pszSrcDir);
    strcat(szSrcPath, pszName);
    strcat(szSrcPath, "\\");
    if (!SetCurrentDirectory(szSrcPath))
        return FALSE;

    char szDstPath[MAX_PATH];
    strcpy(szDstPath, pszDstDir);
    strcat(szDstPath, pszName);
    strcat(szDstPath, "\\");

    // BUG(GFX-010): an existing directory is entered by the test itself; with bOverwrite the
    // original then creates and enters pszName once more below it.
    if (!::SetCurrentDirectoryA(pszDstDir) || (::SetCurrentDirectoryA(pszName) && !bOverwrite))
        return FALSE;
    ::CreateDirectoryA(pszName, NULL);
    if (!::SetCurrentDirectoryA(pszName))
        return FALSE;

    FM_FIND_HANDLE findHandle;
    FM_FIND_DATA findData;
    FindFirstFile(&findHandle, "*.*", &findData);
    if (!findHandle.bFound)
        return FALSE;

    do
    {
        if (findData.byType & PACK_OBJ_DIRECTORY)
        {
            if (findData.szName[0] != '.')
            {
                ExportDirectory(szSrcPath, szDstPath, findData.szName, bOverwrite);
                SetCurrentDirectory("..");
                ::SetCurrentDirectoryA("..");
            }
        }
        else
        {
            ExportFile(szSrcPath, szDstPath, findData.szName, bOverwrite);
        }
        FindNextFile(&findHandle, &findData);
    } while (findHandle.bFound);

    FindClose(&findHandle);
    return TRUE;
}

// 0x10010F14 (bOverwrite unused: CREATE_ALWAYS replaces an existing file)
BOOL CPFileManager::ExportFile(const char* pszSrcDir, const char* pszDstDir,
                               const char* pszFileName, BYTE bOverwrite)
{
    if (!::SetCurrentDirectoryA(pszDstDir) || !SetCurrentDirectory(pszSrcDir))
        return FALSE;

    if (m_pfnCallback != NULL)
    {
        m_pfnCallback(TRANSFER_CB_DIRECTORY, pszSrcDir, NULL);
        m_pfnCallback(TRANSFER_CB_FILE, pszFileName, NULL);
        TransferReportProgress(m_pfnCallback, 0);
    }

    HANDLE hSrc = Open(pszFileName, GENERIC_READ, 0);
    if (hSrc == INVALID_HANDLE_VALUE)
        return FALSE;

    const int nSize = (int)Seek(hSrc, 0, FILE_END);
    Seek(hSrc, 0, FILE_BEGIN);

    HANDLE hDst = ::CreateFileA(pszFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (hDst == INVALID_HANDLE_VALUE)
    {
        Close(hSrc);
        return FALSE;
    }

    const int nBlocks = nSize / (int)sizeof(m_abCopyBuf);
    const DWORD dwRest = nSize % (int)sizeof(m_abCopyBuf);
    DWORD dwRead;
    DWORD dwWritten;

    for (int nBlock = 0; nBlock < nBlocks; ++nBlock)
    {
        Read(hSrc, m_abCopyBuf, sizeof(m_abCopyBuf), &dwRead);
        ::WriteFile(hDst, m_abCopyBuf, sizeof(m_abCopyBuf), &dwWritten, NULL);
        if (m_pfnCallback != NULL)
        {
            TransferReportProgress(m_pfnCallback,
                (int)((double)(nBlock + 1) * sizeof(m_abCopyBuf) * TRANSFER_PROGRESS_DONE
                      / (double)nSize));
        }
    }

    if (dwRest != 0)
    {
        Read(hSrc, m_abCopyBuf, dwRest, &dwRead);
        ::WriteFile(hDst, m_abCopyBuf, dwRest, &dwWritten, NULL);
        if (m_pfnCallback != NULL)
            TransferReportProgress(m_pfnCallback, TRANSFER_PROGRESS_DONE);
    }

    FILETIME ftCreation;
    FILETIME ftLastWrite;
    GetFileTime(hSrc, &ftCreation, &ftLastWrite);
    ::SetFileTime(hDst, &ftCreation, NULL, &ftLastWrite);
    Close(hSrc);
    ::CloseHandle(hDst);
    return TRUE;
}

// 0x10011689
BOOL CPFileManager::UnlockDirectory()
{
    if (!m_bLocked)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(TRANSFER_CB_ERROR, s_szLockNotSet, "false"))
            FMMessageBox(m_hWnd, s_szLockNotSet, "", 0);
        return FALSE;
    }

    // The files opened through the cache lose their key text with it.
    for (stdext::hash_map<int, SOpenFile>::iterator it = m_openFiles.begin();
         it != m_openFiles.end(); ++it)
    {
        it->second.pszLockName = NULL;
    }
    m_bLocked = 0;
    m_lockCache.clear();
    return TRUE;
}

// 0x10011A8D
BOOL CPFileManager::AddLockEntry(const char* pszPath, unsigned __int64 qwPos)
{
    m_lockCache[std::string(pszPath)] = qwPos;
    return TRUE;
}

// 0x10011ADA
void __cdecl CPFileManager::LockEnumCallback(int nEvent, FM_FIND_DATA* pData, void* pContext)
{
    SLockEnumContext* pLock = static_cast<SLockEnumContext*>(pContext);

    if (pData != NULL)
    {
        if (pLock->dwCaseMode == LOCK_CASE_UPPER)
            _strupr(pData->szName);
        else if (pLock->dwCaseMode == LOCK_CASE_LOWER)
            _strlwr(pData->szName);
    }

    switch (nEvent)
    {
    case LOCK_ENUM_START:
        s_nLockEnumDepth = 0;
        s_szLockEnumPath[0] = '\0';
        break;

    case LOCK_ENUM_ENTER:
        ++s_nLockEnumDepth;
        strcat(s_szLockEnumPath, pData->szName);
        strcat(s_szLockEnumPath, "\\");
        break;

    case LOCK_ENUM_LEAVE:
        if (--s_nLockEnumDepth != 0)
        {
            // The last component removed, its parent's backslash kept.
            size_t nPos = strlen(s_szLockEnumPath) - 1;
            do
            {
                --nPos;
            } while (s_szLockEnumPath[nPos] != '\\');
            s_szLockEnumPath[nPos + 1] = '\0';
        }
        else
        {
            s_szLockEnumPath[0] = '\0';
        }
        break;

    case LOCK_ENUM_FILE:
        {
            char szFullPath[MAX_PATH];
            strcpy(szFullPath, s_szLockEnumPath);
            strcat(szFullPath, pData->szName);
            pLock->pManager->AddLockEntry(szFullPath, pData->qwEntryPos);
        }
        break;
    }
}

// 0x10011C2D
BOOL CPFileManager::LockDirectory(DWORD dwParam)
{
    if (m_bLocked)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(TRANSFER_CB_ERROR, s_szLockAlreadySet, "false"))
            FMMessageBox(m_hWnd, s_szLockAlreadySet, "", 0);
        return FALSE;
    }
    if (m_bWritable)
    {
        if (m_pfnCallback == NULL || !m_pfnCallback(TRANSFER_CB_ERROR, s_szLockWritable, "false"))
            FMMessageBox(m_hWnd, s_szLockWritable, "", 0);
        return FALSE;
    }

    m_lockCache.clear();

    SLockEnumContext context;
    context.pManager = this;
    context.dwCaseMode = dwParam;
    TraverseDirectory(LockEnumCallback, "*.*", &context);

    m_bLocked = 1;
    return TRUE;
}
