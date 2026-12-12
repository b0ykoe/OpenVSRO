#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>
#include <list>
#include <map>
#include "BSLib/StdextHash.h"

#include "GFXFileManager/FileManager.h"
#include "CBlowFish.h"
#include "CPageCache.h"
#include "FM_FIND_DATA.h"
#include "FM_FIND_HANDLE.h"
#include "SOpenFile.h"
#include "SPackHeader.h"
#include "SPackObj.h"

class CAlloc;
struct SCachePage;
struct SFMInfo;

// CPFileManager.h: CPFileManager (RTTI .?AVCPFileManager@@, vftable 0x10032B7C, 56 slots, 0x172B
// bytes), the pack container implementation of IFileManager (GFXDllCreateObject type 1). The pack
// format: SPackHeader at 0, directory blocks of 20 SPackObj entries from PACK_ROOT_DIR_POS, file data
// anywhere; all raw I/O through the 4 KB page cache m_cache.
//
// Layout: the original class is byte packed (BYTE m_bWritable at +4180 is followed by the header at
// +4182 and m_openFiles at +4439), so the class is declared under #pragma pack(1). The containers
// take that packing where they are instantiated here: the value of m_lockCache lies at +28 of its
// node pair (std::string 0x1C, no alignment gap; LockEnumCallback / OpenFile read it there). Include
// this header before anything else that instantiates the same std:: / stdext:: types.

// The pointers to the entry reader / writer members are 4-byte (single inheritance) members.
class __single_inheritance CPFileManager;

#pragma pack(push, 1)
class CPFileManager : public IFileManager
{
public:
    class CAutoSavePath;

    // Entry reader / writer: plain or Blowfish (WriteNewHeader / ReadHeader choose).
    typedef void (CPFileManager::*PFN_READ_OBJ)(SPackObj* pObj);
    typedef void (CPFileManager::*PFN_WRITE_OBJ)(const SPackObj* pObj);

    // 0x1000BAF0
    CPFileManager();
    // 0x1000BCA8 (scalar deleting destructor, slot 55); body 0x1000BBB1 (FLIRT-misnamed
    // ~SchedulerBase): CloseContainer body, then the members.
    virtual ~CPFileManager();

