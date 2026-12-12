#include "Common/Framework/FileTransMgrFM.h"

#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "BSLib/file/IFile.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "GFXFileManager/GFXFileManager.h"

int CUncompZlib::Uncompress(IFile* pFile, FILE_TRANS_ENTRY* pEntry)
{
    DWORD* pSrc = (DWORD*)pFile->GetMemory();
    uLongf dwLen = *pSrc;
    Bytef* pDst = (Bytef*)operator new(dwLen);
    int nResult = -15;
    switch (uncompress(pDst, &dwLen, (const Bytef*)(pSrc + 1), pFile->m_dwSize - 4))
    {
    case Z_OK:
        operator delete(pSrc);
        pEntry->dwSize = dwLen;
        pFile->AttachMemory(pDst, dwLen);
        return 0;
    case Z_BUF_ERROR:
    case Z_MEM_ERROR:
        operator delete(pDst);
        return -16;
    case Z_DATA_ERROR:
        nResult = -17;
        break;
    }
    operator delete(pDst);
    return nResult;
}

BOOL CPackerFM::Import(IFile* pFile)
{
    LString strContainer;
    LString strInner;
    if (!SplitPackPath(LString(pFile->m_strPath.c_str()), &strContainer, &strInner))
        return FALSE;

    IFileManager* pManager = m_FileManager.Find(strContainer);
    if (!pManager)
        return FALSE;

    HANDLE hFile = pManager->CreateWriteFile(strInner.c_str(), pFile->m_dwSize);
    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD dwWritten = 0;
    if (pManager->Write(hFile, pFile->GetMemory(), pFile->m_dwSize, &dwWritten) != 1)
    {
        pManager->Close(hFile);
        return FALSE;
    }
    pManager->Close(hFile);
    return TRUE;
}

template <>
int CFileTransMgr<CUncompZlib, CPackerFM>::StartRecv(DWORD dwSessionID,
                                                     const FileTransEntryList* pList)
{
    m_dwServerSession = 0;
    if (m_RecvQueue.size())
        m_RecvQueue.clear();
    if (!(m_dwFlags & FILETRANS_FLAG_RECV) || !dwSessionID || !pList->size())
        return -1;
    m_dwServerSession = dwSessionID;
    if (&m_RecvQueue != pList)
        m_RecvQueue.assign(pList->begin(), pList->end());
    return SendFrontQueuedFile();
}

// 0x40ce20: as the servers' version.
template <>
int CFileTransMgr<CUncompZlib, CPackerFM>::SendFrontQueuedFile()
{
    int nCount = (int)m_RecvQueue.size();
    if (!nCount)
        return 0;

    FILE_TRANS_ENTRY& entry = m_RecvQueue.front();
    if (m_pEngine->BeginSessionFileTransfer(m_dwServerSession, std::string(entry.pszPath),
                                            entry.dwSize, entry.dwOffset, -1) != 1)
    {
        return -1;
    }

    CMsg* pMsg = m_pEngine->AllocMsg(FALSE);
    pMsg->SetOpcode(FILETRANS_OPCODE_REQ);
    pMsg->WriteBytes(&entry.dwFileID, 4);
    pMsg->WriteBytes(&entry.dwOffset, 4);
    m_pEngine->SendMsg(m_dwServerSession, pMsg);
    m_pEngine->ReleaseMsg(pMsg);
    return nCount;
}

// 0x40c9b0
template <>
int CFileTransMgr<CUncompZlib, CPackerFM>::OnFileDone(IFile* pFile, DWORD dwSessionID)
{
    int nResult = -1;
    DWORD dwFileHandle = pFile ? pFile->GetFileHandle() : 0;

    switch (pFile->GetMode())
    {
    case 0:
        if (m_dwFlags & FILETRANS_FLAG_SEND)
        {
            if (m_pEngine->GetSessionSocketState(dwSessionID) != -1)
            {
                CMsg* pMsg = m_pEngine->AllocMsg(FALSE);
                pMsg->SetOpcode(FILETRANS_OPCODE_ACK);
                BYTE bDone = 1;
                pMsg->WriteBytes(&bDone, 1);
                m_pEngine->SendMsg(dwSessionID, pMsg);
                m_pEngine->ReleaseMsg(pMsg);
            }
            nResult = 0;
        }
        break;
    case 1:
        if ((m_dwFlags & FILETRANS_FLAG_RECV) && CheckQueueFront(pFile))
        {
            m_RecvQueue.pop_front();
            nResult = (int)m_RecvQueue.size();
        }
        break;
    }

    m_pEngine->CloseSessionTransferFile(0, dwFileHandle);
    return nResult;
}

