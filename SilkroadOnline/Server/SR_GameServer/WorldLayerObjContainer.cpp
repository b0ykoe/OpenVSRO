#include "SR_GameServer/WorldLayerObjContainer.h"

#include "SR_GameServer/MsgBlockTerrain.h"
#include <algorithm>
#include <new>
#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"         // g_pBSNet
#include "SR_GameServer/AgentMsg.h"
#include "SR_GameServer/FleaMarket.h"              // CGObjPC::GetClientContext
#include "SR_GameServer/FMarketManager.h"
#include "EngineCommon/EngineMath.h"                // Vector3::Normalize
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"                // m_pCmdSource
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPCProvidedB.h"         // g_PCDataBuffer
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/Region.h"
#include "SR_GameServer/RgnTerrain.h"
#include "SR_GameServer/AINavDataManager.h"
#include "NavMesh_new/RTNavEdge.h"               // CRTNavCell
#include "NavMesh_new/RTNavMeshDungeon.h"         // IDungeon
#include <math.h>
#include <stdlib.h>
#include <string>
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/RefDataTeleport.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameExtern.h"              // g_wGameServerIndex
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorld_Siege.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GameEventArg.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/WorldMap.h"
#include "SR_GameServer/EventArg.h"

// ---------------------------------------------------------------------------------------------
// CWorldLayerObjContainer

// ---------------------------------------------------------------------------------------------
// Provided by GS76 (CGameWorld slot 9, +0x24: the world map of the world) and GS10x
// (sub_6A2E20 RefRegionRow::AddEventZone, defined below: the "OBJECT" event zone joins its
// reference region).

namespace
{

// The stream 0xCD7DFC (0x18 bytes, a CMsgStream; +14 the source 0xCD7E10). The blocks attach it
// to a packet or to the data buffer 0xC66A00 for each use.
DWORD s_adwBlockStream[sizeof(CMsgStream) / sizeof(DWORD)];

C_ASSERT(sizeof(s_adwBlockStream) == 0x18);

inline CMsgStream& BlockStream()
{
    return *reinterpret_cast<CMsgStream*>(s_adwBlockStream);
}

// sub_42C8F0 on the stream 0xCD7DFC.
inline CMsgStream& BlockStream_Attach(CMsg* pMsg)
{
    CMsgStream& stream = BlockStream();
    new (&stream) CMsgStream(pMsg);
    return stream;
}

// The data buffer 0xC66A00 emptied and the stream 0xCD7DFC attached to it (inlined
// sub_4CBDE0).
inline CMsgStream& BlockStream_AttachBuffer()
{
    g_PCDataBuffer.m_nWritePos = 0;
    g_PCDataBuffer.m_nReadPos = 0;
    CMsgStream& stream = BlockStream();
    stream.AttachBuffer(&g_PCDataBuffer);
    return stream;
}

// The agent message 0xCD7E18 of the layer sends.
CAgentMsg s_BlockAgentMsg;

inline WORD GetLayerID(CGObj* pObj)
{
    return pObj->m_WorldContext.m_wLayerID;
}

// The game worlds of the manager (the map +4, by ID; CGameWorldMgr::GetWorlds).
typedef CGameWorldMgr::WorldMap GameWorldMap;

// The region data of a world (+0xC set: its server is up).
inline BOOL RegionData_IsOnline(const BYTE* pRegion)
{
    return pRegion && ((const CRegion*)pRegion)->m_dw0C == 1;
}

inline BOOL IsEqualNoCase(const char* psz, const char* pszWith)
{
    return CompareStringA(0x400, 0x10001, psz, lstrlenA(psz), pszWith, lstrlenA(pszWith)) ==
           CSTR_EQUAL;
}

// The message 0x3027 of one region: the time of the game, then the region's part;
// released (the region only copies it).
void SendRegionTime(CRegion* pRegion, CGame* pGame)
{
    CMsg* pMsg = GameMsg_Alloc(0x3027);
    pGame->m_Time.WriteToMsg(pMsg);
    pRegion->WriteTime(1, pMsg);
    pMsg->m_wReadPos = pMsg->m_wWritePos;
    g_pBSNet->ReleaseMsg(pMsg);
}

// The exit function sub_530020: cleared, then the map destroyed.
struct MapDataCleaner
{
    ~MapDataCleaner() { MapData_Clear(); }
};

MapDataCleaner s_MapDataCleaner;

}  // namespace

// The regions of a game world (the world map +8 of the world, its map +0xC).
RegionMap* CGameWorld::GetRegionMap()
{
    return &GetWorldMap()->m_mapRegion;
}

