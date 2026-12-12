#include "SR_GameServer/AIHive.h"

#include <stdlib.h>
#include <utility>

#include "BSLib/BSDebug.h"
#include "BSNet/NetEngineLog.h"
#include "ServerCommon/ReferenceData.h"         // RefHiveRow, RefNestRow
#include "SR_GameServer/AINest.h"
#include "SR_GameServer/GameExtern.h"              // GetSingleton_D6A9B4
#include "SR_GameServer/GameServerExtern.h"        // GetSingleton_CGameReferenceData, GetSingleton_CMap
#include "SR_GameServer/GameWorldExtern.h"         // GameWorld_FindRegion
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GPackageItem.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/AINavDataManager.h"
#include "SR_GameServer/AISquadManager.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/Region.h"

// AIHive.cpp: AI::CAIHive (0x55E440 .. 0x55F190): the nests of a _RefHive row in a game world and
// their spawn passes.


namespace
{

// One monster more in a hive slot (asserted at the limit).
inline void HiveSlot_IncSpawned(AI::AI_HIVE_SLOT* pSlot)
{
    if (pSlot->dwSpawned == 0xFFFFFFFF)
        BSAssertFail();
    if (pSlot->dwSpawned != 0xFFFFFFFF)
        ++pSlot->dwSpawned;
}

} // namespace

AI::CAIHive::CAIHive()
{
    m_dwMaxCount = 0;
    m_bOverwriteMax = 0;
    m_dwIndex = 0;
    m_pRef = NULL;
}

AI::CAIHive::~CAIHive()
{
    Release();
}

int AI::CAIHive::Init(const RefHiveRow* pRef, WORD wWorldID, DWORD dwIndex)
{
    if (!pRef)
    {
        BSAssertFail();
        Release();
        return 0;
    }
    if (!SetRef(pRef))
        return 0;
    m_dwIndex = dwIndex;
    m_dwMaxCount = 0;
    // The row's nest vector holds NestIDs (the keys of the reference nest map +244).
    DWORD dwNestIndex = 0;
    for (std::vector<DWORD>::const_iterator it = pRef->vecNest.begin();
         it != pRef->vecNest.end(); ++it)
    {
        DWORD dwNestID = *it;
        CReferenceData::RefNestMap& mapNest =
            GetSingleton_CGameReferenceData()->m_mapNest;
        CReferenceData::RefNestMap::iterator itNest = mapNest.find(dwNestID);
        const RefNestRow* pNestRef = itNest == mapNest.end() ? NULL : itNest->second;
        if (!pNestRef || pNestRef->HiveID != m_pRef->HiveID)
            BSAssertFail();
        if (!CreateNest(pNestRef, wWorldID, dwNestIndex))
        {
            m_dwMaxCount += pNestRef->MaxTotalCount;
            ++dwNestIndex;
        }
    }
    if (m_pRef->KeepMonsterCountType == 1)
    {
        m_dwMaxCount = (DWORD)(__int64)((double)m_dwMaxCount / m_pRef->MonsterCountPerPC);
    }
    if (!m_mapNest.size())
        return 0;
    m_vecNest.reserve(m_mapNest.size());
    for (std::map<DWORD, CNest*>::iterator it = m_mapNest.begin(); it != m_mapNest.end(); ++it)
        m_vecNest.push_back(it->second);
    m_apfnStep[0] = &CAIHive::SpawnNests;
    m_apfnStep[1] = &CAIHive::SpawnNestsOverwrite;
    if (m_pRef->OverwriteMaxTotalCount)
        m_bOverwriteMax = 1;
    return 1;
}

BYTE AI::CAIHive::SetRef(const RefHiveRow* pRef)
{
    m_pRef = pRef;
    BYTE byType = pRef->KeepMonsterCountType;
    if (byType == 1 && 0.0 == pRef->MonsterCountPerPC)
        return FALSE;
    if (byType >= 2)
        BSAssertFail();
    if (m_pRef->KeepMonsterCountType >= 2)
        return FALSE;
    if (m_pRef->SpawnSpeed > m_pRef->MaxIncrease)
        BSAssertFail();
    // The shared reference row is changed.
    RefHiveRow* pRow = const_cast<RefHiveRow*>(m_pRef);
    if (pRow->SpawnSpeed > pRow->MaxIncrease)
        pRow->SpawnSpeed = pRow->MaxIncrease;
    return TRUE;
}

int AI::CAIHive::CreateNest(const RefNestRow* pNestRef, WORD wWorldID, DWORD dwIndex)
{
    if (!pNestRef)
    {
        BSAssertFail();
        return 1;
    }
    CNest* pNest = new CNest;
    CWorldMap* pWorldMap = GetSingleton_CMap()->FindWorldMap(wWorldID);
    const BYTE* pRegion = GameWorld_FindRegion(pWorldMap, pNestRef->RegionDBID);
    if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
    {
        if (pNest)
            delete pNest;
        return 2;
    }
    if (pNest->Init(this, pNestRef, dwIndex) != 1)
    {
        delete pNest;
        return 3;
    }
    if (!pNest->m_pRef)
        BSAssertFail();
    m_mapNest.insert(std::make_pair(pNest->m_pRef->NestID, pNest));
    return 0;
}

