#include "SR_GameServer/WorldMap.h"

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/RefRecords.h"            // RefClimateData
#include "ServerCommon/ReferenceData.h"         // CReferenceData, RefRegionRow
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/GameExtern.h"              // g_wGameServerIndex
#include "SR_GameServer/GameServerExtern.h"        // g_pMap, g_pGameWorldMgr, g_pGameReferenceData
#include "SR_GameServer/GameWorldExtern.h"         // g_pRegionManager
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/Region.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/RgnTerrain.h"

#include "SR_GameServer/WorldLayerObjContainer.h"
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"         // g_pBSNet
#include "ServerCommon/RefDataTeleport.h"
#include "SR_GameServer/Game.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/EventArg.h"

// ---------------------------------------------------------------------------------------------
// CWorldMap

// ---------------------------------------------------------------------------------------------
// Provided by GS76 (CGameWorld slot 9, +0x24: the world map of the world) and GS10x
// (sub_6A2E20 RefRegionRow::AddEventZone, defined below: the "OBJECT" event zone joins its
// reference region).

MAP_DATA_ENTRY* MapData_Find(WORD wRegionID)
{
    return MapFindValue(g_mapMapData, wRegionID);
}

CWorldMap::CWorldMap()
{
    m_dw18 = 0;
    m_dw1C = 0;
    m_wWorldID = 0;
    m_wMaxCount = 0;
    m_wServerIndex = 0;
}

CWorldMap::~CWorldMap()
{
    Release();
}

BOOL CWorldMap::Create(WORD wWorldID, WORD wMaxCount)
{
    m_wWorldID = wWorldID;
    m_wMaxCount = wMaxCount;
    LogPrintf(0, "Loading GameWorld WorldSet[%d] Regions!!", wWorldID);
    if (!LoadRegions())
        return 0;
    if (!AssignClimates())
    {
        LogPrintf(0x2000000, "Assign RefClimate failed!!!");
        return 0;
    }
    if (m_mapRegion.size())
        LogPrintf(0, "Region Data count[ %d ] Loading is completed!!", m_mapRegion.size());
    else
        LogPrintf(0x2000000, "There is no assigned region!!! check out _RefRegion Table !!!");
    ActivateRegions();
    return 1;
}

void CWorldMap::Release()
{
    // The regions CreateRegion loaded at the navigation data (the proxies are not) are released
    // there. The binary does that for world 1 only: with another world of type 0 in _RefGame_World
    // the region manager still has regions at the server's end, which is an assert and exit code
    // 3. It also deletes the regions of world 1 only; here every world deletes them.
    if (!g_pGameWorldMgr)
        BSAssertFail();
    BOOL bLoaded = !m_mapRegion.empty() && g_pGameWorldMgr->CanReturnTo(m_wWorldID) == 1;
    for (RegionMap::iterator it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (bLoaded && pRegion->IsActive() == 1)
        {
            if (!pRegion->m_pRef)
                BSAssertFail();
            g_pRegionManager->ReleaseRegion(pRegion->m_pRef->wRegionID, 0);
        }
        delete pRegion;
    }
    m_mapRegion.clear();
}

BOOL CWorldMap::InitializeStructures()
{
    for (RegionMap::iterator it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (pRegion->IsActive() == 1)
            pRegion->CreateNPCs(m_wWorldID);
    }
    return 1;
}

int CWorldMap::OnShardMsg(CMsg* pMsg)
{
    int nCount = pMsg->ReadForwardOnly<BYTE>();
    WORD wTime = 0;
    for (int i = 0; i < nCount; ++i)
    {
        DWORD dwClimateID;
        pMsg->Read(dwClimateID);
        pMsg->Read(wTime);
        ClimateRegionMap::iterator it = m_mapClimate.find(dwClimateID);
        if (it == m_mapClimate.end())
            continue;
        std::vector<CRegion*>& vecRegion = it->second;
        for (UINT k = 0; k < vecRegion.size(); ++k)
        {
            CRegion* pRegion = vecRegion[k];
            if (pRegion->m_nType == -1)
                BSAssertFail();
            if ((DWORD)pRegion->m_nType > 1 || !pRegion->IsActive())
                BSAssertFail();
            pRegion->SetTime(&wTime);
        }
    }
    // Without entries eax keeps the count read (the low byte); else the loop counter.
    return nCount;
}

