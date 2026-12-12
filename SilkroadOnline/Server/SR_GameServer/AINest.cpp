#include "SR_GameServer/AINest.h"

#include <stdlib.h>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefDataObj.h"            // RefTypeID_Is
#include "ServerCommon/ReferenceData.h"         // RefNestRow, RefTacticsRow
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AIHive.h"
#include "SR_GameServer/AITactics.h"               // g_dwAITick
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"              // GetSingleton_D6A9B4, CReferenceData::FindObj
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameWorldMgr, GetSingleton_CMap
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorldExtern.h"         // g_pRegionManager, CGameWorldMgr::SpawnMonster
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GPackageItem.h"
#include "SR_GameServer/Region.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "NavMesh_new/RTNavEdge.h"               // CRTNavCell
#include "SR_GameServer/EventArg.h"

// AINest.cpp: AI::CNest (0x560380 .. 0x561020): the nests of a hive and the spawn of their
// monsters.


// ---------------------------------------------------------------------------------------------
// Provided by other parts

// The layers of a game world and the hive slots of a layer (+0x18): CGameWorld::GetLayers,
// CGameWorldLayer::GetHiveSlots (GameWorld.h).
// NoOp_9 (0x5F9930; manager in ecx, world ID in ax) and NoOp_8 (0x5F9910, GObjMob.h): slots of
// the game world (0 without one); with NoOp_9 set a monster above level 110 is not spawned.
// CGameWorldMgr::IsNoSpawnOverMaxLevel: GameWorldMgr.h.
// CGameWorldMgr::IsUniqueSpawnMsgControlled: GameWorldMgr.h.
// NavCell_Slot02: CRTNavCell::Slot02 (slot 2, +8) of the place's cell (LINKGAP pass 3).

// The spawn table of the special monsters: CManager_D6A9B4 (Manager_D6A9B4.h).

namespace
{

// The TypeID of a reference object (RefObjCommon +0x80) and its Rarity (+0x89).
inline WORD RefObj_TypeID(const BYTE* pRefObj)
{
    return ((const RefObjCommon*)pRefObj)->TypeID;
}

inline CReferenceData* GameRefData()
{
    return GetSingleton_CGameReferenceData();
}

} // namespace

// ---------------------------------------------------------------------------------------------
// The spawn slot of a nest

DWORD AI::NestSlot_SetDelay(DWORD dwMin, DWORD dwMax, AI_NEST_SLOT* pSlot)
{
    DWORD dwFrom = dwMin * 1000;
    DWORD dwTo = dwMax * 1000;
    DWORD dwDelay;
    if (dwTo > dwFrom)
    {
        float fRandom = (float)((double)rand() / 32767.0);
        dwDelay = (int)(fRandom * (double)(dwTo - dwFrom)) + dwFrom;
    }
    else
    {
        dwDelay = dwFrom;
    }
    DWORD dwRateDelay = (int)((double)pSlot->fRate * (double)dwDelay / 100.0);
    pSlot->dwRateDelay = dwRateDelay;
    pSlot->dwDelay = dwDelay - dwRateDelay;
    return dwDelay - dwRateDelay;
}

double AI::NestSpawnKind_GetFactor(const BYTE* pbyKind)
{
    double dFactor = 1.0;
    BYTE byHigh = *pbyKind >> 4;
    if (byHigh)
    {
        if (byHigh == 1)
            dFactor = 10.0;
        else
            BSAssertFail();
    }
    switch (*pbyKind & 0x0F)
    {
    case 1:
        return dFactor + dFactor;
    case 4:
        return dFactor * 20.0;
    case 5:
        return dFactor * 100.0;
    case 6:
        return dFactor * 4.0;
    case 7:
        return dFactor * 30.0;
    default:
        return dFactor;
    }
}

DWORD AI::NestSlot_IncCount(AI_NEST_SLOT* pSlot)
{
    if (!pSlot)
        return BSAssertFail();
    if (pSlot->dwCount == 0xFFFFFFFF)
        BSAssertFail();
    DWORD dwCount = pSlot->dwCount;
    if (dwCount != 0xFFFFFFFF)
        pSlot->dwCount = ++dwCount;
    return dwCount;
}

