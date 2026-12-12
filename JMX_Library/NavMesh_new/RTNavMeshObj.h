#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "EngineCommon/InstPool.h"
#include "EngineCommon/EngineMath.h"
#include "NavMesh_new/RTNavCellTri.h"
#include "NavMesh_new/RTNavEdgeGlobal.h"        // NavEdgeLine
#include "NavMesh_new/RTNavMesh.h"

class CJArchiveFm;          // GFXFileManager/JArchiveFm.h
class CMapLoader;           // NavMesh_new/MapLoader.h
class IFileManager;      // GFXFileManager/GFXFileManager.h
struct SNavCallBack2;       // NavMesh_new/RegionManagerBody.h
struct NavBox;              // NavMesh_new/RTNavMeshDungeon.h

// The helpers of the object mesh builder (the edge collapse CRTNavMeshObj::CollapseEdges,
// sub_9B6DE0). SNavBuildRecord3C is the edge of the object mesh (60 bytes); the cells are
// CRTNavCellTri.

// A 60-byte record of the builder (vector of 0x3C-byte elements; the region manager's
// sub_98D2C0 resizes one, chunk 106): an edge of the object mesh (two corners, two cells, the
// cached X-Z line +1C of sub_9C00C0). The implicit copy constructor (sub_9931F0) and
// assignment (sub_98D600) copy the members one by one.
struct SNavBuildRecord3C
{
    // sub_9C0050 (record in eax; the default value of the vector's resize sub_98D9C0): clears
    // the corners, the cells, +14, the normal flag of the line and byUsed; byKind, by18 and the
    // line are left as they are.
    SNavBuildRecord3C();

    // sub_9C0110 (index in eax, edge in ecx): corner 0 or 1, NULL for another index.
    Vector3* GetVertex(int nIndex) const;
    // sub_9C0130 (index in eax, edge in ecx): cell 0 or 1, NULL for another index.
    CRTNavCellTri* GetCell(int nIndex) const;                               // 0x9C0130
    // sub_9C0150 (edge in ecx): the number of cells set (0, 1 or 2).
    int GetCellCount() const;                                               // 0x9C0150
    // sub_9C04B0 (__thiscall, retn 4): the cell on the other side: cell 1 when pCell is cell 0,
    // else cell 0.
    CRTNavCellTri* GetOtherCell(CRTNavCellTri* pCell) const;                // 0x9C04B0
    // sub_9C00C0 (edge in eax): the X-Z line of the two corners, cached on first use (by18;
    // the normal flag is cleared then); eax: the line.
    Line2D* GetLine();                                                      // 0x9C00C0

    BYTE    byKind;         // +00 0 / 4: free kinds; bits 0x01 / 0x10 / 0x20 / 0x80 are flags
                            //     (CRTNavMeshObj::FindEdgeCross)
    Vector3* apVertex[2];   // +04 the two corners (the vertex array of the mesh)
    CRTNavCellTri* apCell[2]; // +0C the two cells (GetCell)
    DWORD_PTR dw14;         // +14
    BYTE    by18;           // +18 the line is valid
    NavEdgeLine m_Line;     // +1C GetLine (the normal flag +34)
    BYTE    byUsed;         // +38 bits 6 / 7: an event kind, bits 0 .. 5 its index
    BYTE    ab39[0x03];     // +39

    // sub_9B6730 (__thiscall): the kind is 0 or 4 and the record is not used.
    BOOL IsFree() const;
    // sub_9C0070 (record in eax; v0 in edx, dw14 in ecx; v1, cells and kind pushed; the builder
    // sub_9B36A0): the corners, cells, +14 and kind; the line flag by18 and byUsed cleared.
    void Set(Vector3* pVertex0, DWORD_PTR dw14Value, Vector3* pVertex1, CRTNavCellTri* pCell0,
             CRTNavCellTri* pCell1, BYTE byKindValue);                      // 0x9C0070
    // sub_9C00A0 (record in eax, v1 in edx, v0 in ecx; the builder sub_9B6DE0): the corners;
    // the line flag by18 cleared.
    void SetVertices(Vector3* pVertex0, Vector3* pVertex1);                 // 0x9C00A0
    // sub_9C00B0 (record in eax, cell 1 in edx, cell 0 in ecx; sub_9B6DE0): the cells.
    void SetCells(CRTNavCellTri* pCell0, CRTNavCellTri* pCell1);            // 0x9C00B0
    // sub_9B31E0 (__cdecl; sub_9B5380): the index of the record in the vector (by address);
    // -1 when it is not in it. ax (the binary leaves the full index in eax).
    static short IndexOf(const std::vector<SNavBuildRecord3C>* pVec,
                         const SNavBuildRecord3C* pRecord);
};

