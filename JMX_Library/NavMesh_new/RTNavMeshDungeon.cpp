#include "NavMesh_new/RTNavMeshDungeon.h"

#include <math.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "GFXFileManager/JArchiveFm.h"
#include "NavMesh_new/MapLoader.h"
#include "NavMesh_new/RegionID.h"               // NavPlace
#include "NavMesh_new/RegionManagerBody.h"      // SNavMoveContext
#include "NavMesh_new/RTNavMeshObj.h"

// The client build has the old source path of the navmesh folder (its assert texts).
#ifdef SRO_CLIENT
static const char s_szRTNavMeshDungeonFile[] =
    "D:\\vss-od\\JMX_Library\\navmesh\\RTNavMeshDungeon.cpp";
#else
static const char s_szRTNavMeshDungeonFile[] =
    "D:\\WORK2005\\Source\\JMX_Library\\NavMesh_new\\RTNavMeshDungeon.cpp";
#endif

// The assert lines of the client copy (sro_client 0x43D220 / 0x43E8C0; 157 / 164 / 226 are the
// same; checked in batch C10).
#ifdef SRO_CLIENT
#define NAVDUNGEON_LINE(nServer, nClient) (nClient)
#else
#define NAVDUNGEON_LINE(nServer, nClient) (nServer)
#endif

namespace
{

// The line of a move in the X / Z plane (16 bytes on the stack of _SDunBlock::ClipMove):
// z = fSlope * x + fIntercept, or x = fX when the move has no x extent.
struct SNavLine2D
{
    BOOL    bVertical;      // +00
    float   fSlope;         // +04
    float   fIntercept;     // +08
    float   fX;             // +0C
};

// The 4x4 identity (the inline memset and diagonal of sub_99E080).
void SetIdentity(Matrix44* pMatrix)
{
    memset(pMatrix, 0, sizeof(Matrix44));
    pMatrix->_44 = 1.0f;
    pMatrix->_33 = 1.0f;
    pMatrix->_22 = 1.0f;
    pMatrix->_11 = 1.0f;
}

} // namespace

// sub_998360 (pOut1 in ebx, pOut2 in edi, line in esi; cdecl floats): the crossings of the line
// with the circle (x - fCX)^2 + (z - fCZ)^2 = fRadiusSq; only x and z of the outputs are
// written. 0 for no crossing, else 2 (pOut1 the larger root).
// BUG(GS-2150): a vertical line (a move without x extent) never crosses, so ClipMove lets such
// moves through every circle.
static int IntersectLineCircle(Vector3* pOut1, Vector3* pOut2, const SNavLine2D* pLine,
                               float fCX, float fCZ, float fRadiusSq)
{
    if (pLine->bVertical)
        return 0;
    float fOffset = pLine->fIntercept - fCZ;
    float fA = pLine->fSlope * pLine->fSlope + 1.0f;
    double dOffset = fOffset;
    double dHalfB = pLine->fSlope * fOffset - fCX;
    float fB = (float)(dHalfB + dHalfB);
    float fC = (float)(dOffset * dOffset + fCX * fCX - fRadiusSq);
    float fDisc = (float)(fB * fB - fC * (fA * 4.0));
    if (fDisc < 0.0)
        return 0;
    float fRoot = (float)sqrt(fDisc);
    double dTwoA = fA + fA;
    pOut1->x = (float)((fRoot - fB) / dTwoA);
    pOut2->x = (float)((-fB - fRoot) / dTwoA);
    pOut1->z = pLine->fSlope * pOut1->x + pLine->fIntercept;
    pOut2->z = pLine->fSlope * pOut2->x + pLine->fIntercept;
    return 2;
}

// ---------------------------------------------------------------------------------------------
// NavBox

NavBox* NavBox::Reset()
{
    vMin.x = 9.9999997e37f;
    vMin.y = 9.9999997e37f;
    vMax.x = -9.9999997e37f;
    vMin.z = 9.9999997e37f;
    vMax.y = -9.9999997e37f;
    vMax.z = -9.9999997e37f;
    return this;
}

// ---------------------------------------------------------------------------------------------
// _SDunBlock

_SDunBlock::_SDunBlock()
{
    m_Box.Reset();
    SetIdentity(&m_matWorld);
    SetIdentity(&m_matInvWorld);
    m_dwIndex = 0xFFFFFFFF;
    m_pNMO = NULL;
    m_pOwnerMesh = NULL;
    m_dwFlags = 0;
    m_pMapE8 = NULL;
}

_SDunBlock::~_SDunBlock()
{
    if (m_pMapE8)
        delete m_pMapE8;
    if (m_pNMO)
    {
        CMapLoader::GetInstance()->m_ObjMeshCache.Release(&m_strObjName);
        m_pNMO = NULL;
    }
}

_SDunBlock* _SDunBlock::Alloc()
{
    return g_poolDunBlock.New();
}

void _SDunBlock::Free(_SDunBlock* pBlock)
{
    g_poolDunBlock.Delete(pBlock);
}

