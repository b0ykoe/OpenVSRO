#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>
#include <vector>

#include "EngineCommon/MemPool.h"
#include "EngineCommon/EngineMath.h"
#include "NavMesh_new/RegionID.h"                // NavPlace

class CGObj;
class CRTNavMesh;
struct IDungeon;             // NavMesh_new/RTNavMeshDungeon.h
class IFileManager;
class CRTNavMeshTerrain;    // NavMesh_new/RTNavMeshTerrain.h
struct SNavBuildRecord3C;   // NavMesh_new/RTNavMeshObj.h
struct SNavEventArea;       // NavMesh_new/RTNavMeshTerrain.h
struct SNavMeshInst;        // NavMesh_new/RTNavMeshTerrain.h
class __single_inheritance CRegionManagerBody;

// RegionManagerBody.h: the region manager of the navigation data "(JMX_Library\NavMesh_new\"
// RegionManagerBody.cpp). IRegionManager (vftable 0xB42F94, slots 1 .. 30 pure) is the
// interface the game server uses through g_pRegionManager (0xCC387C, set by the interface's
// constructor); CRegionManagerBody (vftable 0xB431FC, 32 slots) is its only implementation, the
// global object 0xD67C80 (static constructor sub_98A1A0, chunk 123). It keeps the navigation
// meshes of the regions loaded on demand (reference counted, with a cache of the unused ones),
// the region info of "regioninfo.txt" (town / field names and their areas), the event zone
// objects (SNavCallBack) and the moves of objects across the meshes.

// ---------------------------------------------------------------------------------------------
// Data of the region manager

// An area of a region info (0x18 bytes; a "RECT" line of regioninfo.txt).
struct SRegionArea
{
    BYTE    byType;         // +00 1 field, 2 town
    DWORD   nIndexName;     // +04 index into CRegionManagerBody::m_sRegionName
    int     anRect[4];      // +08 min x, min z, max x, max z
};

C_ASSERT(sizeof(SRegionArea) == 0x18);

// The region info of a region (0x30 bytes). The implicit constructor (sub_98BC60), copy
// constructor (sub_98EED0) and destructor (sub_98BCC0) are the compiler's.
struct SRegionInfo
{
    BYTE                    byType;         // +00 0 none, 1 field, 2 town
    int                     nIndexName;     // +04 index into m_sRegionName, -1 none
    std::list<SRegionArea>  listArea;       // +08
    std::string             strName;        // +14
};

C_ASSERT(FIELD_OFFSET(SRegionInfo, listArea) == 0x08);
C_ASSERT(FIELD_OFFSET(SRegionInfo, strName) == 0x14);
C_ASSERT(sizeof(SRegionInfo) == 0x30);

// The object info of an object name (CMemPool<"NVM005", SNavCallBack2, 1000, 1> 0xD67F50, 0x28
// bytes): the name without its "_r<degrees>" suffix and the rotation. The event entries of the
// object meshes (CRTNavMeshObj::m_vecEvent) are object infos too. The implicit constructor
// (sub_98EE80) and destructor (sub_98EF50) only touch the string.
struct SNavCallBack2
{
    DWORD       m_dwValue;  // +00
    DWORD       m_dwID;     // +04 0 without rotation, else from 0xFFFF0000 upwards
    std::string m_strName;  // +08
    float       m_fYaw;     // +24 radians
};

C_ASSERT(FIELD_OFFSET(SNavCallBack2, m_fYaw) == 0x24);
C_ASSERT(sizeof(SNavCallBack2) == 0x28);

struct SNavEventZoneDef;