DWORD AI::NestSlot_DecCount(AI_NEST_SLOT* pSlot)
{
    if (!pSlot->dwCount)
        BSAssertFail();
    DWORD dwCount = pSlot->dwCount;
    if (dwCount)
        pSlot->dwCount = --dwCount;
    return dwCount;
}

int AI::NestSlot_OnSpawnFailed(AI_NEST_SLOT* pSlot)
{
    if (pSlot)
    {
        pSlot->dwDelay >>= 1;
        pSlot->dwLastTime = g_dwAITick;
        DWORD dwDelay = pSlot->dwDelay;
        if (dwDelay <= 1000)
            dwDelay = 1000;
        pSlot->dwDelay = dwDelay;
    }
    return 0;
}

BOOL AI::RefTypeID_IsMobTID4_4(const WORD* pwTypeID)
{
    return RefTypeID_Is(*pwTypeID, 1, 1, 2, 1, 4);
}

// ---------------------------------------------------------------------------------------------
// AI::CNest

AI::CNest::CNest()
{
    m_Place.z = 0.0f;
    m_Place.y = 0.0f;
    m_Place.dw00 = 0;
    m_Place.x = 0.0f;
    m_Place.dw04 = 0;
    m_Place.wRegionID = 0;
    m_pHive = NULL;
    m_pRef = NULL;
    m_pTacticsRef = NULL;
}

BYTE AI::CNest::Init(CAIHive* pHive, const RefNestRow* pRef, DWORD dwIndex)
{
    m_pHive = pHive;
    m_pRef = pRef;
    m_dwIndex = dwIndex;
    BYTE byResult = (BYTE)LoadRefs();
    if (!byResult)
        return byResult;
    m_Place.wRegionID = m_pRef->RegionDBID;
    m_Place.x = m_pRef->LocalPosX;
    m_Place.y = m_pRef->LocalPosY;
    m_Place.z = m_pRef->LocalPosZ;
    if (!g_pRegionManager->ResolveCell(&m_Place, 0))
        return 0;
    // The navigation cell of the place: slot 2 (+8), the result unused.
    ((CRTNavCell*)m_Place.dw00)->Slot02();
    m_dw30 = 0;
    return 1;
}

BOOL AI::CNest::LoadRefs()
{
    DWORD dwTacticsID = m_pRef->TacticsID;
    RefTacticsRow* pTactics = GameRefData()->FindTactics(dwTacticsID);
    if (!pTactics || !pTactics->dw04)
    {
        LogPrintf(0x1000000,
                  "Invalid Object Hatching Nest checked!! NESTID[%d] Hatching TacticsID[%d]",
                  m_pRef->NestID, dwTacticsID);
        return FALSE;
    }
    m_pTacticsRef = pTactics;
    m_pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(m_pTacticsRef->dw04);
    if (!m_pRefObj)
    {
        BSAssertFail();
        return FALSE;
    }
    return TRUE;
}

BYTE AI::CNest::Start(WORD wWorldID)
{
    // Only an NPC (character TID 1 / 2 / 2) spawns at once.
    if (!RefTypeID_Is(RefObj_TypeID(m_pRefObj), 1, 1, 2, 2))
        return 0xFF;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
    if (!pWorld)
    {
        BSAssertFail();
        return 1;
    }
    CGameWorldLayer* pInstance = pWorld->GetLayers()->at(0);
    if (!pInstance)
        BSAssertFail();
    AI_HIVE_SLOT& slot = pInstance->GetHiveSlots()->at(m_pHive->m_dwIndex);
    AI_NEST_SLOT* pSlot = &slot.vecNest.at(m_dwIndex);
    return Spawn(wWorldID, 0, pSlot) != 0;
}

