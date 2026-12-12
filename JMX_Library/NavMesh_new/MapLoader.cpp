#include "NavMesh_new/MapLoader.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "NavMesh_new/CNavTextReader.h"        // CNavTextReader, NavLine_ReadInt / NavLine_ReadToken
#include "GFXFileManager/GFXFileManager.h"
#include "GFXFileManager/JArchiveFm.h"
#include "NavMesh_new/RegionManagerBody.h"     // SNavCallBack / SNavCallBack2 (the pools)
#include "NavMesh_new/RTNavMeshDungeon.h"
#include "NavMesh_new/RTNavMeshObj.h"
#include "NavMesh_new/RTNavMeshTerrain.h"

static const char s_szMapLoaderFile[] =
    "D:\\WORK2005\\Source\\JMX_Library\\NavMesh_new\\MapLoader.cpp";


// 0x9A7BE0: the static constructor of the loader. It runs before the pools below (0x9AC3F0 ..)
// in the binary as here, so the pools are destroyed first in both; the loader's Clear then
// works on destroyed pools (no meshes are left at exit in practice).
CMapLoader g_MapLoader;

namespace
{

// The whole file into a new buffer (bTerminate: one byte more, set to 0); the position is set
// to the start first. The caller deletes the buffer.
char* ReadWholeFile(IFileManager* pFileManager, HANDLE hFile, int* pnSize, bool bTerminate)
{
    int nSize = (int)pFileManager->GetFileSize(hFile, NULL);
    char* pBuffer;
    if (bTerminate)
    {
        pBuffer = (char*)::operator new(nSize + 1);
        pBuffer[nSize] = 0;
    }
    else
    {
        pBuffer = (char*)::operator new(nSize);
    }
    pFileManager->Seek(hFile, 0, FILE_BEGIN);
    DWORD dwRead;
    pFileManager->Read(hFile, pBuffer, nSize, &dwRead);
    *pnSize = nSize;
    return pBuffer;
}

// sub_989A60(reader, 1, 1) on the text after the 12-byte header of an .ifo file.
void AttachIfoText(CStringLineReader* pReader, char* pBuffer, int nSize)
{
    pReader->m_bSingleBreaks = TRUE;
    pReader->m_bSkipBlanks = TRUE;
    pReader->Attach(pBuffer + 12, nSize - 12);
}

// The separator set of the quoted names.
void InitQuoteSeparators(STRING_SEPARATORS* pSeparators)
{
    pSeparators->nCount = 0;
    pSeparators->chLast = 0;
    NavSeparators_Add(pSeparators, '"');
}

// The inline skip of a file header (FindNvmObject): a buffered read of nSize bytes without the
// copy.
void Archive_SkipBuffered(CJArchiveFm* pArchive, UINT nSize)
{
    if (pArchive->m_pCur + nSize > pArchive->m_pEnd)
        pArchive->Refill((UINT)(pArchive->m_pCur - pArchive->m_pEnd + nSize));
    pArchive->m_pCur += nSize;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// The file headers (chunk 61)

namespace
{

// The 12-byte signature as one value (the single 12-byte read of the binary).
struct SFileSignature
{
    char    sz[12];
};

}  // namespace

// sub_9B27E0
CJArchiveFm& operator>>(CJArchiveFm& ar, SNavResHeader& header)
{
    ar.ReadValue(*reinterpret_cast<SFileSignature*>(header.szSignature));
    for (int i = 0; i < 13; ++i)
        ar.ReadValue(header.adwValue[i]);
    return ar;
}

// sub_9B29E0
CJArchiveFm& operator>>(CJArchiveFm& ar, SNavCpdHeader& header)
{
    ar.ReadValue(*reinterpret_cast<SFileSignature*>(header.szSignature));
    for (int i = 0; i < 7; ++i)
        ar.ReadValue(header.adwValue[i]);
    return ar;
}

// ---------------------------------------------------------------------------------------------
// CNavObjMeshCache

// sub_9ABFD0
CNavObjMeshCache::CNavObjMeshCache()
{
    m_nMaxUnused = 1024;
    m_pfnLoad = NULL;
    m_pfnUnload = NULL;
    m_pOwner = NULL;
}

// sub_9AC0C0
CRTNavMesh* CNavObjMeshCache::AcquireEx(const std::string* pstrName, int* pnRef,
                                        int* pbFromUnused)
{
    EntryMap::iterator it = m_mapMesh.find(*pstrName);
    if (it == m_mapMesh.end())
    {
        *pbFromUnused = 0;
        // As in Acquire: the original leaves pMesh to the load callback.
        Entry entry;
        entry.nRef = 1;
        entry.pMesh = NULL;
        entry.itUnused = std::list<const std::string*>::iterator();
        if (!(m_pOwner->*m_pfnLoad)(pstrName, &entry.pMesh))
        {
            *pnRef = -1;
            return NULL;
        }
        m_mapMesh.insert(EntryMap::value_type(*pstrName, entry));
        *pnRef = 1;
        return entry.pMesh;
    }
    Entry& entry = it->second;
    if (entry.nRef)
    {
        *pbFromUnused = 0;
    }
    else
    {
        m_listUnused.erase(entry.itUnused);
        *pbFromUnused = 1;
    }
    *pnRef = ++entry.nRef;
    return entry.pMesh;
}

void CNavObjMeshCache::FlushUnused()
{
    while (m_listUnused.size())
    {
        const std::string* pstrName = m_listUnused.front();
        EntryMap::iterator it = m_mapMesh.find(*pstrName);
        (m_pOwner->*m_pfnUnload)(it->second.pMesh);
        m_mapMesh.erase(it);
        m_listUnused.pop_front();
    }
}

// ---------------------------------------------------------------------------------------------
// CMapLoader: the files of Initialize

void CMapLoader::LoadMapInfo(CJArchiveFm* pArchive)
{
    if (pArchive->m_hFile == INVALID_HANDLE_VALUE)
    {
        if (!BSAssertDialog(43, s_szMapLoaderFile, "ar.IsOpen()"))
            DebugBreak();
        if (pArchive->m_hFile == INVALID_HANDLE_VALUE)
            return;
    }
    // The file header ("JMXV" and the version) is read over a preset copy and not checked.
    DWORD adwHeader[3];
    adwHeader[0] = 0x56584D4A;
    adwHeader[1] = 0;
    adwHeader[2] = 0;
    pArchive->Read((char*)adwHeader, sizeof(adwHeader));
    pArchive->Read((char*)&m_MapInfo, sizeof(m_MapInfo));
    pArchive->Read((char*)m_abRegionBit, sizeof(m_abRegionBit));
}

void CMapLoader::LoadObjectInfo(HANDLE hSrc)
{
    if (hSrc == INVALID_HANDLE_VALUE
        && !BSAssertDialog(56, s_szMapLoaderFile, "hSrc(%s) != INVALID_HANDLE_VALUE", "ObjInfo"))
    {
        DebugBreak();
    }
    int nSize;
    char* pBuffer = ReadWholeFile(m_pFileManager, hSrc, &nSize, true);
    CNavTextReader reader;
    std::string strToken;
    STRING_SEPARATORS separators;
    InitQuoteSeparators(&separators);
    AttachIfoText(&reader, pBuffer, nSize);
    NavLine_ReadInt(reader.NextNonEmptyLine());       // the count (not used)
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        NavLine_ReadInt(pLine);
        DWORD dwID = 0;
        sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwID);
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        SObjInfo info;
        info.dwID = dwID;
        info.strName.assign(strToken.c_str());
        m_vecObjInfo.push_back(info);
    }
    ::operator delete(pBuffer);
}

