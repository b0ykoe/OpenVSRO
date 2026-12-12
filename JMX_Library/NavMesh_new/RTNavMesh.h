#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>

struct NavPlace;                // NavMesh_new/RegionID.h
struct SNavMoveContext;
struct Vector3;                 // EngineCommon/EngineMath.h

// RTNavMesh.h: CRTNavMesh (vftable 0xB43F04, 6 slots), the abstract base of the server's
// navigation meshes (CRTNavMeshTerrain 0xB4368C, CRTNavMeshObj 0xB43EBC; CRTNavMeshDungeon
// 0xB43594 has the same six slots). Slots 1 .. 4 are pure in the base, slot 5 returns 0. The
// region manager (RegionManagerBody.h) calls slots 2 .. 5; the members and names come with the
// chunks of the derived classes (chunks 48 / 49 / 92).

class CRTNavMesh
{
public:
    // sub_9C09D0 (mesh in eax): +04 0, +08 0xFFFF, +0C 0 (+0A and +10 are left as they are).
    CRTNavMesh();
    // CRTNavMesh::scalar_deleting_dtor (0x9C09F0).
    virtual ~CRTNavMesh() {}                                                    // 0
    // The height of the mesh at x / z of the position into its y (CRTNavMeshTerrain 0x9A1150);
    // retn 4 in the derived classes (CRTNavMeshDungeon returns 0).
    virtual BOOL FindHeight(Vector3* pPos) = 0;                                 // 1
    // The move of a place from pCur to pNew inside this mesh (the flags of
    // CRegionManagerBody::ResolveMove); pCtx is the move context of the region manager.
    virtual DWORD ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                              SNavMoveContext* pCtx) = 0;                       // 2
    // The cell of the place (DWORD +0 of the place; 0 when none).
    virtual void ResolveCell(NavPlace* pPlace) = 0;                           // 3
    // Called for every loaded mesh by CRegionManagerBody::ActivateMeshes.
    virtual int Activate() = 0;                                                 // 4
    // ReturnConst_0_5 (0x559000, retn 8): 0.
    virtual int QueryMove(SNavMoveContext* pCtx, INT_PTR nArg) { return 0; }        // 5

    // sub_9C0860 (pEdgeA in edi, pEdgeB in esi; RTNavMesh.cpp): the two edges (two end points
    // each) are the same within 5 units, in either direction.
    static BOOL IsSameEdge(const Vector3* pEdgeA, const Vector3* pEdgeB);

public:
    // +04: the mesh that resolves the moves of this one (CRegionManagerBody::ResolveMove).
    CRTNavMesh* m_pLinkedMesh;
    // +08: the region ID of a terrain mesh (RegisterInstanceZone); 0xFFFF from the constructor.
    WORD        m_w08;          // +08
    WORD        m_w0A;          // +0A
    int         m_nType;        // +0C 1 terrain, 2 object, 3 dungeon (set by the derived class)
    // +10: the key of the object mesh cache the mesh was acquired under (a dungeon mesh,
    // CMapLoader::AcquireDungeonMesh).
    const std::string* m_pstrName;
};

C_ASSERT(sizeof(CRTNavMesh) == 0x14);
