#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "BSLib/SingletonT.h"
#include "EngineCommon/EngineMath.h"
#include "GFXFileManager/AutoFileManager.h"
#include "NavMesh_new/SEventObjMarker.h"

class CJArchiveFm;
class CRTNavMesh;
class CRTNavMeshTerrain;    // NavMesh_new/RTNavMeshTerrain.h
class IFileManager;
struct SNavMeshInst;        // NavMesh_new/RTNavMeshTerrain.h
class __single_inheritance CMapLoader;

// MapLoader.h: the loader of the navigation data (JMX_Library\NavMesh_new\MapLoader.cpp; RTTI
// CMapLoader, vftable 0xB43ABC of 1 slot). The only object is the global 0xD67FF0 (static
// constructor 0x9A7BE0 "CAutoFileManager::ctor", chunk 123; destructor 0x9A7EB0, chunk 106),
// reached through CMapLoader::GetInstance() (CSingletonT<CMapLoader>::ms_pInstance, 0xD6CA30).
// Initialize (sub_9A96F0, chunk 62) loads GFXFileManager.dll (or takes the caller's file
// manager) and reads navmesh\mapinfo.mfo (the regions that exist), navmesh\object.ifo,
// objext.ifo, tile2d.ifo and dungeon\dungeoninfo.txt.
// The object meshes are loaded on demand into a cache by name.

// ---------------------------------------------------------------------------------------------
// Data of the loader

// The size of the map and the region bits of "navmesh\mapinfo.mfo" (CMapLoader +0x2C, 12 bytes
// after the 12-byte file header).
struct SMapInfo
{
    short   nWidth;     // +00 regions along x
    short   nHeight;    // +02 regions along z
    DWORD   dw04;       // +04
    DWORD   dw08;       // +08
};

C_ASSERT(sizeof(SMapInfo) == 0x0C);

// The header of a resource file ("JMXVRES 0109", 0x40 bytes) as CMapLoader::LoadResourceMesh
// reads it: the 12-byte signature, then 13 DWORDs (the offsets of the file's parts; the one at
// +0x28, the offset of the mesh file name, must not be 0).
struct SNavResHeader
{
    char    szSignature[12];    // +00
    DWORD   adwValue[13];       // +0C
};

C_ASSERT(sizeof(SNavResHeader) == 0x40);

// The header of a compound object file ("JMXVCPD 0101", 0x28 bytes; CMapLoader::
// LoadCompoundMesh): the signature, then 7 DWORDs (the one at +0x0C, the offset of the resource
// name, must not be 0).
struct SNavCpdHeader
{
    char    szSignature[12];    // +00
    DWORD   adwValue[7];        // +0C
};

C_ASSERT(sizeof(SNavCpdHeader) == 0x28);

// sub_9B27E0 / sub_9B29E0 (archive in eax, header in edi; chunk 61): the signature in one
// 12-byte read, then the DWORDs one by one (each read refills the 4 KB buffer when fewer bytes
// are left, CJArchiveFm::ReadValue). Return the archive.
CJArchiveFm& operator>>(CJArchiveFm& ar, SNavResHeader& header);

CJArchiveFm& operator>>(CJArchiveFm& ar, SNavCpdHeader& header);

// An object entry of a region's "navmesh\nv_<region>.nvm" (0x1E bytes, packed; read in one
// piece by CMapLoader::FindNvmObject, then a WORD count of 6-byte links follows each entry).
#pragma pack(push, 2)
struct SNvmObjEntry
{
    DWORD       dwObjIndex;     // +00 index into CMapLoader::m_vecObjInfo
    Vector3     vPos;           // +04 the position in the region
    WORD        w10;            // +10
    float       fYaw;           // +12 rotation about Y (radians)
    WORD        wUID;           // +16 the ID inside the region (low WORD of the objext.ifo ID)
    BYTE        ab18[0x04];     // +18
    WORD        wIDHigh;        // +1C the high WORD of the objext.ifo ID (the region)
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(SNvmObjEntry, fYaw) == 0x12);
C_ASSERT(FIELD_OFFSET(SNvmObjEntry, wUID) == 0x16);
C_ASSERT(sizeof(SNvmObjEntry) == 0x1E);