// The object of an event zone (CMemPool<"NVM006", SNavCallBack, 1000, 1> 0xD67FA0, 0x30 bytes, not
// constructed; CreateZoneObject / LoadEventZones / RegisterInstanceZone set it up, the pool's
// Map.cpp caller sets the gate flag).
struct SNavCallBack
{
    DWORD                   m_dwFlag;   // +00 (m_mapObjectValue points here)
    DWORD                   m_dwZoneID; // +04
    // +08: the definition (LoadEventZones), else NULL. An object zone (RegisterInstanceZone,
    // DispatchZoneEvent) points at a name instead: the definition begins with its name.
    const SNavEventZoneDef* m_pZoneDef; // +08
    WORD                    m_wRegionID; // +0C 0xFFFF without a position
    WORD                    m_w0E;      // +0E
    float                   m_fX;       // +10
    float                   m_fY;       // +14
    float                   m_fZ;       // +18
    float                   m_fRadius;  // +1C an object zone: the rotation (radians) instead
    BYTE                    m_byObject; // +20 1: the zone of an object instance
    BYTE                    m_ab21[3];  // +21
    SNavMeshInst*           m_pInst;    // +24 the instance of an object zone, else NULL
    // +28: the border edges of an object zone (copies of the object mesh's edges; owned,
    // deleted by Clear), NULL without.
    std::vector<SNavBuildRecord3C>* m_pVec28;
    DWORD                   m_dwGate;   // +2C 1 for a "GATE" zone (Map.cpp)
};

C_ASSERT(FIELD_OFFSET(SNavCallBack, m_wRegionID) == 0x0C);
C_ASSERT(FIELD_OFFSET(SNavCallBack, m_dwGate) == 0x2C);
C_ASSERT(sizeof(SNavCallBack) == 0x30);

// The position of an event zone by its ID (0x32 bytes, packed to 2; CreateZoneObject copies
// the position of the zone with the code name). Its copy constructor is sub_991F60 (sro_client
// 0x41AB90).
#pragma pack(push, 2)
struct SNavEventZoneDef
{
    std::string strName;    // +00
    DWORD       dw1C;       // +1C
    WORD        wRegionID;  // +20
    float       fX;         // +22
    float       fY;         // +26
    float       fZ;         // +2A
    float       fRadius;    // +2E
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(SNavEventZoneDef, wRegionID) == 0x20);
C_ASSERT(sizeof(SNavEventZoneDef) == 0x32);

// The context of a move (CRegionManagerBody +0x10C, 0x48 bytes), handed to the meshes.
struct SNavMoveContext
{
    // +00: cleared before each move; the index of the edge with flag 8 that an object mesh
    // move crossed (SNavBuildRecord3C::IndexOf in CRTNavMeshObj::MoveAcrossCells).
    DWORD       dw00;       // +00
    // +04: *pnLimit of ResolveMove, 0x7FFFFFFF without; each edge crossing of an object mesh
    // takes one (0: the move stops, flag 0x20).
    int         nLimit;     // +04
    // +08 .. +10: the normal of the last blocked move along an object mesh edge (the dungeon
    // move with flag bit 0 of the manager); QueryMove hands them out.
    DWORD       dw08;       // +08
    DWORD       dw0C;       // +0C
    DWORD       dw10;       // +10
    NavPlace    placeFrom;  // +14 the last move (flag bit 0 of the manager)
    NavPlace    placeTo;    // +2C
    // +44: the edge of an object mesh the move crossed last (CRTNavMeshObj::MoveAcrossCells);
    // ResolveMove records the move only when it is set.
    SNavBuildRecord3C* pHitEdge; // +44
};

C_ASSERT(FIELD_OFFSET(SNavMoveContext, placeFrom) == 0x14);
C_ASSERT(FIELD_OFFSET(SNavMoveContext, placeTo) == 0x2C);
C_ASSERT(sizeof(SNavMoveContext) == 0x48);

// The pools of the objects (static constructors in chunk 106; 0xD67F50 / 0xD67FA0).
extern CMemPool<0x4E564D3030350000ui64, SNavCallBack2, 1000, 1> g_poolNavCallBack2;
extern CMemPool<0x4E564D3030360000ui64, SNavCallBack, 1000, 1> g_poolNavCallBack;