void CRegion::SetOnline(BOOL bOnline)
{
    m_dw0C = bOnline;
}

// The server body ID (WORD +8) and the online state (+0xC) of a region.
WORD CRegion::GetBodyID() const
{
    return m_wRegionID;
}

// ---------------------------------------------------------------------------------------------
// The data 0xCD7DF0

MapDataMap g_mapMapData;

void MAP_DATA_ENTRY::FreeItems()
{
    size_t nCount = vecItem.size();
    for (size_t i = 0; i < nCount; ++i)
    {
        MAP_DATA_ITEM* pItem = vecItem[i];
        if (pItem)
        {
            if (pItem->pBuffer)
            {
                delete[] pItem->pBuffer;
                pItem->pBuffer = NULL;
            }
            delete pItem;
        }
    }
    vecItem.clear();
}

void MapData_Clear()
{
    for (MapDataMap::iterator it = g_mapMapData.begin(); it != g_mapMapData.end(); ++it)
    {
        MAP_DATA_ENTRY* pEntry = it->second;
        pEntry->FreeItems();
        if (pEntry)
            delete pEntry;
    }
    g_mapMapData.clear();
}

// ---------------------------------------------------------------------------------------------
// CMap


CMap::CMap()
{
}

CMap::~CMap()
{
    Clear();
}

void CMap::Clear()
{
    for (WorldMapMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        CWorldMap* pMap = it->second;
        WORD wWorldID = pMap->GetWorldID();
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
        if (pWorld)
            pWorld->SetWorldMap(NULL);
        else
            BSAssertFail();
        pMap->Release();
    }
    MapData_Clear();
    g_pRegionManager->Clear();
}

BOOL CMap::Initialize(const char* pszPath)
{
    if (lstrlenA(pszPath) <= 0)
        BSAssertFail();
    g_pRegionManager->SetZoneCallback(&CMap::OnEventZoneObject);
    if (!g_pRegionManager->Load(0, pszPath, 1, 0) || !CreateWorldMaps())
        return 0;
    g_pRegionManager->VisitMeshes();
    if (!GetSingleton_CGameWorldMgr()->FindWorld(1))
        BSAssertFail();
    CWorldMap* pWorld1 = FindWorldMap(1);
    if (!pWorld1)
        BSAssertFail();
    m_itRegion = pWorld1->GetRegions()->begin();
    LogPrintf(0, "Creating Map is completed!!");
    g_pRegionManager->ActivateMeshes(0);

    // The objects of the event zones (counted, the map is walked in step).
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    CReferenceData::RefEventZoneMap& zones = pRef->m_mapEventZone;
    size_t nCount = zones.size();
    CReferenceData::RefEventZoneMap::iterator it = zones.begin();
    if (!nCount)
        return 1;
    for (size_t i = 0;;)
    {
        RefTeleportLinkedEvent* pZone = it->second;
        SNavCallBack* pObj = g_pRegionManager->CreateZoneObject(it->first,
                                                                &pZone->CodeName128, 1);
        pZone->dwDC = (DWORD_PTR)pObj;
        if (IsEqualNoCase(pZone->str20.c_str(), "GATE"))
            ((SNavCallBack*)pZone->dwDC)->m_dwGate = 1;
        if (IsEqualNoCase(pZone->str20.c_str(), "OBJECT"))
        {
            CReferenceData* pRef2 =
                GetSingleton_CGameReferenceData();
            RefRegionRow* pRegion = MapFindValue(pRef2->m_mapRegion,
                                                 (DWORD)((SNavCallBack*)pZone->dwDC)->m_wRegionID);
            if (pRegion)
                pRegion->AddEventZone(pZone);
        }
        ++i;
        ++it;
        if (i >= nCount)
            break;
    }
    return 1;
}

BOOL CMap::CreateWorldMaps()
{
    CGameWorldMgr* pMgr = g_pGameWorldMgr;
    if (!pMgr)
    {
        BSAssertFail();
        pMgr = g_pGameWorldMgr;
    }
    GameWorldMap& worlds = pMgr->GetWorlds();
    WORD wCount = (WORD)worlds.size();
    GameWorldMap::iterator it = worlds.begin();
    if (wCount < 2)
    {
        BSAssertFail();
        return 0;
    }
    for (WORD i = 0;;)
    {
        CGameWorld* pWorld = it->second;
        if (pWorld)
        {
            const RefGameWorld* pRefWorld = (const RefGameWorld*)pWorld->GetRef();
            WORD wWorldID = (WORD)pRefWorld->ID;
            CWorldMap* pMap = WorldMap_New();
            pWorld->SetWorldMap(pMap);
            m_mapWorld.insert(WorldMapMap::value_type(wWorldID, pMap));    // sub_531570
            if (!pMap->Create(wWorldID, (WORD)pRefWorld->WorldMaxCount))
            {
                LogPrintf(0x2000000, "Create Game World Map Failed!!! GAMEWORLDID[%d]",
                          wWorldID);
                return 0;
            }
        }
        ++i;
        ++it;
        if (i >= wCount)
            return 1;
    }
}

