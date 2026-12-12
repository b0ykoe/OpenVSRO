#include "NavMesh_new/RegionManagerBody.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include "NavMesh_new/CNavTextReader.h"        // CNavTextReader, NavLine_ReadInt / NavLine_ReadToken
#include "GFXFileManager/GFXFileManager.h"
#include "GFXFileManager/JArchiveFm.h"
#include "NavMesh_new/MapLoader.h"
#include "NavMesh_new/RTNavEdge.h"
#include "NavMesh_new/RTNavMesh.h"
#include "NavMesh_new/RTNavMeshDungeon.h"       // _SDunBlock::FindNearestHit
#include "NavMesh_new/RTNavMeshObj.h"            // SNavBuildRecord3C, g_poolNavMeshObj
#include "NavMesh_new/RTNavMeshTerrain.h"        // CRTNavMeshTerrain::LinkEdges

static const char s_szRegionManagerBodyFile[] =
    "D:\\WORK2005\\Source\\JMX_Library\\NavMesh_new\\RegionManagerBody.cpp";

// REGION_SIZE (the edge length of a region) comes from EngineCommon/EngineMath.h.

// 0x98A1A0: the static constructor of the region manager (before the map loader 0x9A7BE0 in
// the binary; across .cpp files the rewrite's order is the link order).
CRegionManagerBody g_RegionManagerBody;

IRegionManager* g_pRegionManager = NULL;

