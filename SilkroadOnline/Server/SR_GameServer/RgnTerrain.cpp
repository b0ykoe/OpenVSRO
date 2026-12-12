#include "SR_GameServer/RgnTerrain.h"
#include "ServerCommon/RefDataObj.h"
#include "NavMesh_new/MapLoader.h"
#include "ServerCommon/ReferenceData.h"
#include "NavMesh_new/RTNavMeshDungeon.h"
#include "ServerCommon/InstanceRecords.h"

#include <algorithm>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/ReferenceData.h"         // RefRegionRow
#include "EngineCommon/EngineMath.h"                // RegionID::GetNeighborIndex
#include "NavMesh_new/RegionID.h"                // RegionID::GetNeighborIndex
#include "SR_GameServer/GameServerExtern.h"        // g_pMap
#include "SR_GameServer/GObj.h"                    // CMap::FindRegion

#include "SR_GameServer/GameWorldExtern.h"         // g_pRegionManager
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/Region.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"         // g_pBSNet
#include "ServerCommon/ShardDB.h"               // g_pShardDB
#include "SR_GameServer/Game.h"                    // CGame::RemoveObject
#include "SR_GameServer/GameExtern.h"              // DBTable_CreateBoundHelper, CGObjFactory::CreateNPC
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GObjChar.h"                // DBTable_ReleaseRecord
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "NavMesh_new/RTNavEdge.h"               // CRTNavCell
#include "NavMesh_new/RTNavMeshDungeon.h"         // IDungeon
#include "BSLib/DB/Database.h"

namespace
{

const int TERRAIN_BLOCKS = 6;

}  // namespace

BS_IMPLEMENT_RUNTIME_CLASS(CRgnObject, NULL, NULL, &CRegion::classCRegion)

// ---------------------------------------------------------------------------------------------
// CRgnObject

CRgnObject::CRgnObject(WORD wRegionID)
    : CRegion(wRegionID)
{
    m_pNav = NULL;
    m_dw0C = 1;
    m_nType = 2;
    m_pCellTable = NULL;
}

CRgnObject::~CRgnObject()
{
    m_pCellTable = NULL;
}

BOOL CRgnObject::Initialize(const void* pRef, DWORD dwLayerCount)
{
    if (!CRegion::Initialize(pRef, dwLayerCount))
        return FALSE;
    const WORD* pwRegionID = (const WORD*)pRef;
    if (!(*pwRegionID & 0x8000))
        BSAssertFail();
    m_pNav = g_pRegionManager->GetRegionNav(*pwRegionID);
    if (!m_pNav)
    {
        BSAssertFail();
        return FALSE;
    }
    UINT nCells = (UINT)static_cast<IDungeon*>(m_pNav)->GetCellCount();
    if (!nCells)
        BSAssertFail();
    m_vecBlock.resize(nCells);
    for (UINT i = 0; i < nCells; ++i)
    {
        if (!m_vecBlock[i].Initialize(this, i, (WORD)dwLayerCount))
            return FALSE;
    }
    return TRUE;
}

CMsgBlock* CRgnObject::FindBlock(GOBJ_PLACE place)
{
    if (!(place.wRegionID & 0x8000))
        BSAssertFail();
    int nCell = (int)((CRTNavCell*)place.dw00)->GetDungeonCellIndex(&place);
    if (nCell < 0 || (UINT)nCell >= m_vecBlock.size())
        return NULL;
    return &m_vecBlock[nCell];
}

int CRgnObject::SendToLayer(WORD wLayerID, CMsg* pMsg)
{
    int nCount = (int)m_vecBlock.size();
    for (int i = 0; i < nCount; ++i)
        m_vecBlock[i].SendToLayerPCs(wLayerID, pMsg);
    // The original returns what the last send leaves in eax (void here; 0).
    return 0;
}

