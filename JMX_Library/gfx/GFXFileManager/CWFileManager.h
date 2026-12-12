#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>
#include "BSLib/StdextHash.h"

#include "GFXFileManager/FileManager.h"
#include "FM_FIND_DATA.h"
#include "FM_FIND_HANDLE.h"
#include "SOpenFileW.h"

struct SFMInfo;

// CWFileManager.h: CWFileManager (RTTI .?AVCWFileManager@@, vftable 0x10032C74, 56 slots, 0x270
// bytes), the plain file system implementation of IFileManager (GFXDllCreateObject type 2). Paths
// are relative to m_szRoot / m_szCwd; the pack-only slots return 0 / -1. Slot addresses: plan
// section 3.1, CW column.

class CWFileManager : public IFileManager
{
public:
    // 0x1000F842
    CWFileManager();
    // 0x1000F8B5 (scalar deleting destructor, slot 55); body 0x1000F3E1 (FLIRT-misnamed
    // ~call<...>): CloseAllFiles, CloseContainer, then the members.
    virtual ~CWFileManager();

    // 0x1000BDC6: 2.
    virtual int GetType();                                                      // 0
    // 0x1000BDCA: key 2 = m_bLowerCase (nValue != 0); returns 0.
    virtual BOOL SetConfig(int nKey, int nValue);                               // 1
    // 0x1000BDE5: 0.
    virtual BOOL GetConfig(int nKey, int* pnValue);                             // 2
    // 0x1000BDEA: m_pInfo = RegisterFMInfo(pszName); 1.
    virtual BOOL CreateContainer(const char* pszName, const char* pszKey);      // 3
    // 0x1000BE04: as CreateContainer.
    virtual BOOL OpenContainer(const char* pszName, const char* pszKey, BYTE nMode); // 4
    // 0x1000BE1E: UnregisterFMInfo(m_pInfo), m_pInfo = NULL; 1.
    virtual BOOL CloseContainer();                                              // 5
    // 0x1000BE35: 1.
    virtual BOOL IsOpen();                                                      // 6
    // 0x1000D794: Close (slot 17) on every open file.
    virtual BOOL CloseAllFiles();                                               // 7
    // 0x1000CDDF: m_openFiles.size().
    virtual int GetOpenFileCount();                                             // 8
    // 0x1000BE39: -1.
    virtual HANDLE OpenFindData(FM_FIND_DATA* pData);                           // 9
    // 0x1000CDE6: the archive fields around Open (slot 11).
    virtual BOOL OpenArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwAccess,
                             DWORD dwSize);                                     // 10
    // 0x1000F96C: CreateFileA of m_szRoot / m_szCwd + pszName (UNC and relative names); a failed
    // name goes into m_missingFiles (first failure: "FM File(%s)\n" debug output).
    virtual HANDLE Open(const char* pszName, DWORD dwAccess, DWORD dwSize);     // 11
    // 0x1000F427: -1.
    virtual HANDLE OpenStub();                                                  // 12
    // 0x1000F42B: 0.
    virtual int QueryStub();                                                    // 13
    // 0x1000CE77: the archive fields around CreateWriteFile (slot 15).
    virtual BOOL CreateWriteArchive(CJArchiveFm* pArchive, const char* pszName,
                                    DWORD dwSize);                              // 14
    // 0x1000EB28: CreateParentDirectories, then Open(GENERIC_WRITE).
    virtual HANDLE CreateWriteFile(const char* pszName, DWORD dwSize);          // 15
    // 0x1000BE3F: 0.
    virtual BOOL DeleteFile(const char* pszName);                               // 16
    // 0x1000DA37
    virtual BOOL Close(HANDLE hFile);                                           // 17
    // 0x1000DAFA
    virtual BOOL Read(HANDLE hFile, void* pBuffer, DWORD dwSize, DWORD* pdwRead); // 18
    // 0x1000DBC4
    virtual BOOL Write(HANDLE hFile, const void* pBuffer, DWORD dwSize,
                       DWORD* pdwWritten);                                      // 19
    // 0x1000BE44: g_szExeDir.
    virtual const char* GetExeDirectory();                                      // 20
    // 0x1000BE4A: g_szExeName.
    virtual const char* GetExeFileName();                                       // 21
    // 0x1000BE50: *pPos = 0; returns pPos.
    virtual LARGE_INTEGER* GetCurrentDirectoryPos(LARGE_INTEGER* pPos);         // 22
    // 0x1000BE5E: 0.
    virtual BOOL SetCurrentDirectoryPos(LARGE_INTEGER pos);                     // 23
    // 0x1000BE63: SetCurrentDirectoryA(m_szCwd), CreateDirectoryA.
    virtual BOOL CreateDirectory(const char* pszName);                          // 24
    // 0x1000BE7F: SetCurrentDirectoryA(m_szCwd), RemoveDirectoryA.
    virtual BOOL RemoveDirectory(const char* pszName);                          // 25
    // 0x1000BE92: back to m_szRoot (m_szCwd refreshed; message box when it fails).
    virtual BOOL ResetDirectory();                                              // 26
    // 0x1000BF33: cd, GetCurrentDirectoryA(MAX_PATH, m_szCwd) with a trailing backslash.
    virtual BOOL SetCurrentDirectory(const char* pszName);                      // 27
    // 0x1000BFE7: m_szCwd copied; its length (cchOut not used).
    virtual DWORD GetCurrentDirectory(DWORD cchOut, char* pszOut);              // 28
    // 0x1000C010: m_szRoot = m_szCwd = pszPath (as given).
    virtual BOOL SetRootDirectory(const char* pszPath);                         // 29
    // 0x1000C041
    virtual BOOL GetRootDirectory(char* pszOut);                                // 30
    // 0x1000C0C6: cd m_szCwd, FindFirstFileA into pData->findData, ConvertFindData.
    virtual FM_FIND_HANDLE* FindFirstFile(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                          FM_FIND_DATA* pData);                 // 31
    // 0x1000C12C
    virtual BOOL FindNextFile(FM_FIND_HANDLE* pHandle, FM_FIND_DATA* pData);    // 32
    // 0x1000C177: FindClose(pHandle->hFind); 1.
    virtual BOOL FindClose(FM_FIND_HANDLE* pHandle);                            // 33
    // 0x1000DC8E: the SOpenFileW name.
    virtual BOOL GetFileName(HANDLE hFile, char* pszOut, DWORD cchOut);         // 34
    // 0x1000DD53
    virtual DWORD GetFileSize(HANDLE hFile, DWORD* pdwSizeHigh);                // 35
    // 0x1000DDFA
    virtual BOOL GetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite); // 36
    // 0x1000DEA6
    virtual BOOL SetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite); // 37
    // 0x1000DF52
    virtual DWORD Seek(HANDLE hFile, LONG lDistance, DWORD dwMoveMethod);       // 38
    // 0x1000C1B6
    virtual HWND GetHwnd();                                                     // 39
    // 0x1000C1BD
    virtual HWND SetHwnd(HWND hWnd);                                            // 40
    // 0x1000C1CA
    virtual PFN_FM_CALLBACK SetCallback(PFN_FM_CALLBACK pfnCallback);           // 41
    // 0x1000C1D7 / 0x1000C1DC / 0x1000C1E1 / 0x1000C1E6: 0 (pack only).
    virtual BOOL ImportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                 const char* pszName, BYTE bOverwrite);         // 42
    virtual BOOL ImportFile(const char* pszSrcDir, const char* pszDstDir,
                            const char* pszFileName, BYTE bOverwrite);          // 43
    virtual BOOL ExportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                 const char* pszName, BYTE bOverwrite);         // 44
    virtual BOOL ExportFile(const char* pszSrcDir, const char* pszDstDir,
                            const char* pszFileName, BYTE bOverwrite);          // 45
    // 0x1000C1EB: _access(m_szCwd + pszName, nMode).
    virtual int Access(const char* pszName, int nMode);                         // 46
    // 47 ShowFileDialog, 48 TraverseDirectory: IFileManager bodies.
    // 0x1000C266: 0.
    virtual BOOL RefreshCurrentDirectory();                                     // 49
    // 0x1000C269: 0.
    virtual int OptionStub(DWORD dwOption);                                     // 50
    // 51 GetVersion, 52 CheckVersion: IFileManager bodies.
    // 0x1000C26E / 0x1000C273: 0.
    virtual BOOL LockDirectory(DWORD dwParam);                                  // 53
    virtual BOOL UnlockDirectory();                                             // 54

