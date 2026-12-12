#pragma once

#include <winsock2.h>
#include <windows.h>

#include <vector>

#include "EngineCommon/EngineMath.h"         // Vector3, Point2D, Line2D

class CRTNavEdge;
struct NavPlace;            // NavMesh_new/RegionID.h
struct SNavMeshInst;     // NavMesh_new/RTNavMeshTerrain.h
class CJArchiveFm;          // GFXFileManager/JArchiveFm.h

// RTNavCell.h: the cells of the server's navigation mesh. CRTNavCell (vftable 0xB43750, 9 slots)
// is the base of CRTNavCellTri (vftable 0xB43ED8) and CRTNavCellQuad (vftable 0xB4365C, slots 5
// and 6 inherited). Layout from the CRTNavCellTri ctors (0x9BDD20 copies +04 / +08 of the
// base). Most slots are bodies shared with unrelated classes (identical-code folding); their
// signatures follow the bodies; the real names come with the chunk of the derived classes.

class CRTNavCell
{
public:
    // Obj::GetField_0x2 (0x404050): DWORD +08.
    virtual DWORD GetMember08();                                            // 0
    // sub_9A7330: fld1 (1.0f). The slope of the cell (1 flat; CRTNavCellTri::GetSlope).
    virtual float GetSlope();                                               // 1
    // ReturnConst_1 (0x455EB0): mov al, 1.
    virtual bool Slot02();                                                  // 2
    // ReturnConst_0_4 (0x537ED0, retn 4): 0. The tile value of the position on the mesh
    // (CRTNavCellQuad: CRTNavMeshTerrain::GetTileValue).
    virtual DWORD GetTileValue(const Vector3* pPos);                        // 3
    // Slots 4 .. 6 take the place on the mesh (CRTNavCellTri::GetWorldNormal / GetPlaceCell /
    // GetDungeonCellIndex). Slot 4 is ReturnConst_0_4 too (NULL).
    virtual Vector3* GetWorldNormal(const NavPlace* pPlace);                // 4
    // CRTNavCell::vf05 (0x9C1450, retn 4): -1. One body for slots 5 and 6.
    virtual DWORD GetPlaceCell(const NavPlace* pPlace);                     // 5
#ifndef SRO_CLIENT
    virtual DWORD GetDungeonCellIndex(const NavPlace* pPlace);              // 6
#endif
    // ReturnConst_0_2 (0x4C5D50): xor al, al. The slot returns al only (CRTNavCellQuad: 2).
    virtual BYTE Slot07();                                                  // 7 (client 6)
    // CRTNavCell::scalar_deleting_dtor (0x9A73C0, the body of CTrigger's).
    virtual ~CRTNavCell() {}                                                // 8 (client 7)
#ifdef SRO_CLIENT
    // The client's older source declares GetDungeonCellIndex after the destructor (sro_client
    // vftable 0xE14FB8: slot 6 Slot07 0x40ECE0, 7 the scalar deleting dtor 0x40ECF0, 8 this slot
    // 0x40ED10 "or eax, -1; retn 4"; the same order in CRTNavCellQuad 0xE14E18 / CRTNavCellTri
    // 0xE16F70).
    virtual DWORD GetDungeonCellIndex(const NavPlace* pPlace);              // client 8
#endif

public:
    DWORD_PTR   m_dw04;     // +04
    DWORD   m_dw08;     // +08
};

C_ASSERT(sizeof(CRTNavCell) == 0x0C);

// CRTNavCellQuad (vftable 0xB4365C, 11 slots, 0x78 bytes; ctor 0x9A2650, copy ctor 0x9A55E0,
// dtor 0x9C0FD0): a cell of the terrain mesh (the cell vector of CRTNavMeshTerrain +0x48;
// sub_9A3130 destroys the elements through slot 8): an axis-aligned rectangle of the region
// (x / z), the object instances lying over it and the edges of its four sides. The
// constructors and the destructor are the implicit ones (the vectors only).
class CRTNavCellQuad : public CRTNavCell
{
public:
    enum { SIDE_COUNT = 4 };

