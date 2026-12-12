#include "NavMesh_new/RTNavCellTri.h"

#include <math.h>

#include "NavMesh_new/RegionID.h"               // NavPlace
#include "NavMesh_new/RTNavMeshDungeon.h"       // _SDunBlock, CRTNavMeshDungeon
#include "NavMesh_new/RTNavMeshTerrain.h"       // SNavMeshInst
#include "NavMesh_new/RTNavMeshObj.h"           // SNavBuildRecord3C (NavEdgeLine)

// RTNavCellTri.cpp (0x9BD100 .. 0x9C0860): CRTNavCellTri.

// 0x9BF6F0. The stores follow the order of the binary.
CRTNavCellTri::CRTNavCellTri()
{
    m_f1C = 0.0f;
    m_f18 = 0.0f;
    m_apVertex[2] = NULL;
    m_fSlope = 0.0f;
    m_apVertex[1] = NULL;
    m_apVertex[0] = NULL;
    m_dw24 = 0;
    m_adw28[2] = 0;
    m_adw28[1] = 0;
    m_adw28[0] = 0;
    m_bTriangleValid = 0;
    m_bPlaneValid = 0;
    m_bSlopeValid = 0;
    m_by8B = 0;
}

// CRTNavCellTri::dtor (0x9C0180)
CRTNavCellTri::~CRTNavCellTri()
{
}

// sub_9C0380
NavTriangle* CRTNavCellTri::GetTriangle()
{
    if (!m_bTriangleValid)
    {
        m_Triangle.SetCorners(m_apVertex[0], m_apVertex[1], m_apVertex[2]);
        m_bTriangleValid = 1;
    }
    return &m_Triangle;
}

// sub_9C03B0
Plane* CRTNavCellTri::GetPlane()
{
    if (!m_bPlaneValid)
    {
        Plane::FromPoints(&m_Plane, m_apVertex[0], m_apVertex[1], m_apVertex[2]);
        m_bPlaneValid = 1;
    }
    return &m_Plane;
}

// CRTNavCellTri::vf01 (0x9C03E0). The dot product with (0, 1, 0) is computed in full; the
// intermediate values are floats as in the binary (1.57 is a double, 0xB45E20). A NaN slope
// becomes 1.
float CRTNavCellTri::GetSlope()
{
    if (!m_bSlopeValid)
    {
        Plane plane = *GetPlane();
        float fDot = plane.a * 0.0f + plane.b + 0.0f * plane.c;
        float fAngle = (float)acos((double)fDot);
        float fSlope = (float)(1.0 - fAngle / 1.57);
        m_fSlope = fSlope;
        if (0.0f > fSlope)
            fSlope = 0.0f;
        else if (!(1.0f > fSlope))
            fSlope = 1.0f;
        m_bSlopeValid = 1;
        m_fSlope = fSlope;
    }
    return m_fSlope;
}

// CRTNavCellTri::vf04 (0x9C04C0). Only the rotation rows 0 .. 2 of the matrix are used; the
// products are summed in the order of the binary.
Vector3* CRTNavCellTri::GetWorldNormal(const NavPlace* pPlace)
{
    if (!m_bTriangleValid)
        GetTriangle();
    static Vector3 s_vNormal;                   // 0xD6CB38 (guard bit 0 of 0xD6CB44)
    const Vector3& n = m_Triangle.normal;
    float x;
    float y;
    float z;
    if (pPlace->region.IsDungeon())
    {
        const Matrix44& m = ((_SDunBlock*)pPlace->dw04)->m_matWorld;
        x = m._21 * n.y + n.x * m._11 + m._31 * n.z;
        y = m._12 * n.x + m._22 * n.y + m._32 * n.z;
        z = n.x * m._13 + m._23 * n.y + m._33 * n.z;
    }
    else
    {
        const Matrix44& m = ((SNavMeshInst*)pPlace->dw04)->m_matWorld;
        x = m._21 * n.y + m._11 * n.x + m._31 * n.z;
        y = m._22 * n.y + m._12 * n.x + m._32 * n.z;
        z = m._23 * n.y + m._13 * n.x + m._33 * n.z;
    }
    s_vNormal.x = x;
    s_vNormal.y = y;
    s_vNormal.z = z;
    return &s_vNormal;
}