BOOL CWorldMap::LoadRegions()
{
    std::vector<DWORD> vecRegionID;
    std::vector<WORD> vecObjectRegionID;
    if (!g_pMap)
        BSAssertFail();
    CMap::GetServerRegionsOfWorld(m_wWorldID, &vecRegionID);
    int nCount = (int)vecRegionID.size();
    int nLastPercent = 0;
    int nProgress = 0;
    for (std::vector<DWORD>::iterator it = vecRegionID.begin(); it != vecRegionID.end();
         ++it, nProgress += 10)
    {
        WORD wRegionID = (WORD)*it;
        if (!g_pGameReferenceData)
            BSAssertFail();
        CReferenceData* pRefData = reinterpret_cast<CReferenceData*>(g_pGameReferenceData);
        CReferenceData::RefRegionMap::iterator itRef = pRefData->m_mapRegion.find(wRegionID);
        if (itRef == pRefData->m_mapRegion.end())
            continue;
        const RefRegionRow* pRef = itRef->second;
        if (!pRef)
            continue;
        WORD wID = pRef->wRegionID;
        int nType = ((wID & 0x8000) == 0x8000) ? 2 : 0;
        if (!CreateRegion(pRef, nType))
            return 0;
        m_wServerIndex = (WORD)pRef->AssocServer;
        if (nType == 2)
            vecObjectRegionID.push_back(wID);
        int nPercent = nProgress / nCount;
        if (nPercent != nLastPercent)
        {
            nLastPercent = nPercent;
            LogPrintf(0, "load real region : %d%%", 10 * nPercent);
        }
    }

    if (!g_pAINavDataManager)
        BSAssertFail();
    if (!g_pAINavDataManager->LoadSimpleDungeonData(vecObjectRegionID))
        return 0;

    for (UINT i = 0; i < vecObjectRegionID.size(); ++i)
    {
        WORD wRegionID = vecObjectRegionID[i];
        MAP_DATA_ENTRY* pEntry = MapData_Find(wRegionID);
        CRegion* pRegion = MapFindValue(m_mapRegion, (DWORD)wRegionID);
        if (!pEntry)
            BSAssertFail();
        // A missing region is used like in the original.
        if (!pRegion->IsActive())
        {
            BSAssertFail();
        }
        else
        {
            if (pRegion->m_nType == -1)
                BSAssertFail();
            if ((DWORD)pRegion->m_nType <= 1)
                BSAssertFail();
        }
        if (pEntry)
        {
            // The entry of the data 0xCD7DF0 is the cell table of the dungeon region (the same
            // layout: a DWORD, then the vector of rows).
            CRgnObject* pObjRegion = static_cast<CRgnObject*>(pRegion);
            if (pObjRegion->m_pCellTable)
                BSAssertFail();
            pObjRegion->m_pCellTable = reinterpret_cast<RGN_CELL_TABLE*>(pEntry);
        }
    }
    return 1;
}

CRegion* CWorldMap::CreateRegion(const RefRegionRow* pRef, int nType)
{
    WORD wRegionID = pRef->wRegionID;
    WORD wServerIndex = g_wGameServerIndex;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    if (g_pGameWorldMgr->CanReturnTo(m_wWorldID) == 1 && nType != 1 &&
        !g_pRegionManager->LoadRegion(wRegionID, 0))
    {
        LogPrintf(0x2000000, "REGIONMGR failed to load %d(x:%d, z:%d) region", wRegionID,
                  wRegionID & 0xFF, wRegionID >> 8);
        return NULL;
    }

    CRegion* pRegion;
    switch (nType)
    {
    case 0:
        pRegion = new CRgnTerrain(wServerIndex);
        break;
    case 1:
        pRegion = new CRgnProxyTerrain(wServerIndex);
        break;
    case 2:
        pRegion = new CRgnObject(wServerIndex);
        break;
    default:
        BSAssertFail();
        return NULL;
    }
    if (!pRegion)
    {
        BSAssertFail();
        return NULL;
    }
    if (!pRegion->Initialize(pRef, m_wMaxCount))
    {
        delete pRegion;
        return NULL;
    }
    m_mapRegion[pRef->wRegionID] = pRegion;
    return pRegion;
}

BOOL CWorldMap::AssignClimates()
{
    for (RegionMap::iterator it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (pRegion->m_nType == -1)
            BSAssertFail();
        if ((DWORD)pRegion->m_nType > 1 || !pRegion->IsActive())
            continue;

        const RefRegionRow* pRef = pRegion->m_pRef;
        DWORD dwClimateID;
        if (pRef && pRef->pClimate)
        {
            dwClimateID = (DWORD)pRef->pClimate->ID;
        }
        else
        {
            BSAssertFail();
            LogPrintf(0x2000000, "RegionInformation is invalid!!!");
            dwClimateID = 0;
        }
        if (!dwClimateID)
        {
            BSAssertFail();
            if (!pRegion->m_pRef)
                BSAssertFail();
            LogPrintf(0x2000000, "Region has no assigned RefClimate! REGIONID[%d]",
                      pRegion->m_pRef->wRegionID);
            return 0;
        }
        m_mapClimate[dwClimateID].push_back(pRegion);
    }
    return 1;
}

void CWorldMap::ActivateRegions()
{
    if (m_wWorldID == 0xFFFF)
        BSAssertFail();
    WORD awWorldLayer[2];
    awWorldLayer[0] = m_wWorldID;
    awWorldLayer[1] = 1;

    RegionMap::iterator it;
    for (it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (pRegion->m_nType == -1)
            BSAssertFail();
        if ((DWORD)pRegion->m_nType <= 1)
            pRegion->Activate(awWorldLayer);
    }
    for (it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (pRegion->m_nType == 2)
            pRegion->Activate(awWorldLayer);
    }
    for (it = m_mapRegion.begin(); it != m_mapRegion.end(); ++it)
        it->second->BuildBlockDiffs();
}

// ---------------------------------------------------------------------------------------------
// The world map functions of Map.h (CMap's calls)

CWorldMap* WorldMap_New()
{
    return new CWorldMap;
}

WORD CWorldMap::GetWorldID()
{
    return m_wWorldID;
}

RegionMap* CWorldMap::GetRegions()
{
    return &m_mapRegion;
}
