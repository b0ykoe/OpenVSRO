#include "SR_GameServer/GSkillObject.h"
#include "SR_GameServer/skill/SkillGlobal.h"     // SKILLPTR_*

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/SkillData.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GObjPC.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjSiegeStruct.h"       // CGObjSiegeStruct::GetState
#include "SR_GameServer/WorldLayerObjContainer.h" // CMsgBlock::GetObjLayerPCs
#include "SR_GameServer/AITactics.h"              // AI::CTactics::m_aTarget

CChunkAllocatorST<CGSkillObject> g_SkillObjectPool(NULL, 0, 500, "CGSkillObject");

// The targets of the target block (+0x3C).
typedef std::vector<SKILLOBJ_TARGET> SkillTargetVector;

// The radius of the area as the original loads it (an unsigned DWORD).
inline double SKILL_AREA::GetRadius() const
{
    return (double)dwRadius;
}

// The distance between two objects (RegionID::GetOffset of pTarget seen from pObj).
float CGObj::GetDistance(CGObj* pTarget)
{
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &pTarget->m_WorldContext.m_vPos, &m_WorldContext.m_vPos,
                     &m_WorldContext.m_wRegionID, &pTarget->m_WorldContext.m_wRegionID);
    return vOffset.Length();
}

BOOL CGObj::IsRegionNear(CGObj* pTarget)
{
    return RegionID::IsNear(&m_WorldContext.m_wRegionID,
                         &pTarget->m_WorldContext.m_wRegionID);
}

std::vector<void*> g_vecSkillCells;

void SkillCells_Reserve()
{
    g_vecSkillCells.reserve(16);
}

// ---------------------------------------------------------------------------------------------
// CGSkillObject

CGSkillObject::CGSkillObject()
{
    m_byLifeState = 0;
    m_by171 = 0;
    ResetFields();
    m_pLifeState = &m_byLifeState;
}

CGSkillObject::~CGSkillObject()
{
}

void CGSkillObject::ResetFields()
{
    m_pAction = NULL;
    m_dwSkillID = 0;
    m_pSkill = NULL;
    m_dwLastUpdate = 0;
    m_dwPartyID = 0;
    m_byLifeState = 0;
    m_by171 = 0;
    m_dwLastFire = 0;
    m_dwCasterID = 0;
    m_byMode = 0;
}

void CGSkillObject::Reset()
{
    CGObj::Reset();
    ResetFields();
    m_Link.Link();
}

void CGSkillObject::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(g_SkillObjectPool, ppObj, "CGSkillObject");
}

// CGSkillObject::vf212 (0x48CCC0)
BOOL CGSkillObject::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                               DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObj::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    const SKILLOBJ_SPAWN* pSpawn = (const SKILLOBJ_SPAWN*)dwArg5;
    m_dwSkillID = pSpawn->dwSkillID;
    m_dwCreateTime = GetTickCount();

    // sub_46C1F0: find in the skill map +0x888, NULL for an unknown ID.
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator it = skills.find(m_dwSkillID);
    m_pSkill = it == skills.end() ? NULL : (RefSkill*)it->second;
    if (!m_pSkill)
        return FALSE;

    m_dwCasterID = GObj_Cast(pSpawn->pCaster)->m_dwGameID;
    if (m_pSkill->ParamValueAt(SKILLPTR_qest))
    {
        m_byMode = SKILLOBJ_MODE_TRAP;
    }
    else if (m_pSkill->IsHurting())
    {
        m_byMode = SKILLOBJ_MODE_ATTACK;
        m_pAction = Skill::sSkillActor::New();
        m_pAction->pTargetBlock2 = Skill::sSkillPreEngageData::New();
        m_pAction->pData2 = Skill::sSkillActorData::New();
    }
    else
    {
        m_byMode = SKILLOBJ_MODE_BUFF;
    }

    // The place of the caster twice (its WORD +0x0A is not copied in the original).
    GOBJ_PLACE place = *(GOBJ_PLACE*)&GObj_Cast(pSpawn->pCaster)->m_WorldContext.m_dw08;
    if (!EnterWorld(dwWorldLayer, place, place, 0.0f, 1))
        return FALSE;
    if (GObj_Cast(pSpawn->pCaster)->IsPC())
        m_dwPartyID = static_cast<CGObjPC*>(GObj_Cast(pSpawn->pCaster))->GetPartyID();
    return TRUE;
}