// CRTNavCellTri::vf05 (0x9C05F0): the DWORD at the start of the argument. Its only caller
// (AI::CTactics, the path in a dungeon) passes the place's +4, the dungeon block: its index.
DWORD CRTNavCellTri::GetPlaceCell(const NavPlace* pPlace)
{
    return *(const DWORD*)pPlace;
}

// CRTNavCellTri::vf06 (0x9C0600; client slot 8 0x45E020)
DWORD CRTNavCellTri::GetDungeonCellIndex(const NavPlace* pPlace)
{
#ifdef SRO_CLIENT
    return ((_SDunBlock*)pPlace->dw04)->m_dwIndex;
#else
    CRTNavMeshDungeon* pMesh =
        static_cast<CRTNavMeshDungeon*>(((_SDunBlock*)pPlace->dw04)->m_pOwnerMesh);
    return pMesh->FindCellIndex(pPlace);
#endif
}

// CRTNavCellTri::vf09 (0x9BF530)
WORD* CRTNavCellTri::Slot09(WORD* pOut)
{
    *pOut = 0xFFFF;
    return pOut;
}

// ---------------------------------------------------------------------------------------------
// Chunk 69: the cell and edge helpers of the object mesh search

// sub_9C00C0
Line2D* SNavBuildRecord3C::GetLine()
{
    if (!by18)
    {
        const Vector3* pV0 = apVertex[0];
        const Vector3* pV1 = apVertex[1];
        m_Line.bNormal = false;
        m_Line.line.p0.x = pV0->x;
        m_Line.line.p0.z = pV0->z;
        m_Line.line.p1.x = pV1->x;
        m_Line.line.p1.z = pV1->z;
        by18 = 1;
    }
    return &m_Line.line;
}

