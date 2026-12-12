#include "NavMesh_new/RTNavMeshObj.h"

#include <math.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "BSNet/NetEngineLog.h"                 // NetEngineLog (the CLAMP() log)
#include "GFXFileManager/GFXFileManager.h"
#include "GFXFileManager/JArchiveFm.h"
#include "NavMesh_new/MapLoader.h"              // CMapLoader::FindDirection, GetInstance
#include "NavMesh_new/RegionManagerBody.h"      // DispatchZoneEvent, g_pRegionManager
#include "NavMesh_new/RTNavMeshDungeon.h"       // NavBox (GetBoundingBox)

// The client build has the old source path of the navmesh folder (its assert texts).
#ifdef SRO_CLIENT
static const char s_szRTNavMeshObjFile[] =
    "D:\\vss-od\\JMX_Library\\navmesh\\RTNavMeshObj.cpp";
#else
static const char s_szRTNavMeshObjFile[] =
    "D:\\WORK2005\\Source\\JMX_Library\\NavMesh_new\\RTNavMeshObj.cpp";
#endif

// The assert lines of the client copy (sro_client 0x44D060 .. 0x44D480): 7 lines before the
// server's from line 1983 on (457 is the same; checked in batch C10).
#ifdef SRO_CLIENT
#define NAVOBJ_LINE(nServer, nClient) (nClient)
#else
#define NAVOBJ_LINE(nServer, nClient) (nServer)
#endif

BOOL SNavBuildRecord3C::IsFree() const
{
    return (!byKind || byKind == 4) && !byUsed;
}

// The checked index (STL_vector_Xran_285) cannot fail inside the count.
short SNavBuildRecord3C::IndexOf(const std::vector<SNavBuildRecord3C>* pVec,
                                 const SNavBuildRecord3C* pRecord)
{
    int nCount = (int)pVec->size();
    for (int i = 0; i < nCount; ++i)
    {
        if (&pVec->at(i) == pRecord)
            return (short)i;
    }
    return -1;
}

// sub_9B6750 (in the RTNavMeshObj.cpp range; declared with CRTNavCellTri)
BOOL CRTNavCellTri::IsFree() const
{
    return !m_w20 && !m_by8B;
}

// ---------------------------------------------------------------------------------------------
// CRTNavMeshObj

CRTNavCellTri* CRTNavMeshObj::FindNearestHit(Vector3* pOut, const Vector3* pFrom,
                                             const Vector3* pTo)
{
    float fBest = REGION_FAR_DISTANCE;
    CRTNavCellTri* pBest = NULL;
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end();
         ++it)
    {
        Vector3 vHit;
        if (it->GetTriangle()->IntersectSegment(&vHit, pTo, pFrom) != 1)
            continue;
        float fDX = vHit.x - pFrom->x;
        float fDY = vHit.y - pFrom->y;
        float fDZ = vHit.z - pFrom->z;
        float fDistSq = fDY * fDY + fDX * fDX + fDZ * fDZ;
        float fDist = (float)sqrt(fDistSq);
        if (fDist < fBest)
        {
            fBest = fDist;
            *pOut = vHit;
            pBest = &*it;
        }
    }
    return pBest;
}

// ---------------------------------------------------------------------------------------------
// The checks of the mesh builder

BOOL NavBuild_SegmentsCross(const Vector3* pA0, const Vector3* pA1, const Vector3* pB0,
                            const Vector3* pB1)
{
    Point2D ptA0 = { pA0->x, pA0->z };
    Point2D ptA1 = { pA1->x, pA1->z };
    Point2D ptB0 = { pB0->x, pB0->z };
    Point2D ptB1 = { pB1->x, pB1->z };
    float fDX = ptA0.x - ptA1.x;
    float fDZ = ptA0.z - ptA1.z;
    float fLenSq = fDZ * fDZ + fDX * fDX;
    if (0.0 == fLenSq)
        return FALSE;
    fDX = ptB0.x - ptB1.x;
    fDZ = ptB0.z - ptB1.z;
    fLenSq = fDZ * fDZ + fDX * fDX;
    if (fLenSq == 0.0)
        return FALSE;
    if (ptA0.x == ptB0.x && ptA0.z == ptB0.z)
        return FALSE;
    if (ptB1.x == ptA0.x && ptA0.z == ptB1.z)
        return FALSE;
    if (ptB0 == ptA1 || ptB1 == ptA1)
        return FALSE;
    Line2D lineA = { ptA0, ptA1 };
    Line2D lineB = { ptB0, ptB1 };
    // The crossing (on A) goes into ptB0; it is written only when the lines are not parallel.
    switch (Line2D_Intersect(&lineB, &ptB0, &lineA))
    {
    case 0:
    {
        // BUG(GS-2451): collinear segments: only B0 is tested against the range of A.
        float fMin;
        float fMax;
        if (ptA1.x > ptA0.x)
        {
            fMin = ptA0.x;
            fMax = ptA1.x;
        }
        else if (ptA1.x < ptA0.x)
        {
            fMin = ptA1.x;
            fMax = ptA0.x;
        }
        else
        {
            // A vertical in X-Z: the z range (equal z cannot happen here, A has a length; the
            // binary would compare with stale locals then).
            if (ptA1.z > ptA0.z)
            {
                fMin = ptA0.z;
                fMax = ptA1.z;
            }
            else
            {
                fMin = ptA1.z;
                fMax = ptA0.z;
            }
            if (fMin > ptB0.z)
                return FALSE;
            return !(fMax < ptB0.z);
        }
        if (fMin > ptB0.x)
            return FALSE;
        return !(fMax < ptB0.x);
    }
    case 2:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL NavBuild_IsEdgeClear(const std::vector<SNavBuildRecord3C>* pEdges,
                          const std::vector<SNavBuildRecord3C>* pOther, size_t nIndex)
{
    const SNavBuildRecord3C& edge = pEdges->at(nIndex);
    const Vector3* pA0 = edge.GetVertex(0);
    const Vector3* pA1 = edge.GetVertex(1);
    for (size_t i = 0; i < pOther->size(); ++i)
    {
        const SNavBuildRecord3C& other = pOther->at(i);
        if (NavBuild_SegmentsCross(pA0, pA1, other.GetVertex(0), other.GetVertex(1)) == 1)
            return FALSE;
    }
    for (size_t i = 0; i < pEdges->size(); ++i)
    {
        if (nIndex == i)
            continue;
        const SNavBuildRecord3C& other = pEdges->at(i);
        if (NavBuild_SegmentsCross(pA0, pA1, other.GetVertex(0), other.GetVertex(1)) == 1)
            return FALSE;
    }
    return TRUE;
}

BOOL NavBuild_CanCollapseEdge(std::vector<SNavBuildRecord3C>* pEdges,
                              std::vector<SNavBuildRecord3C>* pOther,
                              const std::vector<DWORD>* pEdgeIDs, SNavBuildRecord3C* pEdge,
                              const Vector3* pPos)
{
    Vector3* pV0 = pEdge->GetVertex(0);
    Vector3* pV1 = pEdge->GetVertex(1);
    Vector3 vOld0 = *pV0;
    Vector3 vOld1 = *pV1;
    *pV1 = *pPos;
    *pV0 = *pV1;
    BOOL bResult = TRUE;
    for (std::vector<DWORD>::const_iterator it = pEdgeIDs->begin(); it != pEdgeIDs->end(); ++it)
    {
        DWORD dwIndex = *it;
        if (&pEdges->at(dwIndex) != pEdge && !NavBuild_IsEdgeClear(pEdges, pOther, dwIndex))
        {
            bResult = FALSE;
            break;
        }
    }
    *pV0 = vOld0;
    *pV1 = vOld1;
    return bResult;
}

BOOL NavBuild_CollapseKeepsOrientation(const std::vector<CRTNavCellTri>* pCells,
                                       const std::vector<DWORD>* pCellIDs,
                                       const SNavBuildRecord3C* pEdge, const Vector3* pPos)
{
    const Vector3* pV0 = pEdge->GetVertex(0);
    const Vector3* pV1 = pEdge->GetVertex(1);
    for (std::vector<DWORD>::const_iterator it = pCellIDs->begin(); it != pCellIDs->end(); ++it)
    {
        if (*it >= pCells->size()
            && !BSAssertDialog(NAVOBJ_LINE(1983, 1976), s_szRTNavMeshObjFile,
                               "(*itCellID) < Cells.size()"))
        {
            DebugBreak();
        }
        const CRTNavCellTri& cell = pCells->at(*it);
        if ((DWORD_PTR)pEdge == cell.GetSideValue(0) || (DWORD_PTR)pEdge == cell.GetSideValue(1)
            || (DWORD_PTR)pEdge == cell.GetSideValue(2))
        {
            continue;
        }
        Vector3 avOld[3];
        Vector3 avNew[3];
        for (int i = 0; i < 3; ++i)
        {
            const Vector3* pV = cell.GetVertex(i);
            avOld[i] = *pV;
            if (pV == pV0 || pV == pV1)
                pV = pPos;
            avNew[i] = *pV;
        }
        // The normals of the corners in the X-Z plane (y taken as 0): (1 - 0) x (2 - 0).
        float fE1X = avOld[1].x - avOld[0].x;
        float fE1Z = avOld[1].z - avOld[0].z;
        float fE2X = avOld[2].x - avOld[0].x;
        float fE2Z = avOld[2].z - avOld[0].z;
        float fOldX = fE2Z * 0.0f - fE1Z * 0.0f;
        float fOldY = fE1Z * fE2X - fE2Z * fE1X;
        float fOldZ = fE1X * 0.0f - fE2X * 0.0f;
        fE1X = avNew[1].x - avNew[0].x;
        fE1Z = avNew[1].z - avNew[0].z;
        fE2X = avNew[2].x - avNew[0].x;
        fE2Z = avNew[2].z - avNew[0].z;
        float fNewX = fE2Z * 0.0f - fE1Z * 0.0f;
        float fNewY = fE1Z * fE2X - fE2Z * fE1X;
        float fNewZ = fE1X * 0.0f - fE2X * 0.0f;
        float fDot = fNewY * fOldY + fNewX * fOldX + fNewZ * fOldZ;
        if (fDot < 0.0f)
            return FALSE;
    }
    return TRUE;
}

BOOL NavBuild_MoveKeepsMinAngles(const std::vector<CRTNavCellTri>* pCells,
                                 const std::vector<DWORD>* pCellIDs,
                                 const SNavBuildRecord3C* pEdge, const Vector3* pOld,
                                 const Vector3* pNew)
{
    for (std::vector<DWORD>::const_iterator it = pCellIDs->begin(); it != pCellIDs->end(); ++it)
    {
        if (*it >= pCells->size()
            && !BSAssertDialog(NAVOBJ_LINE(2030, 2023), s_szRTNavMeshObjFile,
                               "(*itCellID) < Cells.size()"))
        {
            DebugBreak();
        }
        const CRTNavCellTri& cell = pCells->at(*it);
        if ((DWORD_PTR)pEdge == cell.GetSideValue(0) || (DWORD_PTR)pEdge == cell.GetSideValue(1)
            || (DWORD_PTR)pEdge == cell.GetSideValue(2))
        {
            continue;
        }
        Vector3 av[3];
        for (int i = 0; i < 3; ++i)
        {
            const Vector3* pV = cell.GetVertex(i);
            if (pV == pOld)
                pV = pNew;
            av[i] = *pV;
        }
        if (!NavTriangle::HasMinAngles(&av[2], &av[0], &av[1]))
            return FALSE;
    }
    return TRUE;
}

BOOL NavBuild_SameCorners(DWORD dwA0, DWORD dwA1, DWORD dwA2, DWORD dwB0, DWORD dwB1,
                          DWORD dwB2)
{
    // BUG(GS-1970): every corner is compared with every corner and all tests are joined with
    // "and", so only six equal values match (a test per corner joined with "or" was meant).
    return dwB0 == dwA0 && dwB0 == dwA1 && dwB0 == dwA2
        && dwB1 == dwA0 && dwB1 == dwA1 && dwB1 == dwA2
        && dwB2 == dwA0 && dwB2 == dwA1 && dwB2 == dwA2;
}

// ---------------------------------------------------------------------------------------------
// The edge collapse of the builder (sub_9B6DE0, chunk 106b). One function in the binary; the
// phases are split into the Collapse* members below in the binary's order. Every container
// access is a checked one there (at(), checked iterators); at() is kept where the binary
// checks an index. All vertex addresses stay valid through the pass: m_vecVertex is cleared and
// resized to fewer elements (its storage stays), so the address keys of mapVFindID still name
// the slots the edges and cells point at.

static const DWORD NAV_NO_ID = (DWORD)-1;

// sub_9B6DE0
int CRTNavMeshObj::CollapseEdges()
{
    SNavCollapseState state;
    CollapseLinkVertices(&state);
    CollapsePickMerges(&state);
    int nRemoved = CollapseRebuildVertices(&state);
    if (!nRemoved)
        return 0;
    std::vector<SNavEdgeIdData> EdgeIdDatas;
    CollapseRebuildEdges(&state, &EdgeIdDatas);
    CollapseRebuildCells(&state, &EdgeIdDatas);
    CollapseRelinkCells();
    return nRemoved;
}

void CRTNavMeshObj::CollapseLinkVertices(SNavCollapseState* pState)
{
    DWORD dwVID = 0;
    for (std::vector<SNavObjVertex>::iterator it = m_vecVertex.begin(); it != m_vecVertex.end();
         ++it, ++dwVID)
    {
        pState->mapVFindID.insert(std::make_pair((DWORD_PTR)&*it, dwVID));
        pState->mapVLinks.insert(std::make_pair(dwVID, SNavVertexLinks()));
    }

    for (int nVec = 0; nVec < 2; ++nVec)
    {
        DWORD dwEdgeID = 0;
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[nVec].begin();
             it != m_avecEdge[nVec].end(); ++it, ++dwEdgeID)
        {
            Vector3* pV1 = it->GetVertex(1);
            Vector3* pV0 = it->GetVertex(0);
            std::map<DWORD_PTR, DWORD>::iterator itFindID1 =
                pState->mapVFindID.find((DWORD_PTR)pV0);
            std::map<DWORD_PTR, DWORD>::iterator itFindID2 =
                pState->mapVFindID.find((DWORD_PTR)pV1);
            if (itFindID1 == pState->mapVFindID.end()
                && !BSAssertDialog(NAVOBJ_LINE(2097, 2090), s_szRTNavMeshObjFile,
                                   "itFindID1 != mapVFindID.end()"))
            {
                DebugBreak();
            }
            if (itFindID2 == pState->mapVFindID.end()
                && !BSAssertDialog(NAVOBJ_LINE(2098, 2091), s_szRTNavMeshObjFile,
                                   "itFindID2 != mapVFindID.end()"))
            {
                DebugBreak();
            }
            DWORD dwVID1 = itFindID1->second;
            DWORD dwVID2 = itFindID2->second;
            std::map<DWORD, SNavVertexLinks>::iterator itVData1 = pState->mapVLinks.find(dwVID1);
            std::map<DWORD, SNavVertexLinks>::iterator itVData2 = pState->mapVLinks.find(dwVID2);
            if (itVData1 == pState->mapVLinks.end()
                && !BSAssertDialog(NAVOBJ_LINE(2105, 2098), s_szRTNavMeshObjFile,
                                   "itVData1 != mapVLinks.end()"))
            {
                DebugBreak();
            }
            if (itVData2 == pState->mapVLinks.end()
                && !BSAssertDialog(NAVOBJ_LINE(2106, 2099), s_szRTNavMeshObjFile,
                                   "itVData2 != mapVLinks.end()"))
            {
                DebugBreak();
            }
            SNavVertexLinks& VData1 = itVData1->second;
            SNavVertexLinks& VData2 = itVData2->second;
            switch (nVec)
            {
            case 0:
                VData1.dwOutEdgeIDs.push_back(dwEdgeID);
                VData2.dwOutEdgeIDs.push_back(dwEdgeID);
                break;
            case 1:
                VData1.dwInEdgeIDs.push_back(dwEdgeID);
                VData2.dwInEdgeIDs.push_back(dwEdgeID);
                pState->mapEdgeID.insert(std::make_pair((DWORD_PTR)&*it, dwEdgeID));
                break;
            default:
                if (!BSAssertDialog(NAVOBJ_LINE(2124, 2117), s_szRTNavMeshObjFile, "NULL"))
                    DebugBreak();
                break;
            }
        }
    }

    DWORD dwCellID = 0;
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end();
         ++it, ++dwCellID)
    {
        Vector3* pV1 = it->GetVertex(1);
        Vector3* pV2 = it->GetVertex(2);
        Vector3* pV0 = it->GetVertex(0);
        std::map<DWORD_PTR, DWORD>::iterator itFindID1 = pState->mapVFindID.find((DWORD_PTR)pV0);
        std::map<DWORD_PTR, DWORD>::iterator itFindID2 = pState->mapVFindID.find((DWORD_PTR)pV1);
        std::map<DWORD_PTR, DWORD>::iterator itFindID3 = pState->mapVFindID.find((DWORD_PTR)pV2);
        if (itFindID1 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2144, 2137), s_szRTNavMeshObjFile,
                               "itFindID1 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        if (itFindID2 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2145, 2138), s_szRTNavMeshObjFile,
                               "itFindID2 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        if (itFindID3 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2146, 2139), s_szRTNavMeshObjFile,
                               "itFindID3 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        DWORD dwVID1 = itFindID1->second;
        DWORD dwVID2 = itFindID2->second;
        DWORD dwVID3 = itFindID3->second;
        std::map<DWORD, SNavVertexLinks>::iterator itVData1 = pState->mapVLinks.find(dwVID1);
        std::map<DWORD, SNavVertexLinks>::iterator itVData2 = pState->mapVLinks.find(dwVID2);
        std::map<DWORD, SNavVertexLinks>::iterator itVData3 = pState->mapVLinks.find(dwVID3);
        if (itVData1 == pState->mapVLinks.end()
            && !BSAssertDialog(NAVOBJ_LINE(2155, 2148), s_szRTNavMeshObjFile,
                               "itVData1 != mapVLinks.end()"))
        {
            DebugBreak();
        }
        if (itVData2 == pState->mapVLinks.end()
            && !BSAssertDialog(NAVOBJ_LINE(2156, 2149), s_szRTNavMeshObjFile,
                               "itVData2 != mapVLinks.end()"))
        {
            DebugBreak();
        }
        if (itVData3 == pState->mapVLinks.end()
            && !BSAssertDialog(NAVOBJ_LINE(2157, 2150), s_szRTNavMeshObjFile,
                               "itVData3 != mapVLinks.end()"))
        {
            DebugBreak();
        }
        SNavVertexLinks& VData1 = itVData1->second;
        SNavVertexLinks& VData2 = itVData2->second;
        SNavVertexLinks& VData3 = itVData3->second;
        VData1.dwCellIDs.push_back(dwCellID);
        VData2.dwCellIDs.push_back(dwCellID);
        VData3.dwCellIDs.push_back(dwCellID);
        pState->mapCellID.insert(std::make_pair((DWORD_PTR)&*it, dwCellID));
    }
}

