#include "SR_GameServer/GameAI.h"

#include <math.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/ReferenceData.h"         // RefTacticsRow
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/GameExtern.h"              // GetSingleton_CGameAI
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"        // CGame::FindObjectByID
#include "SR_GameServer/GameWorldExtern.h"         // CGObj::GetPlace, g_pRegionManager
#include "SR_GameServer/GObjChar.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/AISquad.h"

// AISquad.cpp: AI::CSquad, the monsters that attack one target from the 8 places around it
// (0x55DB40 .. 0x55E3B0), and the place helpers of the squads.

AI::CSquad::CSquad()
{
    m_dw04 = 0;
    m_dwTargetID = 0;
    m_nPlaceCount = 0;
}

AI::CSquad::~CSquad()
{
}

BYTE AI::CSquad::Init(DWORD_PTR dwTargetID, CSquadManager* pManager)
{
    if (!CGame::FindObjectByID((DWORD)dwTargetID))
        return FALSE;
    m_pManager = pManager;
    m_nPlaceCount = 0;
    m_dwTargetID = (DWORD)dwTargetID;
    for (int i = 0; i < 8; ++i)
        m_apPlace[i] = NULL;
    return TRUE;
}

BYTE AI::CSquad::RemoveMember(CTactics* pTactics)
{
    DWORD dwID = pTactics->GetID();
    std::map<DWORD, CTactics*>::iterator it = m_mapMember.find(dwID);
    if (it == m_mapMember.end())
        return FALSE;
    m_mapMember.erase(it);
    DWORD dwSlot = pTactics->m_dwSquadSlot;
    if (dwSlot <= 7 && m_apPlace[dwSlot] == pTactics)
    {
        m_apPlace[dwSlot] = NULL;
        --m_nPlaceCount;
    }
    return TRUE;
}

BYTE AI::CSquad::Leave(CSquad** ppSquad, CTactics* pTactics)
{
    if (RemoveMember(pTactics) != 1)
    {
        BSAssertFail();
        *ppSquad = NULL;
        return FALSE;
    }
    if ((int)m_mapMember.size() <= 0)
    {
        if (!m_pManager)
            BSAssertFail();
        // The squad goes back to the pool first; its fields are cleared after that.
        m_pManager->ReleaseSquad(ppSquad);
        m_pManager = NULL;
        for (int i = 0; i < 8; ++i)
            m_apPlace[i] = NULL;
    }
    DWORD dwSlot = pTactics->m_dwSquadSlot;
    if (dwSlot < 8 && m_apPlace[dwSlot] == pTactics)
    {
        m_apPlace[dwSlot] = NULL;
        --m_nPlaceCount;
    }
    *ppSquad = NULL;
    return TRUE;
}

int AI::CSquad::FindFreePlace(int* pnTry, int nSlot, CTactics* pTactics)
{
    if (nSlot == -1)
    {
        BSAssertFail();
        return -1;
    }
    int nTry = ++*pnTry;
    int nNext = (nTry + nSlot) % 8;
    if (nNext < 0 || nNext >= 8)
    {
        BSAssertFail();
        return nSlot;
    }
    if (!m_apPlace[nNext])
        return nNext;
    int nPrev = (nSlot - nTry + 8) % 8;
    if (nPrev < 0 || nPrev >= 8)
    {
        BSAssertFail();
        return nSlot;
    }
    if (!m_apPlace[nPrev])
        return nPrev;
    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTargetID);
    if (!pTarget)
    {
        BSAssertFail();
        return -1;
    }
    // Both distances are computed and dropped.
    CGObjChar* pHolder = m_apPlace[nPrev]->m_pOwner;
    if (pHolder->IsMoving() == 1)
    {
        m_apPlace[nPrev]->m_pOwner->GetPlaceDistance(pTarget);
        pTactics->m_pOwner->GetPlaceDistance(pTarget);
    }
    return -1;
}

int AI::CSquad::TakePlace(CTactics* pTactics)
{
    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTargetID);
    if (!pTarget)
    {
        if (pTactics)
        {
            const RefTacticsRow* pRef = pTactics->m_pRef;
            DWORD dwObjID = pRef->dw04;
            DWORD dwTacticsID = pRef->TacticsID;
            DWORD dwOwnerGID = pTactics->m_pOwner ? pTactics->m_pOwner->m_dwGameID : 0;
            LogPrintf(0x2000001,
                      "Why not exist SquadTargetCharID!! SquadTargetCharID : %d, "
                      "TacticsOwnerGID : %d, TacticsID : %d, TacticsObjID : %d",
                      m_dwTargetID, dwOwnerGID, dwTacticsID, dwObjID);
        }
        BSAssertFail();
        return -1;
    }
    GOBJ_PLACE ownerPlace = pTactics->m_pOwner->GetPlace();
    GOBJ_PLACE targetPlace = pTarget->GetPlace();
    if (!RegionID::IsNear(&ownerPlace.wRegionID, &targetPlace.wRegionID))
        return -1;
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &ownerPlace.pos, &targetPlace.pos, &ownerPlace.wRegionID,
                       &targetPlace.wRegionID);
    int nSlot = AI_GetDirectionSlot(&vOffset);
    // A full squad hands out the slot without taking the place.
    if (m_nPlaceCount < 8)
    {
        if (m_apPlace[nSlot])
        {
            int nTry = 0;
            int nFree;
            do
            {
                nFree = FindFreePlace(&nTry, nSlot, pTactics);
            }
            while (nFree == -1);
            if (nFree < 0 || nFree >= 8)
                BSAssertFail();
            if (!m_apPlace[nFree])
                ++m_nPlaceCount;
            m_apPlace[nFree] = pTactics;
            pTactics->m_dwSquadSlot = nFree;
            return nFree;
        }
        ++m_nPlaceCount;
        m_apPlace[nSlot] = pTactics;
    }
    pTactics->m_dwSquadSlot = nSlot;
    return nSlot;
}