C_ASSERT(FIELD_OFFSET(SNavBuildRecord3C, m_Line) == 0x1C);
C_ASSERT(FIELD_OFFSET(SNavBuildRecord3C, byUsed) == 0x38);
C_ASSERT(sizeof(SNavBuildRecord3C) == 0x3C);

// An entry of a grid cell of CRTNavMeshObj (6 bytes; the search steps through the cell's
// vector 6 bytes at a time): an edge of the mesh and a WORD (chunk 106).
#pragma pack(push, 2)
struct SNavObjGridEdge
{
    SNavBuildRecord3C*  pEdge;      // +00
    WORD                w04;        // +04
};
#pragma pack(pop)

C_ASSERT(sizeof(SNavObjGridEdge) == 6);

// The edge grid of CRTNavMeshObj (+54, 0x20 bytes): 100-unit cells from the origin, each the
// edges lying over it (FindEdgeCross).
struct SNavObjGrid
{
    // sub_9B3480 (archive in eax, grid in ecx; CRTNavMeshObj::Save): the origin, the size and
    // the cell count, then per cell the entry count and the WORD +04 of every entry (the edge
    // pointers are not written).
    void Save(CJArchiveFm* pArchive) const;
    // sub_9B3270 (archive in eax; grid, edges pushed; CRTNavMeshObj::Load): the origin, the
    // size, the cell count, then per cell the entry count and the WORD index of every entry
    // (its edge: &pEdges->at(index)). eax: the cell vector (void here).
    void Load(CJArchiveFm* pArchive, std::vector<SNavBuildRecord3C>* pEdges);

    float                       fOriginX;           // +00
    float                       fOriginZ;           // +04
    int                         nWidth;             // +08
    int                         nHeight;            // +0C
    std::vector<std::vector<SNavObjGridEdge> > vecCell; // +10 width * height cells
};

C_ASSERT(sizeof(SNavObjGrid) == 0x20);

// A vertex of CRTNavMeshObj (the vector +14, 0x14 bytes): the corners of the cells and edges
// point at vPos; afDir is a direction of the map loader's table (Save writes its index,
// CMapLoader::FindDirection).
struct SNavObjVertex
{
    Vector3                     vPos;               // +00
    float                       afDir[2];           // +0C cos, -sin
};

C_ASSERT(sizeof(SNavObjVertex) == 0x14);

// The 60-byte header of an object mesh file ("JMXVBMS 0110"; CRTNavMeshObj::SaveFile). Save
// sets the flags.
struct SNavObjFileHeader
{
    char                        szSignature[13];    // +00 12 characters and the terminator
    BYTE                        by0D;               // +0D
    WORD                        w0E;                // +0E
    DWORD                       adw10[6];           // +10
    // +28: the bytes at the start of the file kept by SaveFile (the header included).
    DWORD                       dwKeepSize;         // +28
    DWORD                       adw2C[3];           // +2C
    // +38: bit 0 the edges have events (one more byte per edge), bit 1 the cells have events
    // (one more byte per cell), bit 2 the event names follow the edges.
    DWORD                       dwFlags;            // +38
};

C_ASSERT(FIELD_OFFSET(SNavObjFileHeader, dwKeepSize) == 0x28);
C_ASSERT(sizeof(SNavObjFileHeader) == 0x3C);

// ---------------------------------------------------------------------------------------------
// The working data of the edge collapse (CRTNavMeshObj::CollapseEdges, sub_9B6DE0; all of it
// lives on that function's stack in the binary). The 140-byte builder record of the earlier
// chunks is CRTNavCellTri (its IsFree is CRTNavCellTri::IsFree now).

