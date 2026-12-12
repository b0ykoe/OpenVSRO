#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/StdextHash.h"
#include <map>
#include <string>
#include <vector>

#include "EngineCommon/MemPool.h"
#include "EngineCommon/EngineMath.h"
#include "NavMesh_new/RTNavMesh.h"

class CJArchiveFm;
struct NavPlace;            // NavMesh_new/RegionID.h
struct SNavBuildRecord3C;   // NavMesh_new/RTNavMeshObj.h
struct SDungeonEnterPos;    // NavMesh_new/MapLoader.h

// RTNavMeshDungeon.h: the navigation mesh of a dungeon (CRTNavMeshDungeon, vftable 0xB43594 of
// 6 slots; the IDungeon part +0x14 has the vftable 0xB435B4 of 15 slots). The constructor
// 0x998AD0 (chunk 106) gives the layout below. The map loader creates the dungeon meshes of the
// names ending in 'f' (.dof; CMapLoader::LoadDungeonMesh). A dungeon is either an instance dungeon
// (m_wDungeonID DUNGEON_ID_NONE: the blocks of m_vecBlock, each an object mesh placed by its
// matrix) or a grid of cells (m_vecCell / m_mapCell; a cell spans 320 x 3200000 x 320 units).

// ---------------------------------------------------------------------------------------------
// Data of the dungeon mesh

// A bounding box (0x18): sub_99E6A0 empties it (min 1e38, max -1e38).
struct NavBox
{
    Vector3 vMin;           // +00
    Vector3 vMax;           // +0C

    // sub_99E6A0 (box in eax): the empty box; eax: the box.
    NavBox* Reset();
    // sub_9BFC40 (__fastcall point, box; RTNavCellTri.cpp range): the box grows to hold the
    // point (each bound compared on its own).
    void Extend(const Vector3* pPoint);                                     // 0x9BFC40
};

C_ASSERT(sizeof(NavBox) == 0x18);

// A circle of a block (0x10): the centre and the square of the radius (only x and z are
// read).
struct SDunCircle
{
    Vector3 vCenter;        // +00
    float   fRadiusSq;      // +0C
};

C_ASSERT(sizeof(SDunCircle) == 0x10);

// A block of an instance dungeon (_SDunBlock, 0x134 bytes, CMemPool<"NVM004", _SDunBlock, 1000, 1>
// 0xD67F00 with 1000 items per pool block; constructor sub_99E080, destructor body sub_9975B0).
// Load reads it from the dungeon file.
struct _SDunBlock
{
    // sub_99E080 (__stdcall): index -1, empty names and box, identity matrices, no mesh.
    _SDunBlock();
    // sub_9975B0 (__stdcall): frees m_pMapE8 and gives the object mesh back to the cache.
    ~_SDunBlock();

    // sub_99ADD0: a constructed block from g_poolDunBlock (NULL when the pool has none).
    static _SDunBlock* Alloc();
    // sub_99AE30 (block in esi): the destructor, then back to g_poolDunBlock (the last block
    // in use frees all pool blocks).
    static void Free(_SDunBlock* pBlock);