DWORD_PTR CRgnObject::CollectBlocks(const DWORD* /*pdwWorldLayer*/, const GOBJ_PLACE* pPlace,
                                float /*fRadius*/, MsgBlockVector* pOut)
{
    if (!pPlace->dw00)
        BSAssertFail();
    if ((short)pPlace->wRegionID >= 0)
        BSAssertFail();
    DWORD dwCell = ((CRTNavCell*)pPlace->dw00)->GetDungeonCellIndex(pPlace);
    if (dwCell & 0x80000000)
        return dwCell;
    DWORD dwCount = (DWORD)m_vecBlock.size();
    if (dwCell >= dwCount)
        return dwCount;
    CMsgBlockObject* pBlock = &m_vecBlock[dwCell];
    if (!pBlock)
        return BSAssertFail();
    pOut->push_back(pBlock);
    return pBlock->CollectObjectRegionBlocks(pOut);
}

BOOL CRgnObject::CreateNPCs(WORD wWorldLayer)
{
    return CreateRefNPCs(wWorldLayer);
}

CMsgBlock* CRgnObject::GetBlock(UINT nIndex)
{
    if (nIndex >= m_vecBlock.size())
        return NULL;
    return &m_vecBlock[nIndex];
}

void* CRgnObject::GetCellData(UINT nRow, UINT nColumn)
{
    if (!m_pCellTable)
    {
        BSAssertFail();
        return NULL;
    }
    std::vector<RGN_CELL_ROW*>& vecRow = m_pCellTable->vecRow;
    if (nRow < vecRow.size() && vecRow[nRow])
    {
        RGN_CELL_ROW* pRow = vecRow[nRow];
        if (nColumn < pRow->dwCount && pRow->pItems)
            return pRow->pItems + 12 * nColumn;
    }
    BSAssertFail();
    return NULL;
}

int CRgnObject::LinkRegion(CRegion* pRegion)
{
    if (std::find(m_vecLinked.begin(), m_vecLinked.end(), pRegion) == m_vecLinked.end())
    {
        m_vecLinked.push_back(pRegion);
        // The original returns what push_back leaves in eax (0 here).
        return 0;
    }
    if (pRegion->m_nType == -1)
        BSAssertFail();
    if ((DWORD)pRegion->m_nType >= 2)
        return BSAssertFail();
    return pRegion->m_nType;
}

DWORD_PTR CRgnObject::LinkNeighbours(const WORD* pwWorldLayer)
{
    if (!m_pRef || !m_pNav)
        BSAssertFail();
    for (UINT i = 0; i < m_vecBlock.size(); ++i)
    {
        if (!static_cast<IDungeon*>(m_pNav)->Slot08((int)i))
            continue;
        const SDungeonEnterPos* pLink = static_cast<IDungeon*>(m_pNav)->GetBlockEnterPos(i);
        if (!pLink)
            continue;
        if (!g_pMap)
            BSAssertFail();
        CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)pwWorldLayer, pLink->wRegionID);
        if (pRegion)
            LinkRegion(pRegion);
        else if (*pwWorldLayer == 1)
            BSAssertFail();
    }
    return (DWORD)m_vecBlock.size();
}