void CMapLoader::LoadObjectExtInfo(HANDLE hSrc)
{
    if (hSrc == INVALID_HANDLE_VALUE
        && !BSAssertDialog(101, s_szMapLoaderFile, "hSrc(%s) != INVALID_HANDLE_VALUE",
                           "ObjExtInfo"))
    {
        DebugBreak();
    }
    int nSize;
    char* pBuffer = ReadWholeFile(m_pFileManager, hSrc, &nSize, true);
    CNavTextReader reader;
    std::string strToken;
    STRING_SEPARATORS separators;
    InitQuoteSeparators(&separators);
    AttachIfoText(&reader, pBuffer, nSize);
    int nObjSize = NavLine_ReadInt(reader.NextNonEmptyLine());
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        DWORD dwID = 0;
        sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwID);
        SNavObjExtInfo info;
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        info.strName1.assign(strToken.c_str());
        pLine->SkipPast('"');
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        info.strName2.assign(strToken.c_str());
        SNavObjExtInfo& rInfo = m_sObjExtInfo[dwID];
        rInfo.strName1.assign(info.strName1, 0, std::string::npos);
        rInfo.strName2.assign(info.strName2, 0, std::string::npos);
    }
    if ((size_t)nObjSize != m_sObjExtInfo.size()
        && !BSAssertDialog(141, s_szMapLoaderFile, "lnObjSize == m_sObjExtInfo.size()"))
    {
        DebugBreak();
    }
    ::operator delete(pBuffer);
}

void CMapLoader::LoadTile2D(IFileManager* pFileManager, HANDLE hSrc)
{
    if (hSrc == INVALID_HANDLE_VALUE
        && !BSAssertDialog(265, s_szMapLoaderFile, "h != INVALID_HANDLE_VALUE"))
    {
        DebugBreak();
    }
    int nSize;
    char* pBuffer = ReadWholeFile(pFileManager, hSrc, &nSize, false);
    CNavTextReader reader;
    std::string strToken;
    STRING_SEPARATORS separators;
    InitQuoteSeparators(&separators);
    AttachIfoText(&reader, pBuffer, nSize);
    NavLine_ReadInt(reader.NextNonEmptyLine());       // the count (not used)
    // The path is built for every tile and never used.
    std::string strPath;
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        NavLine_ReadInt(pLine);
        DWORD dwID = 0;
        sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x", &dwID);
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        if (pLine->GetData() != '"'
            && !BSAssertDialog(299, s_szMapLoaderFile, "pStr->GetData() == '\"'"))
        {
            DebugBreak();
        }
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        SNavTile2DInfo info;
        info.dwID = dwID;
        info.strName.assign(strToken.c_str());
        _strlwr_s(&info.strName[0], info.strName.size() + 1);
        m_vecTile2D.push_back(info);
        strPath.assign("tile2d\\", 7);
        strPath.append(strToken.c_str());
    }
    ::operator delete(pBuffer);
}

// ---------------------------------------------------------------------------------------------
// CMapLoader: Initialize / Clear and the dungeons

BOOL CMapLoader::Initialize(IFileManager* pFileManager, const char* pszPath)
{
    Clear();
    m_dw14 = 1;
    if (pFileManager)
    {
        m_pFileManager = pFileManager;
    }
    else
    {
        // The binary also copies pszPath into a string it never reads.
        if (!m_AutoFileManager.LoadDll("GFXFileManager.dll"))
        {
            if (!BSAssertDialog(331, s_szMapLoaderFile,
                                "GFXFileManager.dll Load Fail!(MapLoader::Initialize)"))
            {
                DebugBreak();
            }
            return FALSE;
        }
        m_pFileManager = m_AutoFileManager.CreateObject(0, "", 2, 0, NULL);
        m_bOwnFileManager = TRUE;
        std::string strRoot(pszPath);
        strRoot.append("data\\", 5);
        m_pFileManager->SetRootDirectory(strRoot.c_str());
    }
    InitDirectionTable();
    // The archive of mapinfo.mfo stays open until the end (its destructor closes it).
    CJArchiveFm ar;
    m_pFileManager->OpenArchive(&ar, "navmesh\\mapinfo.mfo", GENERIC_READ, 0);
    LoadMapInfo(&ar);
    HANDLE hFile = m_pFileManager->Open("navmesh\\object.ifo", GENERIC_READ, 0);
    LoadObjectInfo(hFile);
    m_pFileManager->Close(hFile);
    hFile = m_pFileManager->Open("navmesh\\objext.ifo", GENERIC_READ, 0);
    LoadObjectExtInfo(hFile);
    m_pFileManager->Close(hFile);
    hFile = m_pFileManager->Open("navmesh\\tile2d.ifo", GENERIC_READ, 0);
    LoadTile2D(m_pFileManager, hFile);
    m_pFileManager->Close(hFile);
    hFile = m_pFileManager->Open("dungeon\\dungeoninfo.txt", GENERIC_READ, 0);
    LoadDungeonInfo(hFile);
    m_pFileManager->Close(hFile);
    return TRUE;
}