void AI::CAIHive::Release()
{
    ReleaseNests();
    m_pRef = NULL;
}

void AI::CAIHive::ReleaseNests()
{
    for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
    {
        CNest* pNest = *it;
        pNest->Slot03();
        delete pNest;
    }
    m_mapNest.clear();
    m_vecNest.clear();
}

void AI::CAIHive::Update(AI_HIVE_SLOT* pSlot, WORD wWorldID, WORD wInstanceID)
{
    if (g_dwAITick - pSlot->dwLastStep < 1000)
    {
        if (m_mapNest.size())
        {
            for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end();
                 ++it)
            {
                if (!*it)
                    BSAssertFail();
                (*it)->Slot02();
            }
        }
        return;
    }
    if (m_bOverwriteMax >= 2)
        BSAssertFail();
    (this->*m_apfnStep[m_bOverwriteMax])(wWorldID, wInstanceID, pSlot);
}

DWORD AI::CAIHive::GetNestMaxTotalCount()
{
    DWORD dwTotal = 0;
    for (std::map<DWORD, CNest*>::iterator it = m_mapNest.begin(); it != m_mapNest.end(); ++it)
        dwTotal += it->second->m_pRef->MaxTotalCount;
    return dwTotal;
}

BOOL AI::CAIHive::Start(WORD wWorldID)
{
    for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
    {
        if (!(*it)->Start(wWorldID))
            return FALSE;
    }
    return TRUE;
}

int AI::CAIHive::SpawnNests(WORD wWorldID, WORD wInstanceID, AI_HIVE_SLOT* pSlot)
{
    pSlot->dwLastStep = g_dwAITick;
    for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
    {
        CNest* pNest = *it;
        AI_NEST_SLOT& nest = pSlot->vecNest.at(pNest->m_dwIndex);
        if (!nest.bNoRespawnType)
            continue;
        if (!nest.dwRespawn && (int)nest.dwMaxTotalCount <= 0)
            continue;
        if (g_dwAITick < nest.dwLastTime + nest.dwDelay)
            continue;
        if (nest.dwCount >= pNest->m_pRef->MaxTotalCount)
            continue;
        DWORD dwGameID = pNest->Spawn(wWorldID, wInstanceID, &nest);
        if (!dwGameID)
            continue;
        HiveSlot_IncSpawned(pSlot);
        if (nest.dwRespawn)
            continue;
        // A nest without respawn: a monster that is not of the special spawn table uses up one
        // of its count.
        CGObjChar* pMonster = CGame::FindObjectByID(dwGameID);
        if (pMonster && pMonster->IsMonster() == 1)
        {
            DWORD dwRefObjID = pMonster->GetRefObjID();
            if (!GetSingleton_D6A9B4()->HasRefObj(dwRefObjID))
                --nest.dwMaxTotalCount;
        }
    }
    return 0;
}

int AI::CAIHive::SpawnNestsOverwrite(WORD wWorldID, WORD wInstanceID, AI_HIVE_SLOT* pSlot)
{
    if (m_pRef->OverwriteMaxTotalCount <= pSlot->dwSpawned)
        return 0;
    CNest* pSpawnNest = pSlot->pSpawnNest;
    pSlot->dwLastStep = g_dwAITick;
    if (!pSpawnNest)
    {
        for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
        {
            CNest* pNest = *it;
            AI_NEST_SLOT& nest = pSlot->vecNest.at(pNest->m_dwIndex);
            if (g_dwAITick >= nest.dwLastTime + nest.dwDelay
                && nest.dwCount < pNest->m_pRef->MaxTotalCount)
            {
                if (pNest->Spawn(wWorldID, wInstanceID, &nest))
                    HiveSlot_IncSpawned(pSlot);
                if (m_pRef->OverwriteMaxTotalCount <= pSlot->dwSpawned)
                    return 0;
            }
        }
        return 0;
    }
    AI_NEST_SLOT& nest = pSlot->vecNest.at(pSpawnNest->m_dwIndex);
    if (g_dwAITick < nest.dwLastTime + nest.dwDelay
        || nest.dwCount >= pSpawnNest->m_pRef->MaxTotalCount
        || !pSpawnNest->Spawn(wWorldID, wInstanceID, &nest))
        return 0;
    HiveSlot_IncSpawned(pSlot);
    return 0;
}