void CRTNavMeshObj::CollapsePickMerges(SNavCollapseState* pState)
{
    // The movable vertices: no outline edge, at least one inner edge, every inner edge free and
    // at least one cell, every one free.
    DWORD dwVID = 0;
    for (std::vector<SNavObjVertex>::iterator it = m_vecVertex.begin(); it != m_vecVertex.end();
         ++it, ++dwVID)
    {
        std::map<DWORD, SNavVertexLinks>::iterator itVData = pState->mapVLinks.find(dwVID);
        if (itVData == pState->mapVLinks.end()
            && !BSAssertDialog(NAVOBJ_LINE(2179, 2172), s_szRTNavMeshObjFile,
                               "itVData != mapVLinks.end()"))
        {
            DebugBreak();
        }
        const SNavVertexLinks& VLinkData = itVData->second;
        if (VLinkData.dwOutEdgeIDs.size() || !VLinkData.dwInEdgeIDs.size())
            continue;
        BOOL bFree = TRUE;
        for (std::vector<DWORD>::const_iterator itEdge = VLinkData.dwInEdgeIDs.begin();
             itEdge != VLinkData.dwInEdgeIDs.end(); ++itEdge)
        {
            if (!m_avecEdge[1].at(*itEdge).IsFree())
            {
                bFree = FALSE;
                break;
            }
        }
        if (!bFree || !VLinkData.dwCellIDs.size())
            continue;
        for (std::vector<DWORD>::const_iterator itCell = VLinkData.dwCellIDs.begin();
             itCell != VLinkData.dwCellIDs.end(); ++itCell)
        {
            if (!m_vecCell.at(*itCell).IsFree())
            {
                bFree = FALSE;
                break;
            }
        }
        if (bFree)
            pState->mapMerge.insert(std::make_pair(dwVID, NAV_NO_ID));
    }

    // In key order: the partner of a vertex that has none yet.
    for (std::map<DWORD_PTR, DWORD>::iterator itMerge = pState->mapMerge.begin();
         itMerge != pState->mapMerge.end(); ++itMerge)
    {
        DWORD dwVIndex = (DWORD)itMerge->first;
        if (itMerge->second != NAV_NO_ID)
            continue;
        std::map<DWORD, SNavVertexLinks>::iterator itFind = pState->mapVLinks.find(dwVIndex);
        if (itFind == pState->mapVLinks.end()
            && !BSAssertDialog(NAVOBJ_LINE(2244, 2237), s_szRTNavMeshObjFile,
                               "itFind != mapVLinks.end()"))
        {
            DebugBreak();
        }
        SNavVertexLinks& VLinkData = itFind->second;
        if (!VLinkData.dwInEdgeIDs.size()
            && !BSAssertDialog(NAVOBJ_LINE(2247, 2240), s_szRTNavMeshObjFile,
                               "VLinkData.dwInEdgeIDs.size() > 0"))
        {
            DebugBreak();
        }
        Vector3* pV = &m_vecVertex.at(dwVIndex).vPos;
        float fMinDistSq = 0.0f;
        DWORD dwMinEdgeID = NAV_NO_ID;
        DWORD dwMergeVIndex = NAV_NO_ID;
        for (std::vector<DWORD>::iterator itEdge = VLinkData.dwInEdgeIDs.begin();
             itEdge != VLinkData.dwInEdgeIDs.end(); ++itEdge)
        {
            DWORD dwEdgeID = *itEdge;
            SNavBuildRecord3C* pEdge = &m_avecEdge[1].at(dwEdgeID);
            Vector3* pV2 = pEdge->GetVertex(0);
            if (pV2 == pV)
                pV2 = pEdge->GetVertex(1);
            std::map<DWORD_PTR, DWORD>::iterator itFindID = pState->mapVFindID.find((DWORD_PTR)pV2);
            if (itFindID == pState->mapVFindID.end()
                && !BSAssertDialog(NAVOBJ_LINE(2265, 2258), s_szRTNavMeshObjFile,
                                   "itFindID != mapVFindID.end()"))
            {
                DebugBreak();
            }
            DWORD dwVIndex2 = itFindID->second;
            std::map<DWORD_PTR, DWORD>::iterator itMerge2 = pState->mapMerge.find(dwVIndex2);
            if (itMerge2 == pState->mapMerge.end() || itMerge2->second != NAV_NO_ID)
                continue;

            // The middle of the edge (the sums stored as float, then * 0.5).
            float fSumX = pV2->x + pV->x;
            float fSumY = pV2->y + pV->y;
            float fSumZ = pV2->z + pV->z;
            Vector3 vMid;
            vMid.x = (float)(fSumX * 0.5);
            vMid.y = (float)(fSumY * 0.5);
            vMid.z = (float)(fSumZ * 0.5);

            std::map<DWORD, SNavVertexLinks>::iterator itFindV2 =
                pState->mapVLinks.find(dwVIndex2);
            if (itFindV2 == pState->mapVLinks.end()
                && !BSAssertDialog(NAVOBJ_LINE(2285, 2278), s_szRTNavMeshObjFile,
                                   "itFindV2 != mapVLinks.end()"))
            {
                DebugBreak();
            }
            SNavVertexLinks& LinkEdges2 = itFindV2->second;
            if (!LinkEdges2.dwInEdgeIDs.size()
                && !BSAssertDialog(NAVOBJ_LINE(2288, 2281), s_szRTNavMeshObjFile,
                                   "LinkEdges2.dwInEdgeIDs.size() > 0"))
            {
                DebugBreak();
            }
            if (!NavBuild_CollapseKeepsOrientation(&m_vecCell, &VLinkData.dwCellIDs, pEdge,
                                                   &vMid)
                || !NavBuild_CollapseKeepsOrientation(&m_vecCell, &LinkEdges2.dwCellIDs, pEdge,
                                                      &vMid)
                || !NavBuild_MoveKeepsMinAngles(&m_vecCell, &VLinkData.dwCellIDs, pEdge, pV,
                                                &vMid)
                || !NavBuild_MoveKeepsMinAngles(&m_vecCell, &LinkEdges2.dwCellIDs, pEdge, pV2,
                                                &vMid)
                || !NavBuild_CanCollapseEdge(&m_avecEdge[1], &m_avecEdge[0],
                                             &VLinkData.dwInEdgeIDs, pEdge, &vMid)
                || !NavBuild_CanCollapseEdge(&m_avecEdge[1], &m_avecEdge[0],
                                             &LinkEdges2.dwInEdgeIDs, pEdge, &vMid))
            {
                continue;
            }
            float fDX = pV->x - pV2->x;
            float fDY = pV->y - pV2->y;
            float fDZ = pV->z - pV2->z;
            float fDistSq = fDX * fDX + fDY * fDY + fDZ * fDZ;
            // fucom / fcom: a NaN is neither 0 nor below the minimum.
            if (fMinDistSq == 0.0f || fDistSq < fMinDistSq)
            {
                fMinDistSq = fDistSq;
                dwMinEdgeID = dwEdgeID;
                dwMergeVIndex = dwVIndex2;
            }
        }
        if (dwMinEdgeID == NAV_NO_ID)
            continue;

        // Both vertices move to the middle and name each other.
        Vector3* pV2 = &m_vecVertex.at(dwMergeVIndex).vPos;
        float fSumX = pV->x + pV2->x;
        float fSumY = pV2->y + pV->y;
        float fSumZ = pV2->z + pV->z;
        Vector3 vMid;
        vMid.x = (float)(fSumX * 0.5);
        vMid.y = (float)(fSumY * 0.5);
        vMid.z = (float)(fSumZ * 0.5);
        *pV2 = vMid;
        *pV = vMid;
        itMerge->second = dwMergeVIndex;
        std::map<DWORD_PTR, DWORD>::iterator itFindV2 = pState->mapMerge.find(dwMergeVIndex);
        if (itFindV2->second != NAV_NO_ID
            && !BSAssertDialog(NAVOBJ_LINE(2339, 2332), s_szRTNavMeshObjFile,
                               "(*itFindV2).second == -1"))
        {
            DebugBreak();
        }
        itFindV2->second = dwVIndex;
    }
}