// The links of one vertex (the value of mapVLinks; the implicit constructor 0x9B9B00, copy
// 0x9BB070 and destructor 0x9B9B70 are the compiler's).
struct SNavVertexLinks
{
    std::vector<DWORD>          dwInEdgeIDs;        // +00 the inner edges (m_avecEdge[1]) at it
    std::vector<DWORD>          dwOutEdgeIDs;       // +10 the outline edges (m_avecEdge[0])
    std::vector<DWORD>          dwCellIDs;          // +20 the cells with it as a corner
};

C_ASSERT(sizeof(SNavVertexLinks) == 0x30);

// An inner edge of the rebuild (EdgeIdDatas, 12 bytes; resized with a zeroed value): the new
// indexes of its corners and its index in the rebuilt m_avecEdge[1] (-1: collapsed).
struct SNavEdgeIdData
{
    DWORD                       adwVertex[2];       // +00
    DWORD                       dwNewIndex;         // +08
};

C_ASSERT(sizeof(SNavEdgeIdData) == 0x0C);

// A cell of the rebuild (32 bytes; resized with a zeroed value): the new indexes of its corners,
// the new indexes of its inner edges (-1: collapsed or an outline edge), its index in the rebuilt
// m_vecCell (-1: dropped) and whether one of its sides is not an inner edge.
struct SNavCellIdData
{
    DWORD                       adwVertex[3];       // +00
    DWORD                       adwEdge[3];         // +0C
    DWORD                       dwNewIndex;         // +18
    BYTE                        byOuter;            // +1C
    BYTE                        ab1D[0x03];         // +1D
};

C_ASSERT(sizeof(SNavCellIdData) == 0x20);

// The maps of one collapse pass. The address keys are the DWORD values of vertex / cell / edge
// pointers (all four maps are one std::map<DWORD_PTR, DWORD> instance in the binary: insert
// sub_528020, destructor sub_9B9AB0).
struct SNavCollapseState
{
    std::map<DWORD, SNavVertexLinks> mapVLinks;     // vertex index -> its links
    std::map<DWORD_PTR, DWORD>      mapVFindID;         // vertex address -> vertex index
    std::map<DWORD_PTR, DWORD>      mapCellID;          // cell address -> cell index (never read)
    std::map<DWORD_PTR, DWORD>      mapEdgeID;          // inner edge address -> edge index
    // Vertex index -> the vertex it merges with (-1: none yet); only the vertices that may move.
    std::map<DWORD_PTR, DWORD>      mapMerge;
    std::vector<DWORD>          VNewMapsV;          // old vertex index -> new vertex index
};

// sub_9B6310 (a0 in ecx, b2 in ebx, a2 in edi, a1 in esi, b0 / b1 pushed): meant as "the two
// triangles have the same corners". See BUG(GS-1970).
BOOL NavBuild_SameCorners(DWORD dwA0, DWORD dwA1, DWORD dwA2, DWORD dwB0, DWORD dwB1,
                          DWORD dwB2);

// sub_9B6350 (pB1 in eax, pA1 in edx, pB0 in ecx, pA0 in esi): the segments A and B cross in
// the X-Z plane (Line2D_Intersect 2). FALSE for a segment of length 0, for a shared end point
// (A0 / B0, A0 / B1, B0 / A1, B1 / A1); collinear segments count as crossing when B0 lies in
// the x (else z) range of A. See BUG(GS-2451).
BOOL NavBuild_SegmentsCross(const Vector3* pA0, const Vector3* pA1, const Vector3* pB0,
                            const Vector3* pB1);
// sub_9B65B0 (__cdecl): the edge nIndex of pEdges crosses no edge of pOther and no other edge
// of pEdges (pEdges->at(nIndex): an index out of range throws out_of_range).
BOOL NavBuild_IsEdgeClear(const std::vector<SNavBuildRecord3C>* pEdges,
                          const std::vector<SNavBuildRecord3C>* pOther, size_t nIndex);
// sub_9B6840 (__cdecl, pPos in edx): both corners of pEdge moved to *pPos for the test (and
// restored): every edge of pEdgeIDs (indexes into pEdges) other than pEdge stays clear
// (NavBuild_IsEdgeClear).
BOOL NavBuild_CanCollapseEdge(std::vector<SNavBuildRecord3C>* pEdges,
                              std::vector<SNavBuildRecord3C>* pOther,
                              const std::vector<DWORD>* pEdgeIDs, SNavBuildRecord3C* pEdge,
                              const Vector3* pPos);