// 0x40caa0: as the servers' version.
template <>
int CFileTransMgr<CUncompZlib, CPackerFM>::OnFileFailed(DWORD dwSessionID)
{
    m_RecvQueue.clear();
    return m_pEngine->DisconnectSession(dwSessionID, 1);
}

// 0x40cf70: a received file is uncompressed (FILETRANS_ENTRY_COMPRESSED) and then always handed
// to the packer, which also writes the plain files (through the "WINDOWS_FILE_SYSTEM"
// manager). FALSE only when the uncompression failed; the packer's result is not used.
template <>
BOOL CFileTransMgr<CUncompZlib, CPackerFM>::CheckQueueFront(IFile* pFile)
{
    if (pFile->GetMode() != 1)
        return TRUE;

    FILE_TRANS_ENTRY& entry = m_RecvQueue.front();
    if ((entry.bC & FILETRANS_ENTRY_COMPRESSED) && m_Uncomp.Uncompress(pFile, &entry))
        return FALSE;
    m_Packer.Import(pFile);
    return TRUE;
}

// sro_client 0x4D0B60: unlike Init() the engine is not asserted and only receiving is enabled.
// The result is the one of LoadPackFiles.
template <>
BOOL CFileTransMgr<CUncompZlib, CPackerFM>::InitializeTransferManager(const char* pszDir)
{
    m_pEngine = g_pBSNet;
    m_dwFlags = FILETRANS_FLAG_RECV;
    return LoadPackFiles(pszDir, &m_Packer.m_FileManager) != 0;
}

// sro_client 0x4D0D00
template <>
FILE_TRANS_ENTRY* CFileTransMgr<CUncompZlib, CPackerFM>::GetQueueFront()
{
    if (m_RecvQueue.empty())
        return NULL;
    return &m_RecvQueue.front();
}

// The pack file set (Launcher\AutoFileManager.cpp before the AutoFileManager merge).

// 0x4215e0
int __cdecl PackCallback()
{
    return 1;
}

CPackFileManager::CPackFileManager()
{
}

CPackFileManager::~CPackFileManager()
{
    ReleaseAll();
}

void CPackFileManager::ReleaseAll()
{
    for (GFXFileManagerMap::iterator it = m_mapManagers.begin(); it != m_mapManagers.end(); ++it)
    {
        IFileManager* pObject = it->second;
        if (m_Dll.m_hDll && pObject)
            m_Dll.ReleaseObject(pObject);
    }
    m_mapManagers.clear();
    m_Dll.FreeDll();
}

IFileManager* CPackFileManager::Find(const LString& strName)
{
    GFXFileManagerMap::iterator it = m_mapManagers.find(strName);
    if (it == m_mapManagers.end())
        return NULL;
    return it->second;
}

BOOL SplitPackPath(LString strPath, LString* pstrContainer, LString* pstrInner)
{
    if (strPath.size() == 0)
        return FALSE;

    char szDrive[8] = { 0 };
    char szDir[MAX_PATH] = { 0 };
    char szFileName[MAX_PATH] = { 0 };
    char szExt[16] = { 0 };
    _splitpath_s(strPath.c_str(), szDrive, sizeof(szDrive), szDir, sizeof(szDir), szFileName,
                 sizeof(szFileName), szExt, sizeof(szExt));

    BOOL bUNC = FALSE;
    if (strPath[0] == '\\' && strPath[1] == '\\')
        bUNC = TRUE;

    if (lstrlenA(szDrive) > 0 || bUNC)
    {
        pstrContainer->assign("WINDOWS_FILE_SYSTEM", 19);
        pstrInner->assign(strPath, 0, LString::npos);
        return TRUE;
    }

    char szBuf[MAX_PATH] = { 0 };
    char* pContext = NULL;
    strcpy_s(szBuf, sizeof(szBuf), strPath.c_str());

    const char* pszToken = strtok_s(szBuf, "\\", &pContext);
    if (!pszToken)
        return FALSE;
    pstrContainer->assign(pszToken, strlen(pszToken));
    if (pstrContainer->size() == 0)
        return FALSE;
    pstrContainer->append(".pk2");

    pszToken = strtok_s(NULL, "", &pContext);
    if (!pszToken)
        return FALSE;
    pstrInner->assign(pszToken, strlen(pszToken));
    if (pstrInner->size() == 0)
        return FALSE;
    return TRUE;
}