BOOL CMap::InitializeStructures()
{
    for (WorldMapMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        if (!it->second->InitializeStructures())
            return 0;
    }
    return 1;
}

CWorldMap* CMap::FindWorldMap(WORD wWorldID)
{
    WorldMapMap::iterator it = m_mapWorld.find(wWorldID);              // sub_5A2090
    if (it == m_mapWorld.end())
        return NULL;
    return it->second;
}

void CMap::OnShardMsg(CMsg* pMsg)
{
    WORD wReadPos = pMsg->m_wReadPos;
    for (WorldMapMap::iterator it = m_mapWorld.begin(); it != m_mapWorld.end(); ++it)
    {
        CWorldMap* pMap = it->second;
        if (!pMap)
        {
            BSAssertFail();
            return;
        }
        if (wReadPos >= 6 && wReadPos <= pMsg->m_nCapacity)
            pMsg->m_wReadPos = wReadPos;
        pMap->OnShardMsg(pMsg);
    }
}

void CMap::OnTimeChanged(BOOL bForced)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(1);
    if (!pWorld->GetWorldMap())
        BSAssertFail();
    RegionMap* pRegions = pWorld->GetRegionMap();
    if (pRegions->empty())
    {
        LogPrintf(0x2000000, "NO Loaded Region!!!!");
        return;
    }
    if (bForced)
    {
        CMsg* pMsg = GameMsg_Alloc(0x3027);
        if (!g_pGame)
            BSAssertFail();
        g_pGame->m_Time.WriteToMsg(pMsg);
        for (RegionMap::iterator it = pRegions->begin(); it != pRegions->end(); ++it)
            it->second->WriteTime(1, pMsg);
        pMsg->m_wReadPos = pMsg->m_wWritePos;
        // The message must be ours alone; its reference count is read before the release (the
        // binary reads it after the message went back to the pool).
        if (pMsg->m_lRefCount != 1)
            BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return;
    }

    // The next region of the round (the iterator of another map is a checked iterator error).
    if (m_itRegion == pRegions->end())
        m_itRegion = pRegions->begin();
    if (m_itRegion != pRegions->end())
    {
        CRegion* pRegion = m_itRegion->second;
        if (pRegion->IsActive() && pRegion->IsState4ZeroOrOne())
            SendRegionTime(pRegion, GetSingleton_CGame());
    }
    ++m_itRegion;
}

// ---------------------------------------------------------------------------------------------
// The free functions

int __cdecl CMap::OnEventZoneObject(void* pZone, DWORD dwArg, void* pObj)
{
    if (!pZone || !pObj)
        return 0;
    if (!g_pGame)
        BSAssertFail();
    return CGame::ApplyRef0D0((CGObjChar*)pObj, ((const SNavCallBack*)pZone)->m_dwZoneID, dwArg);
}

BOOL CRegion::IsState4ZeroOrOne() const
{
    DWORD dwState = (DWORD)m_nType;
    if (dwState == 0xFFFFFFFF)
        BSAssertFail();
    dwState = (DWORD)m_nType;
    return dwState == 0 || dwState == 1;
}

int CMap::SetGameServerOnline(WORD wBodyID, BOOL bOnline)
{
    if (!GetSingleton_CGameWorldMgr()->FindWorld(1))
        BSAssertFail();
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(1);
    if (!pWorld)
        return 0;
    pWorld = GetSingleton_CGameWorldMgr()->FindWorld(1);
    if (!pWorld->GetWorldMap())
        BSAssertFail();
    RegionMap* pRegions = pWorld->GetRegionMap();
    int nCount = 0;
    for (RegionMap::iterator it = pRegions->begin(); it != pRegions->end(); ++it)
    {
        CRegion* pRegion = it->second;
        if (pRegion->GetBodyID() == wBodyID)
        {
            pRegion->SetOnline(bOnline);
            ++nCount;
        }
    }
    return nCount;
}

CRegion* CMap::FindRegion(DWORD* pdwWorldLayer, WORD wRegionID)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(*(WORD*)pdwWorldLayer);
    if (!pWorld)
        BSAssertFail();
    void* pRegions = pWorld->GetWorldMap();
    if (!pRegions)
        BSAssertFail();
    return (CRegion*)GameWorld_FindRegion(pRegions, wRegionID);
}