// CGSkillObject::vf214 (0x48CB90)
void CGSkillObject::Release()
{
    if (m_pAction)
    {
        Skill::sSkillActor::Delete(&m_pAction);
        m_pAction = NULL;
    }
    for (std::set<DWORD>::iterator it = m_setTarget.begin(); it != m_setTarget.end(); ++it)
    {
        CGObjChar* pTarget = CGame::FindObjectByID(*it);
        if (pTarget)
        {
            Skill::sSkillActor* pBuff = pTarget->m_SkillBlock.FindBuff(m_pSkill->GetID(), 0);
            if (pBuff)
                pBuff->End(1);
        }
    }
    m_setTarget.clear();
    m_byLifeState = 0;
    m_by171 = 0;
    m_Link.Unlink();
    CGObj::Release();
}

// CGSkillObject::vf294 (0x48CE60)
void CGSkillObject::WriteToStream(CByteStream* pStream, int nMode)
{
    m_pRecord->Write(pStream, nMode);
    pStream->Write<WORD>(0x54);
    pStream->Write<DWORD>(m_dwSkillID);
    WriteStateToStream(pStream, nMode);
}

// CGSkillObject::vf211 (0x48CEA0)
void CGSkillObject::Update(float fElapsed)
{
    CGObjChar* pCaster = CGame::FindObjectByID(m_dwCasterID);
    const DWORD* pdwDuration = pCaster ? m_pSkill->ParamValueAt(SKILLPTR_dura) : NULL;
    if (!pCaster || (pdwDuration && GetTickCount() - m_dwCreateTime > *pdwDuration) ||
        GObj_Cast(pCaster)->GetLifeState() == 2 || GObj_Cast(pCaster)->GetLifeState() == 3)
    {
        SetLifeState(3, 0xFF, 0.0f);
        return;
    }

    if ((GObj_Cast(pCaster)->IsSiegeStructType2() || GObj_Cast(pCaster)->IsSiegeStructType4()) &&
        ((CGObjSiegeStruct*)pCaster)->GetState() == 1)
    {
        // The caster cannot keep the object up: the buffs of the targets end.
        if (!m_setTarget.empty())
        {
            for (std::set<DWORD>::iterator it = m_setTarget.begin(); it != m_setTarget.end();
                 ++it)
            {
                CGObjChar* pTarget = CGame::FindObjectByID(*it);
                if (pTarget)
                {
                    Skill::sSkillActor* pBuff = pTarget->m_SkillBlock.FindBuff(m_pSkill->GetID(), 0);
                    if (pBuff)
                        pBuff->End(1);
                }
            }
            m_setTarget.clear();
        }
        return;
    }

    if (GetTickCount() - m_dwLastUpdate < 300)
        return;
    m_dwLastUpdate = GetTickCount();

    if (m_byMode == SKILLOBJ_MODE_BUFF)
    {
        // The targets that left the radius lose the buff; the ones without it are dropped.
        std::set<DWORD>::iterator it = m_setTarget.begin();
        while (it != m_setTarget.end())
        {
            CGObjChar* pTarget = CGame::FindObjectByID(*it);
            if (pTarget && GObj_Cast(pTarget)->IsChar())
            {
                // BUG(GS-410): a target whose region is not next to the object's counts as in
                // range, so it keeps the buff however far away it is.
                bool bOut = false;
                if (IsRegionNear(GObj_Cast(pTarget)))
                {
                    double fDistance = GetDistance(GObj_Cast(pTarget));
                    bOut = GetArea()->GetRadius() < fDistance;
                }
                Skill::sSkillActor* pBuff = pTarget->m_SkillBlock.FindBuff(m_pSkill->GetID(), 0);
                if (bOut)
                {
                    if (pBuff)
                        pBuff->End(1);
                }
                else if (pBuff)
                {
                    ++it;
                    continue;
                }
            }
            m_setTarget.erase(it++);
        }
    }

    SkillCells_Reserve();
    double fRadius = GetArea()->GetRadius();
    CMap::CollectCells(&g_vecSkillCells, (const GOBJ_PLACE*)&m_WorldContext.m_dw08,
                     (const DWORD*)&m_WorldContext.m_wWorldID, (float)fRadius);

    // The party flag is cleared for good by the first object that is not in the caster's
    // relation the flags ask for (the original keeps it in one local for the whole search).
    BOOL bParty = (GetArea()->dwFlags & SKILL_AREA_PARTY) != 0;
    BOOL bContinue = TRUE;
    for (DWORD i = 0; i < g_vecSkillCells.size(); ++i)
    {
        void* pCell = g_vecSkillCells[i];
        if (!pCell)
            continue;
        if (!bContinue)
            break;

        LayerPCMap::iterator itChar;
        LayerObjMap::iterator itObj;
        DWORD dwChars;
        DWORD dwObjs;
        ((CMsgBlock*)pCell)->GetObjLayerPCs(this, &itChar, &dwChars);
        ((CMsgBlock*)pCell)->GetObjLayerObjs(this, &itObj, &dwObjs);

        for (DWORD n = 0; n < dwChars; ++n, ++itChar)
        {
            if (!bContinue)
                break;
            BOOL bRelA = FALSE;     // sub_5A1AD0
            BOOL bRelB = FALSE;     // sub_5A1B70
            BOOL bRelC = FALSE;     // sub_5A1BB0
            CGObjChar* pObj = (CGObjChar*)itChar->second;
            if (GObj_Cast(pObj)->GetLifeState() == 2)
                continue;

            const SKILL_AREA* pArea = GetArea();
            BOOL bApply = FALSE;
            if (pObj == pCaster && (pArea->dwFlags & SKILL_AREA_CASTER))
            {
                bApply = TRUE;
            }
            else if (bParty)
            {
                if (m_pSkill->IsHurting())
                {
                    bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pObj);
                    if (bRelA)
                    {
                        if (GetArea()->dwFlags & SKILL_AREA_08)
                            goto test_party;
                        bRelA = FALSE;
                        bParty = FALSE;
                    }
                }
                bRelB = pCaster->m_SkillBlock.IsPartyMember(pObj);
                if (bRelB && !(GetArea()->dwFlags & SKILL_AREA_04))
                {
                    bParty = FALSE;
                    bApply = bRelA || bRelC;
                }
                else
                {
            test_party:
                    bApply = bParty || bRelB || bRelA || bRelC;
                }
            }
            else
            {
                if ((pArea->dwFlags & SKILL_AREA_08) && m_pSkill->IsHurting())
                {
                    bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pObj);
                    if (bRelA)
                        bApply = TRUE;
                }
                if (!bApply)
                {
                    if (GetArea()->dwFlags & SKILL_AREA_04)
                        bRelB = pCaster->m_SkillBlock.IsPartyMember(pObj);
                    if (GetArea()->dwFlags & SKILL_AREA_20)
                        bRelC = pCaster->m_SkillBlock.IsOwnGuildSiegeObject(pObj);
                    bApply = bRelB || bRelA || bRelC;
                }
            }

            if (bApply && IsRegionNear(GObj_Cast(pObj)))
            {
                double fDistance = GetDistance(GObj_Cast(pObj));
                if (GetArea()->GetRadius() > fDistance)
                    bContinue = ApplyTo(pObj);
            }
        }

        if (!bContinue || !(GetArea()->dwFlags & SKILL_AREA_OBJECTS))
            continue;
        for (DWORD n = 0; n < dwObjs; ++n, ++itObj)
        {
            if (!bContinue)
                break;
            CGObj* pObj = itObj->second;
            if (!pObj->IsChar() || pObj->GetLifeState() == 2)
                continue;
            CGObjChar* pTarget = (CGObjChar*)itObj->second;
            BOOL bApply;
            bool bOut;
            if (m_pSkill->IsHurting() && pCaster->IsEnemy((INT_PTR)pTarget, 1))
            {
                // The original calls slot 10 of a caster that is no player and drops the result.
                if (!GObj_Cast(pCaster)->IsPC())
                    GObj_Cast(pCaster)->IsMonster();
                bApply = pCaster->CheckAttackable((INT_PTR)pTarget, 1, (INT_PTR)&bOut);
            }
            else if (m_pSkill->ParamValueAt(SKILLPTR_dtnt))
            {
                bApply = GObj_Cast(pTarget)->IsMonster();
            }
            else
            {
                continue;
            }
            if (bApply && IsRegionNear(GObj_Cast(pTarget)))
            {
                double fDistance = GetDistance(GObj_Cast(pTarget));
                if (GetArea()->GetRadius() > fDistance)
                    bContinue = ApplyTo(pTarget);
            }
        }
    }

    if (m_byMode == SKILLOBJ_MODE_ATTACK)
        FireAttack();
}