void CRgnObject::BuildBlocks()
{
    std::vector<UINT> vecLinkedCell;
    for (UINT i = 0; i < m_vecBlock.size(); ++i)
    {
        if (static_cast<IDungeon*>(m_pNav)->Slot08((int)i) == 1)
            vecLinkedCell.push_back(i);
        CMsgBlockObject* pBlock = &m_vecBlock[i];
        std::vector<DWORD> vecNeighbour;
        static_cast<IDungeon*>(m_pNav)->GetNeighbors(i, &vecNeighbour);
        for (UINT k = 0; k < vecNeighbour.size(); ++k)
        {
            int nCell = (int)vecNeighbour[k];
            if (nCell < 0 || (UINT)nCell >= m_vecBlock.size())
                BSAssertFail();
            pBlock->Link(&m_vecBlock[nCell]);
        }
    }

    for (std::vector<UINT>::iterator it = vecLinkedCell.begin(); it != vecLinkedCell.end(); ++it)
    {
        const SDungeonEnterPos* pLink = static_cast<IDungeon*>(m_pNav)->GetBlockEnterPos(*it);
        if (!pLink)
            continue;
        DWORD dwWorldLayer = 0x00010001;
        if (!g_pMap)
            BSAssertFail();
        CRegion* pTerrain = (CRegion*)CMap::FindRegion(&dwWorldLayer, pLink->wRegionID);
        // A missing region is used after the assert like in the original.
        if (!pTerrain || pTerrain->m_nType)
            BSAssertFail();
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = pLink->wRegionID;
        place.w0A = 0;          // the original leaves the stack's high WORD here
        place.x = pLink->vPos.x;
        place.y = pLink->vPos.y;
        place.z = pLink->vPos.z;
        CMsgBlockTerrain* pTerrainBlock = static_cast<CMsgBlockTerrain*>(
            pTerrain->FindBlock(place));
        if (!pTerrainBlock)
        {
            BSAssertFail();
            continue;
        }
        CMsgBlockObject* pBlock = &m_vecBlock[*it];
        pTerrainBlock->LinkObjectBlock(pBlock);
        // 0x538270 (the folded vector search IDA names Party::HasMember).
        if (std::find(pBlock->m_vecLinked.begin(), pBlock->m_vecLinked.end(), pTerrainBlock) ==
            pBlock->m_vecLinked.end())
        {
            BSAssertFail();
        }
    }
}

DWORD CRgnObject::BuildBlockDiffs()
{
    for (UINT i = 0; i < m_vecBlock.size(); ++i)
        m_vecBlock[i].BuildDiffs();
    return (DWORD)m_vecBlock.size();
}

BOOL CRegion::CreateRefNPCs(WORD wWorldLayer)
{
    CShardDB* pDB = g_pShardDB;
    if (!pDB)
    {
        BSAssertFail();
        pDB = g_pShardDB;
    }
    CDBTable* pTable = pDB->GetTable(27);
    if (!pTable)
        return FALSE;

    // The spawn entries of the reference region (+0x90; each entry +8 the ID of the record).
    const std::vector<RefObjCommon*>& vecSpawn = m_pRef->vecStruct;
    for (UINT i = 0; i < vecSpawn.size(); ++i)
    {
        const RefObjCommon* pSpawn = vecSpawn[i];
        if (!pSpawn)
            BSAssertFail();
        CDBRecord* pRecord = ((CDBTable*)pTable)->CreateRecord();
        DWORD dwID = (DWORD)pSpawn->ID;
        static_cast<CInstanceStruct*>(pRecord)->m_nRefObjID = (int)dwID;
        if (!dwID)
            BSAssertFail();
        if (wWorldLayer == 0xFFFF)
            BSAssertFail();
        CGObjChar* pNPC = CGObjFactory::CreateNPC(wWorldLayer, pRecord, NULL, NULL, 1);
        if (!pNPC)
        {
            ((CDBTable*)pTable)->FreeRecord(pRecord);
            return FALSE;
        }

        // The position block +0xD8 of the NPC's reference object: +0 the region (through a
        // pointer), +4 the angle in degrees, +6 / +8 / +A x, y, z.
        const RefObjCommon* pPos = ((const CInstanceObj*)pNPC->m_pRecord)->m_pRefObj;
        if (pPos == NULL)
            BSAssertFail();
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = *(const WORD*)pPos->pRegion;
        place.w0A = 0;          // the original leaves the stack's high WORD here

        place.x = (float)(short)pPos->OffsetX;
        place.y = (float)(short)pPos->OffsetY;
        place.z = (float)(short)pPos->OffsetZ;
        float fAngle = (float)((double)(WORD)pPos->Dir * 0.01745329238474369);
        if (!pNPC->EnterWorld(wWorldLayer, place, place, fAngle, 1))
        {
            if (!g_pGame)
                BSAssertFail();
            g_pGame->RemoveObject(pNPC);
            return FALSE;
        }
    }
    return TRUE;
}