// An object of "navmesh\object.ifo" (0x20 bytes; CMapLoader::m_vecObjInfo).
struct SObjInfo
{
    std::string strName;    // +00
    DWORD       dwID;       // +1C
};

C_ASSERT(sizeof(SObjInfo) == 0x20);

// A tile of "navmesh\tile2d.ifo" (0x20 bytes; CMapLoader::m_vecTile2D). The name is
// lower-cased.
struct SNavTile2DInfo
{
    std::string strName;    // +00
    DWORD       dwID;       // +1C
};

C_ASSERT(sizeof(SNavTile2DInfo) == 0x20);

// The two names of an object of "navmesh\objext.ifo" (0x38 bytes; the implicit constructor
// sub_9A8740 and copy constructor sub_9AE540 are the compiler's).
struct SNavObjExtInfo
{
    std::string strName1;   // +00
    std::string strName2;   // +1C
};

C_ASSERT(sizeof(SNavObjExtInfo) == 0x38);

// An entrance of a dungeon (0x94 bytes; SDungeonInfo::m_sEnterPos): the region, the rotation
// about Y, the position and the two matrices sub_9A8B10 (chunk 62) builds from them.
struct SDungeonEnterPos
{
    // Inline in std::map<std::string, SDungeonEnterPos>::operator[] (0x9AB980): both matrices
    // zeroed, then their diagonals 1.0; the rest is not set.
    SDungeonEnterPos()
    {
        memset(&matWorld, 0, sizeof(matWorld) + sizeof(matInvWorld));
        matWorld._44 = 1.0f;
        matWorld._33 = 1.0f;
        matWorld._22 = 1.0f;
        matWorld._11 = 1.0f;
        matInvWorld._44 = 1.0f;
        matInvWorld._33 = 1.0f;
        matInvWorld._22 = 1.0f;
        matInvWorld._11 = 1.0f;
    }

    WORD        wRegionID;      // +00
    WORD        w02;            // +02
    float       fAngle;         // +04 rotation about Y (radians)
    Vector3     vPos;           // +08
    Matrix44    matWorld;       // +14 rotation, then the position
    Matrix44    matInvWorld;    // +54 the inverse of matWorld
};

C_ASSERT(FIELD_OFFSET(SDungeonEnterPos, matWorld) == 0x14);
C_ASSERT(sizeof(SDungeonEnterPos) == 0x94);

// A dungeon of "dungeon\dungeoninfo.txt" (0x2C bytes, operator new in sub_9A8B10, chunk 62;
// constructor sub_9A91D0): the region ID (bit 15 set), the lower-cased .dof name and the
// entrances by name. The loader of chunk 62 fills it.
struct SDungeonInfo
{
    typedef std::map<std::string, SDungeonEnterPos> EnterPosMap;

    WORD            wDungeonID;     // +00
    std::string     m_sDofName;     // +04
    EnterPosMap     m_sEnterPos;    // +20
};

C_ASSERT(FIELD_OFFSET(SDungeonInfo, m_sEnterPos) == 0x20);
C_ASSERT(sizeof(SDungeonInfo) == 0x2C);

// ---------------------------------------------------------------------------------------------
// The object meshes by name (CMapLoader +0x209C, 0x28 bytes; constructor sub_9ABFD0 chunk 58,
// destructor sub_9AC050). The same scheme as CRegionMeshCache of the region manager, but the
// unused list holds pointers to the names (the keys of the map) and the limit is 1024. The
// load callback (CMapLoader::LoadObjMesh) picks the mesh kind by the last letter of the name.

class CNavObjMeshCache
{
public:
    typedef bool (CMapLoader::*PFN_LOAD)(const std::string* pstrName, CRTNavMesh** ppMesh);
    typedef void (CMapLoader::*PFN_MESH)(CRTNavMesh* pMesh);

    struct Entry
    {
        int                                         nRef;       // +00
        CRTNavMesh*                                 pMesh;      // +04
        std::list<const std::string*>::iterator     itUnused;   // +08 valid while nRef is 0
    };

