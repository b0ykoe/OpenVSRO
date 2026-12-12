#pragma once

#include <winsock2.h>
#include <windows.h>

#include <map>
#include <set>
#include <vector>

#include "EngineCommon/InstPool.h"
#include "EngineCommon/MemPool.h"
#include "EngineCommon/EngineMath.h"
#include "NavMesh_new/RTNavEdge.h"              // CRTNavCell, CRTNavCellQuad
#include "NavMesh_new/RTNavEdgeGlobal.h"        // CRTNavEdgeInternal, CRTNavEdgeGlobal
#include "NavMesh_new/MapLoader.h"              // SNvmObjEntry
#include "NavMesh_new/RTNavMesh.h"

class CJArchiveFm;          // GFXFileManager/JArchiveFm.h
struct NavPlace;            // NavMesh_new/RegionID.h
struct SNavMoveContext;     // NavMesh_new/RegionManagerBody.h
struct _SDunBlock;          // NavMesh_new/RTNavMeshDungeon.h
class CRTNavCellTri;        // NavMesh_new/RTNavCellTri.h
class CRTNavMeshTerrain;

// RTNavMeshTerrain.h: the navigation mesh of a field region (CRTNavMeshTerrain, vftable
// 0xB4368C of 6 slots; JMX_Library\NavMesh_new\RTNavMeshTerrain.cpp). A region is 1920 x 1920
// units: 96 x 96 tiles of 20 units (each the index of its cell), a 97 x 97 height map and 6 x 6
// blocks of 320 units with an optional water / floor height. The objects placed in the region
// (map loader instances, sub_9AA330) carry their own object meshes. The constructor 0x99EE40
// (chunk 106) and the destructor 0x99F080 (chunk 92) give the layout below; the loader
// sub_99F370 (chunk 123) fills it.

// ---------------------------------------------------------------------------------------------
// A 6-byte link of an object instance (the vector +A0; the loader, chunk 123, gives the
// meaning).
struct SNavMeshInstLink
{
    WORD    aw[3];          // +0
};

C_ASSERT(sizeof(SNavMeshInstLink) == 6);

// An object placed in a region (the map loader's instance, "pNMI" of the loader's assert;
// RTTI CMemPool<"NVM003", SNavMeshInst, 1000, 1>, the pool g_poolNavMeshInst 0xD67EB0 of 1000
// items per block).
// CMapLoader::LoadInstance (sub_9AA330) creates it: the .nvm entry copied to +02, the matrices
// from it. The implicit destructor (sub_9ACF50) frees the link vector.
#pragma pack(push, 2)
struct SNavMeshInst
{
    // sub_9ACE50 (__stdcall, the instance pushed; eax: the instance): both matrices the
    // identity (zeroed, then the diagonal 1.0), the link vector empty; the rest is not set.
    SNavMeshInst();

    // sub_9AC880 (MapLoader.cpp): a constructed instance from g_poolNavMeshInst (NULL when the
    // pool has none).
    static SNavMeshInst* Alloc();
    // sub_9AC8E0 (instance in esi; CMapLoader::ReleaseInstance): CheckFree, the destructor,
    // then back to g_poolNavMeshInst (the last item in use frees all pool blocks).
    static void Free(SNavMeshInst* pInst);
    // sub_99FCF0 (instance in eax, position in ecx; RTNavMeshTerrain.cpp): the position (region
    // space) lies on the instance's object mesh (CRTNavMeshObj::ContainsPoint in instance
    // space); -1 for a dungeon mesh.
    int ContainsPoint(const Vector3* pPos) const;
    // sub_99FC30 (position in edi, instance in esi): the cell of the object mesh under the
    // position (CRTNavMeshObj::FindCell in instance space; NULL for a dungeon mesh); pPos->y
    // becomes the height found, back in region space.
    CRTNavCellTri* FindCell(Vector3* pPos) const;