int CRTNavMeshObj::CollapseRebuildVertices(SNavCollapseState* pState)
{
    // The count is taken at the start of the binary's function (nothing changes it before).
    pState->VNewMapsV.resize(m_vecVertex.size());
    std::vector<SNavObjVertex> vecNewVertex;
    DWORD dwVID = 0;
    for (std::vector<SNavObjVertex>::iterator it = m_vecVertex.begin(); it != m_vecVertex.end();
         ++it, ++dwVID)
    {
        std::map<DWORD_PTR, DWORD>::iterator itFind = pState->mapMerge.find(dwVID);
        if (itFind != pState->mapMerge.end())
        {
            DWORD dwMergeVIndex = itFind->second;
            if (dwVID == dwMergeVIndex
                && !BSAssertDialog(NAVOBJ_LINE(2370, 2363), s_szRTNavMeshObjFile,
                                   "dwVID != dwMergeVIndex"))
            {
                DebugBreak();
            }
            // The partner with the lower index keeps the vertex (unsigned: -1 keeps it too).
            if (dwVID > dwMergeVIndex)
            {
                DWORD dwNewIndex = pState->VNewMapsV.at(dwMergeVIndex);
                pState->VNewMapsV.at(dwVID) = dwNewIndex;
                continue;
            }
        }
        DWORD dwNewIndex = (DWORD)vecNewVertex.size();
        pState->VNewMapsV.at(dwVID) = dwNewIndex;
        vecNewVertex.push_back(*it);
    }

    int nRemoved = (int)m_vecVertex.size() - (int)vecNewVertex.size();
    if (!nRemoved)
        return 0;
    m_vecVertex.erase(m_vecVertex.begin(), m_vecVertex.end());
    // The binary passes an uninitialised SNavObjVertex as the fill value (sub_9BB2A0); every
    // element is overwritten below.
    m_vecVertex.resize(vecNewVertex.size());
    DWORD dwIndex = 0;
    for (std::vector<SNavObjVertex>::iterator it = vecNewVertex.begin();
         it != vecNewVertex.end(); ++it, ++dwIndex)
    {
        m_vecVertex.at(dwIndex) = *it;
    }
    vecNewVertex.erase(vecNewVertex.begin(), vecNewVertex.end());
    return nRemoved;
}

void CRTNavMeshObj::CollapseRebuildEdges(SNavCollapseState* pState,
                                         std::vector<SNavEdgeIdData>* pEdgeIdDatas)
{
    SNavEdgeIdData zero = { { 0, 0 }, 0 };
    pEdgeIdDatas->resize(m_avecEdge[1].size(), zero);
    for (int nVec = 0; nVec < 2; ++nVec)
    {
        DWORD dwEdgeID = 0;
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[nVec].begin();
             it != m_avecEdge[nVec].end(); ++it, ++dwEdgeID)
        {
            Vector3* pV1 = it->GetVertex(1);
            Vector3* pV0 = it->GetVertex(0);
            std::map<DWORD_PTR, DWORD>::iterator itFind1 = pState->mapVFindID.find((DWORD_PTR)pV0);
            std::map<DWORD_PTR, DWORD>::iterator itFind2 = pState->mapVFindID.find((DWORD_PTR)pV1);
            if (itFind1 == pState->mapVFindID.end()
                && !BSAssertDialog(NAVOBJ_LINE(2414, 2407), s_szRTNavMeshObjFile,
                                   "itFind1 != mapVFindID.end()"))
            {
                DebugBreak();
            }
            if (itFind2 == pState->mapVFindID.end()
                && !BSAssertDialog(NAVOBJ_LINE(2415, 2408), s_szRTNavMeshObjFile,
                                   "itFind2 != mapVFindID.end()"))
            {
                DebugBreak();
            }
            if (itFind1->second >= pState->VNewMapsV.size()
                && !BSAssertDialog(NAVOBJ_LINE(2417, 2410), s_szRTNavMeshObjFile,
                                   "(*itFind1).second < VNewMapsV.size()"))
            {
                DebugBreak();
            }
            if (itFind2->second >= pState->VNewMapsV.size()
                && !BSAssertDialog(NAVOBJ_LINE(2418, 2411), s_szRTNavMeshObjFile,
                                   "(*itFind2).second < VNewMapsV.size()"))
            {
                DebugBreak();
            }
            DWORD dwNewV0 = pState->VNewMapsV.at(itFind1->second);
            DWORD dwNewV1 = pState->VNewMapsV.at(itFind2->second);
            if (nVec == 1)
            {
                pEdgeIdDatas->at(dwEdgeID).adwVertex[0] = dwNewV0;
                pEdgeIdDatas->at(dwEdgeID).adwVertex[1] = dwNewV1;
                pEdgeIdDatas->at(dwEdgeID).dwNewIndex = NAV_NO_ID;
            }
            SNavObjVertex* pVertex0 = &m_vecVertex.at(dwNewV0);
            SNavObjVertex* pVertex1 = &m_vecVertex.at(dwNewV1);
            it->SetVertices(&pVertex0->vPos, &pVertex1->vPos);
        }
    }

    // The inner edges again: the collapsed ones (both corners one vertex) and the second of two
    // with the same corners (either way round) are left out.
    std::vector<SNavBuildRecord3C> vecEdgeCopy;
    vecEdgeCopy.resize(m_avecEdge[1].size());
    DWORD dwIndex = 0;
    for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[1].begin();
         it != m_avecEdge[1].end(); ++it, ++dwIndex)
    {
        vecEdgeCopy.at(dwIndex) = *it;
    }
    m_avecEdge[1].erase(m_avecEdge[1].begin(), m_avecEdge[1].end());
    dwIndex = 0;
    for (std::vector<SNavEdgeIdData>::iterator it = pEdgeIdDatas->begin();
         it != pEdgeIdDatas->end(); ++it, ++dwIndex)
    {
        DWORD dwV0 = it->adwVertex[0];
        DWORD dwV1 = it->adwVertex[1];
        if (dwV0 == dwV1)
        {
            it->dwNewIndex = NAV_NO_ID;
            continue;
        }
        const SNavEdgeIdData* pSame = NULL;
        for (DWORD dwPrev = 0; dwPrev < dwIndex; ++dwPrev)
        {
            const SNavEdgeIdData& prev = pEdgeIdDatas->at(dwPrev);
            if (prev.dwNewIndex != NAV_NO_ID
                && ((dwV0 == prev.adwVertex[0] && dwV1 == prev.adwVertex[1])
                    || (dwV0 == prev.adwVertex[1] && dwV1 == prev.adwVertex[0])))
            {
                pSame = &prev;
                break;
            }
        }
        if (pSame)
        {
            it->dwNewIndex = pSame->dwNewIndex;
            continue;
        }
        it->dwNewIndex = (DWORD)m_avecEdge[1].size();
        m_avecEdge[1].push_back(vecEdgeCopy.at(dwIndex));
    }
    vecEdgeCopy.erase(vecEdgeCopy.begin(), vecEdgeCopy.end());
}