    // sub_997780 (archive in eax, block pushed; the dungeon loader sub_998DE0, chunk 123): the
    // object mesh name and the entrance name, a skipped DWORD, the position, the rotation, the
    // flags, the box, then skipped data (20 bytes, 16 / 28 bytes behind a flag byte each, a
    // block, 8 bytes), the lists +104 / +114, the objects of the block (each: two skipped
    // blocks, the position, 24 skipped bytes, flags, 4 skipped bytes, a radius, 4 more skipped
    // bytes with flag 4; flag 2 makes it the next circle, asserted against the circle count of
    // the file, lines 157 / 164), skipped records (a sized block and 60 bytes each); then the
    // world matrix (rotation about Y and the position), its inverse, and the circles moved
    // into block space. 1.
    BOOL Load(CJArchiveFm* pArchive);
    // sub_997F60 (archive in eax, block pushed): the count and the DWORDs of m_vecLinkedBlock.
    // eax 1.
    BOOL ReadLinkedBlocks(CJArchiveFm* pArchive);
    // sub_997FE0 (block in esi): the object mesh m_strObjName from the cache of the map loader,
    // once (asserts "m_pNMO" when the load fails); the mesh is linked to m_pOwnerMesh.
    void LoadMesh();
    // sub_998440 (__thiscall): the move pStart -> *pEnd against the circles of the block, in
    // their order. 0: no circle is hit; 0x10000000: the start lies in a circle and the move
    // goes towards its centre; 1: *pEnd (x and z) is moved to the crossing nearer the start.
    DWORD ClipMove(const Vector3* pStart, Vector3* pEnd);
    // sub_998040 (position in eax, block in ecx): the position transformed in place by
    // m_matWorld (rows 0 .. 2 and the translation row; no division by w); eax: pPos.
    Vector3* ToWorld(Vector3* pPos);
    // sub_9980D0 (__thiscall, retn 0x18; pPlace not used): the segment pFrom -> pTo (dungeon
    // coordinates) in the block's space against the triangle cells of m_pNMO; a hit nearer to
    // pFrom than *pfDist sets *pfDist, pOut->dw00 (the cell) and pOut->pos (dungeon
    // coordinates). bLinked: the blocks of GetBlockList114 of the owner mesh are tried too
    // (without their own lists). TRUE when a hit was taken.
    BOOL FindNearestHit(BOOL bLinked, const NavPlace* pPlace, const Vector3* pFrom,
                        const Vector3* pTo, NavPlace* pOut, float* pfDist);

    DWORD                       m_dwIndex;          // +000 the index in m_vecBlock, -1
    std::string                 m_strObjName;       // +004 the object mesh (key of the cache)
    std::string                 m_strName;          // +020 the entrance name (flag bit 0)
    DWORD                       m_dwFlags;          // +03C bit 0: an entrance
    Vector3                     m_vPos;             // +040
    float                       m_fYaw;             // +04C the rotation about Y (radians)
    NavBox                      m_Box;              // +050
    Matrix44                    m_matWorld;         // +068
    Matrix44                    m_matInvWorld;      // +0A8 the inverse of m_matWorld
    // +0E8: owned (freed by the destructor); a std::map by its destructor (sub_997730 is the
    // same code as std::map::~map 0x412290). The key and value types are not known yet.
    std::map<DWORD, DWORD>*     m_pMapE8;           // +0E8
    CRTNavMesh*                 m_pOwnerMesh;       // +0EC copied to the object mesh's +04
    CRTNavMesh*                 m_pNMO;             // +0F0 the object mesh (LoadMesh)
    std::vector<SDunCircle>     m_vecCircle;        // +0F4
    std::vector<DWORD>          m_vec104;           // +104
    std::vector<DWORD>          m_vec114;           // +114
    std::vector<DWORD>          m_vecLinkedBlock;   // +124 the neighbour blocks (indices)
};

C_ASSERT(FIELD_OFFSET(_SDunBlock, m_dwFlags) == 0x3C);
C_ASSERT(FIELD_OFFSET(_SDunBlock, m_Box) == 0x50);
C_ASSERT(FIELD_OFFSET(_SDunBlock, m_matInvWorld) == 0xA8);
C_ASSERT(FIELD_OFFSET(_SDunBlock, m_pNMO) == 0xF0);
C_ASSERT(FIELD_OFFSET(_SDunBlock, m_vecCircle) == 0xF4);
C_ASSERT(FIELD_OFFSET(_SDunBlock, m_vecLinkedBlock) == 0x124);
C_ASSERT(sizeof(_SDunBlock) == 0x134);

// 0xD67F00 (static constructor 0x9AC950)
extern CMemPool<0x4E564D3030340000ui64, _SDunBlock, 1000, 1> g_poolDunBlock;

// The grid of a dungeon mesh (0x38 bytes, CRTNavMeshDungeon +0x44; constructor sub_99E6F0, the
// implicit destructor sub_998BB0): cells of 200 units by their packed coordinates, each the
// indexes of the blocks over it (CRTNavMeshDungeon::Load).
struct SNavDungeonGrid
{
    typedef stdext::hash_map<DWORD, std::vector<DWORD> > CellMap;

    // sub_99E6F0 (__stdcall): the empty map, then the four DWORDs cleared.
    SNavDungeonGrid();