// sub_9B6990 (__cdecl): with the corners of pEdge moved to *pPos, no cell of pCellIDs that
// does not border pEdge turns over (the dot product of its old and new X-Z normals is not
// below 0). Asserts that every cell ID is inside pCells (line 1983).
BOOL NavBuild_CollapseKeepsOrientation(const std::vector<CRTNavCellTri>* pCells,
                                       const std::vector<DWORD>* pCellIDs,
                                       const SNavBuildRecord3C* pEdge, const Vector3* pPos);
// sub_9B6C80 (__cdecl): with the corner pOld moved to *pNew, every cell of pCellIDs that does
// not border pEdge keeps its minimum angles (NavTriangle::HasMinAngles). Asserts as above
// (line 2030).
BOOL NavBuild_MoveKeepsMinAngles(const std::vector<CRTNavCellTri>* pCells,
                                 const std::vector<DWORD>* pCellIDs,
                                 const SNavBuildRecord3C* pEdge, const Vector3* pOld,
                                 const Vector3* pNew);

// ---------------------------------------------------------------------------------------------
// CRTNavMeshObj (vftable 0xB43EBC, 6 slots, 0x9C bytes; constructor 0x9B2E10, destructor
// 0x9B2F20): the navigation mesh of an object (a building, a dungeon block), loaded by the map
// loader's object mesh cache; the instances come from g_poolNavMeshObj. The layout is complete
// from the constructor (the grid size and origin are not initialized there).

class CRTNavMeshObj : public CRTNavMesh
{
public:
    // CRTNavMeshObj::ctor (0x9B2E10, __stdcall): the vectors empty, the mesh type 2, +94 and
    // +98 0.
    CRTNavMeshObj();
    // CRTNavMeshObj::dtor (0x9B2F20; slot 0 0x9B2F00): the linked mesh cleared, the vertices,
    // the edges, the cells and the grid emptied, then the members and the base.
    virtual ~CRTNavMeshObj();                                                   // 0
    // sub_9B30B0 (mesh in edi, value pushed; CInstPool<"NVM002", CRTNavMeshObj, 1000, 1>::Alloc /
    // Free): nothing for a nonzero value; else the linked mesh is cleared, the vertices, the two
    // edge vectors, the cells, the grid and both event vectors are emptied (their storage stays),
    // +94 0 and the mesh type 2 again.
    void ResetForPool(int nValue);
    // CRTNavMeshObj::vf01 (0x9B4A90): the first cell whose triangle holds x / z sets pPos->y
    // (CRTNavCellTri::ProjectContains).
    virtual BOOL FindHeight(Vector3* pPos);                                     // 1
    // CRTNavMeshObj::vf02 (0x9B5A80): the move of a place over the cells (MoveAcrossCells),
    // or from another mesh onto this one (FindEdgeCross from pNew back to pCur). The flags of
    // the move; pNew gets the cell and the position reached.
    virtual DWORD ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                              SNavMoveContext* pCtx);                           // 2
    // nullsub_4 (0x9BF500, retn 4).
    virtual void ResolveCell(NavPlace* pPlace) {}                               // 3
    // ReturnConst_1_3 (0x5ECFD0, shared body): 1.
    virtual int Activate() { return 1; }                                        // 4

    // sub_9B5D10 (mesh in eax, retn 0xC): the cell whose triangle the segment pFrom -> pTo
    // crosses nearest to pFrom (*pOut the crossing); NULL when none (the start distance is
    // 1e38).
    CRTNavCellTri* FindNearestHit(Vector3* pOut, const Vector3* pFrom, const Vector3* pTo);
    // sub_9B4D30 (pFrom in eax; this, cell, pTo, flags, mode pushed; retn 0x14): the edge of
    // the grid cells between pFrom and pTo (100-unit cells from the grid origin, CLAMPed to the
    // grid) that the segment crosses nearest to pTo (edges with flag 0x10 are skipped). Without
    // one pCell. With one: an event of the edge (+38 bits 6 / 7) or of its first cell (+8B) is
    // dispatched (DispatchEdgeEvent; a result with 0x10000001 goes into *pdwFlags and gives
    // NULL); flag 0x80 marks the crossing (0x80, 0x100 for mesh flag 8; g_vNavObjEdgeHit gets
    // the point and its height), flag 0x20 sets 8; flag 0x01 with nMode 1 moves pTo past the
    // nearer corner (its direction * 0.01; flags 1) and gives pCell; otherwise flags 4, pTo
    // becomes the crossing stepped towards the first cell's centre and that cell is returned.
    CRTNavCellTri* FindEdgeCross(const Vector3* pFrom, CRTNavCellTri* pCell, Vector3* pTo,
                                 DWORD* pdwFlags, int nMode);
    // sub_9B4CD0 (this in ecx, kind in bl, nA in edi, nB in esi, index pushed; retn 4): the
    // event entry of the index (m_vecEvent, checked): kind bit 0 with nA < nB dispatches it as
    // an enter (1), kind bit 1 with nA > nB as a leave (0) (CRegionManagerBody::
    // DispatchZoneEvent, a tail jump); else 0.
    DWORD DispatchEdgeEvent(BYTE byIndex, BYTE byKind, int nA, int nB);    // 0x9B4CD0
    // sub_9B49E0 (mesh in eax): an edge of either edge vector has an event (byUsed).
    BOOL HasEdgeEvents();
    // sub_9B4A40 (mesh in eax): a cell has an event (+8B).
    BOOL HasCellEvents();