// sub_48D690
BOOL CGSkillObject::ApplyTo(CGObjChar* pTarget)
{
    switch (m_byMode)
    {
    case SKILLOBJ_MODE_TRAP:
        if (GObj_Cast(pTarget)->IsMonster())
        {
            for (int i = 0; i < 12; i += 4)
            {
                const DWORD* pTrap = m_pSkill->ParamValueAt(SKILLPTR_qest);
                DWORD dwRefObjID = *(const DWORD*)((const BYTE*)pTrap + i + 4);
                if (!dwRefObjID)
                    break;
                if (GObj_Cast(pTarget)->GetRefObjID() != dwRefObjID)
                    continue;
                // The trap monster's AI (its command source): the game ID of its target.
                const AI::CTactics* pTactics = static_cast<const AI::CTactics*>(pTarget->m_pCmdSource);
                if (!pTactics)
                    continue;
                DWORD dwOwner = pTactics->m_aTarget[0].dwID;
                if (dwOwner && dwOwner != m_dwCasterID)
                    continue;
                CGObjChar* pCaster = CGame::FindObjectByID(m_dwCasterID);
                if (!pCaster)
                    continue;
                GObj_Cast(pCaster)->RaiseEvent2(0x1D, m_dwGameID, pTarget);
                SetLifeState(3, 0xFF, 0.0f);
                return FALSE;
            }
        }
        break;

    case SKILLOBJ_MODE_ATTACK:
    {
        if (m_pSkill->ParamValueAt(SKILLPTR_efr1))
        {
            CGObjChar* pCaster = CGame::FindObjectByID(m_dwCasterID);
            if (pCaster)
                ((const SKILL_AREA*)m_pSkill->ParamValueAt(SKILLPTR_efr1))->CollectTargets(
                    pCaster, m_pAction->pTargetBlock2, m_pSkill, 0);
        }
        DWORD dwMax = GetArea()->dwMaxCount;
        SkillTargetVector& vec = m_pAction->pTargetBlock2->vecTargets;
        if (!dwMax || vec.size() < dwMax)
        {
            SKILLOBJ_TARGET target;
            target.dwGameID = GObj_Cast(pTarget)->m_dwGameID;
            target.by04 = 0;
            target.by05 = 100;
            vec.push_back(target);
        }
        break;
    }

    case SKILLOBJ_MODE_BUFF:
    {
        DWORD dwMax = GetArea()->dwMaxCount;
        if (dwMax && m_setTarget.size() >= dwMax)
            break;
        CGCharSkillBlock* pBlock = &pTarget->m_SkillBlock;
        if (pBlock->FindBuff(m_dwSkillID, 0) ||
            pBlock->HasOverlap((DWORD)m_pSkill->Action_Overlap))
        {
            break;
        }
        Skill::sSkillActor* pAction = Skill::sSkillActor::New();
        pAction->dwStage = 1;
        pAction->pTargetBlock = Skill::sSkillPreEngageData::New();
        pAction->pData = Skill::sSkillActorData::New();
        Skill::sSkillPreEngageData* pTargets = pAction->pTargetBlock;
        pTargets->byFlag = 0;
        pTargets->dwMainTargetID = 0;
        pTargets->dwTargetID = 0;
        pTargets->dwSkillID = m_pSkill->GetID();
        Skill::sSkillActorData* pParams = pAction->pData;
        pParams->pSkill = m_pSkill;
        pParams->dwHPCost = 0;
        pParams->dwMPCost = 0;
        pParams->byHwanCost = 0;
        pParams->byHolder = Skill::SKILL_HOLDER_TARGET;
        if (m_pSkill->ParamValueAt(SKILLPTR_heal))
        {
            pParams->pHeal = Skill::sHealData::New();
            pTarget->m_SkillBlock.ApplyHeal(m_pSkill, pTarget, pParams->pHeal);
        }
        ((CGCharSkillBlock*)pBlock)->AddAction(pAction);
        DWORD dwGameID = GObj_Cast(pTarget)->m_dwGameID;
        if (m_setTarget.find(dwGameID) != m_setTarget.end())
            BSAssertFail();
        m_setTarget.insert(GObj_Cast(pTarget)->m_dwGameID);
        break;
    }
    }
    return m_pSkill->ParamValueAt(SKILLPTR_trap) == 0;
}