    typedef std::map<std::string, Entry> EntryMap;

    // sub_9ABFD0 (__stdcall): the list and the map, no owner and no callbacks, the limit 1024.
    CNavObjMeshCache();
    // sub_99AC90 (name in ecx, cache pushed): one more user of the mesh (loaded through
    // m_pfnLoad when it is not; NULL when the load fails); a mesh coming back from the unused
    // list leaves it.
    CRTNavMesh* Acquire(const std::string* pstrName);
    // sub_9AC0C0 (name in ecx; cache, outputs pushed; no caller in the binary): Acquire that also
    // reports the new reference count in *pnRef (-1 when the load fails) and in *pbFromUnused
    // whether the mesh came back from the unused list.
    CRTNavMesh* AcquireEx(const std::string* pstrName, int* pnRef, int* pbFromUnused);
    // sub_9AC050 (__stdcall) is the implicit destructor: the map, then the list.
    // sub_98DA60 (name in eax, cache pushed): one user less; the reference count left. The name
    // must be loaded (the end iterator is dereferenced otherwise). The last user puts the mesh
    // on the unused list, which drops its oldest meshes down to m_nMaxUnused - 1.
    int Release(const std::string* pstrName);
    // sub_9AC210 (__stdcall, cache pushed): unloads every unused mesh, oldest first.
    void FlushUnused();

public:
    std::list<const std::string*>   m_listUnused;   // +00 oldest first
    EntryMap                        m_mapMesh;      // +0C
    CMapLoader*                     m_pOwner;       // +18
    PFN_LOAD                        m_pfnLoad;      // +1C sub_9AA540
    PFN_MESH                        m_pfnUnload;    // +20 sub_9AA620
    size_t                          m_nMaxUnused;   // +24 1024
};

C_ASSERT(FIELD_OFFSET(CNavObjMeshCache, m_mapMesh) == 0x0C);
C_ASSERT(FIELD_OFFSET(CNavObjMeshCache, m_pOwner) == 0x18);
C_ASSERT(sizeof(CNavObjMeshCache) == 0x28);

class CRTNavMeshDungeon;    // NavMesh_new/RTNavMeshDungeon.h

// ---------------------------------------------------------------------------------------------
// CMapLoader

// RTTI: CMapLoader : CSingletonT<CMapLoader> (".?AV?$CSingletonT@VCMapLoader@@@@", base at +4 after
// the vfptr in both the client and SR_GameServer; empty, so m_vecTile2D shares +4). The base
// constructor sets ms_pInstance (0xD6CA30) first, the base destructor clears it after the members.
class CMapLoader : public CSingletonT<CMapLoader>
{
public:
    typedef std::map<DWORD, SNavObjExtInfo> ObjExtInfoMap;
    typedef std::map<WORD, SDungeonInfo*> DungeonInfoMap;
    typedef stdext::hash_map<std::string, SDungeonInfo*> DungeonInfoNameMap;

    // The static constructor of g_MapLoader (0x9A7BE0, IDA's "CAutoFileManager::ctor"):
    // ms_pInstance (the CSingletonT base), the members empty, the cache callbacks (LoadObjMesh /
    // UnloadMesh), +14 1, no file manager, map size 0, +2088 0.
    CMapLoader();
    // CMapLoader::dtor (0x9A7EB0; slot 0 0x9A7D50): Clear, then the members (the DLL of the
    // CAutoFileManager member unloaded unless managers are alive); ms_pInstance NULL at the end
    // (the base destructor).
    virtual ~CMapLoader();                                                      // 0