// sub_997780. The reads, skips and checks of the binary are inline (CJArchiveFm::ReadValue /
// Skip, checked vector indexes).
BOOL _SDunBlock::Load(CJArchiveFm* pArchive)
{
    pArchive->ReadString(m_strObjName).ReadString(m_strName);
    pArchive->Skip(4);
    pArchive->ReadValue(m_vPos);
    pArchive->ReadValue(m_fYaw);
    pArchive->ReadValue(m_dwFlags);
    pArchive->Read(reinterpret_cast<char*>(&m_Box), sizeof(m_Box));
    pArchive->Skip(20);
    BYTE byHas;
    pArchive->ReadValue(byHas);
    if (byHas)
        pArchive->Skip(16);
    pArchive->ReadValue(byHas);
    if (byHas)
        pArchive->Skip(28);
    pArchive->SkipBlock();
    pArchive->Skip(8);

    int nCount;
    pArchive->ReadValue(nCount);
    if (nCount > 0)
    {
        m_vec104.resize(nCount);
        DWORD* pDst = &m_vec104.at(0);
        if (4 * nCount)
            pArchive->Read(reinterpret_cast<char*>(pDst), 4 * nCount);
    }
    pArchive->ReadValue(nCount);
    if (nCount > 0)
    {
        m_vec114.resize(nCount);
        DWORD* pDst = &m_vec114.at(0);
        if (4 * nCount)
            pArchive->Read(reinterpret_cast<char*>(pDst), 4 * nCount);
    }

    DWORD dwObjCount;
    pArchive->ReadValue(dwObjCount);
    DWORD dwColObjCount;
    pArchive->ReadValue(dwColObjCount);
    m_vecCircle.resize(dwColObjCount);
    DWORD dwCurColObj = 0;
    for (DWORD i = 0; i < dwObjCount; ++i)
    {
        pArchive->SkipBlock();
        pArchive->SkipBlock();
        Vector3 vPos;
        pArchive->ReadValue(vPos);
        pArchive->Skip(24);
        DWORD dwObjFlags;
        pArchive->ReadValue(dwObjFlags);
        pArchive->Skip(4);
        float fRadius;
        pArchive->ReadValue(fRadius);
        if (dwObjFlags & 4)
            pArchive->Skip(4);
        if (dwObjFlags & 2)
        {
            if (dwCurColObj >= dwColObjCount
                && !BSAssertDialog(157, s_szRTNavMeshDungeonFile, "dwCurColObj < dwColObjCount"))
            {
                DebugBreak();
            }
            SDunCircle& circle = m_vecCircle.at(dwCurColObj);
            ++dwCurColObj;
            circle.vCenter = vPos;
            circle.fRadiusSq = fRadius;
        }
    }
    if (dwCurColObj != dwColObjCount
        && !BSAssertDialog(164, s_szRTNavMeshDungeonFile, "dwCurColObj == dwColObjCount"))
    {
        DebugBreak();
    }

    DWORD dwSkipCount;
    pArchive->ReadValue(dwSkipCount);
    if (dwSkipCount)
    {
        do
        {
            int nSize;
            pArchive->ReadValue(nSize);
            pArchive->Skip(nSize);
            pArchive->Skip(60);
        }
        while (--dwSkipCount);
    }

    float fSin = (float)sin(m_fYaw);
    float fCos = (float)cos(m_fYaw);
    memset(&m_matWorld, 0, sizeof(m_matWorld));
    m_matWorld._44 = 1.0f;
    m_matWorld._22 = 1.0f;
    m_matWorld._11 = fCos;
    m_matWorld._13 = fSin;
    m_matWorld._31 = -fSin;
    m_matWorld._33 = fCos;
    m_matWorld._41 = m_vPos.x;
    m_matWorld._42 = m_vPos.y;
    m_matWorld._43 = m_vPos.z;
    Matrix44 matInv;
    m_matInvWorld = *Matrix44_InverseAffine(&matInv, &m_matWorld);

    const Matrix44& m = m_matInvWorld;
    for (std::vector<SDunCircle>::iterator it = m_vecCircle.begin(); it != m_vecCircle.end();
         ++it)
    {
        Vector3& v = it->vCenter;
        float fX = m._21 * v.y + m._11 * v.x + m._31 * v.z + m._41;
        float fY = m._12 * v.x + m._22 * v.y + m._32 * v.z + m._42;
        float fZ = m._13 * v.x + m._23 * v.y + m._33 * v.z + m._43;
        v.x = fX;
        v.y = fY;
        v.z = fZ;
    }
    return TRUE;
}

BOOL _SDunBlock::ReadLinkedBlocks(CJArchiveFm* pArchive)
{
    DWORD dwCount;
    pArchive->ReadValue(dwCount);
    if (dwCount)
    {
        m_vecLinkedBlock.resize(dwCount);
        // &m_vecLinkedBlock[0] (checked; never empty here).
        DWORD* pDst = &m_vecLinkedBlock.at(0);
        if (4 * dwCount)
            pArchive->Read(reinterpret_cast<char*>(pDst), 4 * dwCount);
    }
    return TRUE;
}

void _SDunBlock::LoadMesh()
{
    if (m_pNMO)
        return;
    m_pNMO = CMapLoader::GetInstance()->m_ObjMeshCache.Acquire(&m_strObjName);
    if (!m_pNMO && !BSAssertDialog(226, s_szRTNavMeshDungeonFile, "m_pNMO"))
        DebugBreak();
    if (m_pNMO)
        m_pNMO->m_pLinkedMesh = m_pOwnerMesh;
}

BOOL _SDunBlock::FindNearestHit(BOOL bLinked, const NavPlace* pPlace, const Vector3* pFrom,
                                const Vector3* pTo, NavPlace* pOut, float* pfDist)
{
    BOOL bResult = FALSE;
    const Matrix44& matInv = m_matInvWorld;
    Vector3 vFrom;
    vFrom.x = matInv._21 * pFrom->y + matInv._11 * pFrom->x + matInv._31 * pFrom->z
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
    CRTNavCellTri* pCell = static_cast<CRTNavMeshObj*>(m_pNMO)->FindNearestHit(&vHit, &vFrom,
                                                                                 &vTo);
    if (pCell)
    {
        Vector3 vWorld;
        vHit = *Vector3::TransformCoord(&vWorld, &vHit, &m_matWorld);
        float fDX = pFrom->x - vHit.x;
        float fDY = pFrom->y - vHit.y;
        float fDZ = pFrom->z - vHit.z;
        float fDistSq = fDY * fDY + fDX * fDX + fDZ * fDZ;
        float fDist = (float)sqrt(fDistSq);
        if (fDist < *pfDist)
        {
            *pfDist = fDist;
            pOut->pos = vHit;
            pOut->dw00 = (DWORD_PTR)pCell;
            bResult = TRUE;
        }
    }
    if (bLinked)
    {
        CRTNavMeshDungeon* pDungeon = static_cast<CRTNavMeshDungeon*>(m_pOwnerMesh);
        std::vector<DWORD>* pList = pDungeon->GetBlockList114(m_dwIndex);
        for (std::vector<DWORD>::iterator it = pList->begin(); it != pList->end(); ++it)
        {
            if (pDungeon->m_vecBlock.at(*it)->FindNearestHit(FALSE, pPlace, pFrom, pTo, pOut,
                                                             pfDist))
            {
                bResult = TRUE;
            }
        }
    }
    return bResult;
}

