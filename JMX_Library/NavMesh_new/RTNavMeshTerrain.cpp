#include "NavMesh_new/RTNavMeshTerrain.h"

#include <math.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "GFXFileManager/JArchiveFm.h"
#include "NavMesh_new/RegionID.h"
#include "NavMesh_new/RTNavMeshDungeon.h"       // _SDunBlock
#include "NavMesh_new/MapLoader.h"             // CMapLoader::GetInstance (ResetForPool)
#include "NavMesh_new/RegionManagerBody.h"     // RegisterInstanceZone (Activate)
#include "NavMesh_new/RTNavMeshObj.h"

// RTNavMeshTerrain.cpp: the members of CRTNavMeshTerrain (slot 2 and its helpers at the end).

// The client build has the old source path of the navmesh folder (its assert texts).
#ifdef SRO_CLIENT
static const char s_szRTNavMeshTerrainFile[] =
    "D:\\vss-od\\JMX_Library\\navmesh\\RTNavMeshTerrain.cpp";
#else
static const char s_szRTNavMeshTerrainFile[] =
    "D:\\WORK2005\\Source\\JMX_Library\\NavMesh_new\\RTNavMeshTerrain.cpp";
#endif

// The side of a region (dbl_B45AD0) and of a tile (dbl_B45AC8 20.0, dbl_B45AD8 -20.0).
static const double NAVTERRAIN_REGION_SIZE = 1920.0;
static const double NAVTERRAIN_TILE_SIZE = 20.0;

BOOL CRTNavMeshTerrain::FindNearestObjectHit(const Vector3* pTo, const Vector3* pFrom,
                                             NavPlace* pOut, float* pfDist)
{
    BOOL bResult = FALSE;
    for (std::vector<SNavMeshInst*>::iterator it = m_vecObject.begin();
         it != m_vecObject.end(); ++it)
    {
        SNavMeshInst* pInst = *it;
        const Matrix44& matInv = pInst->m_matInvWorld;
        CRTNavMesh* pMesh = pInst->m_pMesh;
        if (pMesh->m_nType == 3)
            pMesh = pInst->m_pBlock->m_pNMO;
        Vector3 vFrom;
        vFrom.x = matInv._21 * pFrom->y + pFrom->x * matInv._11 + matInv._31 * pFrom->z
                + matInv._41;
        vFrom.y = matInv._22 * pFrom->y + matInv._12 * pFrom->x + matInv._32 * pFrom->z
                + matInv._42;
        vFrom.z = matInv._23 * pFrom->y + matInv._13 * pFrom->x + matInv._33 * pFrom->z
                + matInv._43;
        Vector3 vTo;
        vTo.x = matInv._21 * pTo->y + matInv._11 * pTo->x + matInv._31 * pTo->z + matInv._41;
        vTo.y = matInv._22 * pTo->y + matInv._12 * pTo->x + matInv._32 * pTo->z + matInv._42;
        vTo.z = matInv._23 * pTo->y + matInv._13 * pTo->x + matInv._33 * pTo->z + matInv._43;
        Vector3 vHit;
        CRTNavCellTri* pCell =
            static_cast<CRTNavMeshObj*>(pMesh)->FindNearestHit(&vHit, &vFrom, &vTo);
        if (!pCell)
            continue;
        // Back into region coordinates by m_matWorld.
        const Matrix44& mat = pInst->m_matWorld;
        Vector3 vWorld;
        vWorld.x = mat._31 * vHit.z + mat._11 * vHit.x + mat._21 * vHit.y + mat._41;
        vWorld.y = mat._22 * vHit.y + mat._12 * vHit.x + mat._32 * vHit.z + mat._42;
        vWorld.z = vHit.x * mat._13 + vHit.y * mat._23 + vHit.z * mat._33 + mat._43;
        float fDX = pFrom->x - vWorld.x;
        float fDY = pFrom->y - vWorld.y;
        float fDZ = pFrom->z - vWorld.z;
        float fDistSq = fDY * fDY + fDX * fDX + fDZ * fDZ;
        float fDist = (float)sqrt(fDistSq);
        if (fDist < *pfDist)
        {
            *pfDist = fDist;
            pOut->pos = vWorld;
            pOut->dw00 = (DWORD_PTR)pCell;
            bResult = TRUE;
        }
    }
    return bResult;
}

BOOL CRTNavMeshTerrain::FindHeight(Vector3* pPos)
{
    int nX = (int)(pPos->x / 20.0);
    int nZ = (int)(pPos->z / 20.0);
    int nIndex = nX + HEIGHT_COUNT * nZ;
    float fU = (float)((pPos->x - (double)nX * 20.0) / 20.0);
    float fV = (float)((pPos->z - (double)nZ * 20.0) / 20.0);
    float fH00 = m_afHeight[nIndex];
    float fH01 = m_afHeight[nIndex + HEIGHT_COUNT];
    float fH11 = m_afHeight[nIndex + HEIGHT_COUNT + 1];
    float fH10 = m_afHeight[nIndex + 1];
    double dU = fU;
    double dV = fV;
    double dA;
    double dB;
    if (nX % 2 == nZ % 2)
    {
        if (dV < dU)
        {
            dA = (1.0 - dU) * (fH00 - fH10);
            dB = dV * (fH11 - fH10) + fH10;
        }
        else
        {
            dB = dV * (fH01 - fH00) + fH00;
            dA = dU * (fH11 - fH01);
        }
    }
    else if (1.0 - dV < dU)
    {
        dA = (1.0 - dU) * (fH01 - fH11) + fH10;
        dB = dV * (fH11 - fH10);
    }
    else
    {
        dA = (1.0 - dU) * (fH00 - fH10);
        dB = dV * (fH01 - fH00) + fH10;
    }
    pPos->y = (float)(dA + dB);
    int nBlock = BLOCK_COUNT * (nZ / 16) + nX / 16;
    if ((m_abBlockFlag[nBlock] & 2) == 0)
        return 1;
    float fBlockHeight = m_afBlockHeight[nBlock];
    if (fBlockHeight > (double)pPos->y)
        pPos->y = fBlockHeight;
    return 1;
}