void CRTNavMeshObj::CollapseRebuildCells(SNavCollapseState* pState,
                                         const std::vector<SNavEdgeIdData>* pEdgeIdDatas)
{
    std::vector<SNavCellIdData> CellIdDatas;
    SNavCellIdData zero;
    memset(&zero, 0, sizeof(zero));
    CellIdDatas.resize(m_vecCell.size(), zero);
    std::vector<CRTNavCellTri> vecCellCopy;
    vecCellCopy.resize(m_vecCell.size());

    DWORD dwCellID = 0;
    for (std::vector<CRTNavCellTri>::iterator itCell = m_vecCell.begin();
         itCell != m_vecCell.end(); ++itCell, ++dwCellID)
    {
        Vector3* pV1 = itCell->GetVertex(1);
        Vector3* pV2 = itCell->GetVertex(2);
        Vector3* pV0 = itCell->GetVertex(0);
        std::map<DWORD_PTR, DWORD>::iterator itFind1 = pState->mapVFindID.find((DWORD_PTR)pV0);
        std::map<DWORD_PTR, DWORD>::iterator itFind2 = pState->mapVFindID.find((DWORD_PTR)pV1);
        std::map<DWORD_PTR, DWORD>::iterator itFind3 = pState->mapVFindID.find((DWORD_PTR)pV2);
        if (itFind1 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2520, 2513), s_szRTNavMeshObjFile,
                               "itFind1 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        if (itFind2 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2521, 2514), s_szRTNavMeshObjFile,
                               "itFind2 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        if (itFind3 == pState->mapVFindID.end()
            && !BSAssertDialog(NAVOBJ_LINE(2522, 2515), s_szRTNavMeshObjFile,
                               "itFind3 != mapVFindID.end()"))
        {
            DebugBreak();
        }
        if (itFind1->second >= pState->VNewMapsV.size()
            && !BSAssertDialog(NAVOBJ_LINE(2524, 2517), s_szRTNavMeshObjFile,
                               "(*itFind1).second < VNewMapsV.size()"))
        {
            DebugBreak();
        }
        if (itFind2->second >= pState->VNewMapsV.size()
            && !BSAssertDialog(NAVOBJ_LINE(2525, 2518), s_szRTNavMeshObjFile,
                               "(*itFind2).second < VNewMapsV.size()"))
        {
            DebugBreak();
        }
        if (itFind3->second >= pState->VNewMapsV.size()
            && !BSAssertDialog(NAVOBJ_LINE(2526, 2519), s_szRTNavMeshObjFile,
                               "(*itFind3).second < VNewMapsV.size()"))
        {
            DebugBreak();
        }
        DWORD dwNewV0 = pState->VNewMapsV.at(itFind1->second);
        DWORD dwNewV1 = pState->VNewMapsV.at(itFind2->second);
        DWORD dwNewV2 = pState->VNewMapsV.at(itFind3->second);
        SNavCellIdData& data = CellIdDatas.at(dwCellID);
        data.adwVertex[0] = dwNewV0;
        data.adwVertex[1] = dwNewV1;
        data.adwVertex[2] = dwNewV2;
        data.dwNewIndex = NAV_NO_ID;
        data.byOuter = 0;
        SNavObjVertex* pVertex0 = &m_vecVertex.at(dwNewV0);
        SNavObjVertex* pVertex1 = &m_vecVertex.at(dwNewV1);
        SNavObjVertex* pVertex2 = &m_vecVertex.at(dwNewV2);
        itCell->SetVertices(&pVertex0->vPos, &pVertex1->vPos, &pVertex2->vPos);

        // The sides: an inner edge takes its rebuilt address (0 when it collapsed); a side not
        // in mapEdgeID (an outline edge) keeps its value and marks the cell.
        DWORD_PTR adwSide[3];
        for (int nSide = 0; nSide < 3; ++nSide)
        {
            adwSide[nSide] = itCell->GetSideValue(nSide);
            DWORD dwNewEdge = NAV_NO_ID;
            std::map<DWORD_PTR, DWORD>::iterator itFind = pState->mapEdgeID.find(adwSide[nSide]);
            if (itFind == pState->mapEdgeID.end())
            {
                data.byOuter = 1;
            }
            else
            {
                if (itFind->second >= pEdgeIdDatas->size()
                    && !BSAssertDialog(NAVOBJ_LINE(2562, 2555), s_szRTNavMeshObjFile,
                                       "(*itFind).second < EdgeIdDatas.size()"))
                {
                    DebugBreak();
                }
                dwNewEdge = pEdgeIdDatas->at(itFind->second).dwNewIndex;
                if (dwNewEdge == NAV_NO_ID)
                    adwSide[nSide] = 0;
                else
                    adwSide[nSide] = (DWORD_PTR)&m_avecEdge[1].at(dwNewEdge);
            }
            data.adwEdge[nSide] = dwNewEdge;
        }
        itCell->SetSides(adwSide[0], adwSide[1], adwSide[2]);
        vecCellCopy.at(dwCellID) = *itCell;
    }

    // The cells again: a marked cell is always kept; another one only with three different
    // inner edges and three different corners, and not when an earlier kept cell has the same
    // corners (NavBuild_SameCorners, see BUG(GS-1970)).
    m_vecCell.clear();
    dwCellID = 0;
    for (std::vector<SNavCellIdData>::iterator it = CellIdDatas.begin();
         it != CellIdDatas.end(); ++it, ++dwCellID)
    {
        if (!it->byOuter)
        {
            DWORD dwE0 = it->adwEdge[0];
            DWORD dwE1 = it->adwEdge[1];
            DWORD dwE2 = it->adwEdge[2];
            if (dwE0 == NAV_NO_ID || dwE1 == NAV_NO_ID || dwE2 == NAV_NO_ID || dwE0 == dwE1
                || dwE1 == dwE2 || dwE2 == dwE0)
            {
                continue;
            }
            DWORD dwV0 = it->adwVertex[0];
            DWORD dwV1 = it->adwVertex[1];
            DWORD dwV2 = it->adwVertex[2];
            if (dwV0 == NAV_NO_ID || dwV0 == dwV1 || dwV1 == dwV2 || dwV2 == dwV0)
                continue;
            const SNavCellIdData* pSame = NULL;
            for (DWORD dwPrev = 0; dwPrev < dwCellID; ++dwPrev)
            {
                const SNavCellIdData& prev = CellIdDatas.at(dwPrev);
                if (prev.dwNewIndex != NAV_NO_ID
                    && NavBuild_SameCorners(prev.adwVertex[0], prev.adwVertex[1],
                                            prev.adwVertex[2], dwV0, dwV1, dwV2))
                {
                    pSame = &prev;
                    break;
                }
            }
            if (pSame)
            {
                it->dwNewIndex = pSame->dwNewIndex;
                continue;
            }
        }
        it->dwNewIndex = (DWORD)m_vecCell.size();
        m_vecCell.push_back(vecCellCopy.at(dwCellID));
    }
    vecCellCopy.clear();
}

void CRTNavMeshObj::CollapseRelinkCells()
{
    for (int nVec = 0; nVec < 2; ++nVec)
    {
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[nVec].begin();
             it != m_avecEdge[nVec].end(); ++it)
        {
            it->SetCells(NULL, NULL);
        }
    }

    DWORD dwCellID = 0;
    for (std::vector<CRTNavCellTri>::iterator itCell = m_vecCell.begin();
         itCell != m_vecCell.end(); ++itCell, ++dwCellID)
    {
        // CGObj::SetField_0x8 (cell in eax, value in ecx; a shared setter body): the index.
        itCell->m_dw08 = dwCellID;
        for (int nSide = 0; nSide < 3; ++nSide)
        {
            // A side of a kept cell is an edge (a 0 side, a collapsed edge, only in a cell with
            // an outline side, which the merge rules exclude; the binary would crash there).
            SNavBuildRecord3C* pEdge = (SNavBuildRecord3C*)itCell->GetSideValue(nSide);
            CRTNavCellTri* pCell1 = pEdge->GetCell(0);
            CRTNavCellTri* pCell2 = pEdge->GetCell(1);
            if (!pCell1)
            {
                pEdge->SetCells(&*itCell, pCell2);
            }
            else
            {
                if (pCell2 && !BSAssertDialog(NAVOBJ_LINE(2681, 2674), s_szRTNavMeshObjFile,
                                              "pCell2 == NULL"))
                    DebugBreak();
                pEdge->SetCells(pCell1, &*itCell);
            }
        }
    }

    for (int nVec = 0; nVec < 2; ++nVec)
    {
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[nVec].begin();
             it != m_avecEdge[nVec].end(); ++it)
        {
            if (nVec == 0)
            {
                if (it->GetCellCount() != 1
                    && !BSAssertDialog(NAVOBJ_LINE(2699, 2692), s_szRTNavMeshObjFile,
                                       "edge.GetLinkedCellCount() == 1"))
                {
                    DebugBreak();
                }
            }
            else if (nVec == 1)
            {
                if (it->GetCellCount() != 2
                    && !BSAssertDialog(NAVOBJ_LINE(2703, 2696), s_szRTNavMeshObjFile,
                                       "edge.GetLinkedCellCount() == 2"))
                {
                    DebugBreak();
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// The edge search of the object mesh (chunk 69)

// 0xD67DDC
Vector3 g_vNavObjEdgeHit;

// sub_9B58D0
int CRTNavCellTri::ClassifyPointXZ(const Point2D* pPoint)
{
    float fX = pPoint->x;
    float fZ = pPoint->z;
    const NavTriangle* pTri = GetTriangle();
    float fZero = 0.0f * 0.0f;

    float fEdgeX = pTri->v[1].x - pTri->v[0].x;
    float fEdgeZ = pTri->v[1].z - pTri->v[0].z;
    float fNormX = fEdgeZ - fZero;
    float fNormZ = fZero - fEdgeX;
    float fDX = fX - pTri->v[0].x;
    float fDZ = fZ - pTri->v[0].z;
    float fSide0 = fDZ * fNormZ + fDX * fNormX;
    if (fSide0 < 0.0f)
        return -1;

    fEdgeX = pTri->v[2].x - pTri->v[1].x;
    fEdgeZ = pTri->v[2].z - pTri->v[1].z;
    fNormX = fEdgeZ - fZero;
    fNormZ = fZero - fEdgeX;
    fDX = fX - pTri->v[1].x;
    fDZ = fZ - pTri->v[1].z;
    float fSide1 = fDZ * fNormZ + fDX * fNormX;
    if (fSide1 < 0.0f)
        return -1;

    fEdgeX = pTri->v[0].x - pTri->v[2].x;
    fEdgeZ = pTri->v[0].z - pTri->v[2].z;
    fNormX = fEdgeZ - fZero;
    fNormZ = fZero - fEdgeX;
    fDX = fX - pTri->v[2].x;
    fDZ = fZ - pTri->v[2].z;
    float fSide2 = fDZ * fNormZ + fDX * fNormX;
    if (fSide2 < 0.0f)
        return -1;

    return 0.0f != fSide0 && 0.0f != fSide1 && fSide2 != 0.0f;
}

// The CLAMP() of the grid indexes (lines 720 / 721 / 723 / 724): with an empty dimension the
// log, 0, and then the upper bound still applies (the index becomes count - 1, negative).
static int ClampGridIndex(int nValue, int nCount, int nLine)
{
    if (nCount - 1 >= 0)
    {
        if (nValue < 0)
            return 0;
    }
    else
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d", 0.0,
                     (double)nCount - 1.0, s_szRTNavMeshObjFile, nLine);
        nValue = 0;
    }
    if (nValue >= nCount - 1)
        nValue = nCount - 1;
    return nValue;
}

// sub_9B4D30
CRTNavCellTri* CRTNavMeshObj::FindEdgeCross(const Vector3* pFrom, CRTNavCellTri* pCell,
                                            Vector3* pTo, DWORD* pdwFlags, int nMode)
{
    int nMinX = (int)((pTo->x - m_Grid.fOriginX) / 100.0);
    int nMinZ = (int)((pTo->z - m_Grid.fOriginZ) / 100.0);
    float fFromZ = pFrom->z - m_Grid.fOriginZ;
    int nMaxX = (int)((pFrom->x - m_Grid.fOriginX) / 100.0);
    int nMaxZ = (int)(fFromZ / 100.0);
    nMinX = ClampGridIndex(nMinX, m_Grid.nWidth, 720);
    nMinZ = ClampGridIndex(nMinZ, m_Grid.nHeight, 721);
    nMaxX = ClampGridIndex(nMaxX, m_Grid.nWidth, 723);
    nMaxZ = ClampGridIndex(nMaxZ, m_Grid.nHeight, 724);
    if (nMinX > nMaxX)
    {
        int nSwap = nMinX;
        nMinX = nMaxX;
        nMaxX = nSwap;
    }
    if (nMinZ > nMaxZ)
    {
        int nSwap = nMinZ;
        nMinZ = nMaxZ;
        nMaxZ = nSwap;
    }

    SNavBuildRecord3C* pBest = NULL;
    float fBest = 0.0f;
    Point2D ptBest;
    Line2D segment;
    segment.p0.x = pTo->x;
    segment.p0.z = pTo->z;
    segment.p1.x = pFrom->x;
    segment.p1.z = pFrom->z;
    for (int z = nMinZ; z <= nMaxZ; ++z)
    {
        for (int x = nMinX; x <= nMaxX; ++x)
        {
            if (x < 0 || z < 0 || x >= m_Grid.nWidth || z >= m_Grid.nHeight)
                continue;
            size_t nIndex = (size_t)(x + z * m_Grid.nWidth);
            if (nIndex >= m_Grid.vecCell.size())
                continue;
            std::vector<SNavObjGridEdge>& vecEdges = m_Grid.vecCell[nIndex];
            for (std::vector<SNavObjGridEdge>::iterator it = vecEdges.begin();
                 it != vecEdges.end(); ++it)
            {
                SNavBuildRecord3C* pEdge = it->pEdge;
                if (pEdge->byKind & 0x10)
                    continue;
                pEdge->GetLine();
                Point2D ptHit;
                if (Line2D_Intersect(pEdge->GetLine(), &ptHit, &segment) != 2)
                    continue;
                float fDX = pTo->x - ptHit.x;
                float fDZ = pTo->z - ptHit.z;
                float fDist = fDZ * fDZ + fDX * fDX;
                if (!pBest || fBest > fDist)
                {
                    fBest = fDist;
                    pBest = pEdge;
                    ptBest = ptHit;
                }
            }
        }
    }
    if (!pBest)
        return pCell;

    CRTNavCellTri* pCell0 = pBest->GetCell(0);
    if (pBest->byUsed & 0xC0)
    {
        DWORD dwResult = DispatchEdgeEvent(pBest->byUsed & 0x3F, pBest->byUsed >> 6, -1,
                                           (int)pCell0->m_dw08);
        if (dwResult & 0x10000001)
        {
            *pdwFlags |= dwResult;
            return NULL;
        }
    }
    if (pBest->byKind & 0x80)
    {
        *pdwFlags |= 0x80;
        if (m_dwFlags98 & 8)
            *pdwFlags |= 0x100;
        g_vNavObjEdgeHit.x = ptBest.x;
        g_vNavObjEdgeHit.z = ptBest.z;
        pCell0->CalcHeight(&g_vNavObjEdgeHit);
    }
    if (pBest->byKind & 0x20)
        *pdwFlags |= 8;
    if ((pBest->byKind & 1) && nMode == 1)
    {
        const Vector3* pV0 = pBest->GetVertex(0);
        float fDX0 = pV0->x - ptBest.x;
        float fDZ0 = pBest->GetVertex(0)->z - ptBest.z;
        float fDist0 = fDZ0 * fDZ0 + fDX0 * fDX0;
        float fDX1 = pBest->GetVertex(1)->x - ptBest.x;
        float fDZ1 = pBest->GetVertex(1)->z - ptBest.z;
        float fDist1 = fDZ1 * fDZ1 + fDX1 * fDX1;
        const Vector3* pCorner = fDist1 <= fDist0 ? pBest->GetVertex(1) : pBest->GetVertex(0);
        // The vertex array element of the object mesh goes on after the position: two floats
        // +0C / +10 (an X-Z direction); its type comes with the builder (chunk 106).
        const float* pfCorner = (const float*)pCorner;
        float fStepX = pfCorner[3] * 0.01f;
        float fStepZ = 0.01f * pfCorner[4];
        pTo->x = ptBest.x + fStepX;
        pTo->z = ptBest.z + fStepZ;
        *pdwFlags |= 1;
        return pCell;
    }
    if (pCell0->m_by8B & 0xC0)
    {
        DWORD dwResult = DispatchEdgeEvent(pCell0->m_by8B & 0x3F, pCell0->m_by8B >> 6, -1,
                                           (int)pCell0->m_dw08);
        if (dwResult & 0x10000001)
        {
            *pdwFlags |= dwResult;
            return NULL;
        }
    }
    *pdwFlags |= 4;
    pCell0->StepToCenter(&ptBest);
    pTo->x = ptBest.x;
    pTo->z = ptBest.z;
    return pCell0;
}

// ---------------------------------------------------------------------------------------------
// Chunk 85

namespace
{

// The squared distances of the builder's corner checks: the differences and the sum are stored
// as float (the order of the products as in the binary), the limit is the double 0.0001.
inline float CornerDistSqXY(const Vector3* pA, const Vector3* pB)
{
    float fX = pA->x - pB->x;
    float fY = pA->y - pB->y;
    float fZ = pA->z - pB->z;
    float fDist = fX * fX + fY * fY + fZ * fZ;
    return fDist;
}

inline float CornerDistSqYX(const Vector3* pA, const Vector3* pB)
{
    float fX = pA->x - pB->x;
    float fY = pA->y - pB->y;
    float fZ = pA->z - pB->z;
    float fDist = fY * fY + fX * fX + fZ * fZ;
    return fDist;
}

// dbl_B45F28: the float 0.0001 widened to double (0.00009999999747378752).
const double NAV_CORNER_EPSILON = (double)0.0001f;

}  // namespace

// sub_9BA0E0
BOOL CRTNavMeshObj::IsEdgeUnique(const SNavBuildRecord3C* pEdge, int nVector, int nIndex)
{
    Vector3* pEdge0 = pEdge->GetVertex(0);
    Vector3* pEdge1 = pEdge->GetVertex(1);
    for (int nVec = 0; nVec < 2; ++nVec)
    {
        const std::vector<SNavBuildRecord3C>& vecEdge = m_avecEdge[nVec];
        int nPos = 0;
        for (std::vector<SNavBuildRecord3C>::const_iterator it = vecEdge.begin();
             it != vecEdge.end(); ++it, ++nPos)
        {
            if (nVector == nVec && nIndex == nPos)
                continue;
            Vector3* pOther0 = it->GetVertex(0);
            Vector3* pOther1 = it->GetVertex(1);
            if (CornerDistSqXY(pEdge0, pOther0) < NAV_CORNER_EPSILON
                && CornerDistSqYX(pEdge1, pOther1) < NAV_CORNER_EPSILON)
            {
                return FALSE;
            }
            if (CornerDistSqYX(pEdge0, pOther1) < NAV_CORNER_EPSILON
                && CornerDistSqYX(pEdge1, pOther0) < NAV_CORNER_EPSILON)
            {
                return FALSE;
            }
        }
    }
    return TRUE;
}

// sub_9B30B0. The vectors are emptied with erase(begin, end) as in the binary.
void CRTNavMeshObj::ResetForPool(int nValue)
{
    if (nValue)
        return;
    m_pLinkedMesh = NULL;
    m_vecVertex.erase(m_vecVertex.begin(), m_vecVertex.end());
    for (int i = 0; i < 2; ++i)
        m_avecEdge[i].erase(m_avecEdge[i].begin(), m_avecEdge[i].end());
    m_vecCell.erase(m_vecCell.begin(), m_vecCell.end());
    m_Grid.vecCell.clear();
    m_vecEventName.erase(m_vecEventName.begin(), m_vecEventName.end());
    m_vecEvent.erase(m_vecEvent.begin(), m_vecEvent.end());
    m_by94 = 0;
    m_nType = 2;
}

// ---------------------------------------------------------------------------------------------
// Construction (chunk 106)

// 0x9B2E10
CRTNavMeshObj::CRTNavMeshObj()
{
    m_nType = 2;
    m_by94 = 0;
    m_dwFlags98 = 0;
}

// 0x9B2F20. The members are then destroyed in reverse order (event entries, names, grid, cells,
// edges, vertices) and the base.
CRTNavMeshObj::~CRTNavMeshObj()
{
    m_pLinkedMesh = NULL;
    m_vecVertex.clear();
    for (int i = 0; i < 2; ++i)
        m_avecEdge[i].clear();
    m_vecCell.clear();
    m_Grid.vecCell.clear();
}

// ---------------------------------------------------------------------------------------------
// Events

// sub_9B4CD0
DWORD CRTNavMeshObj::DispatchEdgeEvent(BYTE byIndex, BYTE byKind, int nA, int nB)
{
    SNavCallBack2* pInfo = m_vecEvent.at(byIndex);
    if ((byKind & 1) && nA < nB)
        return CRegionManagerBody::DispatchZoneEvent(pInfo, 1);
    if ((byKind & 2) && nA > nB)
        return CRegionManagerBody::DispatchZoneEvent(pInfo, 0);
    return 0;
}

// sub_9B49E0. The binary walks the vectors with checked iterators.
BOOL CRTNavMeshObj::HasEdgeEvents()
{
    for (int i = 0; i < 2; ++i)
    {
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[i].begin();
             it != m_avecEdge[i].end(); ++it)
        {
            if (it->byUsed)
                return TRUE;
        }
    }
    return FALSE;
}