    // sub_99E290 (offset in ecx, grid in edi): the block indexes of the cell of an offset from
    // the grid origin (x, y, z / 200 truncated; key y << 20 | z << 10 | x), NULL when there is
    // none.
    std::vector<DWORD>* Find(const Vector3* pOffset);

    // +00: the cell count of the file; +04 .. +0C three DWORDs read before it (not used by the
    // ported code).
    DWORD       m_adw00[4];     // +00
    CellMap     m_mapCell;      // +10
};

// The header of a dungeon file ("JMXVDOF 0101", 0x2C bytes; CRTNavMeshDungeon::Load): the
// signature, then 8 DWORDs: +0C the offset of the blocks, +10 of the linked blocks, +14 of the
// grid, +28 of the box (0: the part is missing; the blocks and the box are always read).
struct SNavDofHeader
{
    char    szSignature[12];    // +00
    DWORD   adwValue[8];        // +0C
};

C_ASSERT(sizeof(SNavDofHeader) == 0x2C);

// sub_99E950 (archive in eax, header in edi): the signature in one 12-byte read, then the
// DWORDs one by one. Returns the archive.
CJArchiveFm& operator>>(CJArchiveFm& ar, SNavDofHeader& header);

C_ASSERT(FIELD_OFFSET(SNavDungeonGrid, m_mapCell) == 0x10);
C_ASSERT(sizeof(SNavDungeonGrid) == 0x38);

// ---------------------------------------------------------------------------------------------
// The dungeon interface (vftable 0xB43554, 15 pure slots)

struct IDungeon
{
public:
    // The block count (instance dungeon).
    virtual size_t GetBlockCount() = 0;                                         // 0
    // The block count of an instance dungeon, the cell count of a grid.
    virtual size_t GetCellCount() = 0;                                          // 1
    // The members of a block (nBlock out of range throws out_of_range).
    virtual std::vector<DWORD>* GetLinkedBlocks(size_t nBlock) = 0;             // 2
    virtual std::vector<DWORD>* GetBlockList104(size_t nBlock) = 0;             // 3
    virtual std::vector<DWORD>* GetBlockList114(size_t nBlock) = 0;             // 4
    // The neighbours of a block / cell into *pOut.
    virtual INT_PTR GetNeighbors(size_t nCell, std::vector<DWORD>* pOut) = 0;       // 5
    virtual Vector3* GetBlockPos(size_t nBlock) = 0;                            // 6
    // The position of a block / the centre of a cell (returned through a hidden pointer).
    virtual Vector3 GetCellPos(size_t nCell) = 0;                               // 7
    virtual int Slot08(int nArg) = 0;                                           // 8
    virtual SDungeonEnterPos* GetBlockEnterPos(size_t nBlock) = 0;              // 9
    virtual Matrix44* GetBlockWorld(size_t nBlock) = 0;                         // 10
    virtual Matrix44* GetBlockInvWorld(size_t nBlock) = 0;                      // 11
    virtual std::string* GetBlockName(size_t nBlock) = 0;                       // 12
    virtual BOOL GetBoundingBox(NavBox* pOut) = 0;                              // 13
    virtual CRTNavMesh* GetBlockMesh(size_t nBlock) = 0;                        // 14
};

// ---------------------------------------------------------------------------------------------
// CRTNavMeshDungeon

class CRTNavMeshDungeon : public CRTNavMesh, public IDungeon
{
public:
    // The dungeon ID of the instance mesh (the "no dungeon" ID).
    enum { DUNGEON_ID_NONE = 0x8001 };

    // CRTNavMeshDungeon::ctor (0x998AD0, __stdcall): the vectors, the maps and the grid empty,
    // the box reset (NavBox::Reset), the mesh type 3; the counts and the dungeon ID are not
    // set.
    CRTNavMeshDungeon();

    // sub_998C00 (slot 0 is the scalar deleting destructor 0x998B90): the blocks go back to
    // their pool; then the members and the base.
    virtual ~CRTNavMeshDungeon();

