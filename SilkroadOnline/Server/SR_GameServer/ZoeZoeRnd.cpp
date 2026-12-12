#include "SR_GameServer/ZoeZoeRnd.h"

#include <stdlib.h>

#include <algorithm>
#include <math.h>
#include <string.h>
#include <strsafe.h>
#include <list>
#include <map>
#include <vector>
#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"         // CDBObjectList_DetachAndClear
#include "SR_GameServer/AITactics.h"               // AI::CTactics (m_pOwner)
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"              // CGObjPC::GetGuildID
#include "SR_GameServer/AsyncQuery_SkillManager.h"
#include "SR_GameServer/InstanceItem.h"             // GameDBJob_Post, CGObjPC::GetRecord
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/FleaMarket.h"              // CGObj::SendToRegion
#include "SR_GameServer/FMarketManager.h"
#include "SR_GameServer/Formulae.h"                // g_pFormulae
#include "SR_GameServer/GCharAutoCommandActor.h"   // CGObjChar::GetWeaponTypeID
#include "SR_GameServer/GameAI.h"                  // CGameAI::m_pSquadManager, AI::CSquad
#include "SR_GameServer/GameExtern.h"              // GetSingleton_CGameAI, ShardDB_GetConnAt
#include "EngineCommon/EngineMath.h"                // RegionID::GetOffset, Vector3::Length
#include "SR_GameServer/GameServerExtern.h"        // CGame::FindObjectByID
#include "SR_GameServer/GameWorldExtern.h"         // CGObjPC::Disconnect
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GItemExpendable.h"         // CGObjPC::RegisterTimedJob
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjExtern.h"              // CReferenceData::GetLevelData
#include "SR_GameServer/GObjPC.h"                  // CGObjPC::GetParty
#include "SR_GameServer/GObjPCState.h"             // CGObjPC::UpdateExpRates
#include "SR_GameServer/GObjSiegeObject.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GSkillObject.h"
#include "SR_GameServer/GStorageOPPool.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/SkillData.h"
#include "SR_GameServer/skill/SkillGlobal.h"
#include <string>
#include "SR_GameServer/AINest.h"                  // RefTypeID_IsMobTID4_4
#include "SR_GameServer/EventHandlers.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"              // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GObjMob.h"                 // CGObjMob::SetSummoned
#include "SR_GameServer/GObjPC_Calls.h"            // CGObjPC::CheckSiegeWeaponAuthority
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/MsgBlockTerrain.h"                // CMsgBlock::GetObjLayerObjs
#include "SR_GameServer/GObjRelationMgr.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/TradeMgr.h"                // trs_wait_response::Post
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjMoverByCmd.h"
#include "SR_GameServer/GObjMoverByDest.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/GPackageItem.h"
#include <set>
#include "ServerCommon/RefDataDrop.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjPCTokenMap.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "NavMesh_new/RegionID.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/AISquad.h"
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef

// GCharSkillBlock.cpp: the leaf functions of the skill block of a character (GCharSkillBlock.h
// lists the members they use).

// SkillArea.cpp: the target collections of the area kinds 1 (around the caster, sub_58A020) and
// 2 (around the target, sub_58A7C0) of the table 0xC63F64 (sub_58CB70 calls kind n). Both walk
// the region cells within 300 of the centre: the characters (the caster with area flag 1, the
// others by the relation flags 2 / 4 / 8) and with flag 0x10 the other characters of the cells,
// within the area radius plus both BC radii of the centre. Every hit lowers the share of the next
// one by the area's percent (+0x10); the search ends at the area's maximum count (+0x0C).
// Kinds 3 / 4 (sub_58B160 / sub_58B870) are the same search with a line instead of the
// distance; kinds 6 / 7 (sub_58C170 / sub_58CA60) and the dispatcher sub_58CB70 follow.

// SkillData.cpp: the New / Delete helpers of the skill data pools, the slot index of an abnormal
// status and the first fill of a target block (skill\SkillData.cpp of the original tree).

// SkillAttack.cpp: the attack of a skill and the abnormal states of its hits.

namespace
{

typedef CGCharSkillBlock::ActionList SkillBlockList;

typedef std::map<DWORD, Skill::sSkillMastery*> MasteryMap;

typedef std::map<CGItem*, DWORD> SkillItemMap;     // the mapped type is not known yet

// ---------------------------------------------------------------------------------------------
// CGCharSkillBlock (chunk 6)


typedef std::vector<DWORD> SkillIDVector;

typedef std::vector<Skill::sSkillMastery*> MasteryVector;

inline const RefSkill* Row(const RefSkill* pSkill)
{
    return pSkill;
}

// The predicate of the sort of sub_5A1890 (inlined into its std::sort, sub_5A8470).
struct MasteryLevelGreater
{
    bool operator()(const Skill::sSkillMastery* pLeft, const Skill::sSkillMastery* pRight) const
    {
        return pLeft->GetLevel() > pRight->GetLevel();
    }
};

// ---------------------------------------------------------------------------------------------
// Chunk 7c: the buffs of a hit character that answer the hit.


typedef std::list<Skill::sTargetHitResult*> SkillHitList;


// The roll kinds (top byte of the flags of CGCharSkillBlock::Roll).
const DWORD SKILL_ROLL_DAMAGE_RETURN    = 70 << 24;     // 'dmgr'

const DWORD SKILL_ROLL_BUFF_BREAK       = 75 << 24;     // the buffs +0x2D4 ('skc')

// The radius of 'lkdd' around the block's character (X / Z).
const double SKILL_PARTY_SPLIT_RANGE    = 1000.0;

// 'dgmp': one point of damage is 1.5 MP.
const double SKILL_DAMAGE_TO_MP_RATE    = 1.5;

inline GOBJ_PLACE* Obj_Place(CGObj* pObj)
{
    return &pObj->GetPlace();
}

inline GOBJ_PLACE* Char_Place(CGObjChar* pChar)
{
    return Obj_Place(GObj_Cast(pChar));
}

// The distance from pFrom to pTo as the binary computes it for 'dmgr' / 'bldr': Vector3::Length of
// RegionID::GetOffset, the places +0x84 / +0x88 read directly.
float Char_Distance(CGObjChar* pTo, CGObjChar* pFrom)
{
    GOBJ_PLACE* pToPlace = Char_Place(pTo);
    GOBJ_PLACE* pFromPlace = Char_Place(pFrom);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &pToPlace->pos, &pFromPlace->pos, &pFromPlace->wRegionID,
                     &pToPlace->wRegionID);
    return vOffset.Length();
}

// A damage return block of a hit: the attacking skill, who takes the damage, who passes it on.
Skill::sDamageReturnData* NewDamageReturn(const RefSkill* pSkill, DWORD dwTargetID,
                                          DWORD dwSourceID)
{
    Skill::sDamageReturnData* pData = Skill::sDamageReturnData::New();
    pData->dwSkillID = pSkill->GetID();
    pData->dwTargetID = dwTargetID;
    pData->dwSourceID = dwSourceID;
    return pData;
}

// One amount more for a damage return block.
inline void AddReturnedDamage(Skill::sDamageReturnData* pData, DWORD dwDamage)
{
    pData->dwDamage += dwDamage;
    pData->listDamage.push_back(dwDamage);
}

// 'dmgr' / 'bldr': [2] / [1] percent of the magical / physical damage go back to the attacker
// (the damage of the hit stays as it is). The conversions are the binary's 64-bit truncations.
void ReturnDamage(Skill::sTargetHitResult* pHit, Skill::sSingleHitResult* pSingle,
                  const DWORD* pValue, CGObjChar* pAttacker, const RefSkill* pSkill,
                  CGObjChar* pOwner)
{
    int nMag = (int)(__int64)((double)pValue[2] / 100.0 * (double)pSingle->dwMagDamage);
    int nPhy = (int)(__int64)((double)pValue[1] / 100.0 * (double)pSingle->dwPhyDamage);
    DWORD dwReturn = (DWORD)(nPhy + nMag);
    if (!dwReturn)
        return;
    if (!pHit->pDamageReturn)
    {
        pHit->pDamageReturn = NewDamageReturn(pSkill, GObj_Cast(pAttacker)->m_dwGameID,
                                              GObj_Cast(pOwner)->m_dwGameID);
    }
    AddReturnedDamage(pHit->pDamageReturn, dwReturn);
}

// ---------------------------------------------------------------------------------------------
// Chunk 8


// sub_404CA0 (asserts) + sub_46C1F0 on the skill map +0x888 of the reference data: NULL for an
// unknown ID.
const RefSkill* FindRefSkill(DWORD dwSkillID)
{
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator it = skills.find(dwSkillID);
    return it == skills.end() ? NULL : it->second;
}

// The resistances of sub_59DF20 by their mask bit (0x1000 and 0x800000 have none).
const DWORD s_adwStatusResistMask[17] =
{
    0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x2000, 0x4000, 0x8000, 0x10000, 0x20000, 0x40000,
    0x80000, 0x100000, 0x200000, 0x400000, 0x1000000,
};

// sub_59E220 / sub_59E300 / sub_59E370 / sub_59E3E0: only an action with a target block (+0x14)
// and a parameter block (+0x18) is listed.
inline void PushAction(CGCharSkillBlock::ActionList& list, Skill::sSkillActor* pAction)
{
    if (pAction->pTargetBlock && pAction->pData)
        list.push_back(pAction);
}


// The fields of a parameter block UseSkill's buff action gets.
inline void InitBuffParams(Skill::sSkillActorData* pParams, const RefSkill* pSkill)
{
    pParams->dwHPCost = 0;
    pParams->dwMPCost = 0;
    pParams->byHwanCost = 0;
    pParams->pSkill = pSkill;
    pParams->byResultFlags = 0;
}

// The 'reqi' test of sub_59F0E0 (inlined there): the HasRequiredItems walk of SkillEngage.cpp,
// but kind 14 needs a valid avatar item in avatar slot 4. The slots 399 / 400 are called on any
// character (CGObjPC's slots).
BOOL HasEquippedRequiredItems(CGObjChar* pChar, const RefSkill* pSkill)
{
    BOOL bMatched = FALSE;
    int nMatchCount = 0;
    WORD wSlot7;
    WORD wWeapon;
    pChar->GetSlot7TypeID(&wSlot7);
    pChar->GetWeaponTypeID(&wWeapon);
    const DWORD* const* ppReqi = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_reqi);
    int i = 0;
    for (; i < 5; ++i)
    {
        const DWORD* pReq = ppReqi[i];
        if (!pReq || bMatched)
            break;
        switch (pReq[0])
        {
        case 1:
        case 2:
        case 3:
        case 9:
        case 10:
        case 11:
            if (pReq[1])
            {
                WORD wArmor;
                pChar->GetArmorTypeID((int)pReq[1], &wArmor);
                if ((DWORD)(wArmor >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf400(pReq[1]))
                    bMatched = TRUE;
            }
            else
            {
                for (int n = 1; n <= 6; ++n)
                {
                    WORD wArmor;
                    pChar->GetArmorTypeID(n, &wArmor);
                    if (pReq[0] != (DWORD)((wArmor >> 7) & 0x0F))
                    {
                        bMatched = FALSE;
                        break;
                    }
                    if (((CGObjPC*)pChar)->vf400(n))
                        bMatched = TRUE;
                }
            }
            break;
        case 4:
            if ((DWORD)(wSlot7 >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf399())
                bMatched = TRUE;
            break;
        case 6:
            if ((DWORD)(wWeapon >> 11) == pReq[1] && pChar->vf372())
                bMatched = TRUE;
            break;
        case 14:
            if (pReq[1] == 1)
            {
                CGItem* pItem = pChar->GetAvatarInventoryItem(4);
                if (pItem && pItem->IsAvatarPeriodValid())
                    bMatched = TRUE;
            }
            break;
        default:
            break;
        }
        if (pSkill->ParamValueAt(SKILLPTR_reqn))
        {
            if (!bMatched)
                return FALSE;
            bMatched = FALSE;
            ++nMatchCount;
        }
    }
    // BUG(GS-1354): as in HasRequiredItems, five matched 'reqn' slots end with i 5 and the
    // flag cleared.
    if (i < 5 && nMatchCount && nMatchCount == i)
        return TRUE;
    return bMatched;
}

// ---------------------------------------------------------------------------------------------
// Chunk 10: the life cycle of the block and its per-tick update


// sub_5A29E0 / sub_5A2B20 / sub_5A2BE0 (the list in edi; Release) and sub_597990 on the list
// +0x28C: every element back to its pool, then the list is emptied.
template <class T>
void DeleteAllAndClear(std::list<T*>& list, void (*pfnDelete)(T**))
{
    for (typename std::list<T*>::iterator it = list.begin(); it != list.end(); ++it)
        pfnDelete(&*it);
    list.clear();
}

// The buffs WriteToStream counts: timed (Param1 3), active (state 2) and not the target side
// (actor BYTE +0x20 1) of a 'lnks' buff.
inline BOOL IsStreamedBuff(Skill::sSkillActor* pAction)
{
    Skill::sSkillActorData* pParams = pAction->pData;
    const RefSkill* pSkill = pParams->pSkill;
    return Row(pSkill)->Param[0] == 3 && pAction->dwStage == 2
        && (!pSkill->ParamValueAt(SKILLPTR_lnks) || pParams->byHolder != Skill::SKILL_HOLDER_CASTER);
}

// The mask (+0) and level (+4) of a 'hide' / 'dtt' / 'dttp' parameter: the other one sees
// through the hide when they share a bit and its level is not lower.
inline BOOL BeatsHide(const DWORD* pDetect, const DWORD* pHide)
{
    return (pDetect[0] & pHide[0]) != 0 && pDetect[1] >= pHide[1];
}

// The skill of an action slot of IsIncompatibleWith when it has the parameter at nOffset; NULL
// (asserted) otherwise.
const RefSkill* SlotSkillWith(Skill::sSkillActor* pAction, int nOffset)
{
    Skill::sSkillActorData* pParams = pAction->pData;
    if (pParams)
    {
        const RefSkill* pSkill = pParams->pSkill;
        if (pSkill && pSkill->ParamValueAt(nOffset))
            return pSkill;
    }
    BSAssertFail();
    return NULL;
}

// sub_59C4E0's error: 0xB0A2 {2, error} to the peer of the owner.
void SendMasteryError(CGObj* pOwner, WORD wError)
{
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB0A2);
    BYTE byTwo = 2;
    pMsg->WriteBytes(&byTwo, 1);
    pMsg->WriteBytes(&wError, 2);
    pOwner->SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// Chunk 43


// 0xC8262C + 4 * country: the fortress weapon skill of the country (0 Chinese, 1 European; the
// binary indexes the two globals, nothing else is ever passed).
inline DWORD FortressWeaponSkillID(BYTE byCountry)
{
    return byCountry ? g_dwEuFortressWeaponSkillID : g_dwChFortressWeaponSkillID;
}


inline const RefSkill* NextLevelSkill(const RefSkill* pSkill)
{
    return pSkill->m_pNextLevel;
}

typedef std::vector<SKILLOBJ_TARGET> SkillTargetVector;

inline GOBJ_PLACE* PlaceOf(CGObj* pObj)
{
    return &pObj->GetPlace();
}

// The distance of pObj to the centre, as the original computes it (float).
float AreaDistance(CGObj* pObj, CGObj* pCenter)
{
    Vector3 vTo = { PlaceOf(pObj)->x, PlaceOf(pObj)->y, PlaceOf(pObj)->z };
    Vector3 vFrom = { PlaceOf(pCenter)->x, PlaceOf(pCenter)->y, PlaceOf(pCenter)->z };
    WORD wObjRegion;
    WORD wCenterRegion;
    const WORD* pObjRegion = pObj->GetRegionID(&wObjRegion);
    const WORD* pCenterRegion = pCenter->GetRegionID(&wCenterRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pCenterRegion, pObjRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    return (float)sqrt(fSquare);
}

// The entry of a hit; the share of the next one (fistp, truncated) goes back into *pbyShare.
void AddTarget(SkillTargetVector& vec, CGObj* pObj, BYTE byFlag, BYTE* pbyShare,
               const SKILL_AREA* pArea)
{
    SKILLOBJ_TARGET target;
    target.dwGameID = pObj->m_dwGameID;
    target.by04 = byFlag;
    target.by05 = *pbyShare;
    DWORD dwShare = (100 - pArea->dw10) * *pbyShare;
    *pbyShare = (BYTE)(int)((double)dwShare / 100.0);
    vec.push_back(target);
}

// The range test of kinds 1 / 2: within the area radius plus both BC radii of the centre.
struct AreaDistanceRange
{
    AreaDistanceRange(CGObjChar* pCaster, const SKILL_AREA* pArea, CGObj* pCenterObj)
        : pCenter(pCenterObj), dwRadius(pCaster->GetBCRadius() + pArea->dwRadius)
    {
    }
    BOOL operator()(CGObjChar* pObj) const
    {
        return AreaDistance(GObj_Cast(pObj), pCenter)
               <= (double)(DWORD)(pObj->GetBCRadius() + dwRadius);
    }

    CGObj*  pCenter;
    DWORD   dwRadius;
};

// The range test of kinds 3 / 4 (sub_58AF60 with the area radius as the width).
struct AreaLineRange
{
    AreaLineRange(CGObjChar* pCasterChar, const Vector3* pvDir, const SKILL_AREA* pArea)
        : pCaster(pCasterChar), fX(pvDir->x), fY(pvDir->y), fZ(pvDir->z),
          nWidth((int)pArea->dwRadius)
    {
    }
    BOOL operator()(CGObjChar* pObj) const
    {
        return SkillArea_IsInLine(pCaster, pObj, fX, fY, fZ, nWidth);
    }

    CGObjChar*  pCaster;
    float       fX;
    float       fY;
    float       fZ;
    int         nWidth;
};

// The search of kinds 1 .. 4; pCenter is the centre of the cells (kind 1 / 3 the caster, kind 2 /
// 4 the target). TRUE when the maximum count was reached (*pdwResult: kind 1 the maximum, kind 2
// the count; kinds 3 / 4 do not use it).
template <class TRange>
BOOL CollectTargets(CGObjChar* pCaster, CGObjChar* pExcluded, const RefSkill* pSkill,
                    Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag, CGObj* pCenter,
                    const TRange& inRange, BOOL bKind2, DWORD* pdwResult)
{
    CGObj* pCasterObj = GObj_Cast(pCaster);
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    GOBJ_PLACE place = *PlaceOf(pCenter);
    BYTE byShare = (BYTE)(100 - (BYTE)pArea->dw10);
    BOOL bParty = FALSE;
    SkillCells_Reserve();
    GOBJ_POSITION pos;
    CMap::CollectCells(&g_vecSkillCells, &place, (const DWORD*)pCasterObj->GetWorldID(&pos), 300.0f);

    DWORD i = 0;
    for (; !g_vecSkillCells.empty() && i < g_vecSkillCells.size(); ++i)
    {
        void* pCell = g_vecSkillCells[i];
        LayerPCMap::iterator itChar;
        LayerObjMap::iterator itObj;
        DWORD dwChars;
        DWORD dwObjs;
        ((CMsgBlock*)pCell)->GetObjLayerPCs(pCasterObj, &itChar, &dwChars);
        ((CMsgBlock*)pCell)->GetObjLayerObjs(pCasterObj, &itObj, &dwObjs);

        for (DWORD n = 0; n < dwChars; ++n, ++itChar)
        {
            CGObj* pObj = itChar->second;
            if (pObj == GObj_Cast(pExcluded) || pObj->GetLifeState() != 1)
                continue;
            if (pObj == pCasterObj)
            {
                if (!(pArea->dwFlags & SKILL_AREA_CASTER))
                    continue;
                AddTarget(vec, pObj, byFlag, &byShare, pArea);
            }
            else
            {
                CGObjChar* pTarget = (CGObjChar*)pObj;
                if (pArea->dwFlags & SKILL_AREA_PARTY)
                    bParty = TRUE;
                BOOL bRelA = FALSE;
                BOOL bRelB;
                if (bParty)
                {
                    if (pSkill->IsHurting())
                    {
                        bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pTarget);
                        if (bRelA)
                        {
                            if (pArea->dwFlags & SKILL_AREA_08)
                            {
                                bRelB = FALSE;
                                goto check_party;
                            }
                            bRelA = FALSE;
                            bParty = FALSE;
                        }
                    }
                    else if (pCasterObj->IsPC() && pObj->IsPC()
                             && ((CGObjPC*)pTarget)->IsHostileTo((CGObjPC*)pCaster))
                    {
                        continue;
                    }
                    bRelB = pCaster->m_SkillBlock.IsPartyMember(pTarget);
                    if (bRelB && !(pArea->dwFlags & SKILL_AREA_04))
                    {
                        bParty = FALSE;
                        goto check_relation;
                    }
                check_party:
                    if (bParty)
                        goto add;
                }
                else
                {
                    if ((pArea->dwFlags & SKILL_AREA_08) && pSkill->IsHurting())
                    {
                        bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pTarget);
                        if (pCasterObj->IsPC() && pObj->IsPC()
                            && !((CGObjPC*)pTarget)->IsHostileTo((CGObjPC*)pCaster))
                        {
                            continue;
                        }
                        if (bRelA)
                            goto add;
                    }
                    if (!(pArea->dwFlags & SKILL_AREA_04))
                        continue;
                    bRelB = pCaster->m_SkillBlock.IsPartyMember(pTarget);
                }
                if (bRelB)
                    goto add;
            check_relation:
                if (!bRelA)
                    continue;
            add:
                if (!inRange(pTarget))
                    continue;
                AddTarget(vec, pObj, byFlag, &byShare, pArea);
            }
            if (pArea->dwMaxCount && vec.size() >= pArea->dwMaxCount)
            {
                *pdwResult = bKind2 ? (DWORD)vec.size() : pArea->dwMaxCount;
                return TRUE;
            }
        }

        if (!(pArea->dwFlags & SKILL_AREA_OBJECTS))
            continue;
        for (DWORD n = 0; n < dwObjs; ++n, ++itObj)
        {
            CGObj* pObj = itObj->second;
            if (!pObj->IsChar() || pObj == pCasterObj || pObj == GObj_Cast(pExcluded)
                || pObj->GetLifeState() != 1 || pObj->GetRefObjID() == g_dwAutoMobRefObjID
                || pObj->IsSilkPet())
            {
                continue;
            }
            BOOL bRel;
            if (pSkill->IsHurting())
            {
                bRel = pCaster->m_SkillBlock.IsAttackableTarget((CGObjChar*)pObj);
            }
            else
            {
                if (!pSkill->ParamValueAt(SKILLPTR_dtnt))
                    continue;
                bRel = pObj->IsMonster();
            }
            if (!bRel)
                continue;
            if (!inRange((CGObjChar*)pObj))
                continue;
            AddTarget(vec, pObj, byFlag, &byShare, pArea);
            if (pArea->dwMaxCount && vec.size() >= pArea->dwMaxCount)
            {
                *pdwResult = bKind2 ? (DWORD)vec.size() : pArea->dwMaxCount;
                return TRUE;
            }
        }
    }
    *pdwResult = i;
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// Kinds 3, 4, 6 and 7 and the dispatcher


// A target entry with the given share (kinds 6 / 7; no share is taken off).
inline void PushTarget(SkillTargetVector& vec, CGObj* pObj, BYTE byFlag, BYTE byShare)
{
    SKILLOBJ_TARGET target;
    target.dwGameID = pObj->m_dwGameID;
    target.by04 = byFlag;
    target.by05 = byShare;
    vec.push_back(target);
}

// The relation test of kind 6 (sub_58C170). The party part is the one of kinds 1 .. 4; without
// the party flag a skill block relation of exactly 1 only skips two players that are not
// hostile, any other non-zero relation is taken at once.
BOOL IsChainCandidate(CGObjChar* pCaster, CGObjChar* pObj, const RefSkill* pSkill,
                      DWORD dwFlags, BOOL* pbParty)
{
    CGObj* pCasterObj = GObj_Cast(pCaster);
    CGObj* pObjObj = GObj_Cast(pObj);
    if (dwFlags & SKILL_AREA_PARTY)
        *pbParty = TRUE;
    BOOL bRelA = FALSE;
    BOOL bRelB = FALSE;
    if (*pbParty)
    {
        if (pSkill->IsHurting())
        {
            bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pObj);
            if (bRelA)
            {
                if (dwFlags & SKILL_AREA_08)
                    goto check_party;
                bRelA = FALSE;
                *pbParty = FALSE;
            }
        }
        else if (pCasterObj->IsPC() && pObjObj->IsPC()
                 && ((CGObjPC*)pObj)->IsHostileTo((CGObjPC*)pCaster))
        {
            return FALSE;
        }
        bRelB = pCaster->m_SkillBlock.IsPartyMember(pObj);
        if (bRelB && !(dwFlags & SKILL_AREA_04))
        {
            *pbParty = FALSE;
            return bRelA != FALSE;
        }
    check_party:
        if (*pbParty || bRelB)
            return TRUE;
        return bRelA != FALSE;
    }
    if ((dwFlags & SKILL_AREA_08) && pSkill->IsHurting())
    {
        bRelA = pCaster->m_SkillBlock.IsAttackableTarget(pObj);
        if (bRelA == 1)
        {
            if (!pCasterObj->IsPC() || !pObjObj->IsPC())
                return TRUE;
            return ((CGObjPC*)pObj)->IsHostileTo((CGObjPC*)pCaster) != FALSE;
        }
        if (bRelA)
            return TRUE;
    }
    if (!(dwFlags & SKILL_AREA_04))
        return FALSE;
    return pCaster->m_SkillBlock.IsPartyMember(pObj) != FALSE;
}

// The squared length of the offset from pFrom to pTo (y * y + x * x + z * z, float); the
// region of pTo is taken first.
float OffsetSquare(CGObj* pTo, CGObj* pFrom)
{
    Vector3 vTo = { PlaceOf(pTo)->x, PlaceOf(pTo)->y, PlaceOf(pTo)->z };
    Vector3 vFrom = { PlaceOf(pFrom)->x, PlaceOf(pFrom)->y, PlaceOf(pFrom)->z };
    WORD wToRegion;
    WORD wFromRegion;
    const WORD* pToRegion = pTo->GetRegionID(&wToRegion);
    const WORD* pFromRegion = pFrom->GetRegionID(&wFromRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pFromRegion, pToRegion);
    return vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
}

}  // namespace

// 0xC63F60 + 4 * kind; the DWORD before kind 1 is the value 1 (not a function).
const PFN_SKILL_AREA_COLLECT g_apfnSkillAreaCollect[8] =
{
    NULL,
    SkillArea_CollectAroundCaster,          // 1 sub_58A020
    SkillArea_CollectAroundTarget,          // 2 sub_58A7C0
    SkillArea_CollectLine,                  // 3 sub_58B160
    SkillArea_CollectLineToTarget,          // 4 sub_58B870
    SkillArea_CollectParty,                 // 5 sub_58BEF0
    SkillArea_CollectChain,                 // 6 sub_58C170
    SkillArea_CollectSquad,                 // 7 sub_58CA60
};

// 0xC82624 (AISkill.cpp): the skill traces are logged.
extern DWORD g_bLogDeadSkill;

namespace
{

inline const DWORD* Ptr(const RefSkill* pSkill, int nOffset)
{
    return pSkill->ParamValueAt(nOffset);
}

inline CGObj* Obj(CGObjChar* pChar)
{
    return GObj_Cast(pChar);
}

// The code name of a character's reference object (record +0x18 -> +0x14).
inline const char* CodeNameOf(CGObjChar* pChar)
{
    const RefObjCommon* pRef =
        ((const CInstanceObj*)Obj(pChar)->m_pRecord)->m_pRefObj;
    return pRef->CodeName128.c_str();
}

// The party of a player (+0x1CB8).
inline void* PartyOf(CGObjChar* pChar)
{
    return ((CGObjPC*)pChar)->GetParty();
}

// The owner of a COS (+0x1CD8).
inline CGObjChar* COSOwnerOf(CGObjChar* pChar)
{
    return ((CGObjCOS*)pChar)->m_pOwner;
}

// sub_58CC70's relation test of a player caster against a player (or a COS owner) target.
// 0 to go on, else the error.
WORD CheckPKRelation(CGObjChar* pChar, CGObjChar* pTarget, const RefSkill* pSkill)
{
    CGObjChar* pOther = pTarget;
    if (Obj(pTarget)->IsCOS() && COSOwnerOf(pTarget))
        pOther = COSOwnerOf(pTarget);
    DWORD dwLastSelf;
    DWORD dwLastOther;
    BYTE byMaskSelf = ((CGObjPC*)pChar)->GetRelationMask(&dwLastSelf);
    BYTE byMaskOther = ((CGObjPC*)pOther)->GetRelationMask(&dwLastOther);
    int nRelation =
        ((CGObjPC*)pChar)->GetCommonRelation(byMaskSelf, byMaskOther, (CGObjPC*)pOther);
    // BUILD: the first line of the condition was lost in restructure R4a (375c825); restored
    // from its parent.
    if (static_cast<CGObjPC*>(Obj(pOther))->GetPartyID() ==
            static_cast<CGObjPC*>(Obj(pChar))->GetPartyID()
        && static_cast<CGObjPC*>(Obj(pOther))->GetPartyID())
    {
        return 0;
    }
    if (((CGObjPC*)pChar)->CanAttackInRelation(nRelation, (CGObjPC*)pOther, 1))
    {
        if (!pSkill->IsHurting())
            return 0x3006;
    }
    else if (nRelation == 16)
    {
        if (dwLastOther == 8)
        {
            if (dwLastSelf == 8)
            {
                if (!pSkill->IsHurting())
                    return 0x3006;
                return 0;
            }
            if (!pSkill->IsHurting())
                return 0x3006;
            return 0;
        }
    }
    else if (pSkill->IsHurting())
    {
        return 0x3006;
    }
    if (dwLastOther == dwLastSelf)
        return 0;
    if (!pSkill->IsHurting())
        return 0x3006;
    return 0;
}

// The three boss skills that a sleeping caster may still use.
const char* const s_apszSleepSkill[3] =
{
    "MSKILL_SD_HAROERIS_ATTACK04",
    "MSKILL_SD_SETH_ATTACK04",
    "MSKILL_SD_SETH_ATTACK10",
};

// The distance between the places of two objects across their regions (the x87 sum of the
// squares stored as a float, then sqrtf).
double DistanceBetween(CGObj* pObj, CGObj* pFrom)
{
    const GOBJ_PLACE& placeObj = pObj->GetPlace();
    const GOBJ_PLACE& placeFrom = pFrom->GetPlace();
    Vector3 vTo;
    Vector3 vFrom;
    vTo.x = placeObj.x;
    vTo.y = placeObj.y;
    vTo.z = placeObj.z;
    vFrom.x = placeFrom.x;
    vFrom.y = placeFrom.y;
    vFrom.z = placeFrom.z;
    WORD wObjRegion;
    WORD wFromRegion;
    const WORD* pObjRegion = pObj->GetRegionID(&wObjRegion);
    const WORD* pFromRegion = pFrom->GetRegionID(&wFromRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pFromRegion, pObjRegion);
    float fSquare = vOffset.x * vOffset.x + vOffset.y * vOffset.y + vOffset.z * vOffset.z;
    return (double)sqrtf(fSquare);
}

// The 'qest' test of sub_58D8F0: no skill object nearer than efr3[2] and no monster nearer than
// five times that (the cells within 5 * efr3[2]). 0, 0x3037 or 0x3038.
WORD CheckQuestSkillArea(CGObjChar* pChar, const RefSkill* pSkill)
{
    SkillCells_Reserve();
    float fRange = (float)((double)Ptr(pSkill, SKILLPTR_efr3)[2] * 5.0);
    GOBJ_POSITION pos;
    CMap::CollectCells(&g_vecSkillCells, &(Obj(pChar))->GetPlace(),
                     (const DWORD*)Obj(pChar)->GetWorldID(&pos), fRange);
    for (DWORD i = 0; !g_vecSkillCells.empty() && i < g_vecSkillCells.size(); ++i)
    {
        CMsgBlock* pCell = (CMsgBlock*)g_vecSkillCells[i];
        if (!pCell)
            continue;
        LayerObjMap::iterator it;
        DWORD dwCount;
        pCell->GetObjLayerObjs(Obj(pChar), &it, &dwCount);
        for (DWORD n = 0; n < dwCount; ++n, ++it)
        {
            CGObj* pObj = it->second;
            if (!pObj)
                continue;
            if (pObj->IsSkillObject())
            {
                double dDist = DistanceBetween(pObj, Obj(pChar));
                if ((double)Ptr(pSkill, SKILLPTR_efr3)[2] > dDist)
                    return 0x3037;
            }
            else if (pObj->IsMonster())
            {
                double dDist = DistanceBetween(pObj, Obj(pChar));
                if ((double)(Ptr(pSkill, SKILLPTR_efr3)[2] * 5) > dDist)
                    return 0x3038;
            }
        }
    }
    return 0;
}

// The sleep / stone / stun states of sub_58D8F0 (not for target flags 0x20): TRUE when the cast
// is cancelled (0x3009). A sealing stone ("MOB_RM_SEALSTONE" in the code name) ignores the
// states 0x40 / 0x4041.
BOOL IsCastStoppedByState(CGObjChar* pChar, const RefSkill* pSkill, BOOL bSleepSkill)
{
    DWORD dwMask = pChar->m_AbnormalStatus.m_dwMask;
    if ((dwMask & 0x40) && !bSleepSkill && !Ptr(pSkill, SKILLPTR_nmf))
    {
        if (g_bLogDeadSkill)
        {
            LogPrintf(0x3000000,
                      "CheckSkillPreEngageCondition() -- Skill Cancel (Sleep)  [target:%s]",
                      CodeNameOf(pChar));
        }
        if (!strstr(Obj(pChar)->GetCodeName(), "MOB_RM_SEALSTONE"))
            return TRUE;
    }
    if (pChar->m_SkillBlock.m_pStoneBuff)
    {
        if (g_bLogDeadSkill)
        {
            LogPrintf(0x3000000,
                      "CheckSkillPreEngageCondition() -- Skill Cancel (StoneSkill)  [target:%s]",
                      CodeNameOf(pChar));
        }
        return TRUE;
    }
    if ((pChar->m_AbnormalStatus.m_dwMask & 0x4041) && !Ptr(pSkill, SKILLPTR_nmf))
    {
        if (!strstr(Obj(pChar)->GetCodeName(), "MOB_RM_SEALSTONE"))
            return TRUE;
    }
    return FALSE;
}

// The experience a resurrection gives back: 'resu' +4 percent (half for a player in life state
// +0x0C 2) of the lost experience (+0x1CE0, its absolute value), rounded up past 0.000001
// (float arithmetic as the binary).
DWORD CalcResurrectionExp(CGObjChar* pTarget, const DWORD* pResu)
{
    float fRate = (float)((double)pResu[1] / 100.0);
    if (Obj(pTarget)->m_pLifeState[0x0C] == 2)
        fRate = (float)(fRate * 0.5);
    int nLost = (int)((CGObjPC*)pTarget)->m_dwLostExp;
    float fExp = (float)((double)abs(nLost) * fRate);
    DWORD dwExp = (DWORD)(__int64)fExp;
    float fFraction = (float)(fExp - (double)dwExp);
    if (fFraction > 0.000001f)
        ++dwExp;
    return dwExp;
}

// ---------------------------------------------------------------------------------------------
// The parameter modifiers of an engaged skill on its character (sub_594AC0).


// One modifier of the action (the key) on the character's parameter keeper (sub_4B3510). The
// values are unsigned DWORDs (fild with the 2^32 fix), stored as float.
inline void SetValue(CGObjChar* pChar, Skill::sSkillActor* pAction, WORD wID, int nKind, DWORD dwValue)
{
    pChar->m_Param.Set(wID, nKind, (DWORD_PTR)pAction, (float)(double)dwValue);
}

// The same with the value negated (fchs before the float store).
inline void SetNegValue(CGObjChar* pChar, Skill::sSkillActor* pAction, WORD wID, int nKind,
                        DWORD dwValue)
{
    pChar->m_Param.Set(wID, nKind, (DWORD_PTR)pAction, (float)-(double)dwValue);
}

// 'reat' / 'bgra': the bits 0x01 .. 0x20 of the first value's low byte give the parameters
// wFirstID .. wFirstID + 5 (kind 0) the second value.
void SetValueBySixBits(CGObjChar* pChar, Skill::sSkillActor* pAction, const DWORD* pValues,
                       WORD wFirstID)
{
    for (int i = 0; i < 6; ++i)
    {
        if (*(const BYTE*)pValues & (1 << i))
            SetValue(pChar, pAction, (WORD)(wFirstID + i), 0, pValues[1]);
    }
}

// 'dru2' / 'br' / 'dar' / 'odar' (SKILLPARAM_FLAGS): the first value holds 4 or 8 and 1 or 2;
// 4 & 1, 4 & 2, 8 & 1, 8 & 2 give the parameters wFirstID .. wFirstID + 3 the second value.
void SetValueByKindBits(CGObjChar* pChar, Skill::sSkillActor* pAction, const DWORD* pValues,
                        WORD wFirstID, int nKind, BOOL bNegative)
{
    static const DWORD s_adwMask[4][2] = { { 4, 1 }, { 4, 2 }, { 8, 1 }, { 8, 2 } };
    for (int i = 0; i < 4; ++i)
    {
        if ((pValues[0] & s_adwMask[i][0]) && (pValues[0] & s_adwMask[i][1]))
        {
            if (bNegative)
                SetNegValue(pChar, pAction, (WORD)(wFirstID + i), nKind, pValues[1]);
            else
                SetValue(pChar, pAction, (WORD)(wFirstID + i), nKind, pValues[1]);
        }
    }
}

// 'pmhp' / 'pmmp' (only with +0x0C 2): the parameter loses the second value (kind 0), else the
// third (kind 1). TRUE when the parameter applies (even with both values 0).
BOOL SetReducedRecovery(CGObjChar* pChar, Skill::sSkillActor* pAction, const DWORD* pValues, WORD wID)
{
    if (!pValues || pValues[3] != 2)
        return FALSE;
    if (pValues[1])
        SetNegValue(pChar, pAction, wID, 0, pValues[1]);
    else if (pValues[2])
        SetNegValue(pChar, pAction, wID, 1, pValues[2]);
    return TRUE;
}

// The 'reqi' slots of a player's skill (up to five, the first NULL ends them): the equipment
// kinds 1 .. 3 / 9 .. 11 (one slot by its value, or with value 0 every slot 1 .. 6 of the
// kind), 4 the item of slot 7, 6 the weapon, 14 the avatar slot 4. With 'reqn' every slot
// must match; else one match is enough. FALSE: the action is switched off.
BOOL HasRequiredItems(CGObjChar* pChar, const RefSkill* pSkill)
{
    BOOL bMatched = FALSE;
    WORD wSlot7;
    WORD wWeapon;
    pChar->GetSlot7TypeID(&wSlot7);
    pChar->GetWeaponTypeID(&wWeapon);
    int nMatchCount = 0;
    const DWORD* const* ppReqi = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_reqi);
    int i = 0;
    for (; i < 5; ++i)
    {
        const DWORD* pReq = ppReqi[i];
        if (!pReq || bMatched)
            break;
        switch (pReq[0])
        {
        case 1:
        case 2:
        case 3:
        case 9:
        case 10:
        case 11:
            if (pReq[1])
            {
                WORD wArmor;
                pChar->GetArmorTypeID((int)pReq[1], &wArmor);
                if ((DWORD)(wArmor >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf400(pReq[1]))
                    bMatched = TRUE;
            }
            else
            {
                for (int n = 1; n <= 6; ++n)
                {
                    WORD wArmor;
                    pChar->GetArmorTypeID(n, &wArmor);
                    if (pReq[0] != (DWORD)((wArmor >> 7) & 0x0F))
                    {
                        bMatched = FALSE;
                        break;
                    }
                    if (((CGObjPC*)pChar)->vf400(n))
                        bMatched = TRUE;
                }
            }
            break;
        case 4:
            if ((DWORD)(wSlot7 >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf399())
                bMatched = TRUE;
            break;
        case 6:
            if ((DWORD)(wWeapon >> 11) == pReq[1] && pChar->vf372())
                bMatched = TRUE;
            break;
        case 14:
            {
                WORD wAvatar;
                if ((DWORD)(*pChar->GetAvatarSlot4TypeID(&wAvatar) >> 11) == pReq[1])
                    bMatched = TRUE;
            }
            break;
        default:
            break;
        }
        if (Ptr(pSkill, SKILLPTR_reqn))
        {
            if (!bMatched)
                return FALSE;
            ++nMatchCount;
            bMatched = FALSE;
        }
    }
    // BUG(GS-1354): with 'reqn' and all five slots used and matched the loop ends with i 5 and
    // bMatched cleared, so the check fails.
    if (i < 5 && nMatchCount && nMatchCount == i)
        return TRUE;
    return bMatched;
}

// Target kind 1 (+0x20 of the parameter block): the marks and modifiers of a buff on its
// caster. FALSE when 'reqi' fails.
BOOL ApplySelfBuffParams(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGCharSkillBlock* pBlock = &pChar->m_SkillBlock;
    if (Ptr(pSkill, SKILLPTR_reqi) && Obj(pChar)->IsPC() && !HasRequiredItems(pChar, pSkill))
        return FALSE;
    const DWORD* pSkc = Ptr(pSkill, SKILLPTR_skc);
    if (pSkc && pSkc[0])
        pBlock->AddBreakable(pAction);
    if (Ptr(pSkill, SKILLPTR_onff))
        pChar->m_Param.Set(26, 3, (DWORD_PTR)pAction, 0.0f);
    if (Ptr(pSkill, SKILLPTR_rpkt))
        pBlock->m_pAction1F8 = pAction;
    if (Ptr(pSkill, SKILLPTR_dgmp))
        pBlock->m_pManaShieldBuff = pAction;
    const DWORD* pExpi = Ptr(pSkill, SKILLPTR_expi);
    if (pExpi)
    {
        SetValue(pChar, pAction, 185, 0, pExpi[0]);
        SetValue(pChar, pAction, 186, 0, Ptr(pSkill, SKILLPTR_expi)[1]);
    }
    const DWORD* pExpu = Ptr(pSkill, SKILLPTR_expu);
    if (pExpu)
    {
        if (pExpu[0])
            SetValue(pChar, pAction, 186, 0, pExpu[0]);
        if (Ptr(pSkill, SKILLPTR_expu)[1])
            SetValue(pChar, pAction, 202, 0, Ptr(pSkill, SKILLPTR_expu)[1]);
    }
    const DWORD* pTant = Ptr(pSkill, SKILLPTR_tant);
    if (pTant && Row(pSkill)->Param[0] == 3)
        SetValue(pChar, pAction, 187, 0, pTant[1]);
    return TRUE;
}

// Target kind 2: the links ('lkdr' / 'lkdh' / 'lkdd' / 'lkag' / 'abnb', the first one only)
// and the stone of 'stns' (its HP: the second value in percent of the maximum HP).
void ApplyTargetBuffParams(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGCharSkillBlock* pBlock = &pChar->m_SkillBlock;
    if (Ptr(pSkill, SKILLPTR_lnks))
    {
        if (Ptr(pSkill, SKILLPTR_lkdr))
            pBlock->AddLink(pAction);
        else if (Ptr(pSkill, SKILLPTR_lkdh))
            pBlock->AddPartyLink(pAction);
        else if (Ptr(pSkill, SKILLPTR_lkdd))
            pBlock->m_pPartySplitBuff = pAction;
        else if (Ptr(pSkill, SKILLPTR_lkag))
            pBlock->m_pLink = pAction;
        else if (Ptr(pSkill, SKILLPTR_abnb))
            pBlock->m_pAbnormalReturnBuff = pAction;
    }
    if (Ptr(pSkill, SKILLPTR_stns))
    {
        pAction->pData->pStone = Skill::sStoneData::New();
        pAction->pData->pStone->dwStartTime = GetTickCount();
        int nMaxHP = pChar->GetMaxHP();
        double dPercent = (double)Ptr(pSkill, SKILLPTR_stns)[1] / 100.0;
        Skill::sStoneData* pStone = pAction->pData->pStone;
        pStone->dwDamage = (DWORD)(__int64)((double)nMaxHP * dPercent);
        pBlock->m_pStoneBuff = pAction;
    }
}

// 'stri' / 'inti': the value of the parameter block (+0x2C / +0x30) plus the first value,
// at most the second value in percent of parameter 1 / 2 (truncated to int first).
float CalcStatBonus(CGObjChar* pChar, const RefSkill* pSkill, int nOffset, DWORD dwBase,
                    WORD wParam)
{
    const DWORD* pValues = Ptr(pSkill, nOffset);
    float fValue = (float)((double)dwBase + (double)pValues[0]);
    if (pValues[1])
    {
        int nStat = (int)pChar->GetParam(wParam);
        float fCap = (float)((double)Ptr(pSkill, nOffset)[1] / 100.0 * (double)nStat);
        if (fCap < fValue)
            fValue = fCap;
    }
    return fValue;
}

// The stat modifiers between 'cr' and 'dcmp' (in the order of the binary). TRUE when one of
// them changes a stat the character sends (SendCharStats).
BOOL ApplyStatParams(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    BOOL bChanged = FALSE;
    const DWORD* p;
    if ((p = Ptr(pSkill, SKILLPTR_cr)) != NULL && !Row(pSkill)->Basic_Activity)
    {
        if (p[0])
            SetValue(pChar, pAction, 12, 0, p[0]);
        if (Ptr(pSkill, SKILLPTR_cr)[1])
            SetValue(pChar, pAction, 12, 1, Ptr(pSkill, SKILLPTR_cr)[1]);
    }
    if ((p = Ptr(pSkill, SKILLPTR_hpi)) != NULL)
    {
        SetValue(pChar, pAction, 3, 1, p[1]);
        SetValue(pChar, pAction, 3, 0, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_mpi)) != NULL)
    {
        SetValue(pChar, pAction, 4, 1, p[1]);
        SetValue(pChar, pAction, 4, 0, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_reat)) != NULL)
        SetValueBySixBits(pChar, pAction, p, 145);
    if ((p = Ptr(pSkill, SKILLPTR_bgra)) != NULL)
        SetValueBySixBits(pChar, pAction, p, 27);
    if ((p = Ptr(pSkill, SKILLPTR_real)) != NULL)
    {
        pChar->m_SkillBlock.UpdateStatusResist(p[0],
                                               pAction->pData->dwActionID,
                                               p[2], p[1], FALSE);
    }
    if ((p = Ptr(pSkill, SKILLPTR_hr)) != NULL)
    {
        SetValue(pChar, pAction, 11, 1, p[1]);
        SetValue(pChar, pAction, 11, 0, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_er)) != NULL)
    {
        SetValue(pChar, pAction, 9, 0, p[0]);
        SetValue(pChar, pAction, 9, 1, p[1]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_ru)) != NULL)
        SetValue(pChar, pAction, 33, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_terd)) != NULL)
    {
        SetNegValue(pChar, pAction, 9, 0, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_thrd)) != NULL)
    {
        SetNegValue(pChar, pAction, 11, 0, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_tpdd)) != NULL)
    {
        SetNegValue(pChar, pAction, 5, 1, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_tpad)) != NULL)
    {
        SetNegValue(pChar, pAction, 13, 1, p[0]);
        SetNegValue(pChar, pAction, 14, 1, p[0]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_irgc)) != NULL)
    {
        SetValue(pChar, pAction, 25, 1, p[0]);
        SetValue(pChar, pAction, 26, 1, p[1]);
    }
    if ((p = Ptr(pSkill, SKILLPTR_dru)) != NULL)
    {
        SetValue(pChar, pAction, 128, 0, p[0]);
        SetValue(pChar, pAction, 129, 0, p[0]);
        SetValue(pChar, pAction, 130, 0, p[1]);
        SetValue(pChar, pAction, 131, 0, p[1]);
    }
    if ((p = Ptr(pSkill, SKILLPTR_dru2)) != NULL)
        SetValueByKindBits(pChar, pAction, p, 128, 0, FALSE);
    if ((p = Ptr(pSkill, SKILLPTR_apau)) != NULL)
    {
        SetValue(pChar, pAction, 13, 0, p[0]);
        SetValue(pChar, pAction, 14, 0, p[0]);
        SetValue(pChar, pAction, 15, 0, p[1]);
        SetValue(pChar, pAction, 16, 0, p[1]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_apru)) != NULL)
    {
        SetValue(pChar, pAction, 13, 1, p[0]);
        SetValue(pChar, pAction, 14, 1, p[0]);
        SetValue(pChar, pAction, 15, 1, p[1]);
        SetValue(pChar, pAction, 16, 1, p[1]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_dcri)) != NULL)
        SetValue(pChar, pAction, 57, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_br)) != NULL)
        SetValueByKindBits(pChar, pAction, p, 136, 0, FALSE);
    if ((p = Ptr(pSkill, SKILLPTR_dar)) != NULL)
        SetValueByKindBits(pChar, pAction, p, 132, 0, FALSE);
    if ((p = Ptr(pSkill, SKILLPTR_odar)) != NULL)
        SetValueByKindBits(pChar, pAction, p, 174, 2, TRUE);
    if (SetReducedRecovery(pChar, pAction, Ptr(pSkill, SKILLPTR_pmhp), 3))
        bChanged = TRUE;
    if (SetReducedRecovery(pChar, pAction, Ptr(pSkill, SKILLPTR_pmmp), 4))
        bChanged = TRUE;
    if ((p = Ptr(pSkill, SKILLPTR_pmdg)) != NULL && p[3] == 2)
    {
        SetNegValue(pChar, pAction, 178, 2, p[1]);
        SetNegValue(pChar, pAction, 179, 2, p[2]);
    }
    if ((p = Ptr(pSkill, SKILLPTR_pmdp)) != NULL && p[3] == 2)
    {
        SetNegValue(pChar, pAction, 5, 1, p[1]);
        SetNegValue(pChar, pAction, 6, 1, p[2]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_rhru)) != NULL)
    {
        SetValue(pChar, pAction, 170, 0, p[0]);
        SetValue(pChar, pAction, 171, 0, p[1]);
    }
    if ((p = Ptr(pSkill, SKILLPTR_gdr)) != NULL)
        SetValue(pChar, pAction, 182, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_alcu)) != NULL)
        SetValue(pChar, pAction, 172, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_luck)) != NULL)
        SetValue(pChar, pAction, 173, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_hwir)) != NULL)
        SetValue(pChar, pAction, 184, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_dcmp)) != NULL)
        SetNegValue(pChar, pAction, 141, 0, p[0]);
    return bChanged;
}

// 'hste' / 'hst2' / 'hst3' (the first value on the speed parameters 23 / 24, kind 2): 'hste'
// adds only without a speed buff (+0x1F4) and then takes its place; 'hst2' replaces the
// modifiers of the speed buff and takes the place only when it is free; 'hst3' only adds.
void ApplySpeedParams(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    CGCharSkillBlock* pBlock = &pChar->m_SkillBlock;
    const DWORD* p;
    if ((p = Ptr(pSkill, SKILLPTR_hste)) != NULL)
    {
        if (!pBlock->m_pSpeedBuff)
        {
            SetValue(pChar, pAction, 23, 2, p[0]);
            SetValue(pChar, pAction, 24, 2, Ptr(pSkill, SKILLPTR_hste)[0]);
        }
        pBlock->m_pSpeedBuff = pAction;
    }
    else if (Ptr(pSkill, SKILLPTR_hst2))
    {
        Skill::sSkillActor* pOld = pBlock->m_pSpeedBuff;
        if (pOld)
        {
            pChar->m_Param.Remove(23, (DWORD_PTR)pOld);
            pChar->m_Param.Remove(24, (DWORD_PTR)pOld);
        }
        SetValue(pChar, pAction, 23, 2, Ptr(pSkill, SKILLPTR_hst2)[0]);
        SetValue(pChar, pAction, 24, 2, Ptr(pSkill, SKILLPTR_hst2)[0]);
        if (!pBlock->m_pSpeedBuff)
            pBlock->m_pSpeedBuff = pAction;
    }
    else if ((p = Ptr(pSkill, SKILLPTR_hst3)) != NULL)
    {
        SetValue(pChar, pAction, 23, 2, p[0]);
        SetValue(pChar, pAction, 24, 2, Ptr(pSkill, SKILLPTR_hst3)[0]);
    }
}

// 'hide': the third value slows the character (parameters 23 / 24 minus it; the parameter of
// GET_STSP's ID in the block's map +0x240 adds its second value under the key 6), the first
// value 1 / 2 is the body mode 6 / 7 (the observers' menus of a player end, the chaser stops).
void ApplyHideParams(CGObjChar* pChar, Skill::sSkillActor* pAction, const RefSkill* pSkill)
{
    const DWORD* pHide = Ptr(pSkill, SKILLPTR_hide);
    if (pHide[2])
    {
        SetNegValue(pChar, pAction, 23, 2, pHide[2]);
        SetNegValue(pChar, pAction, 24, 2, Ptr(pSkill, SKILLPTR_hide)[2]);
        const DWORD* pStsp = Ptr(pSkill, SKILLPTR_GET_STSP);
        if (pStsp)
        {
            const DWORD* pParam = pChar->m_SkillBlock.FindParam(pStsp[0]);
            if (pParam)
            {
                pChar->m_Param.Set(23, 2, 6, (float)(double)pParam[1]);
                pChar->m_Param.Set(24, 2, 6, (float)(double)pParam[1]);
            }
        }
        pChar->UpdateSpeed();
    }
    DWORD dwMode = Ptr(pSkill, SKILLPTR_hide)[0];
    if (dwMode == 1)
        pChar->SetBodyMode(6, 255, 0.0f, 0);
    else if (dwMode == 2)
        pChar->SetBodyMode(7, 255, 0.0f, 0);
    if (Obj(pChar)->IsPC())
        pChar->EndObserverMenus();
    dwMode = Ptr(pSkill, SKILLPTR_hide)[0];
    if ((dwMode == 1 || dwMode == 2) && pChar->m_AutoNavigator.m_dwChaserID)
    {
        CGObjChar* pChaser = CGame::FindObjectByID(pChar->m_AutoNavigator.m_dwChaserID);
        if (pChaser)
            pChaser->StopActions(0);
    }
    pChar->m_SkillBlock.m_pHideBuff = pAction;
}

// ---------------------------------------------------------------------------------------------
// The summons of a unique monster's 'ssou' skill (sub_596E50).


// One entry of 'ssou' (+0x354 of the skill: nine of them, 16 bytes each).
struct SKILL_SUMMON_ENTRY
{
    DWORD   dwRefObjID;     // +00 0: the entry is skipped
    BYTE    byFlags;        // +04 the low four bits go to the spawn
    BYTE    ab05[3];        // +05
    DWORD   dwMin;          // +08 the count
    DWORD   dwMax;          // +0C
};

C_ASSERT(sizeof(SKILL_SUMMON_ENTRY) == 0x10);

// The event 11 of a summoned monster's command source: who summoned it.
struct SKILL_SUMMON_EVENT
{
    BYTE    byKind;         // +00 2
    BYTE    ab01[3];        // +01
    DWORD   dwSummonerID;   // +04
};

inline BOOL IsSameCode(const char* pszCode, const char* pszConst)
{
    int nConst = lstrlenA(pszConst);
    int nCode = lstrlenA(pszCode);
    return CompareStringA(0x400, 0x10001, pszCode, nCode, pszConst, nConst) == CSTR_EQUAL;
}

// The spawn point of the boss summons: the record of the INS_DEFAULT group of the map +0xAA4
// of the reference data.
const BYTE* FindSummonPoint(const char* pszName)
{
    std::string strName(pszName);
    std::string strGroup("INS_DEFAULT");
    return GetSingleton_CGameReferenceData()->FindAA4Record(strGroup, strName);
}

inline const RefSkill* SkillRow(const RefSkill* pSkill)
{
    return pSkill;
}

inline RefSkill* SkillRow(RefSkill* pSkill)
{
    return reinterpret_cast<RefSkill*>(pSkill);
}

// The parameter pointer of the DWORD place nIndex of the skill (140 .. 358: the SKILLPTR_*
// place nIndex * 4) as a DWORD.
inline DWORD_PTR SkillDword(const RefSkill* pSkill, int nIndex)
{
    return (DWORD_PTR)SkillRow(pSkill)->ParamValueAt(nIndex * 4);
}

// The parameters sub_589D20 / sub_589F10 test (DWORD indices of the skill), in their order.
const int s_anAttackParam[] =
{
    140, 195, 196, 197, 198, 199, 200, 268, 269, 270, 271, 272, 273, 275, 276, 277, 278, 279,
    280, 281, 282, 283, 284, 256, 285, 146, 141, 142, 242, 243, 265, 183, 178, 296, 291, 184,
};

const int s_anStateParam[] =
{
    195, 196, 197, 198, 199, 200, 268, 269, 270, 271, 272, 273, 275, 276, 277, 278, 279, 280,
    281, 282, 283, 284, 285,
};

}  // namespace

const DWORD g_adwBurnValueByLevel[141] =
{
       0,    8,    9,   11,   12,   14,   15,   17,   19,   20,
      22,   24,   26,   29,   31,   33,   36,   39,   41,   44,
      47,   50,   54,   57,   61,   64,   68,   72,   76,   81,
      85,   90,   95,  100,  106,  111,  117,  123,  129,  136,
     142,  149,  157,  164,  172,  180,  189,  197,  206,  216,
     226,  236,  246,  257,  268,  280,  292,  305,  318,  331,
     345,  359,  374,  389,  405,  422,  439,  457,  475,  494,
     513,  533,  554,  576,  598,  621,  645,  670,  695,  721,
     749,  777,  806,  835,  866,  898,  931,  965, 1000, 1036,
    1074, 1112, 1152, 1193, 1236, 1280, 1325, 1371, 1419, 1469,
    1520, 1573, 1627, 1683, 1741, 1800, 1862, 1925, 1991, 2058,
    2127, 2199, 2272, 2348, 2427, 2507, 2590, 2676, 2764, 2855,
    2949, 3045, 3145, 3247, 3352, 3461, 3573, 3688, 3806, 3928,
    4054, 4183, 4316, 4454, 4595, 4740, 4890, 5044, 5202, 5365,
    5533,
};

namespace
{

// (double)0.1f: the floor of a level state's chance is a tenth of its float base chance.
const double SKILL_STATE_MIN_CHANCE_RATE = 0.1000000014901161;

// The tick interval of a state without 'puls'.
const DWORD SKILL_STATE_DEFAULT_INTERVAL = 2000;

// The roll flags of an abnormal state (the kind in the top byte; CGCharSkillBlock::Roll).
inline DWORD StateRollFlags(DWORD dwKind)
{
    return dwKind << 24;
}

// The interval of a ticking state: 'puls' +0, else 2000 ms.
inline DWORD StateInterval(const RefSkill* pSkill)
{
    const DWORD* pPuls = pSkill->ParamValueAt(SKILLPTR_puls);
    if (pPuls)
        return *pPuls;
    return SKILL_STATE_DEFAULT_INTERVAL;
}

// The end of every granted state: who caused it and on whom.
void SetStateSource(Skill::sAbnormalStatus* pStatus, CGObjChar* pAttacker, CGObjChar* pTarget)
{
    CGObj* pObj = GObj_Cast(pAttacker);
    WORD wTypeID;
    pStatus->dwCasterID = pObj->m_dwGameID;
    pStatus->w54 = *pObj->GetTID(&wTypeID);
    pStatus->dw50 = GObj_Cast(pTarget)->m_dwGameID;
    pStatus->dw58 = 0;
    pStatus->dwPvPValue = 0;
    if (pObj->IsPC())
        pStatus->dw58 = pObj->GetJID();
}

// A new state of the index at the end of the hit's states.
Skill::sAbnormalStatus* NewState(Skill::sTargetHitResult* pHit, BYTE byIndex)
{
    Skill::sAbnormalStatus* pStatus = pHit->NewStatus();
    pStatus->SetIndex(byIndex);
    return pStatus;
}

// ---------------------------------------------------------------------------------------------
// The resist states: +0 the amount, +4 the chance (also +0x14 of fz / fb / es / bu), +8 a value.

enum RESIST_STATE
{
    RESIST_FZ, RESIST_FB, RESIST_ES, RESIST_BU, RESIST_PS, RESIST_ZB,
};

struct RESIST_STATE_INFO
{
    int     nPtr;           // SKILLPTR_*
    WORD    wResistParam;   // the target's resistance in percent
    WORD    wReduceParam;   // the target's flat reduction of the amount
    DWORD   dwRollKind;
    BYTE    byIndex;        // the status index
    DWORD   dwBit;          // the bit of the result
};

const RESIST_STATE_INFO g_aResistState[] =
{
    { SKILLPTR_fz, 27, 145, 1, 0, 0x01 },
    { SKILLPTR_fb, 28, 146, 2, 1, 0x02 },
    { SKILLPTR_es, 29, 147, 3, 3, 0x04 },
    { SKILLPTR_bu, 30, 148, 4, 2, 0x08 },
    { SKILLPTR_ps, 31, 149, 5, 4, 0x10 },
    { SKILLPTR_zb, 32, 150, 6, 5, 0x20 },
};

// One resist state: the attacker's roll on the chance (+ the target's parameter 169), the
// target's resistance, the amount less the target's reduction. TRUE when the state was added.
BOOL ApplyResistState(int nState, Skill::sTargetHitResult* pHit, CGObjChar* pTarget,
                      CGObjChar* pAttacker, const RefSkill* pSkill, int nBonus)
{
    const RESIST_STATE_INFO& info = g_aResistState[nState];
    const DWORD* pValue = pSkill->ParamValueAt(info.nPtr);
    CGObj* pTargetObj = GObj_Cast(pTarget);
    if (!pAttacker->m_SkillBlock.Roll(nBonus + pValue[1], StateRollFlags(info.dwRollKind)))
        return FALSE;
    int nResist = (int)pTargetObj->GetParam(info.wResistParam);
    if (nResist >= 100)
        return FALSE;
    int nAmount = (int)((double)(100 - nResist) / 100.0 * (double)pValue[0]);
    if (nState == RESIST_PS)
    {
        const DWORD* pRptu = pSkill->ParamValueAt(SKILLPTR_GET_RPTU);
        if (pRptu)
        {
            const DWORD* pParam = pAttacker->m_SkillBlock.FindParam(*pRptu);
            if (pParam)
                nAmount += pParam[1];
        }
    }
    nAmount -= (int)pTargetObj->GetParam(info.wReduceParam);
    if (nAmount <= 0)
        return FALSE;

    Skill::sAbnormalStatus* pStatus = NewState(pHit, info.byIndex);
    if (nState == RESIST_BU || nState == RESIST_PS)
        pStatus->dwInterval = StateInterval(pSkill);
    pStatus->byLevel = 0;
    pStatus->wLevel2 = (WORD)nAmount;
    switch (nState)
    {
    case RESIST_FZ:
    case RESIST_FB:
    case RESIST_ES:
        pStatus->dw14 = pValue[1];
        break;
    case RESIST_BU:
        pStatus->f20 = 1.0f;
        pStatus->dw14 = pValue[1];
        pStatus->w24 = (WORD)g_adwBurnValueByLevel[pValue[2]];
        break;
    }
    pStatus->dwDuration = GetSingleton_CFormulae()->GetCountCost(info.byIndex, pStatus->wLevel2);
    if (nState == RESIST_ES)
    {
        pStatus->dw28 = pValue[2];
    }
    else if (nState == RESIST_PS)
    {
        pStatus->dw38 = pValue[2];
        const DWORD* pRpdu = pSkill->ParamValueAt(SKILLPTR_GET_RPDU);
        if (pRpdu)
        {
            const DWORD* pParam = pAttacker->m_SkillBlock.FindParam(*pRpdu);
            if (pParam)
                pStatus->dw38 += pParam[1];
        }
    }
    SetStateSource(pStatus, pAttacker, pTarget);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// The level states: +0 the duration, +4 the chance, +8 the level, +0xC .. the values the
// status keeps (STATE_VALUE).

struct STATE_VALUE
{
    BYTE    byOffset;       // the DWORD of sAbnormalStatus, 0: none
    BYTE    byValue;        // the DWORD of the skill value
};

struct LEVEL_STATE_INFO
{
    int         nPtr;           // SKILLPTR_*
    int         nResist;        // CGCharSkillBlock::GetStatusResist index
    DWORD       dwRollKind;
    BYTE        byIndex;        // the status index
    DWORD       dwBit;
    BOOL        bInterval;      // a ticking state ('puls')
    BOOL        bOwnLevel;      // level 0 takes the attacker's (sl, st)
    STATE_VALUE aValue[3];
};

#define STATE_OFS(field) ((BYTE)FIELD_OFFSET(Skill::sAbnormalStatus, field))

enum { LEVEL_STATE_ST = 7 };

const LEVEL_STATE_INFO g_aLevelState[] =
{
    { SKILLPTR_se,    0,  7,  6, 0x00000040, FALSE, FALSE, { { 0, 0 } } },
    { SKILLPTR_rt,    1,  8,  7, 0x00000080, FALSE, FALSE, { { 0, 0 } } },
    { SKILLPTR_sl,    2,  9,  8, 0x00000100, FALSE, TRUE,  { { 0, 0 } } },
    { SKILLPTR_fe,    3, 10,  9, 0x00000200, FALSE, FALSE, { { 0, 0 } } },
    { SKILLPTR_my,    4, 11, 10, 0x00000400, TRUE,  FALSE, { { STATE_OFS(dw3C), 3 } } },
    { SKILLPTR_bl,    5, 12, 11, 0x00000800, TRUE,  FALSE,
      { { STATE_OFS(dw38), 3 }, { STATE_OFS(dw40), 4 } } },
    { SKILLPTR_dn,    6, 14, 13, 0x00002000, FALSE, FALSE, { { STATE_OFS(dw48), 3 } } },
    { SKILLPTR_st,    7, 15, 14, 0x00004000, FALSE, TRUE,  { { 0, 0 } } },
    { SKILLPTR_ds,    8, 17, 15, 0x00008000, TRUE,  FALSE, { { STATE_OFS(dw44), 3 } } },
    { SKILLPTR_ca,    9, 18, 16, 0x00010000, TRUE,  FALSE, { { 0, 0 } } },
    { SKILLPTR_cssr, 12, 19, 19, 0x00080000, FALSE, FALSE, { { STATE_OFS(dw38), 3 } } },
    { SKILLPTR_csit, 13, 20, 20, 0x00100000, FALSE, FALSE, { { STATE_OFS(dw38), 3 } } },
    { SKILLPTR_cspd, 10, 21, 17, 0x00020000, FALSE, FALSE, { { STATE_OFS(dw34), 3 } } },
    { SKILLPTR_csmd, 11, 22, 18, 0x00040000, FALSE, FALSE, { { STATE_OFS(dw34), 3 } } },
    { SKILLPTR_cshp, 14, 23, 21, 0x00200000, FALSE, FALSE,
      { { STATE_OFS(dw2C), 3 }, { STATE_OFS(dw34), 4 }, { STATE_OFS(dw38), 5 } } },
    { SKILLPTR_csmp, 15, 24, 22, 0x00400000, FALSE, FALSE,
      { { STATE_OFS(dw2C), 3 }, { STATE_OFS(dw34), 4 }, { STATE_OFS(dw38), 5 } } },
};

// The level of a state with an own level of 0: a siege object attacker's slot 405, else a
// tenth of the attacker's level.
int AttackerStateLevel(CGObjChar* pAttacker)
{
    CGObj* pObj = GObj_Cast(pAttacker);
    if (pObj->IsSiegeObjectType2())
        return ((CGObjSiegeObject*)pAttacker)->GetOwnerLevel();
    return pObj->GetLevel() / 10;
}

// The target's resistance lowers the chance: its value is halved once per level the skill is
// above the resistance's level.
int ResistedChance(CGObjChar* pTarget, int nResist, DWORD dwSkillLevel, int nChance, int nBonus)
{
    int nResistLevel;
    int nResistValue;
    int nItemResist;
    pTarget->m_SkillBlock.GetStatusResist(nResist, &nResistLevel, &nResistValue, &nItemResist);
    if (nResistLevel)
    {
        int nDiff = (int)dwSkillLevel - nResistLevel;
        while (nDiff > 0)
        {
            nResistValue /= 2;
            --nDiff;
        }
    }
    int nTotal = nBonus + nChance - nResistValue;
    if (nItemResist && nTotal > 0)
        nTotal = (int)((1.0 - (double)nItemResist / 100.0) * (double)nTotal);
    return nTotal;
}

// One level state: duration and chance fall with the level of the target above 10 * level
// (2.5 % / 5 % per level, at least half / a tenth of the base).
BOOL ApplyLevelState(int nState, Skill::sTargetHitResult* pHit, CGObjChar* pTarget,
                     CGObjChar* pAttacker, const RefSkill* pSkill, int nBonus, int nHas169)
{
    const LEVEL_STATE_INFO& info = g_aLevelState[nState];
    const DWORD* pValue = pSkill->ParamValueAt(info.nPtr);
    int nLevel = (int)pValue[2];
    if (info.bOwnLevel && !nLevel)
        nLevel = AttackerStateLevel(pAttacker);
    int nLevelDiff = GObj_Cast(pTarget)->GetLevel() - 10 * (nLevel + nHas169);
    if (nLevelDiff < 0)
        nLevelDiff = 0;
    int nDuration = (int)((1.0 - (double)nLevelDiff * 2.5 / 100.0) * (double)pValue[0]);
    float fChance = (float)pValue[1];
    int nChance = (int)((1.0 - (double)(5 * nLevelDiff) / 100.0) * fChance);
    int nMinDuration = (int)((double)pValue[0] * 0.5);
    int nMinChance = (int)(fChance * SKILL_STATE_MIN_CHANCE_RATE);
    if (nDuration < nMinDuration)
        nDuration = nMinDuration;
    if (nChance < nMinChance)
        nChance = nMinChance;
    int nTotal = ResistedChance(pTarget, info.nResist, pValue[2], nChance, nBonus);
    if (!pAttacker->m_SkillBlock.Roll(nTotal, StateRollFlags(info.dwRollKind)))
        return FALSE;

    Skill::sAbnormalStatus* pStatus = NewState(pHit, info.byIndex);
    if (info.bInterval)
        pStatus->dwInterval = StateInterval(pSkill);
    pStatus->wLevel2 = 0;
    pStatus->byLevel = (BYTE)nLevel;
    pStatus->dwDuration = (DWORD)nDuration;
    for (int i = 0; i < 3 && info.aValue[i].byOffset; ++i)
    {
        *(DWORD*)((BYTE*)pStatus + info.aValue[i].byOffset) = pValue[info.aValue[i].byValue];
    }
    SetStateSource(pStatus, pAttacker, pTarget);
    return TRUE;
}

// 'tb': the duration is one of the non-zero bytes of +0 (in seconds) at random, the chance as
// for the level states without the duration; +0xC (+ the attacker's 'TRAA' parameter) to
// +0x1C of the status.
BOOL ApplyStateTB(Skill::sTargetHitResult* pHit, CGObjChar* pTarget, CGObjChar* pAttacker,
                  const RefSkill* pSkill, int nBonus, int nHas169)
{
    const DWORD* pValue = pSkill->ParamValueAt(SKILLPTR_tb);
    int nLevelDiff = GObj_Cast(pTarget)->GetLevel() - 10 * (nHas169 + (int)pValue[2]);
    if (nLevelDiff < 0)
        nLevelDiff = 0;
    float fChance = (float)pValue[1];
    int nMinChance = (int)(fChance * SKILL_STATE_MIN_CHANCE_RATE);
    int nChance = (int)((1.0 - (double)(5 * nLevelDiff) / 100.0) * fChance);
    if (nChance < nMinChance)
        nChance = nMinChance;
    int nTotal = ResistedChance(pTarget, 16, pValue[2], nChance, nBonus);

    // ab[0 .. 3] the bytes of +0, ab[4 ..] the non-zero ones in order.
    BYTE ab[8];
    *(DWORD*)ab = pValue[0];
    *(DWORD*)(ab + 4) = 0;
    int nCount = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (ab[i])
            ab[4 + nCount++] = ab[i];
    }
    // A 'tb' whose +0 is 0 gives no state (the original divides by a count of 0).
    if (!nCount)
        return FALSE;
    BYTE byPick = (BYTE)(rand() % nCount + 4);
    if (!pAttacker->m_SkillBlock.Roll(nTotal, StateRollFlags(25)))
        return FALSE;

    Skill::sAbnormalStatus* pStatus = NewState(pHit, 0x18);
    pStatus->wLevel2 = 0;
    pStatus->dwDuration = 1000 * ab[byPick];
    pStatus->byLevel = (BYTE)pValue[2];
    pStatus->dw1C = pValue[3];
    const DWORD* pTraa = pSkill->ParamValueAt(SKILLPTR_GET_TRAA);
    if (pTraa)
    {
        const DWORD* pParam = pAttacker->m_SkillBlock.FindParam(*pTraa);
        if (pParam)
            pStatus->dw1C += pParam[1];
    }
    SetStateSource(pStatus, pAttacker, pTarget);
    return TRUE;
}

typedef std::vector<SKILLOBJ_TARGET> AttackTargetVector;

inline const DWORD* Shield_Pw(Skill::sSkillActor* pShield)
{
    return (pShield->pData->pSkill)->ParamValueAt(SKILLPTR_pw);
}

inline DWORD Shield_Capacity(Skill::sSkillActor* pShield)
{
    return pShield->pData->pProtectionWall->dwHitsLeft;
}

// The roll flags of a hit: the kind in the top byte, the skill ID below.
inline DWORD HitRollFlags(DWORD dwKind, const RefSkill* pSkill)
{
    return (pSkill->GetID() & 0xFFFFFF) | (dwKind << 24);
}

// The parameters that make a skill without 'att' / 'ck' still hit (the states, the absorbs,
// the threats), in the order the binary tests them; 'efr1' [1] 6 does too.
const int s_anNoAttackHitParam[] =
{
    SKILLPTR_fz, SKILLPTR_fb, SKILLPTR_es, SKILLPTR_bu, SKILLPTR_ps, SKILLPTR_zb,
    SKILLPTR_se, SKILLPTR_rt, SKILLPTR_sl, SKILLPTR_fe, SKILLPTR_my, SKILLPTR_bl,
    SKILLPTR_dn, SKILLPTR_st, SKILLPTR_ds, SKILLPTR_ca, SKILLPTR_cssr, SKILLPTR_csit,
    SKILLPTR_cspd, SKILLPTR_pdmg, SKILLPTR_pdm2, SKILLPTR_cshp, SKILLPTR_csmp, SKILLPTR_lfst,
    SKILLPTR_tb, SKILLPTR_csmd, SKILLPTR_dtnt, SKILLPTR_tant, SKILLPTR_dttp, SKILLPTR_tnt2,
};

BOOL HasNoAttackHit(const RefSkill* pSkill)
{
    for (size_t i = 0; i < sizeof(s_anNoAttackHitParam) / sizeof(s_anNoAttackHitParam[0]); ++i)
    {
        if (pSkill->ParamValueAt(s_anNoAttackHitParam[i]))
            return TRUE;
    }
    const DWORD* pEfr1 = pSkill->ParamValueAt(SKILLPTR_efr1);
    return pEfr1 && pEfr1[1] == 6;
}

// The fields of a new target hit result both the target's and its shield's get.
void InitTargetHit(Skill::sTargetHitResult* pHit, DWORD dwTargetID)
{
    pHit->dwTargetID = dwTargetID;
    pHit->byBlockRate = 0;
    pHit->byBlocked = 0;
    pHit->byHits = 0;
    pHit->dwDamage = 0;
    pHit->dw24 = 0;
    pHit->dw38 = 0;
    pHit->dw3C = 0;
    pHit->dw54 = 0;
    pHit->dw10 = 0;
}

// The damage kind of the target for a player caster (pHit->by05): 1 a 'msch' buff of the
// caster (block +0x1F0; 'msch' is read without a check), 3 a siege object / structure, 4 a
// weapon of type 0x8000, 2 a monster with a fixed damage, else 0.
BYTE GetDamageKind(CGObjChar* pCaster, CGObjChar* pTarget)
{
    CGObj* pTargetObj = GObj_Cast(pTarget);
    Skill::sSkillActor* pMschBuff = pCaster->m_SkillBlock.m_pTransformBuff;
    if (pMschBuff)
    {
        Skill::sSkillActorData* pActor = pMschBuff->pData;
        if (pActor && *(pActor->pSkill)->ParamValueAt(SKILLPTR_msch) == 1)
            return 1;
    }
    if (pTargetObj->IsSiegeStruct() == 1 || pTargetObj->IsSiegeObjectType2() == 1)
        return 3;
    WORD wType;
    if ((*pCaster->GetWeaponTypeID(&wType) & 0xF800) == 0x8000)
        return 4;
    if (pTargetObj->IsMonster()
        && GetSingleton_D6A9B4()->HasRefObj(pTargetObj->GetRefObjID()) == 1)
    {
        return 2;
    }
    return 0;
}

// The fixed damage of a monster target (a WORD).
inline DWORD FixedDamageOf(CGObjChar* pTarget)
{
    return GetSingleton_D6A9B4()->GetFixedDamage(GObj_Cast(pTarget)->GetRefObjID());
}

// (DWORD)(dwValue x dwPercent / 100) with the binary's 64-bit truncation.
inline DWORD PercentOf(DWORD dwValue, DWORD dwPercent)
{
    return (DWORD)(__int64)((double)(dwValue * dwPercent) / 100.0);
}

// The shield of the target takes the hit first (pShieldSingle, kind 7): its damage against the
// shield's 'pw' (also of the second skill, 'att' +0x10 percent), the capacity left. TRUE when
// the shield covers both the physical and the magical part ('pw' [0] bits 4 / 8): the hit
// itself is then void (kind 8). Else the shield's hit is void.
BOOL ShieldTakesHit(Skill::sTargetHitResult* pShieldHit, Skill::sSingleHitResult* pShieldSingle,
                    Skill::sSingleHitResult* pSingle, Skill::sSkillActor* pShield, CGObjChar* pCaster,
                    CGObjChar* pTarget, const RefSkill* pSkill, Skill::sSkillActorData* pParams,
                    const DWORD*& pdwShield)
{
    pdwShield = Shield_Pw(pShield);
    pShieldSingle->byFlags = pSingle->byFlags;
    pShieldSingle->byKind = 7;
    if (Shield_Capacity(pShield))
    {
        const FORMULA_DEFENCE* pDefence = (const FORMULA_DEFENCE*)pdwShield;
        CGCharSkillBlock& block = pCaster->m_SkillBlock;
        pShieldSingle->dwPhyDamage = GetSingleton_CFormulae()->CalcPhyDamageToObject(
            pSkill, pCaster, pTarget, pShieldSingle->byFlags,
            block.GetSkillMasteryLevel(pSkill), pDefence);
        int nMag = GetSingleton_CFormulae()->CalcMagDamageToObject(
            pSkill, pCaster, pTarget, pShieldSingle->byFlags,
            block.GetSkillMasteryLevel(pSkill), pDefence);
        pShieldSingle->dwMagDamage = nMag;
        pShieldSingle->dwDamage = pShieldSingle->dwPhyDamage + nMag;
        const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
        const RefSkill* pSecond = NULL;
        if (pAtt && pAtt[4] && pParams->pSecondSkill)
        {
            pSecond = pParams->pSecondSkill;
            int nPhy2 = GetSingleton_CFormulae()->CalcPhyDamageToObject(
                pSecond, pCaster, pTarget, pShieldSingle->byFlags,
                block.GetSkillMasteryLevel(pSkill), pDefence);
            int nMag2 = GetSingleton_CFormulae()->CalcMagDamageToObject(
                pSecond, pCaster, pTarget, pShieldSingle->byFlags,
                block.GetSkillMasteryLevel(pSkill), pDefence);
            pShieldSingle->dwMagDamage += nMag2;
            pShieldSingle->dwPhyDamage += nPhy2;
            pShieldSingle->dwDamage += PercentOf(nMag2 + nPhy2,
                                                 pSkill->ParamValueAt(SKILLPTR_att)[4]);
        }
        pShieldHit->dw10 = 1;
        pShieldHit->dwDamage += pShieldSingle->dwDamage;
        int nLeft = (int)(Shield_Capacity(pShield) - pShieldHit->dwDamage);
        pShieldSingle->wShieldLeft = (WORD)(nLeft < 0 ? 0 : nLeft);
        pShieldSingle->wShield1C = (WORD)Shield_Pw(pShield)[1];
        if (Shield_Capacity(pShield) <= pShieldHit->dwDamage)
            pShieldSingle->byKind |= 0x80;
        BOOL bPhyCovered = TRUE;
        BOOL bMagCovered = TRUE;
        pAtt = pSkill->ParamValueAt(SKILLPTR_att);
        if (pAtt)
        {
            if ((pAtt[0] & 4) && !(pdwShield[0] & 4))
                bPhyCovered = FALSE;
        }
        if ((pAtt && (pAtt[0] & 8)) || pSecond)
        {
            if (!(pdwShield[0] & 8))
                bMagCovered = FALSE;
        }
        if (bPhyCovered && bMagCovered)
        {
            pSingle->byKind = 8;
            return TRUE;
        }
    }
    pShieldSingle->byKind = 8;
    return FALSE;
}

// The physical / magical damage of the skill on the target (pSingle +0x28 / +0x24, the sum
// +0x20) for the damage kind 0: 'da' on a knocked down target, no physical part for a target
// of by04 1, the shield's 'pw' bits; the second skill ('att' +0x10 percent, its states); the
// status 7 ends on a magical part; 'lfst' replaces the sum, else 'pdmg' / 'pdm2' add to it,
// 'atca' raises it and the target's by05 percent scales it. bNoAttack: the skill has neither
// 'att' nor 'ck' (no damage formulae; only the normal path passes it).
void CalcSkillDamage(Skill::sTargetHitResult* pHit, Skill::sSingleHitResult* pSingle,
                     CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                     Skill::sSkillActorData* pParams, const SKILLOBJ_TARGET& target, Skill::sSkillActor* pShield,
                     const DWORD* pdwShield, BOOL bNoAttack)
{
    CGObj* pTargetObj = GObj_Cast(pTarget);
    CGCharSkillBlock& block = pCaster->m_SkillBlock;
    if (bNoAttack)
    {
        pSingle->dwPhyDamage = 0;
        pSingle->dwMagDamage = 0;
    }
    else
    {
        pSingle->dwPhyDamage = GetSingleton_CFormulae()->CalcPhyDamage(
            pSkill, pTarget, pSingle->byFlags, pCaster, block.GetSkillMasteryLevel(pSkill),
            pSkill);
        pSingle->dwMagDamage = GetSingleton_CFormulae()->CalcMagDamage(
            pSkill, pTarget, pSingle->byFlags, pCaster, block.GetSkillMasteryLevel(pSkill),
            pSkill);
        const DWORD* pDa = pSkill->ParamValueAt(SKILLPTR_da);
        if (pDa && pTargetObj->GetMotionState() == 8)
        {
            pSingle->dwPhyDamage = PercentOf(pDa[0], pSingle->dwPhyDamage);
            pSingle->dwMagDamage = PercentOf(pSkill->ParamValueAt(SKILLPTR_da)[0],
                                             pSingle->dwMagDamage);
        }
    }
    if (target.by04 == 1)
        pSingle->dwPhyDamage = 0;
    if (pShield)
    {
        if (Shield_Pw(pShield)[0] & 4)
            pSingle->dwPhyDamage = 0;
        if (Shield_Pw(pShield)[0] & 8)
            pSingle->dwMagDamage = 0;
    }
    pSingle->dwDamage = pSingle->dwPhyDamage + pSingle->dwMagDamage;

    const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
    const RefSkill* pSecond = pParams->pSecondSkill;
    if (pAtt && pAtt[4] && pSecond)
    {
        int nPhy2 = 0;
        int nMag2 = 0;
        int nSum2 = 0;
        if (!bNoAttack)
        {
            // The mastery level: at most 90, unless the second skill's is above 90 too.
            BYTE byLevel = block.GetSkillMasteryLevel(pSkill);
            if (byLevel > 90)
            {
                byLevel = 90;
                BYTE byLevel2 = block.GetSkillMasteryLevel(pSecond);
                if (byLevel2 > 90)
                    byLevel = byLevel2;
            }
            nPhy2 = GetSingleton_CFormulae()->CalcPhyDamage(pSecond, pTarget, pSingle->byFlags,
                                                            pCaster, byLevel, pSkill);
            nMag2 = GetSingleton_CFormulae()->CalcMagDamage(pSecond, pTarget, pSingle->byFlags,
                                                            pCaster, byLevel, pSkill);
            const DWORD* pDa = pSkill->ParamValueAt(SKILLPTR_da);
            if (pDa && pTargetObj->GetMotionState() == 8)
            {
                DWORD dwDa = pSkill->ParamValueAt(SKILLPTR_da)[0];
                nPhy2 = (int)PercentOf(dwDa, nPhy2);
                nMag2 = (int)PercentOf(dwDa, nMag2);
            }
            if (target.by04 == 1)
                nPhy2 = 0;
            if (pShield)
            {
                DWORD dwPw = Shield_Pw(pShield)[0];
                if (dwPw & 4)
                    nPhy2 = 0;
                if (dwPw & 8)
                    nMag2 = 0;
            }
            nSum2 = nPhy2 + nMag2;
        }
        pHit->dwStates |= pHit->ApplyAbnormalStates(pTarget, pCaster, pSecond, pdwShield);
        pSingle->dwPhyDamage += nPhy2;
        pSingle->dwMagDamage += nMag2;
        pSingle->dwDamage += PercentOf(nSum2, pSkill->ParamValueAt(SKILLPTR_att)[4]);
    }

    // A magical part ends the status 7 (mask bit 0x80).
    if (pSingle->dwMagDamage && (pTarget->m_AbnormalStatus.m_dwMask & 0x80))
        pTarget->m_AbnormalStatus.RemoveStatus(7);

    if (pSkill->ParamValueAt(SKILLPTR_lfst))
    {
        pSingle->dwDamage = GetSingleton_CFormulae()->CalcAbsorb(pSkill, pTarget, pCaster,
                                                                 target.by05);
        return;
    }
    if (pSkill->ParamValueAt(SKILLPTR_pdmg))
    {
        pSingle->dwDamage += GetSingleton_CFormulae()->CalcLevelReducedValue(
            pSkill->ParamValueAt(SKILLPTR_GET_SAAA), pTarget,
            (const int*)pSkill->ParamValueAt(SKILLPTR_pdmg), pCaster);
    }
    else if (pSkill->ParamValueAt(SKILLPTR_pdm2))
    {
        pSingle->dwDamage += GetSingleton_CFormulae()->GetMaxHPPercent(
            pTarget, pSkill->ParamValueAt(SKILLPTR_pdm2));
    }
    const DWORD* pAtca = pSkill->ParamValueAt(SKILLPTR_atca);
    if (pAtca && (pTarget->m_AbnormalStatus.m_dwMask & pAtca[0]))
    {
        pSingle->dwDamage = (DWORD)(__int64)(((double)pAtca[1] / 100.0 + 1.0)
                                             * (double)pSingle->dwDamage);
    }
    pSingle->dwDamage = PercentOf(pSingle->dwDamage, target.by05);
}

// A monster caster scales the damage by its class.
void ApplyMonsterClassFactor(Skill::sSingleHitResult* pSingle, CGObjChar* pCaster)
{
    if (GObj_Cast(pCaster)->IsMonster())
    {
        pSingle->dwDamage = (DWORD)(__int64)(pCaster->GetMonsterClassFactor()
                                             * (double)pSingle->dwDamage);
    }
}

// The new place of a knocked target: nDistance along the X / Z direction from the caster,
// from the target's place saved at the start of the target (vPlace / wRegion, updated).
void KnockTarget(Vector3* vPlace, WORD* pwRegion, CGObjChar* pCaster, CGObjChar* pTarget,
                 float fDistance)
{
    CGObj* pTargetObj = GObj_Cast(pTarget);
    CGObj* pCasterObj = GObj_Cast(pCaster);
    GOBJ_PLACE* pTargetPlace = &pTargetObj->GetPlace();
    GOBJ_PLACE* pCasterPlace = &pCasterObj->GetPlace();
    Vector3 vTo = { pTargetPlace->x, pTargetPlace->y, pTargetPlace->z };
    Vector3 vFrom = { pCasterPlace->x, pCasterPlace->y, pCasterPlace->z };
    WORD wTargetRegion;
    WORD wCasterRegion;
    const WORD* pTargetRegion = pTargetObj->GetRegionID(&wTargetRegion);
    const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
    Vector3 vDir;
    RegionID::GetOffset(&vDir, &vTo, &vFrom, pCasterRegion, pTargetRegion);
    vDir.y = 0.0f;
    vDir.Normalize();
    Vector3 vMove;
    vMove.x = (float)(vDir.x * fDistance);
    vMove.y = (float)(vDir.y * fDistance);
    vMove.z = (float)(fDistance * vDir.z);
    vPlace->x = vMove.x + vPlace->x;
    vPlace->y = vPlace->y + vMove.y;
    vPlace->z = vPlace->z + vMove.z;
    RegionID::Normalize(vPlace, pwRegion);
}

// The target moves (pHit +0x24 .. +0x3C, the move kind and time).
void SetTargetMove(Skill::sTargetHitResult* pHit, const Vector3* vPlace, WORD wRegion,
                   BYTE byMoveKind)
{
    pHit->fX = vPlace->x;
    pHit->dw24 = 1;
    pHit->wRegionID = wRegion;
    pHit->fY = vPlace->y;
    pHit->dw38 = 1;
    pHit->dw3C = 1;
    pHit->fZ = vPlace->z;
    pHit->byMoveKind = byMoveKind;
    pHit->by45 = 0;
}

// ---------------------------------------------------------------------------------------------
// The result of the attack (sub_593800).


// The damage return block of a target hit goes to the skill block (+0x280) of the character it
// names, or back to its pool when that character is gone; the hit's pointer is cleared.
void DeliverDamageReturn(Skill::sDamageReturnData** ppData)
{
    if (!*ppData)
        return;
    CGObjChar* pChar = CGame::FindObjectByID((*ppData)->dwTargetID);
    if (pChar)
        pChar->m_SkillBlock.AddDamageReturn(*ppData);
    else
        Skill::sDamageReturnData::Delete(ppData);
    *ppData = NULL;
}

// The 'dmgt' share of the damage (+0 HP, +4 MP percent); both are capped by the target's HP.
int DrainShare(DWORD dwPercent, DWORD dwDamage, CGObjChar* pTarget)
{
    int nShare = (int)((double)dwPercent / 100.0 * (double)dwDamage);
    if (nShare > pTarget->GetCurHP())
        nShare = pTarget->GetCurHP();
    return nShare;
}

// The records of the map +0xAA4 (0x4C bytes, a code name at +4).
typedef RefGameWorldNPCEntry REF_AA4_RECORD;

typedef std::map<std::string, std::vector<REF_AA4_RECORD> > RefAA4Map;

// CompareStringA(0x400, dwFlags) == CSTR_EQUAL, the length of psz2 taken first.
inline BOOL IsSameString(const char* psz1, const char* psz2, DWORD dwFlags)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, dwFlags, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

}  // namespace

// sub_589D20
BOOL RefSkill::IsHurting() const
{
    if (SkillDword(this, 263))
        return FALSE;
    for (size_t i = 0; i < sizeof(s_anAttackParam) / sizeof(s_anAttackParam[0]); ++i)
    {
        if (SkillDword(this, s_anAttackParam[i]))
            return TRUE;
    }
    return FALSE;
}

// sub_589EE0
BOOL RefSkill::PiercesShield() const
{
    return SkillDword(this, 146) || SkillDword(this, 256) || SkillDword(this, 141)
        || SkillDword(this, 142);
}

// sub_589F10
BOOL RefSkill::HasStateEffect() const
{
    if (SkillDword(this, 140))
        return FALSE;
    for (size_t i = 0; i < sizeof(s_anStateParam) / sizeof(s_anStateParam[0]); ++i)
    {
        if (SkillDword(this, s_anStateParam[i]))
            return TRUE;
    }
    return FALSE;
}

// SkillActionHandler (0x589B50)
int SkillActionHandler(int nEvent, CGObjChar* pChar, Skill::sSkillActor* pAction)
{
    if (!pAction)
    {
        // nullsub_1: the debug trace of the original.
        return 1;
    }
    CGObj* pObj = GObj_Cast(pChar);
    if (g_bLogDeadSkill)
    {
        LogPrintf(0x3000000, "SkillActionHandler() [target:%s]",
                  pObj->m_pRecord->m_pRefObj->CodeName128.c_str());
    }
    const RefSkill* pSkill = pAction->pData->pSkill;
    g_dwSkillActionKind = SkillRow(pSkill)->Param[0];
    if (g_dwSkillActionKind == 4)
    {
        if (!nEvent)
        {
            if (pObj->IsPC())
                ((CGObjPC*)pChar)->Disconnect(4);
            LogPrintf(0x2000001, "Macro Detected! Skill ID: %d, CharName:%s Handler(%d:%d)",
                      SkillRow(pAction->pData->pSkill)->ID, pObj->GetCharName(),
                      g_dwSkillActionKind, 0);
            return 2;
        }
    }
    else if (g_dwSkillActionKind != 3 && g_dwSkillActionKind >= 7)
    {
        goto NoHandler;
    }
    {
        SKILL_ACTION_HANDLER pfnHandler = g_apfnSkillActionHandler[g_dwSkillActionKind];
        if (pfnHandler)
            return pfnHandler(nEvent, pChar, pAction, 0);
    }
NoHandler:
    if (pObj->IsPC())
        ((CGObjPC*)pChar)->Disconnect(4);
    LogPrintf(0x2000001, "ActionList empty! Action ID: %d, CharName:%s", g_dwSkillActionKind,
              pObj->GetCharName());
    return 2;
}

// sub_589C60
int CGObjChar::IsMercenarySiegeOrMonster()
{
    CGObj* pObj = GObj_Cast(this);
    // NULL gives 0 (the original checks it only in the first test and goes on to slot 242).
    if (!pObj)
        return 0;
    if (pObj->IsMercenary())
        return 1;
    if (pObj->IsSiegeObjectType1())
        return 1;
    if (pObj->IsSiegeObjectType4())
        return 1;
    if (pObj->IsSiegeObjectType3())
        return 1;
    int nResult = pObj->IsMonster();
    if (nResult)
        return 1;
    return nResult;
}

// sub_589CC0
int CGObjChar::IsAliveSiegeOrMonster()
{
    CGObj* pObj = GObj_Cast(this);
    // As sub_589C60.
    if (!pObj)
        return 0;
    if (pObj->GetLifeState() == 1 && pObj->IsSiegeObjectType1())
        return 1;
    if (pObj->IsSiegeObjectType4())
        return 1;
    if (pObj->IsSiegeObjectType3())
        return 1;
    int nResult = pObj->IsMonster();
    if (nResult)
        return 1;
    return nResult;
}

// The chain candidates of kind 6 (0xCE2688).
std::vector<CGObjChar*> g_vecSkillChain;

// sub_58A020 (__cdecl)
DWORD SkillArea_CollectAroundCaster(CGObjChar* pCaster, CGObjChar* pExcluded,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag)
{
    if (GObj_Cast(pCaster)->IsMonster())
    {
        SkillTargetVector& vec = pTargetBlock->vecTargets;
        vec.erase(vec.begin(), vec.end());
    }
    DWORD dwResult;
    CollectTargets(pCaster, pExcluded, pSkill, pTargetBlock, pArea, byFlag, GObj_Cast(pCaster),
                   AreaDistanceRange(pCaster, pArea, GObj_Cast(pCaster)), FALSE, &dwResult);
    return dwResult;
}

// sub_58A7C0 (__cdecl): pTarget is the centre and is not taken itself.
DWORD SkillArea_CollectAroundTarget(CGObjChar* pCaster, CGObjChar* pTarget,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag)
{
    if (!pTarget)
        return 0;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    if (vec.size() > 1)
        return (DWORD)vec.size();
    if (pSkill->ParamValueAt(SKILLPTR_dtnt) && GObj_Cast(pTarget)->IsPC())
        vec.clear();
    DWORD dwResult;
    CollectTargets(pCaster, pTarget, pSkill, pTargetBlock, pArea, byFlag, GObj_Cast(pTarget),
                   AreaDistanceRange(pCaster, pArea, GObj_Cast(pTarget)), TRUE, &dwResult);
    return dwResult;
}

// sub_58BEF0: the party list is the std::list of the members (+0x14 of the party; a member's
// info +4 starts with the JID).
DWORD SkillArea_CollectParty(CGObjChar* pCaster, CGObjChar* pExcluded, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag)
{
    CGObj* pCasterObj = GObj_Cast(pCaster);
    if (!pCasterObj->IsPC())
        return 0;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    if (pArea->dwFlags & SKILL_AREA_CASTER)
    {
        SKILLOBJ_TARGET target;
        target.dwGameID = pCasterObj->m_dwGameID;
        target.by04 = byFlag;
        target.by05 = 100;
        vec.push_back(target);
    }
    if (!static_cast<CGObjPC*>(pCasterObj)->GetPartyID())
        return 0;
    PartyMemberList& members = ((CParty*)static_cast<CGObjPC*>(pCaster)->GetParty())->m_listMember;
    for (PartyMemberList::iterator it = members.begin(); it != members.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pMember)
            continue;
        CGObj* pMemberObj = GObj_Cast(pMember);
        if (pMemberObj == pCasterObj)
            continue;
        if (!pSkill->ParamValueAt(SKILLPTR_resu) && pMemberObj->GetLifeState() != 1)
            continue;
        WORD wMemberRegion;
        WORD wCasterRegion;
        const WORD* pMemberRegion = pMemberObj->GetRegionID(&wMemberRegion);
        const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
        if (!RegionID::IsNear(pCasterRegion, pMemberRegion))
            continue;
        GOBJ_POSITION posCaster;
        GOBJ_POSITION posMember;
        DWORD dwCasterWorld = *(DWORD*)pCasterObj->GetWorldID(&posCaster);
        if (dwCasterWorld != *(DWORD*)pMemberObj->GetWorldID(&posMember))
            continue;
        Vector3 vTo = { PlaceOf(pMemberObj)->x, PlaceOf(pMemberObj)->y, PlaceOf(pMemberObj)->z };
        Vector3 vFrom = { PlaceOf(pCasterObj)->x, PlaceOf(pCasterObj)->y,
                           PlaceOf(pCasterObj)->z };
        WORD wMemberRegion2;
        WORD wCasterRegion2;
        const WORD* pMemberRegion2 = pMemberObj->GetRegionID(&wMemberRegion2);
        const WORD* pCasterRegion2 = pCasterObj->GetRegionID(&wCasterRegion2);
        Vector3 vOffset;
        RegionID::GetOffset(&vOffset, &vTo, &vFrom, pCasterRegion2, pMemberRegion2);
        if ((double)pArea->dwRadius >= vOffset.Length())
        {
            SKILLOBJ_TARGET target;
            target.dwGameID = pMemberObj->m_dwGameID;
            target.by04 = byFlag;
            target.by05 = 100;
            vec.push_back(target);
        }
    }
    // The original returns the head of the member list (never 0).
    return 1;
}

// sub_58AF60: the x87 order of the original is kept (the squares, the sums, the float stores).
BOOL SkillArea_IsInLine(CGObjChar* pCaster, CGObjChar* pTarget, float fDirX, float fDirY,
                        float fDirZ, int nWidth)
{
    CGObj* pCasterObj = GObj_Cast(pCaster);
    CGObj* pTargetObj = GObj_Cast(pTarget);
    Vector3 vTo = { PlaceOf(pTargetObj)->x, PlaceOf(pTargetObj)->y, PlaceOf(pTargetObj)->z };
    Vector3 vFrom = { PlaceOf(pCasterObj)->x, PlaceOf(pCasterObj)->y, PlaceOf(pCasterObj)->z };
    WORD wTargetRegion;
    WORD wCasterRegion;
    const WORD* pTargetRegion = pTargetObj->GetRegionID(&wTargetRegion);
    const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &vTo, &vFrom, pCasterRegion, pTargetRegion);
    vOffset.y = 0.0f;
    float fSquare = vOffset.x * vOffset.x + 0.0f * 0.0f + vOffset.z * vOffset.z;
    float fDistance = (float)sqrt((double)fSquare);
    float fDirSquare = fDirY * fDirY + fDirX * fDirX + fDirZ * fDirZ;
    float fDirLength = (float)sqrt((double)fDirSquare);
    double dReach = (double)(int)pCaster->GetBCRadius() + fDirLength;
    double dDistance = fDistance;
    if ((double)(int)pTarget->GetBCRadius() + dReach < dDistance)
        return FALSE;
    Vector3 vDir = { fDirX, fDirY, fDirZ };
    vDir.Normalize();
    float fSavedDistance = fDistance;
    vOffset.Normalize();
    float fDot = vDir.x * vOffset.x + vDir.y * vOffset.y + vDir.z * vOffset.z;
    if (fDot < -1.0f)
        fDot = -1.0f;
    else if (!(fDot < 1.0f))
        fDot = 1.0f;
    float fAngle = (float)acos((double)fDot);
    float fSide = (float)(sin((double)fAngle) * fSavedDistance);
    DWORD dwWidth = (DWORD)(pTarget->GetBCRadius() + nWidth);
    return fSide < (double)dwWidth;
}

// sub_58C0E0
BOOL SkillArea_HasLowerHPRate(CGObjChar* pChar, CGObjChar* pOther)
{
    int nHP = pChar->GetCurHP();
    double dRate = (double)nHP / (double)pChar->GetMaxHP() * 100.0;
    int nOtherHP = pOther->GetCurHP();
    return (double)nOtherHP / (double)pOther->GetMaxHP() * 100.0 > dRate;
}

// sub_58B160
DWORD SkillArea_CollectLine(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                            Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag)
{
    if (!pTarget)
        return 0;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    if (vec.size() > 1)
        return 0;
    CGObj* pCasterObj = GObj_Cast(pCaster);
    Vector3 vDir;
    if (!(pTargetBlock->byFlag & 0x40))
    {
        CGObj* pTargetObj = GObj_Cast(pTarget);
        Vector3 vTo = { PlaceOf(pTargetObj)->x, PlaceOf(pTargetObj)->y,
                         PlaceOf(pTargetObj)->z };
        Vector3 vFrom = { PlaceOf(pCasterObj)->x, PlaceOf(pCasterObj)->y,
                           PlaceOf(pCasterObj)->z };
        WORD wTargetRegion;
        WORD wCasterRegion;
        const WORD* pTargetRegion = pTargetObj->GetRegionID(&wTargetRegion);
        const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
        RegionID::GetOffset(&vDir, &vTo, &vFrom, pCasterRegion, pTargetRegion);
    }
    else
    {
        // The point of the block (+0x2C region, +0x30 position); the target takes part.
        pTarget = NULL;
        vec.clear();
        Vector3 vFrom = { PlaceOf(pCasterObj)->x, PlaceOf(pCasterObj)->y,
                           PlaceOf(pCasterObj)->z };
        WORD wCasterRegion;
        const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
        RegionID::GetOffset(&vDir, &pTargetBlock->place.pos, &vFrom, pCasterRegion,
                         &pTargetBlock->place.wRegionID);
    }
    vDir.y = 0.0f;
    vDir.Normalize();
    WORD wRange = (WORD)pSkill->Action_Range;
    if (!wRange)
        wRange = pCaster->GetDefaultRange();
    float fRange = (float)(int)wRange;
    vDir.x = vDir.x * fRange;
    vDir.y = fRange * vDir.y;
    vDir.z = fRange * vDir.z;
    DWORD dwResult;
    CollectTargets(pCaster, pTarget, pSkill, pTargetBlock, pArea, byFlag, pCasterObj,
                   AreaLineRange(pCaster, &vDir, pArea), FALSE, &dwResult);
    return 0;
}

// sub_58B870
DWORD SkillArea_CollectLineToTarget(CGObjChar* pCaster, CGObjChar* pTarget,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag)
{
    if (!pTarget)
        return 0;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    if (vec.size() > 1)
        return 0;
    CGObj* pCasterObj = GObj_Cast(pCaster);
    CGObj* pTargetObj = GObj_Cast(pTarget);
    Vector3 vTo = { PlaceOf(pTargetObj)->x, PlaceOf(pTargetObj)->y, PlaceOf(pTargetObj)->z };
    Vector3 vFrom = { PlaceOf(pCasterObj)->x, PlaceOf(pCasterObj)->y, PlaceOf(pCasterObj)->z };
    WORD wTargetRegion;
    WORD wCasterRegion;
    const WORD* pTargetRegion = pTargetObj->GetRegionID(&wTargetRegion);
    const WORD* pCasterRegion = pCasterObj->GetRegionID(&wCasterRegion);
    Vector3 vDir;
    RegionID::GetOffset(&vDir, &vTo, &vFrom, pCasterRegion, pTargetRegion);
    DWORD dwResult;
    CollectTargets(pCaster, pTarget, pSkill, pTargetBlock, pArea, byFlag, pTargetObj,
                   AreaLineRange(pCaster, &vDir, pArea), FALSE, &dwResult);
    return 0;
}

// sub_58C170: the candidates leave g_vecSkillChain only when the first target is chosen; the
// later ones (and the ones beyond the reach) are set to NULL.
DWORD SkillArea_CollectChain(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag)
{
    CGObj* pCasterObj = GObj_Cast(pCaster);
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    int nCount = (int)pArea->dwMaxCount;
    g_vecSkillChain.erase(g_vecSkillChain.begin(), g_vecSkillChain.end());
    BYTE byShare = (BYTE)(100 - (BYTE)pArea->dw10);
    float fReach = (float)((double)(nCount + 1) * (double)pArea->dwRadius);
    if (fReach > 450.0)
        fReach = 450.0f;
    BOOL bParty = FALSE;
    DWORD dwFlags = pArea->dwFlags;
    if (dwFlags == 4 || dwFlags == 5)
    {
        if (dwFlags & SKILL_AREA_CASTER)
            g_vecSkillChain.push_back(pCaster);
        BYTE* pParty = static_cast<CGObjPC*>(pCaster)->GetParty();
        if (pParty)
        {
            PartyMemberList& members = ((CParty*)pParty)->m_listMember;
            for (PartyMemberList::iterator it = members.begin(); it != members.end(); ++it)
            {
                CGObjChar* pMember = (CGObjChar*)CGame::FindPCByJID((*it)->m_Info.m_dwID);
                if (pMember && pMember != pCaster && pMember != pTarget
                    && GObj_Cast(pMember)->GetLifeState() == 1)
                {
                    g_vecSkillChain.push_back(pMember);
                }
            }
        }
    }
    else
    {
        if (!pTarget)
            return dwFlags;
        if (vec.size() > 1)
            return (DWORD)vec.size();
        GOBJ_PLACE place = *PlaceOf(GObj_Cast(pTarget));
        SkillCells_Reserve();
        GOBJ_POSITION pos;
        CMap::CollectCells(&g_vecSkillCells, &place, (const DWORD*)pCasterObj->GetWorldID(&pos),
                         fReach);
        for (DWORD i = 0; !g_vecSkillCells.empty() && i < g_vecSkillCells.size(); ++i)
        {
            void* pCell = g_vecSkillCells[i];
            LayerPCMap::iterator itChar;
            LayerObjMap::iterator itObj;
            DWORD dwChars;
            DWORD dwObjs;
            ((CMsgBlock*)pCell)->GetObjLayerPCs(pCasterObj, &itChar, &dwChars);
            ((CMsgBlock*)pCell)->GetObjLayerObjs(pCasterObj, &itObj, &dwObjs);
            for (DWORD n = 0; n < dwChars; ++n, ++itChar)
            {
                CGObj* pObj = itChar->second;
                if (pObj == GObj_Cast(pTarget) || pObj->GetLifeState() != 1)
                    continue;
                if (pObj == pCasterObj && pTarget != pCaster)
                {
                    if (dwFlags & SKILL_AREA_CASTER)
                        g_vecSkillChain.push_back((CGObjChar*)pObj);
                    continue;
                }
                if (IsChainCandidate(pCaster, (CGObjChar*)pObj, pSkill, dwFlags, &bParty))
                    g_vecSkillChain.push_back((CGObjChar*)pObj);
            }
            if (!(dwFlags & SKILL_AREA_OBJECTS))
                continue;
            for (DWORD n = 0; n < dwObjs; ++n, ++itObj)
            {
                CGObj* pObj = itObj->second;
                if (!pObj->IsChar() || pObj == pCasterObj || pObj == GObj_Cast(pTarget)
                    || pObj->GetLifeState() != 1 || pObj->GetRefObjID() == g_dwAutoMobRefObjID
                    || pObj->IsSilkPet())
                {
                    continue;
                }
                BOOL bRel;
                if (pSkill->IsHurting())
                {
                    bRel = pCaster->m_SkillBlock.IsAttackableTarget((CGObjChar*)pObj);
                }
                else
                {
                    if (!pSkill->ParamValueAt(SKILLPTR_dtnt))
                        continue;
                    bRel = pObj->IsMonster();
                }
                if (bRel)
                    g_vecSkillChain.push_back((CGObjChar*)pObj);
            }
        }
    }

    if (pSkill->ParamValueAt(SKILLPTR_eshp) && !pTarget)
    {
        // The first target: the lowest HP rate within the radius of the caster.
        if (g_vecSkillChain.empty())
            return 0;
        std::sort(g_vecSkillChain.begin(), g_vecSkillChain.end(), SkillArea_HasLowerHPRate);
        std::vector<CGObjChar*>::iterator it = g_vecSkillChain.begin();
        for (;; ++it)
        {
            if (it == g_vecSkillChain.end())
                return 0;
            float fSquare = OffsetSquare(GObj_Cast(*it), pCasterObj);
            if ((double)pArea->dwRadius >= sqrt((double)fSquare))
                break;
        }
        pTarget = *it;
        g_vecSkillChain.erase(it);
        PushTarget(vec, GObj_Cast(pTarget), byFlag, 100);
    }
    if (!pTarget)
        return 0;

    // Every further target is the nearest candidate to the first one.
    for (int n = 0; n < nCount - 1; ++n)
    {
        float fBest = 10000.0f;
        std::vector<CGObjChar*>::iterator itEnd = g_vecSkillChain.end();
        std::vector<CGObjChar*>::iterator itBest = itEnd;
        for (std::vector<CGObjChar*>::iterator it = g_vecSkillChain.begin(); it != itEnd; ++it)
        {
            if (!*it)
                continue;
            float fDistance = (float)sqrt((double)OffsetSquare(GObj_Cast(*it),
                                                               GObj_Cast(pTarget)));
            if (fReach >= (double)fDistance)
            {
                if ((double)pArea->dwRadius >= fDistance && fBest > fDistance)
                {
                    fBest = fDistance;
                    itBest = it;
                }
            }
            else
            {
                *it = NULL;
            }
        }
        if (itBest == g_vecSkillChain.end())
            return 0;
        AddTarget(vec, GObj_Cast(*itBest), byFlag, &byShare, pArea);
        *itBest = NULL;
    }
    return 0;
}

// sub_58CA60. eax after the member loop: what the iterator increment (sub_550400) left (the
// address of the local iterator); 0 here.
DWORD SkillArea_CollectSquad(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag)
{
    DWORD dwResult = (DWORD)GObj_Cast(pCaster)->IsMonster();
    if (!dwResult || !pTarget)
        return dwResult;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    vec.clear();
    if (pArea->dwFlags & SKILL_AREA_CASTER)
        PushTarget(vec, GObj_Cast(pCaster), byFlag, 100);
    DWORD dwTargetID = GObj_Cast(pTarget)->m_dwGameID;
    AI::CSquad* pSquad = GetSingleton_CGameAI()->m_pSquadManager->FindSquad(dwTargetID);
    if (!pSquad)
        return 0;
    DWORD dwCount = (DWORD)pSquad->m_mapMember.size();
    if (!dwCount)
        return (DWORD)(DWORD_PTR)&pSquad->m_mapMember;
    std::map<DWORD, AI::CTactics*>::iterator it = pSquad->m_mapMember.begin();
    for (DWORD n = 0; n < dwCount; ++n, ++it)
    {
        CGObjChar* pMember = it->second->m_pOwner;
        if (pMember != pCaster && GObj_Cast(pMember)->IsMonster())
            PushTarget(vec, GObj_Cast(pMember), byFlag, 100);
    }
    return 0;
}

// sub_58CB70. A kind outside 1 .. 7 is asserted and answers 0x3006 (the original still calls
// the table: kind 0 is the DWORD 1 at 0xC63F60).
WORD SKILL_AREA::CollectTargets(CGObjChar* pCaster, Skill::sSkillPreEngageData* pTargetBlock, const RefSkill* pSkill,
                                BYTE byFlag) const
{
    if (dw04 > 7)
        BSAssertFail();
    if (!pSkill)
        return 0x3006;
    pTargetBlock->dwMainTargetID = 0;
    CGObjChar* pTarget = NULL;
    SkillTargetVector& vec = pTargetBlock->vecTargets;
    if (!vec.empty())
    {
        CGObjChar* pObj = CGame::FindObjectByID(vec[0].dwGameID);
        if (pObj && GObj_Cast(pObj)->IsChar())
        {
            pTarget = pObj;
            pTargetBlock->dwMainTargetID = GObj_Cast(pObj)->m_dwGameID;
        }
    }
    int nKind = (int)dw04;
    if (nKind != 5 && nKind != 6)
    {
        if (dwFlags == 4 || dwFlags == 5)
            nKind = 5;
    }
    if (pCaster && GObj_Cast(pCaster)->IsPC() == 1)
    {
        DWORD dwSkillID = pSkill->GetID();
        if (pCaster->m_SkillBlock.m_dwLastSkillID != dwSkillID)
            pCaster->m_SkillBlock.m_dwLastSkillID = dwSkillID;
    }
    if (nKind <= 0 || nKind > 7)
    {
        BSAssertFail();
        return 0x3006;
    }
    g_apfnSkillAreaCollect[nKind](pCaster, pTarget, pSkill, pTargetBlock, this, byFlag);
    return 0;
}

// sub_58CC70 (__cdecl). The target vector is walked with checked iterators (Xinvarg / Xran).
// The relation part reads the out values of CGObjPC::GetRelationMask in the binary's order.
WORD Skill_CheckTargets(CGObjChar* pChar, Skill::sSkillPreEngageData* pBlock,
                        const RefSkill* pSkill)
{
    if (!pSkill)
        return 0x3003;
    if (pBlock->byFlag & 1)
    {
        if (pBlock->vecTargets.empty())
            return 0x3006;
        DWORD dwSleepSource = 0;
        if (pChar->m_AbnormalStatus.m_dwMask & 0x200)
        {
            sGCharAbnormalStatus status(pChar->m_AbnormalStatus.m_aStatus[9]);
            if (status.byActive)
                dwSleepSource = status.dwCasterID;
        }
        for (std::vector<SKILLOBJ_TARGET>::iterator it = pBlock->vecTargets.begin();
             it != pBlock->vecTargets.end(); ++it)
        {
            DWORD dwTargetID = it->dwGameID;
            CGObjChar* pTargetChar = CGame::FindObjectByID(dwTargetID);
            if (!pTargetChar || Obj(pTargetChar)->IsSilkPet())
                return 0x3006;
            WORD wTargetRegion;
            WORD wCharRegion;
            const WORD* pTargetRegion = Obj(pTargetChar)->GetRegionID(&wTargetRegion);
            const WORD* pCharRegion = Obj(pChar)->GetRegionID(&wCharRegion);
            if (!RegionID::IsNear(pCharRegion, pTargetRegion))
                return 0x3006;
            if (!Obj(pTargetChar)->IsChar())
            {
                if (Row(pSkill)->Target_Required && Row(pSkill)->TargetType_Animal)
                    return 0x3006;
                continue;
            }
            if (dwSleepSource == dwTargetID)
                return 0x3006;
            if (!Row(pSkill)->TargetEtc_SelectDeadBody)
            {
                if (!Ptr(pSkill, SKILLPTR_resu)
                    && (Obj(pTargetChar)->GetLifeState() == 2
                        || Obj(pTargetChar)->GetLifeState() == 3))
                {
                    return 0x3006;
                }
                if (Obj(pTargetChar)->IsSiegeStruct())
                {
                    if (((CGObjSiegeStruct*)pTargetChar)->GetState())
                        return 0x3006;
                    if (Obj(pChar)->IsPC() == 1)
                    {
                        DWORD dwSkillID = (DWORD)Row(pSkill)->ID;
                        if (pChar->m_SkillBlock.GetBasicAttackSkillID() != dwSkillID
                            && !Row(pSkill)->TargetType_Building)
                        {
                            return 0x3006;
                        }
                        pChar->m_SkillBlock.m_dwLastSkillID = dwSkillID;
                    }
                    if (!Obj(pTargetChar)->IsSiegeStructType6()
                        && !Obj(pTargetChar)->IsSiegeStructType5()
                        && !Obj(pTargetChar)->GetCurHP())
                    {
                        return 0x3006;
                    }
                }
                else if (Obj(pTargetChar)->IsSiegeObjectType2() == 1
                         && Obj(pChar)->IsPC() == 1)
                {
                    DWORD dwSkillID = (DWORD)Row(pSkill)->ID;
                    if (pChar->m_SkillBlock.GetBasicAttackSkillID() != dwSkillID)
                        return 0x3006;
                    pChar->m_SkillBlock.m_dwLastSkillID = dwSkillID;
                }
            }
            if (pSkill->IsHurting())
            {
                DWORD dwError = 0;
                if (!pChar->CheckAttackable((INT_PTR)pTargetChar, 0,
                                            (INT_PTR)&dwError))
                {
                    return (WORD)dwError;
                }
            }
            if (!Skill_IsValidTarget(pChar, pTargetChar, pSkill))
                return 0x3006;
            if (pChar->m_AbnormalStatus.m_dwMask & 0x200)
            {
                sGCharAbnormalStatus status(pChar->m_AbnormalStatus.m_aStatus[9]);
                if (CGame::FindObjectByID(status.dwCasterID) == pTargetChar)
                    return 0x3006;
            }
            Skill::sSkillActor* pHitmBuff = pChar->m_SkillBlock.m_pHitmBuff;
            if (pHitmBuff && pHitmBuff->pData->dwCasterID != dwTargetID)
                return 0x3006;
            if (Obj(pTargetChar)->IsCOS() && !COSOwnerOf(pTargetChar))
                BSAssertFail();
            if (Obj(pTargetChar)->IsPC() || (Obj(pTargetChar)->IsCOS() && COSOwnerOf(pTargetChar)))
            {
                if (Obj(pChar)->IsPC() && pChar != pTargetChar && !pChar->IsGM())
                {
                    WORD wError = CheckPKRelation(pChar, pTargetChar, pSkill);
                    if (wError)
                        return wError;
                }
                // 'resu': the target's level must not exceed its first value.
                const DWORD* pResu = Ptr(pSkill, SKILLPTR_resu);
                if (pResu && Obj(pChar)->IsPC() && *pResu
                    && (DWORD)Obj(pTargetChar)->GetLevel() > *pResu)
                {
                    return 0x3012;
                }
            }
            const DWORD* pReqa = Ptr(pSkill, SKILLPTR_reqa);
            if (pReqa && Obj(pTargetChar)->GetMotionState() != 8
                && !(pTargetChar->m_AbnormalStatus.m_dwMask & *pReqa))
            {
                return 0x3006;
            }
            const BYTE* pReqc = (const BYTE*)Ptr(pSkill, SKILLPTR_reqc);
            if (pReqc)
            {
                if ((pReqc[0] & 1) && Obj(pTargetChar)->GetMotionState() != 8)
                    return 0x3006;
                // BUILD: the second line of the condition was lost in restructure R4a (375c825);
                // restored from SkillEngage.cpp of f992bba^.
                if ((*(const BYTE*)Ptr(pSkill, SKILLPTR_reqc) & 8)
                    && static_cast<CGObjPC*>(Obj(pChar))->GetPartyID() !=
                           static_cast<CGObjPC*>(Obj(pTargetChar))->GetPartyID())
                {
                    return 0x3006;
                }
            }
            const DWORD* pMsch = Ptr(pSkill, SKILLPTR_msch);
            if (pMsch && pMsch[0] == 2)
            {
                if (Obj(pTargetChar)->IsPC())
                {
                    CGItem* pItem = pTargetChar->GetInventoryItem(8);
                    if (pItem && GObj_Cast(pItem)->IsJobSuit())
                        return 0x3039;
                    if (((CGObjPC*)pTargetChar)->IsInFreeBattleTeam())
                        return 0x3039;
                }
                if (Ptr(pSkill, SKILLPTR_msch)[1] < (DWORD)Obj(pTargetChar)->GetLevel())
                    return 0x3035;
                if (Obj(pTargetChar)->IsPC()
                    && (pTargetChar->IsGM() || Obj(pTargetChar)->m_pLifeState[0x0C] == 2))
                {
                    return 0x3039;
                }
            }
            if (Ptr(pSkill, SKILLPTR_lnks))
            {
                WORD wError = pChar->m_SkillBlock.CheckPartyLink(pSkill, pTargetChar);
                if (wError)
                    return wError;
            }
            if (pChar == pTargetChar && pChar->m_SkillBlock.m_pCasting)
            {
                Skill::sSkillActorData* pParams = pChar->m_SkillBlock.m_pCasting->pData;
                if (!pParams)
                    return 0x3009;
                if (pParams->pSkill == pSkill)
                    goto NextTarget;
            }
            if (!pTargetChar->m_SkillBlock.CanApplyBuff(pSkill, pChar))
                return 0x300C;
NextTarget:
            if (Obj(pTargetChar)->IsMonster())
            {
                if (Ptr(pSkill, SKILLPTR_ca) && Obj(pTargetChar)->GetMonsterClass())
                    return 0x3033;
                if (Ptr(pSkill, SKILLPTR_mcap))
                {
                    if (Obj(pTargetChar)->GetMonsterClass())
                        return 0x3033;
                    const BYTE* pRef =
                        (const BYTE*)((const CInstanceObj*)Obj(pTargetChar)->m_pRecord)->m_pRefObj;
                    if (!pRef)
                        return 0x3006;
                    WORD wTypeID = ((const RefObjCommon*)pRef)->TypeID;
                    if (AI::RefTypeID_IsMobTID4_4(&wTypeID))
                        return 0x3006;
                    if (TypeID_Is1_2_1_2(&wTypeID))
                        return 0x3006;
                    if (TypeID_Is1_2_1_3(&wTypeID))
                        return 0x3006;
                    if (*Ptr(pSkill, SKILLPTR_mcap) < (DWORD)((const RefObjChar*)pRef)->Lvl)
                        return 0x3035;
                }
            }
        }
    }
    if (pBlock->byFlag & 2)
    {
        if (pBlock->vecPos.empty())
            return 0x3006;
    }
    return 0;
}

// sub_58D480 (__cdecl). The two results are kept apart: a (var_18) for the 'reqi' checks and b
// (var_14) for the weapon kinds; b wins unless it is 0.
WORD Skill_CheckWeapon(CGObjChar* pChar, const RefSkill* pSkill)
{
    if (!Obj(pChar)->IsPC())
        return 0;
    WORD wErrorA = 0;
    WORD wErrorB = 0;
    WORD wWeapon = 0;
    const DWORD* const* ppReqi = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_reqi);
    if (ppReqi[0])
    {
        WORD wSlot7;
        pChar->GetSlot7TypeID(&wSlot7);
        pChar->GetWeaponTypeID(&wWeapon);
        BOOL bMatched = FALSE;
        int nMatchCount = 0;
        int i = 0;
        for (; i < 5; ++i)
        {
            const DWORD* pReq = ppReqi[i];
            if (!pReq || bMatched)
                break;
            switch (pReq[0])
            {
            case 1:
            case 2:
            case 3:
            case 9:
            case 10:
            case 11:
                if (pReq[1])
                {
                    WORD wArmor;
                    pChar->GetArmorTypeID((int)pReq[1], &wArmor);
                    if ((DWORD)(wArmor >> 11) == pReq[1] && ((CGObjPC*)pChar)->vf400(pReq[1]))
                    {
                        wErrorA = 0;
                        bMatched = TRUE;
                    }
                }
                else
                {
                    for (int n = 1;;)
                    {
                        WORD wArmor;
                        pChar->GetArmorTypeID(n, &wArmor);
                        if (pReq[0] != (DWORD)((wArmor >> 7) & 0x0F))
                        {
                            wErrorA = 0;
                            break;
                        }
                        if (!((CGObjPC*)pChar)->vf400(n))
                        {
                            bMatched = FALSE;
                            wErrorA = 0x300F;
                            break;
                        }
                        bMatched = TRUE;
                        if (++n > 6)
                            break;
                    }
                }
                break;
            case 4:
                if ((DWORD)(wSlot7 >> 11) == pReq[1])
                {
                    if (((CGObjPC*)pChar)->vf399())
                    {
                        wErrorA = 0;
                        bMatched = TRUE;
                    }
                    else
                    {
                        bMatched = FALSE;
                        wErrorA = 0x300F;
                    }
                }
                break;
            case 6:
                if ((DWORD)(wWeapon >> 11) == pReq[1])
                {
                    if (pChar->vf372())
                    {
                        wErrorA = 0;
                        bMatched = TRUE;
                    }
                    else
                    {
                        bMatched = FALSE;
                        wErrorA = 0x300F;
                    }
                }
                break;
            case 14:
                if (pReq[1] == 1)
                {
                    CGItem* pItem = pChar->GetAvatarInventoryItem(4);
                    if (pItem && pItem->IsAvatarPeriodValid())
                        bMatched = TRUE;
                }
                break;
            default:
                break;
            }
            if (Ptr(pSkill, SKILLPTR_reqn))
            {
                if (!bMatched)
                    goto Failed;
                bMatched = FALSE;
                ++nMatchCount;
            }
        }
        // BUG(GS-1354): five used and matched 'reqi' slots with 'reqn' end here with bMatched
        // cleared and fail.
        if ((i < 5 && nMatchCount && nMatchCount == i) || bMatched)
            goto Compare;
Failed:
        if (wErrorA)
            return wErrorA;
        return 0x300D;
    }
    if (Row(pSkill)->ReqCast_Weapon1 == 0xFF && Row(pSkill)->ReqCast_Weapon2 == 0xFF)
        return 0;
    {
        BYTE byKind = (BYTE)((*pChar->GetWeaponTypeID(&wWeapon) >> 11) & 0x1F);
        if (!byKind)
            byKind = 1;
        const BYTE* pReqWeapon = &Row(pSkill)->ReqCast_Weapon1;
        int k = 0;
        for (; k < 2; ++k)
        {
            if (pReqWeapon[k] != 0xFF && pReqWeapon[k] == byKind)
                break;
        }
        if (k == 2)
            wErrorB = 0x300D;
        else if (byKind == 16)
            ((CGObjPC*)pChar)->CheckSiegeWeaponAuthority(&wErrorB);
    }
    if (!pChar->vf372())
        return 0x300F;
Compare:
    if (wErrorB == wErrorA)
        return wErrorB;
    if (!wErrorB)
        return wErrorA;
    return wErrorB;
}

// sub_58D7A0
BOOL Skill_IsValidTarget(CGObjChar* pChar, CGObjChar* pTarget, const RefSkill* pSkill)
{
    const RefSkill* pRow = Row(pSkill);
    if (pRow->TargetGroup_DontCare || !Obj(pChar)->IsPC())
        return TRUE;
    if (Obj(pTarget)->IsNPCNPC()
        || ((pRow->TargetGroup_Ally || pRow->TargetGroup_Party) && !Obj(pTarget)->IsPC())
        || (!pRow->TargetGroup_Self && pChar == pTarget)
        || (pRow->TargetEtc_SelectDeadBody && Obj(pTarget)->GetLifeState() == 1))
    {
        return FALSE;
    }
    if (pRow->TargetGroup_Enemy_M)
    {
        if (!pRow->TargetGroup_Enemy_P && Obj(pTarget)->IsPC())
            return FALSE;
    }
    else if (Obj(pTarget)->IsMonster())
    {
        return FALSE;
    }
    if (pRow->TargetGroup_Enemy_P && !pRow->TargetGroup_Enemy_M && !Obj(pTarget)->IsPC())
        return FALSE;
    if (!pRow->TargetGroup_Ally && !pRow->TargetGroup_Self && pRow->TargetGroup_Party)
    {
        if (!PartyOf(pChar) || !PartyOf(pTarget))
            return FALSE;
        // The party IDs (sub_4EA280 on both, 0x58D88E).
        if (static_cast<CGObjPC*>(Obj(pChar))->GetPartyID() !=
            static_cast<CGObjPC*>(Obj(pTarget))->GetPartyID())
            return FALSE;
    }
    return Obj(pTarget)->GetMotionState() != 8 || Ptr(pSkill, SKILLPTR_da);
}

// CheckSkillPreEngageCondition_2 (0x58D8F0): the checks run in the binary's order; each error
// returns at once.
WORD CheckSkillPreEngageCondition_2(CGObjChar* pChar, Skill::sSkillPreEngageData* pTargetBlock, int nKind,
                                    const RefSkill* pSkill)
{
    CGCharSkillBlock* pBlock = &pChar->m_SkillBlock;
    if (!pSkill)
    {
        pSkill = FindRefSkill(pTargetBlock->dwSkillID);
        if (!pSkill)
            return 0x3003;
    }
    BOOL bSleepSkill = FALSE;
    for (int k = 0; k < 3; ++k)
    {
        const char* pszCode = Row(pSkill)->Basic_Code.c_str();
        int nConst = lstrlenA(s_apszSleepSkill[k]);
        int nCode = lstrlenA(pszCode);
        if (CompareStringA(0x400, 0x10001, pszCode, nCode, s_apszSleepSkill[k], nConst)
            == CSTR_EQUAL)
        {
            bSleepSkill = TRUE;
            break;
        }
    }
    if (pTargetBlock->byFlag != 0x20 && IsCastStoppedByState(pChar, pSkill, bSleepSkill))
        return 0x3009;
    if (Ptr(pSkill, SKILLPTR_rpkt) && pBlock->m_pAction1F8)
        return 0x3009;
    if (Ptr(pSkill, SKILLPTR_qest))
    {
        WORD wError = CheckQuestSkillArea(pChar, pSkill);
        if (wError)
            return wError;
    }

    // 'msch': the transformation (1: into the reference object of +0x20, 2: the job suit test).
    const DWORD* pMsch = Ptr(pSkill, SKILLPTR_msch);
    if (pMsch)
    {
        if (Obj(pChar)->GetBodyMode() == 1)
            return 0x3031;
        if (pMsch[0] == 1)
        {
            const RefObjChar* pRef = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindRefObj((int)pTargetBlock->dwMschValue);
            if (!pRef)
                return 0x3006;
            if (Obj(pChar)->GetLevel() < pRef->Lvl)
                return 0x3008;
            if (pChar->IsRiding() || pChar->m_AsyncJobMgr.FindJob(1)
                || Obj(pChar)->GetMotionState() == 4)
            {
                return 0x3009;
            }
        }
        else if (pMsch[0] == 2)
        {
            CGItem* pSuit = pChar->GetInventoryItem(8);
            if ((pSuit && GObj_Cast(pSuit)->IsJobSuit())
                || ((CGObjPC*)pChar)->IsInFreeBattleTeam())
            {
                return 0x3039;
            }
        }
    }

    // 'hide': not on a body mode 1 (unless 'trap'); a player in life state +0x0D not at all.
    const DWORD* pHide = Ptr(pSkill, SKILLPTR_hide);
    if (pHide)
    {
        if (!Ptr(pSkill, SKILLPTR_trap) && Obj(pChar)->GetBodyMode() == 1)
            return 0x3031;
        if (Obj(pChar)->IsPC())
        {
            DWORD dwHide = *Ptr(pSkill, SKILLPTR_hide);
            if ((dwHide == 1 || dwHide == 2) && Obj(pChar)->m_pLifeState[0x0D])
                return 0x3028;
        }
    }

    // 'reqc': bit 4 HP at most 30 % ((double)0.3f), bit 0x10 target flag 0x10, bit 0x20 the
    // flag 0 of the skill block.
    const DWORD* pReqc = Ptr(pSkill, SKILLPTR_reqc);
    if (pReqc)
    {
        if (*(const BYTE*)pReqc & 4)
        {
            double dCurHP = (double)pChar->GetCurHP();
            if ((double)pChar->GetMaxHP() * 0.300000011920929 < dCurHP)
                return 0x3036;
        }
        DWORD dwReqc = *Ptr(pSkill, SKILLPTR_reqc);
        if ((dwReqc & 0x10) && !(pTargetBlock->byFlag & 0x10))
            return 0x3034;
        if ((dwReqc & 0x20) && !pBlock->IsFlag0Set())
            return 0x3032;
    }

    // The teleports: not while state 0x80 ('tele' / 'tel3') or with a shield ('tele' / 'tel2'
    // / 'tel3').
    if ((pChar->m_AbnormalStatus.m_dwMask & 0x80)
        && (Ptr(pSkill, SKILLPTR_tele) || Ptr(pSkill, SKILLPTR_tel3)))
    {
        return 0x3009;
    }
    if (pBlock->m_pShieldBuff
        && (Ptr(pSkill, SKILLPTR_tele) || Ptr(pSkill, SKILLPTR_tel2) || Ptr(pSkill, SKILLPTR_tel3)))
    {
        return 0x3009;
    }

    if (Obj(pChar)->IsPC() && (nKind & 1)
        && !((CGObjPC*)pChar)->m_Block1F40.IsSkillReady(pSkill, nKind & 0x80, 0))
    {
        return 0x3005;
    }
    if (Obj(pChar)->IsPC() && (Ptr(pSkill, SKILLPTR_ao) || Ptr(pSkill, SKILLPTR_pw)))
    {
        switch (Obj(pChar)->GetMotionState())
        {
        case 4:
        case 18:
        case 8:
        case 15:
        case 17:
            return 0x3009;
        }
        if (Obj(pChar)->IsPC() && Obj(pChar)->m_pLifeState[0x0E] == 1)
            return 0x3009;
    }

    if (nKind & 4)
    {
        WORD wError = Skill_CheckWeapon(pChar, pSkill);
        if (wError)
            return wError;
    }
    if (nKind & 8)
    {
        if (Row(pSkill)->Target_Required == 1)
        {
            WORD wError = Skill_CheckTargets(pChar, pTargetBlock, pSkill);
            if (wError)
                return wError;
        }
        else
        {
            // A hurting skill without a target: only in a region that allows it (+0x128 ->
            // +0x10 -> BYTE +2), else 0x3009 ('qest') or 0x3018.
            if (pSkill->IsHurting())
            {
                const DWORD* pQest = Ptr(pSkill, SKILLPTR_qest);
                if ((pQest || Row(pSkill)->Basic_Activity != 1)
                    && !Obj(pChar)->m_pRegion->m_pRef->IsBattleField)
                {
                    return pQest ? 0x3009 : 0x3018;
                }
            }
            if (Obj(pChar)->IsPC() && (pTargetBlock->byFlag & 1))
                return 0x3006;
        }
    }

    // The costs: HP / MP plus their percentages of the maximum; a player's MP by parameter 141.
    if (nKind & 0x10)
    {
        int nHP = (WORD)Row(pSkill)->Consume_HP;
        int nMP = (WORD)Row(pSkill)->Consume_MP;
        if (Row(pSkill)->Consume_HPRatio)
        {
            nHP += (int)((double)pChar->GetMaxHP()
                         * ((double)(WORD)Row(pSkill)->Consume_HPRatio / 100.0));
        }
        if (Row(pSkill)->Consume_MPRatio)
        {
            nMP += (int)((double)pChar->GetMaxMP()
                         * ((double)(WORD)Row(pSkill)->Consume_MPRatio / 100.0));
        }
        if (Obj(pChar)->IsPC())
            nMP = (int)((double)pChar->GetParam(0x8D) / 100.0 * (double)nMP);
        if (nHP > 0 && pChar->GetCurHP() < nHP)
            return 0x3013;
        if (nMP > 0 && pChar->GetCurMP() < nMP)
            return 0x3004;
    }

    // The buff rules: a hidden caster in body mode 4, the links ('lnks' with 'efr3'), the
    // overlaps of a buff without a target.
    if (nKind & 2)
    {
        if (Obj(pChar)->GetBodyMode() == 4 && Ptr(pSkill, SKILLPTR_hide))
            return 0x300C;
        if (Ptr(pSkill, SKILLPTR_lnks))
        {
            if (Ptr(pSkill, SKILLPTR_efr3))
            {
                WORD wError = pBlock->CheckPartyLink(pSkill, NULL);
                if (wError)
                    return wError;
            }
        }
        else if (!Row(pSkill)->Target_Required && !pBlock->CanApplyBuff(pSkill, pChar))
        {
            return 0x300C;
        }
    }

    // 'cnsm': the ammunition of a player (TypeID 3 / 4 and the count).
    const DWORD* pCnsm = Ptr(pSkill, SKILLPTR_cnsm);
    if ((nKind & 0x20) && Obj(pChar)->IsPC() && pCnsm)
    {
        CGItem* pAmmo = ((CGObjPC*)pChar)->GetAmmo();
        if (!pAmmo || !GObj_Cast(pAmmo)->IsBullet())
            return 0x300E;
        WORD wTypeID;
        if ((DWORD)((*GObj_Cast(pAmmo)->GetTID(&wTypeID) >> 7) & 0x0F) != pCnsm[0])
            return 0x300E;
        if (pCnsm[1] && (DWORD)(*GObj_Cast(pAmmo)->GetTID(&wTypeID) >> 11) != pCnsm[1])
            return 0x300E;
        if (((CGObjPC*)pChar)->GetAmmoCount() <= 0)
            return 0x300E;
    }

    // Every target must exist and be in sight of the caster.
    if ((nKind & 0x40) && Obj(pChar)->IsPC())
    {
        std::vector<SKILLOBJ_TARGET>& targets = pTargetBlock->vecTargets;
        if (targets.size())
        {
            GOBJ_PLACE placeOwn = (Obj(pChar))->GetPlace();
            for (std::vector<SKILLOBJ_TARGET>::iterator it = targets.begin(); it != targets.end();
                 ++it)
            {
                CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                if (!pObj)
                    return 0x3006;
                GOBJ_PLACE placeTarget = (Obj(pObj))->GetPlace();
                if (!g_pRegionManager->CanSee(&placeOwn, &placeTarget, 0))
                    return 0x3010;
            }
        }
    }
    return 0;
}

// sSkillActor::CheckPreEngageCondition (0x58D8D0)
WORD Skill::sSkillActor::CheckPreEngageCondition(CGObjChar* pChar, int nKind)
{
    return CheckSkillPreEngageCondition_2(pChar, pTargetBlock, (BYTE)nKind,
                                          pData->pSkill);
}

// sub_590680
DWORD Skill::sTargetHitResult::ApplyAbnormalStates(CGObjChar* pTarget, CGObjChar* pAttacker,
                                                   const RefSkill* pSkill, const DWORD* pdwShield)
{
    CGObj* pTargetObj = GObj_Cast(pTarget);
    if (pTargetObj->IsVehicle() || by05 == 2 || pTargetObj->IsSiegeStruct())
        return 0;

    DWORD dwResult = 0;
    int nBonus = (int)pTargetObj->GetParam(169);
    int nHas169 = nBonus != 0;
    BOOL bBlocked = FALSE;
    BOOL bStunBlocked = FALSE;
    if (pdwShield)
    {
        DWORD dwShield = *pdwShield;
        if ((dwShield & 8) && !pSkill->ParamValueAt(SKILLPTR_st))
            bBlocked = TRUE;
        if (pSkill->ParamValueAt(SKILLPTR_st))
        {
            const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
            // BUG(GS-1333): only set with a shield, and a shield keeps 'st' away anyway.
            if (pAtt && (*pAtt & 4) && (dwShield & 4))
                bStunBlocked = TRUE;
        }
    }

    for (int i = 0; i < (int)(sizeof(g_aResistState) / sizeof(g_aResistState[0])); ++i)
    {
        if (pSkill->ParamValueAt(g_aResistState[i].nPtr) && !bBlocked
            && ApplyResistState(i, this, pTarget, pAttacker, pSkill, nBonus))
        {
            dwResult |= g_aResistState[i].dwBit;
        }
    }
    for (int i = 0; i < (int)(sizeof(g_aLevelState) / sizeof(g_aLevelState[0])); ++i)
    {
        if (!pSkill->ParamValueAt(g_aLevelState[i].nPtr))
            continue;
        if (i == LEVEL_STATE_ST ? (bStunBlocked || pdwShield) : bBlocked)
            continue;
        if (ApplyLevelState(i, this, pTarget, pAttacker, pSkill, nBonus, nHas169))
            dwResult |= g_aLevelState[i].dwBit;
    }
    if (pSkill->ParamValueAt(SKILLPTR_tb) && !bBlocked
        && ApplyStateTB(this, pTarget, pAttacker, pSkill, nBonus, nHas169))
    {
        return dwResult | 0x1000000;
    }
    return dwResult;
}

// ---------------------------------------------------------------------------------------------
// The attack (sub_58E5F0) and its knock-down test (sub_58E540).

// sub_58E540
BYTE CGObjChar::CanKnockDown()
{
    CGObj* pObj = GObj_Cast(this);
    const RefObjChar* pRef = (const RefObjChar*)pObj->m_pRecord->m_pRefObj;
    if (!(pRef->Knockdown & 1) || pObj->GetMotionState() == 8)
        return 0;
    CGObjChar* pRider;
    if (pObj->IsPC())
    {
        pRider = this;
        if (pObj->m_pLifeState[0x0E] == 1)
        {
            if (!static_cast<CGObjPC*>(pRider)->m_COSManager.GetRide())
                BSAssertFail();
            return 0;
        }
        if (pObj->GetMotionState() == 18 || pObj->GetMotionState() == 4)
            return 0;
        if (m_SkillBlock.m_pShieldBuff)   // a shield
            return 0;
    }
    else if (pObj->IsVehicle() || pObj->IsCart())
    {
        pRider = static_cast<CGObjCOS*>(this)->m_pOwner;
        if (pRider && GObj_Cast(pRider)->m_pLifeState[0x0E] == 1)
        {
            if (!static_cast<CGObjPC*>(pRider)->m_COSManager.GetRide())
                BSAssertFail();
            return 0;
        }
    }
    return 1;
}

// sub_58E5F0
void Skill::sSkillActorData::HitTargets(CGObjChar* pCaster,
                                        Skill::sSkillPreEngageData* pTargetBlock)
{
    const RefSkill* pSkill = this->pSkill;
    CGObj* pCasterObj = GObj_Cast(pCaster);
    BOOL bNoAttack = FALSE;
    if (!pSkill->ParamValueAt(SKILLPTR_att) && !pSkill->ParamValueAt(SKILLPTR_ck))
    {
        if (!HasNoAttackHit(pSkill))
            return;
        bNoAttack = TRUE;
    }

    Skill::sHitResult*& pResult = pHitResult;
    if (pResult)
        pResult->ClearTargets();
    else
        pResult = Skill::sHitResult::New();
    pResult->byHitCount = 1;
    const DWORD* pMc = pSkill->ParamValueAt(SKILLPTR_mc);
    if (pMc && pMc[0] == 2)
        pResult->byHitCount = (BYTE)pMc[1];
    pResult->byHit = 0;
    if (!pResult->byHitCount)
        BSAssertFail();
    byResultFlags |= 1;

    // The attack rate: parameter 12 of a physical attacker, raised by 'cr'.
    BYTE byAttackRate = 0;
    const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
    if (pAtt && (pAtt[0] & 4))
    {
        byAttackRate = (BYTE)(int)pCasterObj->GetParam(12);
        const DWORD* pCr = pSkill->ParamValueAt(SKILLPTR_cr);
        if (pCr)
        {
            BYTE byBonus = (BYTE)(int)((double)pCr[1] / 100.0 * (double)byAttackRate);
            byAttackRate = (BYTE)(byAttackRate + (BYTE)(byBonus + (BYTE)pCr[0]));
        }
    }

    AttackTargetVector& targets = pTargetBlock->vecTargets;
    for (AttackTargetVector::iterator it = targets.begin(); it != targets.end(); ++it)
    {
        CGObjChar* pTarget = CGame::FindObjectByID(it->dwGameID);
        if (!pTarget)
            continue;
        CGObj* pTargetObj = GObj_Cast(pTarget);
        if (!pTargetObj->IsChar())
            continue;
        if (pSkill->ParamValueAt(SKILLPTR_dtnt) && !pTargetObj->IsMonster())
            continue;

        Skill::sTargetHitResult* pHit = pResult->NewTarget();
        if (pCasterObj->IsPC())
            pHit->by05 = GetDamageKind(pCaster, pTarget);
        InitTargetHit(pHit, it->dwGameID);
        pHit->dwStates = 0;
        const DWORD* pKo = pSkill->ParamValueAt(SKILLPTR_ko);
        pHit->byKnockdown = (BYTE)(pKo ? pKo[1] : 0);
        pHit->byAttackRate = byAttackRate;

        // The block rate: parameter 10 of the target (+ its rate for the attack type), lowered
        // by the caster's parameter 56.
        if (!pSkill->ParamValueAt(SKILLPTR_ck))
        {
            pHit->byBlockRate = (BYTE)(int)pTargetObj->GetParam(10);
            if (pSkill->ParamValueAt(SKILLPTR_att))
            {
                pHit->byBlockRate += (BYTE)(int)GetSingleton_CFormulae()->GetAttackTypeRate(
                    *(const BYTE*)pSkill->ParamValueAt(SKILLPTR_att), pTarget);
            }
            double dBlockRate = (double)pHit->byBlockRate;
            pHit->byBlockRate =
                (BYTE)(int)(dBlockRate / (pCasterObj->GetParam(56) / 100.0 + 1.0));
        }
        // BUG(GS-1334): the attack rate is lowered by every target's parameter 57 in turn; the
        // later targets of an area attack get the rate the earlier ones left.
        double dAttackRate = (double)byAttackRate;
        byAttackRate = (BYTE)(int)(dAttackRate / (pTargetObj->GetParam(57) / 100.0 + 1.0));

        // 'tcmd': the target loses MP ([0], plus [1] percent less of its maximum MP).
        const DWORD* pTcmd = pSkill->ParamValueAt(SKILLPTR_tcmd);
        if (pTcmd)
        {
            int nMP = 0;
            if (pTcmd[0])
                nMP = (int)pTcmd[0];
            if (pTcmd[1])
            {
                int nMaxMP = pTarget->GetMaxMP();
                nMP += (int)((double)nMaxMP
                             * (1.0 - (double)pSkill->ParamValueAt(SKILLPTR_tcmd)[1] / 100.0));
            }
            if (nMP)
                pTarget->ConsumeHpMp(0, nMP, 4);
        }

        // The place of the target before the hits (a knocked target moves from it).
        WORD wRegionBuf;
        WORD wRegion = *pTargetObj->GetRegionID(&wRegionBuf);
        GOBJ_PLACE* pTargetPlace = &pTargetObj->GetPlace();
        Vector3 vPlace = { pTargetPlace->x, pTargetPlace->y, pTargetPlace->z };
        const DWORD* pCk = pSkill->ParamValueAt(SKILLPTR_ck);
        pHit->byCritical = (BYTE)(pCk ? pCk[0] : 0);

        // A shield of the target gets its own target hit result.
        Skill::sSkillActor* pShield = pTarget->m_SkillBlock.m_pShieldBuff;
        BOOL bDone = FALSE;
        Skill::sTargetHitResult* pShieldHit = NULL;
        if (pShield && !pSkill->PiercesShield())
        {
            pShieldHit = pResult->NewTarget();
            InitTargetHit(pShieldHit, it->dwGameID);
            pShieldHit->byKnockdown = 0;
            pShieldHit->byAttackRate = 0;
        }

        for (int nHit = 0; nHit < pResult->byHitCount; ++nHit)
        {
            Skill::sSingleHitResult* pSingle = Skill::sSingleHitResult::New();
            pHit->listHit.push_back(pSingle);
            Skill::sSingleHitResult* pShieldSingle = NULL;
            if (pShieldHit)
            {
                pShieldSingle = Skill::sSingleHitResult::New();
                pShieldHit->listHit.push_back(pShieldSingle);
            }
            if (bDone)
            {
                pSingle->byKind = 8;
                if (pShieldSingle)
                    pShieldSingle->byKind = 8;
                continue;
            }

            // The flags: 1 normal / 2 critical (the caster's roll on the attack rate), 4 the
            // caster's body mode 1, 8 the target block's flag 0x10, 0x20 a player's roll on its
            // parameter 188 against a non-player.
            if (bNoAttack || !pCaster->m_SkillBlock.Roll(byAttackRate,
                                                         HitRollFlags(0x43, pSkill)))
                pSingle->byFlags = 1;
            else
                pSingle->byFlags = 2;
            if (pCasterObj->GetBodyMode() == 1)
                pSingle->byFlags |= 4;
            if (pTargetBlock->byFlag & 0x10)
                pSingle->byFlags |= 8;
            if (!pTargetObj->IsPC() && pCasterObj->IsPC())
            {
                int nChance = (int)pCasterObj->GetParam(188);
                if (pCaster->m_SkillBlock.Roll(nChance, HitRollFlags(0x4D, pSkill)))
                    pSingle->byFlags |= 0x20;
            }

            const DWORD* pdwShield = NULL;
            if (pShieldSingle
                && ShieldTakesHit(pShieldHit, pShieldSingle, pSingle, pShield, pCaster, pTarget,
                                  pSkill, this, pdwShield))
            {
                continue;
            }

            // Blocked: the hit goes on only when the target has 'bldr' (block +0x2FC).
            if (!bNoAttack && pCaster->m_SkillBlock.Roll(pHit->byBlockRate,
                                                         HitRollFlags(0x42, pSkill)))
            {
                pSingle->byKind = 2;
                ++pHit->byBlocked;
                if (!pTarget->m_SkillBlock.m_pBlockReturnBuff)
                    continue;
                pSingle->dwPhyDamage = 0;
                pSingle->dwMagDamage = 0;
                pSingle->dwDamage = 0;
                pSingle->dwStates = 0;
                ++pHit->byHits;
                switch (pHit->by05)
                {
                case 0:
                    CalcSkillDamage(pHit, pSingle, pCaster, pTarget, pSkill, this, *it,
                                    pShield, pdwShield, FALSE);
                    ApplyMonsterClassFactor(pSingle, pCaster);
                    if (!pSingle->dwDamage)
                        pSingle->dwDamage = 1;
                    break;
                case 1:
                    pSingle->byFlags = 1;
                    pSingle->dwDamage = GetSingleton_CFormulae()->RandomByLevel(pCaster);
                    if (pTargetObj->IsMonster()
                        && GetSingleton_D6A9B4()->HasRefObj(pTargetObj->GetRefObjID()) == 1)
                    {
                        pSingle->dwDamage = FixedDamageOf(pTarget);
                    }
                    break;
                case 2:
                    pSingle->dwDamage = FixedDamageOf(pTarget);
                    break;
                case 3:
                {
                    WORD wType;
                    pSingle->dwDamage = GetSingleton_CFormulae()->CalcValueByType(
                        pCaster, (WORD)(*pCaster->GetWeaponTypeID(&wType) >> 11));
                    break;
                }
                default:
                    break;
                }
                pSingle->dwStates |= pHit->ApplyAbnormalStates(pTarget, pCaster, this->pSkill,
                                                               pdwShield);
                pTarget->m_SkillBlock.ApplyDefenderBuffs(pCaster, pSkill, pHit, pSingle, TRUE);
                continue;
            }

            // 'ck': the caster's roll kills the target at once.
            ++pResult->byHit;
            if (!bNoAttack && pCaster->m_SkillBlock.Roll(pHit->byCritical,
                                                         HitRollFlags(0x48, pSkill)))
            {
                pSingle->byKind = 0x86;
                pHit->dw40 = 1;
                bDone = TRUE;
                continue;
            }

            pSingle->dwPhyDamage = 0;
            pSingle->dwMagDamage = 0;
            pSingle->dwDamage = 0;
            pSingle->dwStates = 0;
            pSingle->byKind = 0;
            ++pHit->byHits;
            switch (pHit->by05)
            {
            case 0:
                CalcSkillDamage(pHit, pSingle, pCaster, pTarget, pSkill, this, *it, pShield,
                                pdwShield, bNoAttack);
                // A monster target with a fixed damage hit by a COS or a monster.
                if (pTargetObj->IsMonster()
                    && (pCasterObj->IsCOS() == 1 || pCasterObj->IsMonster() == 1)
                    && GetSingleton_D6A9B4()->HasRefObj(pTargetObj->GetRefObjID()) == 1)
                {
                    pSingle->dwDamage = FixedDamageOf(pTarget);
                }
                ApplyMonsterClassFactor(pSingle, pCaster);
                if (!pSingle->dwDamage)
                {
                    if (!bNoAttack)
                    {
                        pSingle->dwDamage = 1;
                    }
                    else if (pSkill->HasStateEffect())
                    {
                        if (!pHit->dw1C && !pSkill->ParamValueAt(SKILLPTR_fe)
                            && !pSkill->ParamValueAt(SKILLPTR_ca)
                            && !pSkill->ParamValueAt(SKILLPTR_tb))
                        {
                            pHit->dw1C = 1;
                        }
                        pSingle->byFlags |= 0x10;
                    }
                }
                break;
            case 1:
                pSingle->byFlags = 1;
                pSingle->dwDamage = GetSingleton_CFormulae()->RandomByLevel(pCaster);
                if (pTargetObj->IsMonster()
                    && GetSingleton_D6A9B4()->HasRefObj(pTargetObj->GetRefObjID()) == 1)
                {
                    pSingle->dwDamage = FixedDamageOf(pTarget);
                }
                break;
            case 2:
                pSingle->dwDamage = FixedDamageOf(pTarget);
                break;
            case 3:
            {
                WORD wType;
                pSingle->dwDamage = GetSingleton_CFormulae()->CalcValueByType(
                    pCaster, (WORD)(*pCaster->GetWeaponTypeID(&wType) >> 11));
                break;
            }
            case 4:
                pSingle->dwDamage = 1;
                if (pTargetObj->IsSiegeObjectType2() || pTargetObj->IsSiegeStruct())
                    pSingle->dwDamage = GetSingleton_CFormulae()->RandomParamRangeA(pCaster);
                break;
            default:
                break;
            }
            pSingle->dwStates |= pHit->ApplyAbnormalStates(pTarget, pCaster, this->pSkill,
                                                           pdwShield);

            // Without a shield: 'ko' knocks the target down (20 away), 'kb' back ([1] away).
            if (!pdwShield)
            {
                const DWORD* pKoValue = pSkill->ParamValueAt(SKILLPTR_ko);
                if (pKoValue && pTarget->CanKnockDown() && !it->by04)
                {
                    BYTE byRate = GetSingleton_CFormulae()->CalcLevelShareRate(
                        pTarget, pKoValue[0], pKoValue[1]);
                    if (pCaster->m_SkillBlock.Roll(byRate, HitRollFlags(0x44, pSkill)))
                    {
                        pSingle->byKind = 4;
                        bDone = TRUE;
                        KnockTarget(&vPlace, &wRegion, pCaster, pTarget, 20.0f);
                        pSingle->wRegionID = wRegion;
                        pSingle->nX = (int)vPlace.x;
                        pSingle->nY = (int)vPlace.y;
                        pSingle->nZ = (int)vPlace.z;
                        SetTargetMove(pHit, &vPlace, wRegion, 8);
                        const RefObjChar* pRef =
                            (const RefObjChar*)pTargetObj->m_pRecord->m_pRefObj;
                        DWORD dwTime = (DWORD)pRef->KO_RecoverTime
                            + (DWORD)pSkill
                                  ->Action_ActionDuration;
                        pHit->fMoveTime = (float)((double)dwTime / 1000.0 + 0.5);
                        pTarget->StopActions(0);
                    }
                }
                const DWORD* pKb = pSkill->ParamValueAt(SKILLPTR_kb);
                const RefObjChar* pRef = (const RefObjChar*)pTargetObj->m_pRecord->m_pRefObj;
                if (pKb && (pRef->Knockdown & 2) && pSingle->byKind != 4 && !it->by04
                    && pCaster->m_SkillBlock.Roll(pKb[0], HitRollFlags(0x45, pSkill)))
                {
                    pSingle->byKind = 5;
                    bDone = TRUE;
                    KnockTarget(&vPlace, &wRegion, pCaster, pTarget,
                                (float)pSkill->ParamValueAt(SKILLPTR_kb)[1]);
                    pSingle->wRegionID = wRegion;
                    vPlace.ToInt(&pSingle->vPos);
                    pHit->fMoveTime = 2.0f;
                    SetTargetMove(pHit, &vPlace, wRegion, 16);
                    pTarget->StopActions(0);
                }
            }

            pTarget->m_SkillBlock.ApplyDefenderBuffs(pCaster, pSkill, pHit, pSingle, FALSE);

            // The threat: the damage, raised by 'tant' / 'tnt2', 'pwtt' / 'mwtt' and the
            // caster's parameter 187.
            if (pTarget->IsAliveSiegeOrMonster())
            {
                pHit->dw1C += pSingle->dwDamage;
                DWORD dwThreat = pHit->dw1C;
                const DWORD* pTant = pSkill->ParamValueAt(SKILLPTR_tant);
                if (!pTant)
                    pTant = pSkill->ParamValueAt(SKILLPTR_tnt2);
                if (pTant)
                {
                    DWORD dwRaised = (DWORD)(__int64)(((double)pTant[1] / 100.0 + 1.0)
                                                      * (double)dwThreat);
                    pHit->dw1C = dwRaised;
                    pHit->dw1C = dwRaised + pTant[0];
                }
                const DWORD* pPwtt = pSkill->ParamValueAt(SKILLPTR_pwtt);
                if (pPwtt)
                    pHit->dw1C += GetSingleton_CFormulae()->CalcWeaponPhyValue(pCaster, *pPwtt);
                const DWORD* pMwtt = pSkill->ParamValueAt(SKILLPTR_mwtt);
                if (pMwtt)
                    pHit->dw1C += GetSingleton_CFormulae()->CalcWeaponMagValue(pCaster, *pMwtt);
                pHit->dw1C = (DWORD)(__int64)((pCasterObj->GetParam(187) / 100.0 + 1.0)
                                              * (double)pHit->dw1C);
            }

            pHit->dwDamage += pSingle->dwDamage;
            if (pTargetObj->GetCurHP() <= (int)pHit->dwDamage)
            {
                pSingle->byKind |= 0x80;
                pHit->dw40 = 1;
                bDone = TRUE;
                if (pCasterObj->GetBodyMode() != 1 && pTargetObj->GetLifeState() == 1)
                    pHit->dw54 = 1;
                dwTargetDied = 1;
            }
        }
    }
}

// EngageSkill (0x593540): the costs, the attack, the move of the parameter block's place and the
// objects of 'pw' / 'onff' / 'summ' (their blocks from the pools of sub_5AA330 / sub_5AA390 /
// sub_5AA3F0), the marks on the skill block, the relation of 'hntp' (+0x48C) and the
// three parts sSkillActor::ApplyCharParams (on the COS owner for a COS with Target_Required) /
// sub_593F50 / sSkillActor::AddParamStatus.
void EngageSkill(CGObjChar* pChar, Skill::sSkillActor* pAction)
{
    if (g_bLogDeadSkill)
        LogPrintf(0x3000000, "EngageSkill() [target:%s]", CodeNameOf(pChar));
    Skill::sSkillActorData* pParams = pAction->pData;
    const RefSkill* pSkill = pParams->pSkill;
    pChar->ConsumeHpMp(pParams->dwHPCost, pParams->dwMPCost, 4);
    if (pAction->pData->byHwanCost && Obj(pChar)->IsPC())
        static_cast<CGObjPC*>(pChar)->AddHwanCount(-(int)pAction->pData->byHwanCost, 0);
    if (pParams->pHitResult)
    {
        pAction->pData->ApplyHitResult(pChar, pAction->pTargetBlock);
    }
    if (pParams->pMoveResult)
    {
        const Skill::sMoveResult* pPlace = pParams->pMoveResult;
        WORD wDestRegion = pPlace->wRegionID;
        Vector3 vDest;
        Vector3 vFrom;
        vDest.x = (float)pPlace->nX;
        vDest.y = (float)pPlace->nY;
        vDest.z = (float)pPlace->nZ;
        const GOBJ_PLACE* pOwnPlace = &Obj(pChar)->GetPlace();
        vFrom.x = pOwnPlace->x;
        vFrom.y = pOwnPlace->y;
        vFrom.z = pOwnPlace->z;
        WORD wRegion;
        const WORD* pRegion = Obj(pChar)->GetRegionID(&wRegion);
        Vector3 vOffset;
        RegionID::GetOffset(&vOffset, &vDest, &vFrom, pRegion, &wDestRegion);
        pChar->MoveBy(&vOffset);
        pChar->m_SkillBlock.m_dw1D4 = 0;
    }
    if (Ptr(pSkill, SKILLPTR_pw))
    {
        pAction->pData->pProtectionWall = Skill::sProtectionWallData::New();
        pAction->pData->pProtectionWall->dwHitsLeft = Ptr(pSkill, SKILLPTR_pw)[1];
        pChar->m_SkillBlock.m_pShieldBuff = pAction;
        pChar->SetMotionState(17, 255, 0.0f);
    }
    if (Row(pSkill)->Param[0] == 3 && Row(pSkill)->Basic_Activity == 1 && Ptr(pSkill, SKILLPTR_att))
        pChar->m_SkillBlock.m_pLinkedAction = pAction;
    if (Ptr(pSkill, SKILLPTR_hitm) && pAction->pData->byHolder == Skill::SKILL_HOLDER_TARGET)
    {
        Skill::sSkillActor* pOld = pChar->m_SkillBlock.m_pHitmBuff;
        if (pOld)
            pOld->dwActive = 0;
        pChar->m_SkillBlock.m_pHitmBuff = pAction;
    }
    if (Ptr(pSkill, SKILLPTR_onff))
    {
        pAction->pData->pBuffOnOff = Skill::sBuffOnOffData::New();
        pAction->pData->pBuffOnOff->dwLastTick = GetTickCount();
    }
    if (Ptr(pSkill, SKILLPTR_summ))
    {
        pAction->pData->pHawkAttack = Skill::sHawkAttackData::New();
        pAction->pData->pHawkAttack->dwStartTick = GetTickCount();
        pChar->m_SkillBlock.m_pSummonAction = pAction;
    }
    if (Ptr(pSkill, SKILLPTR_ssou) && Obj(pChar)->IsMonster())
        pAction->SummonMonsters(pChar);
    if (Ptr(pSkill, SKILLPTR_hntp))
    {
        Skill::sSkillActorData* pActionParams = pAction->pData;
        if (pActionParams->byHolder == Skill::SKILL_HOLDER_CASTER)
        {
            Skill::sLinkSkillData* pLinkData = pActionParams->pLinkSkill;
            CGObjChar* pPartner = CGame::FindObjectByID(pLinkData->dwPartnerID);
            if (pPartner)
            {
                CGObjRelation* pRelation = pChar->m_RelationMgr.NewRelation();
                pRelation->Observe(pPartner, 1, -1);
                pLinkData->pRelation = pRelation;
            }
        }
    }
    if (Obj(pChar)->IsPet() && Row(pSkill)->Target_Required)
    {
        CGObjChar* pOwner = COSOwnerOf(pChar);
        if (pOwner)
            pAction->ApplyCharParams(pOwner, 0);
    }
    else
    {
        pAction->ApplyCharParams(pChar, 0);
    }
    pAction->ApplyEffects(pChar);
    pAction->AddParamStatus(pChar);
}

// sub_593800: the checked list iterators of the binary (Xran / Xinvarg) are walked as plain
// iterators. The binary leaves the list's head node in eax.
void Skill::sSkillActorData::ApplyHitResult(CGObjChar* pCaster,
                                            Skill::sSkillPreEngageData* pTargetBlock)
{
    Skill::sHitResult* pResult = pHitResult;
    const RefSkill* pSkill = this->pSkill;
    if (pResult->byHit)
        pCaster->RollBeserkState(0, pResult->byHit);

    std::list<Skill::sTargetHitResult*>& targets = pResult->listTarget;
    for (std::list<Skill::sTargetHitResult*>::iterator it = targets.begin(); it != targets.end();
         ++it)
    {
        Skill::sTargetHitResult* pHit = *it;
        CGObjChar* pTarget = CGame::FindObjectByID(pHit->dwTargetID);
        if (!pTarget || !GObj_Cast(pTarget)->IsChar())
            continue;

        DeliverDamageReturn(&pHit->pDamageReturn);
        DeliverDamageReturn(&pHit->pLinkShare);
        if (pHit->pPartySplit && GObj_Cast(pTarget)->IsPC())
        {
            BYTE* pParty = static_cast<CGObjPC*>(pTarget)->GetParty();
            if (pParty && (((const CParty*)pParty)->m_byType & 1))
            {
                // Every living member of the split gets its own copy of the block.
                std::list<DWORD>& jids = pHit->pPartySplit->listJID;
                for (std::list<DWORD>::iterator itJID = jids.begin(); itJID != jids.end();
                     ++itJID)
                {
                    CGObjPC* pMember = CGame::FindPCByJID(*itJID);
                    if (pMember && GObj_Cast(pMember)->GetLifeState() == 1)
                    {
                        Skill::sDamageReturnData* pCopy = Skill::sDamageReturnData::New();
                        *pCopy = *pHit->pPartySplit;
                        pMember->m_SkillBlock.AddDamageReturn(pCopy);
                    }
                }
                Skill::sDamageReturnData::Delete(&pHit->pPartySplit);
            }
            Skill::sDamageReturnData::Delete(&pHit->pPartySplit);
            pHit->pPartySplit = NULL;
        }

        if (pSkill->IsHurting())
        {
            const DWORD* pDmgt = pSkill->ParamValueAt(SKILLPTR_dmgt);
            if (pDmgt)
            {
                int nHP = 0;
                int nMP = 0;
                if (pDmgt[0])
                    nHP = DrainShare(pDmgt[0], pHit->dwDamage, pTarget);
                // BUG(GS-1352): the MP share is capped by the target's HP (slot 66), not its MP.
                if (pDmgt[1])
                    nMP = DrainShare(pDmgt[1], pHit->dwDamage, pTarget);
                if (nHP || nMP)
                    pCaster->Recover(nHP, nMP, 0x40);
            }
            if (pHit->dw10)
            {
                // The hit of the target's shield: its 'pw' block (+0x5C of the parameter block)
                // loses the damage.
                Skill::sSkillActor* pShield = pTarget->m_SkillBlock.m_pShieldBuff;
                if (pShield)
                {
                    Skill::sProtectionWallData* pWall = pShield->pData->pProtectionWall;
                    DWORD& dwLeft = pWall->dwHitsLeft;
                    if (dwLeft < pHit->dwDamage)
                        dwLeft = 0;
                    else
                        dwLeft -= pHit->dwDamage;
                }
            }
            else
            {
                if (!(pTarget->m_AbnormalStatus.m_dwMask & 0x40)
                    && GObj_Cast(pTarget)->GetMotionState() == 4)
                {
                    pTarget->ChangeMotion(0);
                }
                if (GObj_Cast(pCaster)->IsPC() == 1 && pHit->dw54)
                {
                    DWORD dwCount = 1;
                    WORD wChance =
                        GetSingleton_CFormulae()->CalcLevelWeight(pTarget, pCaster, &dwCount);
                    if (rand() % 10000 < wChance)
                    {
                        BYTE* pParty;
                        if (GObj_Cast(pTarget)->IsMonster()
                            && GObj_Cast(pTarget)->IsPartySupportMonster()
                            && (pParty = static_cast<CGObjPC*>(pCaster)->GetParty()) != NULL
                            && (((const CParty*)pParty)->m_byType & 1))
                        {
                            ((CParty*)pParty)->GiveHwanPoints(pTarget, dwCount);
                        }
                        else
                        {
                            static_cast<CGObjPC*>(pCaster)->AddHwanCount((int)dwCount, (int)pHit->dwTargetID);
                        }
                    }
                }
                DWORD dwAmount = pHit->dwDamage;
                if (pHit->dw40)
                    dwAmount = (DWORD)pTarget->GetCurHP();
                pTarget->TakeDamage((INT_PTR)pCaster, (int)dwAmount, (int)pHit->dw1C, 1, 0);
                if (GObj_Cast(pCaster)->IsPC() && dwAmount > 1)
                    pCaster->m_SkillBlock.RecoverLinks(dwAmount);
                DWORD dwMask = pTarget->m_AbnormalStatus.m_dwMask;
                if (!(dwMask & 0x1000000))
                {
                    if (dwMask & 0x40)
                    {
                        pTarget->m_AbnormalStatus.RemoveStatus(6);
                        pTarget->SetMotionState(0, 0xFF, 0.0f);
                    }
                    if ((pTarget->m_AbnormalStatus.m_dwMask & 0x4000)
                        && pTarget->m_SkillBlock.Roll(25, 0x10000000))
                    {
                        pTarget->m_AbnormalStatus.RemoveStatus(14);
                    }
                }
            }
        }

        pHit->ApplyStatus(pTarget);
        if (pHit->byHits)
            pTarget->RollBeserkState(1, pHit->byHits);
        if (pHit->byBlocked)
            pTarget->RollBeserkState(2, pHit->byBlocked);
        if (pHit->dw38)
            pTarget->m_SkillBlock.UpdateCast();
        if (pHit->dw24)
        {
            // The target moves to the hit's new place.
            const GOBJ_PLACE* pPlace = &GObj_Cast(pTarget)->GetPlace();
            Vector3 vFrom;
            vFrom.x = pPlace->x;
            vFrom.y = pPlace->y;
            vFrom.z = pPlace->z;
            WORD wRegion;
            const WORD* pRegion = GObj_Cast(pTarget)->GetRegionID(&wRegion);
            Vector3 vOffset;
            RegionID::GetOffset(&vOffset, &pHit->vPos, &vFrom, pRegion, &pHit->wRegionID);
            pTarget->MoveBy(&vOffset);
        }
        if (pHit->dw3C)
            pTarget->SetMotionState(pHit->byMoveKind, pHit->by45, pHit->fMoveTime);

        if (pTarget->IsMercenarySiegeOrMonster())
        {
            SKILL_DAMAGE_EVENT ev;
            ev.dwDamage2 = 0;
            ev.dw0C = 0;
            ev.by14 = 0;
            ev.dw10 = 0;
            const DWORD* pDtnt = pSkill->ParamValueAt(SKILLPTR_dtnt);
            DWORD dwSource = pTargetBlock->dwMainTargetID;
            if (pDtnt && dwSource)
                ev.dwSourceID = dwSource;
            else
                ev.dwSourceID = GObj_Cast(pCaster)->m_dwGameID;
            ev.dwDamage = pHit->dwDamage;
            if (pTarget->IsAliveSiegeOrMonster())
            {
                // The threat, less the skill's 'dtnt' and the weapon parts of 'pwdt' / 'mwdt'.
                ev.dwDamage2 = pHit->dw1C;
                if (GObj_Cast(pCaster)->IsPC())
                {
                    pCaster->m_SkillBlock.ShareDamageWithLink(pTarget, (int*)&ev.dwDamage2);
                }
                if (pDtnt)
                {
                    ev.dwDamage2 -= pDtnt[0];
                    ev.dw0C -= pDtnt[1];
                }
                const DWORD* pPwdt = pSkill->ParamValueAt(SKILLPTR_pwdt);
                if (pPwdt)
                    ev.dwDamage2 -= GetSingleton_CFormulae()->CalcWeaponPhyValue(pCaster, *pPwdt);
                const DWORD* pMwdt = pSkill->ParamValueAt(SKILLPTR_mwdt);
                if (pMwdt)
                    ev.dwDamage2 -= GetSingleton_CFormulae()->CalcWeaponMagValue(pCaster, *pMwdt);
            }
            if (pHit->dwDamage || ev.dwDamage2 || ev.dw0C)
                pTarget->m_pCmdSource->OnEvent(2, (DWORD_PTR)&ev, 0);
        }
        else if (GObj_Cast(pTarget)->IsPC() == 1)
        {
            pTarget->SetStateByte13(0);
        }
    }
}

// sub_593F50 (__cdecl): the target vector is walked with checked iterators in the binary
// (Xran / Xinvarg); plain iterators here.
void Skill::sSkillActor::ApplyEffects(CGObjChar* pChar)
{
    const RefSkill* pSkill = pData->pSkill;
    Skill::sSkillPreEngageData* pTargets = pTargetBlock;
    SkillTargetVector::iterator it;

    // 'mcap': a dead monster target gives the caster the item of the reference object.
    const DWORD* pMcap = Ptr(pSkill, SKILLPTR_mcap);
    if (pMcap)
    {
        const RefObjCommon* pItemRef = GetSingleton_CGameReferenceData()->FindRefObj((int)pMcap[1]);
        if (pItemRef)
        {
            SkillTargetVector& targets = pTargetBlock->vecTargets;
            for (it = targets.begin(); it != targets.end(); ++it)
            {
                CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                if (pObj && Obj(pObj)->IsMonster() && Obj(pObj)->GetLifeState() != 1)
                {
                    DWORD dwOwnerID = Obj(pChar)->m_dwGameID;
                    const char* pszCode = pItemRef->CodeName128.c_str();
                    pChar->ForceDropItem((DWORD_PTR)pszCode, 1, dwOwnerID, 0, 0, 0,
                                         Obj(pObj)->GetRefObjID(), 0);
                }
            }
        }
    }

    // 'msch': the transformation; the action becomes the block's transform buff.
    const DWORD* pMsch = Ptr(pSkill, SKILLPTR_msch);
    if (pMsch)
    {
        switch (pMsch[0])
        {
        case 1:
            {
                const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj((int)pTargets->dwMschValue);
                if (pRef)
                    ((CGObjPC*)pChar)->TransformToRef(pRef);
            }
            break;
        case 2:
            {
                CGObjChar* pObj = CGame::FindObjectByID(pTargets->dwMschValue);
                if (pObj && Obj(pObj)->IsPC())
                    ((CGObjPC*)pChar)->TransformToObject(pObj);
            }
            break;
        case 5:
        case 6:
            if (Obj(pChar)->IsMonster())
                ((CGObjMob*)pChar)->SetSummoned(*(const BYTE*)pMsch);
            break;
        }
        pChar->m_SkillBlock.m_pTransformBuff = this;
    }

    // 'tran': every living target recovers HP / MP.
    const DWORD* pTran = Ptr(pSkill, SKILLPTR_tran);
    if (pTran)
    {
        SkillTargetVector& targets = pTargets->vecTargets;
        for (it = targets.begin(); it != targets.end(); ++it)
        {
            CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
            if (pObj && Obj(pObj)->GetLifeState() == 1)
            {
                pObj->Recover((int)Ptr(pSkill, SKILLPTR_tran)[0],
                              (int)Ptr(pSkill, SKILLPTR_tran)[1], 0x40);
            }
        }
    }

    BOOL bSendBuff = FALSE;
    if (!Row(pSkill)->Param[0])
    {
        BOOL bOther = Ptr(pSkill, SKILLPTR_resu) || Ptr(pSkill, SKILLPTR_curt)
            || Ptr(pSkill, SKILLPTR_cura) || Ptr(pSkill, SKILLPTR_dtnt)
            || Ptr(pSkill, SKILLPTR_tant) || Ptr(pSkill, SKILLPTR_tnt2);
        const DWORD* pHeal = Ptr(pSkill, SKILLPTR_heal);
        if (!pHeal)
        {
            bSendBuff = bOther;
        }
        else
        {
            // 'heal': HP, HP percent, MP, MP percent; GET_HLRU adds its parameter to both
            // percentages.
            DWORD dwHP = pHeal[0];
            DWORD dwHPPercent = pHeal[1];
            DWORD dwMP = pHeal[2];
            DWORD dwMPPercent = pHeal[3];
            const DWORD* pHlru = Ptr(pSkill, SKILLPTR_GET_HLRU);
            if (pHlru)
            {
                const DWORD* pParam = pChar->m_SkillBlock.FindParam(*pHlru);
                if (pParam)
                {
                    dwHPPercent += pParam[1];
                    dwMPPercent += pParam[1];
                }
            }
            SkillTargetVector& targets = pTargets->vecTargets;
            const DWORD* pEfr1 = Ptr(pSkill, SKILLPTR_efr1);
            bSendBuff = TRUE;
            if (!targets.size())
            {
                if (!Row(pSkill)->Target_Required && Obj(pChar)->GetLifeState() == 1)
                {
                    pChar->m_SkillBlock.ApplyActionHeal(dwHPPercent, (int)dwHP, pChar, (int)dwMP,
                                                        dwMPPercent, pSkill);
                }
            }
            else if (pEfr1 && pEfr1[1] == 6)
            {
                // Each target's share (+5) of the amounts; the percentages stay whole.
                for (it = targets.begin(); it != targets.end(); ++it)
                {
                    CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                    if (!pObj || !Obj(pObj)->IsChar())
                        continue;
                    double dShare = (double)it->by05 / 100.0;
                    const DWORD* pAmount = Ptr(pSkill, SKILLPTR_heal);
                    int nHP = (int)(__int64)((double)pAmount[0] * dShare);
                    int nMP = (int)(__int64)((double)pAmount[2] * dShare);
                    pObj->m_SkillBlock.ApplyActionHeal(dwHPPercent, nHP, pChar, nMP, dwMPPercent,
                                                       pSkill);
                }
                bSendBuff = FALSE;
            }
            else if (pEfr1 && pEfr1[1] == 7)
            {
                // efr1 +0x0C 1: only the target with the lowest HP percentage; else every
                // target. Both use 'heal' without GET_HLRU.
                float fLowest = 0.0f;
                CGObjChar* pLowest = NULL;
                for (it = targets.begin(); it != targets.end(); ++it)
                {
                    CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                    if (!pObj)
                        continue;
                    if (Ptr(pSkill, SKILLPTR_efr1)[3] == 1)
                    {
                        double dCur = (double)pObj->GetCurHP();
                        float fPercent = (float)(dCur / (double)pObj->GetMaxHP() * 100.0);
                        if (fLowest == 0.0f || fPercent < fLowest)
                        {
                            fLowest = fPercent;
                            pLowest = pObj;
                        }
                    }
                    else
                    {
                        const DWORD* pAmount = Ptr(pSkill, SKILLPTR_heal);
                        pObj->m_SkillBlock.ApplyActionHeal(pAmount[1], (int)dwHP, pChar,
                                                           (int)dwMP, pAmount[3], pSkill);
                    }
                }
                if (pLowest)
                {
                    const DWORD* pAmount = Ptr(pSkill, SKILLPTR_heal);
                    pLowest->m_SkillBlock.ApplyActionHeal(pAmount[1], (int)dwHP, pChar, (int)dwMP,
                                                          pAmount[3], pSkill);
                }
            }
            else if (!Ptr(pSkill, SKILLPTR_resu))
            {
                for (it = targets.begin(); it != targets.end(); ++it)
                {
                    CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                    if (pObj && Obj(pObj)->IsChar() && Obj(pObj)->GetLifeState() == 1)
                    {
                        pObj->m_SkillBlock.ApplyActionHeal(dwHPPercent, (int)dwHP, pChar,
                                                           (int)dwMP, dwMPPercent, pSkill);
                    }
                }
            }
        }
    }

    // The buff data: to the caster when nothing is targeted ('resu' and 'tant' + 'tnt2'
    // excepted), else to each target that is not alive ('resu') / dead (without 'resu') and is
    // not a player for 'dtnt'.
    if (bSendBuff)
    {
        SkillTargetVector& targets = pTargetBlock->vecTargets;
        if (!Row(pSkill)->Target_Required && !targets.size())
        {
            if (!Ptr(pSkill, SKILLPTR_resu)
                && (!Ptr(pSkill, SKILLPTR_tant) || !Ptr(pSkill, SKILLPTR_tnt2)))
            {
                pChar->m_SkillBlock.SendBuffData(NULL, pSkill);
            }
        }
        else
        {
            for (it = targets.begin(); it != targets.end(); ++it)
            {
                CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                if (!pObj)
                    continue;
                if (Ptr(pSkill, SKILLPTR_dtnt) && Obj(pObj)->IsPC())
                    continue;
                BYTE byLife = Obj(pObj)->GetLifeState();
                if (Ptr(pSkill, SKILLPTR_resu) ? byLife == 1 : byLife == 2)
                    continue;
                pObj->m_SkillBlock.SendBuffData(NULL, pSkill);
            }
        }
    }

    // 'resu': a dead player up to the level resu +0 is asked to accept the resurrection
    // (trs_wait_response 4, or 8 with 'rmut'): the experience back and the HP / MP of 'heal'.
    const DWORD* pResu = Ptr(pSkill, SKILLPTR_resu);
    if (pResu)
    {
        SkillTargetVector& targets = pTargetBlock->vecTargets;
        for (it = targets.begin(); it != targets.end(); ++it)
        {
            CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
            if (!pObj || !Obj(pObj)->IsPC() || Obj(pObj)->GetLifeState() != 2)
                continue;
            if ((DWORD)Obj(pObj)->GetLevel() > *Ptr(pSkill, SKILLPTR_resu))
                continue;
            int nHP = 0;
            int nMP = 0;
            const DWORD* pHeal = Ptr(pSkill, SKILLPTR_heal);
            if (pHeal)
            {
                int nMaxHP = pObj->GetMaxHP();
                int nMaxMP = pObj->GetMaxMP();
                pHeal = Ptr(pSkill, SKILLPTR_heal);
                nHP = (int)pHeal[0] - (int)((double)(pHeal[1] * (DWORD)nMaxHP) / -100.0);
                nMP = (int)pHeal[2] - (int)((double)(pHeal[3] * (DWORD)nMaxMP) / -100.0);
            }
            DWORD dwExp = CalcResurrectionExp(pObj, Ptr(pSkill, SKILLPTR_resu));
            const DWORD* pRmut = Ptr(pSkill, SKILLPTR_rmut);
            DWORD dwCasterID = Obj(pChar)->m_dwGameID;
            if (pRmut)
            {
                trs_wait_response::Post(8, dwExp, pObj, dwCasterID, 0, (DWORD)nHP, (DWORD)nMP,
                                     *pRmut);
            }
            else
            {
                trs_wait_response::Post(4, dwExp, pObj, dwCasterID, 0, (DWORD)nHP, (DWORD)nMP, 0);
            }
        }
    }

    // 'curt' / 'curl' / 'rcur': the cure of the targets (target flag 1 or a target list), else
    // of the caster for a skill with TargetGroup_Self.
    const ABNORMAL_CURE_COST* pCurt = (const ABNORMAL_CURE_COST*)Ptr(pSkill, SKILLPTR_curt);
    if (pCurt || Ptr(pSkill, SKILLPTR_curl))
    {
        const ABNORMAL_CURE_CHANCE* pCurl = (const ABNORMAL_CURE_CHANCE*)Ptr(pSkill, SKILLPTR_curl);
        const DWORD* pRcur = Ptr(pSkill, SKILLPTR_rcur);
        Skill::sSkillPreEngageData* pTargets = pTargetBlock;
        SkillTargetVector& targets = pTargets->vecTargets;
        if ((pTargets->byFlag & 1) || targets.size())
        {
            for (it = targets.begin(); it != targets.end(); ++it)
            {
                CGObjChar* pObj = CGame::FindObjectByID(it->dwGameID);
                if (pObj)
                {
                    pObj->m_AbnormalStatus.CureStatus(
                        NULL, (const ABNORMAL_CURE_COST*)Ptr(pSkill, SKILLPTR_curt),
                        (const ABNORMAL_CURE_CHANCE*)Ptr(pSkill, SKILLPTR_curl),
                        Ptr(pSkill, SKILLPTR_rcur));
                }
            }
        }
        else if (Row(pSkill)->TargetGroup_Self)
        {
            pChar->m_AbnormalStatus.CureStatus(NULL, pCurt, pCurl, pRcur);
        }
    }
}

// sub_594AC0 (__cdecl).
void Skill::sSkillActor::ApplyCharParams(CGObjChar* pChar, BOOL bNoStatsSend)
{
    const RefSkill* pSkill = pData->pSkill;
    CGCharSkillBlock* pBlock = &pChar->m_SkillBlock;
    BOOL bChanged = FALSE;
    BYTE byTargetKind = pData->byHolder;
    if (byTargetKind == 1)
    {
        if (!ApplySelfBuffParams(pChar, this, pSkill))
        {
            dwActive = 0;
            return;
        }
    }
    else if (byTargetKind == 2)
    {
        ApplyTargetBuffParams(pChar, this, pSkill);
    }

    if (!Ptr(pSkill, SKILLPTR_lnks) || pData->byHolder != Skill::SKILL_HOLDER_CASTER)
    {
        if (Ptr(pSkill, SKILLPTR_stri))
        {
            float fValue = CalcStatBonus(pChar, pSkill, SKILLPTR_stri,
                                         pData->dwStrBonus, 1);
            pChar->m_Param.Set(1, 0, (DWORD_PTR)this, fValue);
            bChanged = TRUE;
        }
        if (Ptr(pSkill, SKILLPTR_inti))
        {
            float fValue = CalcStatBonus(pChar, pSkill, SKILLPTR_inti,
                                         pData->dwIntBonus, 2);
            pChar->m_Param.Set(2, 0, (DWORD_PTR)this, fValue);
            bChanged = TRUE;
        }
    }

    // 'spda': the physical defense of the item of slot 7 (the shield) lowers parameter 5 by the
    // first value and raises 13 / 14 by the second value (both in percent, truncated).
    if (Ptr(pSkill, SKILLPTR_spda) && Obj(pChar)->IsPC())
    {
        CGItemEquip* pShield = (CGItemEquip*)pChar->GetInventoryItem(7);
        if (pShield)
        {
            int nDefense = (int)((double)Ptr(pSkill, SKILLPTR_spda)[0]
                                 * (double)pShield->m_fPD / 100.0);
            int nAttack = (int)((double)Ptr(pSkill, SKILLPTR_spda)[1]
                                * (double)pShield->m_fPD / 100.0);
            if (nDefense > 0)
                pChar->m_Param.Set(5, 0, (DWORD_PTR)this, (float)-(double)nDefense);
            if (nAttack > 0)
            {
                float fAttack = (float)nAttack;
                pChar->m_Param.Set(13, 0, (DWORD_PTR)this, fAttack);
                pChar->m_Param.Set(14, 0, (DWORD_PTR)this, fAttack);
            }
            bChanged = TRUE;
        }
    }

    if (Ptr(pSkill, SKILLPTR_dmgr))
    {
        if (Row(pSkill)->Basic_Activity)
            pBlock->m_pDamageReturnBuff2 = this;
        else
            pBlock->m_pDamageReturnBuff = this;
    }

    // 'defp': parameters 5 / 6 get the values of the parameter block (+0x34 / +0x38) plus the
    // first two values, each at most the third value in percent of the current parameter
    // (fistp with truncation; unsigned compares).
    const DWORD* pDefp = Ptr(pSkill, SKILLPTR_defp);
    if (pDefp)
    {
        Skill::sSkillActorData* pParams = pData;
        DWORD dwFirst = pDefp[0] + pParams->dwDefBonus1;
        DWORD dwSecond = pParams->dwDefBonus2 + pDefp[1];
        if (pDefp[2])
        {
            DWORD dwCapFirst = (DWORD)(__int64)((double)pChar->m_Param.GetValue(5)
                * ((double)Ptr(pSkill, SKILLPTR_defp)[2] / 100.0));
            DWORD dwCapSecond = (DWORD)(__int64)((double)pChar->m_Param.GetValue(6)
                * ((double)Ptr(pSkill, SKILLPTR_defp)[2] / 100.0));
            if (dwFirst > dwCapFirst)
                dwFirst = dwCapFirst;
            if (dwSecond > dwCapSecond)
                dwSecond = dwCapSecond;
        }
        SetValue(pChar, this, 5, 0, dwFirst);
        SetValue(pChar, this, 6, 0, dwSecond);
        bChanged = TRUE;
    }
    const DWORD* p;
    if ((p = Ptr(pSkill, SKILLPTR_defr)) != NULL)
    {
        SetValue(pChar, this, 5, 1, p[0]);
        SetValue(pChar, this, 6, 1, Ptr(pSkill, SKILLPTR_defr)[1]);
        bChanged = TRUE;
    }
    if ((p = Ptr(pSkill, SKILLPTR_ar)) != NULL)
    {
        SetValue(pChar, this, 7, 0, p[0]);
        SetValue(pChar, this, 8, 0, Ptr(pSkill, SKILLPTR_ar)[1]);
        bChanged = TRUE;
    }
    if (ApplyStatParams(pChar, this, pSkill))
        bChanged = TRUE;
    ApplySpeedParams(pChar, this, pSkill);
    if (Ptr(pSkill, SKILLPTR_hide))
        ApplyHideParams(pChar, this, pSkill);
    if (Ptr(pSkill, SKILLPTR_dtt))
        pBlock->m_pAction21C = this;
    if (Ptr(pSkill, SKILLPTR_dttp) && pData->byHolder == Skill::SKILL_HOLDER_TARGET)
        pBlock->m_pAction220 = this;
    if ((p = Ptr(pSkill, SKILLPTR_msid)) != NULL)
        SetValue(pChar, this, 188, 0, p[0]);

    pChar->m_Param.Update();
    if (Ptr(pSkill, SKILLPTR_hste) || Ptr(pSkill, SKILLPTR_hst2) || Ptr(pSkill, SKILLPTR_hst3))
        pChar->UpdateSpeed();
    if (bChanged && Obj(pChar)->IsPC() && !bNoStatsSend)
        pChar->SendCharStats();

    if ((p = Ptr(pSkill, SKILLPTR_spi)) != NULL)
        SetValue(pChar, this, 194, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_hwit)) != NULL)
        SetValue(pChar, this, 195, 0, p[0]);
    if ((p = Ptr(pSkill, SKILLPTR_msr)) != NULL)
    {
        SetValue(pChar, this, 196, 0, p[0]);
        SetValue(pChar, this, 197, 0, Ptr(pSkill, SKILLPTR_msr)[1]);
        pBlock->m_pAction2F8 = this;
    }
    if ((p = Ptr(pSkill, SKILLPTR_bldr)) != NULL)
    {
        SetValue(pChar, this, 198, 0, p[0]);
        SetValue(pChar, this, 199, 0, Ptr(pSkill, SKILLPTR_bldr)[1]);
        SetValue(pChar, this, 200, 0, Ptr(pSkill, SKILLPTR_bldr)[2]);
        pBlock->m_pBlockReturnBuff = this;
    }
    pBlock->AddSkillParams(pSkill);
}

// sub_596E50 (character in ebx, action pushed). The flags DWORD of the spawn has only its low
// byte set in the binary (the rest is a stack leftover); the place's WORD +0x0A is not copied
// there either.
void Skill::sSkillActor::SummonMonsters(CGObjChar* pChar)
{
    if (!Obj(pChar)->IsMonster())
        return;
    const SKILL_SUMMON_ENTRY* pTable =
        (const SKILL_SUMMON_ENTRY*)Ptr(pData->pSkill, SKILLPTR_ssou);
    if (!pTable)
        BSAssertFail();
    for (int i = 0; i < 9; ++i)
    {
        const SKILL_SUMMON_ENTRY* pEntry = &pTable[i];
        if (!pEntry->dwRefObjID)
            continue;
        // An ID the reference data does not know is skipped (the original reads through NULL).
        const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj((int)pEntry->dwRefObjID);
        if (!pRef)
        {
            BSAssertFail();
            continue;
        }
        WORD wTypeID = pRef->TypeID;
        if (!(wTypeID & 2) || (wTypeID & 0x1C) != 4 || (wTypeID & 0x60) != 0x40
            || (wTypeID & 0x780) != 0x80)
        {
            BSAssertFail();
            continue;
        }
        if (IsSameCode(pRef->CodeName128.c_str(), "MOB_RM_WINGTRIBEKNIGHT")
            || IsSameCode(pRef->CodeName128.c_str(), "MOB_RM_TAHOMET_ROC"))
        {
            LogPrintf(0x3000000, "DoSummonSkillOfUnique is Execute [ %s ]",
                      pRef->CodeName128.c_str());
        }
        const GOBJ_PLACE& placeOwn = (Obj(pChar))->GetPlace();
        GOBJ_PLACE place;
        place.dw00 = placeOwn.dw00;
        place.dw04 = placeOwn.dw04;
        place.wRegionID = placeOwn.wRegionID;
        place.w0A = 0;
        place.x = placeOwn.x;
        place.y = placeOwn.y;
        place.z = placeOwn.z;
        float fRand = (float)((double)rand() / 32767.0);
        BYTE byFlags = pEntry->byFlags & 0x0F;
        float fAngle = (float)((double)fRand * 6.283185482025146 + 0.0);
        if (pEntry->dwMax < pEntry->dwMin)
            BSAssertFail();
        DWORD dwMin = pEntry->dwMin;
        int nCount = (int)((DWORD)abs(rand()) % (pEntry->dwMax - dwMin + 1) + dwMin);
        float fRadius = (float)(int)(pChar->GetBCRadius()
                                     + pRef->BCRadius + 30);
        pChar->GetBCRadius();

        // The bosses of the dungeons spawn at their points (the drop monsters are linked).
        BOOL bDrop = FALSE;
        const BYTE* pPoint = NULL;
        BOOL bPoint = FALSE;
        const char* pszSkill = Row(pData->pSkill)->Basic_Code.c_str();
        if (IsSameCode(CodeNameOf(pChar), "MOB_SD_HAROERIS"))
        {
            bPoint = TRUE;
            if (IsSameCode(pRef->CodeName128.c_str(), "MOB_SD_HAROERIS_DROP"))
            {
                bDrop = TRUE;
                pPoint = FindSummonPoint("MOB_SD_HAROERIS_DROP");
            }
            else if (IsSameCode(pszSkill, "MSKILL_SD_HAROERIS_ATTACK08"))
            {
                pPoint = FindSummonPoint("MOB_SD_HAROERIS_SUMMON2");
            }
            else
            {
                pPoint = FindSummonPoint("MOB_SD_HAROERIS_SUMMON1");
            }
        }
        else if (IsSameCode(CodeNameOf(pChar), "MOB_SD_SETH"))
        {
            bPoint = TRUE;
            if (IsSameCode(pRef->CodeName128.c_str(), "MOB_SD_SETH_DROP"))
            {
                bDrop = TRUE;
                pPoint = FindSummonPoint("MOB_SD_SETH_DROP");
            }
            else if (Util_StrCmpNoCase(pszSkill, "MSKILL_SD_SETH_ATTACK16"))
            {
                pPoint = FindSummonPoint("MOB_SD_SETH_SUMMON1");
            }
            else if (i == 0)
            {
                pPoint = FindSummonPoint("MOB_SD_SETH_SUMMON1");
            }
            else if (i == 1)
            {
                pPoint = FindSummonPoint("MOB_SD_SETH_SUMMON2");
            }
            else
            {
                pPoint = FindSummonPoint("MOB_SD_SETH_SUMMON3");
            }
        }
        if (bPoint)
        {
            if (pPoint)
            {
                // The offsets and the radius of the point.
                const RefGameWorldNPCEntry* pEntry = (const RefGameWorldNPCEntry*)pPoint;
                place.x = (float)((double)(short)pEntry->aw1C[1] + place.x);
                place.y = (float)((double)(short)pEntry->aw1C[2] + place.y);
                place.z = (float)((double)(short)pEntry->aw1C[3] + place.z);
                fRadius = (float)pEntry->adw24[0];
            }
            else
            {
                BSAssertFail();
            }
        }

        if (nCount > 50)
        {
            LogPrintf(0x2000000, "Oooops!!!! Spawn Monster Count is over 50!!!! SkillID[%d]",
                      pEntry->dwRefObjID);
            nCount = (nCount >= 1) ? 50 : 1;
        }
        else if (nCount <= 0)
        {
            continue;
        }
        for (int n = nCount; n; --n)
        {
            CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
            GOBJ_POSITION pos;
            DWORD dwWorld = *(const DWORD*)Obj(pChar)->GetWorldID(&pos);
            CGObjChar* pNew = (CGObjChar*)pMgr->SpawnMonster(&place, dwWorld, 0, (const BYTE*)pRef,
                                                             0, 0, fAngle, fRadius, byFlags, 0,
                                                             0, 0.0f, 1);
            if (!pNew)
                continue;
            SKILL_SUMMON_EVENT ev;
            ev.dwSummonerID = Obj(pChar)->m_dwGameID;
            ev.byKind = 2;
            pNew->m_pCmdSource->OnEvent(11, (DWORD_PTR)&ev, 0);
            if (bDrop)
            {
                pNew->SetBodyMode(2, 0xFF, 0.0f, 0);
                ((CGObjMob*)pChar)->LinkMob(0, (CGObjMob*)pNew);
                ((CGObjMob*)pNew)->LinkMob(1, (CGObjMob*)pChar);
            }
        }
    }
}

// sub_5991A0
const BYTE* CReferenceData::FindAA4ByName(const std::string& strName)
{
    RefAA4Map& map = reinterpret_cast<RefAA4Map&>(m_mapGameWorldNPC);
    RefAA4Map::iterator it = map.find(strName);
    if (it == map.end())
        return NULL;
    return (const BYTE*)&it->second;
}

// sub_5990F0
const BYTE* CReferenceData::FindAA4Record(const std::string& strGroup, const std::string& strName)
{
    const std::vector<REF_AA4_RECORD>* pVec =
        (const std::vector<REF_AA4_RECORD>*)FindAA4ByName(strGroup);
    if (!pVec)
        return NULL;
    for (std::vector<REF_AA4_RECORD>::const_iterator it = pVec->begin(); it != pVec->end(); ++it)
    {
        if (IsSameString(it->str00.c_str(), strName.c_str(), 0x10001))
            return (const BYTE*)&*it;
    }
    return NULL;
}

// sub_599BE0
CZoeZoeRnd::CZoeZoeRnd()
{
}

// sub_599C40: the source clears the map in the destructor body before the member goes.
CZoeZoeRnd::~CZoeZoeRnd()
{
    m_mapBias.clear();
}

// sub_599CC0 (chance in eax, this and key pushed): the key's bias is the score the roll must not
// exceed for a hit. A new key starts at 2 * chance (- 100 after a hit); every later roll adds the
// chance (- 100 after a hit). The compares are signed.
BOOL CZoeZoeRnd::Roll(int nChance, DWORD dwKey)
{
    if (!nChance)
        return FALSE;
    if (nChance >= 100)
        return TRUE;
    if (nChance < 0)
        nChance = 0;

    int nRoll = rand() % 101;
    std::map<DWORD, int>::iterator it = m_mapBias.find(dwKey);
    if (it == m_mapBias.end())
    {
        if (nRoll <= nChance)
        {
            m_mapBias.insert(std::map<DWORD, int>::value_type(dwKey, 2 * nChance - 100));
            return TRUE;
        }
        m_mapBias.insert(std::map<DWORD, int>::value_type(dwKey, 2 * nChance));
        return FALSE;
    }
    if (nRoll > it->second)
    {
        it->second += nChance;
        return FALSE;
    }
    it->second += nChance - 100;
    return TRUE;
}

// sub_599E50
Skill::sSkillMastery* Skill::sSkillMastery::New()
{
    Skill::sSkillMastery* pMastery = g_SkillMasteryPool.Alloc();
    pMastery->byInUse = 1;
    return pMastery;
}

// sub_599E60
void Skill::sSkillMastery::Delete(Skill::sSkillMastery** ppMastery)
{
    SkillData_Delete(g_SkillMasteryPool, ppMastery);
}

// Skill::sSkillMastery::vf00 (0x599E80, chunk 85)
void Skill::sSkillMastery::Release()
{
    SkillData_Release(g_SkillMasteryPool, this, "sSkillMastery");
}

// sub_599EB0
Skill::sSkill* Skill::sSkill::New()
{
    Skill::sSkill* pSkill = g_SkillPool.Alloc();
    pSkill->byInUse = 1;
    return pSkill;
}

// sub_599EC0
void Skill::sSkill::Delete(Skill::sSkill** ppSkill)
{
    SkillData_Delete(g_SkillPool, ppSkill);
}

// Skill::sSkill::vf00 (0x599EE0, chunk 85)
void Skill::sSkill::Release()
{
    SkillData_Release(g_SkillPool, this, "sSkill");
}

// sub_593ED0
void Skill::sTargetHitResult::ApplyStatus(CGObjChar* pTarget)
{
    BOOL bAdded = FALSE;
    for (std::list<sAbnormalStatus*>::iterator it = listStatus.begin(); it != listStatus.end();
         ++it)
    {
        if (pTarget->m_AbnormalStatus.AddStatus(*it))
            bAdded = TRUE;
    }
    if (bAdded)
        pTarget->m_AbnormalStatus.SendUpdate();
}

// sub_5AA130
Skill::sSingleHitResult* Skill::sSingleHitResult::New()
{
    Skill::sSingleHitResult* pData = g_SkillSingleHitResultPool.Alloc();
    pData->byInUse = 1;
    return pData;
}

// sub_5AA190
Skill::sAbnormalStatus* Skill::sAbnormalStatus::New()
{
    Skill::sAbnormalStatus* pData = g_SkillAbnormalStatusPool.Alloc();
    pData->byInUse = 1;
    return pData;
}

// sub_5AA1F0
Skill::sHitResult* Skill::sHitResult::New()
{
    Skill::sHitResult* pData = g_SkillHitResultPool.Alloc();
    pData->byInUse = 1;
    return pData;
}

// sub_597950
Skill::sAbnormalStatus* Skill::sTargetHitResult::NewStatus()
{
    sAbnormalStatus* pStatus = Skill::sAbnormalStatus::New();
    listStatus.push_back(pStatus);
    return pStatus;
}

// sub_597A00
Skill::sTargetHitResult* Skill::sHitResult::NewTarget()
{
    sTargetHitResult* pTarget = Skill::sTargetHitResult::New();
    listTarget.push_back(pTarget);
    return pTarget;
}

// sub_597990
void Skill::sHitResult::ClearTargets()
{
    for (std::list<sTargetHitResult*>::iterator it = listTarget.begin(); it != listTarget.end();
         ++it)
    {
        Skill::sTargetHitResult::Delete(&*it);
    }
    listTarget.clear();
}

// sub_59AFF0
BOOL CGCharSkillBlock::SendLinkData(const RefSkill* pSkill, const Skill::sLinkSkillData* pLink)
{
    CGObjChar* pOwner = m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB0BE);
    const char* pszName = pLink->strName.c_str();
    pMsg->WriteBytes(&pSkill->ID, 4);
    pMsg->WriteBytes(&pLink->dwLinkActionID, 4);
    pMsg->WriteBytes(&pLink->dwPartnerID, 4);
    *pMsg << pszName;
    return m_pOwner->SendMsgToPeer(pMsg);
}

// sub_59B300: the status' value (+0x1C) is the damage; a character with no more HP than that
// takes all of it and the flag 0x80 goes out with 0xB0BC.
void CGCharSkillBlock::OnStatus24End(sGCharAbnormalStatus* pStatus)
{
    BYTE byFlag = 0;
    CGObjChar* pAttacker;
    if (m_pOwner->GetCurHP() > (int)pStatus->dw1C)
    {
        pAttacker = CGame::FindObjectByID(pStatus->dwCasterID);
        m_pOwner->TakeDamage((INT_PTR)pAttacker, pStatus->dw1C, pStatus->dw1C, 1, (INT_PTR)pStatus);
        if (m_pOwner->IsMercenarySiegeOrMonster())
        {
            SKILL_DAMAGE_EVENT ev;
            ev.dwDamage2 = 0;
            ev.dw0C = 0;
            ev.by14 = 0;
            ev.dw10 = 0;
            ev.dwSourceID = pStatus->dwCasterID;
            ev.dwDamage = pStatus->dw1C;
            if (m_pOwner->IsAliveSiegeOrMonster())
            {
                ev.dwDamage2 = pStatus->dw1C;
                if (pAttacker && GObj_Cast(pAttacker)->IsPC())
                {
                    ShareDamageWithLink(m_pOwner, (int*)&ev.dwDamage2);
                }
            }
            m_pOwner->m_pCmdSource->OnEvent(2, (DWORD_PTR)&ev, 0);
        }
    }
    else
    {
        CGObjChar* pOwner = m_pOwner;
        int nHP2 = pOwner->GetCurHP();
        int nHP = pOwner->GetCurHP();
        pAttacker = CGame::FindObjectByID(pStatus->dwCasterID);
        m_pOwner->TakeDamage((INT_PTR)pAttacker, nHP, nHP2, 1, (INT_PTR)pStatus);
        byFlag = 0x80;
    }

    CMsg* pMsg = GameMsg_Alloc(0xB0BC);
    DWORD dwValue = (WORD)pStatus->dw1C;
    DWORD dwGameID = GObj_Cast(m_pOwner)->m_dwGameID;
    BYTE byKind = 4;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&byFlag, 1);
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&dwValue, 2);
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_59DB10 (block in edi): the bytes 0 .. 2 of dwOverlap (0, 29 and 35 skipped) against the
// overlap bits of the block and against the overlap bytes (Action_Overlap, the first 'ovl2'
// value) of the skill being cast.
BOOL CGCharSkillBlock::HasOverlap(DWORD dwOverlap)
{
    DWORD dwCastOverlap = 0;
    DWORD dwCastOverlap2 = 0;
    Skill::sSkillActor* pCasting = m_pCasting;
    if (pCasting)
    {
        Skill::sSkillActorData* pActor = pCasting->pData;
        if (pActor && pActor->pSkill)
        {
            const RefSkill* pSkill =
                m_pCasting->pData->pSkill;
            dwCastOverlap = (DWORD)pSkill->Action_Overlap;
            if (pSkill->ParamValueAt(SKILLPTR_ovl2))
                dwCastOverlap2 = *pActor->pSkill->ParamValueAt(SKILLPTR_ovl2);
        }
    }
    for (int nShift = 0; nShift < 24; nShift += 8)
    {
        BYTE byOverlap = (BYTE)(dwOverlap >> nShift);
        if (!byOverlap || byOverlap == 29 || byOverlap == 35)
            continue;
        const unsigned __int64* pBits = m_aqwOverlap;
        if (pBits[byOverlap >> 6] & ((unsigned __int64)1 << (byOverlap & 0x3F)))
            return TRUE;
        if (!dwCastOverlap && !dwCastOverlap2)
            continue;
        for (int n = 0; n < 24; n += 8)
        {
            if ((BYTE)(dwCastOverlap >> n) == byOverlap || (BYTE)(dwCastOverlap2 >> n) == byOverlap)
                return TRUE;
        }
    }
    return FALSE;
}

// sub_59DE00 (block in edx, value in edi, parameter block in esi): with a parameter block every
// byte 1 of dwValue sets bit 0 of the block flags (+0x1D0) and of the parameter block (+0x3C)
// while the block's bit is clear; without one the bits of dwValue leave the block flags when
// any of them is set. eax: not used by the callers.
void CGCharSkillBlock::UpdateFlags(DWORD dwValue, Skill::sSkillActorData* pParams)
{
    DWORD& dwFlags = m_dwFlags;
    if (pParams)
    {
        for (int nShift = 0; nShift < 32; nShift += 8)
        {
            BYTE by = (BYTE)(dwValue >> nShift);
            if (by && by == 1 && !(*(BYTE*)&dwFlags & 1))
            {
                pParams->dwBlockFlags |= 1;
                dwFlags |= 1;
            }
        }
    }
    else if (dwFlags & dwValue)
    {
        dwFlags ^= dwValue;
    }
}

// sub_59DEB0 (item in eax, block in ecx): the item leaves the 17 maps of the block.
void CGCharSkillBlock::RemoveItemResists(CGItem* pItem)
{
    for (int i = 0; i < 17; ++i)
    {
        SkillItemMap& map = m_aStatusResist[i].mapByItem;
        SkillItemMap::iterator it = map.find(pItem);
        if (it != map.end())
            map.erase(it);
    }
}

// sub_59DE70: the source is only a key (the NPC callers pass themselves).
void CGCharSkillBlock::AddItemResist(int nIndex, DWORD dwValue, void* pSource)
{
    m_aStatusResist[nIndex].mapByItem.insert(SkillItemMap::value_type((CGItem*)pSource, dwValue));
}

// sub_59E7C0
int CGCharSkillBlock::SumMasteryLevels()
{
    int nSum = 0;
    for (MasteryMap::iterator it = m_mapMastery.begin(); it != m_mapMastery.end(); ++it)
    {
        const Skill::sSkillMastery* pMastery = it->second;
        if (pMastery->byState != Skill::sSkillMastery::STATE_UNUSABLE)
            nSum += pMastery->GetLevel();
    }
    return nSum;
}

// sub_59E870
BYTE CGCharSkillBlock::GetMaxMasteryLevel()
{
    BYTE byMax = 0;
    for (MasteryMap::iterator it = m_mapMastery.begin(); it != m_mapMastery.end(); ++it)
    {
        const Skill::sSkillMastery* pMastery = it->second;
        if (pMastery->byState != Skill::sSkillMastery::STATE_UNUSABLE)
        {
            BYTE byLevel = pMastery->GetLevel();
            if (byMax < byLevel)
                byMax = byLevel;
        }
    }
    return byMax;
}

// sub_59EF90 (block in eax, skill ID in ebx, action ID in edi)
Skill::sSkillActor* CGCharSkillBlock::FindBuff(DWORD dwSkillID, DWORD dwActionID)
{
    SkillBlockList& list = m_listBuff;
    for (SkillBlockList::iterator it = list.begin(); it != list.end(); ++it)
    {
        Skill::sSkillActor* pBuff = *it;
        if (pBuff->pTargetBlock->dwSkillID != dwSkillID)
            continue;
        DWORD dwState = pBuff->dwStage;
        if ((dwState == 1 || dwState == 2)
            && (!dwActionID || pBuff->pData->dwActionID == dwActionID))
        {
            return pBuff;
        }
    }
    return NULL;
}

// sub_59EFF0 (__thiscall buff)
void Skill::sSkillActor::End(int nReason)
{
    if (nReason)
    {
        dwActive = 0;
        return;
    }
    const RefSkill* pSkill = pData->pSkill;
    if (!pSkill || !pSkill->ParamValueAt(SKILLPTR_nbuf) || pData->byHolder == SKILL_HOLDER_CASTER)
        dwActive = 0;
}

// sub_59F7B0
WORD CGCharSkillBlock::DeleteItems(const char* pszCodeName, int nCount, DWORD dwValue)
{
    CGObj* pOwner = GObj_Cast(m_pOwner);
    if (pOwner->InquireSameItem(0, (DWORD_PTR)pszCodeName, 2, (DWORD)-1, 1) < nCount)
        return 0x7805;
    DWORD dwResult = 2;
    DWORD dwSlot = 13;
    while (nCount > 0)
    {
        int nFound = pOwner->InquireSameItem(0, (DWORD_PTR)pszCodeName, 1, dwSlot, 1);
        dwSlot = pOwner->InquireSameItem(0, (DWORD_PTR)pszCodeName, 0, dwSlot, 1);
        if (nFound < nCount)
        {
            pOwner->DelItem_EXT(0, dwSlot, nFound, (DWORD_PTR)&dwResult, 3, dwValue);
            if ((WORD)dwResult != 1)
                return 0x7803;
            nCount -= nFound;
        }
        else
        {
            pOwner->DelItem_EXT(0, dwSlot, nCount, (DWORD_PTR)&dwResult, 3, dwValue);
            if ((WORD)dwResult != 1)
                return 0x7803;
            nCount = 0;
        }
    }
    return 0x7800;
}

// sub_5A0240 (block in eax, owner pushed): every buff of the block leaves the parameters of the
// owner.
void CGCharSkillBlock::RemoveOwnerBuffs(CGObjChar* pOwner)
{
    SkillBlockList& list = m_listBuff;
    for (SkillBlockList::iterator it = list.begin(); it != list.end(); ++it)
        pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)*it);
}

// sub_5A03A0: an active link without a partner link is switched off and logged.
void CGCharSkillBlock::ShareDamageWithLink(CGObjChar* pOwner, int* pnDamage)
{
    Skill::sSkillActor* pLink = m_pLink;
    if (!pLink || !pLink->dwActive)
        return;
    Skill::sLinkSkillData* pPartner = pLink->pData->pLinkSkill;
    if (!pPartner)
    {
        m_pLink->dwActive = 0;
        LogPrintf(0x2000001, "Empty LinkSkillactor [%d]",
                  (m_pLink->pData->pSkill)->GetID());
        return;
    }
    CGObjChar* pTarget = CGame::FindObjectByID(pPartner->dwCasterID);
    if (!pTarget)
        return;
    int nDamage = *pnDamage;
    const RefSkill* pSkill = m_pLink->pData->pSkill;
    // The skill and its 'lkag' value are checked like sub_5A04A0 does (the original reads both
    // without a check).
    const DWORD* pdwRate = pSkill ? pSkill->ParamValueAt(SKILLPTR_lkag) : NULL;
    if (!pdwRate)
    {
        m_pLink->dwActive = 0;
        LogPrintf(0x2000001, "Empty LinkRefSkill [%d]", m_pLink->pTargetBlock->dwSkillID);
        return;
    }
    DWORD dwRate = *pdwRate;
    int nShare = (int)((double)dwRate / 100.0 * (double)nDamage);
    *pnDamage = nDamage - nShare;
    SKILL_DAMAGE_EVENT ev;
    ev.dwSourceID = GObj_Cast(pTarget)->m_dwGameID;
    ev.dwDamage2 = nShare;
    ev.dw0C = 0;
    ev.dw10 = 0;
    ev.dwDamage = 0;
    ev.by14 = 0;
    pOwner->m_pCmdSource->OnEvent(2, (DWORD_PTR)&ev, 0);
}

// sub_5A04A0: the share is amount / count of the list (a float); the two percentages of 'lkdh'
// of it are truncated by fistp and capped by its third value.
void CGCharSkillBlock::RecoverLinks(DWORD dwAmount)
{
    DWORD dwCount = (DWORD)m_listPartyLink.size();
    if (!dwCount)
        return;
    DWORD dwPer = dwAmount / dwCount;
    if (!dwPer)
        return;
    SkillBlockList& list = m_listPartyLink;
    for (SkillBlockList::iterator it = list.begin(); it != list.end(); ++it)
    {
        Skill::sSkillActor* pLink = *it;
        if (!pLink->dwActive)
            continue;
        Skill::sSkillActorData* pActor = pLink->pData;
        Skill::sLinkSkillData* pPartner = pActor->pLinkSkill;
        if (!pPartner)
        {
            pLink->dwActive = 0;
            LogPrintf(0x2000001, "Empty LinkSkillactor [%d]", (pActor->pSkill)->GetID());
            continue;
        }
        CGObjChar* pTarget = CGame::FindObjectByID(pPartner->dwCasterID);
        if (!pTarget)
            continue;
        const RefSkill* pSkill = pLink->pData->pSkill;
        const DWORD* pdwRates = pSkill ? pSkill->ParamValueAt(SKILLPTR_lkdh) : NULL;
        if (!pdwRates)
        {
            pLink->dwActive = 0;
            LogPrintf(0x2000001, "Empty LinkRefSkill [%d]", pLink->pTargetBlock->dwSkillID);
            continue;
        }
        float fPer = (float)dwPer;
        DWORD dwHP = (DWORD)(int)((double)pdwRates[0] / 100.0 * fPer);
        DWORD dwMP = (DWORD)(int)(fPer * ((double)pdwRates[1] / 100.0));
        if (dwHP >= pdwRates[2])
            dwHP = pdwRates[2];
        if (dwMP >= pdwRates[2])
            dwMP = pdwRates[2];
        pTarget->Recover(dwHP, dwMP, 0x40);
    }
}

// sub_5A1840
BYTE RefSkill::IsOverlappedBy(const RefSkill* pSkill, const RefSkill* pOther)
{
    if (!pOther || !pSkill)
        return 0;
    DWORD dwOther = (DWORD)pOther->Action_Overlap;
    DWORD dwOverlap = (DWORD)pSkill->Action_Overlap;
    for (int nShift = 0; nShift < 24; nShift += 8)
    {
        BYTE byOther = (BYTE)(dwOther >> nShift);
        BYTE by = (BYTE)(dwOverlap >> nShift);
        if (byOther == 29)
        {
            if (by == 29)
                return 1;
        }
        else if (byOther == 35)
        {
            if (by == byOther || by == 29)
                return 1;
        }
    }
    return 0;
}

// sub_59D760
const RefSkill* CGCharSkillBlock::FindTopSkillOfGroup(DWORD dwGroupID)
{
    SkillIDVector& vecSkill = m_vecSkillID;
    DWORD dwTopLevel = 0;
    const RefSkill* pTop = NULL;
    for (SkillIDVector::iterator it = vecSkill.begin(); it != vecSkill.end(); ++it)
    {
        const CReferenceData::RefSkillMap& skills =
            GetSingleton_CGameReferenceData()->m_mapSkill;
        CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(*it);
        const RefSkill* pSkill = itSkill == skills.end() ? NULL : itSkill->second;
        // A learned skill ID the reference data does not know is skipped (the original reads it
        // through NULL).
        if (!pSkill)
            continue;
        if ((DWORD)pSkill->GroupID == dwGroupID && pSkill->Basic_Level > dwTopLevel)
        {
            pTop = pSkill;
            dwTopLevel = pSkill->Basic_Level;
        }
    }
    return pTop;
}

// sub_59E270. The binary deletes its own copy of the pointer (the caller's stays set).
BOOL CGCharSkillBlock::RemoveBuff(Skill::sSkillActor* pAction)
{
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
    {
        if (*it == pAction)
        {
            RemoveSkillParams(pAction->pData->pSkill);
            m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
            Skill::sSkillActor::Delete(&pAction);
            m_listBuff.erase(it);
            return TRUE;
        }
    }
    return FALSE;
}

// sub_59F020. The binary deletes its own copy of the pointer (the caller's stays set).
BOOL CGCharSkillBlock::EndBuff(Skill::sSkillActor* pAction)
{
    if (!pAction || pAction->dwActive != 1)
        return FALSE;
    if (SkillActionHandler(6, m_pOwner, pAction) == 3)
    {
        CMsg* pMsg = GameMsg_Alloc(0xB072);
        BYTE byOne = 1;
        pMsg->WriteBytes(&byOne, 1);
        pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
        CGObj::SendToRegion(m_pOwner, pMsg);
    }
    if (RemoveBuff(pAction))
        return TRUE;
    Skill::sSkillActor::Delete(&pAction);
    return FALSE;
}

// sub_59E430: list::remove (sub_5A2AA0).
void CGCharSkillBlock::RemovePartyLink(Skill::sSkillActor* pAction)
{
    m_listPartyLink.remove(pAction);
}

// sub_59E450. The early 'mov ax, error' returns leave the upper half of eax as it was (0 or the
// mastery entry); only ax is reproduced.
WORD CGCharSkillBlock::CanLearnSkill(DWORD dwSkillID)
{
    const CReferenceData::RefSkillMap& skills =
        GetSingleton_CGameReferenceData()->m_mapSkill;
    CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(dwSkillID);
    const RefSkill* pSkill = itSkill == skills.end() ? NULL : itSkill->second;
    if (!pSkill)
    {
        BSAssertFail();
        return 0x3409;
    }
    CGObjChar* pOwner = m_pOwner;
    if (!GObj_Cast(pOwner)->IsPC() || !pSkill->ReqLearn_SP)
        return 0x3409;

    const int* pnMastery = &pSkill->ReqCommon_Mastery1;
    const BYTE* pbyMasteryLevel = &pSkill->ReqCommon_MasteryLevel1;
    for (int i = 0; i < 2; ++i)
    {
        if (pnMastery[i])
        {
            const Skill::sSkillMastery* pMastery = FindMastery(pnMastery[i]);
            if (!pMastery)
                return 0x3401;
            if (pbyMasteryLevel[i] > pMastery->GetLevel())
                return 0x3402;
        }
    }
    // The parameters (slot 65) are truncated with _ftol2 and compared signed.
    if (pSkill->ReqCommon_Str &&
        (int)(unsigned short)pSkill->ReqCommon_Str > (int)pOwner->GetParam(1))
        return 0x3403;
    if (pSkill->ReqCommon_Int &&
        (int)(unsigned short)pSkill->ReqCommon_Int > (int)pOwner->GetParam(2))
        return 0x3404;

    BYTE byRace = pSkill->ReqLearn_Race;
    if (byRace != 3 && byRace != GObj_Cast(pOwner)->m_pRecord->m_pRefObj->Country)
        return 0x3405;

    const RefSkill* pLearned = FindTopSkillOfGroup(pSkill->GroupID);
    if (pLearned)
    {
        if (Row(pLearned)->Basic_Level + 1 != pSkill->Basic_Level)
            return 0x3406;
    }
    else if (pSkill->Basic_Level != 1)
    {
        return 0x340C;
    }

    const int* pnReqSkill = &pSkill->ReqLearn_Skill1;
    const BYTE* pbyReqLevel = &pSkill->ReqLearn_SkillLevel1;
    for (int i = 0; i < 3; ++i)
    {
        if (pnReqSkill[i])
        {
            const RefSkill* pReq = FindTopSkillOfGroup(pnReqSkill[i]);
            if (!pReq)
                return 0x3406;
            if (pbyReqLevel[i] > Row(pReq)->Basic_Level)
                return 0x3407;
        }
    }
    // Unsigned compare (sbb); eax is the full 0x3400 / 0x340A here.
    CInstancePC* pRecord = (CInstancePC*)GObj_Cast(pOwner)->m_pRecord;
    if ((unsigned int)pRecord->RemainSkillPoint < (unsigned int)pSkill->ReqLearn_SP)
        return 0x340A;
    return 0x3400;
}

// sub_59E710. The binary passes ecx to slot 7 unused. 0 (the result of slot 7) for a non-player.
DWORD CGCharSkillBlock::GetBasicAttackSkillID()
{
    CGObjChar* pOwner = m_pOwner;
    BOOL bPC = GObj_Cast(pOwner)->IsPC();
    if (!bPC)
        return bPC;
    WORD wTypeID;
    return GetWeaponSkillID(*pOwner->GetWeaponTypeID(&wTypeID) & 0xF800);
}

// sub_59E750
BYTE CGCharSkillBlock::GetMasteryLevel(DWORD dwMasteryID)
{
    const Skill::sSkillMastery* pMastery = FindMastery(dwMasteryID);
    if (pMastery)
        return pMastery->GetLevel();
    return 0;
}

// sub_59E770: 0 without the skill or its GET_MAAT parameter; a missing mastery counts as 1.
BYTE CGCharSkillBlock::GetSkillMasteryLevel(const RefSkill* pSkill)
{
    BYTE byResult = 0;
    if (pSkill && pSkill->ParamValueAt(SKILLPTR_GET_MAAT))
    {
        BYTE byLevel2 = 1;
        BYTE byLevel1 = 1;
        if (Row(pSkill)->ReqCommon_Mastery1)
            byLevel1 = GetMasteryLevel(Row(pSkill)->ReqCommon_Mastery1);
        if (Row(pSkill)->ReqCommon_Mastery2)
            byLevel2 = GetMasteryLevel(Row(pSkill)->ReqCommon_Mastery2);
        byResult = byLevel1;
        if (byLevel1 <= byLevel2)
            return byLevel2;
    }
    return byResult;
}

// sub_5A02A0: the up to five 'setv' parameters of the skill. eax: NULL without the skill, the
// skill without parameters, else 0 (the empty slot) or the last erase count (sub_5A2940).
INT_PTR CGCharSkillBlock::RemoveSkillParams(const RefSkill* pSkill)
{
    if (!pSkill)
        return 0;
    const DWORD* const* ppParam = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_setv);
    if (!ppParam[0])
        return (INT_PTR)pSkill;
    INT_PTR nResult = 0;
    for (int i = 0; i < 5; ++i)
    {
        if (!ppParam[i])
            return 0;
        nResult = (INT_PTR)m_mapParam.erase(*ppParam[i]);
    }
    return nResult;
}

// sub_5A16C0 (CGObjChar::vf377 (1, NULL), the COS owner (2, NULL), a skill request (4, NULL)):
// every active buff (+0x18 the actor: BYTE +0x20 == 1, the skill's Basic_Activity set) whose
// 'skc' block shares a bit with byFlags, or that overlaps pOther, is ended: event 6 of its
// action handler (3: 0xB072 to the region), its parameters, its keeper entries and the action.
void CGCharSkillBlock::EndBuffsByFlags(BYTE byFlags, const RefSkill* pOther)
{
    CGObjChar* pOwner = m_pOwner;
    SkillBlockList& list = m_listBuff;
    SkillBlockList::iterator it = list.begin();
    while (it != list.end())
    {
        Skill::sSkillActor* pBuff = *it;
        Skill::sSkillActorData* pActor = pBuff->pData;
        const RefSkill* pSkill = pActor->pSkill;
        if (!Row(pSkill)->Basic_Activity || pActor->byHolder != Skill::SKILL_HOLDER_CASTER)
        {
            ++it;
            continue;
        }
        const BYTE* pSkc = (const BYTE*)pSkill->ParamValueAt(SKILLPTR_skc);
        if ((!pSkc || !(byFlags & pSkc[4])) && !RefSkill::IsOverlappedBy(pSkill, pOther))
        {
            ++it;
            continue;
        }
        if (SkillActionHandler(6, pOwner, (Skill::sSkillActor*)pBuff) == 3)
        {
            CMsg* pMsg = GameMsg_Alloc(0xB072);
            BYTE byOne = 1;
            pMsg->WriteBytes(&byOne, 1);
            pMsg->WriteBytes(&pBuff->pData->dwActionID, 4);
            CGObj::SendToRegion(pOwner, pMsg);
        }
        RemoveSkillParams(pSkill);
        pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pBuff);
        Skill::sSkillActor* pAction = (Skill::sSkillActor*)pBuff;
        Skill::sSkillActor::Delete(&pAction);
        it = list.erase(it);
    }
}

// sub_5A1890 (ecx unused)
void CGCharSkillBlock::GetTopMasteries(DWORD* pdwFirst, DWORD* pdwSecond)
{
    *pdwSecond = 0;
    *pdwFirst = 0;
    MasteryVector vecMastery;
    for (MasteryMap::iterator it = m_mapMastery.begin(); it != m_mapMastery.end(); ++it)
    {
        Skill::sSkillMastery* pMastery = it->second;
        if (pMastery->byState != Skill::sSkillMastery::STATE_UNUSABLE && pMastery->GetLevel())
            vecMastery.push_back(pMastery);
    }
    std::sort(vecMastery.begin(), vecMastery.end(), MasteryLevelGreater());
    if (vecMastery.size())
        *pdwFirst = (DWORD)vecMastery[0]->pRecord->MasteryID;
    if (vecMastery.size() > 1)
        *pdwSecond = (DWORD)vecMastery[1]->pRecord->MasteryID;
}

// sub_5A1A20: the roll of m_Rnd (sub_599CC0) for a positive chance.
BOOL CGCharSkillBlock::Roll(int nChance, DWORD dwFlags)
{
    if (nChance > 0)
        return m_Rnd.Roll(nChance, dwFlags);
    return 0;
}

// sub_5A1A40: the sum is unsigned (fild + 2^32 for a negative int) and kept as a float; the
// product / 100.0 is rounded to a float, then truncated (fistp qword, low DWORD).
int CGCharSkillBlock::GetCastDelay(const RefSkill* pSkill)
{
    const RefSkill* pRow = Row(pSkill);
    if (pRow->Basic_Activity != 2 || (DWORD)pRow->Action_ActionDuration == 0)
        return pRow->Action_ReuseDelay;
    float fTime = (float)((double)(DWORD)pRow->Action_CastingTime
                          + (double)(DWORD)pRow->Action_ActionDuration);
    float fDelay = (float)(m_pOwner->GetParam(140) * fTime / 100.0);
    return (int)(__int64)fDelay;
}

// ---------------------------------------------------------------------------------------------
// Chunk 7

// sub_59B220
void CGCharSkillBlock::SendSkillResult(const Skill::sHitResult* pResult, const RefSkill* pSkill)
{
    CGObjChar* pOwner = m_pOwner;
    CMsg* pMsg = GameMsg_Alloc(0xB0BC);
    DWORD dwGameID = GObj_Cast(pOwner)->m_dwGameID;
    BYTE byKind = 2;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&pSkill->ID, 4);
    pResult->Write(pMsg);
    CGObj::SendToRegion(pOwner, pMsg);
}

// sub_59B2A0
void CGCharSkillBlock::SendObjectResult(DWORD dwObjectID, const Skill::sHitResult* pResult)
{
    CMsg* pMsg = GameMsg_Alloc(0xB0BC);
    BYTE byKind = 3;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwObjectID, 4);
    pResult->Write(pMsg);
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_5A09F0: the percent amounts are read through the skill's pointer again (as the original).
void CGCharSkillBlock::ApplyHeal(const RefSkill* pSkill, CGObjChar* pChar, Skill::sHealData* pHeal)
{
    CGObjChar* pOwner = m_pOwner;
    const DWORD* pdwHeal = pSkill->ParamValueAt(SKILLPTR_heal);
    int nHP = (int)pdwHeal[0];
    int nMP = (int)pdwHeal[2];
    if (pdwHeal[1])
    {
        nHP = (int)((double)pOwner->GetMaxHP()
                    * ((double)pSkill->ParamValueAt(SKILLPTR_heal)[1] / 100.0));
    }
    if (pSkill->ParamValueAt(SKILLPTR_heal)[3])
    {
        DWORD dwMP = pSkill->ParamValueAt(SKILLPTR_heal)[3] * (DWORD)pOwner->GetMaxMP();
        nMP = (int)((double)dwMP / 100.0);
    }
    int nTotalHP = (int)((pOwner->m_Param.GetValue(170) / 100.0 + 1.0) * (double)nHP);
    int nTotalMP = (int)((pOwner->m_Param.GetValue(171) / 100.0 + 1.0) * (double)nMP);
    if (pSkill->ParamValueAt(SKILLPTR_mwhh))
    {
        if (!g_pFormulae)
            BSAssertFail();
        nTotalHP += g_pFormulae->CalcWeaponMagValue(pChar, *pSkill->ParamValueAt(SKILLPTR_mwhh));
    }
    if (pSkill->ParamValueAt(SKILLPTR_mwmh))
    {
        if (!g_pFormulae)
            BSAssertFail();
        nTotalMP += g_pFormulae->CalcWeaponMagValue(pChar, *pSkill->ParamValueAt(SKILLPTR_mwmh));
    }
    if (pHeal)
    {
        pHeal->nHP = nTotalHP;
        pHeal->nMP = nTotalMP;
        return;
    }
    pOwner->Recover(nTotalHP, nTotalMP, 0x40);
    if (GObj_Cast(pChar)->IsPC())
        OnHeal(pChar, pSkill, nTotalMP + nTotalHP);
}

// sub_5A1AD0: the slot 10 / slot 11 results are not used.
int CGCharSkillBlock::IsAttackableTarget(CGObjChar* pChar)
{
    CGObjChar* pOwner = m_pOwner;
    if (!pOwner->IsEnemy((INT_PTR)pChar, 0))
        return 0;
    DWORD dwOut = 0;
    int nResult;
    if (GObj_Cast(pOwner)->IsPC())
    {
        nResult = pOwner->CheckAttackable((INT_PTR)pChar, 3, (INT_PTR)&dwOut);
    }
    else
    {
        GObj_Cast(pOwner)->IsMonster();
        nResult = pOwner->CheckAttackable((INT_PTR)pChar, 1, (INT_PTR)&dwOut);
    }
    if (nResult)
    {
        if (GObj_Cast(pChar)->IsPC())
        {
            if (pChar->IsRiding())
                return 0;
        }
        else
        {
            GObj_Cast(pChar)->IsCOS();
        }
    }
    return nResult;
}

// sub_5A1B70: the party pointers (+0x1CB8) are tested before the IDs are compared.
BOOL CGCharSkillBlock::IsPartyMember(CGObjChar* pChar)
{
    CGObjChar* pOwner = m_pOwner;
    if (!GObj_Cast(pOwner)->IsPC())
        return FALSE;
    // pChar need not be a player: no party then (GetParty).
    if (!static_cast<CGObjPC*>(pOwner)->GetParty() || !static_cast<CGObjPC*>(pChar)->GetParty())
        return FALSE;
    DWORD dwPartyID = static_cast<CGObjPC*>(GObj_Cast(pOwner))->GetPartyID();
    return dwPartyID == static_cast<CGObjPC*>(GObj_Cast(pChar))->GetPartyID();
}

// sub_5A1BB0
BOOL CGCharSkillBlock::IsOwnGuildSiegeObject(CGObjChar* pChar)
{
    CGObjChar* pOwner = m_pOwner;
    DWORD dwGuildID;
    if (GObj_Cast(pOwner)->IsSiegeObjectType2())
    {
        dwGuildID = ((CGObjSiegeObject*)pOwner)->GetOwnerGuildID();
    }
    else
    {
        if (!GObj_Cast(pOwner)->IsSiegeStructType4())
            return FALSE;
        dwGuildID = ((CGObjSiegeStruct*)pOwner)->GetOwnerGuildID();
    }
    if (dwGuildID && dwGuildID == ((CGObjPC*)pChar)->GetGuildID())
        return TRUE;
    return FALSE;
}

// sub_5A1CE0 (__stdcall block, skill ID; CSocketOptionOP::PutoutTheBindingItem): the entry of
// the skill leaves the learned skills (RemoveSkill inlined), then every buff of the reference
// skill that is not in state 2 ends like in the skill change above (slot 6 of the handler, 0xB072
// {1, action ID} to the region when it answers 3, the parameters, the parameter keeper, the
// action), and the skill lists are rebuilt.
void CGCharSkillBlock::RemoveGrantedSkill(DWORD dwSkillID)
{
    RemoveSkill(dwSkillID);
    const RefSkill* pSkill = FindRefSkill(dwSkillID);
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
    {
        Skill::sSkillActor* pAction = *it;
        Skill::sSkillActorData* pParams = pAction->pData;
        if (pParams->byHolder == Skill::SKILL_HOLDER_TARGET || pParams->pSkill != pSkill)
        {
            ++it;
            continue;
        }
        if (SkillActionHandler(6, m_pOwner, pAction) == 3)
        {
            CMsg* pMsg = GameMsg_Alloc(0xB072);
            BYTE byOne = 1;
            pMsg->WriteBytes(&byOne, 1);
            pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
            CGObj::SendToRegion(m_pOwner, pMsg);
        }
        RemoveSkillParams(pAction->pData->pSkill);
        m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
        Skill::sSkillActor::Delete(&pAction);
        it = m_listBuff.erase(it);
    }
    RebuildSkillLists();
}

// ---------------------------------------------------------------------------------------------
// Chunk 7b: the resistances against the abnormal states (sub_590680 reads them)

// sub_599740
DWORD Skill::sSkillRecoveryStatus::GetTopValue()
{
    if (mapValue.empty())
        return 0;
    std::multimap<DWORD, DWORD>::iterator it = mapValue.end();
    --it;
    return it->first;
}

// sub_5999E0
void SKILL_STATUS_RESIST::Query(int* pnItemSum, int* pnLevel, int* pnValue)
{
    int nSum = 0;
    *pnValue = 0;
    *pnLevel = 0;
    *pnItemSum = 0;
    if (!mapByLevel.empty())
    {
        std::map<DWORD, Skill::sSkillRecoveryStatus*>::iterator it = mapByLevel.end();
        --it;
        *pnLevel = (int)it->first;
        it = mapByLevel.end();
        --it;
        *pnValue = (int)it->second->GetTopValue();
    }
    for (std::map<CGItem*, DWORD>::iterator it = mapByItem.begin(); it != mapByItem.end(); ++it)
        nSum += it->second;
    *pnItemSum = nSum;
}

// sub_59DE50
void CGCharSkillBlock::GetStatusResist(int nIndex, int* pnLevel, int* pnValue, int* pnItemSum)
{
    m_aStatusResist[nIndex].Query(pnItemSum, pnLevel, pnValue);
}

// sub_5A0B80
void CGCharSkillBlock::ApplyDefenderBuffs(CGObjChar* pAttacker, const RefSkill* pSkill,
                                          Skill::sTargetHitResult* pHit,
                                          Skill::sSingleHitResult* pSingle, BOOL bBlocked)
{
    CGObjChar* pOwner = m_pOwner;
    if (pSingle->dwDamage && (pSingle->dwPhyDamage || pSingle->dwMagDamage))
    {
        // 'dmgr': the active buff +0x204, else +0x208; a roll (kind 70) on [0], range [3].
        Skill::sSkillActor* pReturnBuff = m_pDamageReturnBuff;
        if (!pReturnBuff || pReturnBuff->dwActive != 1)
            pReturnBuff = m_pDamageReturnBuff2;
        if (pReturnBuff && !GObj_Cast(pAttacker)->IsSiegeStruct())
        {
            const RefSkill* pBuffSkill = pReturnBuff->pData->pSkill;
            if (RegionID::IsNear(&Char_Place(pAttacker)->wRegionID, &Char_Place(pOwner)->wRegionID))
            {
                const DWORD* pDmgr = pBuffSkill->ParamValueAt(SKILLPTR_dmgr);
                float fDistance = Char_Distance(pOwner, pAttacker);
                if ((double)pDmgr[3] > fDistance
                    && Roll((int)pDmgr[0], SKILL_ROLL_DAMAGE_RETURN))
                {
                    ReturnDamage(pHit, pSingle, pBuffSkill->ParamValueAt(SKILLPTR_dmgr),
                                 pAttacker, pSkill, pOwner);
                }
            }
        }

        // 'bldr' (a blocked hit only; such a hit goes on only with this buff): no roll, range [0].
        Skill::sSkillActor* pBladeBuff = m_pBlockReturnBuff;
        if (pBladeBuff && bBlocked)
        {
            const RefSkill* pBuffSkill = pBladeBuff->pData->pSkill;
            if (RegionID::IsNear(&Char_Place(pAttacker)->wRegionID, &Char_Place(pOwner)->wRegionID))
            {
                float fDistance = Char_Distance(pOwner, pAttacker);
                const DWORD* pBldr = pBuffSkill->ParamValueAt(SKILLPTR_bldr);
                if ((double)pBldr[0] > fDistance)
                    ReturnDamage(pHit, pSingle, pBldr, pAttacker, pSkill, pOwner);
            }
        }

        // 'lkdr': the links of the character pass a share to their partners.
        SkillBlockList& links = m_listLink;
        if (!links.empty())
        {
            for (SkillBlockList::iterator it = links.begin(); it != links.end(); ++it)
            {
                Skill::sSkillActor* pLink = *it;
                if (!pLink->dwActive)
                    continue;
                Skill::sSkillActorData* pActor = pLink->pData;
                Skill::sLinkSkillData* pPartnerLink = pActor->pLinkSkill;
                if (!pPartnerLink)
                {
                    pLink->dwActive = 0;
                    LogPrintf(0x2000001, "Empty LinkSkillactor [%d]",
                              (pActor->pSkill)->GetID());
                    continue;
                }
                const RefSkill* pLinkSkill = pActor->pSkill;
                CGObjChar* pPartner = CGame::FindObjectByID(pPartnerLink->dwCasterID);
                if (!pPartner)
                    continue;
                int nPhy = 0;
                int nMag = 0;
                int nShare;
                const DWORD* pLkdr = pLinkSkill->ParamValueAt(SKILLPTR_lkdr);
                DWORD dwRate = pLkdr[1];
                if (dwRate == 100)
                {
                    nShare = (int)pSingle->dwDamage;
                }
                else
                {
                    // [0]: 4 physical / 8 magical, each with bit 1 or 2.
                    DWORD dwFlags = pLkdr[0];
                    if ((dwFlags & 4) && (dwFlags & 1))
                        nPhy = (int)((double)dwRate / 100.0 * (double)pSingle->dwPhyDamage);
                    if ((dwFlags & 4) && (dwFlags & 2))
                        nPhy = (int)((double)dwRate / 100.0 * (double)pSingle->dwPhyDamage);
                    if ((dwFlags & 8) && (dwFlags & 1))
                        nMag = (int)((double)dwRate / 100.0 * (double)pSingle->dwMagDamage);
                    if ((dwFlags & 8) && (dwFlags & 2))
                        nMag = (int)((double)dwRate / 100.0 * (double)pSingle->dwMagDamage);
                    nShare = nMag + nPhy;
                }
                if (!nShare)
                    continue;
                if (!pHit->pLinkShare)
                {
                    pHit->pLinkShare = NewDamageReturn(pSkill, GObj_Cast(pPartner)->m_dwGameID,
                                                       GObj_Cast(pAttacker)->m_dwGameID);
                    if (!pHit->pLinkShare)
                        continue;
                }
                pSingle->dwPhyDamage -= nPhy;
                pSingle->dwMagDamage -= nMag;
                int nDamage = (int)pSingle->dwDamage;
                if (nShare > nDamage)
                    nShare = nDamage;
                pSingle->dwDamage = nDamage - nShare;
                AddReturnedDamage(pHit->pLinkShare, nShare);
                // [2]: the link ends after that many shares (the counter +0x3C of the partner's
                // link).
                if (pLinkSkill->ParamValueAt(SKILLPTR_lkdr)[2])
                {
                    DWORD& dwCount = pLink->pData->pLinkSkill->dwShareCount;
                    ++dwCount;
                    if (dwCount >= pLinkSkill->ParamValueAt(SKILLPTR_lkdr)[2])
                        pLink->dwActive = 0;
                }
            }
        }

        // 'lkdd': the party members within range split what the character does not keep ([0]
        // percent). The party is read at +0x1CB8 without a player check.
        Skill::sSkillActor* pSplitBuff = m_pPartySplitBuff;
        if (pSplitBuff)
        {
            BYTE* pParty = static_cast<CGObjPC*>(pOwner)->GetParty();
            if (pParty && (((const CParty*)pParty)->m_byType & 1))
            {
                const DWORD* pLkdd = pSplitBuff->pData->pSkill->ParamValueAt(SKILLPTR_lkdd);
                int nKept = (int)((double)(DWORD)(100 - pLkdd[0]) / 100.0
                                  * (double)pSingle->dwDamage);
                if (!pHit->pPartySplit)
                {
                    PartyMemberList& members = ((CParty*)pParty)->m_listMember;
                    DWORD dwCount = 0;
                    for (PartyMemberList::iterator it = members.begin(); it != members.end();
                         ++it)
                    {
                        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
                        if (!pMember)
                            continue;
                        CGObj* pMemberObj = GObj_Cast(pMember);
                        if (pMemberObj->GetLifeState() != 1)
                            continue;
                        CGObj* pOwnerObj = GObj_Cast(m_pOwner);
                        if (pMemberObj == pOwnerObj)
                            continue;
                        Vector3 vMember = { Obj_Place(pMemberObj)->x, Obj_Place(pMemberObj)->y,
                                             Obj_Place(pMemberObj)->z };
                        Vector3 vOwner = { Obj_Place(pOwnerObj)->x, Obj_Place(pOwnerObj)->y,
                                            Obj_Place(pOwnerObj)->z };
                        WORD wMemberRegion;
                        WORD wOwnerRegion;
                        const WORD* pMemberRegion = pMemberObj->GetRegionID(&wMemberRegion);
                        const WORD* pOwnerRegion = pOwnerObj->GetRegionID(&wOwnerRegion);
                        Vector3 vOffset;
                        RegionID::GetOffsetXZ(&vOffset, &vOwner, &vMember, pOwnerRegion,
                                           pMemberRegion);
                        if (vOffset.Length() > SKILL_PARTY_SPLIT_RANGE)
                            continue;
                        if (++dwCount == 1)
                        {
                            pHit->pPartySplit = Skill::sDamageReturnData::New();
                            pHit->pPartySplit->dwSkillID = pSkill->GetID();
                            pHit->pPartySplit->dwSourceID = GObj_Cast(pAttacker)->m_dwGameID;
                        }
                        if (pHit->pPartySplit)
                            pHit->pPartySplit->listJID.push_back(pMemberObj->GetJID());
                    }
                    // dwTargetID holds the count here.
                    if (dwCount)
                        pHit->pPartySplit->dwTargetID = dwCount;
                }
                Skill::sDamageReturnData* pSplit = pHit->pPartySplit;
                if (pSplit && pSplit->dwTargetID)
                {
                    int nEach = (int)((pSingle->dwDamage - nKept) / pSplit->dwTargetID);
                    if (nEach > 0)
                    {
                        pSingle->dwDamage = nKept;
                        AddReturnedDamage(pHit->pPartySplit, nEach);
                    }
                }
            }
        }

        // 'dgmp': [0] percent of the damage is taken from the MP (1.5 MP a point); what the MP
        // cannot pay stays damage.
        Skill::sSkillActor* pManaBuff = m_pManaShieldBuff;
        if (pManaBuff)
        {
            const DWORD* pDgmp = pManaBuff->pData->pSkill->ParamValueAt(SKILLPTR_dgmp);
            DWORD dwDamage = pSingle->dwDamage;
            int nAbsorbed = (int)((double)pDgmp[0] / 100.0 * (double)dwDamage);
            pSingle->dwDamage = dwDamage - nAbsorbed;
            int nMP = (int)((double)nAbsorbed * SKILL_DAMAGE_TO_MP_RATE);
            if (pOwner->GetCurMP() < nMP)
            {
                int nOver = nMP - pOwner->GetCurMP();
                pSingle->dwDamage += (int)(__int64)((double)nOver / SKILL_DAMAGE_TO_MP_RATE);
                nMP = pOwner->GetCurMP();
            }
            pOwner->ConsumeHpMp(0, nMP, 4);
        }

        // 'abnb': the attacker within range [0] gets the abnormal states of the buff (a new
        // target hit result in the attacker's block).
        if (m_pAbnormalReturnBuff
            && RegionID::IsNear(&Char_Place(pAttacker)->wRegionID, &Char_Place(pOwner)->wRegionID))
        {
            const RefSkill* pBuffSkill = m_pAbnormalReturnBuff->pData->pSkill;
            GOBJ_PLACE* pOwnerPlace = Char_Place(pOwner);
            GOBJ_PLACE* pAttackerPlace = Char_Place(pAttacker);
            Vector3 vOffset;
            RegionID::GetOffset(&vOffset, &pOwnerPlace->pos, &pAttackerPlace->pos,
                             &pAttackerPlace->wRegionID, &pOwnerPlace->wRegionID);
            float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x
                            + vOffset.z * vOffset.z;
            // The x87 square root is compared without a float store.
            if ((double)*pBuffSkill->ParamValueAt(SKILLPTR_abnb) > (double)sqrtf(fSquare))
            {
                Skill::sTargetHitResult* pNewHit = Skill::sTargetHitResult::New();
                // The shield of the attacker (block +0x1DC): its 'pw'.
                Skill::sSkillActor* pShieldBuff = pAttacker->m_SkillBlock.m_pShieldBuff;
                const DWORD* pdwShield = NULL;
                if (pShieldBuff)
                    pdwShield = pShieldBuff->pData->pSkill->ParamValueAt(SKILLPTR_pw);
                pNewHit->ApplyAbnormalStates(pAttacker, m_pOwner, pBuffSkill, pdwShield);
                pAttacker->m_SkillBlock.AddReturnedHit(pNewHit);
            }
        }
    }

    // The buffs +0x2D4 break on a hit of a skill whose 'att' matches their 'skc' [0]: a roll
    // (kind 75) on 100 less 'skc' [2] and the parameters of GET_MUCR / GET_DSER.
    SkillBlockList& breakable = m_listBreakable;
    if (!breakable.empty())
    {
        for (SkillBlockList::iterator it = breakable.begin(); it != breakable.end(); ++it)
        {
            const RefSkill* pBuffSkill = (*it)->pData->pSkill;
            const DWORD* pMucr = pBuffSkill->ParamValueAt(SKILLPTR_GET_MUCR);
            int nResist = (int)pBuffSkill->ParamValueAt(SKILLPTR_skc)[2];
            if (pMucr)
            {
                const DWORD* pParam = FindParam(*pMucr);
                if (pParam)
                    nResist += pParam[1];
            }
            const DWORD* pDser = pBuffSkill->ParamValueAt(SKILLPTR_GET_DSER);
            if (pDser)
            {
                const DWORD* pParam = FindParam(*pDser);
                if (pParam)
                    nResist += pParam[1];
            }
            const DWORD* pAtt = pSkill->ParamValueAt(SKILLPTR_att);
            if (pAtt && (*pBuffSkill->ParamValueAt(SKILLPTR_skc) & *pAtt)
                && Roll(100 - nResist, SKILL_ROLL_BUFF_BREAK))
            {
                (*it)->End(0);   // only clears the buff's active flag
            }
        }
    }
}

// sub_59EC90
void CGCharSkillBlock::AddReturnedHit(Skill::sTargetHitResult* pHit)
{
    m_listReturnedHit.push_back(pHit);
}

// sub_599840 (__stdcall). The value list of an entry is a multimap; the removal erases the first
// node with both the value and the action ID.
void SKILL_STATUS_RESIST::Update(DWORD dwActionID, DWORD dwLevel, DWORD dwValue,
                                    BOOL bRemove)
{
    std::map<DWORD, Skill::sSkillRecoveryStatus*>::iterator it = mapByLevel.find(dwLevel);
    if (!bRemove)
    {
        if (it == mapByLevel.end())
        {
            Skill::sSkillRecoveryStatus* pEntry = Skill::sSkillRecoveryStatus::New();
            if (pEntry)
                pEntry->mapValue.insert(std::make_pair(dwValue, dwActionID));
            mapByLevel.insert(std::make_pair(dwLevel, pEntry));
        }
        else
        {
            it->second->mapValue.insert(std::make_pair(dwValue, dwActionID));
        }
        return;
    }
    if (it == mapByLevel.end())
        return;
    Skill::sSkillRecoveryStatus* pEntry = it->second;
    std::multimap<DWORD, DWORD>::iterator itValue = pEntry->mapValue.begin();
    for (; itValue != pEntry->mapValue.end(); ++itValue)
    {
        if (itValue->first == dwValue && itValue->second == dwActionID)
        {
            pEntry->mapValue.erase(itValue);
            break;
        }
    }
    if (pEntry->mapValue.empty())
    {
        mapByLevel.erase(dwLevel);
        Skill::sSkillRecoveryStatus::Delete(&pEntry);
    }
}

// sub_59AD90
int CGCharSkillBlock::SendError(WORD wError)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        return m_pOwner->m_pCmdSource->OnEvent(4, (DWORD)-1, 0);
    CGObjChar* pOwner = m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB070);
    BYTE byKind = 2;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&wError, 2);
    return pOwner->SendMsgToPeer(pMsg);
}

// sub_59AE10. eax (the region send or the slot result that stopped it) is not used by the
// callers.
void CGCharSkillBlock::SendResult(BYTE byKind, WORD wError, DWORD dwActionID, int bForce)
{
    DWORD dwZero = 0;
    if (!GObj_Cast(m_pOwner)->IsPC())
    {
        m_pOwner->m_pCmdSource->OnEvent(5, byKind, 0);
        if ((GObj_Cast(m_pOwner)->IsGoldPet() || GObj_Cast(m_pOwner)->IsMonster()) && !bForce)
            return;
    }
    CMsg* pMsg = GameMsg_Alloc(0xB071);
    pMsg->WriteBytes(&byKind, 1);
    if (byKind == 1)
    {
        pMsg->WriteBytes(&dwActionID, 4);
        pMsg->WriteBytes(&dwZero, 4);
        byKind = 0;
        pMsg->WriteBytes(&byKind, 1);
    }
    else
    {
        pMsg->WriteBytes(&wError, 2);
        pMsg->WriteBytes(&dwActionID, 4);
    }
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_59AF00. eax (the region send result) is not used by the callers.
void CGCharSkillBlock::SendBuffData(Skill::sSkillActorData* pParams, const RefSkill* pSkill)
{
    if (!pSkill)
        BSAssertFail();
    if (!m_pOwner)
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(0xB0BD);
    DWORD dwActionID = 0;
    if (pParams)
        dwActionID = pParams->dwActionID;
    DWORD dwGameID = GObj_Cast(m_pOwner)->m_dwGameID;
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&Row(pSkill)->ID, 4);
    pMsg->WriteBytes(&dwActionID, 4);
    if (pSkill->ParamValueAt(SKILLPTR_efta))
        pMsg->WriteBytes(&pParams->byHolder, 1);
    if (pSkill->ParamValueAt(SKILLPTR_GET_RPBU) || pSkill->ParamValueAt(SKILLPTR_GET_STDU)
        || pSkill->ParamValueAt(SKILLPTR_GET_DTDR))
    {
        pMsg->WriteBytes(&pParams->dwExtraDuration, 4);
    }
    if (pSkill->ParamValueAt(SKILLPTR_hitm))
        pMsg->WriteBytes(&pParams->dwCasterID, 4);
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_59D600: the transform buff is read through the owner's own block (m_pOwner->m_SkillBlock,
// the same object). Its 'msch' value is read without a NULL check (only 'msch' skills are put
// there).
const RefSkill* CGCharSkillBlock::FindUsableSkill(DWORD dwSkillID)
{
    if (!m_pOwner->IsRiding())
    {
        Skill::sSkillActor* pTransform = m_pOwner->m_SkillBlock.m_pTransformBuff;
        Skill::sSkillActorData* pActor = pTransform ? pTransform->pData : NULL;
        if (!pActor || *pActor->pSkill->ParamValueAt(SKILLPTR_msch) != 1)
        {
            Skill::sSkill* pLearned = FindLearnedSkill(dwSkillID);
            if (!pLearned || pLearned->byState == 2)
                return 0;
        }
    }
    return FindRefSkill(dwSkillID);
}

// sub_59D680
Skill::sSkill* CGCharSkillBlock::FindLearnedSkill(DWORD dwSkillID)
{
    std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.find(dwSkillID);
    if (it == m_mapSkill.end())
        return NULL;
    return it->second->byState != 2 ? it->second : NULL;
}

// sub_59D870 (__stdcall). The '+0x370 and actor BYTE +0x20' test reads the actor from edx; after
// the sub_589D20 call of the 'efr2' test edx is whatever that function left (taken as the actor
// here).
BOOL CGCharSkillBlock::CanApplyBuff(const RefSkill* pSkill, CGObjChar* pCaster)
{
    const DWORD* pMsch = pSkill->ParamValueAt(SKILLPTR_msch);
    if (!(pMsch && *pMsch == 1) && Row(pSkill)->Param[0] == 3)
    {
        for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
        {
            Skill::sSkillActor* pBuff = *it;
            Skill::sSkillActorData* pActor = pBuff->pData;
            const RefSkill* pOther = pActor->pSkill;
            if (Row(pOther)->Param[0] != 3 || pOther->ParamValueAt(SKILLPTR_cbuf))
                continue;
            const DWORD* pGroup = pSkill->ParamValueAt(SKILLPTR_dttp);
            const DWORD* pOtherGroup = pOther->ParamValueAt(SKILLPTR_dttp);
            if (pGroup && pOtherGroup && pGroup[0] == pOtherGroup[0])
            {
                if (m_pOwner == pCaster)
                    return TRUE;
                if (pActor->byHolder == Skill::SKILL_HOLDER_CASTER)
                    continue;
                if (pGroup[1] < pOtherGroup[1])
                    return FALSE;
                pBuff->dwActive = 0;
                return TRUE;
            }
            if (pSkill->ParamValueAt(SKILLPTR_efr2) && !pSkill->IsHurting())
            {
                if (Row(pOther)->Basic_Group.compare(Row(pSkill)->Basic_Group) == 0
                    && Row(pSkill)->Basic_Level >= Row(pOther)->Basic_Level
                    && pOther->ParamValueAt(SKILLPTR_efr2) && !pOther->IsHurting()
                    && pActor->pParasite)
                {
                    CGObjChar* pChar =
                        CGame::FindObjectByID(pActor->pParasite->dw10);
                    if (pChar)
                    {
                        Skill::sSkillActor* pFound = pChar->m_SkillBlock.FindBuff((DWORD)Row(pOther)->ID, 0);
                        if (pFound)
                        {
                            pBuff->dwActive = 0;
                            pFound->dwActive = 0;
                            return TRUE;
                        }
                    }
                }
                continue;
            }
            if (pSkill->ParamValueAt(SKILLPTR_lks2))
                continue;
            if (pOther->ParamValueAt(SKILLPTR_lnks) && pActor->byHolder == Skill::SKILL_HOLDER_CASTER)
                continue;
            if (Row(pSkill)->GroupID && Row(pSkill)->GroupID == Row(pOther)->GroupID)
            {
                if (Row(pSkill)->Basic_Level < Row(pOther)->Basic_Level)
                    return FALSE;
                pBuff->dwActive = 0;
                return TRUE;
            }
        }
    }
    const DWORD* pOvl2 = pSkill->ParamValueAt(SKILLPTR_ovl2);
    if (pOvl2 && HasOverlap(*pOvl2))
        return FALSE;
    return !HasOverlap((DWORD)Row(pSkill)->Action_Overlap);
}

// sub_59DC00
void CGCharSkillBlock::SetOverlapBits(DWORD dwOverlap, BOOL bClear)
{
    for (int nShift = 0; nShift < 24; nShift += 8)
    {
        BYTE byOverlap = (BYTE)(dwOverlap >> nShift);
        if (!byOverlap)
            continue;
        unsigned __int64 qwBit = (unsigned __int64)1 << (byOverlap & 0x3F);
        if (bClear)
            m_aqwOverlap[byOverlap >> 6] &= ~qwBit;
        else
            m_aqwOverlap[byOverlap >> 6] |= qwBit;
    }
}

// sub_59DC80: the buffs of the list +0x268 that are active links (Basic_Activity, actor BYTE
// +0x20 == 1, a partner block at actor +0x68) of the same 'lnks' kind. Only ax is reproduced.
WORD CGCharSkillBlock::CheckPartyLink(const RefSkill* pSkill, CGObjChar* pTarget)
{
    const DWORD* pLnks = pSkill->ParamValueAt(SKILLPTR_lnks);
    DWORD dwCount = 0;
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
    {
        Skill::sSkillActorData* pActor = (*it)->pData;
        const RefSkill* pOther = pActor->pSkill;
        if (!Row(pOther)->Basic_Activity || pActor->byHolder != Skill::SKILL_HOLDER_CASTER)
            continue;
        Skill::sLinkSkillData* pPartner = pActor->pLinkSkill;
        if (!pPartner)
            continue;
        DWORD dwKind = *pOther->ParamValueAt(SKILLPTR_lnks);
        if (dwKind != *pLnks)
            continue;
        BOOL bSameTarget =
            pTarget && GObj_Cast(pTarget)->m_dwGameID == pPartner->dwPartnerID;
        BOOL bOtherLks2 = pOther->ParamValueAt(SKILLPTR_lks2) != NULL;
        if (Row(pOther)->ID == Row(pSkill)->ID)
        {
            if (pSkill->ParamValueAt(SKILLPTR_lks2))
            {
                if (bOtherLks2 && bSameTarget)
                    return 0x300C;
            }
            else if (!bOtherLks2)
            {
                if (bSameTarget)
                    return 0x300C;
                ++dwCount;
            }
        }
        else if (pSkill->ParamValueAt(SKILLPTR_lks2))
        {
            if (!bOtherLks2)
                continue;
            if (bSameTarget)
                ++dwCount;
        }
        else
        {
            if (!bOtherLks2 && dwKind)
                return 0x300C;
            continue;
        }
        if (!pLnks[2] || dwCount != pLnks[2])
            continue;
        if (pSkill->ParamValueAt(SKILLPTR_qest) && pSkill->ParamValueAt(SKILLPTR_trap))
            return 0x3037;
        return 0x3029;
    }
    return 0;
}

// sub_59DDF0
int CGCharSkillBlock::IsFlag0Set()
{
    return *(BYTE*)&m_dwFlags & 1;
}

// sub_59DF20 (__stdcall). With no bit of the mask set the binary leaves eax as it was; 0 here.
void CGCharSkillBlock::UpdateStatusResist(DWORD dwMask, DWORD dwActionID, DWORD dwLevel,
                                          DWORD dwValue, BOOL bRemove)
{
    for (int i = 0; i < 17; ++i)
    {
        if (dwMask & s_adwStatusResistMask[i])
            m_aStatusResist[i].Update(dwActionID, dwLevel, dwValue, bRemove);
    }
}

// sub_59E220
void CGCharSkillBlock::AddAction(Skill::sSkillActor* pAction)
{
    PushAction(m_listBuff, pAction);
}

// sub_59E300
void CGCharSkillBlock::AddLink(Skill::sSkillActor* pAction)
{
    PushAction(m_listLink, pAction);
}

// sub_59E370
void CGCharSkillBlock::AddBreakable(Skill::sSkillActor* pAction)
{
    PushAction(m_listBreakable, pAction);
}

// sub_59E3E0
void CGCharSkillBlock::AddPartyLink(Skill::sSkillActor* pAction)
{
    PushAction(m_listPartyLink, pAction);
}

// sub_59E350 (list::remove, sub_5A2AA0)
void CGCharSkillBlock::RemoveLink(Skill::sSkillActor* pAction)
{
    m_listLink.remove(pAction);
}

// sub_59E3C0 (list::remove, sub_5A2AA0)
void CGCharSkillBlock::RemoveBreakable(Skill::sSkillActor* pAction)
{
    m_listBreakable.remove(pAction);
}

// sub_59E8F0: the angle of the flag 0x40 of the target block is the CRT atan2 intrinsic
// (_CIatan2) of the owner's direction (+0x2C, +0x24), stored as a float. eax (the region send
// result) is not used by the callers.
void CGCharSkillBlock::SendCastStart(Skill::sSkillActorData* pParams, WORD wState, Skill::sSkillPreEngageData* pTargets)
{
    if (!pTargets)
        BSAssertFail();
    if (!pParams)
        BSAssertFail();
    CMsg* pMsg = GameMsg_Alloc(0xB070);
    CGObj* pOwner = GObj_Cast(m_pOwner);
    DWORD dwGameID = pOwner->m_dwGameID;
    BYTE byKind = 1;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&wState, 2);
    pMsg->WriteBytes(&pTargets->dwSkillID, 4);
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&pParams->dwActionID, 4);
    pMsg->WriteBytes(&pTargets->dwMainTargetID, 4);
    pMsg->WriteBytes(&pParams->byResultFlags, 1);
    if (pParams->byResultFlags & 1)
    {
        if (!pParams->pHitResult)
            BSAssertFail();
        pParams->pHitResult->Write(pMsg);
    }
    if (pParams->byResultFlags & 0x0A)
    {
        if (!pParams->pMoveResult)
            BSAssertFail();
        Skill::sMoveResult* pPlace = pParams->pMoveResult;
        pMsg->WriteBytes(&pPlace->wRegionID, 2);
        pMsg->WriteBytes(&pPlace->nX, 12);
    }
    if (pTargets->byFlag & 0x40)
    {
        float fAngle = (float)atan2(pOwner->m_vDir.z, pOwner->m_vDir.x);
        pMsg->WriteBytes(&fAngle, 4);
    }
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_59EAC0
void CGCharSkillBlock::RemoveSkill(DWORD dwSkillID)
{
    std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.find(dwSkillID);
    if (it == m_mapSkill.end())
        return;
    Skill::sSkill::Delete(&it->second);
    m_mapSkill.erase(it);
}

// sub_59EB30
void CGCharSkillBlock::ResetDefaultSkills(CGObjChar* pChar)
{
    // The skills still in the map go back to their pool before the map is emptied.
    for (std::map<DWORD, Skill::sSkill*>::iterator itOld = m_mapSkill.begin();
         itOld != m_mapSkill.end(); ++itOld)
        Skill::sSkill::Delete(&itOld->second);
    m_mapSkill.clear();
    const RefObjChar* pRef =
        (const RefObjChar*)((const CInstanceObj*)GObj_Cast(pChar)->m_pRecord)->m_pRefObj;
    for (int i = 0; i < 10; ++i)
    {
        DWORD dwSkillID = (DWORD)pRef->DefaultSkill[i];
        if (!dwSkillID)
            continue;
        Skill::sSkill* pSkill = Skill::sSkill::New();
        pSkill->dw08 = 0;
        pSkill->pSkill = FindRefSkill(dwSkillID);
        pSkill->byState = 0;
        // A skill whose ID is in the map already goes back to its pool.
        if (!pSkill->pSkill
            || !m_mapSkill.insert(std::make_pair((DWORD)Row(pSkill->pSkill)->ID, pSkill)).second)
            Skill::sSkill::Delete(&pSkill);
    }
}

// sub_59A9D0. As in ResetDefaultSkills, a skill whose ID is already in the map goes back to its
// pool.
BOOL CGCharSkillBlock::LearnDefaultSkills(CGObjChar* pChar)
{
    const RefObjChar* pRef =
        (const RefObjChar*)((const CInstanceObj*)GObj_Cast(pChar)->m_pRecord)->m_pRefObj;
    for (int i = 0; i < 10; ++i)
    {
        DWORD dwSkillID = (DWORD)pRef->DefaultSkill[i];
        if (!dwSkillID)
            continue;
        Skill::sSkill* pSkill = Skill::sSkill::New();
        pSkill->dw08 = 0;
        pSkill->pSkill = FindRefSkill(dwSkillID);
        pSkill->byState = 0;
        if (!pSkill->pSkill
            || !m_mapSkill.insert(std::make_pair((DWORD)Row(pSkill->pSkill)->ID, pSkill)).second)
            Skill::sSkill::Delete(&pSkill);
    }

    const CReferenceData::RefObjCharExtraSkillMap& extra =
        GetSingleton_CGameReferenceData()
            ->m_mapObjCharExtraSkill;
    CReferenceData::RefObjCharExtraSkillMap::const_iterator it = extra.find(pRef->ID);
    if (it != extra.end() && it->second)
    {
        const RefObjCharExtraSkill* pExtra = it->second;
        for (int i = 0; i < 20; ++i)
        {
            DWORD dwSkillID = (DWORD)pExtra->aSkillID[i];
            if (!dwSkillID)
                continue;
            Skill::sSkill* pSkill = Skill::sSkill::New();
            pSkill->dw08 = 0;
            pSkill->pSkill = FindRefSkill(dwSkillID);
            pSkill->byState = 0;
            if (pSkill->pSkill)
                m_mapSkill.insert(std::make_pair((DWORD)Row(pSkill->pSkill)->ID, pSkill));
            else
                Skill::sSkill::Delete(&pSkill);
        }
    }

    m_pOwner = pChar;
    for (int i = 0; i < 4; ++i)
        m_aqwOverlap[i] = 0;
    return TRUE;
}

// sub_59AC40. A skill whose ID is in the map already goes back to its pool (the binary keeps it
// taken).
void CGCharSkillBlock::AddHarmonySkills()
{
    for (std::list<RefSkill*>::iterator it = g_listHarmonySkill.begin();
         it != g_listHarmonySkill.end(); ++it)
    {
        Skill::sSkill* pSkill = Skill::sSkill::New();
        pSkill->dw08 = 0;
        pSkill->byState = 3;
        pSkill->pSkill = *it;
        if (!m_mapSkill.insert(std::make_pair((DWORD)Row(*it)->ID, pSkill)).second)
            Skill::sSkill::Delete(&pSkill);
    }
}

// sub_59EC10
void CGCharSkillBlock::AddParamStatus(Skill::sAfterEngageSkillActor* pStatus)
{
    m_listParamStatus.push_back(pStatus);
}

// sub_59EC50
void CGCharSkillBlock::AddDamageReturn(Skill::sDamageReturnData* pData)
{
    m_listDamageReturn.push_back(pData);
}

// sub_5A02E0
void CGCharSkillBlock::AddSkillParams(const RefSkill* pSkill)
{
    if (!pSkill)
        return;
    const DWORD* const* ppParam = (const DWORD* const*)((const BYTE*)pSkill + SKILLPTR_setv);
    if (!ppParam[0])
        return;
    for (int i = 0; i < 5; ++i)
    {
        const DWORD* pParam = ppParam[i];
        if (!pParam)
            break;
        m_mapParam[*pParam] = pParam;
    }
}

// sub_5A0330: find, then operator[] (sub_5A2850) for the value.
const DWORD* CGCharSkillBlock::FindParam(DWORD dwParamID)
{
    if (m_mapParam.find(dwParamID) == m_mapParam.end())
        return NULL;
    return m_mapParam[dwParamID];
}

// sub_5A0650 (__stdcall): the squad members are collected into a vector first (reserved for the
// member count), then each gets the event; the half amount is truncated by __ftol2.
void CGCharSkillBlock::OnHeal(CGObjChar* pChar, const RefSkill* pSkill, int nAmount)
{
    if (Row(pSkill)->AI_SkillType != 'H' || !nAmount)
        return;
    DWORD dwGameID = GObj_Cast(m_pOwner)->m_dwGameID;
    AI::CSquad* pSquad = GetSingleton_CGameAI()->m_pSquadManager->FindSquad(dwGameID);
    if (!pSquad)
        return;
    DWORD dwCount = (DWORD)pSquad->m_mapMember.size();
    std::vector<CGObjChar*> vecMember;
    vecMember.reserve(dwCount);
    std::map<DWORD, AI::CTactics*>::iterator it = pSquad->m_mapMember.begin();
    for (DWORD n = 0; n < dwCount; ++n, ++it)
    {
        CGObjChar* pMember = it->second->m_pOwner;
        if (pMember->IsAliveSiegeOrMonster())
            vecMember.push_back(pMember);
    }
    for (std::vector<CGObjChar*>::iterator itMember = vecMember.begin();
         itMember != vecMember.end(); ++itMember)
    {
        SKILL_DAMAGE_EVENT ev;
        ev.by14 = 0;
        ev.dw10 = 0;
        ev.dwSourceID = GObj_Cast(pChar)->m_dwGameID;
        ev.dwDamage = 0;
        ev.dwDamage2 = (int)((double)nAmount * 0.5);
        ev.dw0C = 0;
        if (GObj_Cast(pChar)->IsPC())
            ShareDamageWithLink(*itMember, (int*)&ev.dwDamage2);
        (*itMember)->m_pCmdSource->OnEvent(2, (DWORD_PTR)&ev, 0);
    }
}

// sub_5A0850: the percents are unsigned (fild + 2^32), the HP percent of 'nmh' is of the maximum
// HP of the block's character; all truncations are __ftol2.
void CGCharSkillBlock::ApplyActionHeal(DWORD dwHPPercent, int nHP, CGObjChar* pChar, int nMP,
                                       DWORD dwMPPercent, const RefSkill* pSkill)
{
    int nBaseHP = nHP;
    int nBaseMP = nMP;
    if (dwHPPercent)
    {
        if (pSkill->ParamValueAt(SKILLPTR_nmh))
            nBaseHP = (int)((double)m_pOwner->GetMaxHP() * ((double)dwHPPercent / 100.0));
        else
            nBaseHP = nHP - (int)((double)(dwHPPercent * (DWORD)nHP) / -100.0);
    }
    if (dwMPPercent)
        nBaseMP = nMP - (int)((double)(dwMPPercent * (DWORD)nMP) / -100.0);
    int nTotalHP = (int)((m_pOwner->m_Param.GetValue(170) / 100.0 + 1.0) * (double)nBaseHP);
    int nTotalMP = (int)((m_pOwner->m_Param.GetValue(171) / 100.0 + 1.0) * (double)nBaseMP);
    if (pSkill->ParamValueAt(SKILLPTR_mwhh))
    {
        if (!g_pFormulae)
            BSAssertFail();
        nTotalHP += g_pFormulae->CalcWeaponMagValue(pChar, *pSkill->ParamValueAt(SKILLPTR_mwhh));
    }
    if (pSkill->ParamValueAt(SKILLPTR_mwmh))
    {
        if (!g_pFormulae)
            BSAssertFail();
        nTotalMP += g_pFormulae->CalcWeaponMagValue(pChar, *pSkill->ParamValueAt(SKILLPTR_mwmh));
    }
    m_pOwner->Recover(nTotalHP, nTotalMP, 0x40);
    if (GObj_Cast(pChar)->IsPC())
        OnHeal(pChar, pSkill, nTotalHP + nTotalMP);
}

// sub_596960
void Skill::sSkillActor::AddParamStatus(CGObjChar* pChar)
{
    const RefSkill* pSkill = pData->pSkill;
    const DWORD* pPmhp = pSkill->ParamValueAt(SKILLPTR_pmhp);
    const DWORD* pPmmp = pSkill->ParamValueAt(SKILLPTR_pmmp);
    const DWORD* pPmdg = pSkill->ParamValueAt(SKILLPTR_pmdg);
    const DWORD* pPmdp = pSkill->ParamValueAt(SKILLPTR_pmdp);
    if ((pPmhp && pPmhp[3] != 2) || (pPmmp && pPmmp[3] != 2) || (pPmdg && pPmdg[3] != 2)
        || (pPmdp && pPmdp[3] != 2) || pSkill->ParamValueAt(SKILLPTR_php1)
        || pSkill->ParamValueAt(SKILLPTR_pmp1) || pSkill->ParamValueAt(SKILLPTR_pao)
        || pSkill->ParamValueAt(SKILLPTR_pcdu))
    {
        Skill::sAfterEngageSkillActor* pStatus = Skill::sAfterEngageSkillActor::New();
        pStatus->pSkill = pSkill;
        pStatus->apParam[0] = pSkill->ParamValueAt(SKILLPTR_pmhp);
        pStatus->apParam[1] = pSkill->ParamValueAt(SKILLPTR_pmmp);
        pStatus->apParam[2] = pSkill->ParamValueAt(SKILLPTR_pmdg);
        pStatus->apParam[3] = pSkill->ParamValueAt(SKILLPTR_pmdp);
        pStatus->apParam[4] = pSkill->ParamValueAt(SKILLPTR_php1);
        pStatus->apParam[5] = pSkill->ParamValueAt(SKILLPTR_pmp1);
        pStatus->apParam[6] = pSkill->ParamValueAt(SKILLPTR_pao);
        pStatus->apParam[7] = pSkill->ParamValueAt(SKILLPTR_pcdu);
        pStatus->dwTick = GetTickCount();
        pChar->m_SkillBlock.AddParamStatus(pStatus);
    }
}

// ---------------------------------------------------------------------------------------------
// Chunk 9: the skills of items, the buffs that need items and the withdrawal of skills and
// masteries (the skill restoration items).

// sub_599790: the vector constructor of the 17 resistances calls it for each.
SKILL_STATUS_RESIST::SKILL_STATUS_RESIST()
{
    mapByLevel.clear();
    mapByItem.clear();
}

// sub_59B8D0
BOOL CGCharSkillBlock::UseSkill(const RefSkill* pSkill, __int64 nItemSerial, DWORD dwValue)
{
    if (!pSkill)
        return FALSE;
    const DWORD* pDura = pSkill->ParamValueAt(SKILLPTR_dura);
    if (pSkill->ParamValueAt(SKILLPTR_cbuf) && pDura)
    {
        if (!((CGObjPC*)m_pOwner)->RegisterTimedJob(0, pSkill->GetID(), *pDura / 1000,
                                     0, 0, 0, 0, 0, nItemSerial, 0))
        {
            return FALSE;
        }
        return TRUE;
    }

    Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
    Skill::sSkillPreEngageData* pTarget = (Skill::sSkillPreEngageData*)pTargets;
    pTarget->byFlag = 0x20;
    pTarget->dwMainTargetID = 0;
    pTarget->dwTargetID = 0;
    pTarget->dwSkillID = pSkill->GetID();
    if (pSkill->ParamValueAt(SKILLPTR_msch))
        pTargets->dwMschValue = dwValue;
    WORD wError = CheckSkillPreEngageCondition_2(m_pOwner, pTargets, 0xFFFF, NULL);
    if (wError)
    {
        Skill::sSkillPreEngageData::Delete(&pTargets);
        m_pOwner->m_SkillBlock.SendError(wError);
        return FALSE;
    }

    if (pSkill->ParamValueAt(SKILLPTR_efr3))
    {
        Skill::sSkillPreEngageData::Delete(&pTargets);     // not needed by the summon
        CDBRecord* pRecord =
            GetSingleton_CShardDB()->GetTable(0x1C)->CreateRecord();
        pRecord->InitData();
        SKILL_SUMMON_INIT init;
        init.dwSkillID = pSkill->GetID();
        init.pOwner = m_pOwner;
        GOBJ_POSITION pos;
        DWORD dwPlace = *(const DWORD*)m_pOwner->GetWorldID(&pos);
        CGObjChar* pNPC = CGObjFactory::CreateNPC(dwPlace, pRecord, NULL, &init, 1);
        if (!pSkill->ParamValueAt(SKILLPTR_lnks))
            return TRUE;
        // A failed summon gets no link (the original reads its game ID through NULL).
        if (!pNPC)
            return FALSE;

        Skill::sSkillActor* pAction = Skill::sSkillActor::New();
        pAction->dwStage = 2;
        pAction->pTargetBlock = Skill::sSkillPreEngageData::New();
        pAction->pData = Skill::sSkillActorData::New();
        Skill::sLinkSkillData* pLink = Skill::sLinkSkillData::New();
        pAction->pData->pLinkSkill = pLink;
        pLink->dwCasterID = GObj_Cast(m_pOwner)->m_dwGameID;
        pLink->dwPartnerID = GObj_Cast(pNPC)->m_dwGameID;
        pLink->dwLinkActionID = pAction->pData->dwActionID;
        pLink->dwBuffActionID = 0;
        pLink->strName.assign(Row(pSkill)->Basic_Name, 0, std::string::npos);
        Skill::sSkillPreEngageData* pLinkTargets = pAction->pTargetBlock;
        pLinkTargets->byFlag = 0;
        pLinkTargets->dwMainTargetID = 0;
        pLinkTargets->dwTargetID = 0;
        pLinkTargets->dwSkillID = pSkill->GetID();
        Skill::sSkillActorData* pParams = pAction->pData;
        pParams->pSkill = pSkill;
        pParams->dwHPCost = 0;
        pParams->dwMPCost = 0;
        pParams->byHwanCost = 0;
        SendLinkData(pSkill, pLink);
        AddAction((Skill::sSkillActor*)pAction);
        return TRUE;
    }

    Skill::sSkillActor* pAction = Skill::sSkillActor::New();
    pAction->pTargetBlock = pTargets;
    pAction->pData = Skill::sSkillActorData::New();
    InitBuffParams(pAction->pData, pSkill);
    pAction->wCastState = 0x3000;
    pAction->dwStartTick = GetTickCount();
    pAction->dwStage = 1;
    AddAction((Skill::sSkillActor*)pAction);
    SendCastStart(pAction->pData, pAction->wCastState, pAction->pTargetBlock);
    SendResult(1, 0, pAction->pData->dwActionID, 0);
    Skill::sSkillActorData* pNewParams = Skill::sSkillActorData::New();
    InitBuffParams(pNewParams, pSkill);
    Skill::sSkillActorData::Delete(&pAction->pData);
    pAction->pData = pNewParams;
    return TRUE;
}

// sub_59F0C0
void CGCharSkillBlock::EndBuff(DWORD dwSkillID)
{
    Skill::sSkillActor* pBuff = FindBuff(dwSkillID, 0);
    if (pBuff)
        pBuff->End(1);
}

// sub_59F0E0
void CGCharSkillBlock::ReapplyItemBuffs()
{
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
    {
        Skill::sSkillActor* pBuff = *it;
        if (!pBuff)
            continue;
        Skill::sSkillActorData* pActor = pBuff->pData;
        if (!pActor)
            continue;
        const RefSkill* pSkill = pActor->pSkill;
        if (!pSkill || !pSkill->ParamValueAt(SKILLPTR_reqi) || pActor->byHolder != Skill::SKILL_HOLDER_CASTER)
            continue;
        BOOL bMatched = HasEquippedRequiredItems(m_pOwner, pSkill);
        if (Row(pSkill)->Basic_Activity)
        {
            if (!bMatched && !strstr(Row(pSkill)->Basic_Code.c_str(), "SKILL_CH_FIRE_SHIELD_"))
                pBuff->End(0);
        }
        else if (bMatched)
        {
            if (!pBuff->dwActive)
            {
                ((Skill::sSkillActor*)pBuff)->ApplyCharParams(m_pOwner, 1);
                pBuff->dwActive = 1;
            }
        }
        else if (pBuff->dwActive == 1)
        {
            const DWORD* pReal = pSkill->ParamValueAt(SKILLPTR_real);
            if (pReal)
            {
                UpdateStatusResist(pReal[0], pBuff->pData->dwActionID, pReal[1],
                                   pReal[2], 1);
            }
            RemoveSkillParams(pSkill);
            m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pBuff);
            pBuff->dwActive = 0;
        }
    }
}

// sub_59F410: the binary has one learned-skill walk for byLevel 0 (any level needed) and one
// with the level test; written as one. The skill itself is skipped.
WORD CGCharSkillBlock::CheckSkillWithdraw(BYTE byLevel, const char* pszCodeName, DWORD dwSkillID,
                                          DWORD dwFlags)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        BSAssertFail();
    CGObjChar* pOwner = m_pOwner;
    const RefSkill* pSkill = FindUsableSkill(dwSkillID);
    if (!pSkill)
        return 0x7801;
    if (byLevel && Row(pSkill)->Basic_Level <= byLevel)
        return 0x7802;
    if (dwFlags & 1)
    {
        __int64 nCost =
            GetSingleton_CFormulae()->SumSkillLevelCost(pSkill, byLevel, pOwner);
        if (!nCost)
            return 0x7803;
        if (((CGObjPC*)pOwner)->GetRecord()->RemainGold < nCost)
            return 0x7804;
    }
    int nCount = Row(pSkill)->Basic_Level - byLevel;
    if (nCount <= 0)
        return 0x7803;
    WORD wResult = DeleteItems(pszCodeName, nCount, 1);
    if (wResult != 0x7800)
        return wResult;
    DWORD dwGroupID = (DWORD)Row(pSkill)->GroupID;
    for (std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.begin();
         it != m_mapSkill.end(); ++it)
    {
        const RefSkill* pOther = it->second->pSkill;
        if (pOther == pSkill)
            continue;
        const RefSkill* pRow = Row(pOther);
        const int* pnReq = &pRow->ReqLearn_Skill1;
        const BYTE* pbyReqLevel = &pRow->ReqLearn_SkillLevel1;
        for (int i = 0; i < 3; ++i)
        {
            if (pnReq[i] && (DWORD)pnReq[i] == dwGroupID && (!byLevel || pbyReqLevel[i] > byLevel))
                return 0x7806;
        }
    }
    return 0x7800;
}

// sub_59F610
WORD CGCharSkillBlock::CheckMasteryWithdraw(const char* pszCodeName, DWORD dwMasteryID,
                                            BYTE byLevel, DWORD dwFlags)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        BSAssertFail();
    CGObjChar* pOwner = m_pOwner;
    const Skill::sSkillMastery* pMastery = FindMastery(dwMasteryID);
    if (!pMastery)
        return 0x7801;
    BYTE byCurLevel = pMastery->GetLevel();
    if (byLevel && byCurLevel <= byLevel)
        return 0x7802;
    if (dwFlags & 1)
    {
        __int64 nCost = GetSingleton_CFormulae()->SumLevelCost(pOwner, byCurLevel, byLevel);
        if (!nCost)
            return 0x7803;
        if (((CGObjPC*)pOwner)->GetRecord()->RemainGold < nCost)
            return 0x7804;
    }
    if (dwFlags & 2)
    {
        int nCount = byCurLevel - byLevel;
        if (nCount <= 0)
            return 0x7803;
        WORD wResult = DeleteItems(pszCodeName, nCount, 1);
        if (wResult != 0x7800)
            return wResult;
    }
    for (std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.begin();
         it != m_mapSkill.end(); ++it)
    {
        const RefSkill* pRow = Row(it->second->pSkill);
        const int* pnReq = &pRow->ReqCommon_Mastery1;
        const BYTE* pbyReqLevel = &pRow->ReqCommon_MasteryLevel1;
        for (int i = 0; i < 2; ++i)
        {
            if (pnReq[i] && (DWORD)pnReq[i] == dwMasteryID && pbyReqLevel[i] > byLevel)
                return 0x7806;
        }
    }
    return 0x7800;
}

// sub_59F8B0: the costs are taken after the job is posted; a later failure returns 0x7803 with
// the skill already changed (as the binary).
WORD CGCharSkillBlock::WithdrawSkill(const char* pszCodeName, DWORD dwSkillID, BYTE byLevel,
                                     DWORD dwFlags)
{
    CGObjChar* pOwner = m_pOwner;
    int nCount = 0;
    int nCost = 0;
    const RefSkill* pNewSkill = NULL;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(5);
    if (!pszCodeName || lstrlenA(pszCodeName) <= 1)
        return 0x7801;
    WORD wResult = CheckSkillWithdraw(byLevel, pszCodeName, dwSkillID, dwFlags);
    if (wResult != 0x7800)
        return wResult;
    const RefSkill* pSkill = FindUsableSkill(dwSkillID);
    DWORD dwGold = dwFlags & 1;
    if (dwGold)
    {
        nCost = GetSingleton_CFormulae()->SumSkillLevelCost(pSkill, byLevel, pOwner);
        if (!nCost)
            return 0x7803;
    }
    DWORD dwItems = dwFlags & 2;
    if (dwItems)
    {
        nCount = Row(pSkill)->Basic_Level - byLevel;
        if (!nCount)
            return 0x7803;
    }
    int nSkillPoints =
        GetSingleton_CFormulae()->SumSkillLevelValue(pSkill, byLevel,
                                                     (dwFlags >> 2) & 1);
    if (!nSkillPoints)
        return 0x7803;
    if (byLevel)
    {
        pNewSkill = pSkill->m_pPrevLevel;
        if (!pNewSkill)
            return 0x7803;
        while (Row(pNewSkill)->Basic_Level != byLevel)
        {
            pNewSkill = pNewSkill->m_pPrevLevel;
            if (!pNewSkill)
                return 0x7803;
        }
    }

    Skill::sSkill* pLearned = FindLearnedSkill(dwSkillID);
    // FindUsableSkill also passes a skill a riding player (or a 'msch' transform) has not
    // learned: 0x7801 (the original writes through the NULL learned skill).
    if (!pLearned)
        return 0x7801;
    pLearned->byState = 2;
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
    {
        Skill::sSkillActor* pAction = *it;
        Skill::sSkillActorData* pParams = pAction->pData;
        if (pParams->byHolder == Skill::SKILL_HOLDER_TARGET || pParams->pSkill != pSkill)
        {
            ++it;
            continue;
        }
        if (SkillActionHandler(6, m_pOwner, pAction) == 3)
        {
            CMsg* pMsg = GameMsg_Alloc(0xB072);
            BYTE byOne = 1;
            pMsg->WriteBytes(&byOne, 1);
            pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
            CGObj::SendToRegion(m_pOwner, pMsg);
        }
        RemoveSkillParams(pAction->pData->pSkill);
        m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
        Skill::sSkillActor::Delete(&pAction);
        it = m_listBuff.erase(it);
    }
    ((CDBTable*)pTable)->FreeRecord((CDBRecord*)pLearned->dw08);
    pLearned->dw08 = 0;
    Skill::sSkill::Delete(&pLearned);
    m_mapSkill.erase(dwSkillID);

    if (pNewSkill)
    {
        CInstanceSkill* pRecord = (CInstanceSkill*)((CDBTable*)pTable)->CreateRecord();
        pRecord->InitData();
        pRecord->SetColumn(&InstanceSkillData::CharID, (int)GObj_Cast(m_pOwner)->GetID64());
        pRecord->SetColumn(&InstanceSkillData::SkillID, Row(pNewSkill)->ID);
        pRecord->SetColumn(&InstanceSkillData::Enable, (BYTE)1);
        pRecord->ClearAllDirty();
        Skill::sSkill* pNew = Skill::sSkill::New();
        pNew->byState = 0;
        pNew->dw08 = (DWORD_PTR)pRecord;
        pNew->pSkill = pNewSkill;
        m_mapSkill.insert(std::make_pair((DWORD)Row(pNewSkill)->ID, pNew));
        if (!Row(pNewSkill)->Basic_Activity)
        {
            Skill::sSkillActor* pAction = Skill::sSkillActor::New();
            Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
            pAction->pTargetBlock = pTargets;
            pTargets->dwSkillID = Row(pNewSkill)->ID;
            pTargets->byFlag = 0;
            Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
            pAction->pData = pParams;
            pParams->pSkill = pNewSkill;
            SkillActionHandler(3, m_pOwner, (Skill::sSkillActor*)pAction);
        }
    }

    AQ_SkillManager* pJob = AQ_SkillManager::Alloc();
    pJob->Init((CGObjPC*)m_pOwner, 2, pSkill->GetID(),
               pNewSkill ? (DWORD)Row(pNewSkill)->ID : 0);
    if (!GameDBJob_Post(pJob, 1))
        return 0x7803;
    if (dwItems && DeleteItems(pszCodeName, nCount, 0) != 0x7800)
        return 0x7803;
    CGObj* pObj = GObj_Cast(pOwner);
    if (dwGold)
        pObj->OffsetGold((__int64)(-nCost), 9, 1, 0);
    pObj->OffsetSkillPoint((DWORD)nSkillPoints, 1);
    pObj->BackupData(0x80, 0);
    RebuildSkillLists();
    GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)pOwner, 0x1C, dwSkillID, byLevel);
    return 0x7800;
}

// sub_59FD60
WORD CGCharSkillBlock::WithdrawMastery(DWORD dwFlags, const char* pszCodeName, DWORD dwMasteryID,
                                       BYTE byLevel)
{
    CGObjChar* pOwner = m_pOwner;
    int nCost = 0;
    int nCount = 0;
    if (!pszCodeName || lstrlenA(pszCodeName) <= 1)
        return 0x7801;
    WORD wResult = CheckMasteryWithdraw(pszCodeName, dwMasteryID, byLevel, dwFlags);
    if (wResult != 0x7800)
        return wResult;
    CInstanceSkillMastery* pRecord = FindMastery(dwMasteryID)->pRecord;
    DWORD dwGold = dwFlags & 1;
    if (dwGold)
    {
        CFormulae* pFormulae = GetSingleton_CFormulae();
        nCost = pFormulae->SumLevelCost(pOwner, pRecord->Level, byLevel);
        if (!nCost)
            return 0x7803;
    }
    DWORD dwItems = dwFlags & 2;
    if (dwItems)
    {
        nCount = pRecord->Level - byLevel;
        if (!nCount)
            return 0x7803;
    }
    GetSingleton_CFormulae();   // only the assert: SumLevelDataValue is static
    int nSkillPoints = CFormulae::SumLevelDataValue(pRecord->Level, byLevel, (dwFlags >> 2) & 1);
    if (!nSkillPoints && (pRecord->Level != 1 || byLevel))
        return 0x7803;
    BYTE byOldLevel = pRecord->Level;
    pRecord->SetColumn(&InstanceSkillMasteryData::Level, byLevel);
    pRecord->ClearAllDirty();
    ((CGObjPC*)pOwner)->UpdateExpRates();
    CGObj* pObj = GObj_Cast(pOwner);
    pObj->BackupData(0x20, 0);
    AQ_SkillManager* pJob = AQ_SkillManager::Alloc();
    pJob->Init((CGObjPC*)m_pOwner, 3, (DWORD)pRecord->MasteryID, pRecord->Level);
    if (!GameDBJob_Post(pJob, 1))
        return 0x7803;
    if (dwItems && DeleteItems(pszCodeName, nCount, 0) != 0x7800)
        return 0x7803;
    if (dwGold)
        pObj->OffsetGold((__int64)(-nCost), 9, 1, 0);
    pObj->OffsetSkillPoint((DWORD)nSkillPoints, 1);
    pObj->BackupData(0x80, 0);
    GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)pOwner, 0x1D, (DWORD)pRecord->MasteryID,
                                        byOldLevel | (pRecord->Level << 16));
    return 0x7800;
}

// sub_596A40. The HP / MP of kind 0 are (unsigned)(percent * current) / 100.0 + amount,
// truncated (_ftol2); the recovery values are the negated unsigned amounts as floats.
BOOL Skill::sAfterEngageSkillActor::Update(CGObjChar* pChar)
{
    CParamKeeper& param = pChar->m_Param;
    DWORD_PTR dwKey = (DWORD_PTR)this;
    if (apParam[0])
    {
        const DWORD* p = apParam[0];
        if (GetTickCount() - dwTick >= p[0])
        {
            pChar->m_byRegenHP = 1;
            return FALSE;
        }
        if (pChar->m_byRegenHP)
        {
            if (p[3] == 0)
            {
                DWORD dwLoss = p[2] * (DWORD)pChar->GetCurHP();
                double dHP = (double)dwLoss / 100.0 + (double)apParam[0][1];
                pChar->TakeDamage(0, (int)dHP, 0, 4, 0);
            }
            else if (p[3] == 1)
            {
                if (p[1])
                    param.Set(3, 0, dwKey, -(float)(double)p[1]);
                else if (p[2])
                    param.Set(3, 1, dwKey, -(float)(double)p[2]);
                if (GObj_Cast(pChar)->IsPC())
                    pChar->SendCharStats();
            }
            pChar->m_byRegenHP = 0;
        }
    }
    if (apParam[1])
    {
        const DWORD* p = apParam[1];
        if (GetTickCount() - dwTick >= p[0])
        {
            pChar->m_byRegenMP = 1;
            return FALSE;
        }
        if (pChar->m_byRegenMP)
        {
            if (p[3] == 0)
            {
                DWORD dwLoss = p[2] * (DWORD)pChar->GetCurMP();
                double dMP = (double)dwLoss / 100.0 + (double)apParam[1][1];
                pChar->ConsumeHpMp(0, (DWORD)(int)dMP, 4);
            }
            else if (p[3] == 1)
            {
                if (p[1])
                    param.Set(4, 0, dwKey, -(float)(double)p[1]);
                else if (p[2])
                    param.Set(4, 1, dwKey, -(float)(double)p[2]);
                if (GObj_Cast(pChar)->IsPC())
                    pChar->SendCharStats();
            }
            pChar->m_byRegenMP = 0;
        }
    }
    if (apParam[2])
    {
        const DWORD* p = apParam[2];
        if (GetTickCount() - dwTick >= p[0])
        {
            dw10 = 0;
            return FALSE;
        }
        if (!dw10)
        {
            if (p[3] == 1)
            {
                param.Set(178, 2, dwKey, -(float)(double)p[1]);
                param.Set(179, 2, dwKey, -(float)(double)apParam[2][2]);
            }
            dw10 = 1;
        }
    }
    if (apParam[3])
    {
        const DWORD* p = apParam[3];
        if (GetTickCount() - dwTick >= p[0])
        {
            dw10 = 0;
            return FALSE;
        }
        // BUG(GS-1391): the flag is the one 'pmdg' set; with both parameters this part never
        // applies.
        if (!dw10)
        {
            if (p[3] == 1)
            {
                param.Set(5, 1, dwKey, -(float)(double)p[1]);
                param.Set(6, 1, dwKey, -(float)(double)apParam[3][2]);
            }
            dw10 = 1;
        }
    }
    if (apParam[4])
    {
        pChar->ConsumeHpMp((DWORD)(pChar->GetCurHP() - 1), 0, 4);
        return FALSE;
    }
    if (apParam[5])
    {
        pChar->ConsumeHpMp(0, (DWORD)(pChar->GetCurMP() - 1), 4);
        return FALSE;
    }
    if (apParam[6])
    {
        pChar->StopActions(0);
        float fTime = (float)((double)apParam[6][0] / 1000.0);
        pChar->SetMotionState(13, 0, fTime);
        return FALSE;
    }
    if (apParam[7])
    {
        if (GObj_Cast(pChar)->IsPC())
            pChar->RollStorageState((const int*)apParam[7]);
        return FALSE;
    }
    return TRUE;
}

// sub_599F10
CGCharSkillBlock::CGCharSkillBlock()
{
    m_pOwner = NULL;
    ResetActionSlots();
}

// sub_59A420
CGCharSkillBlock::~CGCharSkillBlock()
{
}

// sub_59A5E0
void CGCharSkillBlock::ResetActionSlots()
{
    m_pCasting = NULL;
    m_pChainSkill = NULL;
    m_pShieldBuff = NULL;
    m_pSummonAction = NULL;
    m_pLinkedAction = NULL;
    m_pHitmBuff = NULL;
    m_pHideBuff = NULL;
    m_pTransformBuff = NULL;
    m_pSpeedBuff = NULL;
    m_pAction1F8 = NULL;
    m_pManaShieldBuff = NULL;
    m_pAbnormalReturnBuff = NULL;
    m_pDamageReturnBuff = NULL;
    m_pDamageReturnBuff2 = NULL;
    m_pPartySplitBuff = NULL;
    m_pLink = NULL;
    m_pStoneBuff = NULL;
    m_pAction218 = NULL;
    m_dw2F0 = 0;
    m_dw2F4 = 0;
    m_pAction2F8 = NULL;
    m_pBlockReturnBuff = NULL;
    m_pAction21C = NULL;
    m_pAction220 = NULL;
}

// sub_59B070. The source of a lethal return is passed as slot 319's first argument; the HP is
// read twice (the third argument first).
void CGCharSkillBlock::ApplyDamageReturn(Skill::sDamageReturnData* pData)
{
    BYTE byFlags = 0;
    DWORD dwDamage = pData->dwDamage;
    if (dwDamage >= 0xFFFFFF)
        dwDamage = 0xFFFFFF;
    pData->dwDamage = dwDamage;
    if (m_pOwner->GetCurHP() > (int)dwDamage)
    {
        m_pOwner->TakeDamage(0, (int)dwDamage, (int)dwDamage, 1, 0);
    }
    else
    {
        CGObjChar* pSource = CGame::FindObjectByID(pData->dwSourceID);
        if (pSource)
        {
            if (GObj_Cast(m_pOwner)->IsPC() && GObj_Cast(pSource)->IsPC())
            {
                if (!static_cast<CGObjPC*>(m_pOwner)->CanDamageByAbnormal(pSource, 1))
                    pSource = NULL;
            }
            else if (GObj_Cast(m_pOwner)->IsCOS())
            {
                pSource = NULL;
            }
        }
        int nHP3 = m_pOwner->GetCurHP();
        int nHP2 = m_pOwner->GetCurHP();
        m_pOwner->TakeDamage((INT_PTR)pSource, nHP2, nHP3, 1, 0);
        byFlags = 0x80;
    }

    CMsg* pMsg = GameMsg_Alloc(0xB0BC);
    DWORD dwGameID = GObj_Cast(m_pOwner)->m_dwGameID;
    BYTE byKind = 1;
    BYTE byCount = (BYTE)pData->listDamage.size();
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&pData->dwSkillID, 4);
    pMsg->WriteBytes(&byFlags, 1);
    pMsg->WriteBytes(&dwGameID, 4);
    pMsg->WriteBytes(&byCount, 1);
    for (std::list<DWORD>::iterator it = pData->listDamage.begin();
         it != pData->listDamage.end(); ++it)
    {
        pMsg->WriteBytes(&*it, 3);
    }
    CGObj::SendToRegion(m_pOwner, pMsg);
}

// sub_59B7C0
int CGCharSkillBlock::OnRequest(CMsg* pMsg)
{
    if (GObj_Cast(m_pOwner)->GetLifeState() == 2)
        return 0;
    if (GObj_Cast(m_pOwner)->GetLifeState() == 3)
        return 0;
    if (m_pOwner->GetMotionState() == 18)
        return 0;
    if (m_pCasting)
    {
        Skill::sSkillActorData* pParams = m_pCasting->pData;
        if (pParams)
        {
            const RefSkill* pSkill = pParams->pSkill;
            if (pSkill && pSkill->ParamValueAt(SKILLPTR_ao))
                return 0;
        }
    }
    Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
    ((Skill::sSkillPreEngageData*)pTargets)->Read(pMsg, FALSE);
    return PreEngage(pTargets);
}

// sub_59B840 (skill ID in edi, block and target ID pushed): the checks of OnRequest, then a new
// target block with the target (SkillTargetBlock_Init, flag 1) is engaged.
int CGCharSkillBlock::UseSkillOnTarget(DWORD dwSkillID, DWORD dwTargetID)
{
    if (GObj_Cast(m_pOwner)->GetLifeState() == 2)
        return 0;
    if (GObj_Cast(m_pOwner)->GetLifeState() == 3)
        return 0;
    if (m_pOwner->GetMotionState() == 18)
        return 0;
    if (m_pCasting)
    {
        Skill::sSkillActorData* pParams = m_pCasting->pData;
        if (pParams)
        {
            const RefSkill* pSkill = pParams->pSkill;
            if (pSkill && pSkill->ParamValueAt(SKILLPTR_ao))
                return 0;
        }
    }
    Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
    pTargets->Init(dwSkillID, dwTargetID, 1);
    return PreEngage(pTargets);
}

// sub_59B480. The first target is read through the checked vector access (Xinvarg / Xran).
int CGCharSkillBlock::PreEngage(Skill::sSkillPreEngageData* pTargetBlock)
{
    Skill::sSkillPreEngageData* pTargets = (Skill::sSkillPreEngageData*)pTargetBlock;
    const RefSkill* pSkill = FindRefSkill(pTargets->dwSkillID);
    if (!pSkill)
    {
        SendError(0x3003);
        Skill::sSkillPreEngageData::Delete(&pTargetBlock);
        return 0;
    }

    Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
    pParams->pSkill = pSkill;
    Skill::sSkillActor* pAction = Skill::sSkillActor::New();
    pAction->pTargetBlock = pTargetBlock;
    pAction->pData = pParams;

    // 'fitp': the cast takes the place of its first target and turns the owner to it; the
    // target flag becomes a place flag (0x40 marks the block as done).
    if (pSkill->ParamValueAt(SKILLPTR_fitp) && !(pTargets->byFlag & 0x40))
    {
        CGObjChar* pTarget = CGame::FindObjectByID(pTargets->vecTargets[0].dwGameID);
        if (!pTarget)
        {
            // The target is gone: refused as an invalid target, the blocks back to their pools.
            SendError(0x3006);
            Skill::sSkillActor::Delete(&pAction);
            return 0;
        }
        pTargets->place = GObj_Cast(pTarget)->GetPlace();
        float fAngle = GObj_Cast(m_pOwner)->GetAngleTo(&pTargets->place.pos,
                                                      pTargets->place.wRegionID);
        GObj_Cast(m_pOwner)->SetDirection(fAngle);
        pTargets->byFlag = (BYTE)((pTargets->byFlag ^ 1) | 0x40);
    }

    if (!m_pOwner->m_dwLastAbnormal && pSkill->ParamValueAt(SKILLPTR_nmf)
        && pSkill->ParamValueAt(SKILLPTR_curl))
    {
        SendError(0x3049);
        Skill::sSkillActor::Delete(&pAction);       // the target and parameter blocks with it
        return 0;
    }

    // A single target that is a riding player (not for MOB_AUTOMOB casters): the cast goes to
    // his cart / vehicle / pet instead.
    if ((pTargets->byFlag & 1) && pTargets->vecTargets.size() == 1
        && GObj_Cast(m_pOwner)->GetRefObjID() != g_dwAutoMobRefObjID)
    {
        CGObjChar* pTarget = CGame::FindObjectByID(pTargets->vecTargets.front().dwGameID);
        if (pTarget && GObj_Cast(pTarget)->IsPC() && pTarget->IsRiding() == 1)
        {
            CGObjChar* pRide = static_cast<CGObjPC*>(pTarget)->m_COSManager.GetRide();
            if (!pRide)
            {
                BSAssertFail();
            }
            else if (GObj_Cast(pRide)->IsCart() || GObj_Cast(pRide)->IsVehicle()
                     || GObj_Cast(pRide)->IsPet())
            {
                pTargets->vecTargets.clear();
                SKILLOBJ_TARGET target;
                target.dwGameID = GObj_Cast(pRide)->m_dwGameID;
                target.by04 = 0;
                target.by05 = 100;
                pTargets->vecTargets.push_back(target);
            }
        }
    }

    if (Row(pSkill)->Basic_Activity == 2 && m_pOwner->IsMoving())
        m_pOwner->StopMove(m_pOwner->GetMoveAngle(), 1);

    // The chain: the skill of the linked action (+0x1E4) goes to the new parameter block
    // (+0x78); m_pChainSkill keeps it for the chained skills (SKILLDATA_CHAINED_FROM).
    Skill::sSkillActorData* pData = (Skill::sSkillActorData*)pParams;
    if (m_pLinkedAction)
    {
        Skill::sSkillActor* pLinked = m_pLinkedAction;
        if (pLinked->pTargetBlock && pLinked->pData)
        {
            const RefSkill* pLinkedSkill = pLinked->pData->pSkill;
            pData->pSecondSkill = pLinkedSkill;
            if (Row(pSkill)->Basic_ChainCode && !pSkill->m_pChainedFrom)
                m_pChainSkill = pLinkedSkill;
        }
        else
        {
            m_pLinkedAction = NULL;
        }
    }
    else if (pSkill->m_pChainedFrom && m_pChainSkill)
    {
        pData->pSecondSkill = m_pChainSkill;
    }
    if (!Row(pSkill)->Basic_ChainCode && pSkill->m_pChainedFrom)
        m_pChainSkill = NULL;

    EndBuffsByFlags(2, pSkill);
    int nResult = SkillActionHandler(0, m_pOwner, pAction);
    if (!GObj_Cast(m_pOwner)->IsPC())
        m_pOwner->m_pCmdSource->OnEvent(4, (DWORD)GetCastDelay(pSkill), 0);
    if (nResult && !RemoveBuff(pAction))
        Skill::sSkillActor::Delete(&pAction);
    return 1;
}

// sub_59ACD0 (__stdcall; CGObjPC::vf391, the revival of a player): every learned passive skill
// (Basic_Activity 0) is engaged again (event 3 of a new action). The checked tree iterators
// are walked as plain iterators.
void CGCharSkillBlock::EngagePassiveSkills()
{
    for (std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.begin();
         it != m_mapSkill.end(); ++it)
    {
        const RefSkill* pSkill = it->second->pSkill;
        if (Row(pSkill)->Basic_Activity)
            continue;
        Skill::sSkillActor* pAction = Skill::sSkillActor::New();
        Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
        pAction->pTargetBlock = pTargets;
        pTargets->dwSkillID = Row(pSkill)->ID;
        pTargets->byFlag = 0;
        Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
        pAction->pData = pParams;
        pParams->pSkill = pSkill;
        SkillActionHandler(3, m_pOwner, (Skill::sSkillActor*)pAction);
    }
}

// sub_5A1C10 (skill ID in eax, block pushed; CSocketOptionOP::PutonTheBindingItem): the skill
// of a binding option: a skill entry in state 3 without record joins m_mapSkill (map::insert:
// an entry of the ID already there stays, the new one goes back to its pool; the binary keeps it
// taken), a
// passive skill is engaged (event 3), then RebuildSkillLists. 0 for an unknown ID, else 1.
int CGCharSkillBlock::GrantSkill(DWORD dwSkillID)
{
    const RefSkill* pRef = FindRefSkill(dwSkillID);
    if (!pRef)
        return 0;
    Skill::sSkill* pSkill = Skill::sSkill::New();
    pSkill->dw08 = 0;
    pSkill->byState = 3;
    pSkill->pSkill = pRef;
    if (!m_mapSkill.insert(std::make_pair(dwSkillID, pSkill)).second)
        Skill::sSkill::Delete(&pSkill);
    if (!Row(pRef)->Basic_Activity)
    {
        Skill::sSkillActor* pAction = Skill::sSkillActor::New();
        Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
        pAction->pTargetBlock = pTargets;
        pTargets->dwSkillID = Row(pRef)->ID;
        pTargets->byFlag = 0;
        Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
        pAction->pData = pParams;
        pParams->pSkill = pRef;
        SkillActionHandler(3, m_pOwner, (Skill::sSkillActor*)pAction);
    }
    RebuildSkillLists();
    return 1;
}

// sub_59BB80. The checked list iterators are walked as plain iterators. A riding player without
// a ride asserts and takes the damage itself.
void CGCharSkillBlock::Update()
{
    if (m_listParamStatus.size())
    {
        for (std::list<Skill::sAfterEngageSkillActor*>::iterator it = m_listParamStatus.begin();
             it != m_listParamStatus.end();)
        {
            Skill::sAfterEngageSkillActor* pStatus = *it;
            if (pStatus->Update(m_pOwner))
            {
                ++it;
                continue;
            }
            m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pStatus);
            Skill::sAfterEngageSkillActor::Delete(&pStatus);
            it = m_listParamStatus.erase(it);
        }
    }

    if (m_listDamageReturn.size())
    {
        for (std::list<Skill::sDamageReturnData*>::iterator it = m_listDamageReturn.begin();
             it != m_listDamageReturn.end();)
        {
            Skill::sDamageReturnData* pData = *it;
            CGCharSkillBlock* pTarget = this;
            if (GObj_Cast(m_pOwner)->IsPC() && m_pOwner->IsRiding() == 1)
            {
                CGObjChar* pRide = static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide();
                if (!pRide)
                {
                    BSAssertFail();
                }
                else if (GObj_Cast(pRide)->IsCart() || GObj_Cast(pRide)->IsVehicle()
                         || GObj_Cast(pRide)->IsPet())
                {
                    pTarget = &pRide->m_SkillBlock;
                }
            }
            pTarget->ApplyDamageReturn(pData);
            Skill::sDamageReturnData::Delete(&pData);
            it = m_listDamageReturn.erase(it);
        }
    }

    if (m_listReturnedHit.size())
    {
        for (std::list<Skill::sTargetHitResult*>::iterator it = m_listReturnedHit.begin();
             it != m_listReturnedHit.end();)
        {
            Skill::sTargetHitResult* pHit = *it;
            pHit->ApplyStatus(m_pOwner);
            Skill::sTargetHitResult::Delete(&pHit);
            it = m_listReturnedHit.erase(it);
        }
    }

    if (m_listBuff.size())
    {
        for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
        {
            Skill::sSkillActor* pAction = *it;
            if (!pAction)
            {
                it = m_listBuff.erase(it);
                continue;
            }
            Skill::sSkillActorData* pParams = pAction->pData;
            if (!pAction->pTargetBlock || !pParams)
            {
                it = m_listBuff.erase(it);
                m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
                Skill::sSkillActor::Delete(&pAction);
                continue;
            }
            const RefSkill* pSkill = pParams->pSkill;
            if (!Row(pSkill)->Basic_Activity)
            {
                ++it;
                continue;
            }
            const DWORD* pSkc = pSkill->ParamValueAt(SKILLPTR_skc);
            if (pSkc && (*((const BYTE*)pSkc + 4) & 1) && pParams->byHolder == Skill::SKILL_HOLDER_CASTER
                && m_pOwner->IsMoving())
            {
                pAction->End(0);
            }
            int nResult = SkillActionHandler(2, m_pOwner, pAction);
            if (!nResult)
            {
                ++it;
                continue;
            }
            it = m_listBuff.erase(it);
            if (nResult == 3)
                m_vecEndedActionID.push_back(pAction->pData->dwActionID);
            RemoveSkillParams(pSkill);
            m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
            Skill::sSkillActor::Delete(&pAction);
        }
    }

    SendEndedActions();
}

// sub_59BFE0. The skill reference is the checked map find of the reference data (CanLearnSkill
// asserted it exists).
void CGCharSkillBlock::LearnSkill(DWORD dwSkillID)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        BSAssertFail();
    CGObj* pOwner = GObj_Cast(m_pOwner);
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(5);
    WORD wResult = CanLearnSkill(dwSkillID);
    if (wResult == 0x340C)
    {
        LogPrintf(0x2000001, "Skill Learn Abuser!! (CharName : %s, SkillID : %d)",
                  pOwner->GetCharName(), dwSkillID);
        ((CGObjPC*)pOwner)->Disconnect(4);
        return;
    }
    if (wResult == 0x3400)
    {
        const CReferenceData::RefSkillMap& skills =
            GetSingleton_CGameReferenceData()->m_mapSkill;
        const RefSkill* pRefSkill =
            reinterpret_cast<const RefSkill*>(skills.find(dwSkillID)->second);
        DWORD dwPrevID = 0;
        const RefSkill* pPrev = pRefSkill->m_pPrevLevel;
        if (pPrev && FindLearnedSkill(pPrev->GetID()))
        {
            dwPrevID = (pRefSkill->m_pPrevLevel)->GetID();
            Skill::sSkill* pLearned = FindLearnedSkill(dwPrevID);
            pLearned->byState = 2;
            for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
            {
                Skill::sSkillActor* pAction = *it;
                if ((pAction->pData->pSkill)->GetID() != dwPrevID)
                {
                    ++it;
                    continue;
                }
                if (SkillActionHandler(6, m_pOwner, pAction) == 3)
                {
                    CMsg* pMsg = GameMsg_Alloc(0xB072);
                    BYTE byOne = 1;
                    pMsg->WriteBytes(&byOne, 1);
                    pMsg->WriteBytes(&pAction->pData->dwActionID, 4);
                    CGObj::SendToRegion(m_pOwner, pMsg);
                }
                RemoveSkillParams(pAction->pData->pSkill);
                m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
                Skill::sSkillActor::Delete(&pAction);
                it = m_listBuff.erase(it);
            }
            ((CDBTable*)pTable)->FreeRecord((CDBRecord*)pLearned->dw08);
            pLearned->dw08 = 0;
            Skill::sSkill::Delete(&pLearned);
            m_mapSkill.erase(dwPrevID);
        }

        CInstanceSkill* pRecord = (CInstanceSkill*)((CDBTable*)pTable)->CreateRecord();
        pRecord->InitData();
        pRecord->SetColumn(&InstanceSkillData::CharID, (int)GObj_Cast(m_pOwner)->GetID64());
        pRecord->SetColumn(&InstanceSkillData::SkillID, (int)dwSkillID);
        pRecord->SetColumn(&InstanceSkillData::Enable, (BYTE)1);
        pRecord->ClearAllDirty();
        Skill::sSkill* pNew = Skill::sSkill::New();
        pNew->dw08 = (DWORD_PTR)pRecord;
        pNew->pSkill = pRefSkill;
        pNew->byState = 0;
        m_mapSkill.insert(std::make_pair(dwSkillID, pNew));
        RebuildSkillLists();
        if (!Row(pRefSkill)->Basic_Activity)
        {
            Skill::sSkillActor* pAction = Skill::sSkillActor::New();
            Skill::sSkillPreEngageData* pTargets = Skill::sSkillPreEngageData::New();
            pAction->pTargetBlock = pTargets;
            pTargets->dwSkillID = Row(pRefSkill)->ID;
            pTargets->byFlag = 0;
            Skill::sSkillActorData* pParams = Skill::sSkillActorData::New();
            pAction->pData = pParams;
            pParams->pSkill = pRefSkill;
            SkillActionHandler(3, m_pOwner, (Skill::sSkillActor*)pAction);
        }

        AQ_SkillManager* pJob = AQ_SkillManager::Alloc();
        pJob->Init((CGObjPC*)m_pOwner, 0, dwPrevID, dwSkillID);
        if (GameDBJob_Post(pJob, 1))
        {
            int nSP = Row(pRefSkill)->ReqLearn_SP;
            pOwner->OffsetSkillPoint((DWORD)-nSP, 0);
            pOwner->BackupData(0x80, 0);
            char szDesc[0x200];
            StringCchPrintfA(szDesc, 0x200, "%d,%d", Row(pRefSkill)->ReqLearn_SP,
                             pOwner->GetRemainSkillPoint());
            GetSingleton_CLogBuilder()->LogChar(szDesc, (CGObjPC*)pOwner, 27, dwPrevID,
                                                dwSkillID);
            return;
        }
        wResult = 0x3409;
    }
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB0A1);
    BYTE byTwo = 2;
    pMsg->WriteBytes(&byTwo, 1);
    pMsg->WriteBytes(&wResult, 2);
    pOwner->SendMsgToPeer(pMsg);
}

// sub_59C4E0. The European limit compares as doubles (exact for these sums). The loop adds the
// skill points (DWORD +0x10 of the level data) of the levels from the current one up, stops
// above level 120, and is skipped for level 0 (that one only becomes 1, for free).
int CGCharSkillBlock::RaiseMastery(DWORD dwMasteryID, BYTE byAmount)
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        BSAssertFail();
    CGObj* pOwner = GObj_Cast(m_pOwner);
    int nCost = 0;
    Skill::sSkillMastery* pEntry = FindMastery(dwMasteryID);
    if (!pEntry)
    {
        SendMasteryError(pOwner, 0x3801);
        return 0;
    }
    BYTE byCountry = GObj_Cast(m_pOwner)->m_pRecord->m_pRefObj->Country;
    if (byCountry == 0)
    {
        if (byAmount + SumMasteryLevels() > 330)
        {
            SendMasteryError(pOwner, 0x3805);
            return 0;
        }
    }
    else if (byCountry == 1)
    {
        int nSum = byAmount + SumMasteryLevels();
        if ((double)nSum > 240.0)
        {
            SendMasteryError(pOwner, 0x3805);
            return 0;
        }
        nSum = byAmount + SumMasteryLevels();
        double dSum = (double)nSum;
        int nLevel = GObj_Cast(m_pOwner)->GetLevel();
        if ((double)nLevel + (double)nLevel < dSum)
        {
            SendMasteryError(pOwner, 0x3805);
            return 0;
        }
    }
    else if (byCountry != 2)
    {
        SendMasteryError(pOwner, 0x3801);
        return 0;
    }

    CInstanceSkillMastery* pRecord = pEntry->pRecord;
    if (byAmount + pRecord->Level > pOwner->GetLevel())
    {
        SendMasteryError(pOwner, 0x3804);
        return 0;
    }
    BYTE byLevel = pRecord->Level;
    if (byLevel)
    {
        nCost = 0;
        int nCur = byLevel;
        if (byLevel < byLevel + byAmount)
        {
            do
            {
                if (nCur > 120)
                    break;
                const BYTE* pLevelData =
                    GetSingleton_CGameReferenceData()->GetLevelData(nCur);
                nCost += ((const RefLevelData*)pLevelData)->Exp_M;
                ++nCur;
            }
            while (nCur < byAmount + pEntry->pRecord->Level);
        }
        CInstancePC* pPCRecord = (CInstancePC*)GObj_Cast(m_pOwner)->m_pRecord;
        if ((unsigned int)nCost > (unsigned int)pPCRecord->RemainSkillPoint)
        {
            SendMasteryError(pOwner, 0x3802);
            return 0;
        }
        // BUG(GS-1390): the points of byAmount levels are paid, but the level rises by one.
        pRecord->SetColumn(&InstanceSkillMasteryData::Level, (BYTE)(pRecord->Level + 1));
    }
    else
    {
        pRecord->SetColumn(&InstanceSkillMasteryData::Level, (BYTE)1);     // sub_5A8BF0
    }
    pEntry->pRecord->ClearAllDirty();
    ((CGObjPC*)m_pOwner)->UpdateExpRates();
    pOwner->BackupData(0x20, 0);
    AQ_SkillManager* pJob = AQ_SkillManager::Alloc();
    pJob->Init((CGObjPC*)m_pOwner, 1, (DWORD)pEntry->pRecord->MasteryID,
               pEntry->pRecord->Level);
    if (!GameDBJob_Post(pJob, 1))
    {
        SendMasteryError(pOwner, 0x3803);
        return 0;
    }
    if (nCost > 0)
    {
        pOwner->OffsetSkillPoint((DWORD)-nCost, 0);
        pOwner->BackupData(0x80, 0);
        char szDesc[0x200];
        StringCchPrintfA(szDesc, 0x200, "%d,%d", nCost, pOwner->GetRemainSkillPoint());
        CInstanceSkillMastery* pDone = pEntry->pRecord;
        GetSingleton_CLogBuilder()->LogChar(szDesc, (CGObjPC*)pOwner, 26,
                                            (DWORD)pDone->MasteryID, pDone->Level);
    }
    return 1;
}

// sub_59C820. The learned skills and masteries leave their maps one by one; their records are
// collected and go back to the tables 5 / 6 (CDBObjectList_DetachAndClear).
void CGCharSkillBlock::Release()
{
    m_Rnd.m_mapBias.clear();
    m_vecSkillID.clear();
    DeleteAllAndClear(m_listParamStatus, Skill::sAfterEngageSkillActor::Delete);
    DeleteAllAndClear(m_listBuff, Skill::sSkillActor::Delete);
    DeleteAllAndClear(m_listDamageReturn, Skill::sDamageReturnData::Delete);
    DeleteAllAndClear(m_listReturnedHit, Skill::sTargetHitResult::Delete);
    m_mapParam.clear();
    m_listLink.clear();
    m_listBreakable.clear();
    m_listPartyLink.clear();
    CDBTable* pSkillTable = GetSingleton_CShardDB()->GetTable(5);
    CDBTable* pMasteryTable = GetSingleton_CShardDB()->GetTable(6);

    CDBRecordList listSkillRecord;
    CDBRecordList listMasteryRecord;
    for (std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.begin();
         it != m_mapSkill.end();)
    {
        Skill::sSkill* pSkill = it->second;
        if (pSkill->dw08)
            listSkillRecord.push_back((CDBRecord*)pSkill->dw08);
        Skill::sSkill::Delete(&pSkill);
        it = m_mapSkill.erase(it);
    }
    m_mapSkill.clear();
    CDBObjectList_DetachAndClear(&listSkillRecord, pSkillTable);
    for (MasteryMap::iterator it = m_mapMastery.begin(); it != m_mapMastery.end();)
    {
        Skill::sSkillMastery* pMastery = it->second;
        if (pMastery->pRecord)
            listMasteryRecord.push_back(pMastery->pRecord);
        Skill::sSkillMastery::Delete(&pMastery);
        it = m_mapMastery.erase(it);
    }
    m_mapMastery.clear();
    CDBObjectList_DetachAndClear(&listMasteryRecord, pMasteryTable);

    m_pOwner = NULL;
    m_vecEndedActionID.clear();
    m_dwFlags = 0;
    m_dw1D4 = 0;
    for (int i = 0; i < 17; ++i)
    {
        m_aStatusResist[i].mapByLevel.clear();
        m_aStatusResist[i].mapByItem.clear();
    }
    ResetActionSlots();
}

// sub_59CDC0. The stream asserts and throws when it is full (CByteStream::Write).
void CGCharSkillBlock::WriteToStream(CByteStream* pStream, int nMode)
{
    BYTE byCount = 0;
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
    {
        if (IsStreamedBuff(*it))
            ++byCount;
    }
    pStream->Write<BYTE>(byCount);
    if (!byCount)
        return;
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end(); ++it)
    {
        Skill::sSkillActor* pAction = *it;
        if (!IsStreamedBuff(pAction))
            continue;
        Skill::sSkillPreEngageData* pTargets = pAction->pTargetBlock;
        pStream->Write<DWORD>(pTargets->dwSkillID);
        pStream->Write<DWORD>(pAction->pData->dwActionID);
        if (nMode == 1)
        {
            DWORD dwRemain = pAction->pTargetBlock->dwDuration
                           + pAction->dwStartTick - GetTickCount();
            pStream->Write<DWORD>(dwRemain);
        }
        Skill::sSkillActorData* pParams = pAction->pData;
        if ((pParams->pSkill)->ParamValueAt(SKILLPTR_efta))
            pStream->Write<BYTE>(pParams->byHolder);
    }
}

// sub_59E130. The binary also refuses the address of pChar's block when it is NULL (a
// pointer adjustment of the source); the hide parameter is read through the skill even after
// its assert (NULL).
BOOL CGCharSkillBlock::IsIncompatibleWith(CGObjChar* pChar)
{
    if (!pChar)
        return FALSE;
    if (!m_pHideBuff)
        return TRUE;
    const RefSkill* pHideSkill = SlotSkillWith(m_pHideBuff, SKILLPTR_hide);
    if (m_pAction220)
    {
        const RefSkill* pSkill = SlotSkillWith(m_pAction220, SKILLPTR_dttp);
        if (BeatsHide(pSkill->ParamValueAt(SKILLPTR_dttp), pHideSkill->ParamValueAt(SKILLPTR_hide)))
            return TRUE;
    }
    Skill::sSkillActor* pDetect = pChar->m_SkillBlock.m_pAction21C;
    if (!pDetect)
        return FALSE;
    const RefSkill* pSkill = SlotSkillWith(pDetect, SKILLPTR_dtt);
    return BeatsHide(pSkill->ParamValueAt(SKILLPTR_dtt), pHideSkill->ParamValueAt(SKILLPTR_hide));
}

// sub_59E840
void CGCharSkillBlock::UpdateCast()
{
    if (!m_pOwner)
        BSAssertFail();
    m_pOwner->StopMove(m_pOwner->GetMoveAngle(), 1);
}

// sub_59ECD0
void CGCharSkillBlock::SendEndedActions()
{
    if (m_vecEndedActionID.empty())
        return;
    CMsg* pMsg = GameMsg_Alloc(0xB072);
    BYTE byCount = (BYTE)m_vecEndedActionID.size();
    pMsg->WriteBytes(&byCount, 1);
    for (std::vector<DWORD>::iterator it = m_vecEndedActionID.begin();
         it != m_vecEndedActionID.end(); ++it)
    {
        pMsg->WriteBytes(&*it, 4);
    }
    CGObj::SendToRegion(m_pOwner, pMsg);
    m_vecEndedActionID.clear();
}

// sub_5A0100
void CGCharSkillBlock::StopAll()
{
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
    {
        Skill::sSkillActor* pAction = *it;
        const RefSkill* pSkill = pAction->pData->pSkill;
        if (!Row(pSkill)->Basic_Activity || Row(pSkill)->Param[0] == 3
            || pSkill->ParamValueAt(SKILLPTR_cbuf) || pSkill->ParamValueAt(SKILLPTR_nbuf)
            || pSkill->ParamValueAt(SKILLPTR_bbuf))
        {
            ++it;
            continue;
        }
        it = m_listBuff.erase(it);
        if (SkillActionHandler(6, m_pOwner, pAction) == 3)
            m_vecEndedActionID.push_back(pAction->pData->dwActionID);
        RemoveSkillParams(pAction->pData->pSkill);
        m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
        Skill::sSkillActor::Delete(&pAction);
    }
    m_pCasting = NULL;
    SendEndedActions();
}

// sub_59D3B0
void CGCharSkillBlock::RebuildSkillLists()
{
    if (!GObj_Cast(m_pOwner)->IsPC())
        return;

    m_vec2B8.erase(m_vec2B8.begin(), m_vec2B8.end());
    for (MasteryMap::iterator it = m_mapMastery.begin(); it != m_mapMastery.end(); ++it)
    {
        const Skill::sSkillMastery* pMastery = it->second;
        if (pMastery->byState != Skill::sSkillMastery::STATE_UNUSABLE)
            m_vec2B8.push_back((DWORD)pMastery->pRef->ID);
    }

    m_vecSkillID.erase(m_vecSkillID.begin(), m_vecSkillID.end());
    for (std::map<DWORD, Skill::sSkill*>::iterator it = m_mapSkill.begin();
         it != m_mapSkill.end(); ++it)
    {
        Skill::sSkill* pLearned = it->second;
        if (pLearned->byState == 2)
            continue;
        const RefSkill* pSkill = pLearned->pSkill;
        if (Row(pSkill)->UI_SkillColumn == 0xFF)
            continue;
        DWORD dwID = (DWORD)Row(pSkill)->ID;
        const RefSkill* pLevel = pSkill;
        while (NextLevelSkill(pLevel))
        {
            const RefSkill* pNext = NextLevelSkill(pLevel);
            if (m_mapSkill.find((DWORD)Row(pNext)->ID) == m_mapSkill.end())
                break;
            dwID = (DWORD)Row(pNext)->ID;
            if (!NextLevelSkill(pNext))
                break;
            pLevel = pNext;
        }
        if (std::find(m_vecSkillID.begin(), m_vecSkillID.end(), dwID) == m_vecSkillID.end())
            m_vecSkillID.push_back(dwID);
    }
}

// sub_59D6F0
Skill::sSkillMastery* CGCharSkillBlock::FindMastery(DWORD dwMasteryID)
{
    MasteryMap::iterator it = m_mapMastery.find(dwMasteryID);
    if (it == m_mapMastery.end())
        return NULL;
    return it->second->byState != Skill::sSkillMastery::STATE_UNUSABLE ? it->second : NULL;
}

// sub_59D040. A mastery ID whose entry went to state 3 since the last rebuild would make
// FindMastery return NULL (read at +8 without a check, as in the binary).
void CGCharSkillBlock::WriteSkillListToStream(CByteStream* pStream)
{
    pStream->Write<BYTE>(0);
    for (std::vector<DWORD>::iterator it = m_vec2B8.begin(); it != m_vec2B8.end(); ++it)
    {
        const CInstanceSkillMastery* pRecord = FindMastery(*it)->pRecord;
        pStream->Write<BYTE>(1);
        pStream->Write<int>(pRecord->MasteryID);
        pStream->Write<BYTE>(pRecord->Level);
    }
    pStream->Write<BYTE>(2);
    pStream->Write<BYTE>(0);
    for (std::vector<DWORD>::iterator it = m_vecSkillID.begin(); it != m_vecSkillID.end(); ++it)
    {
        pStream->Write<BYTE>(1);
        pStream->Write<DWORD>(*it);
        pStream->Write<BYTE>(1);
    }
    pStream->Write<BYTE>(2);
}

// sub_59E650
DWORD CGCharSkillBlock::GetWeaponSkillID(WORD wTypeID)
{
    CGObjChar* pOwner = m_pOwner;
    if (!pOwner)
        return 0;
    Skill::sSkillActor* pTransform = m_pTransformBuff;
    Skill::sSkillActorData* pActor = pTransform ? pTransform->pData : NULL;
    if (pActor && *pActor->pSkill->ParamValueAt(SKILLPTR_msch) == 1)
    {
        const RefObjCommon* pLook = static_cast<CGObjPC*>(pOwner)->m_Transform.pRefObj;
        if (pLook)
            return (DWORD)((const RefObjChar*)pLook)->DefaultSkill[0];
        return 0;
    }
    if (!(wTypeID & 0xF800))
        wTypeID = (WORD)((wTypeID & 0x7FF) | 0x800);
    if ((wTypeID & 0xF800) == 0x8000)
        return FortressWeaponSkillID(GObj_Cast(pOwner)->m_pRecord->m_pRefObj->Country);
    DWORD dwSkillID = g_adwBasicAttackSkillID[wTypeID >> 11];
    if (!FindLearnedSkill(dwSkillID))
        return 0;
    return dwSkillID;
}

// sub_59EA40
int CGCharSkillBlock::AddGrantedSkill(DWORD dwSkillID)
{
    const RefSkill* pRef = FindRefSkill(dwSkillID);
    if (!pRef)
        return 0;
    Skill::sSkill* pSkill = Skill::sSkill::New();
    pSkill->dw08 = 0;
    pSkill->byState = 3;
    pSkill->pSkill = pRef;
    m_mapSkill.insert(std::make_pair(dwSkillID, pSkill));
    return 1;
}

// sub_59FF80
void CGCharSkillBlock::Stop(int bAll)
{
    for (ActionList::iterator it = m_listBuff.begin(); it != m_listBuff.end();)
    {
        Skill::sSkillActor* pAction = *it;
        const RefSkill* pSkill = pAction->pData->pSkill;
        BOOL bStop = FALSE;
        if (bAll
            || (Row(pSkill)->Basic_Activity
                && ((m_pCasting && pAction == m_pCasting)
                    || (Row(pSkill)->Param[0] == 3
                        && (pSkill->ParamValueAt(SKILLPTR_ao)
                            || pSkill->ParamValueAt(SKILLPTR_pw))))))
        {
            bStop = TRUE;
        }
        if (pSkill->ParamValueAt(SKILLPTR_cbuf) || !bStop)
        {
            ++it;
            continue;
        }
        it = m_listBuff.erase(it);
        if (SkillActionHandler(6, m_pOwner, pAction) == 3)
            m_vecEndedActionID.push_back(pAction->pData->dwActionID);
        RemoveSkillParams(pAction->pData->pSkill);
        m_pOwner->m_Param.RemoveFromAllAndNotify((DWORD_PTR)pAction);
        Skill::sSkillActor::Delete(&pAction);
    }
    if (bAll)
        m_pCasting = NULL;
    SendEndedActions();
}

// sub_59A680
BOOL CGCharSkillBlock::LoadPCSkills(CDBRecordList* pSkillList, CGObjChar* pOwner,
                                    CDBRecordList* pMasteryList)
{
    int nCount = (int)pSkillList->size();
    for (int i = 0; i < nCount; ++i)
    {
        CInstanceSkill* pRecord = (CInstanceSkill*)pSkillList->front();
        Skill::sSkill* pSkill = Skill::sSkill::New();
        pSkill->dw08 = (DWORD_PTR)pRecord;
        pSkill->byState = 0;
        pSkill->pSkill = FindRefSkill((DWORD)pRecord->SkillID);
        if (pSkill->pSkill)
        {
            pSkillList->pop_front();
            // A duplicate SkillID row goes back to its table with its skill entry (the binary
            // keeps both taken).
            if (!m_mapSkill.insert(std::make_pair((DWORD)pRecord->SkillID, pSkill)).second)
            {
                Skill::sSkill::Delete(&pSkill);
                if (pRecord->GetOwner())
                    pRecord->GetOwner()->FreeRecord(pRecord);
            }
        }
        else
        {
            LogPrintf(0x2000001,
                      "PC learned skill reference is not exists!!! RefSkill ID[%d] CharID[%d]",
                      pRecord->SkillID, GObj_Cast(pOwner)->GetID64());
            Skill::sSkill::Delete(&pSkill);
            pSkillList->pop_front();
            if (pRecord->GetOwner())                // back to the table that made it
                pRecord->GetOwner()->FreeRecord(pRecord);
        }
    }

    nCount = (int)pMasteryList->size();
    for (int i = 0; i < nCount; ++i)
    {
        CInstanceSkillMastery* pRecord = (CInstanceSkillMastery*)pMasteryList->front();
        Skill::sSkillMastery* pMastery = Skill::sSkillMastery::New();
        pMastery->pRecord = pRecord;
        pMastery->byState = 0;
        CReferenceData::RefSkillMasteryMap& masteries =
            GetSingleton_CGameReferenceData()
                ->m_mapSkillMastery;
        CReferenceData::RefSkillMasteryMap::iterator itRef =
            masteries.find((DWORD)pRecord->MasteryID);
        pMastery->pRef = itRef == masteries.end() ? NULL : itRef->second;
        if (!pMastery->pRef)
            BSAssertFail();
        if (!pMastery->pRef)
        {
            Skill::sSkillMastery::Delete(&pMastery);
            return FALSE;
        }
        pMasteryList->pop_front();
        m_mapMastery.insert(std::make_pair((DWORD)pRecord->MasteryID, pMastery));
    }

    BYTE byCountry = GObj_Cast(pOwner)->m_pRecord->m_pRefObj->Country;
    if (!AddGrantedSkill(FortressWeaponSkillID(byCountry)))
    {
        LogPrintf(0x2000001, "siegeweapon skill register failed Country[%d] CharID[%d]",
                  GObj_Cast(pOwner)->m_pRecord->m_pRefObj->Country, GObj_Cast(pOwner)->GetID64());
    }
    m_pOwner = pOwner;
    for (int i = 0; i < 4; ++i)
        m_aqwOverlap[i] = 0;
    m_dwFlags = 0;
    m_dw1D4 = 0;
    m_dwLastSkillID = 0;
    RebuildSkillLists();
    static_cast<CGObjPC*>(m_pOwner)->m_Block1F40.ResetDelays();
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Chunk 106

// sub_59EDC0. The messages are built as in the binary (the value as a DWORD for operations 0 /
// 2, as a BYTE for operations 1 / 3).
void CGCharSkillBlock::OnSkillManage(int nOp, BOOL bSuccess, DWORD dwSkillID, DWORD dwValue)
{
    CGObjChar* pOwner = m_pOwner;
    WORD wOpcode;
    switch (nOp)
    {
    case 0:
        wOpcode = 0xB0A1;
        break;
    case 1:
        wOpcode = 0xB0A2;
        break;
    case 2:
        wOpcode = 0xB202;
        break;
    case 3:
        wOpcode = 0xB203;
        break;
    default:
        BSAssertFail();
        return;
    }
    if (!bSuccess)
    {
        static_cast<CGObjPC*>(pOwner)->Disconnect(4);
        return;
    }
    CMsg* pMsg = pOwner->AllocMsgForPeer(wOpcode);
    BYTE byOne = 1;
    pMsg->WriteBytes(&byOne, 1);
    if (nOp == 1 || nOp == 3)
    {
        BYTE byValue = (BYTE)dwValue;
        pMsg->WriteBytes(&dwSkillID, 4);
        pMsg->WriteBytes(&byValue, 1);
    }
    else if (nOp == 0 || dwValue)
    {
        pMsg->WriteBytes(&dwValue, 4);
    }
    else
    {
        pMsg->WriteBytes(&dwSkillID, 4);
    }
    pOwner->SendMsgToPeer(pMsg);
    pOwner->SendCharStats();
}

// ---------------------------------------------------------------------------------------------
// The mastery and skill pools of the skill block (LINKGAP pass): the dynamic initializers 0x5A2C40
// / 0x5A2EC0 construct them without an init function, 500 per block, and name them (the
// immediates of their SetName instances 0x5A48A0 / 0x5A4A10); the atexit destructors follow.
CChunkAllocatorST<Skill::sSkillMastery> g_SkillMasteryPool(NULL, 0, 500, "sSkillMastery");
CChunkAllocatorST<Skill::sSkill> g_SkillPool(NULL, 0, 500, "sSkill");