    // sub_9A96F0 (loader in edx, file manager in ecx, path pushed; CRegionManagerBody::Load):
    // Clear, then the file manager (a plain file system manager of GFXFileManager.dll with the
    // root pszPath + "data\\" when pFileManager is NULL; FALSE when the DLL does not load), the
    // direction table, then mapinfo.mfo, object.ifo, objext.ifo, tile2d.ifo and
    // dungeon\dungeoninfo.txt; TRUE.
    BOOL Initialize(IFileManager* pFileManager, const char* pszPath);
    // sub_9A9C50 (loader in ecx; CRegionManagerBody::Clear, Initialize): the unused object
    // meshes, the dungeon infos (deleted, both maps emptied), the region bits, the own file
    // manager and the DLL ("Ref != 0" message box while managers are alive), the list +28C8;
    // TRUE.
    BOOL Clear();
    // sub_9A8B10 (__thiscall on the handle, loader pushed): "dungeon\dungeoninfo.txt" (per line:
    // a flag, the region ID, the quoted .dof name) into m_sDungeonInfo / m_sDungeonInfoH; then
    // every objext.ifo object with a second name (the entrance) is looked up in its region's
    // .nvm and becomes an entrance of the dungeon named by its object.ifo name.
    void LoadDungeonInfo(HANDLE hSrc);
    // sub_9A8830 (loader in ecx, out in edx, ID pushed): the entry of the objext.ifo ID (high
    // WORD the region, low WORD the entry's wUID) from "navmesh\nv_<region>.nvm" into *pOut;
    // FALSE when the file does not open or has no such entry.
    BOOL FindNvmObject(SNvmObjEntry* pOut, DWORD dwID);
    // sub_9A8000 (archive in eax, loader in ecx): the 12-byte header (asserts that the archive
    // is open; nothing is read when it is not), the map info and the region bits.
    void LoadMapInfo(CJArchiveFm* pArchive);
    // sub_9A8070 (__thiscall on the handle, loader pushed): "navmesh\object.ifo" into
    // m_vecObjInfo (per line: index, ID in hex, quoted name).
    void LoadObjectInfo(HANDLE hSrc);
    // sub_9A8390 (loader in ecx, handle in edx): "navmesh\objext.ifo" into m_sObjExtInfo
    // (per line: ID in hex, two quoted names); asserts that the count of the file matches.
    void LoadObjectExtInfo(HANDLE hSrc);
    // sub_9A9280 (file manager in ecx, handle in edx, loader pushed): "navmesh\tile2d.ifo" into
    // m_vecTile2D (per line: index, ID in hex, two quoted names; the second one is kept,
    // lower-cased). The buffer has no terminator.
    void LoadTile2D(IFileManager* pFileManager, HANDLE hSrc);

    // sub_9A9B40 (loader in eax): the 256 directions (cos, -sin) of the full circle; eax 1.
    BOOL InitDirectionTable();
    // sub_9A9BA0 (index in al, loader in edx, out in ecx): the direction of the index.
    void GetDirection(BYTE byIndex, float* pOut);
    // sub_9A9BC0 (loader in edi, direction in esi): the index of the direction, 0 when it is
    // not in the table. Only al is the result (ah holds FPU status bits).
    BYTE FindDirection(const float* pDir);

    // sub_9A9FD0 (index in ax, loader pushed): the bit of the region index (z * 256 + x).
    BOOL IsRegionBitSet(WORD wIndex);
    // sub_9AA000 (__fastcall, ecx unused, loader in edx): the field region lies inside the map
    // and its bit is set (FALSE for a dungeon region).
    BOOL IsRegionEnabled(WORD wRegionID);