#ifdef SRO_CLIENT
    // Client-only members of the older source (no server copy, no caller in the client; names
    // ours from what they do).
    // sro_client 0x44A3A0 (__stdcall, mesh pushed): asserts that the region manager does not
    // register (line 569, IRegionManager slot 21), empties the event names and clears the event
    // bytes of both edge vectors (byUsed) and of the cells (+8B). eax 1.
    static BOOL __stdcall ClearEvents(CRTNavMeshObj* pMesh);
    // sro_client 0x44C7D0 (__stdcall, mesh pushed): the direction of every vertex from the outer
    // edges (m_avecEdge[0]): per edge the X-Z normal of the edge pointing away from the centre of
    // its cell, summed on both corners (asserts 1898 / 1899 that the corner indexes are in the
    // array); then each vertex gets the normalised mean (x, z) of its sums, (1, 0) without an
    // edge. FALSE (0) for a mesh without vertices, else 1.
    static BOOL __stdcall ComputeVertexDirections(CRTNavMeshObj* pMesh);
#endif
    // sub_9B43B0 (__fastcall mesh, header; archive and loader pushed): the mesh into the
    // archive: the header flags (HasEdgeEvents, HasCellEvents, event names), the vertices
    // (position, direction index of pLoader), the cells (three vertex indexes and +20, the
    // event byte with flag 2), both edge vectors (vertex indexes, the index +08 of both cells
    // (0xFFFF without cell 1; cell 0 must exist), the kind, the event byte with flag 1), the
    // event names with flag 4 (asserts that the region manager does not register:
    // IRegionManager slot 21), then the grid. 1.
    int Save(SNavObjFileHeader* pHeader, CJArchiveFm* pArchive, CMapLoader* pLoader);
    // sub_9BA770 (__fastcall mesh, file manager; path pushed): rewrites the mesh of the file:
    // the header and the first dwKeepSize bytes of the old file are kept, Save writes the mesh
    // behind them, then the header (with the new flags) again at the start. FALSE for no mesh
    // or when a file does not open.
    static BOOL SaveFile(CRTNavMeshObj* pMesh, IFileManager* pFileManager,
                         const char* pszPath);
    // sub_9B9EF0 (pC in ebx, pB in edi, pA in esi; the builder): the triangle is good: A and B
    // differ (compared twice), A and C differ, every edge is at least 0.01 long and every
    // corner angle (Vector3::Angle) is at least 0.0001745329 rad (a NaN passes). B and C are
    // not compared.
    static BOOL IsGoodTriangle(const Vector3* pC, const Vector3* pB, const Vector3* pA);
    // sub_9BA300 (__stdcall mesh): the mesh is consistent: every cell is a good triangle and no
    // other vertex lies on its plane within 5 units straight above / below the triangle; every
    // edge is unique (IsEdgeUnique); every cell has its three side values; and there are
    // cells, edges and vertices.
    BOOL Validate();
    // sub_9B6DE0 (__stdcall mesh): one pass of the edge collapse of the builder. Every inner
    // vertex (no outline edge, only free inner edges and free cells) merges with its nearest
    // inner neighbour when the collapse of the edge between them to its middle keeps the cells
    // turned the same way and their angles and crosses no edge; then the vertices, the inner
    // edges and the cells are rebuilt and the edges relinked to the cells. The number of
    // vertices removed (0: none, the mesh is left as it is). The binary's phases are the
    // Collapse* helpers below.
    int CollapseEdges();
    // Phase 1 (assert lines 2097 .. 2157): mapVFindID / mapVLinks of the vertices, the edge IDs
    // of both edge vectors into the links (mapEdgeID for the inner edges), the cell IDs
    // (mapCellID).
    void CollapseLinkVertices(SNavCollapseState* pState);
    // Phase 2 (assert lines 2179 .. 2339): the movable vertices into mapMerge (-1), then per
    // movable vertex the partner over its shortest collapsible inner edge; both move to the
    // middle.
    void CollapsePickMerges(SNavCollapseState* pState);
    // Phase 3 (assert line 2370): VNewMapsV and the new vertex array (a merged vertex takes the
    // index of its partner with the lower index). The vertices removed; with 0 m_vecVertex is
    // not touched.
    int CollapseRebuildVertices(SNavCollapseState* pState);
    // Phase 4 (assert lines 2414 .. 2418): the edges onto the new vertices; the inner edges
    // rebuilt without the collapsed and the doubled ones (pEdgeIdDatas: one per old inner edge).
    void CollapseRebuildEdges(SNavCollapseState* pState,
                              std::vector<SNavEdgeIdData>* pEdgeIdDatas);
    // Phase 5 (assert lines 2520 .. 2562): the cells onto the new vertices and edges; the cells
    // rebuilt without the degenerate ones.
    void CollapseRebuildCells(SNavCollapseState* pState,
                              const std::vector<SNavEdgeIdData>* pEdgeIdDatas);
    // Phase 6 (assert lines 2681 .. 2703): the cell indexes (+08), the cells of every edge again,
    // and the checks of the linked cell counts (outline 1, inner 2).
    void CollapseRelinkCells();
    // sub_9B62C0 (mesh in ebx): Validate, CollapseEdges until it finds nothing (at most 999
    // passes), Validate again; the edges collapsed, -1 when a check or a pass fails.
    int Simplify();
    // sub_9BA0E0 (__cdecl mesh, vector, index; edge in ecx; the builder, chunk 106): FALSE when
    // an edge of m_avecEdge other than the one at (nVector, nIndex) has the same two corners as
    // pEdge, in either direction (each squared distance, stored as float, below 0.0001); else
    // TRUE. The elements are read through at() (out_of_range for a bad iterator).
    BOOL IsEdgeUnique(const SNavBuildRecord3C* pEdge, int nVector, int nIndex);

    // sub_9B36A0 (archive in ebx; mesh, loader, flags pushed; CMapLoader::LoadBmsMesh): the
    // mesh behind the header (the reverse of Save): the flags into +98, the vertices (position
    // and direction index of pLoader), the cells (Init with this mesh and their index; the
    // event byte with flag 2), both edge vectors (each edge a side of its cells; the event byte
    // with flag 1), the event names with flag 4 (registered as object infos; while the region
    // manager registers (slot 21) only the infos are kept), then the grid. +94 is set for one
    // event named "event" / "EVENT" on a mesh of two cells. 1.
    BOOL Load(CJArchiveFm* pArchive, CMapLoader* pLoader, DWORD dwFlags);
    // sub_9B4C50 (position in eax, mesh pushed): a cell holds x / z of the position.
    BOOL ContainsPoint(const Vector3* pPos);
    // sub_9B4B00 (position in eax, mesh pushed; retn 4): the cell holding x / z whose height is
    // nearest to pPos->y; *pPos becomes the position on it and the cell's event is dispatched
    // (enter / leave with -1 and the cell index). NULL when no cell holds it.
    CRTNavCellTri* FindCell(Vector3* pPos);
    // sub_9B5800 (mesh in eax, edge index in ecx, position in ebx): the cell of the outline
    // edge nEdge with the position pulled onto it (the side crossed by the line from the
    // cell's centre, then towards the centre) and its y on the triangle.
    CRTNavCellTri* EnterByEdge(size_t nEdge, Vector3* pPos);
    // sub_9B5C10 (matrix in eax, mesh in ecx, box pushed): the bounding box of the vertices,
    // through pMatrix when it is not NULL.
    void GetBoundingBox(const Matrix44* pMatrix, NavBox* pBox);
    // sub_9B5380 (__thiscall, retn 0x1C; recursive): the move pFrom -> *pTo from pCell over
    // the cell sides (pSkip is the side it came over). A crossing takes one of pCtx->nLimit
    // (none left: flag 0x20) and sets pCtx->pHitEdge; the events of the edge and the cells are
    // dispatched (a result with 0x10000001 stops the move); edge kind 0x80 marks the crossing
    // (g_vNavObjEdgeHit; 0x100 for mesh flag 8), 0x20 sets 8; kind 4 is passable (flag 1 when
    // the edge is one-way against the move, else on into the next cell); kind 8 sets 2 and the
    // edge index into pCtx->dw00; nMode with kind 0x12 sets 1; otherwise a wall (0x10: *pTo
    // past the nearer corner, NULL). The cell where the move ends.
    // sub_9B5E40 (point in eax; out, edges pushed; CRegionManagerBody::Slot28): *pOut becomes
    // the foot of the perpendicular from the point (X-Z) on the nearest edge it lies beside
    // (its y from the edge's cell, CRTNavCellTri::CalcHeight), else the nearest corner of the
    // edges; 0 / 0 / 0 and FALSE without edges.
    static BOOL ProjectOnEdges(const Vector3* pPoint, Vector3* pOut,
                               std::vector<SNavBuildRecord3C>* pEdges);
    CRTNavCellTri* MoveAcrossCells(CRTNavCellTri* pCell, const Point2D* pFrom, Point2D* pTo,
                                   DWORD* pdwFlags, int nMode, SNavMoveContext* pCtx,
                                   SNavBuildRecord3C* pSkip);