void* CRTNavMeshTerrain::LinkEdges(int nKind)
{
    if (nKind == 1)
    {
        for (std::vector<CRTNavEdgeInternal>::iterator it = m_vecEdgeInternal.begin();
             it != m_vecEdgeInternal.end(); ++it)
        {
            it->LinkCells();
        }
        return &m_vecEdgeInternal;
    }
    if (nKind == 0)
    {
        for (std::vector<CRTNavEdgeGlobal>::iterator it = m_vecEdgeGlobal.begin();
             it != m_vecEdgeGlobal.end(); ++it)
        {
            it->LinkCells();
        }
        return &m_vecEdgeGlobal;
    }
    return this;
}

DWORD CRTNavMeshTerrain::GetTileValue(const Vector3* pPos)
{
    int nIndex = (int)(pPos->x / -20.0) + TILE_COUNT * (int)(pPos->z / -20.0);
    return m_aTile[-nIndex].dwValue;
}

CRTNavCellQuad* CRTNavMeshTerrain::FindCell(Vector3* pPos)
{
    if (!(0.0 <= pPos->x) || !(pPos->x < NAVTERRAIN_REGION_SIZE))
        return NULL;
    if (!(0.0 <= pPos->z) || !(pPos->z < NAVTERRAIN_REGION_SIZE))
        return NULL;
    int nRow = (int)(pPos->z / -NAVTERRAIN_TILE_SIZE) * TILE_COUNT;
    int nIndex = (int)(pPos->x / NAVTERRAIN_TILE_SIZE) - nRow;
    WORD wCell = m_aTile[nIndex].wCell;
    if (FindHeight(pPos) == FALSE
        && !BSAssertDialog(385, s_szRTNavMeshTerrainFile, "if(FindHeight(vPos) == FALSE)"))
    {
        DebugBreak();
    }
    return &m_vecCell.at(wCell);
}