// ---------------------------------------------------------------------------------------------
// The meshes of the regions (CRegionManagerBody +0x08, 0x28 bytes; the source calls the map
// m_sRegionList). A mesh is loaded by the owner's load callback on its first Acquire and counts
// its users; a mesh nobody uses any more goes to the unused list, and the oldest unused meshes
// are unloaded when the list reaches m_nMaxUnused (without that limit a mesh is unloaded at
// once). The callbacks are members of the owner (__thiscall).

class CRegionMeshCache
{
public:
    typedef bool (CRegionManagerBody::*PFN_LOAD)(const WORD* pwRegionID, CRTNavMesh** ppMesh);
    typedef void (CRegionManagerBody::*PFN_MESH)(CRTNavMesh* pMesh);

    struct Entry
    {
        int                         nRef;       // +00
        CRTNavMesh*                 pMesh;      // +04
        std::list<WORD>::iterator   itUnused;   // +08 valid while nRef is 0
    };

    typedef std::map<WORD, Entry> EntryMap;

    // sub_98DBC0 (__stdcall; RegionManagerBody.cpp) / sub_98DC40 (the implicit destructor: the
    // map, then the list).
    CRegionMeshCache();

    // sub_98DD70 (cache in eax, key in ebx): the mesh, NULL when it is not loaded.
    CRTNavMesh* Find(const WORD* pwRegionID);
    // sub_98DDC0 (key in eax): one more user of the mesh (loaded when it is not; NULL when the
    // load fails); a mesh coming back from the unused list leaves it.
    CRTNavMesh* Acquire(const WORD* pwRegionID);
    // sub_98DEB0 (cache in eax, key in ecx): one user less; the reference count left. The key
    // must be loaded (the end iterator is dereferenced otherwise).
    int Release(const WORD* pwRegionID);
    // sub_98E000 (cache in edi): unloads every unused mesh, oldest first.
    void FlushUnused();
    // sub_98DD20 (cache in eax): FlushUnused, then unloads every mesh.
    void Clear();
    // sub_98DCB0 (cache in ebx): calls pfn of the owner for every loaded mesh.
    void ForEach(PFN_MESH pfn);

public:
    std::list<WORD>         m_listUnused;   // +00 oldest first
    EntryMap                m_sRegionList;  // +0C
    CRegionManagerBody*     m_pOwner;       // +18
    PFN_LOAD                m_pfnLoad;      // +1C sub_98A9A0
    PFN_MESH                m_pfnUnload;    // +20 sub_98AA10
    size_t                  m_nMaxUnused;   // +24 16
};

C_ASSERT(FIELD_OFFSET(CRegionMeshCache, m_sRegionList) == 0x0C);
C_ASSERT(FIELD_OFFSET(CRegionMeshCache, m_pOwner) == 0x18);
C_ASSERT(sizeof(CRegionMeshCache) == 0x28);

// ---------------------------------------------------------------------------------------------
// IRegionManager (vftable 0xB42F94)

struct IRegionManager
{
public:
    typedef int (__cdecl* PFN_ZONE_CALLBACK)(void* pZone, DWORD dwArg, void* pObj);

    // sub_98A110 / sub_98A150 (chunk 92): g_pRegionManager is this object while it lives.
    IRegionManager();
    virtual ~IRegionManager();                                                  // 0