DWORD AI::CNest::Spawn(WORD wWorldID, WORD wInstanceID, AI_NEST_SLOT* pSlot)
{
    if (!m_pRefObj)
    {
        BSAssertFail();
        return 0;
    }
    if (GetSingleton_CGameWorldMgr()->IsNoSpawnOverMaxLevel(wWorldID)
        && ((const RefObjChar*)m_pRefObj)->Lvl > 110)
        return 0;
    if (!m_Place.wRegionID)
        BSAssertFail();

    const BYTE* pRefObj = m_pRefObj;
    WORD wTypeID = RefObj_TypeID(pRefObj);
    RefTacticsRow* pTactics = m_pTacticsRef;
    // The spawn kind: the low nibble the monster class (Rarity), 0x10 a unique one.
    BYTE byKind = 0;
    BOOL bMob = RefTypeID_Is(wTypeID, 1, 1, 2, 1);
    if (bMob)
    {
        BYTE byRarity = ((const RefObjCommon*)pRefObj)->Rarity;
        switch (byRarity)
        {
        case 5:
        case 3:
        case 8:
        case 6:
        case 7:
        case 4:
        case 1:
            byKind = byRarity;
            break;
        default:
            if (m_dw30 == 1 && rand() % 101 < 50 && !RefTypeID_IsMobTID4_4(&wTypeID))
                byKind = 0x10;
            // A champion or a giant of the tactics +8C.
            if (m_pTacticsRef->dw8C && rand() % 101 < (int)m_pRef->ChampionGenPercentage)
            {
                if (rand() % 101 > (int)g_wGiantMonsterSpawnRatio)
                    byKind = (byKind & 0xF1) | 1;
                else
                    byKind = (byKind & 0xF4) | 4;
                pTactics = GameRefData()->FindTactics(m_pTacticsRef->dw8C);
                if (!pTactics)
                {
                    BSAssertFail();
                    byKind &= 0xF0;
                    pTactics = m_pTacticsRef;
                }
            }
            break;
        }
    }

    float fAngle;
    if (bMob)
    {
        if (((const RefObjCommon*)pRefObj)->Rarity == 3)
        {
            float fDir = (float)((double)m_pRef->InitialDir / 65535.0 * 360.0
                                 * 0.01745329238474369);
            fAngle = fDir;
        }
        else
        {
            float fRandom = (float)((double)rand() / 32767.0);
            fAngle = (float)(fRandom * 6.283185482025146 + 0.0);
        }
    }
    else
    {
        fAngle = (float)((double)m_pRef->InitialDir / 65535.0 * 360.0 * 0.01745329238474369);
    }

    GOBJ_PLACE place = m_Place;
    DWORD dwFailedID = 0;
    int nResult = 0;
    pRefObj = m_pRefObj;

    // A special monster of the spawn table by weight.
    CManager_D6A9B4* pTable = GetSingleton_D6A9B4();
    std::vector<AI_SPAWN_ENTRY*>* pEntries = &pTable->m_vecEntry;
    std::vector<AI_SPAWN_ENTRY*>::iterator it = pEntries->begin();
    std::vector<AI_SPAWN_ENTRY*>::iterator itEnd = pEntries->end();
    float fRandom = (float)((double)rand() / 32767.0);
    double dRandom = fRandom;
    float fTarget = (float)((double)pTable->GetTotalWeight() * dRandom + 0.0);
    float fSum = 0.0f;
    if (GetSingleton_CGameWorldMgr()->CanReturnTo(wWorldID) == 1)
    {
        for (; it != itEnd; ++it)
        {
            AI_SPAWN_ENTRY* pEntry = *it;
            if (pEntry->dwEnabled == 1 && pEntry->dw08 == 1
                && (DWORD)(byKind & 0x0F) == pEntry->dwKind)
            {
                fSum = fSum + pEntry->fWeight;
                if (fSum >= fTarget)
                {
                    byKind = (byKind & 0xF0) | (pEntry->byKind & 0x0F);
                    pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(pEntry->dwRefObjID);
                    if (!pRefObj)
                    {
                        LogPrintf(0x2000001, "pRefSpawnChar == REFDATA_MGR.GetRefObj(%d)",
                                  pEntry->dwRefObjID);
                        BSAssertFail();
                        pRefObj = m_pRefObj;
                    }
                    pTactics = NULL;
                    break;
                }
            }
        }
    }

    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    if (wWorldID == 0xFFFF)
        BSAssertFail();
    DWORD dwWorldInstance = MAKELONG(wWorldID, wInstanceID);
    CGameWorldMgr* pMgr2 = GetSingleton_CGameWorldMgr();
    int nNoFlag = pMgr->IsUniqueSpawnMsgControlled(wWorldID);
    BYTE* pMonster = (BYTE*)pMgr2->SpawnMonster(
        &place, dwWorldInstance, 0, pRefObj, (INT_PTR)m_pRef, (INT_PTR)pTactics, fAngle,
        (float)(int)m_pRef->GenerateRadius, byKind, 0, (INT_PTR)&nResult, 0.0f, nNoFlag == 0);
    if (!pMonster)
    {
        if (nResult == 1 && pSlot)
            return NestSlot_OnSpawnFailed(pSlot);
        return dwFailedID;
    }
    if (!pSlot)
        BSAssertFail();
    NestSlot_IncCount(pSlot);
    pSlot->dwLastTime = g_dwAITick;
    BindSlot(pSlot);
    DWORD dwGameID = ((const CGObj*)pMonster)->m_dwGameID;
    if ((byKind & 0xF0) == 0x10)
        m_dw30 = 0;
    return dwGameID;
}