    // --- IFileManager (slot addresses: plan section 3.1, CP column) ---------------------------
    // CPFileManager.cpp
    // 0x10003B31: 1.
    virtual int GetType();                                                      // 0
    // 0x10003FED: key 1 = m_cache.SetLimit(nValue); other keys 0.
    virtual BOOL SetConfig(int nKey, int nValue);                               // 1
    // 0x1000400D: key 1 = m_cache.m_nLimit.
    virtual BOOL GetConfig(int nKey, int* pnValue);                             // 2
    // 0x10005BD6: CloseContainer, CreateFileA(CREATE_ALWAYS), WriteNewHeader, RegisterFMInfo,
    // m_bWritable = 1.
    virtual BOOL CreateContainer(const char* pszName, const char* pszKey);      // 3
    // 0x10005C7A: nMode != 0: read / write, no sharing; else read, FILE_SHARE_READ; ReadHeader.
    virtual BOOL OpenContainer(const char* pszName, const char* pszKey, BYTE nMode); // 4
    // 0x1000B1F2
    virtual BOOL CloseContainer();                                              // 5
    // 0x1000402A: m_hFile != INVALID_HANDLE_VALUE.
    virtual BOOL IsOpen();                                                      // 6
    // open files
    // 0x10007921: Close (slot 17) on every open file.
    virtual BOOL CloseAllFiles();                                               // 7
    // 0x100069D4: m_openFiles.size().
    virtual int GetOpenFileCount();                                             // 8
    // 0x1000B260: the file of a find record (type 2) opened for reading.
    virtual HANDLE OpenFindData(FM_FIND_DATA* pData);                           // 9
    // 0x1000BC5D: std::string of pszName, OpenArchiveInternal.
    virtual BOOL OpenArchive(CJArchiveFm* pArchive, const char* pszName, DWORD dwAccess,
                             DWORD dwSize);                                     // 10
    // 0x1000BC16: std::string of pszName, OpenFile.
    virtual HANDLE Open(const char* pszName, DWORD dwAccess, DWORD dwSize);     // 11
    // 0x1000BBAA: -1.
    virtual HANDLE OpenStub();                                                  // 12
    // 0x1000BBAE: 0.
    virtual int QueryStub();                                                    // 13
    // 0x100069DB: the archive fields around CreateWriteFile (slot 15).
    virtual BOOL CreateWriteArchive(CJArchiveFm* pArchive, const char* pszName,
                                    DWORD dwSize);                              // 14
    // 0x10008D6B: MakeDirectoryPath, an existing file deleted (slot 16), OpenFile(GENERIC_WRITE);
    // the current directory restored.
    virtual HANDLE CreateWriteFile(const char* pszName, DWORD dwSize);          // 15
    // 0x10007988: refuses an open file (" DeleteFile "); the entry cleared (qwNextChain kept);
    // its space is NOT given back (no AddFreeSpace).
    virtual BOOL DeleteFile(const char* pszName);                               // 16
    // 0x10007D38: write handle: the SPackObj gets the size, m_cache.FlushDirty.
    virtual BOOL Close(HANDLE hFile);                                           // 17
    // 0x10007E82
    virtual BOOL Read(HANDLE hFile, void* pBuffer, DWORD dwSize, DWORD* pdwRead); // 18
    // 0x10007FCF
    virtual BOOL Write(HANDLE hFile, const void* pBuffer, DWORD dwSize,
                       DWORD* pdwWritten);                                      // 19
    // CPFileManager.cpp
    // 0x10004037: g_szExeDir.
    virtual const char* GetExeDirectory();                                      // 20
    // 0x1000403D: g_szExeName.
    virtual const char* GetExeFileName();                                       // 21
    // 0x10004043: *pPos = m_qwCurDirPos; returns pPos (the hidden return pointer of the original).
    virtual LARGE_INTEGER* GetCurrentDirectoryPos(LARGE_INTEGER* pPos);         // 22
    // 0x1000405B: m_qwCurDirPos = pos; 1.
    virtual BOOL SetCurrentDirectoryPos(LARGE_INTEGER pos);                     // 23
    // 0x1000B899: a new directory block with "." and "..".
    virtual BOOL CreateDirectory(const char* pszName);                          // 24
    // 0x10005D3B: DeleteDirectoryContents, the entry cleared; "*.*" = the current directory's
    // contents.
    virtual BOOL RemoveDirectory(const char* pszName);                          // 25
    // 0x10004075: m_qwCurDirPos = PACK_ROOT_DIR_POS.
    virtual BOOL ResetDirectory();                                              // 26
    // 0x1000408A: token by token (NextPathToken), "Z:\" = the root; refused while locked.
    virtual BOOL SetCurrentDirectory(const char* pszName);                      // 27
    // 0x10004249: "Z:\" + the path up from the ".." entries.
    virtual DWORD GetCurrentDirectory(DWORD cchOut, char* pszOut);              // 28
    // 0x1000484C: strcpy to m_szRootDir.
    virtual BOOL SetRootDirectory(const char* pszPath);                         // 29
    // 0x10004868
    virtual BOOL GetRootDirectory(char* pszOut);                                // 30
    // 0x1000490A: pattern into pHandle, then FindNextFile (slot 32).
    virtual FM_FIND_HANDLE* FindFirstFile(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                          FM_FIND_DATA* pData);                 // 31
    // 0x10005F89: the next matching entry; follows qwNextChain to the next block.
    virtual BOOL FindNextFile(FM_FIND_HANDLE* pHandle, FM_FIND_DATA* pData);    // 32
    // 0x10004990: 1.
    virtual BOOL FindClose(FM_FIND_HANDLE* pHandle);                            // 33
    // open files
    // 0x10008179: locked: the m_lockCache name; else GetDirectoryPath + the entry name (no
    // backslash added).
    virtual BOOL GetFileName(HANDLE hFile, char* pszOut, DWORD cchOut);         // 34
    // 0x10008320: *pdwSizeHigh = 0; SOpenFile::dwSize.
    virtual DWORD GetFileSize(HANDLE hFile, DWORD* pdwSizeHigh);                // 35
    // 0x100083C8: from the SPackObj.
    virtual BOOL GetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite); // 36
    // 0x100084D9: the SPackObj rewritten.
    virtual BOOL SetFileTime(HANDLE hFile, FILETIME* pftCreation, FILETIME* pftLastWrite); // 37
    // 0x10008613: FILE_BEGIN / FILE_CURRENT / FILE_END within [0, dwSize]; -1 outside.
    virtual DWORD Seek(HANDLE hFile, LONG lDistance, DWORD dwMoveMethod);       // 38
    // CPFileManager.cpp
    // 0x10010804
    virtual HWND GetHwnd();                                                     // 39
    // 0x1001080B
    virtual HWND SetHwnd(HWND hWnd);                                            // 40
    // 0x10010818
    virtual PFN_FM_CALLBACK SetCallback(PFN_FM_CALLBACK pfnCallback);           // 41
    // import / export, LOCK
    // 0x10010825: a plain directory (FindFirstFileA walk) into the pack, recursively.
    virtual BOOL ImportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                 const char* pszName, BYTE bOverwrite);         // 42
    // 0x10010A6C
    virtual BOOL ImportFile(const char* pszSrcDir, const char* pszDstDir,
                            const char* pszFileName, BYTE bOverwrite);          // 43
    // 0x10010D07
    virtual BOOL ExportDirectory(const char* pszSrcDir, const char* pszDstDir,
                                 const char* pszName, BYTE bOverwrite);         // 44
    // 0x10010F14 (IDA: __userpurge with ebx; the four arguments are the real ones): copies
    // through m_abCopyBuf.
    virtual BOOL ExportFile(const char* pszSrcDir, const char* pszDstDir,
                            const char* pszFileName, BYTE bOverwrite);          // 45
    // CPFileManager.cpp
    // 0x100049A4: the callback silenced, Open (slot 11) by nMode, Close; 0 or -1.
    virtual int Access(const char* pszName, int nMode);                         // 46
    // 47 ShowFileDialog, 48 TraverseDirectory: IFileManager bodies.
    // 0x100110FD: re-enters the current directory (slots 28 + 27) when open and no file is open.
    virtual BOOL RefreshCurrentDirectory();                                     // 49
    // 0x1001115C: 0.
    virtual int OptionStub(DWORD dwOption);                                     // 50
    // 51 GetVersion, 52 CheckVersion: IFileManager bodies.
    // import / export, LOCK
    // 0x10011C2D: " LOCK ": refused when locked or writable; TraverseDirectory (slot 48) with
    // LockEnumCallback fills m_lockCache; m_bLocked = 1.
    virtual BOOL LockDirectory(DWORD dwParam);                                  // 53
    // 0x10011689: " UNLOCK ": m_lockCache cleared, m_bLocked = 0.
    virtual BOOL UnlockDirectory();                                             // 54