    // The navigation data of pszPath (with "regioninfo.txt" unless bSkipRegionInfo).
    virtual BOOL Load(IFileManager* pFileManager, const char* pszPath, int bSkipRegionInfo,
                      DWORD dwFlags) = 0;                                       // 1
    virtual void Clear() = 0;                                                   // 2
    virtual void VisitMeshes() = 0;                                             // 3
    virtual BOOL ReleaseAll() = 0;                                              // 4
    virtual BOOL LoadRegion(WORD wRegionID, bool bVisit) = 0;                   // 5
    virtual BOOL ReleaseRegion(WORD wRegionID, bool bVisit) = 0;                // 6
    virtual PFN_ZONE_CALLBACK SetZoneCallback(PFN_ZONE_CALLBACK pfn) = 0;       // 7
    virtual DWORD_PTR SetMemberCC(DWORD_PTR dwValue) = 0;                               // 8
    virtual SNavCallBack* CreateZoneObject(DWORD dwZoneID, const std::string* pCodeName,
                                           int nFlag) = 0;                      // 9
    virtual BOOL SetObjectValue(DWORD dwKey, DWORD dwValue) = 0;                // 10
    virtual BOOL ResolveCell(NavPlace* pPlace, CGObj* pObj) = 0;              // 11
    virtual DWORD ResolveMove(int nPCorCOS, DWORD dwArg, NavPlace* pCur, NavPlace* pNew,
                              int* pnLimit, CGObj* pObj) = 0;                   // 12
    virtual BOOL GetRegionOffset(WORD wFromRegionID, WORD wToRegionID, Vector3* pOut) = 0; // 13
    virtual BOOL Slot14(int nArg1, int nArg2, int nArg3) = 0;                   // 14
    // The cell hit by the segment pFrom -> pTo nearest to pFrom (around the place); *pfDist
    // the best distance so far.
    virtual BOOL FindNearestHit(const NavPlace* pPlace, const Vector3* pFrom,
                                const Vector3* pTo, NavPlace* pOut, float* pfDist) = 0; // 15
    virtual void NormalizePlace(NavPlace* pPlace) = 0;                        // 16
    virtual IDungeon* AcquireDungeon(const std::string* pstrName, WORD wDungeonID) = 0; // 17
    virtual void* GetRegionNav(WORD wRegionID) = 0;                             // 18
    virtual void* GetDungeonInfo(WORD wDungeonID) = 0;                          // 19
    virtual DWORD SetMemberC4(DWORD dwValue) = 0;                               // 20
    virtual DWORD GetMemberC4() = 0;                                            // 21
    virtual DWORD SetMemberD0(DWORD dwValue) = 0;                               // 22
    virtual BOOL IsTown(const NavPlace* pPlace) = 0;                          // 23
    virtual const char* GetAreaName(const NavPlace* pPlace) = 0;              // 24
    virtual const char* GetRegionInfoName(const NavPlace* pPlace) = 0;        // 25
    virtual BOOL ActivateMeshes(DWORD dwParam) = 0;                             // 26
    virtual int QueryLastMove(int nArg) = 0;                                    // 27
    // The place moved onto the border of an object zone (CRegionManagerBody::Slot28).
    virtual BOOL Slot28(const NavPlace* pPlace, NavPlace* pOut, SNavCallBack* pZone) = 0; // 28
    virtual SNavCallBack* FindNearestZoneObject(const NavPlace* pPlace) = 0;  // 29
    virtual BOOL CanSee(NavPlace* pFrom, NavPlace* pTo, int nUnused) = 0;   // 30
    // Slot 31 (GetRegionMesh) is CRegionManagerBody's own: the interface's table ends with
    // slot 30 (31 entries).

public:
    CGObj*  m_pCurObj;      // +04 the object of the running ResolveCell / ResolveMove
};

C_ASSERT(sizeof(IRegionManager) == 0x08);