    // CRTNavMesh slots.
    // ReturnConst_0_4 (0x537ED0, shared body): 0.
    virtual BOOL FindHeight(Vector3* pPos) { return 0; }                        // 1
    // sub_999CF0: the move in the space of the block of pCur (its object mesh, then the
    // block's circles); bit 2 crosses into the linked block, bit 8 leaves through the block's
    // entrance into the field; 0x10000000 when that fails or the circles refuse the move.
    virtual DWORD ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                              SNavMoveContext* pCtx);                           // 2
    // sub_999AA0: the cell (dw00) and block (dw04) of the place from the blocks of its grid
    // cell: the cell nearest in height (CRTNavMeshObj::FindCell in block space).
    virtual void ResolveCell(NavPlace* pPlace);                                 // 3
    // ReturnConst_1_3 (0x5ECFD0, shared body): 1.
    virtual int Activate() { return 1; }                                        // 4
    // sub_99A180 (__stdcall, this unused): the three DWORDs +08 of the move context into the
    // 12-byte buffer of nArg; 1.
    virtual int QueryMove(SNavMoveContext* pCtx, INT_PTR nArg);                     // 5

    // IDungeon slots (CRTNavMeshDungeon::vf00 .. vf14).
    virtual size_t GetBlockCount();                                             // 0x99A1B0
    virtual size_t GetCellCount();                                              // 0x99A500
    virtual std::vector<DWORD>* GetLinkedBlocks(size_t nBlock);                 // 0x99A1D0
    virtual std::vector<DWORD>* GetBlockList104(size_t nBlock);                 // 0x99A200
    virtual std::vector<DWORD>* GetBlockList114(size_t nBlock);                 // 0x99A230
    virtual INT_PTR GetNeighbors(size_t nCell, std::vector<DWORD>* pOut);           // 0x99A600
    virtual Vector3* GetBlockPos(size_t nBlock);                                // 0x99A260
    virtual Vector3 GetCellPos(size_t nCell);                                   // 0x99A290
    // ReturnConst_0_4 (0x537ED0, shared body): 0.
    virtual int Slot08(int nArg) { return 0; }
    virtual SDungeonEnterPos* GetBlockEnterPos(size_t nBlock);                  // 0x99A3A0
    virtual Matrix44* GetBlockWorld(size_t nBlock);                             // 0x99A430
    virtual Matrix44* GetBlockInvWorld(size_t nBlock);                          // 0x99A460
    virtual std::string* GetBlockName(size_t nBlock);                           // 0x99A490
    virtual BOOL GetBoundingBox(NavBox* pOut);                                  // 0x999A60
    virtual CRTNavMesh* GetBlockMesh(size_t nBlock);                            // 0x99A4C0

    // sub_998D60 (mesh in eax): sets m_wDungeonID; DUNGEON_ID_NONE also clears m_vecCell and
    // m_mapCell. eax: (this & 0xFFFF0000) | wDungeonID, or the map's head after the clear; both
    // callers (sub_9AA260, chunk 92, and a chunk 123 loader) ignore it. Client 0x43E8B0
    // (__thiscall, retn 4): only the store (no cell grid); ax the ID.
    void SetDungeonID(WORD wDungeonID);
    // sub_998DE0 (__thiscall on the archive, mesh pushed): the header (CheckHeader), the box,
    // the blocks (_SDunBlock::Alloc / Load), the grid cells, the linked blocks (assert 573),
    // then the cell grid of the box (320 x 3200000 x 320; assert 591 when the cell count
    // overflows): a cell is listed (m_vecCell / m_mapCell) when the bounding box of a block's
    // object mesh in dungeon space overlaps it. FALSE for a bad header. Client 0x43E8C0 (the
    // older source): TRUE right after the linked blocks (assert 570), no cell grid.
    BOOL Load(CJArchiveFm* pArchive);
    // sub_998970 (header in ecx, archive in esi): the file is at least 0x2C bytes, the header
    // reads "DOF " and "0101" behind "JMXV"; else a message box with the file name and FALSE.
    static BOOL CheckHeader(SNavDofHeader* pHeader, CJArchiveFm* pArchive);
    // 0x99EAA0 (mesh in eax, index in edx; IDA j_STL_vector_Xran_300): m_vecBlock.at(nIndex) (an
    // index out of range throws out_of_range).
    _SDunBlock* GetValue7C(size_t nIndex);
    // sub_999940 (mesh in eax): the m_dwIndex of the first entrance block (flag bit 0) named
    // strName; -1 when there is none.
    DWORD FindBlockIndex(const std::string& strName);
    // sub_999A20 (name in eax, mesh in esi): the block of FindBlockIndex (checked .at), NULL
    // when there is none.
    _SDunBlock* FindBlock(const std::string* pstrName);
    // sub_99E220 (position in eax, mesh in ecx): the grid cell of the position (NULL below the
    // box minimum or when the grid has none).
    std::vector<DWORD>* FindGridCell(const Vector3* pPos);
    // sub_99A520 (place in eax, mesh in ecx; CRTNavCellTri::GetDungeonCellIndex): an instance
    // dungeon (DUNGEON_ID_NONE) gives the m_dwIndex of the place's block (NavPlace +04); a grid
    // the cell index of m_mapCell for the packed cell of the offset from m_Box.vMin
    // (z / 320 - m_nSizeZ * (y / -3200000 - m_nSizeY * x / 320), each truncated), 0 when the map
    // has none. Not in the client (no cell grid; CRTNavCellTri::GetDungeonCellIndex returns the
    // block index there).