namespace
{

// The mesh of the cell of a place (DWORD +0 of the place is the cell, its +4 the mesh).
inline CRTNavMesh* Place_GetCellMesh(DWORD_PTR dwCell)
{
    return (CRTNavMesh*)((CRTNavCell*)dwCell)->m_dw04;
}

// The region mesh of the object of a field place (dw04 of the place).
inline CRTNavMesh* Place_GetObjectMesh(DWORD_PTR dwObject)
{
    return ((SNavMeshInst*)dwObject)->m_pTerrain;
}

inline BYTE RegionX(WORD wRegionID)
{
    return LOBYTE(wRegionID);
}

inline BYTE RegionZ(WORD wRegionID)
{
    return HIBYTE(wRegionID);
}

// sub_98CFF0 (__fastcall): x and z of the position lie inside the rectangle.
BOOL RegionArea_Contains(const Vector3* pPos, const int* pnRect)
{
    return (double)pnRect[0] <= pPos->x && (double)pnRect[2] >= pPos->x
        && (double)pnRect[1] <= pPos->z && (double)pnRect[3] >= pPos->z;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// CRegionMeshCache

// sub_98DBC0 (__stdcall cache; the CRegionManagerBody constructor): the list and the map, no
// owner and callbacks, 16 unused meshes kept.
CRegionMeshCache::CRegionMeshCache()
    : m_pOwner(NULL), m_pfnLoad(NULL), m_pfnUnload(NULL), m_nMaxUnused(16)
{
}

CRTNavMesh* CRegionMeshCache::Find(const WORD* pwRegionID)
{
    EntryMap::iterator it = m_sRegionList.find(*pwRegionID);
    if (it == m_sRegionList.end())
        return NULL;
    return it->second.pMesh;
}

CRTNavMesh* CRegionMeshCache::Acquire(const WORD* pwRegionID)
{
    EntryMap::iterator it = m_sRegionList.find(*pwRegionID);
    if (it == m_sRegionList.end())
    {
        Entry entry;
        entry.pMesh = NULL;
        if (!(m_pOwner->*m_pfnLoad)(pwRegionID, &entry.pMesh))
            return NULL;
        entry.nRef = 1;
        m_sRegionList.insert(EntryMap::value_type(*pwRegionID, entry));
        return entry.pMesh;
    }
    Entry& entry = it->second;
    if (!entry.nRef)
        m_listUnused.erase(entry.itUnused);
    ++entry.nRef;
    return entry.pMesh;
}

int CRegionMeshCache::Release(const WORD* pwRegionID)
{
    EntryMap::iterator it = m_sRegionList.find(*pwRegionID);
    Entry& entry = it->second;
    if (m_nMaxUnused)
    {
        if (entry.nRef == 1)
        {
            entry.itUnused = m_listUnused.insert(m_listUnused.end(), it->first);
            while (m_listUnused.size() >= m_nMaxUnused)
            {
                std::list<WORD>::iterator itOldest = m_listUnused.begin();
                EntryMap::iterator itMesh = m_sRegionList.find(*itOldest);
                (m_pOwner->*m_pfnUnload)(itMesh->second.pMesh);
                m_sRegionList.erase(itMesh);
                m_listUnused.erase(itOldest);
            }
        }
        return --entry.nRef;
    }
    if (entry.nRef == 1)
    {
        (m_pOwner->*m_pfnUnload)(entry.pMesh);
        m_sRegionList.erase(it);
        return 0;
    }
    return --entry.nRef;
}

void CRegionMeshCache::FlushUnused()
{
    while (m_listUnused.size())
    {
        WORD wRegionID = m_listUnused.front();
        EntryMap::iterator it = m_sRegionList.find(wRegionID);
        (m_pOwner->*m_pfnUnload)(it->second.pMesh);
        m_sRegionList.erase(it);
        m_listUnused.pop_front();
    }
}

void CRegionMeshCache::Clear()
{
    FlushUnused();
    for (EntryMap::iterator it = m_sRegionList.begin(); it != m_sRegionList.end();
         it = m_sRegionList.begin())
    {
        (m_pOwner->*m_pfnUnload)(it->second.pMesh);
        m_sRegionList.erase(it);
    }
}

void CRegionMeshCache::ForEach(PFN_MESH pfn)
{
    for (EntryMap::iterator it = m_sRegionList.begin(); it != m_sRegionList.end(); ++it)
        (m_pOwner->*pfn)(it->second.pMesh);
}

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody: the meshes

// CRegionManagerBody::vf01: the flags and the region info switch, "regioninfo.txt" (an assert
// dialog, line 101, when it fails), the map loader with the file manager and the path, then the
// event zones (with the map loader's file manager). The map loader's result.
BOOL CRegionManagerBody::Load(IFileManager* pFileManager, const char* pszPath,
                              int bSkipRegionInfo, DWORD dwFlags)
{
    m_dwFlags = dwFlags;
    m_bSkipRegionInfo = bSkipRegionInfo;
    if (!bSkipRegionInfo && !LoadRegionInfo(pFileManager)
        && !BSAssertDialog(101, s_szRegionManagerBodyFile, "bOk"))
    {
        DebugBreak();
    }
    BOOL bResult = CMapLoader::GetInstance()->Initialize(pFileManager, pszPath);
    LoadEventZones(CMapLoader::GetInstance()->m_pFileManager, bSkipRegionInfo);
    return bResult;
}

void CRegionManagerBody::Clear()
{
    ReleaseAll();
    for (ObjectInfoMap::iterator it = m_mapObjectInfo.begin(); it != m_mapObjectInfo.end(); ++it)
        g_poolNavCallBack2.Delete(it->second);
    m_mapObjectInfo.clear();
    for (ZoneObjectMap::iterator it = m_mapZoneObject.begin(); it != m_mapZoneObject.end(); ++it)
    {
        SNavCallBack* pObj = it->second;
        if (pObj)
            delete pObj->m_pVec28;
        g_poolNavCallBack.FreeRaw(pObj);
    }
    m_mapZoneObject.clear();
    m_mapObjectValue.clear();
    CMapLoader::GetInstance()->Clear();
}

// NoOp_17 (0x98AA70)
void CRegionManagerBody::OnVisitMeshA(CRTNavMesh* pMesh)
{
    if (pMesh->m_nType == 1)
        static_cast<CRTNavMeshTerrain*>(pMesh)->RemoveNonInternalCellEdges();
}

// NoOp_16 (0x98AA50)
void CRegionManagerBody::OnVisitMeshB(CRTNavMesh* pMesh)
{
    if (pMesh->m_nType == 1)
        static_cast<CRTNavMeshTerrain*>(pMesh)->LinkEdges(0);
}

void CRegionManagerBody::VisitMeshes()
{
    m_RegionCache.ForEach(&CRegionManagerBody::OnVisitMeshA);
    m_RegionCache.ForEach(&CRegionManagerBody::OnVisitMeshB);
}

BOOL CRegionManagerBody::ReleaseAll()
{
    m_RegionCache.FlushUnused();
    if (m_RegionCache.m_sRegionList.size()
        && !BSAssertDialog(198, s_szRegionManagerBodyFile, "m_sRegionList.size()==0"))
    {
        DebugBreak();
    }
    m_RegionCache.Clear();
    m_sRegionName.clear();
    m_mapRegionInfo.clear();
    return TRUE;
}

BOOL CRegionManagerBody::LoadRegion(WORD wRegionID, bool bVisit)
{
    CRTNavMesh* pMesh = m_RegionCache.Acquire(&wRegionID);
    if (bVisit)
        VisitMeshes();
    return pMesh != NULL;
}

BOOL CRegionManagerBody::ReleaseRegion(WORD wRegionID, bool bVisit)
{
    m_RegionCache.Release(&wRegionID);
    if (bVisit)
        VisitMeshes();
    return TRUE;
}

void* CRegionManagerBody::GetDungeonInfo(WORD wDungeonID)
{
    return (BYTE*)CMapLoader::GetInstance()->GetDungeonInfo(wDungeonID) + 4;
}

CRTNavMesh* CRegionManagerBody::GetRegionMesh(WORD wRegionID)
{
    return m_RegionCache.Find(&wRegionID);
}

void* CRegionManagerBody::GetRegionNav(WORD wRegionID)
{
    CRTNavMesh* pMesh = GetRegionMesh(wRegionID);
    if (pMesh)
        return pMesh + 1;
    return NULL;
}

BOOL CRegionManagerBody::ActivateMeshes(DWORD dwParam)
{
    m_dwD4 = dwParam;
    m_RegionCache.ForEach(&CRegionManagerBody::ActivateMesh);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody: the members set by the game server

IRegionManager::PFN_ZONE_CALLBACK CRegionManagerBody::SetZoneCallback(PFN_ZONE_CALLBACK pfn)
{
    m_pfnZoneCallback = pfn;
    return pfn;
}

DWORD_PTR CRegionManagerBody::SetMemberCC(DWORD_PTR dwValue)
{
    m_dwCC = dwValue;
    return dwValue;
}

DWORD CRegionManagerBody::SetMemberC4(DWORD dwValue)
{
    m_dwC4 = dwValue;
    return dwValue;
}

DWORD CRegionManagerBody::GetMemberC4()
{
    return m_dwC4;
}

DWORD CRegionManagerBody::SetMemberD0(DWORD dwValue)
{
    m_dwD0 = dwValue;
    return dwValue;
}

BOOL CRegionManagerBody::SetObjectValue(DWORD dwKey, DWORD dwValue)
{
    ObjectValueMap::iterator it = m_mapObjectValue.find(dwKey);
    if (it != m_mapObjectValue.end())
        return FALSE;
    // BUG(GS-1950): the test is inverted: a known key is left alone, an unknown key
    // dereferences the end iterator (the checked iterator throws).
    *it->second = dwValue;
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody: places and moves

BOOL CRegionManagerBody::FindNearestHit(const NavPlace* pPlace, const Vector3* pFrom,
                                        const Vector3* pTo, NavPlace* pOut, float* pfDist)
{
    if (!pPlace)
        return FALSE;
    if (pPlace->wRegionID & 0x8000)
    {
        _SDunBlock* pBlock = (_SDunBlock*)pPlace->dw04;
        if (!pBlock)
            return FALSE;
        pOut->wRegionID = pPlace->wRegionID;
        return pBlock->FindNearestHit(TRUE, pPlace, pFrom, pTo, pOut, pfDist);
    }
    BOOL bResult = FALSE;
    for (int nDX = -1; nDX <= 1; ++nDX)
    {
        for (int nDZ = -1; nDZ <= 1; ++nDZ)
        {
            WORD wRegionID = MAKEWORD((BYTE)(RegionX(pPlace->wRegionID) + nDX),
                                      (BYTE)(RegionZ(pPlace->wRegionID) + nDZ));
            CRTNavMesh* pMesh = GetRegionMesh(wRegionID);
            if (!pMesh)
                continue;
            float fOffX = (float)(nDX * REGION_SIZE);
            float fOffZ = (float)(REGION_SIZE * nDZ);
            Vector3 vFrom;
            vFrom.x = pFrom->x - fOffX;
            vFrom.y = pFrom->y;
            vFrom.z = pFrom->z - fOffZ;
            Vector3 vTo;
            vTo.x = pTo->x - fOffX;
            vTo.y = pTo->y;
            vTo.z = pTo->z - fOffZ;
            if (static_cast<CRTNavMeshTerrain*>(pMesh)->FindNearestObjectHit(&vTo, &vFrom, pOut,
                                                                             pfDist))
            {
                bResult = TRUE;
                pOut->x = pOut->x + fOffX;
                pOut->z = pOut->z + fOffZ;
                pOut->wRegionID = pPlace->wRegionID;
            }
        }
    }
    return bResult;
}

BOOL CRegionManagerBody::GetRegionOffset(WORD wFromRegionID, WORD wToRegionID, Vector3* pOut)
{
    pOut->x = (float)((double)(RegionX(wToRegionID) - RegionX(wFromRegionID)) * REGION_SIZE);
    pOut->z = (float)(REGION_SIZE * (double)(RegionZ(wToRegionID) - RegionZ(wFromRegionID)));
    pOut->y = 0.0f;
    return TRUE;
}

void CRegionManagerBody::NormalizePlace(NavPlace* pPlace)
{
    if ((short)pPlace->wRegionID < 0)
        return;
    BYTE* pbyRegion = (BYTE*)&pPlace->wRegionID;
    for (; pPlace->x < 0.0f; pPlace->x = (float)(pPlace->x + REGION_SIZE))
        --pbyRegion[0];
    for (; pPlace->z < 0.0f; pPlace->z = (float)(pPlace->z + REGION_SIZE))
        --pbyRegion[1];
    for (; pPlace->x >= REGION_SIZE; pPlace->x = (float)(pPlace->x - REGION_SIZE))
        ++pbyRegion[0];
    for (; pPlace->z >= REGION_SIZE; pPlace->z = (float)(pPlace->z - REGION_SIZE))
        ++pbyRegion[1];
}

BOOL CRegionManagerBody::ResolveCell(NavPlace* pPlace, CGObj* pObj)
{
    BYTE* pbyRegion = (BYTE*)&pPlace->wRegionID;
    m_pCurObj = pObj;
    if ((short)pPlace->wRegionID >= 0)
    {
        if (pPlace->x < 0.0f)
        {
            --pbyRegion[0];
            pPlace->x = (float)(pPlace->x + REGION_SIZE);
        }
        if (pPlace->z < 0.0f)
        {
            --pbyRegion[1];
            pPlace->z = (float)(pPlace->z + REGION_SIZE);
        }
        if (pPlace->x >= REGION_SIZE)
        {
            ++pbyRegion[0];
            pPlace->x = (float)(pPlace->x - REGION_SIZE);
        }
        if (pPlace->z >= REGION_SIZE)
        {
            ++pbyRegion[1];
            pPlace->z = (float)(pPlace->z - REGION_SIZE);
        }
    }
    CRTNavMesh* pMesh = m_RegionCache.Find(&pPlace->wRegionID);
    if (!pMesh)
        return FALSE;
    pMesh->ResolveCell(pPlace);
    if (!pPlace->dw00 && (short)pPlace->wRegionID < 0)
    {
        pPlace->x = (float)(pPlace->x + 1.0);
        pPlace->z = (float)(pPlace->z + 1.0);
        pMesh->ResolveCell(pPlace);
        if (!pPlace->dw00)
        {
            pPlace->x = (float)(pPlace->x - 2.0);
            pMesh->ResolveCell(pPlace);
            if (!pPlace->dw00)
            {
                pPlace->z = (float)(pPlace->z - 2.0);
                pMesh->ResolveCell(pPlace);
                if (!pPlace->dw00)
                {
                    pPlace->x = (float)(pPlace->x - 2.0);
                    pMesh->ResolveCell(pPlace);
                }
            }
        }
    }
    return pPlace->dw00 != 0;
}

DWORD CRegionManagerBody::ResolveMove(int nPCorCOS, DWORD dwArg, NavPlace* pCur,
                                      NavPlace* pNew, int* pnLimit, CGObj* pObj)
{
    if (pCur->wRegionID == pNew->wRegionID && pNew->x == pCur->x && pNew->y == pCur->y
        && pNew->z == pCur->z)
    {
        *pNew = *pCur;
        return 0;
    }
    m_pCurObj = pObj;
    if (m_dwFlags & 1)
    {
        m_MoveCtx.placeTo.dw00 = 0;
        m_MoveCtx.placeTo.dw04 = 0;
        m_MoveCtx.pHitEdge = NULL;
    }
    m_MoveCtx.dw00 = 0;
    if (pnLimit)
        m_MoveCtx.nLimit = *pnLimit;
    else
        m_MoveCtx.nLimit = 0x7FFFFFFF;

    // The binary copies only the region WORD of the DWORD +8 here and below; w0A of the copies
    // is uninitialised stack there and the value of the source place here.
    NavPlace from = *pCur;
    if (pNew->wRegionID != from.wRegionID)
    {
        int nDX = RegionX(pNew->wRegionID) - RegionX(pCur->wRegionID);
        int nDZ = RegionZ(pNew->wRegionID) - RegionZ(pCur->wRegionID);
        pNew->x = (float)((double)nDX * REGION_SIZE + pNew->x);
        pNew->z = (float)((double)nDZ * REGION_SIZE + pNew->z);
        pNew->wRegionID = pCur->wRegionID;
    }
    if (m_MoveCtx.nLimit > 10)
    {
        if ((double)pNew->x - pCur->x > REGION_SIZE)
            return 0x10000000;
        if ((double)pNew->z - pCur->z > REGION_SIZE)
            return 0x10000000;
    }

    NavPlace target = *pNew;
    int nStep = 0;
    DWORD dwResult;
    for (;;)
    {
        CRTNavMesh* pMesh = Place_GetCellMesh(from.dw00);
        CRTNavMesh* pLinked = pMesh->m_pLinkedMesh;
        ++nStep;
        pNew->dw00 = from.dw00;
        pNew->dw04 = from.dw04;
        if (pLinked)
        {
            if (!(from.wRegionID & 0x8000))
                pLinked = Place_GetObjectMesh(from.dw04);
            dwResult = pLinked->ResolveMove(nPCorCOS, dwArg, &from, pNew, &m_MoveCtx);
        }
        else
        {
            dwResult = pMesh->ResolveMove(nPCorCOS, dwArg, &from, pNew, &m_MoveCtx);
        }
        if (dwResult & 0x10000001)
            break;
        if (!(dwResult & 0x14))
            break;
        float fDX = target.x - from.x;
        float fDY = target.y - from.y;
        float fDZ = target.z - from.z;
        float fDist2 = fDY * fDY + fDX * fDX + fDZ * fDZ;
        if (fDist2 < 25.0)
            break;
        // The place reached is the start of the next step towards the target.
        from = *pNew;
        *pNew = target;
        WORD wFromRegionID = from.wRegionID;
        WORD wNewRegionID = pNew->wRegionID;
        if (wNewRegionID != wFromRegionID)
        {
            int nDZ = RegionZ(wNewRegionID) - RegionZ(wFromRegionID);
            pNew->wRegionID = wFromRegionID;
            pNew->x = (float)((double)(RegionX(wNewRegionID) - RegionX(wFromRegionID)) * REGION_SIZE
                              + pNew->x);
            pNew->z = (float)(REGION_SIZE * (double)nDZ + pNew->z);
        }
        if (nStep > 6)
            return 0x10000000;
    }
    if ((m_dwFlags & 1) && m_MoveCtx.pHitEdge)
    {
        m_MoveCtx.placeFrom = *pCur;
        m_MoveCtx.placeTo = *pNew;
    }
    if (!(dwResult & 0x10000000) && (short)pNew->wRegionID >= 0)
    {
        if (pNew->x < REGION_SIZE && pNew->z < REGION_SIZE && pNew->x >= 0.0f
            && pNew->z >= 0.0f)
        {
            if (!pNew->dw00)
                return 0x10000000;
            return dwResult;
        }
        return 0x10000000;
    }
    return dwResult;
}

int CRegionManagerBody::QueryLastMove(int nArg)
{
    if ((m_dwFlags & 1) && m_MoveCtx.pHitEdge && m_MoveCtx.placeTo.dw00
        && m_MoveCtx.placeTo.dw04)
    {
        CRTNavMesh* pLinked = Place_GetCellMesh(m_MoveCtx.placeTo.dw00)->m_pLinkedMesh;
        if (pLinked)
            return pLinked->QueryMove(&m_MoveCtx, nArg);
    }
    return 0;
}

BOOL CRegionManagerBody::CanSee(NavPlace* pFrom, NavPlace* pTo, int nUnused)
{
    if (!pFrom->dw00 || !pTo->dw00)
        return FALSE;
    NavPlace dest = *pTo;
    DWORD dwResult;
    int nStep = 0;
    do
    {
        dwResult = ResolveMove(0, 1, pFrom, &dest, NULL, NULL);
        if (dwResult & 0x10000000)
            break;
        if (!(dwResult & 2))
            break;
        *pFrom = dest;
        dest = *pTo;
    } while (++nStep < 6);
    if (!(dwResult & 0x80))
        return (dwResult & 0x10000001) == 0;
    if ((dwResult & 0x100) || ((CRTNavCell*)pFrom->dw00)->Slot02() != 1
        || ((CRTNavCell*)pTo->dw00)->Slot02() != 1)
    {
        return TRUE;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody: the event zone objects and the object infos

SNavCallBack* CRegionManagerBody::CreateZoneObject(DWORD dwZoneID, const std::string* pCodeName,
                                                   int nFlag)
{
    if (m_dwD0)
        nFlag = 1;
    SNavCallBack* pObj;
    ZoneObjectMap::iterator it = m_mapZoneObject.find(*pCodeName);
    if (it == m_mapZoneObject.end())
    {
        pObj = g_poolNavCallBack.AllocRaw();
        pObj->m_fZ = 0.0f;
        pObj->m_fY = 0.0f;
        pObj->m_fX = 0.0f;
        pObj->m_pZoneDef = NULL;
        pObj->m_fRadius = 0.0f;
        pObj->m_pInst = NULL;
        pObj->m_pVec28 = NULL;
        pObj->m_wRegionID = 0xFFFF;
        m_mapZoneObject[*pCodeName] = pObj;
        for (ZoneDefMap::iterator itDef = m_mapZoneDef.begin(); itDef != m_mapZoneDef.end();
             ++itDef)
        {
            const SNavEventZoneDef& def = itDef->second;
            if (def.strName == *pCodeName)
            {
                pObj->m_wRegionID = def.wRegionID;
                pObj->m_fX = def.fX;
                pObj->m_fY = def.fY;
                pObj->m_fZ = def.fZ;
                pObj->m_fRadius = def.fRadius;
                break;
            }
        }
    }
    else
    {
        pObj = it->second;
    }
    pObj->m_dwFlag = nFlag;
    pObj->m_dwZoneID = dwZoneID;
    return pObj;
}

SNavCallBack* CRegionManagerBody::FindNearestZoneObject(const NavPlace* pPlace)
{
    float fNearest = 9.9999997e37f;
    SNavCallBack* pNearest = NULL;
    for (ZoneObjectMap::iterator it = m_mapZoneObject.begin(); it != m_mapZoneObject.end();
         ++it)
    {
        SNavCallBack* pObj = it->second;
        float fDX = (float)((double)(RegionX(pObj->m_wRegionID) - RegionX(pPlace->wRegionID))
                                * REGION_SIZE
                            + pObj->m_fX - pPlace->x);
        float fDY = pObj->m_fY - pPlace->y;
        float fDZ = (float)(REGION_SIZE
                                * (double)(RegionZ(pObj->m_wRegionID) - RegionZ(pPlace->wRegionID))
                            + pObj->m_fZ - pPlace->z);
        float fDist2 = fDY * fDY + fDX * fDX + fDZ * fDZ;
        float fDist = (float)sqrt(fDist2);
        if (fDist < (double)fNearest)
        {
            fNearest = fDist;
            pNearest = pObj;
        }
    }
    return pNearest;
}

SNavCallBack2* CRegionManagerBody::RegisterObjectInfo(std::string strName, DWORD dwValue)
{
    SNavCallBack2* pInfo;
    ObjectInfoMap::iterator it = m_mapObjectInfo.find(strName);
    if (it == m_mapObjectInfo.end())
    {
        int nDegree = CutRotationSuffix(&strName);
        pInfo = g_poolNavCallBack2.New();
        pInfo->m_dwValue = dwValue;
        float fYaw;
        if (nDegree < 0)
        {
            fYaw = 0.0f;
            pInfo->m_dwID = 0;
        }
        else
        {
            pInfo->m_dwID = m_dwNextObjectID++;
            _strlwr_s(&strName[0], strName.size() + 1);
            fYaw = (float)((double)nDegree * (double)0.017453292f);
        }
        pInfo->m_fYaw = fYaw;
        m_mapObjectInfo[strName] = pInfo;
        pInfo->m_strName.assign(strName, 0, std::string::npos);
    }
    else
    {
        pInfo = it->second;
        pInfo->m_dwValue = dwValue;
    }
    return pInfo;
}

int CRegionManagerBody::CutRotationSuffix(std::string* pstrName)
{
    int nPos = (int)pstrName->size();
    const char* pch = pstrName->c_str() + nPos - 1;
    int nValue = 0;
    int nScale = 1;
    if (nPos < 0)
        return -1;
    char ch;
    // The loop and the '_' test stop at the first character (in the binary a name of digits
    // only, or "r<digits>", reads the byte before the string).
    for (;;)
    {
        if (nPos <= 0)
            return -1;
        int nChar = *pch;
        ch = *pch--;
        if (!isdigit(nChar))
            break;
        nValue += nScale * (nChar - '0');
        nScale *= 10;
        --nPos;
    }
    if (ch != 'r' || nPos < 2 || *pch != '_')
        return -1;
    pstrName->resize((size_t)(nPos - 2));
    return nValue;
}

// ---------------------------------------------------------------------------------------------
// CRegionManagerBody: the region infos

SRegionInfo* CRegionManagerBody::FindRegionInfo(WORD wRegionID)
{
    RegionInfoMap::iterator it = m_mapRegionInfo.find(wRegionID);
    if (it == m_mapRegionInfo.end())
        return NULL;
    return &it->second;
}

void CRegionManagerBody::SetRegionInfo(const std::string* pstrName, BYTE byType, WORD wRegionID,
                                       int nIndexName)
{
    SRegionInfo* pInfo = FindRegionInfo(wRegionID);
    if (pInfo)
    {
        pInfo->byType = byType;
        pInfo->nIndexName = nIndexName;
        pInfo->strName.assign(*pstrName, 0, std::string::npos);
        return;
    }
    SRegionInfo info;
    info.byType = byType;
    info.nIndexName = nIndexName;
    info.strName.assign(*pstrName, 0, std::string::npos);
    m_mapRegionInfo.insert(RegionInfoMap::value_type(wRegionID, info));
}

void CRegionManagerBody::AddRegionArea(const int* pnRect, WORD wRegionID, BYTE byType,
                                       int nIndexName, const std::string* pstrName)
{
    SRegionInfo* pInfo = FindRegionInfo(wRegionID);
    if (!pInfo)
    {
        SetRegionInfo(pstrName, 0, wRegionID, -1);
        pInfo = FindRegionInfo(wRegionID);
    }
    SRegionArea area;
    area.byType = byType;
    area.nIndexName = nIndexName;
    area.anRect[0] = pnRect[0];
    area.anRect[1] = pnRect[1];
    area.anRect[2] = pnRect[2];
    area.anRect[3] = pnRect[3];
    pInfo->listArea.push_back(area);
}

BOOL CRegionManagerBody::IsTown(const NavPlace* pPlace)
{
    SRegionInfo* pInfo = FindRegionInfo(pPlace->wRegionID);
    if (!pInfo)
        return FALSE;
    for (std::list<SRegionArea>::iterator it = pInfo->listArea.begin();
         it != pInfo->listArea.end(); ++it)
    {
        if (RegionArea_Contains(&pPlace->pos, it->anRect))
            return it->byType == 2;
    }
    return pInfo->byType == 2;
}

const char* CRegionManagerBody::GetAreaName(const NavPlace* pPlace)
{
    SRegionInfo* pInfo = FindRegionInfo(pPlace->wRegionID);
    if (!pInfo)
        return NULL;
    for (std::list<SRegionArea>::iterator it = pInfo->listArea.begin();
         it != pInfo->listArea.end(); ++it)
    {
        if (RegionArea_Contains(&pPlace->pos, it->anRect))
        {
            if (it->nIndexName >= m_sRegionName.size()
                && !BSAssertDialog(1120, s_szRegionManagerBodyFile,
                                   "(size_t)info.nIndexName < m_sRegionName.size()"))
            {
                DebugBreak();
            }
            return m_sRegionName[it->nIndexName].c_str();
        }
    }
    int nIndex = pInfo->nIndexName;
    if (nIndex >= 0 && nIndex < (int)m_sRegionName.size())
        return m_sRegionName[nIndex].c_str();
    return NULL;
}

const char* CRegionManagerBody::GetRegionInfoName(const NavPlace* pPlace)
{
    SRegionInfo* pInfo = FindRegionInfo(pPlace->wRegionID);
    if (!pInfo)
        return NULL;
    return pInfo->strName.c_str();
}

// One token of the line, asserting (at nLine) that there is one.
#define REGIONINFO_READ_TOKEN(nLine)                                                    \
    do                                                                                  \
    {                                                                                   \
        NavLine_ReadToken(pLine, &strToken, &separators);                                       \
        if (!strToken.size()                                                            \
            && !BSAssertDialog(nLine, s_szRegionManagerBodyFile, "str.size() > 0"))     \
        {                                                                               \
            DebugBreak();                                                               \
        }                                                                               \
    } while (0)

BOOL CRegionManagerBody::LoadRegionInfo(IFileManager* pFileManager)
{
    HANDLE hFile = pFileManager->Open("regioninfo.txt", GENERIC_READ, 0);
    if (hFile == INVALID_HANDLE_VALUE
        && !BSAssertDialog(874, s_szRegionManagerBodyFile, "hf != INVALID_HANDLE_VALUE"))
    {
        DebugBreak();
    }
    int nSize = (int)pFileManager->GetFileSize(hFile, NULL);
    char* pszText = (char*)::operator new(nSize + 1);
    pszText[nSize] = 0;
    DWORD dwRead;
    pFileManager->Read(hFile, pszText, nSize, &dwRead);
    pFileManager->Close(hFile);

    // sub_989A60(reader, 1, 1): single line breaks and leading blanks skipped.
    CNavTextReader reader;
    reader.m_bSingleBreaks = TRUE;
    reader.m_bSkipBlanks = TRUE;
    reader.Attach(pszText, nSize);
    std::string strToken;
    std::string strName;
    STRING_SEPARATORS separators;
    separators.nCount = 0;
    separators.chLast = 0;
    NavSeparators_Add(&separators, '\t');

    BYTE byType = 0;
    int nIndexName = -1;
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        NavLine_ReadToken(pLine, &strToken, &separators);
        if (!_stricmp(strToken.c_str(), "#TOWN"))
        {
            strName.assign("", (size_t)0);
            REGIONINFO_READ_TOKEN(906);
            byType = 2;
            nIndexName = (int)m_sRegionName.size();
            m_sRegionName.push_back(std::string(strToken.c_str()));
        }
        else if (!_stricmp(strToken.c_str(), "#FIELD"))
        {
            strName.assign("", (size_t)0);
            REGIONINFO_READ_TOKEN(919);
            byType = 1;
            nIndexName = (int)m_sRegionName.size();
            m_sRegionName.push_back(std::string(strToken.c_str()));
        }
        else
        {
            // "<x> <z> ALL" or "<x> <z> RECT <min x> <min z> <max x> <max z>"
            if (!strToken.size()
                && !BSAssertDialog(929, s_szRegionManagerBodyFile, "str.size() > 0"))
            {
                DebugBreak();
            }
            BYTE byX = (BYTE)atol(strToken.c_str());
            REGIONINFO_READ_TOKEN(933);
            BYTE byZ = (BYTE)atol(strToken.c_str());
            REGIONINFO_READ_TOKEN(937);
            if (!_stricmp(strToken.c_str(), "ALL"))
            {
                std::string strCopy(strName.c_str());
                SetRegionInfo(&strCopy, byType, MAKEWORD(byX, byZ), nIndexName);
            }
            else if (!_stricmp(strToken.c_str(), "RECT"))
            {
                int anRect[4];
                REGIONINFO_READ_TOKEN(945);
                anRect[0] = atol(strToken.c_str());
                REGIONINFO_READ_TOKEN(949);
                anRect[1] = atol(strToken.c_str());
                REGIONINFO_READ_TOKEN(953);
                anRect[2] = atol(strToken.c_str());
                REGIONINFO_READ_TOKEN(957);
                anRect[3] = atol(strToken.c_str());
                std::string strCopy(strName.c_str());
                AddRegionArea(anRect, MAKEWORD(byX, byZ), byType, nIndexName, &strCopy);
            }
            else if (!BSAssertDialog(963, s_szRegionManagerBodyFile, "NULL"))
            {
                DebugBreak();
            }
            continue;
        }
        // The name of the town / field follows its key.
        NavLine_ReadToken(pLine, &strName, &separators);
    }
    ::operator delete(pszText);
    return TRUE;
}

#undef REGIONINFO_READ_TOKEN

BOOL CRegionManagerBody::LoadEventZones(IFileManager* pFileManager, BOOL bNoZoneObjects)
{
    // sub_989A60(reader, 1, 1): single line breaks and leading blanks skipped.
    CNavTextReader reader;
    reader.m_bSingleBreaks = TRUE;
    reader.m_bSkipBlanks = TRUE;
    CJArchiveFm ar;
    std::string strToken;
    STRING_SEPARATORS separators;
    separators.nCount = 0;
    separators.chLast = 0;
    NavSeparators_Add(&separators, '"');
    if (!pFileManager->OpenArchive(&ar, "navmesh\\objectstring.ifo", GENERIC_READ, 0))
        return FALSE;

    UINT nSize = ar.m_pFileManager->GetFileSize(ar.m_hFile, NULL);
    char* pszText = (char*)::operator new(nSize + 1);
    pszText[nSize] = 0;
    if (nSize)
        ar.Read(pszText, nSize);
    if (ar.m_hFile != INVALID_HANDLE_VALUE)
    {
        ar.Flush();
        ar.m_pFileManager->Close(ar.m_hFile);
    }
    ar.m_hFile = INVALID_HANDLE_VALUE;

    // A 12-byte file header, then the number of definitions (not used) and one line each.
    reader.Attach(pszText + 12, (int)nSize - 12);
    NavLine_ReadInt(reader.NextNonEmptyLine());
    for (CStringProcess* pLine = reader.NextNonEmptyLine(); pLine;
         pLine = reader.NextNonEmptyLine())
    {
        DWORD dwID = 0;
        SNavEventZoneDef def;
        int nRegionX;
        int nRegionZ;
        sscanf_s(pLine->m_pszLine + pLine->m_nPos, "%x %x %d %d %x %x %x %x", &dwID, &def.dw1C,
                 &nRegionX, &nRegionZ, (DWORD*)&def.fX, (DWORD*)&def.fY, (DWORD*)&def.fZ,
                 (DWORD*)&def.fRadius);
        def.wRegionID = MAKEWORD((BYTE)nRegionX, (BYTE)nRegionZ);
        pLine->SkipPast('"');
        NavLine_ReadToken(pLine, &strToken, &separators);
        def.strName.assign(strToken.c_str());
        _strlwr_s(&def.strName[0], def.strName.size() + 1);
        pLine->SkipPast('"');
        pLine->SkipPast('"');

        SNavEventZoneDef& rDef = m_mapZoneDef[dwID];
        rDef.strName.assign(def.strName, 0, std::string::npos);
        rDef.dw1C = def.dw1C;
        rDef.wRegionID = def.wRegionID;
        rDef.fX = def.fX;
        rDef.fY = def.fY;
        rDef.fZ = def.fZ;
        rDef.fRadius = def.fRadius;
        if (bNoZoneObjects)
            continue;

        const SNavEventZoneDef* pDef = &m_mapZoneDef.find(dwID)->second;
        std::string strName(pDef->strName.c_str());
        CutRotationSuffix(&strName);
        SNavCallBack* pObj = g_poolNavCallBack.AllocRaw();
        pObj->m_pZoneDef = NULL;
        pObj->m_pVec28 = NULL;
        pObj->m_dwZoneID = 0;
        pObj->m_dwFlag = 0;
        pObj->m_pInst = NULL;
        pObj->m_wRegionID = pDef->wRegionID;
        pObj->m_fX = pDef->fX;
        pObj->m_fY = pDef->fY;
        pObj->m_fZ = pDef->fZ;
        pObj->m_fRadius = pDef->fRadius;
        pObj->m_pZoneDef = pDef;
        m_mapZoneObject[std::string(strName.c_str())] = pObj;
        m_mapObjectValue[dwID] = &pObj->m_dwFlag;
    }
    ::operator delete(pszText);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Chunk 92: the destructor and slot 17

// CRegionManagerBody::dtor (0x98A560): ReleaseAll (slot 4), then the members (zone
// definitions, region infos, region names, object values, zone objects, object infos, the mesh
// cache) and the interface.
CRegionManagerBody::~CRegionManagerBody()
{
    ReleaseAll();
}

// ---------------------------------------------------------------------------------------------
// Chunk 123: the constructor and the mesh callbacks

// sub_98A1A0. The members are the compiler's (the cache, the three hash maps, the name vector,
// the region info map, the zone definitions); the places of the move context are cleared as in
// the binary (their w0A and the rest of the context are not set).
CRegionManagerBody::CRegionManagerBody()
{
    m_MoveCtx.placeFrom.z = 0.0f;
    m_MoveCtx.placeFrom.dw00 = 0;
    m_MoveCtx.placeFrom.y = 0.0f;
    m_MoveCtx.placeFrom.dw04 = 0;
    m_MoveCtx.placeFrom.x = 0.0f;
    m_MoveCtx.placeFrom.wRegionID = 0;
    m_MoveCtx.placeTo.z = 0.0f;
    m_MoveCtx.placeTo.dw00 = 0;
    m_MoveCtx.placeTo.y = 0.0f;
    m_MoveCtx.placeTo.dw04 = 0;
    m_MoveCtx.placeTo.x = 0.0f;
    m_MoveCtx.placeTo.wRegionID = 0;
    m_RegionCache.m_pfnLoad = &CRegionManagerBody::LoadMesh;
    m_RegionCache.m_pfnUnload = &CRegionManagerBody::UnloadMesh;
    m_RegionCache.m_pOwner = this;
    m_dwD8 = 1;
    m_pCurTerrain = NULL;
    m_pCurInst = NULL;
    m_pfnZoneCallback = NULL;
    m_dwD0 = 0;
    m_dwNextObjectID = 0xFFFF0000;
    m_bSkipRegionInfo = TRUE;
}

// sub_98A9A0 (retn 8; this not used): a dungeon region (bit 15) from the dungeon infos of the
// map loader, a field region from its .nvm file.
bool CRegionManagerBody::LoadMesh(const WORD* pwRegionID, CRTNavMesh** ppMesh)
{
    WORD wRegionID = *pwRegionID;
    if (wRegionID & 0x8000)
    {
        *ppMesh = CMapLoader::GetInstance()->AcquireDungeonMesh(wRegionID);
        if (!*ppMesh)
            return false;
    }
    else
    {
        *ppMesh = CMapLoader::GetInstance()->LoadTerrainMesh(wRegionID);
        if (!*ppMesh)
            return false;
    }
    return true;
}

// sub_98D2B0 (__stdcall): slot 4 of the mesh (its result is left in eax).
void CRegionManagerBody::ActivateMesh(CRTNavMesh* pMesh)
{
    pMesh->Activate();
}

// CRegionManagerBody::vf17
IDungeon* CRegionManagerBody::AcquireDungeon(const std::string* pstrName, WORD wDungeonID)
{
    CRTNavMeshDungeon* pMesh =
        CMapLoader::GetInstance()->AcquireDungeonMesh(pstrName, wDungeonID, FALSE);
    if (pMesh)
        return static_cast<IDungeon*>(pMesh);
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// The mesh unload callback and the zones of the object instances (chunk 106)

// sub_98AA10
void CRegionManagerBody::UnloadMesh(CRTNavMesh* pMesh)
{
    if (pMesh->m_nType == 1)
        g_poolNavMeshTerrain.Free(static_cast<CRTNavMeshTerrain*>(pMesh));
    else if (pMesh->m_nType == 2)
        g_poolNavMeshObj.Free(static_cast<CRTNavMeshObj*>(pMesh));
    else if (pMesh->m_nType == 3)
        CMapLoader::GetInstance()->m_ObjMeshCache.Release(pMesh->m_pstrName);
}

namespace
{

// The two callbacks kept as DWORDs (m_dwCC / m_dwD4).
typedef int (__cdecl* PFN_ZONE_EVENT_NO_OBJECT)(void* pZone, int nEnter);
typedef int (__cdecl* PFN_ZONE_REGISTERED)(SNavCallBack* pZone);

}  // namespace

// sub_98AC00. The hash map lookups check their iterators (_Xinvarg) as in the binary.
int CRegionManagerBody::DispatchZoneEvent(SNavCallBack2* pInfo, int nEnter)
{
    CRegionManagerBody& rm = g_RegionManagerBody;
    if (!rm.m_pCurObj || !rm.m_pfnZoneCallback)
        return 0;
    BOOL bRotated = FALSE;
    DWORD dwKey;
    if (HIWORD(pInfo->m_dwID) == 0xFFFF)
    {
        dwKey = 0xFFFFFFFF;
        bRotated = TRUE;
    }
    else if (pInfo->m_dwID)
    {
        dwKey = pInfo->m_dwID;
    }
    else if (rm.m_pCurInst)
    {
        dwKey = MAKELONG(rm.m_pCurInst->m_wIDLow, rm.m_pCurInst->m_wIDHigh);
    }
    else
    {
        dwKey = 0x80000000;
    }

    ObjectValueMap::iterator itValue = rm.m_mapObjectValue.find(dwKey);
    if (itValue != rm.m_mapObjectValue.end() && !bRotated)
    {
        void* pZone = itValue->second;
        if (rm.m_pCurObj == (CGObj*)-1)
        {
            if (rm.m_dwCC)
                return ((PFN_ZONE_EVENT_NO_OBJECT)rm.m_dwCC)(pZone, nEnter);
            return 0;
        }
        return rm.m_pfnZoneCallback(pZone, nEnter, rm.m_pCurObj);
    }

    ZoneObjectMap::iterator itZone = rm.m_mapZoneObject.find(pInfo->m_strName);
    if (itZone == rm.m_mapZoneObject.end())
        return 0;
    SNavCallBack* pZone = itZone->second;
    if (rm.m_bSkipRegionInfo && !pZone->m_pZoneDef)
        pZone->m_pZoneDef = reinterpret_cast<const SNavEventZoneDef*>(&pInfo->m_strName);
    return rm.m_pfnZoneCallback(pZone, nEnter, rm.m_pCurObj);
}

// sub_98D2C0. The map lookups check their iterators; the edge copies are checked indexes.
void CRegionManagerBody::RegisterInstanceZone(CRTNavMeshTerrain* pTerrain, SNavMeshInst* pInst,
                                              SNavCallBack2* pInfo, SNavEventArea* pArea)
{
    CRegionManagerBody& rm = g_RegionManagerBody;
    DWORD dwKey = MAKELONG(pInst->m_wIDLow, pInst->m_wIDHigh);
    const std::string* pstrName;
    if (pInfo->m_dwID)
    {
        dwKey = pInfo->m_dwID;
        pstrName = &pInfo->m_strName;
    }
    else
    {
        if (pInfo->m_strName != "event" && pInfo->m_strName != "EVENT")
            return;
        ZoneDefMap::iterator itDef = rm.m_mapZoneDef.find(dwKey);
        if (itDef == rm.m_mapZoneDef.end())
            return;
        pstrName = &itDef->second.strName;
    }

    SNavCallBack* pObj;
    ZoneObjectMap::iterator itZone = rm.m_mapZoneObject.find(*pstrName);
    if (itZone == rm.m_mapZoneObject.end())
    {
        pObj = g_poolNavCallBack.AllocRaw();
        pObj->m_dwZoneID = 0;
        pObj->m_pVec28 = NULL;
        pObj->m_dwFlag = 0;
        pObj->m_pZoneDef = NULL;
        pObj->m_pInst = NULL;
    }
    else
    {
        pObj = itZone->second;
    }
    // The definition begins with its name: the name stands in for it.
    pObj->m_pZoneDef = reinterpret_cast<const SNavEventZoneDef*>(pstrName);
    pObj->m_byObject = 1;
    if (pInfo->m_dwID)
    {
        NavPlace place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = pTerrain->m_w08;
        place.w0A = 0;      // not set by the binary
        Vector3 vPos;
        place.pos = *Vector3::TransformCoord(&vPos, &pArea->vCenter, &pInst->m_matWorld);
        rm.NormalizePlace(&place);
        pObj->m_wRegionID = place.wRegionID;
        pObj->m_fX = place.pos.x;
        pObj->m_fY = place.pos.y;
        pObj->m_fZ = place.pos.z;
        if (pArea->setEdge.size())
        {
            if (!pObj->m_pVec28)
                pObj->m_pVec28 = new std::vector<SNavBuildRecord3C>;
            pObj->m_pVec28->clear();
            pObj->m_pVec28->resize(pArea->setEdge.size());
            size_t i = 0;
            for (std::set<DWORD_PTR>::iterator it = pArea->setEdge.begin();
                 it != pArea->setEdge.end(); ++it, ++i)
            {
                pObj->m_pVec28->at(i) = *reinterpret_cast<const SNavBuildRecord3C*>(*it);
            }
        }
    }
    else
    {
        pObj->m_wRegionID = pTerrain->m_w08;
        pObj->m_fX = pInst->m_vPos.x;
        pObj->m_fY = pInst->m_vPos.y;
        pObj->m_fZ = pInst->m_vPos.z;
    }
    // The float pi / 2 widened to double (1.570796370506287).
    pObj->m_fRadius = (float)(pInst->m_fYaw - (double)1.5707964f + pInfo->m_fYaw);
    pObj->m_pInst = pInst;
    rm.m_mapZoneObject[*pstrName] = pObj;
    rm.m_mapObjectValue[dwKey] = &pObj->m_dwFlag;
    if (rm.m_dwD4)
        ((PFN_ZONE_REGISTERED)rm.m_dwD4)(pObj);
}

// CRegionManagerBody::vf28 (0x98D660). The region offset is computed from the bytes of the two
// region IDs in x87 precision.
BOOL CRegionManagerBody::Slot28(const NavPlace* pPlace, NavPlace* pOut, SNavCallBack* pZone)
{
    SNavMeshInst* pInst = pZone->m_pInst;
    if (!pInst)
        return FALSE;
    CRTNavMesh* pMesh = pInst->m_pMesh;
    *pOut = *pPlace;
    WORD wRegionID = pInst->m_pTerrain->m_w08;
    pOut->wRegionID = wRegionID;
    pOut->x = (float)((double)((BYTE)pPlace->wRegionID - (BYTE)wRegionID) * REGION_SIZE
                      + pOut->x);
    pOut->z = (float)(REGION_SIZE * (double)(HIBYTE(pPlace->wRegionID) - HIBYTE(pOut->wRegionID))
                      + pOut->z);
    Vector3 vLocal;
    Vector3::TransformCoord(&vLocal, &pOut->pos, &pInst->m_matInvWorld);
    std::vector<SNavBuildRecord3C>* pEdges = pZone->m_pVec28;
    if (!pEdges)
        pEdges = &static_cast<CRTNavMeshObj*>(pMesh)->m_avecEdge[0];
    CRTNavMeshObj::ProjectOnEdges(&vLocal, &pOut->pos, pEdges);
    Vector3 vWorld;
    pOut->pos = *Vector3::TransformCoord(&vWorld, &pOut->pos, &pInst->m_matWorld);
    return TRUE;
}

int CNavObjMeshCache::Release(const std::string* pstrName)
{
    EntryMap::iterator it = m_mapMesh.find(*pstrName);
    Entry& entry = it->second;
    if (m_nMaxUnused)
    {
        if (entry.nRef == 1)
        {
            // The list keeps the address of the key in the map.
            entry.itUnused = m_listUnused.insert(m_listUnused.end(), &it->first);
            while (m_listUnused.size() >= m_nMaxUnused)
            {
                std::list<const std::string*>::iterator itOldest = m_listUnused.begin();
                EntryMap::iterator itMesh = m_mapMesh.find(**itOldest);
                (m_pOwner->*m_pfnUnload)(itMesh->second.pMesh);
                m_mapMesh.erase(itMesh);
                m_listUnused.erase(itOldest);
            }
        }
        return --entry.nRef;
    }
    if (entry.nRef == 1)
    {
        (m_pOwner->*m_pfnUnload)(entry.pMesh);
        m_mapMesh.erase(it);
        return 0;
    }
    return --entry.nRef;
}