// sub_9B4A40
BOOL CRTNavMeshObj::HasCellEvents()
{
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end();
         ++it)
    {
        if (it->m_by8B)
            return TRUE;
    }
    return FALSE;
}

#ifdef SRO_CLIENT
// sro_client 0x44A3A0 (client only).
BOOL __stdcall CRTNavMeshObj::ClearEvents(CRTNavMeshObj* pMesh)
{
    if (g_pRegionManager->GetMemberC4()
        && !BSAssertDialog(569, s_szRTNavMeshObjFile, "REGIONMGR.IsEnableRegist() == FALSE"))
    {
        DebugBreak();
    }
    pMesh->m_vecEventName.erase(pMesh->m_vecEventName.begin(), pMesh->m_vecEventName.end());
    for (int i = 0; i < 2; ++i)
    {
        std::vector<SNavBuildRecord3C>& vecEdge = pMesh->m_avecEdge[i];
        for (std::vector<SNavBuildRecord3C>::iterator it = vecEdge.begin(); it != vecEdge.end();
             ++it)
        {
            it->byUsed = 0;
        }
    }
    for (std::vector<CRTNavCellTri>::iterator it = pMesh->m_vecCell.begin();
         it != pMesh->m_vecCell.end(); ++it)
    {
        it->m_by8B = 0;
    }
    return TRUE;
}

// sro_client 0x44C7D0 (client only). The element of the work vector (16 bytes, named after the
// assert text "VNormalDatas"): the sum of the edge normals and their count.
BOOL __stdcall CRTNavMeshObj::ComputeVertexDirections(CRTNavMeshObj* pMesh)
{
    struct VNormalData
    {
        Vector3 vSum;       // +00
        int     nCount;     // +0C
    };

    if (pMesh->m_vecVertex.empty())
        return FALSE;
    const SNavObjVertex* pFirst = &pMesh->m_vecVertex[0];
    std::vector<VNormalData> VNormalDatas(pMesh->m_vecVertex.size());
    for (std::vector<VNormalData>::iterator it = VNormalDatas.begin(); it != VNormalDatas.end();
         ++it)
    {
        it->nCount = 0;
        it->vSum.z = 0.0f;
        it->vSum.y = 0.0f;
        it->vSum.x = 0.0f;
    }

    std::vector<SNavBuildRecord3C>& vecEdge = pMesh->m_avecEdge[0];
    for (std::vector<SNavBuildRecord3C>::iterator it = vecEdge.begin(); it != vecEdge.end(); ++it)
    {
        Vector3* pV1 = it->GetVertex(0);
        Vector3* pV2 = it->GetVertex(1);
        CRTNavCellTri* pCell = it->GetOtherCell(NULL);
        Vector3* pA = pCell->GetVertex(0);
        Vector3* pB = pCell->GetVertex(1);
        Vector3* pC = pCell->GetVertex(2);
        // The cell's centre and the edge's middle in the X-Z plane.
        float fSumX = pB->x + pA->x;
        float fSumZ = pB->z + pA->z;
        float fCenterX = (float)((pC->x + fSumX) / 3.0);
        float fCenterZ = (float)((pC->z + fSumZ) / 3.0);
        float fMidX = (float)((pV2->x + pV1->x) * 0.5);
        float fMidZ = (float)(0.5 * (pV2->z + pV1->z));
        Vector3 vToCenter;
        vToCenter.x = fCenterX - fMidX;
        vToCenter.z = fCenterZ - fMidZ;
        vToCenter.y = 0.0f;
        vToCenter.Normalize();
        // The edge (x, 0, z) crossed with the up vector (0, 1, 0).
        float fDX = pV1->x - pV2->x;
        float fDZ = pV1->z - pV2->z;
        Vector3 vNormal;
        vNormal.x = 0.0f * 0.0f - fDZ;
        vNormal.y = fDZ * 0.0f - 0.0f * fDX;
        vNormal.z = fDX - 0.0f * 0.0f;
        vNormal.Normalize();
        if (Vector3::Angle(&vNormal, &vToCenter) <= 1.570796370506287)
        {
            vNormal.x = vNormal.x * -1.0f;
            vNormal.y = vNormal.y * -1.0f;
            vNormal.z = -1.0f * vNormal.z;
        }
        size_t dwVID1 = (int)((const SNavObjVertex*)pV1 - pFirst);
        size_t dwVID2 = (int)((const SNavObjVertex*)pV2 - pFirst);
        if (dwVID1 >= VNormalDatas.size()
            && !BSAssertDialog(1898, s_szRTNavMeshObjFile, "dwVID1 < VNormalDatas.size()"))
        {
            DebugBreak();
        }
        if (dwVID2 >= VNormalDatas.size()
            && !BSAssertDialog(1899, s_szRTNavMeshObjFile, "dwVID2 < VNormalDatas.size()"))
        {
            DebugBreak();
        }
        VNormalData& data1 = VNormalDatas[dwVID1];
        ++data1.nCount;
        data1.vSum.x = vNormal.x + data1.vSum.x;
        data1.vSum.y = vNormal.y + data1.vSum.y;
        data1.vSum.z = data1.vSum.z + vNormal.z;
        VNormalData& data2 = VNormalDatas[dwVID2];
        ++data2.nCount;
        data2.vSum.x = data2.vSum.x + vNormal.x;
        data2.vSum.y = vNormal.y + data2.vSum.y;
        data2.vSum.z = data2.vSum.z + vNormal.z;
    }

    size_t i = 0;
    for (std::vector<SNavObjVertex>::iterator it = pMesh->m_vecVertex.begin();
         it != pMesh->m_vecVertex.end(); ++it, ++i)
    {
        if (VNormalDatas[i].nCount)
        {
            float fCount = (float)VNormalDatas[i].nCount;
            float fX = VNormalDatas[i].vSum.x / fCount;
            float fZ = VNormalDatas[i].vSum.z / fCount;
            float fLength = (float)sqrt(fZ * fZ + fX * fX);
            float fScale = fLength > 0.0 ? (float)(1.0 / fLength) : 0.0f;
            it->afDir[0] = fScale * fX;
            it->afDir[1] = fScale * fZ;
        }
        else
        {
            it->afDir[0] = 1.0f;
            it->afDir[1] = 0.0f;
        }
    }
    return TRUE;
}
#endif