void CMap::FitPlace(GOBJ_PLACE* pPlace2, DWORD* pdwWorldRegion, int nOne, GOBJ_PLACE place)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(*(WORD*)pdwWorldRegion);
    if (!pWorld)
    {
        BSAssertFail();
        return;
    }
    void* pRegions = pWorld->GetWorldMap();
    if (!pRegions)
        BSAssertFail();
    if (!RegionData_IsOnline(GameWorld_FindRegion(pRegions, place.wRegionID)))
        BSAssertFail();
    // A place on the other side of the dungeon bit is taken as it is.
    if ((pPlace2->wRegionID ^ place.wRegionID) & 0x8000)
    {
        *pPlace2 = place;
        return;
    }
    if (RegionData_IsOnline(GameWorld_FindRegion(pRegions, pPlace2->wRegionID)))
        return;
    if (nOne == 1)
    {
        *pPlace2 = place;
        return;
    }
    // Eight directions at the distance between the two places, from the second place.
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &place.pos, &pPlace2->pos, &place.wRegionID, &pPlace2->wRegionID);
    float fDist = vOffset.Length();
    for (int i = 0; i < 8; ++i)
    {
        float fAngle = (float)((double)i * 0.7853981852531433);
        GOBJ_PLACE test = *pPlace2;
        test.x = (float)(cos((double)fAngle) * fDist + test.x);
        test.z = (float)(sin((double)fAngle) * fDist + test.z);
        RegionID::Normalize(&test.pos, &test.wRegionID);
        if (RegionData_IsOnline(GameWorld_FindRegion(pRegions, test.wRegionID)))
        {
            *pPlace2 = test;
            return;
        }
    }
    *pPlace2 = place;
    BSAssertFail();
}

void CMap::CollectCells(std::vector<void*>* pVec, const GOBJ_PLACE* pPlace,
                        const DWORD* pdwWorldLayer, float fRadius)
{
    pVec->clear();
    if (fRadius >= 1.0f)
    {
        if (fRadius >= 320.0f)
            fRadius = 320.0f;
    }
    else
    {
        fRadius = 1.0f;
    }
    GetSingleton_CMap();
    CRegion* pRegion = CMap::FindRegion((DWORD*)pdwWorldLayer, pPlace->wRegionID);
    if (pRegion && pRegion->m_dw0C && pRegion->IsActive())
        pRegion->CollectBlocks((DWORD*)pdwWorldLayer, pPlace, fRadius,
                                           reinterpret_cast<MsgBlockVector*>(pVec));
}

void CMap::RandomOffset(Vector3* pPos, float fRadius, WORD* pwRegionID, float fMin)
{
    if (!(fRadius > 0.000001f))
        return;
    if (fRadius <= 1.0f)
        fRadius = 1.0f;
    float fThird = (float)(fRadius / 3.0);
    int nRoll = rand() % 101;
    float fBase;
    if (nRoll < 70)
        fBase = fThird + fThird;
    else if (nRoll >= 90)
        fBase = 0.0f;
    else
        fBase = fThird;
    float fRand = (float)((double)rand() / 32767.0);
    fRand = fRand * fThird;
    float fDist = fRand + fBase;
    if (fMin > fDist)
        fDist = fMin;
    float fAngle = (float)((double)rand() / 32767.0);
    fAngle = (float)(fAngle * 6.283185482025146 + 0.0);
    pPos->x = (float)(cos((double)fAngle) * fDist + pPos->x);
    pPos->z = (float)(sin((double)fAngle) * fDist + pPos->z);
    RegionID::Normalize(pPos, pwRegionID);
}

int CReferenceData::GetServerRegions(std::vector<DWORD>* pVec, int nServerIndex)
{
    if (!pVec->empty())
        BSAssertFail();
    pVec->clear();
    CReferenceData::RefRegionMap& regions = m_mapRegion;
    size_t nCount = regions.size();
    CReferenceData::RefRegionMap::iterator it = regions.begin();
    for (size_t i = 0; i < nCount; ++it)
    {
        RefRegionRow* pRegion = it->second;
        if (pRegion->AssocServer == nServerIndex)
            pVec->push_back(pRegion->wRegionID);
        ++i;
    }
    return (int)pVec->size();
}