private:
    friend class CPageCache;        // WriteCachePage

    // --- CPFileManager.cpp ---------------------------------------------------------------------
    // 0x10003B35 (CPageCache, through m_pOwner): pPage->abData written at nIndex << 12;
    // "PAGE_SIZE == NumberOfBytesWritten" message on a short write.
    void WriteCachePage(SCachePage* pPage);
    // 0x10003BC7: cb bytes at m_qwIoPos through the page cache; m_qwIoPos advances.
    BOOL ReadRaw(void* pBuffer, DWORD cb, DWORD* pcbRead);
    // 0x10003D66: as ReadRaw; the pages become dirty; m_qwFileSize grows when written past it.
    BOOL WriteRaw(const void* pBuffer, DWORD cb, DWORD* pcbWritten);
    // 0x10003F12: m_qwIoPos = 0.
    void ResetIoPos();
    // 0x10003F21: every entry of the current directory removed (subdirectories through slot
    // 25, files through slot 16).
    BOOL DeleteDirectoryContents();
    // 0x10004468: the current directory's path (walking the ".." entries) into pszOut.
    DWORD GetDirectoryPath(DWORD cchOut, char* pszOut);
    // 0x1000464A: every directory of pszPath entered, created when missing.
    BOOL MakeDirectoryPath(const char* pszPath);
    // 0x10004884: as FindFirstFile with bMatchAll = 1 (every entry, also the empty ones).
    FM_FIND_HANDLE* InitFindHandle(FM_FIND_HANDLE* pHandle, const char* pszPattern,
                                   FM_FIND_DATA* pData);
    // 0x10005665 / 0x100056C9: one entry at m_qwIoPos (ReadRaw / WriteRaw, "dwRead ==
    // sizeof(SPackObj)" / "dwWrite == sizeof(SPackObj)").
    void ReadObjPlain(SPackObj* pObj);
    void WriteObjPlain(const SPackObj* pObj);
    // 0x1000572D / 0x100057DD: as the plain ones, Blowfish-decoded / -encoded (m_blowFish).
    void ReadObjEncrypted(SPackObj* pObj);
    void WriteObjEncrypted(const SPackObj* pObj);
    // 0x1000588D: header (key check when pszKey is not empty), root "." entry + 19 empty entries;
    // chooses m_pfnReadObj / m_pfnWriteObj.
    BOOL WriteNewHeader(const char* pszKey);
    // 0x10005A01: header read and checked (signature, version, key check); m_qwFileSize.
    BOOL ReadHeader(const char* pszKey);
    // 0x10004996 (PFN_FM_CALLBACK, FLIRT-classed as library): nonzero for nType 1, so the error
    // messages (type 1) are swallowed and the assertion boxes (type 0) still shown. Installed by
    // Access 0x100049A4 and ImportDirectory 0x10010825 while they probe.
    static int __cdecl SilentCallback(int nType, const char* pszText, const char* pszCaption);

    // --- open files ----------------------------------------------------------------------------
    // 0x1000B30B: GENERIC_READ (an existing file; locked: through m_lockCache) or GENERIC_WRITE
    // (a new entry with dwSize bytes reserved); the new id or -1.
    HANDLE OpenFile(const std::string& strName, DWORD dwAccess, DWORD dwSize);
    // 0x1000B84F: pArchive's manager / handle / write flag / own-handle flag / buffer position
    // set around OpenFile.
    BOOL OpenArchiveInternal(CJArchiveFm* pArchive, const std::string& strName, DWORD dwAccess,
                             DWORD dwSize);

    // --- free-space management -------------------------------------------------------------------
    // 0x10007893: every free-position list freed, m_freeMap cleared, m_bFreeMapDirty = 1.
    void ClearFreeSpaceMap();
    // 0x1000A3AA: qwPos added to the list of the size cb (created on first use).
    void AddFreeSpace(DWORD cb, unsigned __int64 qwPos);
    // 0x1000AA05: the header, every directory block and every file into pAlloc.
    void EnumerateUsedSpace(CAlloc* pAlloc);
    // 0x1000AD2A: the next free id (1..0x7FFFFFFE, skipping ids in use), inserted into
    // m_openFiles.
    int NewFileId();
    // 0x1000AD9D: m_freeMap rebuilt from the gaps between the used extents (CAlloc).
    void RebuildFreeSpaceMap();
    // 0x1000AEEA: the position of cb free bytes: best fit from m_freeMap (the rest returned), else
    // m_qwFileSize (appended). The map is rebuilt first when dirty or older than 10 s.
    unsigned __int64 AllocateSpace(DWORD cb);
    // 0x1000B015: a free entry of the current directory (a new block chained when all are used);
    // its position, the entry into *pOut.
    unsigned __int64 AllocDirEntry(SPackObj* pOut);

    // --- import / export, LOCK ------------------------------------------------------------------
    // 0x10011A8D: m_lockCache[pszPath] = qwPos.
    BOOL AddLockEntry(const char* pszPath, unsigned __int64 qwPos);
    // 0x10011ADA (PFN_FM_TRAVERSE, pContext = SLockEnumContext*): keeps the traversal path in the
    // file-scope buffer (0x1003B970, depth 0x1003B96C) and adds every file with AddLockEntry.
    static void __cdecl LockEnumCallback(int nEvent, FM_FIND_DATA* pData, void* pContext);

    CPFileManager(const CPFileManager&);
    CPFileManager& operator=(const CPFileManager&);