    WORD                m_w00;          // +00
    union
    {
        SNvmObjEntry    m_Entry;        // +02 the entry of the region's .nvm (LoadInstance)
        struct
        {
            DWORD       m_dwObjIndex;   // +02 index into CMapLoader::m_vecObjInfo
            Vector3     m_vPos;         // +06 the position in the region (sub_9A15C0)
            WORD        m_w12;          // +12
            float       m_fYaw;         // +14 the rotation about Y (radians; the zone objects
                                        //     of RegisterInstanceZone add -pi / 2)
            WORD        m_wIDLow;       // +18 the instance ID: low WORD (FindObject)
            BYTE        m_ab1A[0x04];   // +1A
            WORD        m_wIDHigh;      // +1E the instance ID: high WORD
        };
    };
    // The placement of the instance: rows 0 .. 2 rotate the normals of its triangle cells
    // (CRTNavCellTri::GetWorldNormal).
    Matrix44            m_matWorld;     // +20
    // The inverse of m_matWorld (CRTNavMeshTerrain::FindNearestObjectHit).
    Matrix44            m_matInvWorld;  // +60
    std::vector<SNavMeshInstLink> m_vecLink; // +A0
    CRTNavMeshTerrain*  m_pTerrain;     // +B0 the region mesh holding the instance
    CRTNavMesh*         m_pMesh;        // +B4 the object mesh (a dungeon mesh: m_nType 3)
    _SDunBlock*         m_pBlock;       // +B8 the dungeon block of a dungeon mesh
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_vPos) == 0x06);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_wIDLow) == 0x18);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_wIDHigh) == 0x1E);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_matWorld) == 0x20);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_matInvWorld) == 0x60);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_pTerrain) == 0xB0);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_fYaw) == 0x14);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_vecLink) == 0xA0);
C_ASSERT(FIELD_OFFSET(SNavMeshInst, m_pMesh) == 0xB4);
C_ASSERT(sizeof(SNavMeshInst) == 0xBC);

// 0xD67EB0 ("NVM003", static ctor 0x9AC7A0)
extern CMemPool<0x4E564D3030330000ui64, SNavMeshInst, 1000, 1> g_poolNavMeshInst;

// An event area of an object instance (the value of CRTNavMeshTerrain::EventAreaMap, 0x18
// bytes): the centre and the edges bordering the area (the side values of its cells: edges
// shared by two cells of the area cancel out).
struct SNavEventArea
{
    Vector3             vCenter;        // +00
    std::set<DWORD_PTR> setEdge;        // +0C SNavBuildRecord3C* of the object mesh
};

C_ASSERT(sizeof(SNavEventArea) == 0x18);

// ---------------------------------------------------------------------------------------------
// CRTNavMeshTerrain

class CRTNavMeshTerrain : public CRTNavMesh
{
public:
    enum
    {
        TILE_COUNT      = 96,           // tiles per row (20 units each)
        HEIGHT_COUNT    = 97,           // height samples per row
        BLOCK_COUNT     = 6,            // blocks per row (320 units each)
    };

    // The normals of the tiles (0x38400 bytes, operator new; GetTerrainNormal): a flag per tile
    // (the two normals are computed), then the two triangle normals of every tile.
    struct STileNormals
    {
        BYTE    abDone[TILE_COUNT * TILE_COUNT];            // +00000 cleared on allocation
        Vector3 avNormal[TILE_COUNT * TILE_COUNT][2];       // +02400
    };

    // A tile (8 bytes): the index of its cell in m_vecCell and a value (GetTileValue).
    struct STile
    {
        WORD    wCell;          // +0
        WORD    w02;            // +2
        DWORD   dwValue;        // +4
    };

    // The event areas of an object instance by event index (CollectEventAreas).
    typedef std::map<DWORD, SNavEventArea> EventAreaMap;