int CMap::GetServerRegionsOfWorld(WORD wWorldID, std::vector<DWORD>* pVec)
{
    if (!g_wGameServerIndex)
        BSAssertFail();
    std::vector<DWORD> vecWorld;
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    if (!pRefData->GetServerRegions(pVec, g_wGameServerIndex))
        pVec->clear();
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    CReferenceData::RefInstanceWorldRegionVector& vecRegion = pRef->m_vecInstanceWorldRegion;
    for (CReferenceData::RefInstanceWorldRegionVector::iterator it = vecRegion.begin();
         it != vecRegion.end(); ++it)
    {
        if ((DWORD)(*it)->WorldID == wWorldID)
            vecWorld.push_back((WORD)(*it)->RegionID);
    }
    // Only the regions of the world stay.
    std::vector<DWORD>::iterator itRegion = pVec->begin();
    while (itRegion != pVec->end())
    {
        if (std::find(vecWorld.begin(), vecWorld.end(), *itRegion) == vecWorld.end())
            itRegion = pVec->erase(itRegion);
        else
            ++itRegion;
    }
    return (int)pVec->size();
}

CWorldLayerObjContainer::~CWorldLayerObjContainer()
{
    m_vecLayer.clear();
}

WORLD_LAYER_OBJS* CWorldLayerObjContainer::GetLayer(WORD wLayerID)
{
    if (!wLayerID)
        return &m_Layer0;
    if (wLayerID > m_vecLayer.size())
        BSAssertFail();
    return &m_vecLayer[wLayerID - 1];
}

void CWorldLayerObjContainer::GetPCs(WORD wLayerID, LayerPCMap::iterator* pItFirst,
                                     DWORD* pdwCount)
{
    LayerPCMap& map = GetLayer(wLayerID)->mapPC;
    *pdwCount = (DWORD)map.size();
    *pItFirst = map.begin();
}

void CWorldLayerObjContainer::GetObjs(WORD wLayerID, LayerObjMap::iterator* pItFirst,
                                      DWORD* pdwCount)
{
    LayerObjMap& map = GetLayer(wLayerID)->mapObj;
    *pdwCount = (DWORD)map.size();
    *pItFirst = map.begin();
}

std::vector<int> g_avecTerrainBlockDirs[9];

// ---------------------------------------------------------------------------------------------
// CMsgBlock

CMsgBlock::CMsgBlock()
{
    m_dwID = 0;
    m_pRegion = NULL;
}

BOOL CMsgBlock::Initialize(CRegion* pRegion, DWORD dwID, WORD wLayerCount)
{
    if (!pRegion)
        BSAssertFail();
    m_pRegion = pRegion;
    m_dwID = dwID;
    m_Layers.m_vecLayer.resize(wLayerCount);
    return TRUE;
}

BOOL CMsgBlock::AddObject(CGObj* pObj, CMsgBlock* pFrom, BYTE byReason)
{
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(GetLayerID(pObj));
    MsgBlockDiffMap::iterator it = m_mapDiff.end();
    if (pFrom)
        it = m_mapDiff.find(pFrom);
    if (!pFrom || it == m_mapDiff.end())
    {
        for (UINT i = 0; i < m_vecLinked.size(); ++i)
        {
            CMsgBlock* pBlock = m_vecLinked[i];
            pBlock->SendObjectsTo(pObj, 1);
            pBlock->NotifyEnter(pObj, byReason);
        }
        SendObjectsTo(pObj, 1);
        NotifyEnter(pObj, byReason);
    }
    else
    {
        MsgBlockVector& vecNew = it->second;
        for (UINT i = 0; i < vecNew.size(); ++i)
        {
            CMsgBlock* pBlock = vecNew[i];
            pBlock->SendObjectsTo(pObj, 1);
            pBlock->NotifyEnter(pObj, byReason);
        }
    }
    if (pObj->IsPC() == 1)
        ++pLayer->wPCCount;
    return InsertObject(pObj);
}

int CMsgBlock::RemoveObject(CGObj* pObj, CMsgBlock* pTo)
{
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(GetLayerID(pObj));
    CGObj* pFound;
    if (pObj->IsPC() == 1)
    {
        pFound = MapDetachValue(pLayer->mapPC, pObj->m_dwGameID);
        --pLayer->wPCCount;
    }
    else
    {
        pFound = MapDetachValue(pLayer->mapObj, pObj->m_dwGameID);
    }
    if (pFound != pObj)
        BSAssertFail();

    if (pTo)
    {
        MsgBlockDiffMap::iterator it = m_mapDiff.find(pTo);
        if (it != m_mapDiff.end())
        {
            MsgBlockVector& vecGone = it->second;
            for (UINT i = 0; i < vecGone.size(); ++i)
            {
                CMsgBlock* pBlock = vecGone[i];
                pBlock->SendObjectsTo(pObj, 2);
                pBlock->NotifyLeave(pObj);
            }
            return (int)vecGone.size();
        }
    }
    for (UINT i = 0; i < m_vecLinked.size(); ++i)
    {
        CMsgBlock* pBlock = m_vecLinked[i];
        pBlock->SendObjectsTo(pObj, 2);
        pBlock->NotifyLeave(pObj);
    }
    SendObjectsTo(pObj, 2);
    return NotifyLeave(pObj);
}