// ---------------------------------------------------------------------------------------------
// Saving

namespace
{

// The index of a corner in the vertex vector (the byte distance divided by 20, as an int).
inline WORD VertexIndex(const Vector3* pPos, const SNavObjVertex* pFirst)
{
    return (WORD)(((const BYTE*)pPos - (const BYTE*)pFirst) / (int)sizeof(SNavObjVertex));
}

#pragma pack(push, 1)
// The record of a cell (8 bytes) and of an edge (9 bytes) as Save writes them.
struct SNavObjCellRecord
{
    WORD    awVertex[3];
    WORD    w20;
};

struct SNavObjEdgeRecord
{
    WORD    awVertex[2];
    WORD    awCell[2];
    BYTE    byKind;
};
#pragma pack(pop)

}  // namespace

// sub_9B3480
void SNavObjGrid::Save(CJArchiveFm* pArchive) const
{
    pArchive->WriteValue(fOriginX);
    pArchive->WriteValue(fOriginZ);
    pArchive->WriteValue(nWidth);
    pArchive->WriteValue(nHeight);
    pArchive->WriteValue((int)vecCell.size());
    for (std::vector<std::vector<SNavObjGridEdge> >::const_iterator itCell = vecCell.begin();
         itCell != vecCell.end(); ++itCell)
    {
        pArchive->WriteValue((int)itCell->size());
        for (std::vector<SNavObjGridEdge>::const_iterator it = itCell->begin();
             it != itCell->end(); ++it)
        {
            pArchive->WriteValue(it->w04);
        }
    }
}

// sub_9B43B0. The elements are read through checked iterators / at() as in the binary.
int CRTNavMeshObj::Save(SNavObjFileHeader* pHeader, CJArchiveFm* pArchive, CMapLoader* pLoader)
{
    if (HasEdgeEvents())
        pHeader->dwFlags |= 1;
    else
        pHeader->dwFlags &= ~1;
    if (HasCellEvents())
        pHeader->dwFlags |= 2;
    else
        pHeader->dwFlags &= ~2;
    if (m_vecEventName.size())
        pHeader->dwFlags |= 4;
    else
        pHeader->dwFlags &= ~4;

    pArchive->WriteValue((int)m_vecVertex.size());
    for (std::vector<SNavObjVertex>::iterator it = m_vecVertex.begin(); it != m_vecVertex.end();
         ++it)
    {
        BYTE byDir = pLoader->FindDirection(it->afDir);
        pArchive->WriteValue(it->vPos);
        pArchive->WriteValue(byDir);
    }

    int nCellCount = (int)m_vecCell.size();
    pArchive->WriteValue(nCellCount);
    const SNavObjVertex* pFirst = &m_vecVertex.at(0);
    char byEvent = 0;
    for (int i = 0; i < nCellCount; ++i)
    {
        CRTNavCellTri& cell = m_vecCell.at(i);
        SNavObjCellRecord record;
        record.awVertex[0] = VertexIndex(cell.GetVertex(0), pFirst);
        record.awVertex[1] = VertexIndex(cell.GetVertex(1), pFirst);
        record.awVertex[2] = VertexIndex(cell.GetVertex(2), pFirst);
        record.w20 = cell.m_w20;
        pArchive->Write((const char*)&record, sizeof(record));
        if (pHeader->dwFlags & 2)
        {
            byEvent = (char)cell.m_by8B;
            pArchive->Write(&byEvent, 1);
        }
    }

    for (int nVec = 0; nVec < 2; ++nVec)
    {
        std::vector<SNavBuildRecord3C>& vecEdge = m_avecEdge[nVec];
        pArchive->WriteValue((int)vecEdge.size());
        for (std::vector<SNavBuildRecord3C>::iterator it = vecEdge.begin(); it != vecEdge.end();
             ++it)
        {
            SNavObjEdgeRecord record;
            record.awVertex[0] = VertexIndex(it->GetVertex(0), pFirst);
            record.awVertex[1] = VertexIndex(it->GetVertex(1), pFirst);
            CRTNavCellTri* pCell1 = it->GetCell(1);
            record.awCell[0] = (WORD)it->GetCell(0)->m_dw08;
            record.awCell[1] = pCell1 ? (WORD)pCell1->m_dw08 : 0xFFFF;
            record.byKind = it->byKind;
            pArchive->Write((const char*)&record, sizeof(record));
            if (pHeader->dwFlags & 1)
            {
                byEvent = (char)it->byUsed;
                pArchive->Write(&byEvent, 1);
            }
        }
    }

    if (pHeader->dwFlags & 4)
    {
        if (g_pRegionManager->GetMemberC4()
            && !BSAssertDialog(457, s_szRTNavMeshObjFile, "REGIONMGR.IsEnableRegist() == FALSE"))
        {
            DebugBreak();
        }
        pArchive->WriteValue((int)m_vecEventName.size());
        for (std::vector<std::string>::iterator it = m_vecEventName.begin();
             it != m_vecEventName.end(); ++it)
        {
            const char* pszName = it->c_str();
            int nLength = lstrlenA(pszName);
            pArchive->Write((const char*)&nLength, 4);
            pArchive->Write(pszName, nLength);
        }
    }
    m_Grid.Save(pArchive);
    return 1;
}