Vector3* _SDunBlock::ToWorld(Vector3* pPos)
{
    const Matrix44& m = m_matWorld;
    float fX = m._21 * pPos->y + m._11 * pPos->x + m._31 * pPos->z + m._41;
    float fY = m._22 * pPos->y + m._12 * pPos->x + m._32 * pPos->z + m._42;
    float fZ = m._23 * pPos->y + m._13 * pPos->x + m._33 * pPos->z + m._43;
    pPos->x = fX;
    pPos->y = fY;
    pPos->z = fZ;
    return pPos;
}

DWORD _SDunBlock::ClipMove(const Vector3* pStart, Vector3* pEnd)
{
    float fEndX = pEnd->x;
    float fEndZ = pEnd->z;
    double dDX = fEndX - pStart->x;
    float fDX = (float)dDX;
    float fDZ = fEndZ - pStart->z;
    for (std::vector<SDunCircle>::iterator it = m_vecCircle.begin(); it != m_vecCircle.end(); ++it)
    {
        const SDunCircle& circle = *it;
        float fSX = circle.vCenter.x - pStart->x;
        float fSZ = circle.vCenter.z - pStart->z;
        float fStartSq = fSZ * fSZ + fSX * fSX;
        float fEX = circle.vCenter.x - fEndX;
        float fEZ = circle.vCenter.z - fEndZ;
        float fEndSq = fEZ * fEZ + fEX * fEX;
        float fMoveSq = fDZ * fDZ + fDX * fDX;
        double dFar = fStartSq;
        if (fEndSq >= dFar)
            dFar = fEndSq;
        if (circle.fRadiusSq + fMoveSq < dFar)
            continue;

        SNavLine2D line;
        float fDXf = (float)dDX;
        if (fDXf == 0.0)
        {
            line.bVertical = TRUE;
            line.fX = pStart->x;
        }
        else
        {
            line.bVertical = FALSE;
            line.fSlope = (fEndZ - pStart->z) / fDXf;
            line.fIntercept = pStart->z - pStart->x * line.fSlope;
        }
        Vector3 vHit1;
        Vector3 vHit2;
        if (IntersectLineCircle(&vHit1, &vHit2, &line, circle.vCenter.x, circle.vCenter.z,
                                circle.fRadiusSq) <= 0)
            continue;

        if (circle.fRadiusSq > (double)fStartSq)
        {
            // The start lies in the circle: only a move towards the centre is refused.
            float fOX = pStart->x - circle.vCenter.x;
            float fOZ = pStart->z - circle.vCenter.z;
            float fDot = fOZ * fDZ + fOX * fDX;
            if (fDot < 0.0)
                return 0x10000000;
            continue;
        }

        float fH1X = pStart->x - vHit1.x;
        float fH1Z = pStart->z - vHit1.z;
        float fHit1Sq = fH1Z * fH1Z + fH1X * fH1X;
        float fH2X = pStart->x - vHit2.x;
        float fH2Z = pStart->z - vHit2.z;
        float fHit2Sq = fH2Z * fH2Z + fH2X * fH2X;
        // A crossing farther than the move length does not count.
        if (fHit1Sq >= (double)fMoveSq && fHit2Sq >= (double)fMoveSq)
            continue;
        if (fHit1Sq >= fHit2Sq)
        {
            pEnd->x = vHit2.x;
            pEnd->z = vHit2.z;
        }
        else
        {
            pEnd->x = vHit1.x;
            pEnd->z = vHit1.z;
        }
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// SNavDungeonGrid

SNavDungeonGrid::SNavDungeonGrid()
{
    m_adw00[0] = 0;
    m_adw00[1] = 0;
    m_adw00[2] = 0;
    m_adw00[3] = 0;
}

std::vector<DWORD>* SNavDungeonGrid::Find(const Vector3* pOffset)
{
    DWORD dwY = (DWORD)(__int64)(pOffset->y / 200.0);
    DWORD dwZ = (DWORD)(__int64)(pOffset->z / 200.0);
    DWORD dwX = (DWORD)(__int64)(pOffset->x / 200.0);
    DWORD dwKey = dwX | ((dwZ | (dwY << 10)) << 10);
    CellMap::iterator it = m_mapCell.find(dwKey);
    if (it == m_mapCell.end())
        return NULL;
    return &it->second;
}

// ---------------------------------------------------------------------------------------------
// CRTNavMeshDungeon

// 0x998AD0
CRTNavMeshDungeon::CRTNavMeshDungeon()
{
    m_Box.Reset();
    m_nType = 3;
}

CRTNavMeshDungeon::~CRTNavMeshDungeon()
{
    for (std::vector<_SDunBlock*>::iterator it = m_vecBlock.begin(); it != m_vecBlock.end(); ++it)
        _SDunBlock::Free(*it);
}

int CRTNavMeshDungeon::QueryMove(SNavMoveContext* pCtx, INT_PTR nArg)
{
    // nArg is the caller's 12-byte buffer (a Vector3 by its use; the base slot passes an int).
    DWORD* pOut = reinterpret_cast<DWORD*>(nArg);
    pOut[0] = pCtx->dw08;
    pOut[1] = pCtx->dw0C;
    pOut[2] = pCtx->dw10;
    return 1;
}

size_t CRTNavMeshDungeon::GetBlockCount()
{
    return m_vecBlock.size();
}

size_t CRTNavMeshDungeon::GetCellCount()
{
#ifdef SRO_CLIENT
    // Client 0x43FA90: a tail call of slot 0 through the vftable.
    return GetBlockCount();
#else
    if (m_wDungeonID == DUNGEON_ID_NONE)
        return GetBlockCount();
    return m_dwCellCount;
#endif
}

std::vector<DWORD>* CRTNavMeshDungeon::GetLinkedBlocks(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_vecLinkedBlock;
}

std::vector<DWORD>* CRTNavMeshDungeon::GetBlockList104(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_vec104;
}

std::vector<DWORD>* CRTNavMeshDungeon::GetBlockList114(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_vec114;
}

INT_PTR CRTNavMeshDungeon::GetNeighbors(size_t nCell, std::vector<DWORD>* pOut)
{
#ifdef SRO_CLIENT
    // Client 0x43FAB0: the linked blocks of an instance dungeon (slot 2 through the vftable),
    // nothing else (no cell grid).
    std::vector<DWORD>::iterator itErased = pOut->erase(pOut->begin(), pOut->end());
    if (m_wDungeonID == DUNGEON_ID_NONE)
    {
        // eax: pOut (the vector's operator=).
        *pOut = *GetLinkedBlocks(nCell);
        return (INT_PTR)pOut;
    }
    // eax: the address of the erase result on the stack (no caller reads it).
    std::vector<DWORD>::iterator* pErased = &itErased;
    return (INT_PTR)pErased;
#else
    pOut->erase(pOut->begin(), pOut->end());
    if (m_wDungeonID == DUNGEON_ID_NONE)
    {
        // eax: pOut (the vector's operator=).
        *pOut = *GetLinkedBlocks(nCell);
        return (INT_PTR)pOut;
    }
    DWORD dwPacked = m_vecCell.at(nCell);
    DWORD dwLayer = (DWORD)m_nSizeY * (DWORD)m_nSizeZ;
    int nX = (int)(dwPacked / dwLayer);
    int nY = (int)(dwPacked % dwLayer / (DWORD)m_nSizeZ);
    int nZ0 = (int)(dwPacked % dwLayer % (DWORD)m_nSizeZ) - 1;
    for (int dx = -1; dx <= 1; ++dx)
    {
        for (int dy = -1; dy <= 1; ++dy)
        {
            int nZ = nZ0;
            for (int dz = -1; dz <= 1; ++dz, ++nZ)
            {
                if (!dx && !dy && !dz)
                    continue;
                int nNX = nX + dx;
                int nNY = nY + dy;
                if (nNX < 0 || nNY < 0 || nZ < 0 || nNX >= m_nSizeX || nNY >= m_nSizeY
                    || nZ >= m_nSizeZ)
                    continue;
                DWORD dwKey = nZ + m_nSizeZ * (nNY + nNX * m_nSizeY);
                std::map<DWORD, DWORD>::iterator it = m_mapCell.find(dwKey);
                if (it != m_mapCell.end())
                    pOut->push_back(it->second);
            }
        }
    }
    // eax: the dz counter after the loops.
    return 2;
#endif
}

Vector3* CRTNavMeshDungeon::GetBlockPos(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_vPos;
}

Vector3 CRTNavMeshDungeon::GetCellPos(size_t nCell)
{
    Vector3 vPos;
#ifdef SRO_CLIENT
    // Client 0x43F8B0: the position of the block of the index (no cell grid).
    vPos = m_vecBlock.at(nCell)->m_vPos;
    return vPos;
#else
    if (m_wDungeonID == DUNGEON_ID_NONE)
    {
        vPos = m_vecBlock.at(nCell)->m_vPos;
        return vPos;
    }
    DWORD dwPacked = m_vecCell.at(nCell);
    DWORD dwSizeZ = (DWORD)m_nSizeZ;
    DWORD dwLayer = dwSizeZ * (DWORD)m_nSizeY;
    float fX = (float)((double)(int)(dwPacked / dwLayer) * 320.0 + 160.0);
    double dY = (double)(int)(dwPacked % dwLayer / dwSizeZ);
    int nZ = (int)(dwPacked % dwLayer % dwSizeZ);
    float fY = (float)(dY * 3200000.0 + 1600000.0);
    float fZ = (float)(320.0 * (double)nZ + 160.0);
    vPos.x = m_Box.vMin.x + fX;
    vPos.y = m_Box.vMin.y + fY;
    vPos.z = m_Box.vMin.z + fZ;
    return vPos;
#endif
}

SDungeonEnterPos* CRTNavMeshDungeon::GetBlockEnterPos(size_t nBlock)
{
    _SDunBlock* pBlock = m_vecBlock.at(nBlock);
    if (!(pBlock->m_dwFlags & 1))
        return NULL;
    SDungeonInfo::EnterPosMap& mapEnterPos =
        CMapLoader::GetInstance()->GetDungeonInfo(m_wDungeonID)->m_sEnterPos;
    SDungeonInfo::EnterPosMap::iterator it = mapEnterPos.find(pBlock->m_strName);
    if (it == mapEnterPos.end())
        return NULL;
    return &it->second;
}

Matrix44* CRTNavMeshDungeon::GetBlockWorld(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_matWorld;
}

Matrix44* CRTNavMeshDungeon::GetBlockInvWorld(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_matInvWorld;
}

std::string* CRTNavMeshDungeon::GetBlockName(size_t nBlock)
{
    return &m_vecBlock.at(nBlock)->m_strName;
}

BOOL CRTNavMeshDungeon::GetBoundingBox(NavBox* pOut)
{
    *pOut = m_Box;
    return TRUE;
}

CRTNavMesh* CRTNavMeshDungeon::GetBlockMesh(size_t nBlock)
{
    _SDunBlock* pBlock = m_vecBlock.at(nBlock);
    if (!pBlock)
        return NULL;
    pBlock->LoadMesh();
    return pBlock->m_pNMO;
}

void CRTNavMeshDungeon::SetDungeonID(WORD wDungeonID)
{
    m_wDungeonID = wDungeonID;
#ifndef SRO_CLIENT
    if (wDungeonID == DUNGEON_ID_NONE)
    {
        m_vecCell.erase(m_vecCell.begin(), m_vecCell.end());
        m_mapCell.clear();
    }
#endif
}

_SDunBlock* CRTNavMeshDungeon::GetValue7C(size_t nIndex)
{
    return m_vecBlock.at(nIndex);
}

DWORD CRTNavMeshDungeon::FindBlockIndex(const std::string& strName)
{
    for (std::vector<_SDunBlock*>::iterator it = m_vecBlock.begin(); it != m_vecBlock.end(); ++it)
    {
        _SDunBlock* pBlock = *it;
        if ((pBlock->m_dwFlags & 1) && pBlock->m_strName == strName)
            return pBlock->m_dwIndex;
    }
    return 0xFFFFFFFF;
}

_SDunBlock* CRTNavMeshDungeon::FindBlock(const std::string* pstrName)
{
    DWORD dwIndex = FindBlockIndex(*pstrName);
    if (dwIndex == 0xFFFFFFFF)
        return NULL;
    return m_vecBlock.at(dwIndex);
}

std::vector<DWORD>* CRTNavMeshDungeon::FindGridCell(const Vector3* pPos)
{
    Vector3 vOffset;
    vOffset.x = pPos->x - m_Box.vMin.x;
    vOffset.y = pPos->y - m_Box.vMin.y;
    vOffset.z = pPos->z - m_Box.vMin.z;
    if (vOffset.x < 0.0 || vOffset.y < 0.0 || vOffset.z < 0.0)
        return NULL;
    return m_Grid.Find(&vOffset);
}

// sub_99A520. The divisors are doubles (320.0 0xB45AE8, -3200000.0 0xB45FA0); the offset is
// kept as floats. find() with the checked iterators of the binary (an invalid iterator throws,
// never reached).
#ifndef SRO_CLIENT
DWORD CRTNavMeshDungeon::FindCellIndex(const NavPlace* pPlace)
{
    if (m_wDungeonID == DUNGEON_ID_NONE)
        return ((_SDunBlock*)pPlace->dw04)->m_dwIndex;
    float fX = pPlace->x - m_Box.vMin.x;
    float fY = pPlace->y - m_Box.vMin.y;
    float fZ = pPlace->z - m_Box.vMin.z;
    int nX = (int)(fX / 320.0);
    int nY = (int)(fY / -3200000.0);
    int nZ = (int)(fZ / 320.0);
    DWORD dwKey = (DWORD)(nZ - m_nSizeZ * (nY - m_nSizeY * nX));
    std::map<DWORD, DWORD>::iterator it = m_mapCell.find(dwKey);
    if (it == m_mapCell.end())
        return 0;
    return it->second;
}
#endif

// ---------------------------------------------------------------------------------------------
// The links between the edges of neighbouring blocks

namespace
{

// The corner through the matrix (row vector; the sums in the binary's order).
inline Vector3 NavDungeon_ToWorld(const Vector3* pV, const Matrix44* pM)
{
    Vector3 v;
    v.x = pV->y * pM->_21 + pV->x * pM->_11 + pV->z * pM->_31 + pM->_41;
    v.y = pM->_22 * pV->y + pV->x * pM->_12 + pV->z * pM->_32 + pM->_42;
    v.z = pV->y * pM->_23 + pM->_13 * pV->x + pV->z * pM->_33 + pM->_43;
    return v;
}

}  // namespace

// sub_998780
BOOL CRTNavMeshDungeon::IsSameEdgeInWorld(const SNavBuildRecord3C* pEdge, const Matrix44* pWorld,
                                          const SNavBuildRecord3C* pOther,
                                          const Matrix44* pOtherWorld)
{
    Vector3 avEdge[2];
    avEdge[0] = NavDungeon_ToWorld(pEdge->GetVertex(0), pWorld);
    avEdge[1] = NavDungeon_ToWorld(pEdge->GetVertex(1), pWorld);
    Vector3 avOther[2];
    avOther[0] = NavDungeon_ToWorld(pOther->GetVertex(0), pOtherWorld);
    avOther[1] = NavDungeon_ToWorld(pOther->GetVertex(1), pOtherWorld);
    return CRTNavMesh::IsSameEdge(avEdge, avOther);
}

// sub_9996E0. The binary checks every iterator (_Xran / _Xinvarg).
void CRTNavMeshDungeon::LinkBlockEdges(size_t nBlock)
{
    _SDunBlock* pBlock = m_vecBlock.at(nBlock);
    if (pBlock->m_pMapE8)
        return;
    pBlock->m_pMapE8 = new std::map<DWORD, DWORD>;
    std::vector<SNavBuildRecord3C>& vecEdge =
        static_cast<CRTNavMeshObj*>(pBlock->m_pNMO)->m_avecEdge[0];
    DWORD dwEdge = 0;
    for (std::vector<SNavBuildRecord3C>::iterator it = vecEdge.begin(); it != vecEdge.end();
         ++it, ++dwEdge)
    {
        if (!(it->byKind & 8))
            continue;
        for (std::vector<DWORD>::iterator itLink = pBlock->m_vec104.begin();
             itLink != pBlock->m_vec104.end(); ++itLink)
        {
            DWORD dwOther = *itLink;
            _SDunBlock* pOther = m_vecBlock.at(dwOther);
            pOther->LoadMesh();
            std::vector<SNavBuildRecord3C>& vecOther =
                static_cast<CRTNavMeshObj*>(pOther->m_pNMO)->m_avecEdge[0];
            WORD wOtherEdge = 0;
            std::vector<SNavBuildRecord3C>::iterator itOther = vecOther.begin();
            for (; itOther != vecOther.end(); ++itOther, ++wOtherEdge)
            {
                if ((itOther->byKind & 8)
                    && IsSameEdgeInWorld(&*it, &pBlock->m_matWorld, &*itOther,
                                         &pOther->m_matWorld))
                {
                    break;
                }
            }
            if (itOther != vecOther.end())
            {
                (*pBlock->m_pMapE8)[dwEdge] = MAKELONG((WORD)dwOther, wOtherEdge);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the dungeon file, the cell of a place and the move

namespace
{

// The 12-byte signature read in one piece (as SFileSignature of MapLoader.cpp).
struct SDofSignature
{
    char    sz[12];
};

// The four bytes at pBytes as a big-endian DWORD (the shift / or chain of sub_998970).
inline DWORD DofTag(const char* pBytes)
{
    DWORD dw = *reinterpret_cast<const DWORD*>(pBytes);
    DWORD dwTag = ((dw << 8) | (BYTE)pBytes[1]) << 8;
    dwTag = (dwTag | (BYTE)pBytes[2]) << 8;
    return dwTag | (dw >> 24);
}

// The row-vector transform by a matrix with the binary's order of the products (rows 1, 0,
// 2, then the translation).
inline void TransformPoint(Vector3* pOut, const Vector3* pIn, const Matrix44* pM)
{
    float x = pIn->x;
    float y = pIn->y;
    float z = pIn->z;
    pOut->x = pM->_21 * y + pM->_11 * x + pM->_31 * z + pM->_41;
    pOut->y = pM->_22 * y + pM->_12 * x + pM->_32 * z + pM->_42;
    pOut->z = pM->_23 * y + pM->_13 * x + pM->_33 * z + pM->_43;
}

}  // namespace

// sub_99E950 (archive in eax, header in edi): the signature in one 12-byte read, then the
// DWORDs one by one. eax: the archive.
CJArchiveFm& operator>>(CJArchiveFm& ar, SNavDofHeader& header)
{
    ar.ReadValue(*reinterpret_cast<SDofSignature*>(header.szSignature));
    for (int i = 0; i < 8; ++i)
        ar.ReadValue(header.adwValue[i]);
    return ar;
}

// sub_998970 (header in ecx, archive in esi)
BOOL CRTNavMeshDungeon::CheckHeader(SNavDofHeader* pHeader, CJArchiveFm* pArchive)
{
    char szName[0x400];
    pArchive->m_pFileManager->GetFileName(pArchive->m_hFile, szName, 0x400);
    if (pArchive->m_pFileManager->GetFileSize(pArchive->m_hFile, NULL) < 0x2C)
    {
        // "%s is not a Dungeon file!"
        BSMessageBoxPrintf("%s \xB4\xC2 \xBF\xC3\xB9\xD9\xB8\xA5 Dungeon \xC8\xAD\xC0\xCF\xC0\xCC "
                           "\xBE\xC6\xB4\xD4!", szName);
        return 0;
    }
    *pArchive >> *pHeader;
    if (DofTag(pHeader->szSignature + 4) != 0x444F4620)
    {
        BSMessageBoxPrintf("%s\xB4\xC2 Dungeon \xC8\xAD\xC0\xCF\xC0\xCC \xBE\xC6\xB4\xD4!", szName);
        return 0;
    }
    if (DofTag(pHeader->szSignature + 8) != 0x30313031)
    {
        // "The file version of %s does not match. [current version: %d - data file
        // version: %d]"
        BSMessageBoxPrintf("%s\xC0\xC7 \xC8\xAD\xC0\xCF \xB9\xF6\xC0\xFC\xC0\xCC \xB8\xC2\xC1\xF6 "
                           "\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9. [\xC7\xF6\xC0\xE7 \xB9\xF6\xC0\xFC"
                           ": %d - Data \xC8\xAD\xC0\xCF \xB9\xF6\xC0\xFC: %d]",
                           szName, 0x30313031, DofTag(pHeader->szSignature + 8));
        return 0;
    }
    return 1;
}

// sub_998DE0 (__thiscall on the archive, mesh pushed; CMapLoader::LoadDungeonMesh). The block
// and vector accesses are checked as in the binary.
BOOL CRTNavMeshDungeon::Load(CJArchiveFm* pArchive)
{
    SNavDofHeader header;
    memcpy(header.szSignature, "JMXVDOF 0101", 12);
    memset(header.adwValue, 0, sizeof(header.adwValue));
    if (!CheckHeader(&header, pArchive))
        return 0;
    m_wDungeonID = 0x8000;
    pArchive->Flush();
    pArchive->m_pFileManager->Seek(pArchive->m_hFile, header.adwValue[7], FILE_BEGIN);
    pArchive->Read((char*)&m_Box, sizeof(m_Box));
    pArchive->Flush();
    pArchive->m_pFileManager->Seek(pArchive->m_hFile, header.adwValue[0], FILE_BEGIN);

    DWORD dwBlockCount;
    pArchive->ReadValue(dwBlockCount);
    m_vecBlock.resize(dwBlockCount);
    DWORD dwIndex = 0;
    for (std::vector<_SDunBlock*>::iterator it = m_vecBlock.begin(); it != m_vecBlock.end();
         ++it, ++dwIndex)
    {
        *it = _SDunBlock::Alloc();
        (*it)->m_dwIndex = dwIndex;
        (*it)->m_pOwnerMesh = this;
        (*it)->Load(pArchive);
    }

    if (header.adwValue[2])
    {
        pArchive->Flush();
        pArchive->m_pFileManager->Seek(pArchive->m_hFile, header.adwValue[2], FILE_BEGIN);
        pArchive->ReadValue(m_Grid.m_adw00[1]);
        pArchive->ReadValue(m_Grid.m_adw00[2]);
        pArchive->ReadValue(m_Grid.m_adw00[3]);
        pArchive->ReadValue(m_Grid.m_adw00[0]);
        if ((int)m_Grid.m_adw00[0] > 0)
        {
            std::vector<DWORD> vecIndex;
            for (int i = 0; i < (int)m_Grid.m_adw00[0]; ++i)
            {
                DWORD dwKey;
                DWORD dwCount;
                pArchive->ReadValue(dwKey);
                pArchive->ReadValue(dwCount);
                vecIndex.resize(dwCount);
                DWORD* pFirst = &vecIndex.at(0);
                if (4 * dwCount)
                    pArchive->Read((char*)pFirst, 4 * dwCount);
                m_Grid.m_mapCell.insert(SNavDungeonGrid::CellMap::value_type(dwKey, vecIndex));
            }
        }
    }

    if (header.adwValue[1])
    {
        pArchive->Flush();
        pArchive->m_pFileManager->Seek(pArchive->m_hFile, header.adwValue[1], FILE_BEGIN);
        int nBlockCount;
        pArchive->ReadValue(nBlockCount);
        if (m_vecBlock.size() != (size_t)nBlockCount
            && !BSAssertDialog(NAVDUNGEON_LINE(573, 570), s_szRTNavMeshDungeonFile,
                               "m_sBlocks.size() == iBlockCount"))
        {
            DebugBreak();
        }
        for (std::vector<_SDunBlock*>::iterator it = m_vecBlock.begin(); it != m_vecBlock.end();
             ++it)
        {
            (*it)->ReadLinkedBlocks(pArchive);
        }
    }

#ifdef SRO_CLIENT
    // Client 0x43E8C0 ends here (the older source has no cell grid).
    return 1;
#else
    // The grid of 320 x 3200000 x 320 cells over the box (the quotients in x87 precision).
    float fDX = m_Box.vMax.x - m_Box.vMin.x;
    float fDY = m_Box.vMax.y - m_Box.vMin.y;
    float fDZ = m_Box.vMax.z - m_Box.vMin.z;
    m_nSizeX = 1 - (int)(fDX / -320.0);
    m_nSizeY = 1 - (int)(fDY / -3200000.0);
    m_nSizeZ = 1 - (int)(fDZ / -320.0);
    if (m_nSizeY * (__int64)m_nSizeZ * m_nSizeX > 0x7FFFFFFF
        && !BSAssertDialog(591, s_szRTNavMeshDungeonFile, "0"))
    {
        DebugBreak();
    }

    std::vector<NavBox> vecBox;
    for (size_t i = 0; i < m_vecBlock.size(); ++i)
    {
        _SDunBlock* pBlock = m_vecBlock[i];
        pBlock->LoadMesh();
        NavBox box;
        static_cast<CRTNavMeshObj*>(pBlock->m_pNMO)->GetBoundingBox(&pBlock->m_matWorld, &box);
        vecBox.push_back(box);
    }
    for (int z = 0; z < m_nSizeZ; ++z)
    {
        for (int y = 0; y < m_nSizeY; ++y)
        {
            double dY = (double)y * 3200000.0;
            double dZ = (double)z * 320.0;
            for (int x = 0; x < m_nSizeX; ++x)
            {
                NavBox cell;
                cell.vMin.x = (float)((double)x * 320.0 + m_Box.vMin.x);
                cell.vMin.y = (float)(m_Box.vMin.y + dY);
                cell.vMin.z = (float)(m_Box.vMin.z + dZ);
                cell.vMax.x = (float)(cell.vMin.x + 320.0);
                cell.vMax.y = (float)(cell.vMin.y + 3200000.0);
                cell.vMax.z = (float)(cell.vMin.z + 320.0);
                for (size_t i = 0; i < vecBox.size(); ++i)
                {
                    const NavBox& box = vecBox[i];
                    if (box.vMax.x >= (double)cell.vMin.x && box.vMax.y >= (double)cell.vMin.y
                        && box.vMax.z >= (double)cell.vMin.z && box.vMin.x <= (double)cell.vMax.x
                        && box.vMin.y <= (double)cell.vMax.y && box.vMin.z <= (double)cell.vMax.z)
                    {
                        DWORD dwKey = z + m_nSizeZ * (y + x * m_nSizeY);
                        m_mapCell[dwKey] = (DWORD)m_vecCell.size();
                        m_vecCell.push_back(dwKey);
                        break;
                    }
                }
            }
        }
    }
    m_dwCellCount = (DWORD)m_vecCell.size();
    return 1;
#endif
}

// sub_999AA0 (slot 3). Every block of the grid cell of the place is tried with the place in
// its space; the cell whose height is nearest to the place's y wins (dw00 the cell, dw04 the
// block, the position back in dungeon space). eax is left from the loop (void here).
void CRTNavMeshDungeon::ResolveCell(NavPlace* pPlace)
{
    std::vector<DWORD>* pBlocks = FindGridCell(&pPlace->pos);
    if (!pBlocks)
        return;
    float fBest = 9.9999997e37f;
    Vector3 vPos = pPlace->pos;
    for (std::vector<DWORD>::iterator it = pBlocks->begin(); it != pBlocks->end(); ++it)
    {
        _SDunBlock* pBlock = m_vecBlock.at(*it);
        pBlock->LoadMesh();
        const Matrix44& inv = pBlock->m_matInvWorld;
        Vector3 vLocal;
        vLocal.x = inv._31 * vPos.z + inv._21 * vPos.y + vPos.x * inv._11 + inv._41;
        vLocal.y = inv._12 * vPos.x + inv._22 * vPos.y + inv._32 * vPos.z + inv._42;
        vLocal.z = vPos.z * inv._33 + vPos.y * inv._23 + vPos.x * inv._13 + inv._43;
        CRTNavCellTri* pCell = static_cast<CRTNavMeshObj*>(pBlock->m_pNMO)->FindCell(&vLocal);
        if (!pCell)
            continue;
        const Matrix44& w = pBlock->m_matWorld;
        float fY = w._22 * vLocal.y + w._12 * vLocal.x + w._32 * vLocal.z + w._42;
        float fZ = vLocal.x * w._13 + vLocal.y * w._23 + vLocal.z * w._33 + w._43;
        float fDist = fY - vPos.y;
        if (fDist < 0.0)
            fDist = -fDist;
        if (fBest > fDist)
        {
            fBest = fDist;
            pPlace->x = w._31 * vLocal.z + w._11 * vLocal.x + w._21 * vLocal.y + w._41;
            pPlace->dw00 = (DWORD_PTR)pCell;
            pPlace->y = fY;
            pPlace->z = fZ;
            pPlace->dw04 = (DWORD_PTR)pBlock;
        }
    }
}

// sub_999CF0 (slot 2). The move runs in the space of the block of the current place (dw04):
// its object mesh moves the place, the circles of the block clip it (ClipMove); a crossed edge
// with flag 8 (result bit 2) leads into the linked block (LinkBlockEdges map), flag 4 (result
// bit 8) out through the block's entrance into the field (ResolveCell of the region manager).
DWORD CRTNavMeshDungeon::ResolveMove(int nArg1, int nArg2, NavPlace* pCur, NavPlace* pNew,
                                     SNavMoveContext* pCtx)
{
    CRegionManagerBody& rm = g_RegionManagerBody;
    rm.m_pCurInst = NULL;
    _SDunBlock* pBlock = reinterpret_cast<_SDunBlock*>(pCur->dw04);
    NavPlace cur;
    cur.dw00 = pCur->dw00;
    cur.wRegionID = pCur->wRegionID;
    cur.dw04 = pCur->dw04;
    TransformPoint(&cur.pos, &pCur->pos, &pBlock->m_matInvWorld);
    TransformPoint(&pNew->pos, &pNew->pos, &pBlock->m_matInvWorld);
    pNew->dw04 = pCur->dw04;
    Vector3 vSaved;     // set (and read) only with flag bit 0 of the manager
    if (rm.m_dwFlags & 1)
        vSaved = pNew->pos;

    DWORD dwResult = pBlock->m_pNMO->ResolveMove(nArg1, nArg2, &cur, pNew, pCtx);
    if (dwResult & 0x10000000)
        return dwResult;
    DWORD dwClip = pBlock->ClipMove(&cur.pos, &pNew->pos);
    if (dwClip & 0x10000000)
        return 0x10000000;
    if ((dwResult & 1) && (rm.m_dwFlags & 1))
    {
        SNavBuildRecord3C* pEdge = pCtx->pHitEdge;
        if (pEdge)
        {
            Vector3* pV0 = pEdge->GetVertex(0);
            Vector3* pV1 = pEdge->GetVertex(1);
            Vector3 vEdge;
            vEdge.x = pV1->x - pV0->x;
            vEdge.y = pV1->y - pV0->y;
            vEdge.z = pV1->z - pV0->z;
            vEdge.Normalize();
            // The direction is taken from the saved local target to the current place in
            // dungeon space, as in the binary.
            Vector3 vDir;
            vDir.x = vSaved.x - pCur->x;
            vDir.y = vSaved.y - pCur->y;
            vDir.z = vSaved.z - pCur->z;
            Vector3 vUp;
            vUp.x = 0.0f;
            vUp.y = 1.0f;
            vUp.z = 0.0f;
            vDir.Normalize();
            float fDot = vDir.y * vEdge.y + vDir.x * vEdge.x + vDir.z * vEdge.z;
            if (fDot < 0.0)
            {
                vUp.x = -0.0f;
                vUp.y = -1.0f;
                vUp.z = -0.0f;
            }
            Vector3 vCross;
            Vector3 vNormal;
            Vector3::TransformCoord(&vNormal, Vector3::Cross(&vCross, &vEdge, &vUp),
                                    &pBlock->m_matWorld);
            pCtx->dw08 = *reinterpret_cast<DWORD*>(&vNormal.x);
            pCtx->dw0C = *reinterpret_cast<DWORD*>(&vNormal.y);
            pCtx->dw10 = *reinterpret_cast<DWORD*>(&vNormal.z);
        }
    }
    if (dwClip & 1)
        dwResult = pBlock->m_pNMO->ResolveMove(nArg1, nArg2, &cur, pNew, pCtx) | 1;
    Vector3 vTmp;
    pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pBlock->m_matWorld);
    if (dwResult & 2)
    {
        LinkBlockEdges(pBlock->m_dwIndex);
        std::map<DWORD, DWORD>::iterator it = pBlock->m_pMapE8->find(pCtx->dw00);
        if (it != pBlock->m_pMapE8->end())
        {
            DWORD dwLink = it->second;
            _SDunBlock* pOther = GetValue7C(LOWORD(dwLink));
            pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pOther->m_matInvWorld);
            pNew->dw00 = (DWORD_PTR)static_cast<CRTNavMeshObj*>(pOther->m_pNMO)->EnterByEdge(
                HIWORD(dwLink), &pNew->pos);
            pNew->dw04 = (DWORD_PTR)pOther;
            pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pOther->m_matWorld);
            return dwResult;
        }
    }
    else
    {
        if (!(dwResult & 8))
            return dwResult;
        SDungeonEnterPos* pEnter = GetBlockEnterPos(pBlock->m_dwIndex);
        if (pEnter)
        {
            pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pBlock->m_matInvWorld);
            pNew->pos = *Vector3::TransformCoord(&vTmp, &pNew->pos, &pEnter->matWorld);
            pNew->wRegionID = pEnter->wRegionID;
            pNew->dw04 = 0;
            if (g_pRegionManager->ResolveCell(pNew, NULL))
                return dwResult;
        }
    }
    return 0x10000000;
}

CRTNavMesh* CNavObjMeshCache::Acquire(const std::string* pstrName)
{
    EntryMap::iterator it = m_mapMesh.find(*pstrName);
    if (it == m_mapMesh.end())
    {
        // The entry is built on the stack (nRef 1, the iterator cleared; the original leaves
        // pMesh to the load callback) and only inserted when the load succeeds.
        Entry entry;
        entry.nRef = 1;
        entry.pMesh = NULL;
        entry.itUnused = std::list<const std::string*>::iterator();
        if (!(m_pOwner->*m_pfnLoad)(pstrName, &entry.pMesh))
            return NULL;
        m_mapMesh.insert(EntryMap::value_type(*pstrName, entry));
        return entry.pMesh;
    }
    Entry& entry = it->second;
    if (!entry.nRef)
        m_listUnused.erase(entry.itUnused);
    ++entry.nRef;
    return entry.pMesh;
}