int CMsgBlock::Link(CMsgBlock* pBlock)
{
    if (!pBlock || pBlock == this)
    {
        BSAssertFail();
        return 0;
    }
    if (std::find(m_vecLinked.begin(), m_vecLinked.end(), pBlock) != m_vecLinked.end())
    {
        if (m_mapDiff.find(pBlock) == m_mapDiff.end())
            BSAssertFail();
        return 1;
    }
    m_vecLinked.push_back(pBlock);
    if (m_mapDiff.find(pBlock) != m_mapDiff.end())
        BSAssertFail();
    MsgBlockVector vecEmpty;
    m_mapDiff.insert(MsgBlockDiffMap::value_type(pBlock, vecEmpty));
    return 1;
}

WORD CMsgBlock::SendToLayer(WORD wLayerID, CMsg* pMsg)
{
    SendToLayerPCs(wLayerID, pMsg);
    for (MsgBlockVector::iterator it = m_vecLinked.begin(); it != m_vecLinked.end(); ++it)
    {
        if (*it && (*it)->IsRegionEnabled() == 1)
            (*it)->SendToLayerPCs(wLayerID, pMsg);
    }
    pMsg->SkipRemaining();
    return pMsg->m_wReadPos;
}

void CMsgBlock::BuildDiffs()
{
    for (MsgBlockDiffMap::iterator it = m_mapDiff.begin(); it != m_mapDiff.end(); ++it)
        CollectDiff(it->first, &it->second);
}

void CMsgBlock::GetObjLayerPCs(CGObj* pObj, LayerPCMap::iterator* pItFirst, DWORD* pdwCount)
{
    m_Layers.GetPCs(GetLayerID(pObj), pItFirst, pdwCount);
}

void CMsgBlock::GetObjLayerObjs(CGObj* pObj, LayerObjMap::iterator* pItFirst,
                                DWORD* pdwCount)
{
    m_Layers.GetObjs(GetLayerID(pObj), pItFirst, pdwCount);
}

WORD CMsgBlock::GetObjLayerPCCount(CGObj* pObj)
{
    return m_Layers.GetLayer(GetLayerID(pObj))->wPCCount;
}

WORD CMsgBlock::GetLayerPCCount(const WORD* pwWorldLayer)
{
    return m_Layers.GetLayer(pwWorldLayer[1])->wPCCount;
}

DWORD CMsgBlock::IsRegionEnabled()
{
    if (!m_pRegion)
        return 0;
    return m_pRegion->m_dw0C;
}

void CMsgBlock::SendToLayerPCs(WORD wLayerID, CMsg* pMsg)
{
    if (wLayerID == 0xFFFF)
    {
        for (UINT i = 1; ; ++i)
        {
            if (m_Layers.m_vecLayer.empty())
                BSAssertFail();
            if (i >= m_Layers.m_vecLayer.size() + 1)
                break;
            WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer((WORD)i);
            // BUG(GS-930): the first layer without players ends the loop; the players of the
            // layers after it do not get the message.
            if (pLayer->mapPC.empty())
                break;
            s_BlockAgentMsg.Reset();
            SendToPCs(pLayer, pMsg);
        }
        return;
    }
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(wLayerID);
    if (!pLayer->mapPC.empty())
    {
        s_BlockAgentMsg.Reset();
        SendToPCs(pLayer, pMsg);
    }
}

int CMsgBlock::SendObjectsTo(CGObj* pObj, BYTE byMode)
{
    if (!pObj)
        return BSAssertFail();
    int nResult = pObj->IsPC();
    if (!nResult)
        return nResult;
    CGObjPC* pPC = static_cast<CGObjPC*>(pObj);
    if (byMode == 2)
    {
        nResult = pPC->IsStateByte11Set();
        if (!nResult || !static_cast<CGObjChar*>(pObj)->m_pCmdSource)
            return nResult;
        nResult = WriteGameIDs(pObj);
    }
    else
    {
        if (byMode != 1)
            return BSAssertFail();
        nResult = WriteSpawnData(pObj);
    }
    WORD wCount = (WORD)nResult;
    if (!nResult)
        return nResult;

    CMsg* pMsg = pObj->AllocMsgForPeer(0x3017);
    if (!pMsg)
        return 0;
    pMsg->WriteBytes(&byMode, 1);
    pMsg->WriteBytes(&wCount, 2);
    pObj->SendMsgToPeer(pMsg);
    pPC->SendBufferSplit(&g_PCDataBuffer, 0x3019);
    pMsg = pObj->AllocMsgForPeer(0x3018);
    if (!pMsg)
        return 0;
    return pObj->SendMsgToPeer(pMsg);
}