    // sub_9AA520 (loader in ecx, instance in eax; CRTNavMeshTerrain::ResetForPool): the object
    // mesh of the instance goes back to the cache (by its name +10), then the instance to its
    // pool (SNavMeshInst::Free).
    void ReleaseInstance(SNavMeshInst* pInst);
    // sub_9AA540 (__thiscall; the load callback of m_ObjMeshCache): the mesh of the name by its
    // last letter: 'd' compound (LoadCompoundMesh), 'f' dungeon (LoadDungeonMesh), 'r'
    // resource (LoadResourceMesh), 's' object mesh (LoadBmsMesh); another letter asserts (1325)
    // and *ppMesh is left as it is. al: *ppMesh is not NULL.
    bool LoadObjMesh(const std::string* pstrName, CRTNavMesh** ppMesh);
    // sub_9AA660 (__stdcall loader, name): a "JMXVCPD 0101" file (the name relative to "data\\"
    // unless m_dw14): the resource file named at the header's offset, NULL when the file does
    // not open, the offset is 0 or the name is empty.
    CRTNavMesh* LoadCompoundMesh(const std::string* pstrName);
    // sub_9AA920 (__thiscall): a new dungeon mesh loaded from the .dof file (CRTNavMeshDungeon::
    // Load; see BUG(GS-3650)); NULL when the file does not open (assert 1416 with the "data\\"
    // name).
    CRTNavMesh* LoadDungeonMesh(const std::string* pstrName);
    // sub_9AAED0 (__stdcall loader, name): a "JMXVRES 0109" file: the object mesh named at the
    // header's offset (LoadBmsMesh). A missing file is listed in m_list28C8 when m_dw28C4 is 1,
    // else asserts (1475). With m_by2088 every new mesh name (m_set208C) is simplified
    // (CRTNavMeshObj::Simplify) and saved under "data_simple_mesh\\"; NULL (the mesh back to
    // the pool) when the folder or the copy fails.
    CRTNavMesh* LoadResourceMesh(const std::string* pstrName);
    // sub_9AB5D0 (__thiscall, retn 4): a "JMXVBMS 0110" object mesh from the pool, loaded behind
    // the header's dwKeepSize with its flags (CRTNavMeshObj::Load); NULL (the mesh back to the
    // pool) when the file does not open, dwKeepSize is 0 or the load fails.
    CRTNavMesh* LoadBmsMesh(const std::string* pstrName);
    // sub_9AA060 (__thiscall; CRegionManagerBody::LoadMesh): the terrain mesh of a field region
    // from "navmesh\nv_<region>.nvm" (the 12-byte header skipped; CRTNavMeshTerrain::Load); NULL
    // for a disabled region, a file that does not open or a failed load (the mesh back to the
    // pool).
    CRTNavMeshTerrain* LoadTerrainMesh(WORD wRegionID);
    // sub_9AA330 (__stdcall loader, entry; CRTNavMeshTerrain::Load): a new instance of the object
    // of the .nvm entry: the object mesh of the object.ifo name (asserts 1247 for a bad index;
    // AcquireEx), the entry copied in, the world matrix (rotation about Y, then the position)
    // and its inverse. A dungeon mesh (name ending in 'f') gets the dungeon ID of its name and
    // the instance the block named by the objext.ifo entrance (asserts 1285 without the entry).
    // NULL (and a "Load Fail(NavMesh Obj)" message box) when the mesh does not load.
    SNavMeshInst* LoadInstance(const SNvmObjEntry* pEntry);

    // sub_9AA620 (__stdcall-like, this unused; the unload callback of m_ObjMeshCache): a
    // terrain mesh (type 1) or an object mesh (type 2) goes back to its instance pool, a
    // dungeon mesh (type 3) is deleted (slot 0 with 1).
    void UnloadMesh(CRTNavMesh* pMesh);

    // sub_9AA320 (loader in eax): FlushUnused of the object meshes.
    void FlushUnusedMeshes();

    // sub_9A9ED0 (loader in eax): the dungeon info of the ID (asserts that it exists; the end
    // iterator is dereferenced otherwise).
    SDungeonInfo* GetDungeonInfo(WORD wDungeonID);
    // sub_9A9F50 (name in eax, loader in ecx): the dungeon info of the name (the same
    // assertion).
    SDungeonInfo* GetDungeonInfo(const std::string* pstrName);
    // sub_9AA260 (loader in eax, name in ecx; ID, flag pushed): one more user of the dungeon mesh
    // of the name (the object mesh cache; NULL when it does not load). The mesh keeps the name
    // (+10); bInit sets the dungeon ID, loads the meshes of all blocks and links their edges
    // (CRTNavMeshDungeon::LinkBlockEdges).
    CRTNavMeshDungeon* AcquireDungeonMesh(const std::string* pstrName, WORD wDungeonID,
                                          BOOL bInit);
    // sub_9AA1F0 (loader in edi, ID pushed; CRegionManagerBody::LoadMesh): AcquireDungeonMesh
    // of the .dof name of the dungeon info of the ID with bInit; NULL for an unknown ID.
    CRTNavMeshDungeon* AcquireDungeonMesh(WORD wDungeonID);