public:
    std::vector<SNavObjVertex>  m_vecVertex;        // +14
    // +24: an array of two edge vectors (the constructor's eh vector iterator; IsEdgeUnique
    // walks both).
    std::vector<SNavBuildRecord3C> m_avecEdge[2];   // +24
    std::vector<CRTNavCellTri>  m_vecCell;          // +44
    SNavObjGrid                 m_Grid;             // +54
    // +74: the event names by index (the index of an edge's / cell's event, bits 0 .. 5);
    // +84: the event entries by index (DispatchEdgeEvent, CRTNavMeshTerrain::Activate).
    std::vector<std::string>    m_vecEventName;     // +74
    std::vector<SNavCallBack2*> m_vecEvent;         // +84
    BYTE                        m_by94;             // +94
    BYTE                        m_ab95[0x03];       // +95
    DWORD                       m_dwFlags98;        // +98 bit 3: FindEdgeCross flag 0x100
};

C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_avecEdge) == 0x24);
C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_vecCell) == 0x44);
C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_Grid) == 0x54);
C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_vecEventName) == 0x74);
C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_vecEvent) == 0x84);
C_ASSERT(FIELD_OFFSET(CRTNavMeshObj, m_dwFlags98) == 0x98);
C_ASSERT(sizeof(CRTNavMeshObj) == 0x9C);

// 0xD67E50 ("NVM002", 1000 items per block; static constructor 0x9AC5C0, MapLoader.cpp).
extern CInstPool<0x4E564D3030320000ui64, CRTNavMeshObj, 1000, 1> g_poolNavMeshObj;

// 0xD67DDC: the crossing point of FindEdgeCross (x and z; y from the first cell's plane); also
// read by CRTNavMeshObj::vf02 (chunk 123).
extern Vector3 g_vNavObjEdgeHit;