// 0x9A7BE0 (IDA's CAutoFileManager::ctor). The members are the compiler's (the vectors empty,
// the maps, the set, the cache, the list and the map +28D4); the stores follow the binary.
CMapLoader::CMapLoader()
{
    m_ObjMeshCache.m_pfnLoad = &CMapLoader::LoadObjMesh;
    m_ObjMeshCache.m_pfnUnload = &CMapLoader::UnloadMesh;
    m_ObjMeshCache.m_pOwner = this;
    m_pFileManager = NULL;
    m_MapInfo.nHeight = 0;
    m_MapInfo.nWidth = 0;
    m_dw14 = 1;
    m_bOwnFileManager = FALSE;
    m_by2088 = 0;
}

// CMapLoader::dtor (0x9A7EB0). Clear, then the members (the map +28D4, the list, the cache,
// the set, the dungeon maps, the objext map, the object vector, the CAutoFileManager member
// with its "Ref != 0" check, the tile vector); ms_pInstance is cleared after all of them
// (the CSingletonT base destructor).
CMapLoader::~CMapLoader()
{
    Clear();
}

BOOL CMapLoader::Clear()
{
    FlushUnusedMeshes();
    for (DungeonInfoMap::iterator it = m_sDungeonInfo.begin(); it != m_sDungeonInfo.end(); ++it)
        delete it->second;
    m_sDungeonInfo.clear();
    // The name map is emptied with them (the binary keeps the deleted infos in it, and the next
    // Initialize asserts for every dungeon name, 217). The object / objext / tile tables stay
    // filled as in the binary; a second Initialize appends them behind the indexed entries.
    m_sDungeonInfoH.clear();
    memset(m_abRegionBit, 0, sizeof(m_abRegionBit));
    if (m_bOwnFileManager && m_AutoFileManager.m_hDll && m_pFileManager)
    {
        // The release of the manager to the DLL (inline in the server build).
        typedef void (__stdcall* PFN_RELEASE_OBJECT)(IFileManager* pObject);
        PFN_RELEASE_OBJECT pfnRelease = (PFN_RELEASE_OBJECT)GetProcAddress(
            m_AutoFileManager.m_hDll, "GFXDllReleaseObject");
        pfnRelease(m_pFileManager);
        --m_AutoFileManager.m_nRef;
    }
    m_bOwnFileManager = FALSE;
    m_pFileManager = NULL;
    if (m_AutoFileManager.m_hDll)
    {
        if (m_AutoFileManager.m_nRef)
        {
            BSMessageBox(NULL, "Ref != 0", "FreeDll Fail!", 0);
        }
        else
        {
            FreeLibrary(m_AutoFileManager.m_hDll);
            m_AutoFileManager.m_hDll = NULL;
        }
    }
    m_list28C8.clear();
    return TRUE;
}

BOOL CMapLoader::FindNvmObject(SNvmObjEntry* pOut, DWORD dwID)
{
    CJArchiveFm ar;
    char szPath[256];
    sprintf_s(szPath, sizeof(szPath), "navmesh\\nv_%04x.nvm", HIWORD(dwID));
    if (!m_pFileManager->OpenArchive(&ar, szPath, GENERIC_READ, 0))
        return FALSE;
    Archive_SkipBuffered(&ar, 12);              // the file header
    WORD wCount;
    ar.ReadValue(wCount);
    for (int i = 0; i < (int)wCount; ++i)
    {
        ar.Read((char*)pOut, sizeof(SNvmObjEntry));
        if (pOut->wUID == LOWORD(dwID))
            return TRUE;
        WORD wLinks;
        ar.ReadValue(wLinks);
        ar.Skip(6 * (int)wLinks);
    }
    return FALSE;
}