LONG CMsgBlock::NotifyEnter(CGObj* pObj, BYTE byReason)
{
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(GetLayerID(pObj));
    BOOL bPC = pObj->IsPC();
    if (bPC == 1)
        ++pLayer->wPCCount;
    if (pLayer->mapPC.empty())
        return bPC;

    CMsg* pMsg = GameMsg_Alloc(0x3015);
    CMsgStream& stream = BlockStream_Attach(pMsg);
    pObj->WriteToStream(&stream, 2);
    stream.Write<BYTE>(byReason);
    if (byReason == 5 || byReason == 6)
    {
        if (pObj->IsItem() != 1)
            BSAssertFail();
        stream.Write<DWORD>(((const CGItem*)pObj)->m_dwOwnerID);
    }
    stream.Detach(pMsg);
    SendToLayerPCs(GetLayerID(pObj), pMsg);
    pMsg->SkipRemaining();
    return g_pBSNet->ReleaseMsg(pMsg);
}

LONG CMsgBlock::NotifyLeave(CGObj* pObj)
{
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(GetLayerID(pObj));
    BOOL bPC = pObj->IsPC();
    if (bPC == 1)
        --pLayer->wPCCount;
    if (pLayer->mapPC.empty())
        return bPC;

    CMsg* pMsg = GameMsg_Alloc(0x3016);
    DWORD dwGameID = pObj->m_dwGameID;
    pMsg->WriteBytes(&dwGameID, 4);
    SendToLayerPCs(GetLayerID(pObj), pMsg);
    pMsg->SkipRemaining();
    return g_pBSNet->ReleaseMsg(pMsg);
}

BOOL CMsgBlock::InsertObject(CGObj* pObj)
{
    WORLD_LAYER_OBJS* pLayer = m_Layers.GetLayer(GetLayerID(pObj));
    BOOL bPC = pObj->IsPC();
    DWORD dwGameID = pObj->m_dwGameID;
    if (bPC == 1)
    {
        if (MapFindValue(pLayer->mapPC, dwGameID))
            BSAssertFail();
        return MapInsertIfAbsent(pLayer->mapPC, pObj->m_dwGameID, static_cast<CGObjPC*>(pObj));
    }
    if (MapFindValue(pLayer->mapObj, dwGameID))
        BSAssertFail();
    return MapInsertIfAbsent(pLayer->mapObj, pObj->m_dwGameID, pObj);
}

int CMsgBlock::WriteSpawnData(CGObj* pObj)
{
    WORD wLayerID = GetLayerID(pObj);
    LayerPCMap::iterator itPC;
    DWORD dwPCs = 0;
    LayerObjMap::iterator itObj;
    DWORD dwObjs = 0;
    m_Layers.GetPCs(wLayerID, &itPC, &dwPCs);
    m_Layers.GetObjs(wLayerID, &itObj, &dwObjs);
    LayerObjMap& mapObj0 = m_Layers.m_Layer0.mapObj;
    DWORD dwObjs0 = (DWORD)mapObj0.size();
    LayerObjMap::iterator itObj0 = mapObj0.begin();
    if (!dwPCs && !dwObjs && !dwObjs0)
        return 0;

    CMsgStream& stream = BlockStream_AttachBuffer();
    DWORD i;
    for (i = 0; i < dwPCs; ++i, ++itPC)
        static_cast<CGObj*>(itPC->second)->WriteToStream(&stream, 2);
    // For a player in layer 0 the objects of layer 0 come twice (its layer and layer 0).
    BOOL bPC = pObj->IsPC();
    for (i = 0; i < dwObjs; ++i, ++itObj)
    {
        CGObj* pOther = itObj->second;
        pOther->WriteToStream(&stream, 2);
        if (bPC == 1 && pOther->IsNPCNPC())
            pOther->RaiseEvent2(10, 0, pObj);
    }
    for (i = 0; i < dwObjs0; ++i, ++itObj0)
    {
        CGObj* pOther = itObj0->second;
        pOther->WriteToStream(&stream, 2);
        if (bPC == 1 && pOther->IsNPCNPC())
            pOther->RaiseEvent2(10, 0, pObj);
    }
    stream.DetachBuffer(&g_PCDataBuffer);
    return (int)(dwPCs + dwObjs + dwObjs0);
}