    // 0x99EE40 (__stdcall): the vectors, +44 and the tile normals cleared, the mesh type 1.
    CRTNavMeshTerrain();
    // CRTNavMeshTerrain::dtor (0x99F080, chunk 92); slot 0 is the scalar deleting destructor
    // 0x99EF00.
    virtual ~CRTNavMeshTerrain();                                               // 0
    // CRTNavMeshTerrain::vf01 (0x9A1150): the height of the triangle pair of the tile at x / z
    // into pPos->y (the diagonal flips per tile like a checkerboard); a block with flag bit 1
    // raises it to the block height. Always TRUE (no range check).
    virtual BOOL FindHeight(Vector3* pPos);                                     // 1
    // CRTNavMeshTerrain::vf02 (0x9A0710): the move of pCur to pNew over the cells of the region,
    // through the object instances over them (MoveInInstance), into the next cell or region;
    // the flags of the move (0x10000000 blocked, 0x20 out of crossings, 0xFFFF no mesh for the
    // next region).
    virtual DWORD ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                              SNavMoveContext* pCtx);                           // 2
    // CRTNavMeshTerrain::vf03 (0x99FD90): the cell of the tile (dw04 0) or, when an object
    // instance over it has a cell nearer in height, that cell (dw04 the instance); y the height
    // found. A tile with value bit 0 (blocked) gives no cell. eax is left over (void here).
    virtual void ResolveCell(NavPlace* pPlace);                                 // 3
    // CRTNavMeshTerrain::vf04 (0x9A1BF0): for every object instance, the event areas of its
    // object mesh (CollectEventAreas) become zone objects of the region manager
    // (CRegionManagerBody::RegisterInstanceZone with the mesh's event entry of the index; a
    // checked index). The mesh is taken as a CRTNavMeshObj whatever its type. 1.
    virtual int Activate();                                                     // 4

    // sub_99F130 (terrain in eax, value pushed; CInstPool<"NVM001", CRTNavMeshTerrain, 10, 1>): a
    // nonzero value only clears the done flags of the tile normals (when allocated); 0 empties the
    // global and internal edges and the cells (erase, the storage stays), releases every object
    // instance through CMapLoader::GetInstance() (when set; CMapLoader::ReleaseInstance) and
    // empties the instance vector.
    void ResetForPool(int nValue);
    // sub_99F370 (archive in eax, terrain pushed; CMapLoader::LoadTerrainMesh): the object
    // instances (per instance the 30-byte .nvm entry, CMapLoader::LoadInstance (asserts "pNMI",
    // line 105), its terrain, the block mesh of a dungeon instance or the linked mesh of an
    // object mesh, then a WORD count of 6-byte links), the cell count, +12058, the cells (slot
    // 10, with their terrain, index and cleared counters), the global and internal edges (slot
    // 8, with their terrain), LinkEdges(1), the tiles, the heights, the block flags and heights;
    // the tile values get the tile2d.ifo ID of their high WORD index. 1.
    BOOL Load(CJArchiveFm* pArchive);
    // sub_9A15C0 (__cdecl): the event areas of the object mesh of pInst (taken as a
    // CRTNavMeshObj): every cell with an event kind (+8B bits 6 / 7) adds to the area of its
    // index (bits 0 .. 5; the name m_vecEventName.at(index)). The name "event" / "EVENT" makes the
    // area the instance position without edges; otherwise the first cell sets the centre (the
    // cell's centroid) and its three side values, each further cell halves the sum of the
    // centre and its centroid and toggles its side values in the set.
    static void CollectEventAreas(SNavMeshInst* pInst, EventAreaMap* pAreas);
    // sub_9A0030 (pCur in eax, instance in ecx, this pushed; ResolveMove, HitsCellInstance):
    // the move inside the instance's object mesh (its space; a dungeon instance through its
    // block's mesh). A failed move (0) restores both positions (bRestore for an object mesh);
    // a move over a linked outline edge (flag 2) enters the linked instance; a place that
    // leaves the region takes the region's mesh and the same instance there; a place off the
    // object meshes takes the terrain cell (a blocked tile: 0x10000000). The mesh's flags.
    DWORD MoveInInstance(NavPlace* pCur, SNavMeshInst* pInst, int nArg1, int bRestore,
                         int nArg2, NavPlace* pNew, SNavMoveContext* pCtx);            // 0x9A0030
    // sub_9A05A0 (pTo in edi, pFrom in esi; this, nArg1, skip pushed): TRUE when the move
    // pFrom -> pTo hits one of the instances over the cell of pFrom (pSkip excepted;
    // MoveInInstance with bRestore on copies and a fresh context).
    BOOL HitsCellInstance(NavPlace* pTo, const NavPlace* pFrom, int nArg1,
                          SNavMeshInst* pSkip);                                       // 0x9A05A0

    // sub_99F280 (terrain in eax, kind in ecx): LinkCells (slot 7) of every internal edge
    // (kind 1) or global edge (kind 0). eax: the address of the walked vector; this for
    // another kind.
    void* LinkEdges(int nKind);
    // sub_99F320 (terrain in eax; CRegionManagerBody::OnVisitMeshA): every cell drops its edges
    // that are not internal (CRTNavCellQuad::RemoveNonInternalEdges).
    void RemoveNonInternalCellEdges();
    // sub_99F820 (terrain in eax, position in edi): the value of the tile at x / z (no range
    // check; the indexes are computed with the divisor -20 as in the binary).
    DWORD GetTileValue(const Vector3* pPos);
    // sub_99F860 (terrain in edi, place pushed; CRTNavCellQuad slot 4): the normal of the
    // terrain triangle of the tile at the place's x / z (computed once per tile from the height
    // map; the second triangle when the fraction of z is below the fraction of x); the up
    // vector (0, 1, 0) on a block whose flag bit 1 is set and whose height equals the place's y.
    Vector3* GetTerrainNormal(const NavPlace* pPlace);
    // sub_99FF00 (terrain in ebx, position in esi): the cell of the tile when x and z lie in
    // 0 .. 1920 (FindHeight sets pPos->y first; asserted "if(FindHeight(vPos) == FALSE)"); NULL
    // outside. The cell index is a checked index of m_vecCell.
    CRTNavCellQuad* FindCell(Vector3* pPos);
    // j_STL_vector_Xran_312_2 (0x9C0F90, mesh in eax, index in di; CRTNavEdgeGlobal::LinkCells):
    // the cell of the index (a checked index: out of range throws std::out_of_range).
    CRTNavCellQuad* GetCell(WORD wIndex);                                   // 0x9C0F90
    // sub_99FBB0 (terrain in eax, ID in edi): the object instance of the ID (high WORD +1E,
    // low WORD +18), NULL without one.
    SNavMeshInst* FindObject(DWORD dwID);
    // sub_9A1310 (terrain in eax, pTo in ebx, pFrom in edi): for every object instance, the
    // segment pFrom -> pTo (region coordinates) in the instance's space against the triangle
    // cells of its object mesh (a dungeon mesh: its block's object mesh); a hit nearer to
    // pFrom than *pfDist sets *pfDist, pOut->dw00 (the cell) and pOut->pos (back in region
    // coordinates). TRUE when a hit was taken.
    BOOL FindNearestObjectHit(const Vector3* pTo, const Vector3* pFrom, NavPlace* pOut,
                              float* pfDist);