    // The event objects of the region meshes (client 0x429CB0 / 0x429F50, the navmesh builder's
    // LoadTerrainGeometry path; dead in the game server):
    // 0x429CB0 (instance in ebx, marker in edi, loader pushed): the marker's name loses its
    // "_r<degrees>" suffix (the degrees plus the instance's yaw become fYaw), it gets the first
    // free ID (n | 0xFFFF0000, n = 1, 2, ...) of m_mapObjectMarker, and its instance-space position
    // goes through the instance matrix into a normalised region place.
    static void TransformObjectPlacement(SNavMeshInst* pInst, SEventObjMarker* pMarker,
                                         CMapLoader* pLoader);
    // 0x429F50 (__stdcall loader, instance, region): the centres of the named event cells and inner
    // edges of the instance's object mesh (a name used again: cells average with the earlier centre,
    // edges keep the first); each name not in m_mapObjectMarker yet is placed
    // (TransformObjectPlacement, region wRegionID) and entered.
    static void CollectObjectMarkers(CMapLoader* pLoader, SNavMeshInst* pInst, WORD wRegionID);

public:
    std::vector<SNavTile2DInfo>    m_vecTile2D;        // +0004
    // +0014: 1 (constructor, Initialize): the mesh names are opened as they are, else relative
    // to "data\\".
    DWORD                       m_dw14;             // +0014 1
    BOOL                        m_bOwnFileManager;  // +0018 the DLL's manager (not the caller's)
    CAutoFileManager            m_AutoFileManager;  // +001C
    IFileManager*            m_pFileManager;     // +0028
    SMapInfo                    m_MapInfo;          // +002C
    BYTE                        m_abRegionBit[0x2000]; // +0038 bit 7 - (x & 7) of byte index / 8
    std::vector<SObjInfo>       m_vecObjInfo;       // +2038
    ObjExtInfoMap               m_sObjExtInfo;      // +2048
    DungeonInfoMap              m_sDungeonInfo;     // +2054
    DungeonInfoNameMap          m_sDungeonInfoH;    // +2060
    BYTE                        m_by2088;           // +2088 simplify the resource meshes
    std::set<std::string>       m_set208C;          // +208C the simplified mesh names
    DWORD                       m_dw2098;           // +2098
    CNavObjMeshCache            m_ObjMeshCache;     // +209C
    float                       m_afDir[256][2];    // +20C4 cos, -sin of index * 2 pi / 256
    DWORD                       m_dw28C4;           // +28C4 1: list the missing resource files
    std::list<std::string>      m_list28C8;         // +28C8 the missing resource files
    // +28D4: the placed event objects by name (node flag +0x61; the node destructor sub_9ACD70,
    // the erase sub_9B19D0, the destructor sub_9A7E60); only the client fills it
    // (CollectObjectMarkers).
    std::map<std::string, SEventObjMarker> m_mapObjectMarker; // +28D4
};

C_ASSERT(FIELD_OFFSET(CMapLoader, m_vecTile2D) == 0x0004);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_AutoFileManager) == 0x001C);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_pFileManager) == 0x0028);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_abRegionBit) == 0x0038);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_vecObjInfo) == 0x2038);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_sObjExtInfo) == 0x2048);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_sDungeonInfo) == 0x2054);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_sDungeonInfoH) == 0x2060);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_ObjMeshCache) == 0x209C);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_afDir) == 0x20C4);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_list28C8) == 0x28C8);
C_ASSERT(FIELD_OFFSET(CMapLoader, m_mapObjectMarker) == 0x28D4);

extern CMapLoader g_MapLoader;      // 0xD67FF0

// sub_9AAB80 (__cdecl): creates the directories of strPath ("a\b\c\" one by one, relative to
// the current directory, which is restored); FALSE when one can neither be entered nor
// created.
BOOL MakeDirectoryPath(std::string strPath);