int GetPackFileTime(const char* pszPath, CPackFileManager* pMgr, FILETIME* pftLastWrite)
{
    if (!pftLastWrite)
        return 0;

    LString strContainer;
    LString strInner;
    if (!SplitPackPath(LString(pszPath, strlen(pszPath)), &strContainer, &strInner))
        return 0;

    IFileManager* pObject = pMgr->Find(strContainer);
    if (!pObject)
        return 0;

    HANDLE hFile = pObject->Open(strInner.c_str(), GENERIC_READ, 0);
    if (hFile == INVALID_HANDLE_VALUE)
        return 0;

    FILETIME ftCreation;
    int nResult = pObject->GetFileTime(hFile, &ftCreation, pftLastWrite);
    pObject->Close(hFile);
    return nResult;
}

namespace
{

// Launcher 0x40df70
LString GetGfxDllPath(LString strDir)
{
    return strDir + "\\GFXFileManager.dll";
}

} // namespace

BOOL LoadPackFiles(const char* pszDir, CPackFileManager* pManager)
{
    SetCurrentDirectoryA(pszDir);
    LString strDll = GetGfxDllPath(LString(pszDir));
    if (!pManager->m_Dll.LoadDll(AUTOFM_STRING(strDll.c_str())))
        return FALSE;

#ifdef AUTOFILEMANAGER_LAUNCHER
    IFileManager* pDirManager = pManager->m_Dll.CreateObject(LString(pszDir), 2, 1,
                                                                (DWORD_PTR)&PackCallback,
                                                                LAUNCHER_PACK_KEY);
#else
    // sro_client: the CAutoFileManager of the shared (server) shape, dwOption first.
    IFileManager* pDirManager = pManager->m_Dll.CreateObject((DWORD_PTR)&PackCallback,
                                                                AUTOFM_STRING(pszDir), 2, 1,
                                                                LAUNCHER_PACK_KEY);
#endif
    if (!pDirManager)
        return FALSE;
    pManager->m_mapManagers.insert(
        GFXFileManagerMap::value_type(LString("WINDOWS_FILE_SYSTEM"), pDirManager));

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA("*.pk2", &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return TRUE;

    std::string strLower;   // StringToLowerMbcs (BSLib/file/IFile.h) takes the library string
    LString strPath;
    for (;;)
    {
        strPath.assign(pszDir, strlen(pszDir));
        strPath.append("\\", 1);
        strPath.append(fd.cFileName, strlen(fd.cFileName));
#ifdef AUTOFILEMANAGER_LAUNCHER
        IFileManager* pPack = pManager->m_Dll.CreateObject(LString(strPath.c_str()), 1, 1,
                                                              (DWORD_PTR)&PackCallback,
                                                              LAUNCHER_PACK_KEY);
#else
        IFileManager* pPack = pManager->m_Dll.CreateObject((DWORD_PTR)&PackCallback,
                                                              AUTOFM_STRING(strPath.c_str()), 1, 1,
                                                              LAUNCHER_PACK_KEY);
#endif
        if (!pPack)
        {
            FindClose(hFind);
            return FALSE;
        }
        StringToLowerMbcs(fd.cFileName, strLower);
        strcpy_s(fd.cFileName, MAX_PATH, strLower.c_str());
        pManager->m_mapManagers.insert(
            GFXFileManagerMap::value_type(LString(fd.cFileName), pPack));

        if (!FindNextFileA(hFind, &fd))
        {
            BOOL bResult = GetLastError() == ERROR_NO_MORE_FILES;
            FindClose(hFind);
            return bResult;
        }
    }
}