// sub_9BA770
BOOL CRTNavMeshObj::SaveFile(CRTNavMeshObj* pMesh, IFileManager* pFileManager,
                             const char* pszPath)
{
    if (!pMesh)
        return FALSE;
    CJArchiveFm arRead;
    CJArchiveFm arWrite;
    if (!pFileManager->OpenArchive(&arRead, pszPath, GENERIC_READ, 0))
        return FALSE;

    SNavObjFileHeader header;
    memset(&header, 0, sizeof(header));
    strcpy(header.szSignature, "JMXVBMS 0110");
    arRead.Read((char*)&header, sizeof(header));
    arRead.Flush();
    arRead.m_pFileManager->Seek(arRead.m_hFile, 0, FILE_BEGIN);
    char* pKeep = (char*)::operator new(header.dwKeepSize);
    if (header.dwKeepSize)
        arRead.Read(pKeep, header.dwKeepSize);
    if (arRead.m_hFile != INVALID_HANDLE_VALUE)
    {
        arRead.Flush();
        arRead.m_pFileManager->Close(arRead.m_hFile);
    }
    arRead.m_hFile = INVALID_HANDLE_VALUE;

    if (!pFileManager->OpenArchive(&arWrite, pszPath, GENERIC_WRITE, 0))
    {
        ::operator delete(pKeep);
        return FALSE;
    }
    arWrite.Write(pKeep, header.dwKeepSize);
    ::operator delete(pKeep);
    pMesh->Save(&header, &arWrite, CMapLoader::GetInstance());
    arWrite.Flush();
    arWrite.m_pFileManager->Seek(arWrite.m_hFile, 0, FILE_BEGIN);
    arWrite.Write((const char*)&header, sizeof(header));
    if (arWrite.m_hFile != INVALID_HANDLE_VALUE)
    {
        arWrite.Flush();
        arWrite.m_pFileManager->Close(arWrite.m_hFile);
    }
    arWrite.m_hFile = INVALID_HANDLE_VALUE;
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Checks of the builder

namespace
{

// flt_B45DF8 / dbl_B45DF0
const float NAV_MIN_EDGE_LENGTH = 0.01f;
const double NAV_MIN_CORNER_ANGLE = 0.0001745329;

}  // namespace

// sub_9B9EF0. The compares are x87 "below" tests: a NaN does not fail them.
BOOL CRTNavMeshObj::IsGoodTriangle(const Vector3* pC, const Vector3* pB, const Vector3* pA)
{
    if (pB->x == pA->x && pB->y == pA->y && pB->z == pA->z)
        return FALSE;
    if (pA->x == pB->x && pA->y == pB->y && pA->z == pB->z)
        return FALSE;
    if (Vector3::IsEqual(pA, pC))
        return FALSE;

    Vector3 vAB;                            // B - A
    vAB.x = pB->x - pA->x;
    vAB.y = pB->y - pA->y;
    vAB.z = pB->z - pA->z;
    Vector3 vBA;
    vBA.x = -vAB.x;
    vBA.y = -vAB.y;
    vBA.z = -vAB.z;
    Vector3 vBC;                            // C - B
    vBC.x = pC->x - pB->x;
    vBC.y = pC->y - pB->y;
    vBC.z = pC->z - pB->z;
    Vector3 vCB;
    vCB.x = -vBC.x;
    vCB.y = -vBC.y;
    vCB.z = -vBC.z;
    Vector3 vCA;                            // A - C
    vCA.x = pA->x - pC->x;
    vCA.y = pA->y - pC->y;
    vCA.z = pA->z - pC->z;
    Vector3 vAC;
    vAC.x = -vCA.x;
    vAC.y = -vCA.y;
    vAC.z = -vCA.z;

    float fLengthSq = vAB.x * vAB.x + vAB.y * vAB.y + vAB.z * vAB.z;
    if (sqrt(fLengthSq) < NAV_MIN_EDGE_LENGTH)
        return FALSE;
    if (vBC.Length() < NAV_MIN_EDGE_LENGTH)
        return FALSE;
    if (vCA.Length() < NAV_MIN_EDGE_LENGTH)
        return FALSE;
    if (Vector3::Angle(&vAC, &vAB) < NAV_MIN_CORNER_ANGLE)
        return FALSE;
    if (Vector3::Angle(&vBC, &vBA) < NAV_MIN_CORNER_ANGLE)
        return FALSE;
    if (Vector3::Angle(&vCB, &vCA) < NAV_MIN_CORNER_ANGLE)
        return FALSE;
    return TRUE;
}

// sub_9BA300. The vertices and cells are read through checked iterators / at().
BOOL CRTNavMeshObj::Validate()
{
    int nVertexCount = (int)m_vecVertex.size();
    for (std::vector<CRTNavCellTri>::iterator itCell = m_vecCell.begin();
         itCell != m_vecCell.end(); ++itCell)
    {
        Vector3* pV0 = itCell->GetVertex(0);
        Vector3* pV1 = itCell->GetVertex(1);
        Vector3* pV2 = itCell->GetVertex(2);
        Vector3 v0 = *pV0;
        Vector3 v1 = *pV1;
        Vector3 v2 = *pV2;
        if (!IsGoodTriangle(&v2, &v1, &v0))
            return FALSE;
        NavTriangle tri;
        tri.v[0] = v0;
        tri.v[1] = v1;
        tri.v[2] = v2;
        tri.ComputePlane();
        for (int i = 0; i < nVertexCount; ++i)
        {
            SNavObjVertex& vertex = m_vecVertex.at(i);
            if (pV0 == &vertex.vPos || pV1 == &vertex.vPos || pV2 == &vertex.vPos)
                continue;
            Vector3 vPos = vertex.vPos;
            Vector3 vTop;
            vTop.x = vPos.x;
            vTop.y = 100000.0f;
            vTop.z = vPos.z;
            Vector3 vBottom;
            vBottom.x = vPos.x;
            vBottom.y = -100000.0f;
            vBottom.z = vPos.z;
            Vector3 vHit;
            if (tri.IntersectSegment(&vHit, &vTop, &vBottom))
            {
                float fX = vHit.x - vPos.x;
                float fY = vHit.y - vPos.y;
                float fZ = vHit.z - vPos.z;
                float fDistSq = fY * fY + fX * fX + fZ * fZ;
                if (fDistSq < 25.0)
                    return FALSE;
            }
        }
    }

    for (int nVec = 0; nVec < 2; ++nVec)
    {
        int nIndex = 0;
        for (std::vector<SNavBuildRecord3C>::iterator it = m_avecEdge[nVec].begin();
             it != m_avecEdge[nVec].end(); ++it, ++nIndex)
        {
            if (!IsEdgeUnique(&*it, nVec, nIndex))
                return FALSE;
        }
    }

    int nCellCount = (int)m_vecCell.size();
    for (int i = 0; i < nCellCount; ++i)
    {
        CRTNavCellTri& cell = m_vecCell.at(i);
        for (int nSide = 0; nSide < 3; ++nSide)
        {
            if (!cell.GetSideValue(nSide))
                return FALSE;
        }
    }
    int nEdgeCount = (int)m_avecEdge[0].size() + (int)m_avecEdge[1].size();
    return nCellCount > 0 && nEdgeCount > 0 && (int)m_vecVertex.size() > 0;
}

// sub_9B62C0
int CRTNavMeshObj::Simplify()
{
    if (!Validate())
        return -1;
    int nTotal = 0;
    int nPass = 0;
    for (;;)
    {
        int nCollapsed = CollapseEdges();
        if (nCollapsed <= 0)
        {
            if (nCollapsed)
                return -1;
            break;
        }
        ++nPass;
        nTotal += nCollapsed;
        if (nPass >= 999)
            break;
    }
    if (Validate())
        return nTotal;
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the loader, the cell of a position and the move

// sub_9B3270 (archive in eax; grid, edges pushed). The cell count is a DWORD of the file; the
// edge of an entry is the edge of its WORD index (checked).
void SNavObjGrid::Load(CJArchiveFm* pArchive, std::vector<SNavBuildRecord3C>* pEdges)
{
    pArchive->ReadValue(fOriginX);
    pArchive->ReadValue(fOriginZ);
    pArchive->ReadValue(nWidth);
    pArchive->ReadValue(nHeight);
    DWORD dwCellCount;
    pArchive->ReadValue(dwCellCount);
    vecCell.resize(dwCellCount);
    for (std::vector<std::vector<SNavObjGridEdge> >::iterator itCell = vecCell.begin();
         itCell != vecCell.end(); ++itCell)
    {
        DWORD dwCount;
        pArchive->ReadValue(dwCount);
        SNavObjGridEdge entry = {0};
        itCell->resize(dwCount, entry);
        for (std::vector<SNavObjGridEdge>::iterator it = itCell->begin(); it != itCell->end();
             ++it)
        {
            pArchive->ReadValue(it->w04);
            it->pEdge = &pEdges->at(it->w04);
        }
    }
}

// sub_9B36A0 (archive in ebx; mesh, loader, flags pushed; retn 0xC). The vector accesses are
// checked as in the binary (the corner indexes in the order 2, 1, 0 of a cell and 1, 0 of an
// edge, after its cells).
BOOL CRTNavMeshObj::Load(CJArchiveFm* pArchive, CMapLoader* pLoader, DWORD dwFlags)
{
    m_dwFlags98 = dwFlags;
    int nVertexCount;
    pArchive->ReadValue(nVertexCount);
    m_vecVertex.resize(nVertexCount);
    for (int i = 0; i < nVertexCount; ++i)
    {
        SNavObjVertex& vertex = m_vecVertex.at(i);
        pArchive->ReadValue(vertex.vPos);
        BYTE byDir;
        pArchive->ReadValue(byDir);
        pLoader->GetDirection(byDir, vertex.afDir);
    }

    int nCellCount;
    pArchive->ReadValue(nCellCount);
    m_vecCell.resize(nCellCount);
    DWORD dwCellIndex = 0;
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end();
         ++it, ++dwCellIndex)
    {
        SNavObjCellRecord record;
        pArchive->Read((char*)&record, sizeof(record));
        Vector3* pV2 = &m_vecVertex.at(record.awVertex[2]).vPos;
        Vector3* pV1 = &m_vecVertex.at(record.awVertex[1]).vPos;
        Vector3* pV0 = &m_vecVertex.at(record.awVertex[0]).vPos;
        it->Init(pV0, pV1, pV2, (DWORD_PTR)this, dwCellIndex, record.w20);
        if (dwFlags & 2)
        {
            BYTE byEvent;
            pArchive->ReadValue(byEvent);
            it->m_by8B = byEvent;
        }
    }

    for (int nVec = 0; nVec < 2; ++nVec)
    {
        std::vector<SNavBuildRecord3C>& vecEdge = m_avecEdge[nVec];
        int nEdgeCount;
        pArchive->ReadValue(nEdgeCount);
        vecEdge.resize(nEdgeCount, SNavBuildRecord3C());
        for (std::vector<SNavBuildRecord3C>::iterator it = vecEdge.begin(); it != vecEdge.end();
             ++it)
        {
            SNavObjEdgeRecord record;
            pArchive->Read((char*)&record, sizeof(record));
            CRTNavCellTri* pCell0 = &m_vecCell.at(record.awCell[0]);
            pCell0->AddSide((DWORD_PTR)&*it);
            CRTNavCellTri* pCell1 = NULL;
            if (record.awCell[1] != 0xFFFF)
            {
                pCell1 = &m_vecCell.at(record.awCell[1]);
                pCell1->AddSide((DWORD_PTR)&*it);
            }
            Vector3* pV1 = &m_vecVertex.at(record.awVertex[1]).vPos;
            Vector3* pV0 = &m_vecVertex.at(record.awVertex[0]).vPos;
            it->Set(pV0, (DWORD_PTR)this, pV1, pCell0, pCell1, record.byKind);
            if (dwFlags & 1)
            {
                BYTE byEvent;
                pArchive->ReadValue(byEvent);
                it->byUsed = byEvent;
            }
        }
    }

    if (dwFlags & 4)
    {
        int nEventCount;
        pArchive->ReadValue(nEventCount);
        if (g_pRegionManager->GetMemberC4())
        {
            m_vecEvent.resize(nEventCount);
            std::string strName;
            for (int i = 0; i < nEventCount; ++i)
            {
                DWORD dwLength;
                pArchive->ReadValue(dwLength);
                strName.resize(dwLength);
                if (dwLength)
                    pArchive->Read(&strName[0], dwLength);
                m_vecEvent.at(i) = g_RegionManagerBody.RegisterObjectInfo(strName, 0);
            }
            // The test reads the cell count (not the vertex count) and the last name read.
            if (nEventCount == 1 && nCellCount == 2 && (strName == "event" || strName == "EVENT"))
                m_by94 = 1;
        }
        else
        {
            m_vecEvent.resize(nEventCount);
            m_vecEventName.resize(nEventCount, std::string());
            size_t nIndex = 0;
            for (std::vector<std::string>::iterator it = m_vecEventName.begin();
                 it != m_vecEventName.end(); ++it, ++nIndex)
            {
                pArchive->ReadString(*it);
                m_vecEvent.at(nIndex) = g_RegionManagerBody.RegisterObjectInfo(*it, 0);
            }
            if (nEventCount == 1 && nCellCount == 2)
            {
                const std::string& strName = m_vecEvent.at(0)->m_strName;
                if (strName == "event" || m_vecEvent.at(0)->m_strName == "EVENT")
                    m_by94 = 1;
            }
        }
    }
    m_Grid.Load(pArchive, &m_avecEdge[0]);
    return 1;
}

// CRTNavMeshObj::vf01 (0x9B4A90): the first cell whose triangle holds x / z sets pPos->y.
BOOL CRTNavMeshObj::FindHeight(Vector3* pPos)
{
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end(); ++it)
    {
        if (it->ProjectContains(pPos))
            return 1;
    }
    return 0;
}

// sub_9B4C50 (position in eax, mesh pushed): a cell holds x / z of the position (the copy's y
// is set by every hit; the loop does not stop).
BOOL CRTNavMeshObj::ContainsPoint(const Vector3* pPos)
{
    Vector3 vPos = *pPos;
    BOOL bResult = 0;
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end(); ++it)
    {
        if (it->ProjectContains(&vPos))
            bResult = 1;
    }
    return bResult;
}

// sub_9B4B00 (position in eax, mesh pushed; retn 4)
CRTNavCellTri* CRTNavMeshObj::FindCell(Vector3* pPos)
{
    float fBest = -1.0f;
    CRTNavCellTri* pBest = NULL;
    // The binary leaves the best position uninitialised and copies it back even without a hit;
    // the rewrite starts from the position itself.
    Vector3 vBest = *pPos;
    Vector3 vPos = *pPos;
    for (std::vector<CRTNavCellTri>::iterator it = m_vecCell.begin(); it != m_vecCell.end(); ++it)
    {
        if (!it->ProjectContains(&vPos))
            continue;
        float fDist = (float)fabs(vPos.y - pPos->y);
        if (fDist < (double)fBest || !(fBest >= 0.0))
        {
            fBest = fDist;
            pBest = &*it;
            vBest = vPos;
        }
    }
    *pPos = vBest;
    if (pBest && (pBest->m_by8B & 0xC0))
        DispatchEdgeEvent(pBest->m_by8B & 0x3F, pBest->m_by8B >> 6, -1, (int)pBest->m_dw08);
    return pBest;
}

// sub_9B5800 (mesh in eax, edge index in ecx, position in ebx): the cell of the outline edge
// (cell 0, cell 1 when cell 0 is not set); the position is moved to where the line from the
// cell's centre to it crosses a side of the cell (stepped towards the centre), then its y is
// set on the triangle.
CRTNavCellTri* CRTNavMeshObj::EnterByEdge(size_t nEdge, Vector3* pPos)
{
    CRTNavCellTri* pCell = m_avecEdge[0].at(nEdge).GetOtherCell(NULL);
    Point2D ptCross;
    ptCross.x = pPos->x;
    ptCross.z = pPos->z;
    Line2D line;
    line.p0.x = pCell->m_f18;
    line.p0.z = pCell->m_f1C;
    line.p1.x = ptCross.x;
    line.p1.z = ptCross.z;
    for (int i = 0; i < 3; ++i)
    {
        SNavBuildRecord3C* pSide = (SNavBuildRecord3C*)pCell->GetSideValue(i);
        if (Line2D_Intersect(pSide->GetLine(), &ptCross, &line) == 2)
        {
            pCell->StepToCenter(&ptCross);
            pPos->x = ptCross.x;
            pPos->z = ptCross.z;
            break;
        }
    }
    pCell->ProjectContains(pPos);
    return pCell;
}

// sub_9B5C10 (matrix in eax, mesh in ecx, box pushed): the box of the vertices, moved by the
// matrix when one is given. eax is the vector address (void here).
void CRTNavMeshObj::GetBoundingBox(const Matrix44* pMatrix, NavBox* pBox)
{
    pBox->Reset();
    for (std::vector<SNavObjVertex>::iterator it = m_vecVertex.begin(); it != m_vecVertex.end();
         ++it)
    {
        if (!pMatrix)
        {
            pBox->Extend(&it->vPos);
            continue;
        }
        const Vector3& v = it->vPos;
        Vector3 vWorld;
        vWorld.x = pMatrix->_21 * v.y + v.x * pMatrix->_11 + pMatrix->_31 * v.z + pMatrix->_41;
        vWorld.y = pMatrix->_22 * v.y + pMatrix->_12 * v.x + pMatrix->_32 * v.z + pMatrix->_42;
        vWorld.z = pMatrix->_23 * v.y + pMatrix->_13 * v.x + pMatrix->_33 * v.z + pMatrix->_43;
        pBox->Extend(&vWorld);
    }
}