    // CRTNavCellQuad::vf03 (0x9C1410): the tile value of the position (the terrain m_dw04).
    virtual DWORD GetTileValue(const Vector3* pPos);                        // 3
    // CRTNavCellQuad::vf04 (0x9C1430): the terrain normal at the place
    // (CRTNavMeshTerrain::GetTerrainNormal).
    virtual Vector3* GetWorldNormal(const NavPlace* pPlace);                // 4
    // 0x9A7320 (IDA's ReturnConst_2_2, RTNavEdgeGlobal.cpp; one folded body with
    // CBattleArenaInfo::GetWinner): al 2.
    virtual BYTE Slot07();                                                  // 7
    // CRTNavCellQuad::vf08 (0x9A2730, the scalar deleting destructor of 0x9C0FD0).
    virtual ~CRTNavCellQuad() {}                                            // 8
    // CRTNavCellQuad::vf09 (0x9C10E0, retn 0x10): the segment against the edges of the four
    // sides: an edge the segment crosses (the ends on both sides, Line2D_Intersect 2 or 3 into
    // *pCross) gives the cell on its other side (*ppNextCell), the edge (*ppEdge) and 2. Else
    // TRUE when the segment lies in the rectangle for every edge (counted against
    // m_dwEdgeCount), FALSE otherwise.
    virtual int CrossEdge(const Line2D* pLine, CRTNavCellQuad** ppNextCell,
                          CRTNavEdge** ppEdge, Point2D* pCross);            // 9
    // CRTNavCellQuad::vf10 (0x9C1210, retn 4): the rectangle (two points), its centre, then a
    // BYTE count and as many WORD indexes of the terrain's object instances (checked indexes).
    virtual void Load(CJArchiveFm* pArchive);                               // 10

    // sub_9C1350 (__stdcall cell): the edges that are not internal (CRTNavEdge slot 6) leave
    // the side vectors. Returns 4 (the side counter).
    int RemoveNonInternalEdges();                                           // 0x9C1350
    // sub_9C1460 (segment in ecx, cell in edx): both ends of the segment lie in the rectangle
    // (x0 <= x < x1, z0 <= z < z1).
    BOOL ContainsLine(const Line2D* pLine) const;                           // 0x9C1460
    // sub_9C14B0 (point in ecx, cell in edx): the point lies in the rectangle.
    BOOL ContainsPoint(const Point2D* pPoint) const;                        // 0x9C14B0
    // sub_9C1050 (cell in eax, point in edi; CRTNavMeshTerrain::ResolveMove): the point moves
    // towards the centre of the cell by at most 0.2 (the direction normalised and scaled when
    // the centre is farther). eax 1.
    BOOL StepTowardCenter(Point2D* pPoint) const;                           // 0x9C1050

public:
    std::vector<SNavMeshInst*> m_vecObject;  // +0C the object instances over the cell (Load)
    // The number of edges linked to the cell (CRTNavEdgeInternal / CRTNavEdgeGlobal::LinkCells).
    DWORD   m_dwEdgeCount;  // +1C
    float   m_fCenterX;     // +20
    float   m_fCenterZ;     // +24
    Point2D m_ptMin;        // +28 x0, z0
    Point2D m_ptMax;        // +30 x1, z1
    // The edges of each side of the cell (LinkCells appends the edge to the side its byte
    // +0x31 / +0x32 names; sub_9C0BE0 is the push_back).
    std::vector<CRTNavEdge*> m_avecEdge[SIDE_COUNT];   // +38
};

C_ASSERT(FIELD_OFFSET(CRTNavCellQuad, m_dwEdgeCount) == 0x1C);
C_ASSERT(FIELD_OFFSET(CRTNavCellQuad, m_ptMin) == 0x28);
C_ASSERT(FIELD_OFFSET(CRTNavCellQuad, m_avecEdge) == 0x38);

C_ASSERT(sizeof(CRTNavCellQuad) == 0x78);