private:
    // 0x1000C05A (cdecl): pData->findData converted into the FM_FIND_DATA fields (name, times,
    // size, type 1 for FILE_ATTRIBUTE_DIRECTORY else 2; positions 0).
    static void ConvertFindData(FM_FIND_DATA* pData);
    // 0x1000E322: every directory of pszFile's path created below m_szRoot.
    BOOL CreateParentDirectories(const char* pszFile);
    // 0x1000F8D1: the next free id (1..0x7FFFFFFE, skipping ids in use), inserted into
    // m_openFiles.
    int NewFileId();

    CWFileManager(const CWFileManager&);
    CWFileManager& operator=(const CWFileManager&);

public:
    char                                    m_szRoot[MAX_PATH];     // +004 SetRootDirectory text
    char                                    m_szCwd[MAX_PATH];      // +108 with a trailing backslash
    SFMInfo*                                m_pInfo;                // +20C RegisterFMInfo entry
    stdext::hash_map<int, SOpenFileW>       m_openFiles;            // +210 id -> open file
    int                                     m_nNextFileId;          // +238 last id given out
    BYTE                                    m_bLowerCase;           // +23C SetConfig key 2
    stdext::hash_set<std::string>           m_missingFiles;         // +240 names Open failed on
    PFN_FM_CALLBACK                         m_pfnCallback;          // +268
    HWND                                    m_hWnd;                 // +26C
};

C_ASSERT(FIELD_OFFSET(CWFileManager, m_szRoot) == 4);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_szCwd) == 264);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_pInfo) == 524);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_openFiles) == 528);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_nNextFileId) == 568);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_bLowerCase) == 572);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_missingFiles) == 576);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_pfnCallback) == 616);
C_ASSERT(FIELD_OFFSET(CWFileManager, m_hWnd) == 620);
C_ASSERT(sizeof(CWFileManager) == 0x270);