BYTE AI::CSquadManager::ReleaseSquad(CSquad** ppSquad)
{
    DWORD dwTargetID = (*ppSquad)->m_dwTargetID;
    std::map<DWORD, CSquad*>::iterator it = m_mapSquad.find(dwTargetID);
    if (it == m_mapSquad.end())
    {
        BSAssertFail();
        return FALSE;
    }
    m_SquadAlloc.Free(it->second);
    m_mapSquad.erase(it);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// The place helpers

int AI_GetDirectionSlot(const Vector3* pvOffset)
{
    Vector3 vReversed;
    vReversed.x = (float)(pvOffset->x * -1.0);
    vReversed.z = (float)(-1.0 * pvOffset->z);
    vReversed.y = 0.0f;
    Vector3 vAxis;
    vAxis.x = 1.0f;
    vAxis.y = 0.0f;
    vAxis.z = 0.0f;
    float fDegree = (float)(Vector3::Angle(&vAxis, &vReversed) * 57.295780181884766);
    // BUG(GS-1050): the 0 .. 180 degrees are divided by 180, not by the 22.5 / 45 of a slot:
    // the slot is 0 (1 only at exactly 180 degrees).
    int nSlot = (int)(fDegree / 180.0);
    if (nSlot < 0 || nSlot >= 8)
        BSAssertFail();
    if (nSlot < 0)
        return 0;
    return nSlot < 7 ? nSlot : 7;
}

void AI::CTactics::GetSquadPlace(int nSlot, GOBJ_PLACE* pPlace, CGObjChar* pTarget)
{
    if (nSlot < 0)
    {
        *pPlace = pTarget->GetPlace();
        return;
    }
    float fRadius = (float)(Slot25() * 0.800000011920929);
    *pPlace = pTarget->GetPlace();
    const Vector3* pvDir = &GetSingleton_CGameAI()->m_pSquadManager->m_avPlaceDir[nSlot];
    Vector3 vStep;
    vStep.x = pvDir->x * fRadius;
    vStep.y = pvDir->y * fRadius;
    vStep.z = fRadius * pvDir->z;
    const Vector3* pvTarget = &pTarget->GetPlace().pos;
    float fX = pvTarget->x + vStep.x;
    float fY = pvTarget->y + vStep.y;
    float fZ = pvTarget->z + vStep.z;
    pPlace->x = fX;
    pPlace->y = fY;
    pPlace->z = fZ;
    RegionID::Normalize(&pPlace->pos, &pPlace->wRegionID);

    // Towards the target in steps of 0.7 until the place is within the radius and valid (50
    // steps at most; then the place is used as it is).
    const WORD* pTargetRegion = &pTarget->GetPlace().wRegionID;
    DWORD dwTry = 0;
    for (;;)
    {
        BOOL bValid = g_pRegionManager->ResolveCell(pPlace, 0);
        Vector3 vOffset;
        RegionID::GetOffset(&vOffset, pvTarget, &pPlace->pos, &pPlace->wRegionID, pTargetRegion);
        float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                      + vOffset.z * vOffset.z;
        if (!(sqrt((double)fSquare) > (double)fRadius) && bValid)
            break;
        vOffset.Normalize();
        float fStepX = (float)(vOffset.x * 0.699999988079071);
        float fStepY = (float)(vOffset.y * 0.699999988079071);
        float fStepZ = (float)(0.699999988079071 * vOffset.z);
        pPlace->x = fStepX + pPlace->x;
        pPlace->y = pPlace->y + fStepY;
        pPlace->z = pPlace->z + fStepZ;
        RegionID::Normalize(&pPlace->pos, &pPlace->wRegionID);
        if (++dwTry >= 50)
            return;
    }

    // The place snaps to whole units, one unit towards the target where it had a fraction.
    Vector3 vLast;
    RegionID::GetOffset(&vLast, pvTarget, &pPlace->pos, &pPlace->wRegionID, pTargetRegion);
    float fFloorZ = (float)floor((double)pPlace->z);
    float fFracZ = pPlace->z - fFloorZ;
    float fFloorX = (float)floor((double)pPlace->x);
    float fFracX = pPlace->x - fFloorX;
    fFracX = (float)fabs(fFracX);
    const float fEpsilon = 0.0099999998f;
    float fAdjustX;
    if (fEpsilon < fFracX)
        fAdjustX = (fEpsilon < vLast.x) ? 1.0f : -1.0f;
    else
        fAdjustX = 0.0f;
    float fAdjustZ;
    float fAbsFracZ = (float)fabs(fFracZ);
    if (fAbsFracZ > fEpsilon)
        fAdjustZ = (fEpsilon < vLast.z) ? 1.0f : -1.0f;
    else
        fAdjustZ = 0.0f;
    pPlace->x = fFloorX + fAdjustX;
    pPlace->z = fFloorZ + fAdjustZ;
}