SNavMeshInst* CRTNavMeshTerrain::FindObject(DWORD dwID)
{
    for (std::vector<SNavMeshInst*>::iterator it = m_vecObject.begin();
         it != m_vecObject.end(); ++it)
    {
        SNavMeshInst* pObj = *it;
        if (dwID == (DWORD)(pObj->m_wIDLow | (pObj->m_wIDHigh << 16)))
            return pObj;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// NavPlace (RegionID.h)

// One index byte of the region (inc / dec byte ptr: no carry into the other index).
static void StepIndex(WORD* pwRegion, int nShift, int nStep)
{
    BYTE byIndex = (BYTE)((*pwRegion >> nShift) + nStep);
    *pwRegion = (WORD)((*pwRegion & ~(0xFF << nShift)) | (byIndex << nShift));
}

BOOL NavPlace::StepRegion()
{
    BOOL bStepped = FALSE;
    if (x >= 0.0)
    {
        if (x >= 1920.0)
        {
            StepIndex(&wRegionID, 0, 1);
            x = (float)(x - 1920.0);
            bStepped = TRUE;
        }
    }
    else
    {
        StepIndex(&wRegionID, 0, -1);
        x = (float)(x + 1920.0);
        bStepped = TRUE;
    }
    if (z >= 0.0)
    {
        if (z < 1920.0)
            return bStepped;
        z = (float)(z - 1920.0);
        StepIndex(&wRegionID, 8, 1);
        return TRUE;
    }
    z = (float)(1920.0 + z);
    StepIndex(&wRegionID, 8, -1);
    return TRUE;
}

// 0xC678D4 (initialised data): the normal of a block with a floor height.
static Vector3 s_vBlockUp = { 0.0f, 1.0f, 0.0f };

C_ASSERT(sizeof(CRTNavMeshTerrain::STileNormals) == 0x38400);

// sub_99F860: only the flags are cleared on allocation. The edge vectors and cross products are
// float like the binary's locals (the constant parts 20 - 0, 0 - 0, 0 - 20 included).
Vector3* CRTNavMeshTerrain::GetTerrainNormal(const NavPlace* pPlace)
{
    if (!m_pTileNormals)
    {
        m_pTileNormals = (STileNormals*)operator new(sizeof(STileNormals));
        memset(m_pTileNormals, 0, sizeof(m_pTileNormals->abDone));
    }
    int nX = (int)(pPlace->pos.x / 20.0);
    int nZ = (int)(pPlace->pos.z / 20.0);
    int nBlock = nX / 16 + BLOCK_COUNT * (nZ / 16);
    if ((m_abBlockFlag[nBlock] & 2) && m_afBlockHeight[nBlock] == pPlace->pos.y)
        return &s_vBlockUp;

    int nTile = nX + TILE_COUNT * nZ;
    float fFracX = (float)((pPlace->pos.x - (double)nX * 20.0) / 20.0);
    float fFracZ = (float)((pPlace->pos.z - (double)(int)(pPlace->pos.z / 20.0) * 20.0) / 20.0);
    Vector3* pNormals = m_pTileNormals->avNormal[nTile];
    if (m_pTileNormals->abDone[nTile])
    {
        if (fFracZ < (double)fFracX)
            return &pNormals[1];
        return &pNormals[0];
    }

    m_pTileNormals->abDone[nTile] = 1;
    int nHeight = nX + HEIGHT_COUNT * nZ;
    float h00 = m_afHeight[nHeight];
    float h01 = m_afHeight[nHeight + HEIGHT_COUNT];
    float h11 = m_afHeight[nHeight + HEIGHT_COUNT + 1];
    float h10 = m_afHeight[nHeight + 1];
    float fDX = (float)(20.0 - 0.0);
    float fZero = (float)(0.0 - 0.0);
    float fDZ = (float)(0.0 - 20.0);

    Vector3* pN0 = &pNormals[0];
    float fA = h11 - h01;
    float fB = h00 - h01;
    pN0->x = (float)(fDZ * fA - fB * 0.0);
    pN0->y = (float)(0.0 * fZero - fDZ * fDX);
    pN0->z = fDX * fB - fZero * fA;
    pN0->Normalize();

    Vector3* pN1 = &pNormals[1];
    float fC = h00 - h10;
    float fD = h11 - h10;
    pN1->x = fDX * fC - fD * fZero;
    pN1->y = (float)(fZero * 0.0 - fDX * fDZ);
    pN1->z = (float)(fDZ * fD - 0.0 * fC);
    pN1->Normalize();

    if (fFracZ < (double)fFracX)
        return pN1;
    return pN0;
}

// ---------------------------------------------------------------------------------------------
// Destructor and the cell edge cleanup

// 0x99EE40
CRTNavMeshTerrain::CRTNavMeshTerrain()
{
    m_nType = 1;
    m_pTileNormals = NULL;
    m_pSkipInst = NULL;
}

// CRTNavMeshTerrain::dtor: the tile normals (operator new), then the members (cells, edges,
// instances) and the base.
CRTNavMeshTerrain::~CRTNavMeshTerrain()
{
    if (m_pTileNormals)
        operator delete(m_pTileNormals);
}

// sub_99F130. The vectors are emptied with erase(begin, end) as in the binary; the instances are
// released one by one first (through checked iterators).
void CRTNavMeshTerrain::ResetForPool(int nValue)
{
    if (nValue)
    {
        if (m_pTileNormals)
            memset(m_pTileNormals->abDone, 0, sizeof(m_pTileNormals->abDone));
        return;
    }
    m_vecEdgeGlobal.erase(m_vecEdgeGlobal.begin(), m_vecEdgeGlobal.end());
    m_vecEdgeInternal.erase(m_vecEdgeInternal.begin(), m_vecEdgeInternal.end());
    m_vecCell.erase(m_vecCell.begin(), m_vecCell.end());
    for (std::vector<SNavMeshInst*>::iterator it = m_vecObject.begin(); it != m_vecObject.end();
         ++it)
    {
        SNavMeshInst* pInst = *it;
        if (CMapLoader::GetInstance())
            CMapLoader::GetInstance()->ReleaseInstance(pInst);
    }
    m_vecObject.erase(m_vecObject.begin(), m_vecObject.end());
}

// sub_99F320. The binary checks the iterators (_Xinvarg / _Xran).
void CRTNavMeshTerrain::RemoveNonInternalCellEdges()
{
    for (std::vector<CRTNavCellQuad>::iterator it = m_vecCell.begin(); it != m_vecCell.end();
         ++it)
    {
        it->RemoveNonInternalEdges();
    }
}

// ---------------------------------------------------------------------------------------------
// The event areas of the object instances

// sub_9A15C0. The checked accesses of the binary (_Xran / _Xinvarg) are at() and iterators.
void CRTNavMeshTerrain::CollectEventAreas(SNavMeshInst* pInst, EventAreaMap* pAreas)
{
    CRTNavMeshObj* pMesh = static_cast<CRTNavMeshObj*>(pInst->m_pMesh);
    for (std::vector<CRTNavCellTri>::iterator itCell = pMesh->m_vecCell.begin();
         itCell != pMesh->m_vecCell.end(); ++itCell)
    {
        BYTE byEvent = itCell->m_by8B;
        if (!(byEvent >> 6))
            continue;
        DWORD dwIndex = byEvent & 0x3F;
        const std::string& strName = pMesh->m_vecEventName.at(dwIndex);
        if (strName == "event" || strName == "EVENT")
        {
            std::set<DWORD_PTR> setEmpty;
            SNavEventArea& area = (*pAreas)[dwIndex];
            area.vCenter = pInst->m_vPos;
            area.setEdge = setEmpty;
            continue;
        }

        // The centroid of the cell (the sums in the order of the binary).
        const Vector3* pV0 = itCell->GetVertex(0);
        Vector3 vCenter;
        vCenter.x = pV0->x;
        vCenter.y = pV0->y;
        vCenter.z = pV0->z;
        const Vector3* pV1 = itCell->GetVertex(1);
        vCenter.x = vCenter.x + pV1->x;
        vCenter.y = pV1->y + vCenter.y;
        vCenter.z = pV1->z + vCenter.z;
        const Vector3* pV2 = itCell->GetVertex(2);
        vCenter.x = pV2->x + vCenter.x;
        vCenter.y = pV2->y + vCenter.y;
        vCenter.z = pV2->z + vCenter.z;
        vCenter.x = (float)(vCenter.x / 3.0);
        vCenter.y = (float)(vCenter.y / 3.0);
        vCenter.z = (float)(vCenter.z / 3.0);

        EventAreaMap::iterator itArea = pAreas->find(dwIndex);
        if (itArea == pAreas->end())
        {
            SNavEventArea area;
            area.vCenter = vCenter;
            area.setEdge.insert(itCell->GetSideValue(0));
            area.setEdge.insert(itCell->GetSideValue(1));
            area.setEdge.insert(itCell->GetSideValue(2));
            (*pAreas)[dwIndex] = area;
        }
        else
        {
            SNavEventArea& area = itArea->second;
            float fSumX = area.vCenter.x + vCenter.x;
            float fSumY = area.vCenter.y + vCenter.y;
            float fSumZ = area.vCenter.z + vCenter.z;
            area.vCenter.x = (float)(fSumX * 0.5);
            area.vCenter.y = (float)(fSumY * 0.5);
            area.vCenter.z = (float)(0.5 * fSumZ);
            for (int i = 0; i < 3; ++i)
            {
                std::set<DWORD_PTR>::iterator itEdge = area.setEdge.find(itCell->GetSideValue(i));
                if (itEdge == area.setEdge.end())
                    area.setEdge.insert(itCell->GetSideValue(i));
                else
                    area.setEdge.erase(itEdge);
            }
        }
    }
}

// 0x9A1BF0. The event index is a checked index of the mesh's event entries (_Xran).
int CRTNavMeshTerrain::Activate()
{
    for (std::vector<SNavMeshInst*>::iterator it = m_vecObject.begin(); it != m_vecObject.end();
         ++it)
    {
        SNavMeshInst* pInst = *it;
        CRTNavMeshObj* pMesh = static_cast<CRTNavMeshObj*>(pInst->m_pMesh);
        EventAreaMap mapArea;
        CollectEventAreas(pInst, &mapArea);
        for (EventAreaMap::iterator itArea = mapArea.begin(); itArea != mapArea.end(); ++itArea)
        {
            CRegionManagerBody::RegisterInstanceZone(this, pInst,
                                                     pMesh->m_vecEvent.at(itArea->first),
                                                     &itArea->second);
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the loader

// sub_99F370 (archive in eax, terrain pushed). Every index is checked (at) as in the binary.
BOOL CRTNavMeshTerrain::Load(CJArchiveFm* pArchive)
{
    WORD wObjectCount;
    pArchive->ReadValue(wObjectCount);
    int nObjectCount = wObjectCount;
    m_vecObject.resize(nObjectCount);
    for (int i = 0; i < nObjectCount; ++i)
    {
        SNvmObjEntry entry;
        pArchive->Read((char*)&entry, sizeof(entry));
        SNavMeshInst* pInst = CMapLoader::GetInstance()->LoadInstance(&entry);
        // BUG(GS-3652): after the assert a NULL instance (an object mesh that does not load) is
        // dereferenced.
        if (!pInst && !BSAssertDialog(105, s_szRTNavMeshTerrainFile, "pNMI"))
            DebugBreak();
        pInst->m_pTerrain = this;
        m_vecObject.at(i) = pInst;
        if (pInst->m_pMesh->m_nType == 3)
            pInst->m_pBlock->LoadMesh();
        else
            pInst->m_pMesh->m_pLinkedMesh = this;
        WORD wLinkCount;
        pArchive->ReadValue(wLinkCount);
        if (wLinkCount)
        {
            SNavMeshInstLink link = {0};
            pInst->m_vecLink.resize(wLinkCount, link);
            SNavMeshInstLink* pFirst = &pInst->m_vecLink.at(0);
            if (6 * wLinkCount)
                pArchive->Read((char*)pFirst, 6 * wLinkCount);
        }
        else if (pInst->m_vecLink.size())
        {
            pInst->m_vecLink.erase(pInst->m_vecLink.begin(), pInst->m_vecLink.end());
        }
    }

    int nCellCount;
    pArchive->ReadValue(nCellCount);
    pArchive->ReadValue(m_dw12058);
    m_vecCell.resize(nCellCount);
    for (int i = 0; i < nCellCount; ++i)
    {
        CRTNavCellQuad& cell = m_vecCell.at(i);
        cell.m_dwEdgeCount = 0;
        cell.m_fCenterX = 0.0f;
        cell.m_fCenterZ = 0.0f;
        cell.m_dw04 = (DWORD_PTR)this;
        cell.m_dw08 = i;
        cell.Load(pArchive);
    }

    int nGlobalCount;
    pArchive->ReadValue(nGlobalCount);
    m_vecEdgeGlobal.resize(nGlobalCount);
    for (int i = 0; i < nGlobalCount; ++i)
    {
        CRTNavEdgeGlobal& edge = m_vecEdgeGlobal.at(i);
        edge.ReadNavEdge(pArchive);
        edge.m_pMesh = this;
    }

    int nInternalCount;
    pArchive->ReadValue(nInternalCount);
    m_vecEdgeInternal.resize(nInternalCount);
    for (int i = 0; i < nInternalCount; ++i)
    {
        CRTNavEdgeInternal& edge = m_vecEdgeInternal.at(i);
        edge.ReadNavEdge(pArchive);
        edge.m_pMesh = this;
    }
    LinkEdges(1);

    pArchive->Read((char*)m_aTile, sizeof(m_aTile));
    pArchive->Read((char*)m_afHeight, sizeof(m_afHeight));
    pArchive->Read((char*)m_abBlockFlag, sizeof(m_abBlockFlag));
    pArchive->Read((char*)m_afBlockHeight, sizeof(m_afBlockHeight));

    // The high WORD of a tile value is the index of its tile2d.ifo entry; it becomes the ID.
    CMapLoader* pLoader = CMapLoader::GetInstance();
    for (int z = 0; z < TILE_COUNT; ++z)
    {
        for (int x = 0; x < TILE_COUNT; ++x)
        {
            STile& tile = m_aTile[z * TILE_COUNT + x];
            WORD wIndex = HIWORD(tile.dwValue);
            tile.dwValue &= 0xFFFF;
            tile.dwValue |= pLoader->m_vecTile2D.at(wIndex).dwID << 16;
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the cell of a place

namespace
{

// The position in the space of the instance (m_matInvWorld; the binary's order of the
// products: rows 1, 0, 2, then the translation).
inline void ToInstanceSpace(Vector3* pOut, const Vector3* pPos, const SNavMeshInst* pInst)
{
    const Matrix44& m = pInst->m_matInvWorld;
    pOut->x = m._21 * pPos->y + pPos->x * m._11 + m._31 * pPos->z + m._41;
    pOut->y = m._22 * pPos->y + m._12 * pPos->x + m._32 * pPos->z + m._42;
    pOut->z = m._23 * pPos->y + m._13 * pPos->x + m._33 * pPos->z + m._43;
}

}  // namespace

// sub_99FCF0 (instance in eax, position in ecx)
int SNavMeshInst::ContainsPoint(const Vector3* pPos) const
{
    Vector3 vLocal;
    ToInstanceSpace(&vLocal, pPos, this);
    if (m_pMesh->m_nType == 3)
        return -1;
    return static_cast<CRTNavMeshObj*>(m_pMesh)->ContainsPoint(&vLocal) == 1;
}

// sub_99FC30 (position in edi, instance in esi)
CRTNavCellTri* SNavMeshInst::FindCell(Vector3* pPos) const
{
    Vector3 vLocal;
    ToInstanceSpace(&vLocal, pPos, this);
    if (m_pMesh->m_nType == 3)
        return NULL;
    CRTNavCellTri* pCell = static_cast<CRTNavMeshObj*>(m_pMesh)->FindCell(&vLocal);
    if (!pCell)
        return NULL;
    Vector3 vWorld;
    pPos->y = Vector3::TransformCoord(&vWorld, &vLocal, &m_matWorld)->y;
    return pCell;
}

// CRTNavMeshTerrain::vf03 (0x99FD90)
void CRTNavMeshTerrain::ResolveCell(NavPlace* pPlace)
{
    g_RegionManagerBody.m_pCurTerrain = this;
    float fOrigY = pPlace->y;
    Vector3 vSaved = pPlace->pos;
    CRTNavCellQuad* pCell = FindCell(&vSaved);
    pPlace->dw00 = (DWORD_PTR)pCell;
    pPlace->dw04 = 0;
    if (!pCell)
        return;
    float fBestDY = vSaved.y - fOrigY;
    for (std::vector<SNavMeshInst*>::iterator it = pCell->m_vecObject.begin();
         it != pCell->m_vecObject.end(); ++it)
    {
        SNavMeshInst* pInst = *it;
        CRTNavCellTri* pHit = pInst->FindCell(&pPlace->pos);
        if (pHit)
        {
            float fDY = pPlace->y - fOrigY;
            if (fabs(fDY) < fabs(fBestDY))
            {
                fBestDY = fDY;
                pPlace->dw00 = (DWORD_PTR)pHit;
                pPlace->dw04 = (DWORD_PTR)pInst;
            }
        }
    }
    if (!pPlace->dw04)
        pPlace->pos = vSaved;
    pPlace->y = fBestDY + fOrigY;
    if (!pPlace->dw04 && (GetTileValue(&pPlace->pos) & 1))
        pPlace->dw00 = 0;
}

// ---------------------------------------------------------------------------------------------
// The move on a terrain mesh (CRTNavMeshTerrain::vf02 and its helpers)

namespace
{

// flt_B462F0 / dbl_B462E8 (the same value as a double) and flt_B45DF8: the clamp of a crossing
// point that leaves a region over a global edge.
const float NAVTERRAIN_EDGE_MAX = 1919.99f;
const float NAVTERRAIN_EDGE_MIN = 0.01f;

// One coordinate of the crossing point of a global edge (when the regions are apart on that
// axis): at or past the far side it becomes 0, at or below 0.01 the far side.
inline void ClampGlobalCross(float* pfValue)
{
    if (*pfValue < (double)NAVTERRAIN_EDGE_MAX)
    {
        if (*pfValue <= NAVTERRAIN_EDGE_MIN)
            *pfValue = NAVTERRAIN_EDGE_MAX;
    }
    else
    {
        *pfValue = 0.0f;
    }
}

// The region step of a place copy: x / z move by whole regions from the place's region to
// wRegionID (the index bytes subtracted, times 1920), then the place takes the region ID.
inline void ShiftToRegion(NavPlace* pPlace, WORD wRegionID)
{
    int nDX = (pPlace->wRegionID & 0xFF) - (wRegionID & 0xFF);
    int nDZ = (pPlace->wRegionID >> 8) - (wRegionID >> 8);
    pPlace->wRegionID = wRegionID;
    pPlace->x = (float)((double)nDX * NAVTERRAIN_REGION_SIZE + pPlace->x);
    pPlace->z = (float)(NAVTERRAIN_REGION_SIZE * nDZ + pPlace->z);
}

}  // namespace

// sub_9A0030 (pCur in eax, instance in ecx; terrain, nArg1, bRestore, nArg2, pNew, pCtx
// pushed). Both positions go into the instance's space (the inlined transform of
// Vector3::TransformCoord) and the instance becomes the running instance of the region manager
// (0xD67D88).
DWORD CRTNavMeshTerrain::MoveInInstance(NavPlace* pCur, SNavMeshInst* pInst, int nArg1,
                                        int bRestore, int nArg2, NavPlace* pNew,
                                        SNavMoveContext* pCtx)
{
    Vector3 vCurSaved = pCur->pos;
    Vector3 vNewSaved = pNew->pos;
    Vector3 vTmp;
    Vector3::TransformCoord(&pCur->pos, &vCurSaved, &pInst->m_matInvWorld);
    Vector3::TransformCoord(&pNew->pos, &vNewSaved, &pInst->m_matInvWorld);
    g_RegionManagerBody.m_pCurInst = pInst;

    if (pInst->m_pMesh->m_nType == 3)
    {
        // A dungeon instance: the object mesh of its block resolves the move (no bRestore
        // test: a failed move always restores both positions).
        DWORD dwResult = pInst->m_pBlock->m_pNMO->ResolveMove(nArg1, nArg2, pCur, pNew, pCtx);
        if (!dwResult)
        {
            pCur->pos = vCurSaved;
            pNew->pos = vNewSaved;
            return 0;
        }
        if (!(dwResult & 8))
        {
            pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pInst->m_matWorld);
            pNew->dw04 = 0;
            return 0x10000000;
        }
        pNew->wRegionID = static_cast<CRTNavMeshDungeon*>(pInst->m_pMesh)->m_wDungeonID;
        pInst->m_pBlock->ToWorld(&pNew->pos);
        pNew->dw04 = (DWORD_PTR)pInst->m_pBlock;
        return dwResult;
    }

    DWORD dwResult = pInst->m_pMesh->ResolveMove(nArg1, nArg2, pCur, pNew, pCtx);
    if (dwResult & 0x80)
        g_vNavObjEdgeHit = *Vector3::TransformCoord(&vTmp, &g_vNavObjEdgeHit, &pInst->m_matWorld);
    if (!dwResult && bRestore)
    {
        pCur->pos = vCurSaved;
        pNew->pos = vNewSaved;
        return 0;
    }
    // pCur stays in the instance's space from here on (as in the binary).
    if (dwResult & 4)
        pNew->dw04 = (DWORD_PTR)pInst;
    pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pInst->m_matWorld);

    if (dwResult & 2)
    {
        // The move left the object mesh over the outline edge pCtx->dw00: the link of that
        // edge names the instance (index into m_vecObject) and its edge where the move goes on.
        int nEdge = (int)pCtx->dw00;
        if (nEdge < 0 || nEdge >= 0xFFFF)
            return 0x10000000;
        std::vector<SNavMeshInstLink>::iterator it = pInst->m_vecLink.begin();
        for (;; ++it)
        {
            if (it == pInst->m_vecLink.end())
                return 0x10000000;
            if (it->aw[2] == pCtx->dw00)
                break;
        }
        if (it->aw[0] == 0xFFFF)
            return 0x10000000;
        SNavMeshInst* pTarget = m_vecObject.at(it->aw[0]);
        if (!pTarget)
            return 0x10000000;
        Vector3 vPos = pNew->pos;
        pNew->pos = *Vector3::TransformCoord(&vTmp, &vPos, &pTarget->m_matInvWorld);
        if (pTarget->m_pMesh->m_nType == 3)
        {
            if (!BSAssertDialog(507, s_szRTNavMeshTerrainFile, "0"))
                DebugBreak();
        }
        else
        {
            pNew->dw00 = (DWORD_PTR)static_cast<CRTNavMeshObj*>(pTarget->m_pMesh)->EnterByEdge(
                it->aw[1], &pNew->pos);
        }
        pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pTarget->m_matWorld);
        pNew->dw04 = (DWORD_PTR)pTarget;
        pInst = pTarget;
    }

    CRTNavMeshTerrain* pTerrain = this;
    BOOL bOnTerrain = FALSE;
    if (pNew->StepRegion())
    {
        // The place left the region: the mesh of the new region, and the same instance (by its
        // ID) there.
        pTerrain = static_cast<CRTNavMeshTerrain*>(static_cast<CRegionManagerBody*>(g_pRegionManager)->GetRegionMesh(pNew->wRegionID));
        if (!pTerrain)
            return 0x10000000;
        if (!pNew->dw00)
        {
            bOnTerrain = TRUE;
        }
        else
        {
            SNavMeshInst* pObj = pTerrain->FindObject(MAKELONG(pInst->m_wIDLow, pInst->m_wIDHigh));
            if (!pObj)
                return 0x10000000;
            Vector3 vBefore = pNew->pos;
            CRTNavCellTri* pObjCell = pObj->FindCell(&pNew->pos);
            pNew->dw00 = (DWORD_PTR)pObjCell;
            if (!pObjCell)
                return pObj->ContainsPoint(&pNew->pos) != 0 ? 0x10000000 : 0x20000000;
            Vector3 vDiff;
            vDiff.x = vBefore.x - pNew->pos.x;
            vDiff.y = vBefore.y - pNew->pos.y;
            vDiff.z = vBefore.z - pNew->pos.z;
            if (vDiff.LengthSq() > 1.0f)
                return 0x10000000;
            pNew->dw04 = (DWORD_PTR)pObj;
        }
    }
    if (!bOnTerrain)
    {
        // A cell whose slot 2 is false (a triangle cell of an object mesh) keeps the place.
        CRTNavCell* pCell = (CRTNavCell*)pNew->dw00;
        if (pCell && !pCell->Slot02())
            return dwResult;
    }
    if (pTerrain->GetTileValue(&pNew->pos) & 1)
        return 0x10000000;
    pTerrain->FindHeight(&pNew->pos);
    pNew->dw00 = (DWORD_PTR)pTerrain->FindCell(&pNew->pos);
    pNew->dw04 = 0;
    return dwResult;
}

// sub_9A05A0 (pTo in edi, pFrom in esi; terrain, nArg1, skip pushed). The context is the
// binary's local one: nLimit 0x7FFFFFFF and both places 0; the binary leaves dw00, dw08 ..
// dw10, pHitEdge and the places' w0A uninitialised, the rewrite clears them. The same context
// serves every instance.
BOOL CRTNavMeshTerrain::HitsCellInstance(NavPlace* pTo, const NavPlace* pFrom, int nArg1,
                                         SNavMeshInst* pSkip)
{
    SNavMoveContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.nLimit = 0x7FFFFFFF;
    CRTNavCellQuad* pCell = (CRTNavCellQuad*)pFrom->dw00;
    for (std::vector<SNavMeshInst*>::iterator it = pCell->m_vecObject.begin();
         it != pCell->m_vecObject.end(); ++it)
    {
        if (*it == pSkip)
            continue;
        NavPlace from = *pFrom;
        NavPlace to = *pTo;
        if (MoveInInstance(&from, *it, nArg1, 1, 1, &to, &ctx))
            return TRUE;
    }
    return FALSE;
}

// CRTNavMeshTerrain::vf02 (0x9A0710). The terrain becomes the running terrain of the region
// manager (0xD67D84). A pass: the instances over the cell of pCur (but m_pSkipInst) try the
// move (MoveInInstance with bRestore); the hit whose end lies nearest to pCur wins (its places
// are taken). Then, from the cell of pCur: an end inside the cell takes the cell; else the segment
// against the cell's sides (CrossEdge): 0 the end moves towards the centre of the cell, 1 the
// end takes the next cell, 2 an edge: a border edge stops the move in the cell, an internal
// edge moves pCur into the next cell (another pass, or the instance path when pCur is on an
// instance), a global edge hands the move to the mesh of the next region. The binary's place
// copies leave w0A uninitialised; the rewrite copies it.
DWORD CRTNavMeshTerrain::ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                                     SNavMoveContext* pCtx)
{
    g_RegionManagerBody.m_pCurTerrain = this;
    DWORD dwBest = 0;
    if (!pCur->dw04)
    {
        for (;;)
        {
            NavPlace cur = *pCur;           // the places at the start of the pass
            NavPlace next = *pNew;
            dwBest = 0;
            float fBestDist = 0.0f;         // set with the first hit (uninitialised before)
            CRTNavCellQuad* pStart = (CRTNavCellQuad*)cur.dw00;
            for (std::vector<SNavMeshInst*>::iterator it = pStart->m_vecObject.begin();
                 it != pStart->m_vecObject.end(); ++it)
            {
                SNavMeshInst* pInst = *it;
                if (m_pSkipInst == pInst)
                    continue;
                NavPlace curTry = cur;
                NavPlace newTry = next;
                DWORD dwResult = MoveInInstance(&curTry, pInst, nArg1, 1, nArg2, &newTry, pCtx);
                if (!dwResult || dwResult == 0x20000000)
                    continue;
                float fDX = cur.x - newTry.x;
                float fDY = cur.y - newTry.y;
                float fDZ = cur.z - newTry.z;
                float fDist = fDX * fDX + fDY * fDY + fDZ * fDZ;
                if (dwBest && !(fDist < fBestDist))
                    continue;
                fBestDist = fDist;
                *pNew = newTry;
                dwBest = dwResult;
                *pCur = curTry;
            }
            if (dwBest)
            {
                if ((dwBest & 0x10000000) || !(dwBest & 1) || !(nArg1 & 1))
                    return dwBest;
                if (HitsCellInstance(pNew, &cur, nArg1, NULL))
                    return 0x10000000;
                *pCur = cur;
            }

            pNew->dw04 = 0;
            CRTNavCellQuad* pCell = (CRTNavCellQuad*)pCur->dw00;
            if (pCell->m_ptMin.x <= pNew->x && pCell->m_ptMax.x > pNew->x
                && pCell->m_ptMin.z <= pNew->z && pCell->m_ptMax.z > pNew->z)
            {
                pNew->dw00 = (DWORD_PTR)pCell;
                FindHeight(&pNew->pos);
                return dwBest;
            }
            // The binary's segment is the head of a 0x1C-byte local whose byte +0x18 is
            // cleared; CrossEdge reads the 16-byte segment only.
            Line2D line;
            line.p0.x = pCur->x;
            line.p0.z = pCur->z;
            line.p1.x = pNew->x;
            line.p1.z = pNew->z;
            CRTNavCellQuad* pNextCell = pCell;
            CRTNavEdge* pEdge;
            Point2D ptCross;
            int nCross = pCell->CrossEdge(&line, &pNextCell, &pEdge, &ptCross);
            if (nCross == 0)
            {
                ptCross.x = pCur->x;
                ptCross.z = pCur->z;
                ((CRTNavCellQuad*)pCur->dw00)->StepTowardCenter(&ptCross);
                pNew->x = ptCross.x;
                pNew->z = ptCross.z;
                FindHeight(&pNew->pos);
                pNew->dw00 = pCur->dw00;
                return dwBest;
            }
            if (nCross == 1)
            {
                pNew->dw00 = (DWORD_PTR)pNextCell;
                return dwBest;
            }
            if (nCross == 2)
            {
                if (!pCtx->nLimit)
                    return 0x20;
                --pCtx->nLimit;
                if (pEdge->IsBorder())
                {
                    // A border edge: the end stays in the cell, short of the edge.
                    ((CRTNavCellQuad*)pCur->dw00)->StepTowardCenter(&ptCross);
                    pNew->x = ptCross.x;
                    pNew->z = ptCross.z;
                    pNew->dw00 = pCur->dw00;
                    if (HitsCellInstance(pNew, pCur, nArg1, NULL))
                    {
                        pNew->x = pCur->x;
                        pNew->y = pCur->y;
                        pNew->z = pCur->z;
                    }
                    else
                    {
                        FindHeight(&pNew->pos);
                    }
                    return 1;
                }
                if (pEdge->IsGlobal())
                {
                    // A global edge: the next region's mesh resolves the rest of the move.
                    pCur->x = ptCross.x;
                    pCur->z = ptCross.z;
                    if (!pNextCell)
                        return 0x10000000;
                    WORD wNextRegion = ((CRTNavMesh*)pNextCell->m_dw04)->m_w08;
                    WORD wCurRegion =
                        ((CRTNavMesh*)((CRTNavCellQuad*)pCur->dw00)->m_dw04)->m_w08;
                    Vector3 vOffset;
                    g_pRegionManager->GetRegionOffset(wCurRegion, wNextRegion, &vOffset);
                    if ((float)fabs(vOffset.x) > 1.0f)
                        ClampGlobalCross(&ptCross.x);
                    if ((float)fabs(vOffset.z) > 1.0f)
                        ClampGlobalCross(&ptCross.z);
                    NavPlace target = *pNew;
                    pNextCell->StepTowardCenter(&ptCross);
                    pNew->x = ptCross.x;
                    pNew->z = ptCross.z;
                    WORD wRegion = ((CRTNavMesh*)pNextCell->m_dw04)->m_w08;
                    pNew->dw00 = (DWORD_PTR)pNextCell;
                    pNew->wRegionID = wRegion;
                    if (wRegion != target.wRegionID)
                        ShiftToRegion(&target, wRegion);
                    CRTNavMeshTerrain* pNextMesh =
                        static_cast<CRTNavMeshTerrain*>(static_cast<CRegionManagerBody*>(g_pRegionManager)->GetRegionMesh(wRegion));
                    if (!pNextMesh)
                        return 0xFFFF;
                    if (nArg1 & 1)
                    {
                        NavPlace from = *pCur;
                        from.dw00 = (DWORD_PTR)pNextCell;
                        if (from.wRegionID != pNew->wRegionID)
                            ShiftToRegion(&from, pNew->wRegionID);
                        if (pNextMesh->HitsCellInstance(pNew, &from, nArg1, NULL))
                            return 0x10000000;
                    }
                    DWORD dwResult = pNextMesh->ResolveMove(nArg1, nArg2, pNew, &target, pCtx);
                    *pNew = target;
                    return dwResult;
                }
                // An internal edge: pCur moves into the next cell and the pass starts again.
                pNextCell->StepTowardCenter(&ptCross);
                pCur->x = ptCross.x;
                pCur->z = ptCross.z;
                if ((nArg1 & 1) && HitsCellInstance(pCur, &cur, nArg1, m_pSkipInst))
                    return 0x10000000;
                pCur->dw00 = (DWORD_PTR)pNextCell;
            }
            else
            {
                if (!BSAssertDialog(829, s_szRTNavMeshTerrainFile, "0"))
                    DebugBreak();
            }
            if (pCur->dw04)
                break;
        }
    }

    // pCur lies on an object instance.
    SNavMeshInst* pInst = (SNavMeshInst*)pCur->dw04;
    if (!static_cast<CRTNavMeshObj*>(pInst->m_pMesh)->m_by94)
        return MoveInInstance(pCur, pInst, nArg1, 0, nArg2, pNew, pCtx);
    // An instance whose mesh has +0x94 set (read as a CRTNavMeshObj whatever its type): the
    // move is first tried on the terrain under it (that instance skipped, a copy of the
    // context); a blocked or ending move stops here.
    NavPlace from = *pCur;
    NavPlace to = *pNew;
    from.dw00 = (DWORD_PTR)FindCell(&from.pos);
    from.dw04 = 0;
    SNavMoveContext ctx = *pCtx;
    m_pSkipInst = pInst;
    DWORD dwResult = ResolveMove(nArg1, nArg2, &from, &to, &ctx);
    m_pSkipInst = NULL;
    if (dwResult & 0x10000001)
        return 0x10000000;
    return MoveInInstance(pCur, pInst, nArg1, 0, nArg2, pNew, pCtx);
}