BYTE AI::CNest::OnLeave(CGObjChar* pOwner, DWORD dwTacticsID)
{
    if (pOwner->IsNPCNPC() == 1)
        return 1;
    // The layer of the owner (CGObj +0x9C), the instance of its world.
    CGameWorldLayer* pInstance = pOwner->m_WorldContext.m_pLayer;
    if (!pInstance)
    {
        BSAssertFail();
        return 0;
    }
    // The hive is checked before its index is read (the original reads it first).
    CAIHive* pHive = m_pHive;
    if (!pHive)
    {
        BSAssertFail();
        return 0;
    }
    AI_HIVE_SLOT& slot = pInstance->GetHiveSlots()->at(pHive->m_dwIndex);
    AI_NEST_SLOT& nest = slot.vecNest.at(m_dwIndex);
    if (nest.dwCount == m_pRef->MaxTotalCount)
        nest.dwLastTime = g_dwAITick;
    if (m_pHive)
        m_pHive->OnNestLeave(&slot);
    NestSlot_DecCount(&nest);
    return 1;
}

DWORD AI::CNest::BindSlot(AI_NEST_SLOT* pSlot)
{
    return NestSlot_SetDelay(m_pRef->DelayTimeMin, m_pRef->DelayTimeMax, pSlot);
}

DWORD AI::CNest::RestartSlot(AI_NEST_SLOT* pSlot)
{
    pSlot->dwLastTime = g_dwAITick;
    return BindSlot(pSlot);
}

DWORD AI::CNest::SetSlotRate(AI_NEST_SLOT* pSlot, float fRate)
{
    pSlot->fRate = fRate;
    return BindSlot(pSlot);
}

int AI::CNest::GetPCCount(const DWORD* pdwWorldLayer, const AI_NEST_SLOT* pSlot)
{
    static BYTE s_bRegionLogged = 0;    // 0xD6A97C
    if (!pSlot)
        return 0;
    GetSingleton_CMap();
    CRegion* pRegion = (CRegion*)CMap::FindRegion(const_cast<DWORD*>(pdwWorldLayer),
                                                m_pRef->RegionDBID);
    if (!pRegion)
    {
        if (!s_bRegionLogged)
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Nest Region is invalid!!! NestID[%d] NestRegionID[%d]",
                      m_pRef->NestID, m_pRef->RegionDBID);
            s_bRegionLogged = 1;
        }
        return 0;
    }
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = m_pRef->RegionDBID;
    place.w0A = 0;                      // not written by the original
    place.x = m_pRef->LocalPosX;
    place.y = m_pRef->LocalPosY;
    place.z = m_pRef->LocalPosZ;
    return pRegion->GetLayerPCCountAt(*pdwWorldLayer, place);
}