void CMapLoader::LoadDungeonInfo(HANDLE hSrc)
{
    if (hSrc == INVALID_HANDLE_VALUE
        && !BSAssertDialog(177, s_szMapLoaderFile, "hSrc(%s) != INVALID_HANDLE_VALUE", "DofInfo"))
    {
        DebugBreak();
    }
    int nSize;
    char* pBuffer = ReadWholeFile(m_pFileManager, hSrc, &nSize, true);
    CNavTextReader reader;
    std::string strToken;
    STRING_SEPARATORS separators;
    InitQuoteSeparators(&separators);
    // The whole text (the file has no 12-byte header).
    reader.m_bSingleBreaks = TRUE;
    reader.m_bSkipBlanks = TRUE;
    reader.Attach(pBuffer, nSize);
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        // Only the low byte of the flag is tested.
        if (!(BYTE)NavLine_ReadInt(pLine))
            continue;
        UINT nRid = (UINT)NavLine_ReadInt(pLine);
        if (nRid >= 0x8000
            && !BSAssertDialog(205, s_szMapLoaderFile, "iRid >= 0 && iRid <= 0x7FFF"))
        {
            DebugBreak();
        }
        WORD wDungeonID = (WORD)(nRid | 0x8000);
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        _strlwr_s(const_cast<char*>(strToken.c_str()), strToken.size() + 1);
        SDungeonInfo* pDI = new SDungeonInfo;
        pDI->wDungeonID = wDungeonID;
        pDI->m_sDofName.assign(strToken.c_str());
        m_sDungeonInfo[wDungeonID] = pDI;
        if (m_sDungeonInfoH.find(pDI->m_sDofName) != m_sDungeonInfoH.end()
            && !BSAssertDialog(217, s_szMapLoaderFile,
                               "m_sDungeonInfoH.find(pDI->m_sDofName) == m_sDungeonInfoH.end()"))
        {
            DebugBreak();
        }
        m_sDungeonInfoH[pDI->m_sDofName] = pDI;
    }
    ::operator delete(pBuffer);

    // The entrances: the objects of objext.ifo with a second name.
    for (ObjExtInfoMap::iterator it = m_sObjExtInfo.begin(); it != m_sObjExtInfo.end(); ++it)
    {
        if (!it->second.strName2.size())
            continue;
        DWORD dwID = it->first;
        SNvmObjEntry entry;
        if (!FindNvmObject(&entry, dwID))
            continue;                           // nullsub_1 (an empty trace call)
        const SObjInfo& obj = m_vecObjInfo.at(entry.dwObjIndex);
        DungeonInfoNameMap::iterator itH = m_sDungeonInfoH.find(obj.strName);
        if (itH == m_sDungeonInfoH.end()
            && !BSAssertDialog(238, s_szMapLoaderFile, "itH != m_sDungeonInfoH.end()"))
        {
            DebugBreak();
        }
        SDungeonInfo* pDI = itH->second;
        // The binary sets both matrices to the identity first; RotationY sets every element.
        Matrix44 matWorld;
        Matrix44_RotationY(&matWorld, entry.fYaw);
        matWorld._41 = entry.vPos.x;
        matWorld._42 = entry.vPos.y;
        matWorld._43 = entry.vPos.z;
        Matrix44 matTemp;
        Matrix44 matInvWorld = *Matrix44_InverseAffine(&matTemp, &matWorld);
        if (pDI->m_sEnterPos.find(it->second.strName2) != pDI->m_sEnterPos.end()
            && !BSAssertDialog(250, s_szMapLoaderFile,
                               "pDI->m_sEnterPos.find(OEI.m_sDgnEntranceName) == "
                               "pDI->m_sEnterPos.end()"))
        {
            DebugBreak();
        }
        SDungeonEnterPos& pos = pDI->m_sEnterPos[it->second.strName2];
        pos.wRegionID = HIWORD(dwID);
        pos.fAngle = entry.fYaw;
        pos.vPos = entry.vPos;
        pos.matWorld = matWorld;
        pos.matInvWorld = matInvWorld;
    }
}

// ---------------------------------------------------------------------------------------------
// CMapLoader: the direction table

BOOL CMapLoader::InitDirectionTable()
{
    for (int i = 0; i < 256; ++i)
    {
        float fAngle = (float)((double)i * 0.02454360015690327);
        m_afDir[i][0] = (float)cos((double)fAngle);
        m_afDir[i][1] = (float)-sin((double)fAngle);
    }
    return TRUE;
}

void CMapLoader::GetDirection(BYTE byIndex, float* pOut)
{
    ((DWORD*)pOut)[0] = ((const DWORD*)m_afDir[byIndex])[0];
    ((DWORD*)pOut)[1] = ((const DWORD*)m_afDir[byIndex])[1];
}