BYTE AI::CAIHive::OnNestLeave(AI_HIVE_SLOT* pSlot)
{
    if (m_bOverwriteMax == 1 && pSlot->dwSpawned == m_pRef->OverwriteMaxTotalCount)
    {
        // The hive was full: every nest restarts; with a count of 1 a random one becomes the
        // spawn nest.
        DWORD dwCount = (DWORD)m_mapNest.size();
        DWORD dwPick = (DWORD)abs(rand()) % (dwCount + 1);
        // BUG(GS-1071): the pick of 0 .. count is clamped to count - 1; the last nest is
        // picked twice as often.
        if (dwPick >= dwCount - 1)
            dwPick = dwCount - 1;
        DWORD i = 0;
        for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end();
             ++it, ++i)
        {
            CNest* pNest = *it;
            AI_NEST_SLOT& nest = pSlot->vecNest.at(pNest->m_dwIndex);
            if (dwPick == i && m_pRef->OverwriteMaxTotalCount == 1)
            {
                pSlot->pSpawnNest = pNest;
                pNest->BindSlot(&nest);
            }
            pNest->RestartSlot(&nest);
        }
    }
    if (!pSlot->dwSpawned)
        BSAssertFail();
    if (pSlot->dwSpawned)
        --pSlot->dwSpawned;
    return 1;
}

AI::CNest* AI::CAIHive::GetSlotValue()
{
    DWORD dwCount = (DWORD)m_mapNest.size();
    if (!m_pRef || m_pRef->OverwriteMaxTotalCount != 1 || dwCount < 1)
        return NULL;
    if (dwCount == 1)
        return *m_vecNest.begin();
    int nPick = (int)((DWORD)abs(rand()) % dwCount);
    // BUG(GS-1070): a pick of 0 gives no spawn nest instead of the first one.
    if (nPick <= 0)
        return NULL;
    std::vector<CNest*>::iterator it = m_vecNest.begin();
    for (int i = 0; i != nPick; ++i)
        ++it;
    return *it;
}

AI::CNest* AI::CAIHive::FindNest(DWORD dwNestID)
{
    std::map<DWORD, CNest*>::iterator it = m_mapNest.find(dwNestID);
    if (it == m_mapNest.end())
        return NULL;
    return it->second;
}

int AI::CAIHive::OnSchedule(const WORD* pwWorldInstanceID, AI_HIVE_SLOT* pSlot)
{
    if (m_pRef->KeepMonsterCountType == 1)
    {
        DWORD dwPCCount = 0;
        for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
        {
            AI_NEST_SLOT& nest = pSlot->vecNest.at((*it)->m_dwIndex);
            dwPCCount += (*it)->GetPCCount((const DWORD*)pwWorldInstanceID, &nest);
        }
        UpdateSpawnRate(dwPCCount, pSlot);
    }
    return 1;
}

void AI::CAIHive::UpdateSpawnRate(DWORD dwPCCount, AI_HIVE_SLOT* pSlot)
{
    ++pSlot->dwPCSamples;
    pSlot->dwPCSum += dwPCCount;
    if (pSlot->dwPCSamples >= 2)
    {
        pSlot->adwPCHist[pSlot->dwPCHistIndex] = pSlot->dwPCSum >> 1;
        pSlot->dwPCHistIndex = (int)(pSlot->dwPCHistIndex + 1) % 2;
        pSlot->dwPCSum = 0;
        pSlot->dwPCAverage = (pSlot->adwPCHist[1] + pSlot->adwPCHist[0]) >> 1;
        pSlot->dwPCSamples = 0;
    }
    pSlot->dwPCCount = pSlot->dwPCAverage;
    // BUG(GS-1073): a hive whose nests have a MaxTotalCount of 0 divides by 0 here (the x87
    // integer indefinite in the original; undefined in C++).
    DWORD dwSteps = (int)((double)pSlot->dwPCAverage / (double)m_dwMaxCount);
    float fRate = (float)(m_pRef->SpawnSpeed * dwSteps);

    // CLAMP(fRate, 0, MaxIncrease) of the original file, line 572.
    if (0.0 > (double)m_pRef->MaxIncrease)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     0.0, (double)m_pRef->MaxIncrease,
                     "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\AIHive.cpp",
                     572);
        fRate = 0.0f;
        float fMax = (float)m_pRef->MaxIncrease;
        if (fMax <= fRate)
            fRate = fMax;
    }
    else if (0.0 > fRate)
    {
        fRate = 0.0f;
    }
    else
    {
        float fMax = (float)m_pRef->MaxIncrease;
        if (fMax <= fRate)
            fRate = fMax;
    }

    if (fRate != pSlot->fSpawnRate)
    {
        for (std::vector<CNest*>::iterator it = m_vecNest.begin(); it != m_vecNest.end(); ++it)
        {
            CNest* pNest = *it;
            pNest->SetSlotRate(&pSlot->vecNest.at(pNest->m_dwIndex), fRate);
        }
        pSlot->fSpawnRate = fRate;
    }
}