void CRegion::WriteTime(int nOne, CMsg* pMsg)
{
    SendToLayer((WORD)nOne, pMsg);
}

BS_IMPLEMENT_RUNTIME_CLASS(CRgnProxyTerrain, NULL, NULL, &CRegion::classCRegion)

// ---------------------------------------------------------------------------------------------
// CRgnProxyTerrain

CRgnProxyTerrain::CRgnProxyTerrain(WORD wServerIndex)
    : CRegion(wServerIndex)
{
    m_dw0C = 0;
    m_nType = 1;
}

BOOL CRgnProxyTerrain::CanEnter(CGObj* pObj, CRegion* pOldRegion)
{
    BOOL bResult = CRegion::CanEnter(pObj, pOldRegion);
    if (!bResult)
        return bResult;
    return pObj->CanEnterProxyTerrain() != 0;
}

BS_IMPLEMENT_RUNTIME_CLASS(CRgnTerrain, NULL, NULL, &CRegion::classCRegion)

const int g_aRegionNeighborStep[8][2] =
{
    { -1, -1 }, { 0, -1 }, { 1, -1 },
    { -1,  0 },            { 1,  0 },
    { -1,  1 }, { 0,  1 }, { 1,  1 },
};

// ---------------------------------------------------------------------------------------------
// CRgnTerrain

CRgnTerrain::CRgnTerrain(WORD wServerIndex)
    : CRegion(wServerIndex)
{
    m_dw0C = 1;
    m_nType = 0;
    m_vecLinked.resize(8);
    std::fill(m_vecLinked.begin(), m_vecLinked.end(), (CRegion*)NULL);
}

BOOL CRgnTerrain::Initialize(const void* pRef, DWORD dwLayerCount)
{
    BOOL bResult = CRegion::Initialize(pRef, dwLayerCount);
    if (!bResult)
        return bResult;
    InitializeBlocks(dwLayerCount);
    return TRUE;
}

BOOL CRgnTerrain::InitializeBlocks(DWORD dwLayerCount)
{
    BOOL bResult = FALSE;
    for (int nZ = 0; nZ < TERRAIN_BLOCKS; ++nZ)
    {
        for (int nX = 0; nX < TERRAIN_BLOCKS; ++nX)
        {
            bResult = m_aBlock[nZ][nX].Initialize(this, MAKELONG(nZ, nX), (WORD)dwLayerCount);
        }
    }
    return bResult;
}

CMsgBlock* CRgnTerrain::FindBlock(GOBJ_PLACE place)
{
    double dX = place.x;
    double dZ = place.z;
    if (dX < 0.0 || dX >= 1920.0 || dZ < 0.0 || dZ >= 1920.0)
        BSAssertFail();
    UINT nX = (UINT)(int)(dX / 320.0);
    UINT nZ = (UINT)(int)(dZ / 320.0);
    if (nX > 5 || nZ >= 6)
        BSAssertFail();
    return &m_aBlock[0][0] + nZ * TERRAIN_BLOCKS + nX;
}

int CRgnTerrain::SendToLayer(WORD wLayerID, CMsg* pMsg)
{
    for (int nZ = 0; nZ < TERRAIN_BLOCKS; ++nZ)
    {
        for (int nX = 0; nX < TERRAIN_BLOCKS; ++nX)
            m_aBlock[nZ][nX].SendToLayerPCs(wLayerID, pMsg);
    }
    // The original returns what the last send leaves in eax (void here; 0).
    return 0;
}