BYTE CMapLoader::FindDirection(const float* pDir)
{
    // An int index: the original's BYTE always holds "< 256" and loops for ever on a direction
    // that is not in the table.
    for (int nIndex = 0; nIndex < 256; ++nIndex)
    {
        if (pDir[0] == m_afDir[nIndex][0] && pDir[1] == m_afDir[nIndex][1])
            return (BYTE)nIndex;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CMapLoader: the regions, the object meshes and the dungeons

BOOL CMapLoader::IsRegionBitSet(WORD wIndex)
{
    return (m_abRegionBit[wIndex >> 3] & (BYTE)(0x80 >> (wIndex & 7))) != 0;
}

BOOL CMapLoader::IsRegionEnabled(WORD wRegionID)
{
    if (wRegionID & 0x8000)
        return FALSE;
    if ((short)LOBYTE(wRegionID) >= m_MapInfo.nWidth || HIBYTE(wRegionID) >= m_MapInfo.nHeight)
        return FALSE;
    return IsRegionBitSet((WORD)((HIBYTE(wRegionID) << 8) + LOBYTE(wRegionID))) != 0;
}

void CMapLoader::FlushUnusedMeshes()
{
    m_ObjMeshCache.FlushUnused();
}

SDungeonInfo* CMapLoader::GetDungeonInfo(WORD wDungeonID)
{
    DungeonInfoMap::iterator it = m_sDungeonInfo.find(wDungeonID);
    if (it == m_sDungeonInfo.end()
        && !BSAssertDialog(642, s_szMapLoaderFile, "it != m_sDungeonInfo.end()"))
    {
        DebugBreak();
    }
    return it->second;
}

SDungeonInfo* CMapLoader::GetDungeonInfo(const std::string* pstrName)
{
    DungeonInfoNameMap::iterator it = m_sDungeonInfoH.find(*pstrName);
    if (it == m_sDungeonInfoH.end()
        && !BSAssertDialog(648, s_szMapLoaderFile, "it != m_sDungeonInfoH.end()"))
    {
        DebugBreak();
    }
    return it->second;
}

// ---------------------------------------------------------------------------------------------

BOOL MakeDirectoryPath(std::string strPath)
{
    char szCurDir[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, szCurDir);
    std::string strRest(strPath, 0, std::string::npos);
    while (strRest.size())
    {
        size_t nPos = strRest.find('\\', 0);
        std::string strDir = strRest.substr(0, nPos + 1);
        strRest.assign(strRest.substr(nPos + 1, strRest.size() - nPos), 0, std::string::npos);
        if (!SetCurrentDirectoryA(strDir.c_str()))
        {
            if (!CreateDirectoryA(strDir.c_str(), NULL) || !SetCurrentDirectoryA(strDir.c_str()))
            {
                SetCurrentDirectoryA(szCurDir);
                return FALSE;
            }
        }
    }
    SetCurrentDirectoryA(szCurDir);
    return TRUE;
}

// sub_9AA260. The block count is taken once; the binary checks the indexes (_Xran).
CRTNavMeshDungeon* CMapLoader::AcquireDungeonMesh(const std::string* pstrName, WORD wDungeonID,
                                                  BOOL bInit)
{
    CRTNavMeshDungeon* pMesh = (CRTNavMeshDungeon*)m_ObjMeshCache.Acquire(pstrName);
    if (!pMesh)
        return NULL;
    pMesh->m_pstrName = pstrName;
    if (bInit)
    {
        pMesh->SetDungeonID(wDungeonID);
        size_t nCount = pMesh->m_vecBlock.size();
        for (size_t i = 0; i < nCount; ++i)
            pMesh->m_vecBlock.at(i)->LoadMesh();
        for (size_t i = 0; i < nCount; ++i)
            pMesh->LinkBlockEdges(i);
    }
    return pMesh;
}

// sub_9AA1F0
CRTNavMeshDungeon* CMapLoader::AcquireDungeonMesh(WORD wDungeonID)
{
    DungeonInfoMap::iterator it = m_sDungeonInfo.find(wDungeonID);
    if (it == m_sDungeonInfo.end())
        return NULL;
    return AcquireDungeonMesh(&it->second->m_sDofName, wDungeonID, TRUE);
}

// ---------------------------------------------------------------------------------------------
// The loaders of the meshes (chunk 123)

namespace
{

// The open of a mesh file (inline in every loader): the name as it is with m_dw14, else
// "data\\" + name (std::operator+ sub_6E0130).
BOOL OpenMeshArchive(CMapLoader* pLoader, CJArchiveFm* pArchive, const std::string* pstrName,
                     std::string* pstrDataName)
{
    if (pLoader->m_dw14)
        return pLoader->m_pFileManager->OpenArchive(pArchive, pstrName->c_str(), GENERIC_READ, 0);
    *pstrDataName = "data\\" + *pstrName;
    return pLoader->m_pFileManager->OpenArchive(pArchive, pstrDataName->c_str(), GENERIC_READ,
                                                0);
}

// The close of the archive's file (inline): flush, close, no handle.
void CloseMeshArchive(CJArchiveFm* pArchive)
{
    if (pArchive->m_hFile != INVALID_HANDLE_VALUE)
    {
        pArchive->Flush();
        pArchive->m_pFileManager->Close(pArchive->m_hFile);
    }
    pArchive->m_hFile = INVALID_HANDLE_VALUE;
}

} // namespace

// sub_9AA540. The switch on the last character of the name (read through the string's buffer).
bool CMapLoader::LoadObjMesh(const std::string* pstrName, CRTNavMesh** ppMesh)
{
    switch (pstrName->c_str()[pstrName->size() - 1])
    {
    case 'd':
        *ppMesh = LoadCompoundMesh(pstrName);
        return *ppMesh != NULL;
    case 'f':
        *ppMesh = LoadDungeonMesh(pstrName);
        return *ppMesh != NULL;
    case 'r':
        *ppMesh = LoadResourceMesh(pstrName);
        return *ppMesh != NULL;
    case 's':
        *ppMesh = LoadBmsMesh(pstrName);
        return *ppMesh != NULL;
    default:
        if (!BSAssertDialog(1325, s_szMapLoaderFile, "0"))
            DebugBreak();
        return *ppMesh != NULL;
    }
}

// sub_9AA660
CRTNavMesh* CMapLoader::LoadCompoundMesh(const std::string* pstrName)
{
    SNavCpdHeader header;
    memcpy(header.szSignature, "JMXVCPD 0101", 12);
    memset(header.adwValue, 0, sizeof(header.adwValue));
    CJArchiveFm ar;
    std::string strDataName;
    if (!OpenMeshArchive(this, &ar, pstrName, &strDataName))
        return NULL;
    ar >> header;
    DWORD dwOffset = header.adwValue[0];
    if (!dwOffset)
        return NULL;
    ar.Flush();
    ar.m_pFileManager->Seek(ar.m_hFile, dwOffset, FILE_BEGIN);
    std::string strResName;
    ar.ReadString(strResName);
    CloseMeshArchive(&ar);
    if (!strResName.size())
        return NULL;
    return LoadResourceMesh(&strResName);
}

// sub_9AA920
CRTNavMesh* CMapLoader::LoadDungeonMesh(const std::string* pstrName)
{
    CJArchiveFm ar;
    if (m_dw14)
    {
        if (!m_pFileManager->OpenArchive(&ar, pstrName->c_str(), GENERIC_READ, 0))
            return NULL;
    }
    else
    {
        std::string strDataName = "data\\" + *pstrName;
        if (!m_pFileManager->OpenArchive(&ar, strDataName.c_str(), GENERIC_READ, 0))
        {
            if (!BSAssertDialog(1416, s_szMapLoaderFile, "%s", strDataName.c_str()))
                DebugBreak();
            return NULL;
        }
    }
    CRTNavMeshDungeon* pMesh = new CRTNavMeshDungeon;
    // BUG(GS-3650): the result of Load is not checked; a file with a bad header gives a dungeon
    // mesh without blocks and cells, which the cache keeps as loaded.
    pMesh->Load(&ar);
    return pMesh;
}

// sub_9AAED0
CRTNavMesh* CMapLoader::LoadResourceMesh(const std::string* pstrName)
{
    SNavResHeader header;
    memcpy(header.szSignature, "JMXVRES 0109", 12);
    memset(header.adwValue, 0, sizeof(header.adwValue));
    CJArchiveFm ar;
    if (m_dw14)
    {
        if (!m_pFileManager->OpenArchive(&ar, pstrName->c_str(), GENERIC_READ, 0))
            return NULL;
    }
    else
    {
        std::string strDataName = "data\\" + *pstrName;
        if (!m_pFileManager->OpenArchive(&ar, strDataName.c_str(), GENERIC_READ, 0))
        {
            if (m_dw28C4 == 1)
            {
                m_list28C8.push_back(strDataName);
            }
            else if (!BSAssertDialog(1475, s_szMapLoaderFile, "%s", strDataName.c_str()))
            {
                DebugBreak();
            }
            return NULL;
        }
    }
    ar >> header;
    DWORD dwOffset = header.adwValue[7];
    if (!dwOffset)
        return NULL;
    ar.Flush();
    ar.m_pFileManager->Seek(ar.m_hFile, dwOffset, FILE_BEGIN);
    std::string strMeshName;
    ar.ReadString(strMeshName);
    CloseMeshArchive(&ar);
    CRTNavMesh* pMesh = LoadBmsMesh(&strMeshName);
    if (pMesh && m_by2088 && m_set208C.find(strMeshName) == m_set208C.end())
    {
        m_set208C.insert(strMeshName);
        static_cast<CRTNavMeshObj*>(pMesh)->Simplify();

        char szFileName[0x30C];
        char szDestination[0x30C];
        char szExisting[0x30C];
        m_pFileManager->GetCurrentDirectory(260, szFileName);
        strcpy_s(szDestination, 0x30C, "data_simple_mesh\\");
        strcat_s(szDestination, 0x30C, strMeshName.c_str());
        strcpy_s(szExisting, 0x30C, szFileName);
        strcat_s(szExisting, 0x30C, "data\\");
        strcat_s(szExisting, 0x30C, strMeshName.c_str());
        strcat_s(szFileName, 0x30C, szDestination);
        DWORD dwAttributes = GetFileAttributesA(szFileName);
        if (dwAttributes & FILE_ATTRIBUTE_READONLY)
            SetFileAttributesA(szFileName, dwAttributes & ~FILE_ATTRIBUTE_READONLY);
        std::string strDir = szFileName;
        strDir = strDir.substr(0, strDir.rfind('\\') + 1);
        // The two failures below return NULL for a mesh that was loaded; the mesh goes back to
        // its pool (the binary leaks it).
        if (!MakeDirectoryPath(std::string(strDir.c_str())))
        {
            // "Folder creation failed"
            BSMessageBox(NULL, strDir.c_str(), "\xC6\xFA\xB4\xF5 \xBB\xFD\xBC\xBA \xBD\xC7\xC6\xD0",
                         0);
            g_poolNavMeshObj.Free(static_cast<CRTNavMeshObj*>(pMesh));
            return NULL;
        }
        if (!CopyFileA(szExisting, szFileName, FALSE))
        {
            // "Copy failed"
            BSMessageBox(NULL, strMeshName.c_str(), "\xBA\xB9\xBB\xE7 \xBD\xC7\xC6\xD0", 0);
            g_poolNavMeshObj.Free(static_cast<CRTNavMeshObj*>(pMesh));
            return NULL;
        }
        dwAttributes = GetFileAttributesA(szFileName);
        if (dwAttributes & FILE_ATTRIBUTE_READONLY)
            SetFileAttributesA(szFileName, dwAttributes & ~FILE_ATTRIBUTE_READONLY);
        if (!CRTNavMeshObj::SaveFile(static_cast<CRTNavMeshObj*>(pMesh), m_pFileManager,
                                     szDestination))
        {
            // "Save failed"
            BSMessageBox(NULL, strMeshName.c_str(), "\xC0\xFA\xC0\xE5 \xBD\xC7\xC6\xD0", 0);
        }
    }
    return pMesh;
}

// sub_9AB5D0
CRTNavMesh* CMapLoader::LoadBmsMesh(const std::string* pstrName)
{
    CJArchiveFm ar;
    std::string strDataName;
    if (!OpenMeshArchive(this, &ar, pstrName, &strDataName))
        return NULL;
    SNavObjFileHeader header;
    memset(&header, 0, sizeof(header));
    memcpy(header.szSignature, "JMXVBMS 0110", 12);
    ar.Read((char*)&header, sizeof(header));
    if (!header.dwKeepSize)
        return NULL;
    ar.Flush();
    ar.m_pFileManager->Seek(ar.m_hFile, header.dwKeepSize, FILE_BEGIN);
    CRTNavMeshObj* pMesh = g_poolNavMeshObj.Alloc();
    if (!pMesh->Load(&ar, this, header.dwFlags))
    {
        g_poolNavMeshObj.Free(pMesh);
        return NULL;
    }
    CloseMeshArchive(&ar);
    return pMesh;
}

// sub_9AA060
CRTNavMeshTerrain* CMapLoader::LoadTerrainMesh(WORD wRegionID)
{
    if (!IsRegionEnabled(wRegionID))
        return NULL;
    CJArchiveFm ar;
    char szPath[0x400];
    sprintf_s(szPath, 0x400, "navmesh\\nv_%04x.nvm", wRegionID);
    if (!m_pFileManager->OpenArchive(&ar, szPath, GENERIC_READ, 0))
        return NULL;
    // The 12-byte header is skipped (an inline refill and step of the read position).
    if (ar.m_pCur + 12 > ar.m_pEnd)
        ar.Refill((UINT)(ar.m_pCur - ar.m_pEnd + 12));
    ar.m_pCur += 12;
    CRTNavMeshTerrain* pMesh = g_poolNavMeshTerrain.Alloc();
    pMesh->m_w08 = wRegionID;
    if (!pMesh->Load(&ar))
    {
        g_poolNavMeshTerrain.Free(pMesh);
        return NULL;
    }
    return pMesh;
}

// sub_9AA330. The index is asserted, then checked (at); the objext entry is looked up with
// find (the end iterator asserts 1285, then is dereferenced as in the binary).
SNavMeshInst* CMapLoader::LoadInstance(const SNvmObjEntry* pEntry)
{
    if (pEntry->dwObjIndex >= m_vecObjInfo.size()
        && !BSAssertDialog(1247, s_szMapLoaderFile, "obj.dwID < m_sObjectInfo.size()"))
    {
        DebugBreak();
    }
    SObjInfo* pInfo = &m_vecObjInfo.at(pEntry->dwObjIndex);
    bool bDungeon = pInfo->strName.c_str()[pInfo->strName.size() - 1] == 'f';
    int nRef = 0;
    int bFromUnused;
    CRTNavMesh* pMesh = m_ObjMeshCache.AcquireEx(&pInfo->strName, &nRef, &bFromUnused);
    if (!pMesh)
    {
        BSMessageBox(NULL, pInfo->strName.c_str(), "Load Fail(NavMesh Obj)", 0);
        return NULL;
    }
    // The binary stores the SObjInfo address (its name is the first member).
    pMesh->m_pstrName = &pInfo->strName;
    SNavMeshInst* pInst = SNavMeshInst::Alloc();
    pInst->m_pMesh = pMesh;
    memcpy(&pInst->m_Entry, pEntry, sizeof(SNvmObjEntry));
    Matrix44_RotationY(&pInst->m_matWorld, pEntry->fYaw);
    pInst->m_matWorld._41 = pEntry->vPos.x;
    pInst->m_matWorld._42 = pEntry->vPos.y;
    pInst->m_matWorld._43 = pEntry->vPos.z;
    Matrix44 matInv;
    pInst->m_matInvWorld = *Matrix44_InverseAffine(&matInv, &pInst->m_matWorld);
    if (bDungeon)
    {
        CRTNavMeshDungeon* pDungeon = static_cast<CRTNavMeshDungeon*>(pInst->m_pMesh);
        DWORD dwKey = MAKELONG(pEntry->wUID, pEntry->wIDHigh);
        pDungeon->SetDungeonID(GetDungeonInfo(&pInfo->strName)->wDungeonID);
        ObjExtInfoMap::iterator it = m_sObjExtInfo.find(dwKey);
        if (it == m_sObjExtInfo.end()
            && !BSAssertDialog(1285, s_szMapLoaderFile, "it != m_sObjExtInfo.end()"))
        {
            DebugBreak();
        }
        pInst->m_pBlock = pDungeon->FindBlock(&it->second.strName2);
    }
    return pInst;
}

// ---------------------------------------------------------------------------------------------
// The instances of the object meshes

// sub_9AA520
void CMapLoader::ReleaseInstance(SNavMeshInst* pInst)
{
    m_ObjMeshCache.Release(pInst->m_pMesh->m_pstrName);
    SNavMeshInst::Free(pInst);
}

// sub_9AA620
void CMapLoader::UnloadMesh(CRTNavMesh* pMesh)
{
    if (pMesh->m_nType == 1)
        g_poolNavMeshTerrain.Free(static_cast<CRTNavMeshTerrain*>(pMesh));
    else if (pMesh->m_nType == 2)
        g_poolNavMeshObj.Free(static_cast<CRTNavMeshObj*>(pMesh));
    else if (pMesh->m_nType == 3)
        delete pMesh;
}

// ---------------------------------------------------------------------------------------------
// The pools of the navigation data (IMemory.h; their static constructors 0x9AC3F0 .. 0x9ACB00
// lie in this object's range, in this order). The type names are "NVM001" .. "NVM006"; tag,
// type, items per block and flag are the template arguments of their RTTI names.

// 0x9AC3F0
CInstPool<0x4E564D3030310000ui64, CRTNavMeshTerrain, 10, 1> g_poolNavMeshTerrain;
// 0x9AC5C0
CInstPool<0x4E564D3030320000ui64, CRTNavMeshObj, 1000, 1> g_poolNavMeshObj;
// 0x9AC7A0
CMemPool<0x4E564D3030330000ui64, SNavMeshInst, 1000, 1> g_poolNavMeshInst;
// 0x9AC950
CMemPool<0x4E564D3030340000ui64, _SDunBlock, 1000, 1> g_poolDunBlock;
// 0x9ACA30
CMemPool<0x4E564D3030350000ui64, SNavCallBack2, 1000, 1> g_poolNavCallBack2;
// 0x9ACB00
CMemPool<0x4E564D3030360000ui64, SNavCallBack, 1000, 1> g_poolNavCallBack;

// sub_9ACE50. The stores follow the binary (the vector is the member's constructor).
SNavMeshInst::SNavMeshInst()
{
    memset(&m_matWorld, 0, sizeof(m_matWorld));
    m_matWorld._44 = 1.0f;
    m_matWorld._33 = 1.0f;
    m_matWorld._22 = 1.0f;
    m_matWorld._11 = 1.0f;
    memset(&m_matInvWorld, 0, sizeof(m_matInvWorld));
    m_matInvWorld._44 = 1.0f;
    m_matInvWorld._33 = 1.0f;
    m_matInvWorld._22 = 1.0f;
    m_matInvWorld._11 = 1.0f;
}

// sub_9AC880
SNavMeshInst* SNavMeshInst::Alloc()
{
    return g_poolNavMeshInst.New();
}

// sub_9AC8E0 (the instance in esi)
void SNavMeshInst::Free(SNavMeshInst* pInst)
{
    g_poolNavMeshInst.Delete(pInst);
}

// ---------------------------------------------------------------------------------------------
// The event objects of the region meshes (client only: the navmesh builder's terrain geometry
// path; the functions are dead in the game server)

// 0x429CB0
void CMapLoader::TransformObjectPlacement(SNavMeshInst* pInst, SEventObjMarker* pMarker,
                                          CMapLoader* pLoader)
{
    pMarker->fYaw = 0.0f;
    pMarker->dwID = 0xFFFFFFFF;
    pMarker->dw1C = 0;

    // "name_r<degrees>": the degrees turn the instance further.
    std::string strName(pMarker->strName.c_str());
    int nDegrees = CRegionManagerBody::CutRotationSuffix(&strName);
    if (nDegrees >= 0)
        pMarker->fYaw = (float)(nDegrees * 0.01745329238474369) + pInst->m_fYaw;
    pMarker->strName.assign(strName.c_str());

    // The first ID (n | 0xFFFF0000) no placed marker has.
    DWORD dwID;
    for (DWORD n = 1;; ++n)
    {
        dwID = n | 0xFFFF0000;
        std::map<std::string, SEventObjMarker>::iterator it = pLoader->m_mapObjectMarker.begin();
        for (; it != pLoader->m_mapObjectMarker.end(); ++it)
        {
            if (it->second.dwID == dwID)
                break;
        }
        if (it == pLoader->m_mapObjectMarker.end())
            break;
    }
    pMarker->dwID = dwID;

    // The instance-space position into the region (the instance matrix, then the normalised
    // place of the marker's region).
    NavPlace place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = pMarker->wRegionID;
    Vector3 vInstancePos = pMarker->vPos;
    Vector3::TransformCoord(&place.pos, &vInstancePos, &pInst->m_matWorld);
    g_RegionManagerBody.NormalizePlace(&place);
    pMarker->wRegionID = place.wRegionID;
    pMarker->vPos = place.pos;
}

// 0x429F50
void CMapLoader::CollectObjectMarkers(CMapLoader* pLoader, SNavMeshInst* pInst, WORD wRegionID)
{
    CRTNavMeshObj* pMesh = static_cast<CRTNavMeshObj*>(pInst->m_pMesh);
    std::map<std::string, Vector3> mapCentre;

    // The named event cells: the centre of the three corners (a name seen before: the mean with
    // the earlier centre).
    for (std::vector<CRTNavCellTri>::iterator itCell = pMesh->m_vecCell.begin();
         itCell != pMesh->m_vecCell.end(); ++itCell)
    {
        BYTE byEvent = itCell->m_by8B;
        if (!(byEvent & 0xC0))
            continue;
        const std::string& strName = pMesh->m_vecEventName[byEvent & 0x3F];
        if (strName.compare("event") == 0 || strName.compare("EVENT") == 0)
            continue;
        Vector3 vCentre;
        const Vector3* pV0 = itCell->GetVertex(0);
        const Vector3* pV1 = itCell->GetVertex(1);
        const Vector3* pV2 = itCell->GetVertex(2);
        vCentre.x = (float)((pV0->x + pV1->x + pV2->x) / 3.0);
        vCentre.y = (float)((pV0->y + pV1->y + pV2->y) / 3.0);
        vCentre.z = (float)((pV0->z + pV1->z + pV2->z) / 3.0);
        std::map<std::string, Vector3>::iterator it = mapCentre.find(strName);
        if (it == mapCentre.end())
        {
            mapCentre[strName] = vCentre;
        }
        else
        {
            it->second.x = (it->second.x + vCentre.x) * 0.5f;
            it->second.y = (it->second.y + vCentre.y) * 0.5f;
            it->second.z = (it->second.z + vCentre.z) * 0.5f;
        }
    }

    // The named event inner edges: the middle of the two corners (a name seen before is kept).
    std::vector<SNavBuildRecord3C>& vecEdge = pMesh->m_avecEdge[1];
    for (std::vector<SNavBuildRecord3C>::iterator itEdge = vecEdge.begin(); itEdge != vecEdge.end();
         ++itEdge)
    {
        BYTE byEvent = itEdge->byUsed;
        if (!(byEvent & 0xC0))
            continue;
        const std::string& strName = pMesh->m_vecEventName[byEvent & 0x3F];
        if (strName.compare("event") == 0 || strName.compare("EVENT") == 0)
            continue;
        const Vector3* pV0 = itEdge->GetVertex(0);
        const Vector3* pV1 = itEdge->GetVertex(1);
        Vector3 vMiddle;
        vMiddle.x = (pV0->x + pV1->x) * 0.5f;
        vMiddle.y = (pV0->y + pV1->y) * 0.5f;
        vMiddle.z = (pV0->z + pV1->z) * 0.5f;
        if (mapCentre.find(strName) == mapCentre.end())
            mapCentre[strName] = vMiddle;
    }

    // Each name not placed yet: placed in the region and entered.
    SEventObjMarker marker;
    for (std::map<std::string, Vector3>::iterator it = mapCentre.begin(); it != mapCentre.end(); ++it)
    {
        std::string strKey(it->first);
        if (pLoader->m_mapObjectMarker.find(strKey) != pLoader->m_mapObjectMarker.end())
            continue;
        marker.wRegionID = wRegionID;
        marker.vPos = it->second;
        marker.strName.assign(it->first);
        TransformObjectPlacement(pInst, &marker, pLoader);
        SEventObjMarker& entry = pLoader->m_mapObjectMarker[strKey];
        entry.strName.assign(marker.strName);
        entry.dw1C      = marker.dw1C;
        entry.wRegionID = marker.wRegionID;
        entry.vPos      = marker.vPos;
        entry.fYaw      = marker.fYaw;
        entry.dwID      = marker.dwID;
    }
}