// sub_9B5380 (__thiscall, retn 0x1C). The segment pFrom -> *pTo against the sides of pCell
// (pSkip, the edge it came over, is not tested); without a crossing the move ends in pCell.
CRTNavCellTri* CRTNavMeshObj::MoveAcrossCells(CRTNavCellTri* pCell, const Point2D* pFrom,
                                              Point2D* pTo, DWORD* pdwFlags, int nMode,
                                              SNavMoveContext* pCtx, SNavBuildRecord3C* pSkip)
{
    Line2D line;
    line.p0 = *pFrom;
    line.p1 = *pTo;
    Point2D ptCross;
    SNavBuildRecord3C* pEdge = NULL;
    int i;
    for (i = 0; i < 3; ++i)
    {
        pEdge = (SNavBuildRecord3C*)pCell->GetSideValue(i);
        if (pEdge != pSkip && Line2D_Intersect(pEdge->GetLine(), &ptCross, &line) == 2)
            break;
    }
    if (i >= 3)
        return pCell;
    if (!pEdge)
        return pCell;
    pCtx->pHitEdge = pEdge;
    if (!pCtx->nLimit)
    {
        *pdwFlags |= 0x20;
        return pCell;
    }
    --pCtx->nLimit;
    CRTNavCellTri* pOther = pEdge->GetOtherCell(pCell);

    if (pEdge->byUsed & 0xC0)
    {
        DWORD dwResult = DispatchEdgeEvent(pEdge->byUsed & 0x3F, pEdge->byUsed >> 6,
                                           (int)pCell->m_dw08,
                                           pOther ? (int)pOther->m_dw08 : -1);
        if (dwResult & 0x10000001)
        {
            pCell->StepToCenter(&ptCross);
            *pTo = ptCross;
            *pdwFlags |= dwResult;
            return pCell;
        }
    }
    BYTE byCellEvent = pCell->m_by8B;
    if ((byCellEvent & 0xC0)
        && (!pOther || !(pOther->m_by8B & 0xC0) || ((byCellEvent ^ pOther->m_by8B) & 0x3F)))
    {
        DWORD dwResult = DispatchEdgeEvent(byCellEvent & 0x3F, byCellEvent >> 6,
                                           (int)pCell->m_dw08, -1);
        if (dwResult & 0x10000001)
        {
            *pdwFlags |= dwResult;
            return pCell;
        }
    }

    BYTE byKind = pEdge->byKind;
    if (byKind & 0x80)
    {
        *pdwFlags |= 0x80;
        if (m_dwFlags98 & 8)
            *pdwFlags |= 0x100;
        g_vNavObjEdgeHit.x = ptCross.x;
        g_vNavObjEdgeHit.z = ptCross.z;
        pCell->CalcHeight(&g_vNavObjEdgeHit);
    }
    if (byKind & 0x20)
        *pdwFlags |= 8;

    if (byKind & 4)
    {
        // A passable edge: the event of the other cell, then on into it.
        BYTE byOtherEvent = pOther->m_by8B;
        if ((byOtherEvent & 0xC0)
            && (!(pCell->m_by8B & 0xC0) || ((byOtherEvent ^ pCell->m_by8B) & 0x3F)))
        {
            DWORD dwResult = DispatchEdgeEvent(byOtherEvent & 0x3F, byOtherEvent >> 6, -1,
                                               (int)pOther->m_dw08);
            if (dwResult & 0x10000001)
            {
                pCell->StepToCenter(&ptCross);
                *pTo = ptCross;
                *pdwFlags |= dwResult;
                return pCell;
            }
        }
        if ((byKind & 2) && pEdge->GetCell(0) == pCell)
            *pdwFlags |= 1;
        if (!(*pdwFlags & 1) && (byKind & 1) && pEdge->GetCell(1) == pCell)
            *pdwFlags |= 1;
        if (*pdwFlags & 1)
        {
            pCell->StepToCenter(&ptCross);
            *pTo = ptCross;
            return pCell;
        }
        pOther->StepToCenter(&ptCross);
        return MoveAcrossCells(pOther, &ptCross, pTo, pdwFlags, nMode, pCtx, pEdge);
    }

    if (byKind & 8)
    {
        *pdwFlags |= 2;
        pCtx->dw00 = (WORD)SNavBuildRecord3C::IndexOf(&m_avecEdge[0], pEdge);
    }
    if (nMode && (byKind & 0x12))
    {
        *pdwFlags |= 1;
        pCell->StepToCenter(&ptCross);
        *pTo = ptCross;
        return pCell;
    }

    // A wall: *pTo becomes the crossing moved past the nearer corner (its direction * 0.01).
    *pdwFlags |= 0x10;
    float fDX0 = pEdge->GetVertex(0)->x - ptCross.x;
    float fDZ0 = pEdge->GetVertex(0)->z - ptCross.z;
    float fDist0 = fDX0 * fDX0 + fDZ0 * fDZ0;
    float fDX1 = pEdge->GetVertex(1)->x - ptCross.x;
    float fDZ1 = pEdge->GetVertex(1)->z - ptCross.z;
    float fDist1 = fDZ1 * fDZ1 + fDX1 * fDX1;
    // The corner is the first member of its SNavObjVertex; the direction follows it.
    const SNavObjVertex* pCorner;
    if (fDist1 <= fDist0)
        pCorner = reinterpret_cast<const SNavObjVertex*>(pEdge->GetVertex(1));
    else
        pCorner = reinterpret_cast<const SNavObjVertex*>(pEdge->GetVertex(0));
    float fStepX = (float)(pCorner->afDir[0] * 0.009999999776482582);
    float fStepZ = (float)(0.009999999776482582 * pCorner->afDir[1]);
    pTo->x = ptCross.x + fStepX;
    pTo->z = ptCross.z + fStepZ;
    return NULL;
}

// CRTNavMeshObj::vf02 (0x9B5A80). A place on a cell of this mesh moves across the cells
// (MoveAcrossCells; the start is first pulled into its cell); a place coming from another mesh
// searches the crossing edge from pNew back to pCur (FindEdgeCross).
DWORD CRTNavMeshObj::ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                                 SNavMoveContext* pCtx)
{
    DWORD dwFlags = 0;
    CRTNavCellTri* pCell = reinterpret_cast<CRTNavCellTri*>(pCur->dw00);
    pNew->dw00 = (DWORD_PTR)pCell;
    CRTNavCellTri* pResult;
    if (pCell->m_dw04 == (DWORD_PTR)this)
    {
        Point2D ptFrom;
        ptFrom.x = pCur->x;
        ptFrom.z = pCur->z;
        Point2D ptTo;
        ptTo.x = pNew->x;
        ptTo.z = pNew->z;
        int nSide = pCell->ClassifyPointXZ(&ptFrom);
        if (nSide == 0)
        {
            pCell->StepToCenter(&ptFrom);
        }
        else if (nSide == -1)
        {
            Line2D line;
            line.p0 = ptFrom;
            line.p1.x = pCell->m_f18;
            line.p1.z = pCell->m_f1C;
            for (int i = 0; i < 3; ++i)
            {
                SNavBuildRecord3C* pSide = (SNavBuildRecord3C*)pCell->GetSideValue(i);
                if (Line2D_Intersect(pSide->GetLine(), &ptFrom, &line) == 2)
                {
                    pCell->StepToCenter(&ptFrom);
                    break;
                }
            }
        }
        pResult = MoveAcrossCells(pCell, &ptFrom, &ptTo, &dwFlags, nArg2, pCtx, NULL);
        pNew->x = ptTo.x;
        pNew->z = ptTo.z;
        if (pResult)
            pResult->CalcHeight(&pNew->pos);
        pNew->dw00 = (DWORD_PTR)pResult;
        return dwFlags;
    }

    Vector3 vTo = pCur->pos;
    pResult = FindEdgeCross(&pNew->pos, pCell, &vTo, &dwFlags, nArg2);
    if (dwFlags & 5)
    {
        pNew->x = vTo.x;
        pNew->z = vTo.z;
        if (!pResult)
        {
            pNew->y = vTo.y;
            pNew->dw00 = pCur->dw00;
            return dwFlags;
        }
        if (pResult->m_dw04 == (DWORD_PTR)this)
        {
            pResult->CalcHeight(&pNew->pos);
            pNew->dw00 = (DWORD_PTR)pResult;
            return dwFlags;
        }
    }
    pNew->dw00 = (DWORD_PTR)pResult;
    return dwFlags;
}

// sub_9B5E40 (point in eax; out, edges pushed). The x87 values are stored as floats where the
// binary stores them.
BOOL CRTNavMeshObj::ProjectOnEdges(const Vector3* pPoint, Vector3* pOut,
                                   std::vector<SNavBuildRecord3C>* pEdges)
{
    size_t nCount = pEdges->size();
    if (!nCount)
    {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
        return 0;
    }
    float fPX = pPoint->x;
    float fPZ = pPoint->z;
    int nBest = -1;
    float fBest = 0.0f;
    int nIndex = 0;
    for (std::vector<SNavBuildRecord3C>::iterator it = pEdges->begin(); it != pEdges->end();
         ++it, ++nIndex)
    {
        const Vector3* pV0 = it->GetVertex(0);
        const Vector3* pV1 = it->GetVertex(1);
        float fX0 = pV0->x;
        float fZ0 = pV0->z;
        float fX1 = pV1->x;
        float fZ1 = pV1->z;
        float fDX = fX1 - fX0;
        float fDZ = fZ1 - fZ0;
        float fAX = fPX - fX0;
        float fAZ = fPZ - fZ0;
        float fBX = fPX - fX1;
        float fBZ = fPZ - fZ1;
        // The point lies between the two ends (both dot products positive).
        float fDot = fAZ * fDZ + fAX * fDX;
        if (!(0.0 < fDot))
            continue;
        fDot = fBZ * -fDZ + fBX * -fDX;
        if (!(0.0 < fDot))
            continue;
        float fDistSq;
        if (0.0 == fDX)
        {
            fDistSq = fAX * fAX;
        }
        else
        {
            float fSlope = fDZ / fDX;
            float fOffset = (float)(fZ0 + fSlope * fPX - fPZ - fX0 * fSlope);
            fDistSq = (float)(fOffset * fOffset / (fSlope * fSlope + 1.0));
        }
        if (!(fBest <= fDistSq) || nBest < 0)
        {
            nBest = nIndex;
            fBest = fDistSq;
        }
    }

    if (nBest < 0)
    {
        // No edge beside the point: the nearest corner.
        float fNearest = -1.0f;
        for (std::vector<SNavBuildRecord3C>::iterator it = pEdges->begin();
             it != pEdges->end(); ++it)
        {
            for (int j = 0; j < 2; ++j)
            {
                const Vector3* pV = it->GetVertex(j);
                float fVX = pV->x - fPX;
                float fVZ = pV->z - fPZ;
                float fDistSq = fVZ * fVZ + fVX * fVX;
                if (fDistSq < fNearest || fNearest < 0.0)
                {
                    fNearest = fDistSq;
                    *pOut = *pV;
                }
            }
        }
        return 1;
    }

    // The foot of the perpendicular on the edge.
    SNavBuildRecord3C* pEdge = &pEdges->at(nBest);
    const Vector3* pV0 = pEdge->GetVertex(0);
    const Vector3* pV1 = pEdge->GetVertex(1);
    float fX0 = pV0->x;
    float fZ0 = pV0->z;
    Point2D vDir;
    vDir.x = pV1->x - fX0;
    vDir.z = pV1->z - fZ0;
    float fAX = fPX - fX0;
    float fAZ = fPZ - fZ0;
    NavEdgeLine::Normalize(&vDir);
    float fHypSq = fAZ * fAZ + fAX * fAX;
    float fAlongSq = fHypSq - fBest;
    float fAlong = (float)sqrt(fAlongSq);
    float fOX = vDir.x * fAlong;
    float fOZ = fAlong * vDir.z;
    pOut->x = fOX + fX0;
    pOut->z = fOZ + fZ0;
    pEdge->GetOtherCell(NULL)->CalcHeight(pOut);
    return 1;
}