public:
    std::vector<SNavMeshInst*>       m_vecObject;        // +14 the instances of the region
    std::vector<CRTNavEdgeInternal>     m_vecEdgeInternal;  // +24 (LinkEdges kind 1)
    std::vector<CRTNavEdgeGlobal>       m_vecEdgeGlobal;    // +34 (LinkEdges kind 0)
    // +44: the instance a move skips (set by ResolveMove around its terrain try of an instance
    // with m_by94).
    SNavMeshInst*                       m_pSkipInst;        // +44
    std::vector<CRTNavCellQuad>         m_vecCell;          // +48
    STile                               m_aTile[TILE_COUNT * TILE_COUNT];   // +58
    DWORD                               m_dw12058;          // +12058
    float                               m_afHeight[HEIGHT_COUNT * HEIGHT_COUNT]; // +1205C
    BYTE                                m_abBlockFlag[BLOCK_COUNT * BLOCK_COUNT];  // +1B360
    float                               m_afBlockHeight[BLOCK_COUNT * BLOCK_COUNT]; // +1B384
    STileNormals*                       m_pTileNormals;     // +1B414 GetTerrainNormal; freed by the destructor
};

C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_vecObject) == 0x14);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_vecEdgeInternal) == 0x24);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_vecEdgeGlobal) == 0x34);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_vecCell) == 0x48);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_aTile) == 0x58);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_afHeight) == 0x1205C);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_abBlockFlag) == 0x1B360);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_afBlockHeight) == 0x1B384);
C_ASSERT(FIELD_OFFSET(CRTNavMeshTerrain, m_pTileNormals) == 0x1B414);
C_ASSERT(sizeof(CRTNavMeshTerrain) == 0x1B418);

// 0xD67DF0 ("NVM001", 10 items per block; static constructor 0x9AC3F0, MapLoader.cpp).
extern CInstPool<0x4E564D3030310000ui64, CRTNavMeshTerrain, 10, 1> g_poolNavMeshTerrain;