DWORD_PTR CRgnTerrain::CollectBlocks(const DWORD* pdwWorldLayer, const GOBJ_PLACE* pPlace,
                                 float fRadius, MsgBlockVector* pOut)
{
    if (fRadius < 1.0f)
        fRadius = 1.0f;
    else if (fRadius >= 310.0f)
        fRadius = 310.0f;

    // The region of each point: x in the low byte, z in the high byte, one step over the edge.
    WORD wRegionID = pPlace->wRegionID;
    float fX0 = pPlace->x + -fRadius;
    float fZ0 = pPlace->z + -fRadius;
    int nLastZ = -100000000;
    for (int nRow = 0; nRow < 3; ++nRow)
    {
        int nLastX = -100000000;
        float fZ = (float)((double)nRow * fRadius + fZ0);
        BYTE byRegionZ;
        int nCellZ;
        if (fZ < 0.0f)
        {
            byRegionZ = (BYTE)(((const BYTE*)&pPlace->wRegionID)[1] - 1);
            nCellZ = 5;
        }
        else if (fZ >= 1920.0)
        {
            byRegionZ = (BYTE)(((const BYTE*)&pPlace->wRegionID)[1] + 1);
            nCellZ = 0;
        }
        else
        {
            byRegionZ = ((const BYTE*)&pPlace->wRegionID)[1];
            nCellZ = (int)(fZ / 320.0);
        }
        wRegionID = (WORD)((wRegionID & 0xFF) | (byRegionZ << 8));
        if (nCellZ == nLastZ)
            continue;

        for (int nCol = 0; nCol < 3; ++nCol)
        {
            float fX = (float)((double)nCol * fRadius + fX0);
            BYTE byRegionX;
            int nCellX;
            if (fX < 0.0f)
            {
                byRegionX = (BYTE)(((const BYTE*)&pPlace->wRegionID)[0] - 1);
                nCellX = 5;
            }
            else if (fX >= 1920.0)
            {
                byRegionX = (BYTE)(((const BYTE*)&pPlace->wRegionID)[0] + 1);
                nCellX = 0;
            }
            else
            {
                byRegionX = ((const BYTE*)&pPlace->wRegionID)[0];
                nCellX = (int)(fX / 320.0);
            }
            wRegionID = (WORD)((wRegionID & 0xFF00) | byRegionX);
            if (nCellX == nLastX)
                continue;

            if (!g_pMap)
                BSAssertFail();
            CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)pdwWorldLayer, wRegionID);
            if (!pRegion || !pRegion->m_dw0C || !pRegion->IsActive())
                continue;
            if ((UINT)nCellX > 5 || (UINT)nCellZ > 5)
                continue;
            CMsgBlock* pBlock = pRegion->GetBlock(MAKELONG(nCellZ, nCellX));
            if (!pBlock)
                continue;
            pOut->push_back(pBlock);
            nLastX = nCellX;
        }
        nLastZ = nCellZ;
    }
    return 3;
}

BOOL CRgnTerrain::CreateNPCs(WORD wWorldLayer)
{
    return CreateRefNPCs(wWorldLayer);
}

CMsgBlock* CRgnTerrain::GetBlock(UINT nIndex)
{
    return &m_aBlock[0][0] + LOWORD(nIndex) * TERRAIN_BLOCKS + HIWORD(nIndex);
}

int CRgnTerrain::LinkRegion(CRegion* pRegion)
{
    if (pRegion->m_nType == -1)
        BSAssertFail();
    if (pRegion->m_nType != 0 && pRegion->m_nType != 1)
        return BSAssertFail();
    if (!pRegion->m_pRef)
        BSAssertFail();
    WORD wOther = pRegion->m_pRef->wRegionID;
    if (!m_pRef)
        BSAssertFail();
    WORD wThis = m_pRef->wRegionID;
    int nDX = (int)(wOther & 0xFF) - (int)(wThis & 0xFF);
    int nDZ = (int)(wOther >> 8) - (int)(wThis >> 8);
    UINT nDir = 0;
    while (nDX != g_aRegionNeighborStep[nDir][0] || nDZ != g_aRegionNeighborStep[nDir][1])
    {
        if ((int)++nDir >= 8)
            return BSAssertFail();
    }
    if (m_vecLinked[nDir])
        BSAssertFail();
    m_vecLinked[nDir] = pRegion;
    return (int)m_vecLinked.size();
}