#ifndef SRO_CLIENT
    DWORD FindCellIndex(const NavPlace* pPlace);
#endif
    // sub_9996E0 (block index in edx, mesh pushed; retn 4; CMapLoader::AcquireDungeonMesh and
    // sub_999CF0): once per block (its map m_pMapE8 is created here) every edge of the block's
    // object mesh with kind bit 3 (m_avecEdge[0]) is matched against the bit-3 edges of the
    // blocks of m_vec104 (their meshes loaded on the way), both in world space; the first match
    // goes into the map: edge index -> MAKELONG(block index, edge index of the other block).
    void LinkBlockEdges(size_t nBlock);
    // sub_998780 (pOther in eax, pEdge in ecx, pOtherWorld in edx, pWorld pushed): the two
    // corners of each edge through its block's world matrix (rows 0 .. 2 and the translation),
    // then CRTNavMesh::IsSameEdge(edge, other).
    static BOOL IsSameEdgeInWorld(const SNavBuildRecord3C* pEdge, const Matrix44* pWorld,
                                  const SNavBuildRecord3C* pOther, const Matrix44* pOtherWorld);

public:
    // The client's older source has no cell grid (m_dwCellCount .. m_mapCell): its members
    // start with m_Grid at +18 (sro_client ctor 0x43E650: grid ctor 0x446980, the block vector
    // +50, the box +64; size 0x7C).
#ifndef SRO_CLIENT
    DWORD                       m_dwCellCount;      // +18 the cell count of a grid
    int                         m_nSizeX;           // +1C grid cells along x
    int                         m_nSizeY;           // +20 grid cells along y
    int                         m_nSizeZ;           // +24 grid cells along z
    std::vector<DWORD>          m_vecCell;          // +28 cell index -> packed coordinate
    std::map<DWORD, DWORD>      m_mapCell;          // +38 packed coordinate -> cell index
#endif
    SNavDungeonGrid             m_Grid;             // +44 (client +18)
    std::vector<_SDunBlock*>    m_vecBlock;         // +7C instance dungeon (client +50)
    WORD                        m_wDungeonID;       // +8C (client +60)
    WORD                        m_w8E;              // +8E (client +62)
    NavBox                      m_Box;              // +90 also the grid origin (client +64)
};

#ifdef SRO_CLIENT
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_Grid) == 0x18);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_vecBlock) == 0x50);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_wDungeonID) == 0x60);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_Box) == 0x64);
C_ASSERT(sizeof(CRTNavMeshDungeon) == 0x7C);
#else
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_dwCellCount) == 0x18);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_vecCell) == 0x28);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_mapCell) == 0x38);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_Grid) == 0x44);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_vecBlock) == 0x7C);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_wDungeonID) == 0x8C);
C_ASSERT(FIELD_OFFSET(CRTNavMeshDungeon, m_Box) == 0x90);
C_ASSERT(sizeof(CRTNavMeshDungeon) == 0xA8);
#endif