int CMsgBlock::WriteGameIDs(CGObj* pObj)
{
    WORD wLayerID = GetLayerID(pObj);
    LayerPCMap::iterator itPC;
    DWORD dwPCs = 0;
    LayerObjMap::iterator itObj;
    DWORD dwObjs = 0;
    m_Layers.GetPCs(wLayerID, &itPC, &dwPCs);
    m_Layers.GetObjs(wLayerID, &itObj, &dwObjs);
    LayerObjMap& mapObj0 = m_Layers.m_Layer0.mapObj;
    DWORD dwObjs0 = (DWORD)mapObj0.size();
    LayerObjMap::iterator itObj0 = mapObj0.begin();
    if (!dwPCs && !dwObjs && !dwObjs0)
        return 0;

    CMsgStream& stream = BlockStream_AttachBuffer();
    DWORD i;
    for (i = 0; i < dwPCs; ++i, ++itPC)
        stream.Write<DWORD>(static_cast<CGObj*>(itPC->second)->m_dwGameID);
    for (i = 0; i < dwObjs; ++i, ++itObj)
        stream.Write<DWORD>(itObj->second->m_dwGameID);
    for (i = 0; i < dwObjs0; ++i, ++itObj0)
        stream.Write<DWORD>(itObj0->second->m_dwGameID);
    stream.DetachBuffer(&g_PCDataBuffer);
    return (int)(dwPCs + dwObjs + dwObjs0);
}

void CMsgBlock::CollectDiff(CMsgBlock* pKey, MsgBlockVector* pOut)
{
    if (!pOut->empty())
        BSAssertFail();
    for (MsgBlockVector::iterator it = m_vecLinked.begin(); it != m_vecLinked.end(); ++it)
    {
        CMsgBlock* pBlock = *it;
        if (pBlock && pBlock != pKey &&
            std::find(pKey->m_vecLinked.begin(), pKey->m_vecLinked.end(), pBlock) ==
                pKey->m_vecLinked.end())
        {
            pOut->push_back(pBlock);
        }
    }
}

void CMsgBlock::SendToPCs(WORLD_LAYER_OBJS* pLayer, CMsg* pMsg)
{
    LayerPCMap::iterator it = pLayer->mapPC.begin();
    DWORD dwCount = (DWORD)pLayer->mapPC.size();
    if (!dwCount)
        return;
    for (DWORD i = 0; i < dwCount; ++i, ++it)
    {
        CGObjPC* pPC = it->second;
        if (static_cast<CGObj*>(pPC)->IsPC() != 1)
            BSAssertFail();
        s_BlockAgentMsg.AddTargetClient(pPC->GetClientContext());
    }
    s_BlockAgentMsg.Send(pMsg);
}

// ---------------------------------------------------------------------------------------------
// CMsgBlockObject

BOOL CMsgBlockObject::Initialize(CRegion* pRegion, DWORD dwID, WORD wLayerCount)
{
    return CMsgBlock::Initialize(pRegion, dwID, wLayerCount) != 0;
}

BOOL CMsgBlockObject::Contains(GOBJ_PLACE place)
{
    return (short)place.wRegionID < 0 &&
           ((CRTNavCell*)place.dw00)->GetDungeonCellIndex(&place) == m_dwID;
}

DWORD_PTR CMsgBlockObject::CollectObjectRegionBlocks(MsgBlockVector* pOut)
{
    // The cell position (slot 7, IDungeon::GetCellPos) is not used. The return value is what the
    // original leaves in eax: the hidden result pointer of slot 7 without linked blocks, else
    // their count.
    IDungeon* pNav = static_cast<IDungeon*>(static_cast<CRgnObject*>(m_pRegion)->m_pNav);
    Vector3 vCellPos = pNav->GetCellPos(m_dwID);
    DWORD_PTR dwResult = (DWORD_PTR)&vCellPos;
    for (UINT i = 0; i < m_vecLinked.size(); ++i)
    {
        dwResult = (DWORD)m_vecLinked.size();
        CMsgBlock* pBlock = m_vecLinked[i];
        CRegion* pRegion = pBlock->m_pRegion;
        if (pRegion->m_nType == -1)
            BSAssertFail();
        if ((DWORD)pRegion->m_nType >= 2)
            pOut->push_back(pBlock);
    }
    return dwResult;
}

// sub_6A2E20 (RefRegionRow, ServerCommon/ReferenceData.h; only the game server has it)
void RefRegionRow::AddEventZone(RefTeleportLinkedEvent* pZone)
{
    vecEventZone.push_back(pZone);
}