// sub_48D9B0
void CGSkillObject::FireAttack()
{
    Skill::sSkillPreEngageData* pTargets = m_pAction->pTargetBlock2;
    SkillTargetVector& vec = pTargets->vecTargets;
    if (vec.empty())
        return;
    CGObjChar* pCaster = CGame::FindObjectByID(m_dwCasterID);
    if (pCaster)
    {
        const DWORD* pdwInterval = m_pSkill->ParamValueAt(SKILLPTR_puls);
        if (pdwInterval)
        {
            if (GetTickCount() - m_dwLastFire < *pdwInterval)
                goto clear;
            m_dwLastFire = GetTickCount();
        }
        pTargets->byFlag = 0;
        pTargets->dwTargetID = 0;
        pTargets->dwMainTargetID = 0;
        pTargets->dwSkillID = m_pSkill->GetID();
        Skill::sSkillActorData* pParams = m_pAction->pData2;
        pParams->pSkill = m_pSkill;
        pParams->dwHPCost = 0;
        pParams->dwMPCost = 0;
        pParams->byHwanCost = 0;
        pParams->HitTargets(pCaster, pTargets);
        pParams->ApplyHitResult(pCaster, pTargets);
        if (m_pSkill->ParamValueAt(SKILLPTR_trap))
        {
            pCaster->m_SkillBlock.SendObjectResult(m_dwGameID, pParams->pHitResult);
            SetLifeState(3, 0xFF, 0.0f);
        }
        else
        {
            pCaster->m_SkillBlock.SendSkillResult(pParams->pHitResult, m_pSkill);
        }
    }
clear:
    vec.erase(vec.begin(), vec.end());
}

const SKILL_AREA* CGSkillObject::GetArea() const
{
    return (const SKILL_AREA*)m_pSkill->ParamValueAt(SKILLPTR_efr3);
}