extern IRegionManager* g_pRegionManager;            // 0xCC387C

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody (vftable 0xB431FC; the members from the static constructor sub_98A1A0 and
// the destructor 0x98A560)

class CRegionManagerBody : public IRegionManager
{
public:
    typedef stdext::hash_map<std::string, SNavCallBack2*> ObjectInfoMap;
    typedef stdext::hash_map<std::string, SNavCallBack*> ZoneObjectMap;
    typedef stdext::hash_map<DWORD, DWORD*> ObjectValueMap;
    typedef std::map<DWORD, SRegionInfo> RegionInfoMap;
    typedef stdext::hash_map<DWORD, SNavEventZoneDef> ZoneDefMap;

    // The static constructor of g_RegionManagerBody (sub_98A1A0) / 0x98A560 (chunk 92; slot 0
    // 0x98A310).
    CRegionManagerBody();
    virtual ~CRegionManagerBody();                                              // 0

    // CRegionManagerBody::vf01 (0x98A660, chunk 62).
    virtual BOOL Load(IFileManager* pFileManager, const char* pszPath, int bSkipRegionInfo,
                      DWORD dwFlags);                                           // 1
    // CRegionManagerBody::vf02 (0x98A6E0): ReleaseAll (slot 4), the object infos back to
    // their pool, the event zone objects (and their vectors +28) back to theirs, the object
    // values, then CMapLoader::Clear of CMapLoader::GetInstance(). eax: that result (no caller
    // reads it).
    virtual void Clear();                                                       // 2
    // CRegionManagerBody::vf03 (0x98AB70): two visits of the loaded meshes with empty
    // callbacks.
    virtual void VisitMeshes();                                                 // 3
    // CRegionManagerBody::vf04 (0x98AAB0): unloads the unused meshes (no mesh may be in use,
    // assert 198), then every mesh; clears the region names and the region infos; TRUE.
    virtual BOOL ReleaseAll();                                                  // 4
    // CRegionManagerBody::vf05 (0x98ABA0): one more user of the region's mesh (loaded on
    // demand); bVisit runs slot 3 afterwards. FALSE when there is no mesh.
    virtual BOOL LoadRegion(WORD wRegionID, bool bVisit);                       // 5
    // CRegionManagerBody::vf06 (0x98ABD0): one user less (the region must be loaded); bVisit
    // runs slot 3 afterwards; TRUE.
    virtual BOOL ReleaseRegion(WORD wRegionID, bool bVisit);                    // 6
    // CRegionManagerBody::vf07 (0x98ADB0): the event zone callback +0xC8; returns pfn.
    virtual PFN_ZONE_CALLBACK SetZoneCallback(PFN_ZONE_CALLBACK pfn);           // 7
    // CRegionManagerBody::vf08 (0x98ADC0): DWORD +0xCC; returns it.
    virtual DWORD_PTR SetMemberCC(DWORD_PTR dwValue);                                   // 8
    // CRegionManagerBody::vf09 (0x98AFF0): the object of the event zone code name (a new one
    // takes the position of the zone definition with that name); flag (1 while +0xD0 is set)
    // and zone ID are stored every time.
    virtual SNavCallBack* CreateZoneObject(DWORD dwZoneID, const std::string* pCodeName,
                                           int nFlag);                          // 9
    // CRegionManagerBody::vf10 (0x98B160): see BUG(GS-1950).
    virtual BOOL SetObjectValue(DWORD dwKey, DWORD dwValue);                    // 10
    // CRegionManagerBody::vf11 (0x98B1D0): the place is moved into its region's range (one
    // step per axis), then the region's mesh resolves the cell; a dungeon place that has none
    // is tried 1 unit off in the four diagonal directions. FALSE without a cell (or a mesh).
    virtual BOOL ResolveCell(NavPlace* pPlace, CGObj* pObj);                  // 11
    // CRegionManagerBody::vf12 (0x98B300): the move from pCur to pNew, step by step over the
    // meshes (at most 7 steps); bit 0x10000000: refused, bit 1: a collision. pNew gets the
    // place reached.
    virtual DWORD ResolveMove(int nPCorCOS, DWORD dwArg, NavPlace* pCur, NavPlace* pNew,
                              int* pnLimit, CGObj* pObj);                       // 12
    // CRegionManagerBody::vf13 (0x98B780): the offset of the region wTo from wFrom (x, 0, z in
    // units of 1920); TRUE.
    virtual BOOL GetRegionOffset(WORD wFromRegionID, WORD wToRegionID, Vector3* pOut); // 13
    // 0x529760 (a "return 1" shared with unrelated classes, retn 0xC).
    virtual BOOL Slot14(int nArg1, int nArg2, int nArg3) { return TRUE; }      // 14
    // CRegionManagerBody::vf15 (0x98B7E0): a dungeon place (bit 15) asks its block (NavPlace
    // +04, FALSE without one) and the linked blocks (pOut gets the place's region first); a
    // field place asks the object instances of the 3 x 3 regions around it (pFrom / pTo moved
    // into each region; a hit is moved back and gets the place's region). TRUE when a hit
    // nearer than *pfDist was taken.
    virtual BOOL FindNearestHit(const NavPlace* pPlace, const Vector3* pFrom,
                                const Vector3* pTo, NavPlace* pOut, float* pfDist); // 15
    // CRegionManagerBody::vf16 (0x98B9B0): x and z into 0 .. 1920 by moving the region (field
    // regions only).
    virtual void NormalizePlace(NavPlace* pPlace);                            // 16
    // CRegionManagerBody::vf17 (0x98BA80, __stdcall-like retn 8; this is not used): the
    // dungeon mesh of the name from the map loader (AcquireDungeonMesh without bInit) as its
    // IDungeon part (+14), NULL when it does not load.
    virtual IDungeon* AcquireDungeon(const std::string* pstrName, WORD wDungeonID); // 17
    // CRegionManagerBody::vf18 (0x98BA60): the member +0x14 of the region's mesh (slot 31),
    // NULL without a mesh.
    virtual void* GetRegionNav(WORD wRegionID);                                 // 18
    // CRegionManagerBody::vf19 (0x98BAB0; this is not used): +4 into the dungeon info
    // of the ID (CMapLoader::GetDungeonInfo of CMapLoader::GetInstance(), which asserts that it
    // exists).
    virtual void* GetDungeonInfo(WORD wDungeonID);                              // 19
    // CRegionManagerBody::vf20 (0x98A170): DWORD +0xC4; returns it.
    virtual DWORD SetMemberC4(DWORD dwValue);                                   // 20
    // 0x98A180: DWORD +0xC4.
    virtual DWORD GetMemberC4();                                                // 21
    // CRegionManagerBody::vf22 (0x98A190): DWORD +0xD0; returns it.
    virtual DWORD SetMemberD0(DWORD dwValue);                                   // 22
    // CRegionManagerBody::vf23 (0x98D040): the area of the place (else the region) is a town.
    virtual BOOL IsTown(const NavPlace* pPlace);                              // 23
    // CRegionManagerBody::vf24 (0x98D0C0): the town / field name of the place's area (else of
    // its region), NULL without one.
    virtual const char* GetAreaName(const NavPlace* pPlace);                  // 24
    // CRegionManagerBody::vf25 (0x98D250): the name stored with the place's region info.
    virtual const char* GetRegionInfoName(const NavPlace* pPlace);            // 25
    // CRegionManagerBody::vf26 (0x98D280): DWORD +0xD4, then slot 4 of every loaded mesh; TRUE.
    virtual BOOL ActivateMeshes(DWORD dwParam);                                 // 26
    // CRegionManagerBody::vf27 (0x98B730): slot 5 of the linked mesh of the last recorded move.
    virtual int QueryLastMove(int nArg);                                        // 27
    // CRegionManagerBody::vf28 (0x98D660, __stdcall-like retn 0xC; this unused): *pOut is the
    // place moved onto the border of the object zone: into the region of the zone's terrain,
    // into the instance's space, CRTNavMeshObj::ProjectOnEdges against the zone's edges (+28,
    // else the outline edges of the instance's object mesh), back into region space. FALSE
    // for a zone without instance.
    virtual BOOL Slot28(const NavPlace* pPlace, NavPlace* pOut, SNavCallBack* pZone); // 28
    // CRegionManagerBody::vf29 (0x98D760): the event zone object nearest to the place.
    virtual SNavCallBack* FindNearestZoneObject(const NavPlace* pPlace);      // 29
    // CRegionManagerBody::vf30 (0x98D880): pTo can be reached from pFrom in a straight line
    // (up to 6 sliding steps; pFrom is moved along).
    virtual BOOL CanSee(NavPlace* pFrom, NavPlace* pTo, int nUnused);       // 30
    // CRegionManagerBody::vf31 (0x98AA90): the loaded mesh of the region, NULL when none.
    virtual CRTNavMesh* GetRegionMesh(WORD wRegionID);                          // 31

    // sub_98AE90 (__stdcall; the global object is used directly): the object info of the
    // object name (strName by value). A new name loses its "_r<degrees>" suffix, is
    // lower-cased and gets the next ID and the rotation; dwValue is stored every time.
    SNavCallBack2* RegisterObjectInfo(std::string strName, DWORD dwValue);
    // sub_98BE30 (file manager in ecx, manager pushed; vf01): reads "regioninfo.txt" (#TOWN /
    // #FIELD names, then per region "x z ALL" or "x z RECT minx minz maxx maxz"); TRUE.
    BOOL LoadRegionInfo(IFileManager* pFileManager);
    // sub_98C7F0 (file manager in ecx, manager and flag pushed; vf01): reads
    // "navmesh\objectstring.ifo" into the event zone definitions m_mapZoneDef (per line: ID and
    // value in hex, region x and z, x / y / z / radius as hex float bits, the quoted name);
    // unless bNoZoneObjects every definition also gets an event zone object (the name without
    // its "_r<degrees>" suffix) registered by name and as the object value of its ID. FALSE when
    // the file does not open.
    BOOL LoadEventZones(IFileManager* pFileManager, BOOL bNoZoneObjects);

    // sub_98ADD0 (__cdecl): strips a "_r<digits>" suffix and returns the number, -1 without
    // one.
    static int CutRotationSuffix(std::string* pstrName);

protected:
    // sub_98BAD0: the region info of the region, NULL when none.
    SRegionInfo* FindRegionInfo(WORD wRegionID);
    // sub_98BB40 (name in edx, type in cl, manager in esi): sets (or adds) the region info.
    void SetRegionInfo(const std::string* pstrName, BYTE byType, WORD wRegionID, int nIndexName);
    // sub_98BD90 (manager in ecx, rect in eax): adds an area to the region info (a missing info
    // is added with type 0 and no name index first).
    void AddRegionArea(const int* pnRect, WORD wRegionID, BYTE byType, int nIndexName,
                       const std::string* pstrName);

    // The mesh callbacks of VisitMeshes (IDA's NoOp_17 / NoOp_16, retn 4; not empty): a terrain
    // mesh (m_nType 1) gets RemoveNonInternalCellEdges / LinkEdges(0) (the global edges).
    void OnVisitMeshA(CRTNavMesh* pMesh);       // 0x98AA70
    void OnVisitMeshB(CRTNavMesh* pMesh);       // 0x98AA50
    // sub_98D2B0 (__stdcall): slot 4 of the mesh.
    void ActivateMesh(CRTNavMesh* pMesh);
    // sub_98A9A0 (retn 8; this unused): the load callback of the cache: a dungeon region (bit
    // 15) through CMapLoader::AcquireDungeonMesh, a field region through
    // CMapLoader::LoadTerrainMesh; false when there is no mesh.
    bool LoadMesh(const WORD* pwRegionID, CRTNavMesh** ppMesh);
    // sub_98AA10 (__stdcall-like, this unused): the unload callback of the cache: a terrain
    // mesh (type 1) or an object mesh (type 2) goes back to its instance pool, a dungeon mesh
    // (type 3) is released in the object mesh cache of CMapLoader::GetInstance().
    void UnloadMesh(CRTNavMesh* pMesh);

public:
    // sub_98AC00 (info in eax, flag pushed; the global object is used directly;
    // CRTNavMeshObj::DispatchEdgeEvent): the event of an object info for the object of the
    // running move (m_pCurObj; 0 without it or without the zone callback). The key is -1 for
    // a rotated name (high WORD 0xFFFF; then the object values are skipped), else the info's
    // ID, else the ID of m_pCurInst, else 0x80000000. A zone object among the object values
    // goes to the zone callback (m_pCurObj -1: to the callback +CC, 0 without it); otherwise
    // the zone object of the info's name (0 when none; with m_bSkipRegionInfo set it gets the
    // name as its definition when it has none).
    static int DispatchZoneEvent(SNavCallBack2* pInfo, int nEnter);
    // sub_98D2C0 (__stdcall; the global object is used directly; CRTNavMeshTerrain::Activate):
    // the zone object of an event area of an object instance. An info with an ID uses the ID
    // and its name; an info named "event" / "EVENT" without ID the zone definition of the
    // instance ID (nothing without one); other infos are ignored. The zone object of the name
    // (a new one from the pool) gets the name, the object flag, the position (with an ID: the
    // area centre through the instance matrix, NormalizePlace on the terrain's region, and the
    // copies of the area's border edges; else the instance position), the rotation (instance
    // + info - pi / 2) and the instance; it is registered by name and as the object value of
    // the key, then the callback +D4 (ActivateMeshes) gets it.
    static void RegisterInstanceZone(CRTNavMeshTerrain* pTerrain, SNavMeshInst* pInst,
                                     SNavCallBack2* pInfo, SNavEventArea* pArea);

public:
    CRegionMeshCache            m_RegionCache;      // +008
    ObjectInfoMap               m_mapObjectInfo;    // +030
    ZoneObjectMap               m_mapZoneObject;    // +058
    ObjectValueMap              m_mapObjectValue;   // +080
    std::vector<std::string>    m_sRegionName;      // +0A8
    RegionInfoMap               m_mapRegionInfo;    // +0B8
    DWORD                       m_dwC4;             // +0C4
    PFN_ZONE_CALLBACK           m_pfnZoneCallback;  // +0C8
    // +0CC (SetMemberCC): a callback (zone object, flag) of DispatchZoneEvent for the object
    // -1; stored as the DWORD of the interface slot.
    DWORD_PTR                   m_dwCC;             // +0CC
    DWORD                       m_dwD0;             // +0D0 nonzero: CreateZoneObject flag 1
    // +0D4 (ActivateMeshes): a callback (zone object) of RegisterInstanceZone; stored as the
    // DWORD of the interface slot.
    DWORD_PTR                   m_dwD4;             // +0D4
    DWORD                       m_dwD8;             // +0D8 1
    ZoneDefMap                  m_mapZoneDef;       // +0DC
    // +104: the terrain mesh of the running ResolveCell / ResolveMove (set by
    // CRTNavMeshTerrain slots 2 / 3).
    CRTNavMeshTerrain*          m_pCurTerrain;      // +104
    // +108: the object instance of the running move (CRTNavMeshTerrain::MoveInInstance; NULL
    // from the dungeon move), read by DispatchZoneEvent.
    SNavMeshInst*               m_pCurInst;         // +108
    SNavMoveContext             m_MoveCtx;          // +10C
    DWORD                       m_dwFlags;          // +154 bit 0: record the last move
    DWORD                       m_dwNextObjectID;   // +158 0xFFFF0000
    DWORD                       m_dw15C;            // +15C
    DWORD                       m_dw160;            // +160
    DWORD                       m_dw164;            // +164
    BOOL                        m_bSkipRegionInfo;  // +168 1
};

C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_RegionCache) == 0x008);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_mapObjectInfo) == 0x030);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_mapZoneObject) == 0x058);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_mapObjectValue) == 0x080);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_sRegionName) == 0x0A8);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_mapRegionInfo) == 0x0B8);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_dwC4) == 0x0C4);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_mapZoneDef) == 0x0DC);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_MoveCtx) == 0x10C);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_dwFlags) == 0x154);
C_ASSERT(FIELD_OFFSET(CRegionManagerBody, m_bSkipRegionInfo) == 0x168);

extern CRegionManagerBody g_RegionManagerBody;      // 0xD67C80