public:
    CBlowFish                                           m_blowFish;         // +0004
    HANDLE                                              m_hFile;            // +4176 -1 = closed
    BYTE                                                m_bWritable;        // +4180 opened read / write
    BYTE                                                m_bWriteFileOpen;   // +4181 one write file at a time
    SPackHeader                                         m_header;           // +4182
    BYTE                                                m_bLocked;          // +4438 LOCK state
    stdext::hash_map<int, SOpenFile>                    m_openFiles;        // +4439 id -> open file
    int                                                 m_nNextFileId;      // +4479 last id given out
    // Locked mode: full path (as LockDirectory cased it) -> position of the file's SPackObj.
    stdext::hash_map<std::string, unsigned __int64>     m_lockCache;        // +4483
    // Free space: size -> positions of free extents of that size (lists allocated with new).
    std::map<DWORD, std::list<unsigned __int64>*>       m_freeMap;          // +4523
    CPageCache                                          m_cache;            // +4535 (m_pOwner at +4591)
    unsigned __int64                                    m_qwCurDirPos;      // +4595 current directory block
    unsigned __int64                                    m_qwIoPos;          // +4603 ReadRaw / WriteRaw position
    unsigned __int64                                    m_qwFileSize;       // +4611 container size
    SFMInfo*                                            m_pInfo;            // +4619 RegisterFMInfo entry
    BOOL                                                m_bFreeMapDirty;    // +4623 rebuild before the next AllocateSpace
    DWORD                                               m_dwFreeMapTick;    // +4627 GetTickCount of the last rebuild
    BYTE                                                m_abCopyBuf[1024];  // +4631 ExportFile copy buffer
    PFN_FM_CALLBACK                                     m_pfnCallback;      // +5655
    HWND                                                m_hWnd;             // +5659 owner of the message boxes
    char                                                m_szRootDir[MAX_PATH]; // +5663
    PFN_READ_OBJ                                        m_pfnReadObj;       // +5923
    PFN_WRITE_OBJ                                       m_pfnWriteObj;      // +5927
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(CPFileManager, m_blowFish) == 4);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_hFile) == 4176);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_bWritable) == 4180);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_header) == 4182);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_bLocked) == 4438);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_openFiles) == 4439);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_nNextFileId) == 4479);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_lockCache) == 4483);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_freeMap) == 4523);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_cache) == 4535);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_qwCurDirPos) == 4595);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_qwIoPos) == 4603);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_qwFileSize) == 4611);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_pInfo) == 4619);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_bFreeMapDirty) == 4623);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_dwFreeMapTick) == 4627);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_abCopyBuf) == 4631);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_pfnCallback) == 5655);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_hWnd) == 5659);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_szRootDir) == 5663);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_pfnReadObj) == 5923);
C_ASSERT(FIELD_OFFSET(CPFileManager, m_pfnWriteObj) == 5927);
C_ASSERT(sizeof(CPFileManager) == 0x172B);

#include "CAutoSavePath.h"