DWORD_PTR CRgnTerrain::LinkNeighbours(const WORD* pwWorldLayer)
{
    // The result is what the last entry leaves in eax: the reference region for an empty one,
    // else the link's, the log's or the missing region's (NULL) value.
    DWORD_PTR dwResult = 0;
    for (int i = 0; i < 10; ++i)
    {
        const RefRegionRow* pRef = m_pRef;
        dwResult = (DWORD_PTR)pRef;
        const RefRegionRow* pLinked = pRef->apLinkedRegion[i];
        if (!pLinked)
            continue;
        if (!g_pMap)
            BSAssertFail();
        CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)pwWorldLayer, pLinked->wRegionID);
        dwResult = (DWORD_PTR)pRegion;
        if (pRegion)
        {
            dwResult = (DWORD)LinkRegion(pRegion);
        }
        else if (*pwWorldLayer == 1)
        {
            const BYTE* pbyThis = (const BYTE*)m_pRef;
            const BYTE* pbyLinked = (const BYTE*)pLinked;
            dwResult = (DWORD)LogPrintf(0x2000001, "LINK_REGION ERROR [(%d,%d) -> (%d,%d)]",
                                        pbyThis[0], pbyThis[1], pbyLinked[0], pbyLinked[1]);
        }
    }
    return dwResult;
}

CRegion* CRgnTerrain::GetNeighbourRegion(int nDir)
{
    if (nDir < 0 || nDir >= 9)
        BSAssertFail();
    if (nDir == 8)
        return this;
    return m_vecLinked[nDir];
}

CMsgBlock* CRgnTerrain::GetNeighbourBlock(int nZ, int nX)
{
    int nCellZ = (nZ + 6) % 6;
    int nCellX = (nX + 6) % 6;
    int nDir = RegionID::GetNeighborIndex((nX + 6) / 6 - 1, (nZ + 6) / 6 - 1);
    CRegion* pRegion = GetNeighbourRegion(nDir);
    if (!pRegion || !pRegion->m_dw0C)
        return NULL;
    if (pRegion->m_nType == -1)
        BSAssertFail();
    if (pRegion->m_nType != 0 && pRegion->m_nType != 1)
        return NULL;
    return pRegion->GetBlock(MAKELONG(nCellZ, nCellX));
}

void CRgnTerrain::BuildBlocks()
{
    for (int nZ = 0; nZ < TERRAIN_BLOCKS; ++nZ)
    {
        for (int nX = 0; nX < TERRAIN_BLOCKS; ++nX)
        {
            CMsgBlockTerrain* pBlock = &m_aBlock[nZ][nX];
            DWORD dwID = pBlock->m_dwID;
            for (int nDir = 0; nDir < 8; ++nDir)
            {
                CMsgBlock* pNeighbour = GetNeighbourBlock(
                    LOWORD(dwID) + g_aRegionNeighborStep[nDir][1],
                    HIWORD(dwID) + g_aRegionNeighborStep[nDir][0]);
                if (pNeighbour)
                    pBlock->Link(pNeighbour);
            }
        }
    }
}

DWORD CRgnTerrain::BuildBlockDiffs()
{
    for (int nZ = 0; nZ < TERRAIN_BLOCKS; ++nZ)
    {
        for (int nX = 0; nX < TERRAIN_BLOCKS; ++nX)
            m_aBlock[nZ][nX].BuildDiffs();
    }
    // The original returns what the last BuildDiffs leaves in eax (void here; 0).
    return 0;
}