// sub_9C0130
CRTNavCellTri* SNavBuildRecord3C::GetCell(int nIndex) const
{
    if (!nIndex)
        return apCell[0];
    if (nIndex == 1)
        return apCell[1];
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// Chunk 79: the cell setters of the mesh builder

// sub_9C0150
int SNavBuildRecord3C::GetCellCount() const
{
    if (apCell[0])
        return apCell[1] ? 2 : 1;
    return apCell[1] ? 1 : 0;
}

// sub_9C01D0. The stores follow the order of the binary; the sums stay on the x87 stack.
CRTNavCellTri* CRTNavCellTri::Init(Vector3* pV0, Vector3* pV1, Vector3* pV2, DWORD_PTR dw04,
                                   DWORD dw08, WORD w20)
{
    m_dw08 = dw08;
    m_dw04 = dw04;
    m_apVertex[2] = pV2;
    m_apVertex[0] = pV0;
    m_apVertex[1] = pV1;
    m_f18 = (float)(((double)pV0->x + pV1->x + pV2->x) / 3.0);
    m_w20 = w20;
    m_by8B = 0;
    m_f1C = (float)(((double)pV0->z + pV1->z + pV2->z) / 3.0);
    return this;
}

// sub_9C0220
CRTNavCellTri* CRTNavCellTri::SetVertices(Vector3* pV0, Vector3* pV1, Vector3* pV2)
{
    m_apVertex[0] = pV0;
    m_apVertex[1] = pV1;
    m_apVertex[2] = pV2;
    m_f18 = (float)(((double)pV0->x + pV1->x + pV2->x) / 3.0);
    m_f1C = (float)(((double)pV0->z + pV1->z + pV2->z) / 3.0);
    return this;
}

// sub_9C0250
CRTNavCellTri* CRTNavCellTri::SetSides(DWORD_PTR dwSide0, DWORD_PTR dwSide1, DWORD_PTR dwSide2)
{
    m_adw28[0] = dwSide0;
    m_adw28[1] = dwSide1;
    m_adw28[2] = dwSide2;
    return this;
}

// sub_9C0300
CRTNavCellTri* CRTNavCellTri::AddSide(DWORD_PTR dwSide)
{
    // At most three values (the binary tests <= 3 and writes a fourth one past the side values
    // into the cached triangle, +34).
    if ((int)m_dw24 < 3 && dwSide)
    {
        ((DWORD_PTR*)m_adw28)[m_dw24] = dwSide;
        ++m_dw24;
    }
    return this;
}

// sub_9C0270. The length is compared as a double with 0.2f.
int CRTNavCellTri::StepToCenter(Point2D* pPoint) const
{
    Point2D dir;
    dir.x = m_f18 - pPoint->x;
    dir.z = m_f1C - pPoint->z;
    double dLength = sqrt((double)(dir.x * dir.x + dir.z * dir.z));
    if (dLength > (double)0.2f)
    {
        NavEdgeLine::Normalize(&dir);
        dir.x = dir.x * 0.2f;
        dir.z = 0.2f * dir.z;
    }
    pPoint->x = pPoint->x + dir.x;
    pPoint->z = pPoint->z + dir.z;
    return 1;
}

// sub_9C0350
void CRTNavCellTri::CalcHeight(Vector3* pPos)
{
    float fY = 0.0f;
    const Plane* pPlane = GetPlane();
    if (0.0f != pPlane->b)
        fY = -((pPlane->c * pPos->z + pPlane->a * pPos->x + pPlane->d) / pPlane->b);
    pPos->y = fY;
}

// sub_9C0070
void SNavBuildRecord3C::Set(Vector3* pVertex0, DWORD_PTR dw14Value, Vector3* pVertex1,
                            CRTNavCellTri* pCell0, CRTNavCellTri* pCell1, BYTE byKindValue)
{
    dw14 = dw14Value;
    apVertex[0] = pVertex0;
    apVertex[1] = pVertex1;
    apCell[0] = pCell0;
    apCell[1] = pCell1;
    byKind = byKindValue;
    by18 = 0;
    byUsed = 0;
}

// sub_9C00A0
void SNavBuildRecord3C::SetVertices(Vector3* pVertex0, Vector3* pVertex1)
{
    apVertex[0] = pVertex0;
    apVertex[1] = pVertex1;
    by18 = 0;
}

// sub_9C00B0
void SNavBuildRecord3C::SetCells(CRTNavCellTri* pCell0, CRTNavCellTri* pCell1)
{
    apCell[0] = pCell0;
    apCell[1] = pCell1;
}

// sub_9BFC40 (the point in ecx, the box in edx)
void NavBox::Extend(const Vector3* pPoint)
{
    if (pPoint->x < (double)vMin.x)
        vMin.x = pPoint->x;
    if (pPoint->y < (double)vMin.y)
        vMin.y = pPoint->y;
    if (pPoint->z < (double)vMin.z)
        vMin.z = pPoint->z;
    if (pPoint->x > (double)vMax.x)
        vMax.x = pPoint->x;
    if (pPoint->y > (double)vMax.y)
        vMax.y = pPoint->y;
    if (pPoint->z > (double)vMax.z)
        vMax.z = pPoint->z;
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the triangle test and the other cell of an edge

// sub_9C0330 (cell in esi, position pushed): ProjectContains of the triangle; eax: the bool
// zero-extended.
BOOL CRTNavCellTri::ProjectContains(Vector3* pPos)
{
    return (BYTE)GetTriangle()->ProjectContains(pPos);
}

// sub_9C04B0 (__thiscall): the cell on the other side of the edge (cell 1 when pCell is cell 0,
// else cell 0).
CRTNavCellTri* SNavBuildRecord3C::GetOtherCell(CRTNavCellTri* pCell) const
{
    if (apCell[0] == pCell)
        return apCell[1];
    return apCell[0];
}

// In the binary linked in the RTNavCellTri.cpp range (0x9C0050).
SNavBuildRecord3C::SNavBuildRecord3C()
{
    m_Line.bNormal = false;
    dw14 = 0;
    apVertex[0] = NULL;
    apVertex[1] = NULL;
    apCell[0] = NULL;
    apCell[1] = NULL;
    byUsed = 0;
}

// In the binary linked in the RTNavCellTri.cpp range (0x9C0110).
Vector3* SNavBuildRecord3C::GetVertex(int nIndex) const
{
    if (!nIndex)
        return apVertex[0];
    if (nIndex == 1)
        return apVertex[1];
    return NULL;
}
