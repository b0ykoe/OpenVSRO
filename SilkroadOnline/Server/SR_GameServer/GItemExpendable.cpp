#include "SR_GameServer/GItemExpendable.h"
#include "ServerCommon/RefDataTeleport.h"
#include "SR_GameServer/TJ_SkillKeeper.h"          // CTJ_SkillKeeper::CanEngage

#include <math.h>
#include <time.h>

#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/DateTimeUtil.h"
#include "BSLib/Util/TimeSpan.h"
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/GuildCommon.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"
#include "SR_GameServer/AsyncJobMgr.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/EventHandlers.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/FMarketManager.h"
#include "SR_GameServer/GItemCOSSummoner.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GItemMonsterCapsule.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjSiegeObject.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GSkillObject.h"
#include "SR_GameServer/GStorageOP.h"

#include <stdlib.h>
#include <string>
#include "BSNet/Msg.h"
#include "ServerCommon/GameWorldCommon.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameWorld_Siege.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/Game.h"
#include <set>
#include "ServerCommon/RefDataDrop.h"
#include "SR_GameServer/GObjPCTokenMap.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/PotionRecovery.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/QuestManager.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/TrainingCamp.h"           // CTrainingCamp::RefreshLeaderHonorBuffs
#include "SR_GameServer/TimedJobManager.h"
#include "SR_GameServer/TJ_CompositeItemKeeper.h"     // COMPOSITE_WORK_*
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/skill/SkillGlobal.h"     // SKILLPTR_dura
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef
#include "SR_GameServer/SkillData.h"

namespace
{

const char s_szGItemExpendableFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GItemExpendable.cpp";

}  // namespace

// TypeID 3-3-13-15 (bit 1 clear).
BOOL CGItemExpendable::Is3_3_13_15(WORD wTypeID)
{
    return !(wTypeID & 2) && (wTypeID & 0x1C) == 0xC && (wTypeID & 0x60) == 0x60 &&
           (wTypeID & 0x780) == 0x680 && (wTypeID & 0xF800) == 0x7800;
}

// sub_4A0B50: the member pointer and its parameter (8 bytes in this build) are NULL / 0.
CChunkAllocatorST<CGItemExpendable> g_GItemExpendablePool(NULL, 0, 500, "CGItemExpendable");

// The target of a siege guard / object item: fortress ID, region, position (outside the
// anonymous namespace: CGItemExpendable::ReadSiegeTarget / CheckSiegeTarget take it).
struct SIEGE_ITEM_TARGET
{
    DWORD   dwFortressID;
    WORD    wRegionID;
    Vector3 vPos;
};

namespace
{

// ---------------------------------------------------------------------------------------------
// The scrolls (slot 307) and the siege items


// ---------------------------------------------------------------------------------------------
// The checks of the data stream items (the helpers of sub_49F590, GS24)


// The tags of the data streams (sDataStream::m_dw04, RefObjItemLinkTables::ParseDataStreams).
enum
{
    DATA_STREAM_BCS1 = 0x42435331,      // BUF_CHARACTER_STATUS
    DATA_STREAM_BFI1 = 0x42464931,      // BUFF_ITEM
    DATA_STREAM_PSU1 = 0x50535531,      // PSU
    DATA_STREAM_UIL1 = 0x55494C31,      // UIL
    DATA_STREAM_UIU1 = 0x55495531,      // UIU
    DATA_STREAM_UQL1 = 0x55514C31,      // UQL
    DATA_STREAM_USU1 = 0x55535531,      // USU
};

typedef std::map<std::string, const BYTE*> RefByNameMap;

typedef std::map<DWORD, const BYTE*> RefByIDMap;

typedef std::multimap<DWORD, const BYTE*> RefByIDMultiMap;

typedef std::map<int, std::vector<DWORD_PTR>*> RefListByIDMap;

typedef std::vector<const BYTE*> RefVector;

// The parameters of the world references: group name -> parameter record (std::string name
// +0x20, value +0x3C, type +0x58).
typedef std::multimap<std::string, const BYTE*> RefParamMap;

// CompareStringA(0x400, dwFlags) == CSTR_EQUAL, the length of psz2 taken first.
inline BOOL IsSameString(const char* psz1, const char* psz2, DWORD dwFlags)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, dwFlags, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

}  // namespace

// The duration of a skill in seconds: its 'dura' value (ms) / 1000.
DWORD RefSkill::GetDurationSec() const
{
    return *ParamValueAt(SKILLPTR_dura) / 1000;
}

// The ID of a skill.
DWORD RefSkill::GetID() const
{
    return (DWORD)ID;
}

// The rent end time of a pet record (+0x70) as a CDateTime.
CDateTime CGItemExpendable::RentEnd(CGObj* pCOSObj)
{
    const TIMESTAMP_STRUCT& ts = static_cast<CInstanceCOS*>(pCOSObj->m_pRecord)->RentEndTime;
    return CDateTime(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
}

// The object of Params[0].Desc: NULL (5) for an empty or "xxx" name.
const BYTE* CGItemExpendable::FindParamObj(const RefObjItem* pRef, WORD* pwResult)
{
    const std::string& strCodeName = pRef->Params[0].Desc;
    if (strCodeName.size())
    {
        if (!Util_StrCmpNoCase(strCodeName.c_str(), "xxx"))
        {
            *pwResult = 5;
            return NULL;
        }
        const BYTE* pObj =
            GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
        if (pObj)
            return pObj;
    }
    *pwResult = 5;
    return NULL;
}

// sub_49DC80 / sub_49E0B0: 0x18D8 out of the item's Range, 0x18D9 when the position is refused.
BOOL CGItemExpendable::CheckSiegeTarget(CGObj* pOwner, const SIEGE_ITEM_TARGET& target,
                                        const RefObjItem* pRef, WORD* pwResult)
{
    Vector3 vPos;
    vPos.x = target.vPos.x;
    vPos.y = target.vPos.y;
    vPos.z = target.vPos.z;
    WORD wRegion = target.wRegionID;
    if (!CGItemExpendable::IsInRange(pOwner, &vPos, &wRegion, pRef->Range))
    {
        *pwResult = 0x18D8;
        return FALSE;
    }
    GOBJ_PLACE place;
    place.wRegionID = target.wRegionID;
    place.x = vPos.x;
    place.y = vPos.y;
    place.dw00 = 0;
    place.dw04 = 0;
    place.z = vPos.z;
    DWORD dwResult = g_pRegionManager->ResolveMove(
        0, 1, (GOBJ_PLACE*)CGItemExpendable::Place(pOwner), &place, 0, NULL);
    if ((dwResult & 0x10000000) || (dwResult & 1))
    {
        *pwResult = 0x18D9;
        return FALSE;
    }
    return TRUE;
}

// The distance from the owner to pPos in *pwRegion is not over wRange.
BOOL CGItemExpendable::IsInRange(CGObj* pOwner, const Vector3* pPos, const WORD* pwRegion,
                                 WORD wRange)
{
    const GOBJ_PLACE* pPlace = CGItemExpendable::Place(pOwner);
    Vector3 vFrom;
    vFrom.x = pPlace->x;
    vFrom.y = pPlace->y;
    vFrom.z = pPlace->z;
    WORD wOwnerRegion;
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vFrom, pPos, pOwner->GetRegionID(&wOwnerRegion), pwRegion);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x +
                    vOffset.z * vOffset.z;
    double dDistance = sqrt(fSquare);
    return !((double)(int)wRange < dDistance);
}

void CGItemExpendable::ReadSiegeTarget(CMsg* pMsg, SIEGE_ITEM_TARGET* pTarget)
{
    pTarget->vPos.x = 0.0f;
    pTarget->vPos.y = 0.0f;
    pTarget->vPos.z = 0.0f;
    pTarget->dwFortressID = 0;
    pTarget->wRegionID = 0;
    pMsg->Read(pTarget->dwFortressID);
    pMsg->Read(pTarget->wRegionID);
    pMsg->Read(pTarget->vPos.x);
    pMsg->Read(pTarget->vPos.y);
    pMsg->Read(pTarget->vPos.z);
}

// +0x7C
const GOBJ_PLACE* CGItemExpendable::Place(CGObj* pObj)
{
    return &pObj->GetPlace();
}

// The first DWORD of the world position of an object (slot 5), as the world manager takes it.
DWORD CGItemExpendable::WorldRegion(CGObj* pObj)
{
    GOBJ_POSITION pos;
    return *(const DWORD*)pObj->GetWorldID(&pos);
}

// The notice of a tag to the timed job manager: the reference object ID of the item, its
// inventory slot (from 13 on), then slot 5 of the manager.
void CGItem::NotifyTimedJob(CGObjPC* pPC, DWORD dwOp, DWORD dwTag, BYTE byValue, DWORD_PTR dwID)
{
    CTimedJobManager* pMgr = pPC->vf374();
    DWORD dwRefObjID = GObj_Cast(this)->GetRefObjID();
    BYTE bySlot = pPC->m_Inventory.FindItemSlotFrom(this, 13);
    pMgr->LogItem((BYTE)dwOp, bySlot, byValue, dwRefObjID, (int)dwTag, NULL, (CGItem*)dwID, NULL);
}

// sub_49A390 with the 64-bit ID of the item (CGItem slot 319) and 0 as the last argument.
int CGItem::RegisterTimedJob(CGObjPC* pPC, int nKind, DWORD dwRefID, DWORD dwEndTime,
                             int nArg5, int nArg6, int nArg7, int nArg8, int nArg9)
{
    __int64 nItemID = GetSerial();
    return pPC->RegisterTimedJob(nKind, dwRefID, dwEndTime, nArg5, nArg6, nArg7, nArg8,
                                   nArg9, nItemID, 0);
}

// The TypeID test of the time limited items of sub_49F590: 3-3-13-15 and the flag of Params[5].
BOOL CGItem::IsTimeLimitItem(const RefObjItem* pRef, BYTE byFlag)
{
    WORD wTypeID;
    return TypeID_Is3_3_13_15(GObj_Cast(this)->GetTID(&wTypeID)) &&
           ((BYTE)pRef->Params[5].Param & byFlag);
}

// The owner of an item (+0x14C, CGItem::m_pOwner).
CGObjChar* CGItem::GetOwner()
{
    return (CGObjChar*)m_pOwner;
}

const RefObjItem* CGItem::GetRefItem()
{
    return (const RefObjItem*)GetRecordObj()->m_pRefObj;
}

CInstanceObj* CGItem::GetRecordObj()
{
    return GObj_Cast(this)->m_pRecord;
}

void CPotionRecovery::Init(CGObjChar* pOwner)
{
    Clear();
    m_pOwner = pOwner;
}

void CPotionRecovery::Clear()
{
    for (int i = 0; i < 2; ++i)
        m_list[i].clear();
}

void CPotionRecovery::Tick()
{
    int nHP = 0;
    int nMP = 0;
    for (int i = 0; i < 2; ++i)
    {
        RecoveryList& list = m_list[i];
        if (!list.size())
            continue;
        POTION_RECOVERY& entry = list.front();
        if (entry.nTicks <= 0)
            BSAssertFail();
        if (i == 0)
            nHP = entry.nAmount;
        else
            nMP = entry.nAmount;
        if (--entry.nTicks <= 0)
            list.erase(list.begin());
    }
    if (nHP > 0 || nMP > 0)
        m_pOwner->Recover(nHP, nMP, (WORD)0x20);
}

void CPotionRecovery::Add(BOOL bOverTime, int nHP, int nMP)
{
    CGObj* pOwner = GObj_Cast(m_pOwner);
    if (!bOverTime)
    {
        int nGiveHP = 0;
        int nGiveMP = 0;
        for (int i = 0; i < 2; ++i)
        {
            int nAmount = i ? nMP : nHP;
            if (!nAmount)
                continue;
            int nCur = i ? pOwner->GetCurMP() : pOwner->GetCurHP();
            int nMax = i ? pOwner->GetMaxMP() : pOwner->GetMaxHP();
            int nOver = nCur + nAmount - nMax;
            RecoveryList& list = m_list[i];
            if (nOver > 0)
            {
                list.clear();
            }
            else
            {
                // Keep the entries up to the one that overflows the maximum.
                for (RecoveryList::iterator it = list.begin(); it != list.end(); ++it)
                {
                    nOver += it->nTicks * it->nAmount;
                    if (nOver > 0)
                    {
                        ++it;
                        while (it != list.end())
                            it = list.erase(it);
                        break;
                    }
                }
            }
            if (i == 0)
                nGiveHP = nHP;
            else
                nGiveMP = nMP;
        }
        m_pOwner->Recover(nGiveHP, nGiveMP, (WORD)0x20);
        return;
    }

    int nGiveHP = 0;
    int nGiveMP = 0;
    if (nHP > 0)
    {
        int nMaxHP = pOwner->GetMaxHP();
        int nCurHP = pOwner->GetCurHP();
        if (nCurHP + GetQueued(0) <= nMaxHP)
        {
            POTION_RECOVERY entry(nHP);
            nGiveHP = entry.nAmount;
            m_list[0].push_back(entry);
        }
    }
    if (nMP > 0)
    {
        int nMaxMP = pOwner->GetMaxMP();
        int nCurMP = pOwner->GetCurMP();
        // BUG(GS-450): MP is queued only below the maximum, HP up to and at it.
        if (nCurMP + GetQueued(1) < nMaxMP)
        {
            POTION_RECOVERY entry(nMP);
            nGiveMP = entry.nAmount;
            m_list[1].push_back(entry);
        }
    }
    if (nGiveHP > 0 || nGiveMP > 0)
        m_pOwner->Recover(nGiveHP, nGiveMP, (WORD)0x20);
}

// sub_49A840
CGObj* GObjPool_New3_3()
{
    CGItemExpendable* pItem = g_GItemExpendablePool.Alloc();
    pItem->Reset();
    pItem->m_byInUse = 1;
    return pItem;
}

CGItemExpendable::CGItemExpendable()
{
}

CGItemExpendable::~CGItemExpendable()
{
}

void CGItemExpendable::Reset()
{
    CGItem::Reset();
}

void CGItemExpendable::FreeToPool(CGObj** ppObj)
{
    if (!*ppObj)
        return;
    if ((*ppObj)->m_byInUse)
    {
        (*ppObj)->m_byInUse = 0;
        (*ppObj)->Release();
        g_GItemExpendablePool.Free(static_cast<CGItemExpendable*>(*ppObj));
        *ppObj = NULL;
        return;
    }
    LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
              "CGItemExpendable");
    BSAssertFail();
    *ppObj = NULL;
}

void CGItemExpendable::Release()
{
    CGItem::Release();
}

int CGItemExpendable::CheckUnequip(WORD* pwError)
{
    *pwError = 3;
    return 0;
}

int CGItemExpendable::CheckEquip(WORD* pwError)
{
    *pwError = 3;
    return 0;
}

CGItem* CGItemExpendable::SplitStack(int nCount)
{
    WORD wTypeID;
    if (Is3_3_13_15(*GetTID(&wTypeID)))
    {
        const RefObjItem* pRef =
            static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (pRef->Params[5].Param & 2)
            return NULL;
    }
    int nCurCount = GetStockCount();
    if (nCurCount <= nCount)
    {
        BSAssertFail();
        if (nCount >= nCurCount)
            return NULL;
    }
    SetStockCount(nCurCount - nCount);
    CGItem* pNew = static_cast<CGItem*>(CloneItem(NULL));
    if (!pNew)
    {
        BSAssertFail();
        return NULL;
    }
    pNew->SetStockCount(nCount);
    return pNew;
}

int CGItemExpendable::DecStockCount(int nCount)
{
    int nCurCount = GetStockCount();
    if (nCurCount <= nCount &&
        !BSAssertDialog(3619, s_szGItemExpendableFile, "cur_stock_count > count_to_dec"))
    {
        DebugBreak();
    }
    nCurCount -= nCount;
    SetStockCount(nCurCount);
    return nCurCount;
}

int CGItemExpendable::GetStockCount()
{
    return GetRecord()->Data;
}

int CGItemExpendable::SetStockCount(int nCount)
{
    if (nCount < 0)
    {
        BSAssertFail();
        nCount = 0;
    }
    GetRecord()->SetColumn(&InstanceItemData::Data, nCount);
    return nCount;
}

int CGItemExpendable::AddStockCount(int nDelta)
{
    CInstanceItem* pRecord = GetRecord();
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    // Compared unsigned against MaxStack (the sum is not negative there).
    unsigned int nMaxStack = (unsigned int)static_cast<RefObjItem*>(pRecord->m_pRefObj)->MaxStack;
    int nCount = GetRecord()->Data + nDelta;
    if (nCount < 0)
        GetRecord()->SetColumn(&InstanceItemData::Data, 0);
    else if ((unsigned int)nCount > nMaxStack)
        GetRecord()->SetColumn(&InstanceItemData::Data, (int)nMaxStack);
    else
        GetRecord()->SetColumn(&InstanceItemData::Data, nCount);
    return GetRecord()->Data;
}

// 0x4A0740 (slot 325): the item's record Data equals the MaxStack of its reference item (both
// asserted).
int CGItemExpendable::IsFullStack()
{
    CInstanceObj* pRecord = GetRecordObj();
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    int nMaxStack = ((const RefObjItem*)pRecord->m_pRefObj)->MaxStack;
    if (!nMaxStack)
        BSAssertFail();
    return ((CInstanceItem*)GetRecordObj())->Data == nMaxStack;
}

WORD CGItemExpendable::CheckEquipSlot(CGObjPC* pPC, BYTE bySlot)
{
    if (IsBullet() == 1 && bySlot == 7)
        return 1;
    return 0x180E;
}

// ---------------------------------------------------------------------------------------------
// Searches of the service set

BOOL CTimedJobManager::HasOtherOpenMarketTicket(int nJobID)
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        ITimedJobCommonData* pItem = (*it)->GetRecord();
        if (pItem->GetCategory() == TIMED_JOB_OPEN_MARKET_TICKET && pItem->GetJobID() != nJobID)
            return TRUE;
    }
    return FALSE;
}

BOOL CTimedJobManager::HasCharParamJob(int nParamCode)
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        ITimedJobCommonData* pItem = (*it)->GetRecord();
        if (pItem->GetCategory() == TIMED_JOB_CHAR_PARAM && pItem->GetData1() == nParamCode)
            return TRUE;
    }
    return FALSE;
}

CTimedJob* CTimedJobManager::FindCompositeItemJob(int nWorkKind, int nID)
{
    for (std::set<CTimedJob*>::iterator it = m_setJobs.begin();
         it != m_setJobs.end(); ++it)
    {
        CTimedJob* pEntry = *it;
        if (pEntry->GetRecord()->GetCategory() == TIMED_JOB_COMPOSITE_ITEM &&
            pEntry->GetRecord()->GetData1() == nWorkKind &&
            pEntry->GetRecord()->GetData2() == nID)
        {
            return pEntry;
        }
    }
    return NULL;
}

int CGObjPC::RegisterTimedJob(int nKind, DWORD dwRefID, DWORD dwEndTime, int nArg5, int nArg6,
                              int nArg7, int nArg8, int nArg9, __int64 nItemID, int nArg12)
{
    if (!vf374())
        return 0;
    return ((CTimedJobManager*)vf374())->AddJob(
        nKind, (int)dwRefID, (int)dwEndTime, nArg5, nArg6, nArg7, nArg8, nArg9, nItemID, nArg12);
}

// sub_49A400
int CGObjPC::HasTimedJobOfCategory(BYTE byCategory)
{
    if (!vf374())
        return 0;
    return vf374()->HasJobOfCategory(byCategory);
}

BOOL CGObjPC::HasCharParamJob(int nParamCode)
{
    if (!vf374())
        return FALSE;
    return vf374()->HasCharParamJob(nParamCode);
}

BOOL CGObjPC::HasCompositeItemJob(int nWorkKind, int nID)
{
    if (!vf374())
        return FALSE;
    return vf374()->FindCompositeItemJob(nWorkKind, nID) != NULL;
}

DWORD CGCharSkillBlock::Sub49A1B0() const
{
    if (!m_pTransformBuff || !m_pTransformBuff->pData)
        return 0;
    return *m_pTransformBuff->pData->pSkill->ParamValueAt(0x4A4);
}

// ---------------------------------------------------------------------------------------------
// The use of the expendables

WORD CGItemExpendable::DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3)
{
    if (!OwnerPC() || !GObj_Cast(OwnerPC())->IsPC())
    {
        BSAssertFail();
        return 2;
    }
    WORD wResult = 0x183E;
    int nCount = GetStockCount();
    *pnCount = nCount;
    if (!nCount)
    {
        BSAssertFail();
        return 1;
    }
    int nUsed = 1;
    WORD wTypeID;
    switch ((*GetTID(&wTypeID) >> 7) & 0xF)
    {
    case 1:
        switch (*GetTID(&wTypeID) >> 11)
        {
        case 4:
        case 5:
        case 6:
        case 7:
        case 9:
            UsePetItem(pMsg, &wResult, dwArg3);
            break;
        case 10:
            UseSiegeSkillOnStruct(pMsg, &wResult, dwArg3);
            break;
        default:
            UsePotion(pMsg, &wResult, dwArg3);
            break;
        }
        break;
    case 2:
        if ((*GetTID(&wTypeID) & 0xF800) == 0x3800)
            UsePetItem(pMsg, &wResult, dwArg3);
        else
            UsePotion(pMsg, &wResult, dwArg3);
        break;
    case 3:
        UseSummonOrScroll(pMsg, &wResult, dwArg3);
        break;
    case 6:
        if ((*GetTID(&wTypeID) >> 11) == 2)
        {
            UseSiegeSkillOnEnemy(pMsg, &wResult, dwArg3);
            break;
        }
        if (GObj_Cast(OwnerPC())->m_pLifeState[0x11] != 1)
            return 0x186B;
        wResult = 1;
        break;
    case 9:
    case 15:
        wResult = 1;
        break;
    case 12:
        switch (*GetTID(&wTypeID) >> 11)
        {
        case 1:
        case 2:
        case 3:
            UseGuildItem(&wResult, pMsg);
            break;
        case 5:
            RegisterCollectionBook((CGObjChar*)OwnerPC(), this, &wResult);
            break;
        case 7:
            EnterInstanceWorld(this, (CGObjChar*)OwnerPC(), &wResult);
            break;
        }
        break;
    case 13:
        if ((*GetTID(&wTypeID) & 0xF800) == 0x6000)
            ExtendPetRentTime(pMsg, &wResult, &nUsed, dwArg3);
        else
            UseMiscItem(pMsg, &wResult, &nUsed, dwArg3);
        break;
    }
    if (wResult != 1)
        return wResult;
    *pnCount = nCount - nUsed;
    if (*pnCount < 0)
        BSAssertFail();
    return 1;
}

void CGItemExpendable::GetPotionAmounts(int* pnHP, BOOL* pbOverTime, int* pnMP)
{
    *pnMP = 0;
    *pnHP = 0;
    const RefObjItem* pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
        BSAssertFail();
    CGObj* pOwner = GObj_Cast(OwnerPC());
    if (pRef->Params[0].Param || pRef->Params[2].Param)
    {
        if (pRef->Params[0].Param)
            *pnHP = pRef->Params[0].Param;
        if (pRef->Params[2].Param)
            *pnMP = pRef->Params[2].Param;
        int nLevel = pOwner->GetLevel() - 1;
        double dScale = pow(1.02, nLevel);
        *pnHP = (int)((pOwner->GetParam(1) / 416.0 + 1.0) * dScale * *pnHP);
        dScale = pow(1.02, nLevel);
        *pnMP = (int)((pOwner->GetParam(2) / 416.0 + 1.0) * dScale * *pnMP);
        *pbOverTime = 1;
        return;
    }
    if (!pRef->Params[1].Param && !pRef->Params[3].Param)
        return;
    if (pRef->Params[1].Param)
    {
        int nMaxHP = pOwner->GetMaxHP();
        float fRate = (float)(pRef->Params[1].Param / 100.0);
        *pnHP = (int)((double)nMaxHP * fRate);
    }
    if (pRef->Params[3].Param)
    {
        int nMaxMP = pOwner->GetMaxMP();
        float fRate = (float)(pRef->Params[3].Param / 100.0);
        *pnMP = (int)((double)nMaxMP * fRate);
    }
    *pbOverTime = 0;
}

void CGItemExpendable::GetParams6(int* pnParams)
{
    const RefObjItem* pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
        BSAssertFail();
    for (int i = 0; i < 6; ++i)
        pnParams[i] = pRef->Params[i].Param;
}

void CGItemExpendable::UsePotion(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    WORD wTypeID;
    BYTE byTID3 = (BYTE)((*GetTID(&wTypeID) >> 7) & 0xF);
    BYTE byTID4 = (BYTE)((*GetTID(&wTypeID) >> 11) & 0x1F);
    CGObj* pOwner = GObj_Cast(OwnerPC());
    if (byTID3 == 1)
    {
        if (byTID4 == 8)
        {
            if (pOwner->GetBodyMode() == 1)
            {
                *pwResult = 0x18CE;
                return;
            }
            static_cast<CGObjPC*>((CGObjChar*)OwnerPC())->AddHwanCount(5, 0);
            *pwResult = 1;
            return;
        }
        int nCoolID = 0;
        if (!OwnerPC()->CheckItemCooldown(&nCoolID, this))
        {
            *pwResult = 0x185B;
            return;
        }
        int nHP = 0;
        int nMP = 0;
        BOOL bOverTime;
        GetPotionAmounts(&nHP, &bOverTime, &nMP);
        if (nHP <= 0 && nMP <= 0)
        {
            *pwResult = 2;
            return;
        }
        if (OwnerPC()->m_AbnormalStatus.m_dwMask & 0x20)
        {
            // The owner's HP potion takes HP in this state; the MP comes back at once.
            pOwner->ConsumeHpMp(nHP, 0, 0x20);
            ((CGObjChar*)OwnerPC())->Recover(0, nMP, (WORD)0x20);
        }
        else
        {
            OwnerPC()->AddPotionRecovery(nHP, nMP, bOverTime);
        }
        float fDelay;
        const RefObjCommonRow* pOwnerRef = GObj_Cast(OwnerPC())->m_pRecord->m_pRefObj;
        if (pOwnerRef->Country)
            fDelay = bOverTime ? 15.1f : 4.0999999f;
        else
            fDelay = bOverTime ? 1.1f : 4.0999999f;
        OwnerPC()->StartItemCooldown(nCoolID, fDelay);
        *pwResult = 1;
        return;
    }
    if (byTID3 != 2)
        return;
    int nCoolID = 0;
    if (!OwnerPC()->CheckItemCooldown(&nCoolID, this))
    {
        *pwResult = 0x185B;
        return;
    }
    float fDelay;
    if (byTID4 == 1)
    {
        const RefObjItem* pRef =
            static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (!pRef)
            BSAssertFail();
        int anParams[3];
        anParams[0] = pRef ? pRef->Params[0].Param : 0;
        anParams[2] = pRef ? pRef->Params[1].Param : 0;
        anParams[1] = pRef ? pRef->Params[2].Param : 0;
        int nFlag = 1;
        OwnerPC()->m_AbnormalStatus.CureStatus(
            NULL, NULL, (const ABNORMAL_CURE_CHANCE*)anParams, (const DWORD*)&nFlag);
        fDelay = 20.1f;
    }
    else
    {
        int anParams[6] = { 0, 0, 0, 0, 0, 0 };
        GetParams6(anParams);
        OwnerPC()->m_AbnormalStatus.CureStatus((const DWORD*)anParams, NULL, NULL, NULL);
        fDelay = 1.1f;
    }
    OwnerPC()->StartItemCooldown(nCoolID, fDelay);
    *pwResult = 1;
}

void CGItemExpendable::UseGuildItem(WORD* pwResult, CMsg* pMsg)
{
    if (!OwnerPC())
        BSAssertFail();
    CGObjPC* pPC = OwnerPC();
    CGObj* pOwner = GObj_Cast(pPC);
    WORD wTypeID;
    switch ((*GetTID(&wTypeID) >> 11) & 0x1F)
    {
    case 1:
    {
        if (pOwner->QB_IsBlocked(0x10000))
        {
            *pwResult = 0x185F;
            return;
        }
        if (pOwner->GetTeleportState() == 1)
        {
            *pwResult = 0x1869;
            return;
        }
        if (pOwner->GetMotionState() == 4)
        {
            *pwResult = 5;
            return;
        }
        BYTE byState = pOwner->m_pLifeState[0x13];
        if (byState)
        {
            *pwResult = (byState == 2) ? 0x18AD : 0x189D;
            return;
        }
        if (pPC->IsInFreeBattleTeam() == 1)
        {
            *pwResult = 0x18C8;
            return;
        }
        const RefObjItem* pRef =
            static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        const std::string& strCodeName = pRef->Params[0].Desc;
        if (!strCodeName.size() || !Util_StrCmpNoCase(strCodeName.c_str(), "xxx"))
        {
            *pwResult = 5;
            return;
        }
        const BYTE* pObj =
            GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
        if (!pObj)
        {
            *pwResult = 5;
            return;
        }
        if (pOwner->GetMotionState() == 0x11 || pOwner->GetMotionState() == 0xF)
        {
            *pwResult = 5;
            return;
        }
        if (pPC->IsCasting() || pPC->GetC0C())
        {
            *pwResult = 5;
            return;
        }
        WORD wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
        if (RefTypeID_Is(wObjTypeID, 1, 1, 2, 3) != 1)
            BSAssertFail();
        WORD wResult = pPC->CanSummonCOS((const RefObjCommon*)pObj);
        *pwResult = wResult;
        if (wResult != 1)
            return;
        wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
        if ((wObjTypeID & 0xF800) != 0x2800)
        {
            BSAssertFail();
            *pwResult = 2;
            return;
        }
        if (pPC->HasTimedJob(TIMED_JOB_PENALTY, 4) == 1)
        {
            *pwResult = 0x18BF;
            return;
        }
        if (pOwner->m_pRecord->m_pRefObj->Country != ((const RefObjCommon*)pObj)->Country)
        {
            *pwResult = 0x18D2;
            return;
        }
        BYTE byLevel = pOwner->GetLevel();
        const BYTE* pMercenary = (const BYTE*)RefValueListMap_Get(
            strCodeName,
            (RefValueListMap*)&GetSingleton_CGameReferenceData()->m_hashMercenary, byLevel);
        if (!pMercenary)
        {
            *pwResult = 0x1811;
            LogPrintf(0x2000001, "Trying to summon unknown mernacery codename[%s] level[%d]",
                      strCodeName.c_str(), byLevel);
            return;
        }
        AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
        if (!pJob->Init((DWORD_PTR)this, COS_OP_ADD_NEW, pPC, (DWORD_PTR)pMercenary))
        {
            pJob->ReturnToPool();
            *pwResult = 0x1811;
            return;
        }
        *pwResult = GameDBJob_Post(pJob, 1) ? 1 : 0x1811;
        return;
    }
    case 2:
    {
        const RefObjCommonRow* pRefRow = GetRecord()->m_pRefObj;
        const RefObjItem* pRef = static_cast<const RefObjItem*>(pRefRow);
        int nOp1 = pRef ? pRef->Params[0].Param : 0;
        int nOp2 = pRef ? pRef->Params[1].Param : 0;
        if (!((nOp1 == 1 || nOp1 == 2) && (nOp2 == 1 || nOp2 == 2)))
        {
            *pwResult = 5;
            return;
        }
        WORD wResult = 2;
        // The 0x104-byte block of the packet (CMsg::Read<CDE_ITEM>, 0x4A1B20).
        struct CDE_ITEM { BYTE ab[0x104]; };
        BYTE abBlock[0x104];
        if (nOp1 == 1)
        {
            if (nOp2 == 1)
            {
                pMsg->Read(*(CDE_ITEM*)abBlock);
                wResult = GetSingleton_CGuildManager()->RegisterGuildCrest(pPC, abBlock);
            }
            else if (nOp2 == 2)
            {
                wResult = GetSingleton_CGuildManager()->UnregisterGuildCrest(pPC);
            }
        }
        else if (nOp1 == 2)
        {
            if (nOp2 == 1)
            {
                pMsg->Read(*(CDE_ITEM*)abBlock);
                wResult = GetSingleton_CGuildManager()->RegisterAllianceCrest(pPC, abBlock);
            }
            else if (nOp2 == 2)
            {
                wResult = GetSingleton_CGuildManager()->UnregisterAllianceCrest(pPC);
            }
        }
        GetSingleton_CGuildManager()->ToItemResult(wResult, pwResult);
        return;
    }
    case 3:
    {
        *pwResult = 2;
        const RefObjItem* pRef =
            static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (!GObjPC_GetGuild(pPC))
        {
            *pwResult = 0x4C0D;
            return;
        }
        if (!g_pGameWorldMgr)
            BSAssertFail();
        GOBJ_POSITION pos;
        if (!g_pGameWorldMgr->CanReturnTo(pOwner->GetWorldID(&pos)->wGameWorldID))
        {
            *pwResult = 0x18C1;
            return;
        }
        if (!GObjPC_GetGuild(pPC)->IsMemberMaster(pPC->GetCharID()))
        {
            *pwResult = 0x18BC;
            return;
        }
        if (CGuild::GetLevelChecked(GObjPC_GetGuild(pPC)) < pRef->Params[2].Param)
        {
            *pwResult = 0x18BC;
            return;
        }
        const RefRegionRow* pRegionRef = pOwner->m_pRegion->m_pRef;
        if (pRegionRef->IsBattleField)
        {
            *pwResult = 0x18C2;
            return;
        }
        if (pRegionRef->wRegionID == 0x60B6)
        {
            *pwResult = 0x18C7;
            return;
        }
        int nValue = pRef->Params[0].Param / 1000;
        if (pPC->HasTimedJob(TIMED_JOB_PENALTY, 3))
        {
            *pwResult = 0x185B;
            return;
        }
        __int64 nID64 = GetSerial();
        if (pPC->RegisterTimedJob(2, 3, nValue, pRef->ID, 0, 0, 0, 0, nID64, 0) == 1 &&
            (GetSingleton_CCallUserMgr(), pPC->RequestGuildRecall()))
        {
            *pwResult = 1;
            GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0x51, 0, 0);
        }
        return;
    }
    }
}

DWORD_PTR CGItemExpendable::FindSummonerItem(BYTE bySlot, CGItem** ppItem, WORD* pwResult)
{
    if ((BYTE)(bySlot - 13) > 0x62)
    {
        *pwResult = 3;
        return 0;
    }
    CGItem* pItem = ((CGObjChar*)OwnerPC())->GetInventoryItem(bySlot);
    *ppItem = pItem;
    if (pItem && pItem->IsContainerSummonerItem())
    {
        DWORD_PTR dwValue = (DWORD_PTR)((const CharData*)pItem->GetCharData())->m_pRecord;
        if (dwValue)
        {
            *pwResult = 1;
            return dwValue;
        }
    }
    *pwResult = 0x18B8;
    return 0;
}

BOOL CGItemExpendable::CheckSiegeAuthority(BYTE byMode, WORD* pwResult, const RefObjItem* pRef)
{
    CGObjPC* pPC = OwnerPC();
    CGuildCommon* pGuild = GObjPC_GetGuild(pPC);
    if (!pGuild)
    {
        *pwResult = 2;
        return FALSE;
    }
    if (byMode == 1)
    {
        if (!CGuild::HasFortress(pGuild))
        {
            *pwResult = 0x18E5;
            return FALSE;
        }
    }
    else if (byMode == 2)
    {
        if (CGuild::HasFortress(pGuild))
        {
            *pwResult = 0x18E3;
            return FALSE;
        }
    }
    GuildMember* pMember = pGuild->FindMember(pPC->GetCharID());
    if (!pMember)
    {
        *pwResult = 2;
        return FALSE;
    }
    if (!(*(const BYTE*)&pRef->Params[4].Param & pMember->GetSiegeAuthority()))
    {
        *pwResult = 0x18E6;
        return FALSE;
    }
    return TRUE;
}

void CGItemExpendable::UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    CGObj* pOwner = GObj_Cast(OwnerPC());
    if (pOwner->m_pLifeState[0x11] != 1)
    {
        *pwResult = 0x186B;
        return;
    }
    const RefObjItem* pRef;
    WORD wTypeID;
    switch (*GetTID(&wTypeID) >> 11)
    {
    case 1:
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        *pwResult = UseResurrectScroll(OwnerPC(), pRef->Params[0].Param,
                                                       pRef->Params[1].Param,
                                                       &pRef->Params[2].Desc,
                                                       &pRef->Params[3].Desc);
        return;
    case 2:
        break;
    case 3:
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        *pwResult = UseReturnScroll(pMsg, OwnerPC(), pRef->Params[0].Param,
                                                    pRef->Params[1].Param);
        return;
    case 4:
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        *pwResult = OwnerPC()->m_StaticAvatar.SetParam(pRef->ID) ? 1 : 2;
        return;
    case 5:
    {
        if (OwnerPC()->NotifyIfBlocked(0) == 1)
        {
            *pwResult = 2;
            pMsg->SkipRemaining();
            return;
        }
        std::string strText;
        CGObjChar::ReadChatText(pMsg, strText);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(0x7808);
        BYTE byKind = 6;
        WORD wOpcode = 0x7025;
        pOut->WriteBytes(&wOpcode, 2);
        pOut->WriteBytes(&byKind, 1);
        *pOut << GObj_Cast(OwnerPC())->GetCharName();
        *pOut << strText.c_str();
        CMainProcess::SendToShardManager(pOut);
        *pwResult = 1;
        return;
    }
    case 6:
    case 7:
        SummonSiegeGuard(pMsg, pwResult, *GetTID(&wTypeID) >> 11);
        return;
    case 8:
        UseFortressStructItem(pMsg, pwResult);
        return;
    case 9:
        SummonSiegeObject(pMsg, pwResult);
        return;
    case 10:
        UseTimedJobItem(this, pwResult);
        return;
    case 11:
        SummonSiegeMonster(pwResult);
        return;
    default:
        return;
    }

    // TypeID4 2: the summon scrolls.
    CGObjPC* pPC = OwnerPC();
    if (pOwner->QB_IsBlocked(0x10000))
    {
        *pwResult = 0x185F;
        return;
    }
    if (pOwner->GetTeleportState() == 1)
    {
        *pwResult = 0x1869;
        return;
    }
    if (pOwner->GetMotionState() == 4)
    {
        *pwResult = 5;
        return;
    }
    AJStateChanger* pJob =
        (AJStateChanger*)pPC->m_AsyncJobMgr.FindJob(AJ_STATE_SLOT343);
    if (pJob && pJob->m_byValue == 4)
    {
        *pwResult = 5;
        return;
    }
    BYTE byState = pOwner->m_pLifeState[0x13];
    if (byState)
    {
        *pwResult = (byState == 2) ? 0x18AD : 0x189D;
        return;
    }
    pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    std::string strCodeName(pRef->Params[0].Desc);
    if (pRef->m_setSlot.size())
    {
        // The level step of the owner: the largest entry not above the level.
        BYTE byLevel = pOwner->GetLevel();
        std::set<BYTE>::const_iterator it = pRef->m_setSlot.upper_bound(byLevel);
        if (it == pRef->m_setSlot.begin() || it == pRef->m_setSlot.end())
        {
            BSAssertFail();
            *pwResult = 5;
            return;
        }
        --it;
        char szStep[260];
        if (FAILED(StringCchPrintfA(szStep, 0xFF, "_%d", *it)))
        {
            BSAssertFail();
            *pwResult = 5;
            return;
        }
        strCodeName.append(szStep);
    }
    if (!strCodeName.size())
    {
        *pwResult = 5;
        return;
    }
    if (!Util_StrCmpNoCase(strCodeName.c_str(), "xxx"))
    {
        *pwResult = 5;
        return;
    }
    const BYTE* pObj =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pObj)
    {
        *pwResult = 5;
        return;
    }
    if (pOwner->GetBodyMode() == 7 || pOwner->GetBodyMode() == 6)
    {
        *pwResult = 0x187A;
        return;
    }
    DWORD dwWorldRegion = WorldRegion(pOwner);
    WORD wObjTypeID;
    if (GetSingleton_CGameWorldMgr()->Sub5F6C90(dwWorldRegion))
    {
        wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
        if (TypeID_Is1_2_3_2(&wObjTypeID))
        {
            *pwResult = 0x1879;
            return;
        }
        wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
        if (TypeID_Is1_2_3_1(&wObjTypeID))
        {
            *pwResult = 0x1879;
            return;
        }
    }
    if (pOwner->GetJobState() == 2 && pOwner->m_pRegion &&
        !pOwner->m_pRegion->m_pRef->IsBattleField)
    {
        wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
        if (TypeID_Is1_2_3_2(&wObjTypeID))
        {
            *pwResult = 0x1895;
            return;
        }
    }
    WORD wRegionID;
    if (pOwner->m_pRegion && (*pOwner->GetRegionID(&wRegionID) & 0x8000))
    {
        // In a dungeon only the automatic monster scroll.
        if (Util_StrCmpNoCase(GetCodeName(), "ITEM_ETC_AUTOMOB"))
        {
            *pwResult = 0x1879;
            return;
        }
    }
    CGObj* pObj98 = (CGObj*)pOwner->m_WorldContext.m_pGameWorld;
    if (pObj98 && !pObj98->IsSkillObject())
    {
        *pwResult = 0x1879;
        return;
    }
    if (pOwner->GetMotionState() == 0x11 || pOwner->GetMotionState() == 0xF)
    {
        *pwResult = 5;
        return;
    }
    if (pPC->IsCasting() || pPC->GetC0C())
    {
        *pwResult = 5;
        return;
    }
    if (OwnerPC()->m_SkillBlock.m_pTransformBuff && OwnerPC()->m_SkillBlock.Sub49A1B0() != 4)
        OwnerPC()->m_SkillBlock.EndBuff(OwnerPC()->m_SkillBlock.m_pTransformBuff);
    Skill::sSkillActor* pHideBuff = OwnerPC()->m_SkillBlock.m_pHideBuff;
    if (pHideBuff)
        pHideBuff->dwActive = 0;
    wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
    if (RefTypeID_Is(wObjTypeID, 1, 1, 2, 3) == 1)
    {
        // A COS (horse, pet, ...).
        WORD wResult = OwnerPC()->CanSummonCOS((const RefObjCommon*)pObj);
        *pwResult = wResult;
        if (wResult != 1)
            return;
        switch (((const RefObjCommon*)pObj)->TypeID >> 11)
        {
        case 1:
            if (pOwner->m_pLifeState[0xC] == 2)
            {
                *pwResult = 0x1876;
                return;
            }
            // fall through
        case 2:
        {
            if (pOwner->m_pLifeState[0xD])
            {
                *pwResult = 0x1878;
                return;
            }
            AQ_COSManipulator* pCOSJob = AQ_COSManipulator::Alloc();
            if (!pCOSJob->Init(0, COS_OP_ADD_NEW, OwnerPC(), (DWORD_PTR)pObj))
            {
                pCOSJob->ReturnToPool();
                *pwResult = 0x1811;
                return;
            }
            if (GameDBJob_Post(pCOSJob, 1))
                *pwResult = 1;
            else
                *pwResult = 0x1811;
            return;
        }
        case 3:
        case 4:
            BSAssertFail();
            LogPrintf(0x2000001, "Invalid Summon Scroll Item!! RefObjCodeName[%s]",
                      pRef->CodeName128.c_str());
            *pwResult = 0x1811;
            return;
        default:
            return;
        }
    }
    // A monster next to the first target of the owner.
    CGObj* pTarget = CGObjChar::GetFirstTarget(OwnerPC());
    if (!pTarget || pTarget == GObj_Cast(OwnerPC()) || !pTarget->IsChar())
    {
        *pwResult = 0x1873;
        return;
    }
    if (!OwnerPC()->StartSummonDelay())
    {
        *pwResult = 0x185B;
        return;
    }
    GOBJ_PLACE place = *Place(pTarget);
    dwWorldRegion = WorldRegion(GObj_Cast(OwnerPC()));
    GetSingleton_CGameWorldMgr()->SpawnMonster(&place, dwWorldRegion, 0, pObj, 0, 0,
                                               0.0f, 70.0f, 0, 0, 0, 0.0f, 1);
    *pwResult = 1;
}

void CGItemExpendable::SummonSiegeGuard(CMsg* pMsg, WORD* pwResult, int nTID4)
{
    SIEGE_ITEM_TARGET target;
    ReadSiegeTarget(pMsg, &target);
    *pwResult = 1;
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
    {
        *pwResult = 2;
        return;
    }
    BYTE byMode;
    if (nTID4 == 6)
    {
        if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        {
            *pwResult = 0x18E2;
            return;
        }
        byMode = 0;
    }
    else
    {
        if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        {
            *pwResult = 0x18EE;
            return;
        }
        byMode = 1;
    }
    if (!CheckSiegeAuthority(byMode, pwResult, pRef))
        return;
    CGObj* pOwner = GObj_Cast(OwnerPC());
    if (!CheckSiegeTarget(pOwner, target, pRef, pwResult))
        return;
    const BYTE* pObj = FindParamObj(pRef, pwResult);
    if (!pObj)
        return;
    if (!GetSingleton_CGameReferenceData()->HasA0CValue((DWORD)((const RefObjCommon*)pObj)->ID,
                                                        target.dwFortressID))
    {
        *pwResult = 0x18E7;
        return;
    }
    BYTE byLevel = pOwner->GetLevel();
    const BYTE* pGuard = (const BYTE*)RefValueListMap_Get(
        pRef->Params[0].Desc,
        (RefValueListMap*)&GetSingleton_CGameReferenceData()->m_hashSiegeGuarder, byLevel);
    if (!pGuard)
    {
        *pwResult = 0x1811;
        LogPrintf(0x2000001, "Trying to summon unknown SiegeGuarder codename[%s] level[%d]",
                  pRef->Params[0].Desc.c_str(), byLevel);
        return;
    }
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(target.dwFortressID);
    if (!pFortress)
    {
        *pwResult = 0x18D7;
        return;
    }
    if (nTID4 == 7 &&
        pFortress->CountGuards() >= pFortress->GetRef()->MaxGuard)
    {
        *pwResult = 0x18EF;
        return;
    }
    CGObjPC* pPC = OwnerPC();
    byLevel = GObj_Cast(pPC)->GetLevel();
    pFortress->SpawnGuard(&target.vPos, pPC, pPC->GetGuildID(),
                             (DWORD)((const RefObjCommon*)pGuard)->ID,
                                 (DWORD)((const RefObjChar*)pGuard)->MaxHP,
                             target.wRegionID, 0.0f, byLevel);
}

void CGItemExpendable::SummonSiegeObject(CMsg* pMsg, WORD* pwResult)
{
    SIEGE_ITEM_TARGET target;
    ReadSiegeTarget(pMsg, &target);
    *pwResult = 1;
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        *pwResult = 0x18E2;
        return;
    }
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
    {
        *pwResult = 2;
        return;
    }
    if (!CheckSiegeAuthority(0, pwResult, pRef))
        return;
    if (!CheckSiegeTarget(GObj_Cast(OwnerPC()), target, pRef, pwResult))
        return;
    const BYTE* pObj = FindParamObj(pRef, pwResult);
    if (!pObj)
        return;
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(target.dwFortressID);
    if (!pFortress)
    {
        *pwResult = 0x18D7;
        return;
    }
    CGObjPC* pPC = OwnerPC();
    BYTE byLevel = GObj_Cast(pPC)->GetLevel();
    pFortress->SpawnGuard(&target.vPos, pPC, pPC->GetGuildID(),
                             (DWORD)((const RefObjCommon*)pObj)->ID,
                                 (DWORD)((const RefObjChar*)pObj)->MaxHP,
                             target.wRegionID, 0.0f, byLevel);
}

void CGItemExpendable::UseFortressStructItem(CMsg* pMsg, WORD* pwResult)
{
    DWORD dwFortressID = 0;
    DWORD dwSpotID = 0;
    pMsg->Read(dwFortressID);
    pMsg->Read(dwSpotID);
    *pwResult = 1;
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        *pwResult = 0x18E2;
        return;
    }
    const BYTE* pSpot = GetSingleton_CGameReferenceData()->Find0D0(dwSpotID);
    const RefObjItem* pRef =
        pSpot ? static_cast<const RefObjItem*>(GetRecord()->m_pRefObj) : NULL;
    if (!pRef)
    {
        *pwResult = 2;
        return;
    }
    const SNavCallBack* pSpotPos =
        (const SNavCallBack*)((const RefTeleportLinkedEvent*)pSpot)->dwDC;
    if (!IsInRange(GObj_Cast(OwnerPC()), (const Vector3*)&pSpotPos->m_fX,
                                   &pSpotPos->m_wRegionID, pRef->Range))
    {
        *pwResult = 0x18D8;
        return;
    }
    const BYTE* pObj =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(
            ((const RefTeleportLinkedEvent*)pSpot)->astrParam[0]);
    if (!pObj)
    {
        *pwResult = 2;
        return;
    }
    WORD wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
    if (TypeID_Is1_2_5_6(&wObjTypeID))
    {
        if (CheckSiegeAuthority(1, pwResult, pRef))
            BuildFortressStruct(dwFortressID, pSpot, pObj, pwResult);
        return;
    }
    wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
    if (TypeID_Is1_2_5_5(&wObjTypeID))
    {
        if (CheckSiegeAuthority(2, pwResult, pRef))
            UpgradeFortressStruct(dwFortressID, pSpot, pObj, pwResult);
        return;
    }
    *pwResult = 0x18D6;
}

void CGItemExpendable::BuildFortressStruct(DWORD dwFortressID, const BYTE* pSpot,
                                           const BYTE* pObj, WORD* pwResult)
{
    if (GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(
        ((const RefTeleportLinkedEvent*)pSpot)->astrParam[1]) !=
        dwFortressID)
    {
        *pwResult = 0x18D7;
        return;
    }
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(dwFortressID);
    if (!pFortress)
    {
        *pwResult = 0x18D7;
        return;
    }
    if (pFortress->CountBarricades() >= pFortress->GetRef()->MaxBarricade)
    {
        *pwResult = 0x18EF;
        return;
    }
    DWORD dwSpotID = *(const DWORD*)pSpot;
    CGObj* pStruct = pFortress->FindStruct(dwSpotID);
    if (pStruct && pStruct->IsSiegeStructType6())
    {
        *pwResult = 0x18F4;
        return;
    }
    CGObjPC* pPC = OwnerPC();
    pFortress->BuildStruct(pPC, pPC->GetGuildID(), dwSpotID,
                              (DWORD)((const RefObjCommon*)pObj)->ID,
                                  (DWORD)((const RefObjChar*)pObj)->MaxHP);
}

void CGItemExpendable::UpgradeFortressStruct(DWORD dwFortressID, const BYTE* pSpot,
                                             const BYTE* pObj, WORD* pwResult)
{
    if (dwFortressID !=
        GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(
            ((const RefTeleportLinkedEvent*)pSpot)->astrParam[1]))
    {
        *pwResult = 0x18D7;
        return;
    }
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(dwFortressID);
    if (!pFortress)
    {
        *pwResult = 0x18D7;
        return;
    }
    if (pFortress->HasType5StructOfGuild(OwnerPC()->GetGuildID()))
    {
        *pwResult = 0x18E8;
        return;
    }
    DWORD dwSpotID = *(const DWORD*)pSpot;
    CGObj* pStruct = pFortress->FindStruct(dwSpotID);
    if (!pStruct || ((CGObjSiegeStruct*)pStruct)->GetRefEventStructID() != dwSpotID)
    {
        *pwResult = 2;
        return;
    }
    if (pStruct->GetLevel())
    {
        *pwResult = 0x18F1;
        return;
    }
    const BYTE* pEntry = GetSingleton_CGameReferenceData()->FindA34ByName(std::string(pStruct->GetCodeName()));
    if (!pEntry)
    {
        *pwResult = 2;
        return;
    }
    const BYTE* pNext =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(
            ((const RefSiegeStructUpgrade*)pEntry)->UpgradeStructname[0]);
    if (!pObj || !pNext)
    {
        *pwResult = 2;
        return;
    }
    if (pFortress->IsAllianceGuild(OwnerPC()->GetGuildID()))
    {
        *pwResult = 0x18E3;
        return;
    }
    SiegeFortressStruct* pRequest = SiegeFortressStruct::Alloc();
    pRequest->dwFortressID = dwFortressID;
    pRequest->dwOwnerGuildID = OwnerPC()->GetGuildID();
    pRequest->dwRefEventStructID = *(const DWORD*)pSpot;
    pRequest->dwRefObjID = (DWORD)((const RefObjCommon*)pNext)->ID;
    pRequest->nHP = ((const RefObjChar*)pNext)->MaxHP;
    pRequest->wState = 0;
    GM_GetLocalTimestamp(&pRequest->MakeDate);
    pFortress->AddRequest(OwnerPC(), pRequest, 0);
}

void CGItemExpendable::SummonSiegeMonster(WORD* pwResult)
{
    if (!OwnerPC())
    {
        BSAssertFail();
        LogPrintf(0x2000001, "SiegeSummonMonster Scroll Owner is NULL!!. ");
        *pwResult = 5;
        return;
    }
    if (!GObj_Cast(OwnerPC())->IsPC())
    {
        BSAssertFail();
        LogPrintf(0x2000001, "SiegeSummonMonster Scroll Owner is not PC. ");
        *pwResult = 5;
        return;
    }
    *pwResult = 1;
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
    {
        BSAssertFail();
        *pwResult = 2;
        return;
    }
    if (!CheckSiegeAuthority(1, pwResult, pRef))
        return;
    const std::string& strCodeName = pRef->Params[0].Desc;
    if (!strCodeName.size())
    {
        BSAssertFail();
        LogPrintf(0x2000001, "SiegeSummonMonster is NULL");
        *pwResult = 5;
        return;
    }
    if (!Util_StrCmpNoCase(strCodeName.c_str(), "xxx"))
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Abnormal siege summon monster Original code name : xxx");
        *pwResult = 5;
        return;
    }
    const BYTE* pSummon = (const BYTE*)GetSingleton_CGameReferenceData()->GetObjListValue(strCodeName,
                                                                                          GObj_Cast(OwnerPC())->GetLevel());
    if (!pSummon)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Not found RefsummonMonster. Item Owner Level : %d, SiegeSummonMonster Org "
                  "CodeName : %s",
                  GObj_Cast(OwnerPC())->GetLevel(), strCodeName.c_str());
        *pwResult = 5;
        return;
    }
    const BYTE* pMonster =
        (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(
            (DWORD)((const RefSiegeLvlSummonMonsterData*)pSummon)->RefObjID);
    if (!pMonster)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "Not found pRefSiegeSummonMonster. ObjID : %d, SiegeSummonMonster Org "
                  "CodeName : %s",
                  (DWORD)((const RefSiegeLvlSummonMonsterData*)pSummon)->RefObjID,
                      strCodeName.c_str());
        *pwResult = 5;
        return;
    }
    switch (pRef->Params[2].Param)                                  // e_SISFPI_Time
    {
    case 0:
        break;
    case 1:
        if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
        {
            *pwResult = 0x18E2;
            return;
        }
        break;
    case 2:
        if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() == 1)
        {
            *pwResult = 0x18EE;
            return;
        }
        break;
    default:
        BSAssertFail();
        LogPrintf(0x2000001, "Check FreeParam[ (%d)e_SISFPI_Time ] of RefItem", 2);
        *pwResult = 5;
        return;
    }
    GOBJ_POSITION pos;
    switch (pRef->Params[1].Param)                                  // e_SISFPI_Place
    {
    case 0:
        break;
    case 1:
        if (!GetSingleton_CGameWorldMgr()->IsSiegeWorld(
                GObj_Cast(OwnerPC())->GetWorldID(&pos)->wGameWorldID))
        {
            *pwResult = 0x18E1;
            return;
        }
        break;
    case 2:
        if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(
                GObj_Cast(OwnerPC())->GetWorldID(&pos)->wGameWorldID) == 1)
        {
            *pwResult = 0x18F3;
            return;
        }
        break;
    default:
        BSAssertFail();
        LogPrintf(0x2000001, "Check FreeParam[ (%d)e_SISFPI_Place ] of RefItem", 1);
        *pwResult = 5;
        return;
    }
    BYTE byRarity = (BYTE)(((const RefObjCommon*)pMonster)->Rarity & 0xF);
    CGObj* pOwner = GObj_Cast(OwnerPC());
    DWORD dwWorldRegion = WorldRegion(pOwner);
    if (!GetSingleton_CGameWorldMgr()->SpawnMonster((GOBJ_PLACE*)Place(pOwner),
                                                    dwWorldRegion, 0, pMonster, 0, 0, 0.0f, 0.0f,
                                                    byRarity, 0, 0, 0.0f, 1))
    {
        BSAssertFail();
        // The text of the code name for "%s" (the binary passes the std::string object itself,
        // 0x1C bytes by value, and the format reads its first DWORD).
        LogPrintf(0x2000001,
                  "Failed to SpawnNPC. It's Siege Summon Monster. RefObjID : %d, CodeName : %s",
                  (DWORD)((const RefObjCommon*)pMonster)->ID,
                  ((const RefObjCommon*)pMonster)->CodeName128.c_str());
        *pwResult = 5;
        return;
    }
    GetSingleton_CLogBuilder()->LogChar(pRef->ObjName128.c_str(), OwnerPC(), 0xED, 0, 0);
}

// ---------------------------------------------------------------------------------------------
// The items of slot 309 (TypeID3 13)

void CGItemExpendable::UseMiscItem(CMsg* pMsg, WORD* pwResult, int* pnUsed, DWORD_PTR dwArg4)
{
    *pwResult = 2;
    *pnUsed = 1;
    CGObjPC* pPC = OwnerPC();
    CGObj* pOwner = GObj_Cast(pPC);
    if (pOwner->m_pLifeState[0x11] != 1)
    {
        *pwResult = 0x186B;
        return;
    }
    const RefObjItem* pRef;
    WORD wTypeID;
    switch (*GetTID(&wTypeID) >> 11)
    {
    case 1:
    case 2:
    case 3:
    {
        // A skill (buff) of the item: Params[0] is the skill ID.
        *pwResult = 2;
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (!pRef || !pRef->Params[0].Param)
            break;
        int nSkillID = pRef->Params[0].Param;
        const CReferenceData::RefSkillMap& skills =
            GetSingleton_CGameReferenceData()->m_mapSkill;
        CReferenceData::RefSkillMap::const_iterator it = skills.find(nSkillID);
        const RefSkill* pSkill = it == skills.end() ? NULL : it->second;
        if (!pSkill)
            break;
        __int64 nID64 = GetSerial();
        if (!pPC->m_SkillBlock.UseSkill(pSkill, nID64, 0))
            return;
        *pwResult = 1;
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        DWORD dwRefObjID = GetRefObjID();
        BYTE bySlot = pPC->m_Inventory.FindItemSlotFrom(this, 13);
        // The skill ID goes in the item argument of the log.
        pLog->LogItem((CGObjChar*)pPC, NULL, 0x6E, bySlot, 0, dwRefObjID, 0,
                      (CGItem*)(INT_PTR)nSkillID, NULL, 0);
        return;
    }
    case 4:
    {
        *pwResult = 2;
        if (pPC->HasTimedJobOfCategory(TIMED_JOB_PREMIUM))
        {
            *pwResult = 0x1894;
            return;
        }
        if (1.0f != pPC->m_fDropRate)
        {
            *pwResult = 0x1894;
            return;
        }
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        int nParam0 = pRef->Params[0].Param;
        __int64 nID64 = GetSerial();
        if (pPC->RegisterTimedJob(3, pRef->ID, nParam0, 0, 0, 0, 0, 0, nID64, 0) == 1)
            *pwResult = 1;
        return;
    }
    case 5:
    {
        *pwResult = 2;
        if (pPC->HasTimedJobOfCategory(TIMED_JOB_PREMIUM_9))
        {
            *pwResult = 0x1894;
            return;
        }
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        int nParam0 = pRef->Params[0].Param;
        __int64 nID64 = GetSerial();
        if (pPC->RegisterTimedJob(9, pRef->ID, nParam0, 0, 0, 0, 0, 0, nID64, 0) == 1)
            *pwResult = 1;
        return;
    }
    case 6:
    {
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        DWORD dwRecoverRate = pRef ? pRef->Params[1].Param : 0;
        DWORD dwAmount = pRef ? pRef->Params[0].Param : 0;
        DWORD dwExpRate = pRef ? pRef->Params[2].Param : 0;
        *pwResult = UseResurrection(dwAmount, (CGObjChar*)pPC, dwExpRate,
                                                    dwRecoverRate);
        return;
    }
    case 7:
    {
        // The repair of every equipped item of the inventory.
        int nRepaired = 0;
        int nSlots = pPC->m_Inventory.m_nCapacity;
        for (int i = 0; i < nSlots; ++i)
        {
            CGItem* pItem = ((CGObjChar*)pPC)->GetInventoryItem(i);
            if (!pItem || !pItem->IsEquip() || !pItem->CanRepair())
                continue;
            int nDur = ((const CGItemEquip*)pItem)->m_nMaxDurability;
            int nData = static_cast<CInstanceItem*>(pItem->m_pRecord)->Data;
            if (nDur == nData)
                continue;
            if (pPC->OffsetItemDurability(i, nDur - nData) == 1)
            {
                nRepaired += 1;
                pItem->UseRepairCount();
            }
        }
        *pwResult = nRepaired ? 1 : 0x1888;
        return;
    }
    case 8:
    {
        BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
        if ((BYTE)(bySlot - 13) > 0x62)
        {
            *pwResult = 0x1882;
            return;
        }
        CGItem* pItem = ((CGObjChar*)pPC)->GetInventoryItem(bySlot);
        if (!pItem || !pItem->IsEquip() || !pItem->IsArmor())
        {
            *pwResult = 0x1884;
            return;
        }
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        int nMaxDegree = pRef ? pRef->Params[0].Param : 0;
        if (pItem->GetDegree() > nMaxDegree)
        {
            *pwResult = 0x1883;
            return;
        }
        std::string strCodeName(pItem->m_pRecord->m_pRefObj->OrgObjCodeName128);
        if (!strCodeName.size())
        {
            *pwResult = 2;
            return;
        }
        if (pOwner->MutateItemAt(bySlot, (DWORD_PTR)strCodeName.c_str()) == 1)
            *pwResult = 1;
        return;
    }
    case 9:
    {
        DWORD dwRefObjID = pMsg->ReadForwardOnly<DWORD>();
        BYTE byScale = pMsg->ReadForwardOnly<BYTE>();
        *pwResult = DB_Update_CHAR(dwRefObjID, pPC, byScale);
        return;
    }
    case 10:
    case 11:
        *pwResult = 2;
        return;
    case 13:
        *pwResult = 2;
        BSAssertFail();
        return;
    case 14:
        *pwResult = UseDataStreams(NULL, pnUsed);
        return;
    case 15:
    {
        // The data stream item used on the summoned COS of a summoner item.
        BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
        CGItem* pSummoner = NULL;
        DWORD_PTR dwData = FindSummonerItem(bySlot, &pSummoner, pwResult);
        if (*pwResult != 1)
            return;
        CGObj* pCOS = GObj_Cast(((CGObjPC*)pPC->vf375((DWORD)((const CInstanceCOS*)dwData)->ID)));
        if (!pCOS)
        {
            *pwResult = 0x18B8;
            return;
        }
        *pwResult = UseDataStreams((CGObjPC*)pCOS, pnUsed);
        return;
    }
    case 16:
    {
        // The extension of the period of a 3-1-14 item.
        BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
        if ((BYTE)(bySlot - 13) > 0x62)
        {
            *pwResult = 0x1882;
            return;
        }
        CGItem* pItem = ((CGObjChar*)pPC)->GetInventoryItem(bySlot);
        WORD wItemTypeID;
        if (!pItem || !InstanceItem_IsTypeID(*pItem->GetTID(&wItemTypeID), 1, 14))
        {
            *pwResult = 3;
            return;
        }
        CInstanceItem* pRecord = static_cast<CInstanceItem*>(pItem->m_pRecord);
        if (!pRecord->Data)
        {
            *pwResult = 0x18F8;
            return;
        }
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        CTimeSpan span(0, 0, 0, pRef->Params[0].Param);
        CDateTime dtFrom;
        if (pItem->IsAvatarPeriodValid() == 1)
            dtFrom = (__time32_t)pRecord->Data;
        else
            dtFrom = CDateTime(CDateTime::GetCurrent());
        __time32_t tEnd = (dtFrom + span).GetTime();
        pRecord->SetColumn(&InstanceItemData::Data, (int)tEnd);
        int nRemain = (int)(tEnd - CDateTime::GetCurrent().GetTime());
        AQ_AvatarSpecial* pJob = AQ_AvatarSpecial::Alloc();
        if (!pJob->Init(pOwner->GetJID(), pRecord, 1, pItem))
        {
            pJob->ReturnToPool();
            *pwResult = 0x1811;
            return;
        }
        GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 0x99, 0xFF, bySlot, 0, 0,
                                            this, NULL, 0);
        if (!GameDBJob_Post(pJob, 1))
        {
            *pwResult = 0x1811;
            return;
        }
        CMsg* pOut = GObj_Cast(OwnerPC())->AllocMsgForPeer(0x3078);
        BYTE byKind = 2;
        pOut->WriteBytes(&byKind, 1);
        pOut->WriteBytes(&bySlot, 1);
        pOut->WriteBytes(&nRemain, 4);
        GObj_Cast(OwnerPC())->SendMsgToPeer(pOut);
        *pwResult = 1;
        return;
    }
    case 17:
    {
        // The expansion of the inventory (Params[0] slots; Params[1] 0 or 1).
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (!pRef)
            BSAssertFail();
        BYTE byCount = (BYTE)pRef->Params[0].Param;
        int nKind;
        if (!pRef->Params[1].Param)
            nKind = 0;
        else if (pRef->Params[1].Param == 1)
            nKind = 3;
        else
        {
            *pwResult = 3;
            return;
        }
        *pwResult = GObj_Cast(OwnerPC())->ExpandInventory(byCount, nKind);
        return;
    }
    case 19:
    {
        // A service of kind 11 (Params[0] seconds, Params[1] .. [3]): extended or registered.
        pRef = static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        if (!pRef)
        {
            *pwResult = 2;
            return;
        }
        int nID = pRef->ID;
        if (pPC->vf374() &&
            pPC->vf374()->HasOtherOpenMarketTicket(nID) == 1)
        {
            *pwResult = 0x1894;
            return;
        }
        int nSeconds = pRef->Params[0].Param;
        int nParam2 = pRef->Params[2].Param;
        int nParam3 = pRef->Params[3].Param;
        int nParam1 = pRef->Params[1].Param;
        CTimedJob* pEntry = pPC->vf374()->FindByCategory(TIMED_JOB_OPEN_MARKET_TICKET);
        if (pEntry)
        {
            ITimedJobCommonData* pService = pEntry->GetRecord();
            if (!pService)
            {
                *pwResult = 2;
                return;
            }
            pService->SetTimeToKeep(pService->GetTimeToKeep() + nSeconds);
            CMsg* pOut = pOwner->AllocMsgForPeer(0x3531);
            __time32_t tNow = (__time32_t)time(NULL);
            DWORD dwLeft = CTimedJob::GetRemainSeconds(pService->GetTimeToKeep(), (int)tNow);
            DWORD dwValue = (DWORD)pService->GetJobID();
            pOut->WriteBytes(&dwValue, 4);
            pOut->WriteBytes(&dwLeft, 4);
            pOwner->SendMsgToPeer(pOut);
            *pwResult = 1;
        }
        else
        {
            CTimeSpan span(0, 0, 0, nSeconds);
            CDateTime dtNow((__time32_t)time(NULL));
            CDateTime dtEnd = dtNow + span;
            DWORD dwJID = pOwner->GetJID();
            __int64 nID64 = GetSerial();
            if (pPC->RegisterTimedJob(11, pRef->ID, (int)dtEnd.GetTime(), nParam1,
                                            nParam2, nParam3, 0, 0, nID64, (int)dwJID) != 1)
            {
                return;
            }
            *pwResult = 1;
            pEntry = pPC->vf374()->FindByCategory(TIMED_JOB_OPEN_MARKET_TICKET);
        }
        ITimedJobCommonData* pService = pEntry->GetRecord();
        GetSingleton_CLogBuilder()->LogItem((CGObjChar*)pPC, NULL, 0xAA, 0xFF, 0xFF, 0, 0, this,
                                            pService, 0);
        return;
    }
    default:
        BSAssertFail();
        return;
    }
    // TypeID4 1 .. 3 without the reference, Params[0] or the skill.
    BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// The COS items (slots 327 and 328)

void CGItemExpendable::UsePetItem(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    // The third argument of slot 306 is the out pointer of the target ID here.
    DWORD* pdwTarget = (DWORD*)dwArg3;
    WORD wTypeID;
    BYTE byTID3 = (BYTE)((*GetTID(&wTypeID) >> 7) & 0xF);
    BYTE byTID4 = (BYTE)((*GetTID(&wTypeID) >> 11) & 0x1F);
    if (byTID3 == 2)
    {
        if (byTID4 != 7)
        {
            BSAssertFail();
            return;
        }
        // The status potion of a pet of the owner.
        DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
        CGObj* pTarget = GObj_Cast(CGame::FindObjectByID(dwTargetID));
        if (!pTarget || !pTarget->IsCOS() || GObj_Cast((CGObjChar*)pTarget)->IsSilkPet() == 1 ||
            pTarget->IsMercenary() == 1 ||
            (CGObjPC*)((const CGObjCOS*)pTarget)->m_pOwner != OwnerPC())
        {
            *pwResult = 3;
            return;
        }
        int anParams[6] = { 0, 0, 0, 0, 0, 0 };
        GetParams6(anParams);
        ((CGObjChar*)pTarget)->m_AbnormalStatus.CureStatus((const DWORD*)anParams, NULL, NULL, NULL);
        *pdwTarget = dwTargetID;
        *pwResult = 1;
        return;
    }
    if (byTID3 != 1)
    {
        BSAssertFail();
        return;
    }
    switch (byTID4)
    {
    case 4:
    case 5:
    case 7:
    {
        // The HP / MP potion of a pet of the owner (the game ID in the packet).
        int nCoolID = 0;
        if (!OwnerPC()->CheckItemCooldown(&nCoolID, this))
        {
            *pwResult = 0x185B;
            return;
        }
        int nHP = 0;
        int nMP = 0;
        BOOL bOverTime;
        GetPotionAmounts(&nHP, &bOverTime, &nMP);
        if (nHP <= 0 && nMP <= 0)
        {
            *pwResult = 2;
            return;
        }
        if ((WORD)(pMsg->m_wWritePos - pMsg->m_wReadPos) < 4)
        {
            *pwResult = 0x1811;
            return;
        }
        DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
        CGObj* pTarget = GObj_Cast(CGame::FindObjectByID(dwTargetID));
        if (!pTarget || (CGObjPC*)((const CGObjCOS*)pTarget)->m_pOwner != OwnerPC())
        {
            *pwResult = 0x1871;
            return;
        }
        if (pTarget->IsMercenary() == 1)
        {
            *pwResult = 3;
            return;
        }
        if (GObj_Cast((CGObjChar*)pTarget)->IsSilkPet() == 1)
        {
            *pwResult = 3;
            return;
        }
        if (((CGObjChar*)pTarget)->m_AbnormalStatus.m_dwMask & 0x20)
        {
            // In this state the HP potion takes HP; the MP comes back at once.
            pTarget->ConsumeHpMp(nHP, 0, 0x20);
            ((CGObjChar*)pTarget)->Recover(0, nMP, (WORD)0x20);
        }
        else
        {
            ((CGObjChar*)pTarget)->Recover(nHP, nMP, (WORD)0x20);
        }
        OwnerPC()->StartItemCooldown(nCoolID, 1.1f);
        *pdwTarget = pTarget->m_dwGameID;
        *pwResult = 1;
        return;
    }
    case 6:
    {
        // The revival of the dead pet of a summoner item in the inventory.
        if (GObj_Cast(OwnerPC())->IsPC() != 1)
            BSAssertFail();
        BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
        CGStorage* pStorage = &OwnerPC()->m_Inventory;
        if (!pStorage)
            BSAssertFail();
        if (bySlot == 0xFF || bySlot > pStorage->m_nCapacity)
        {
            BSAssertFail();
            *pwResult = 0x1806;
            return;
        }
        CGItem* pItem = pStorage->GetItem(bySlot);
        if (!pItem || !pItem->IsContainerSummonerItem())
        {
            *pwResult = 3;
            return;
        }
        BYTE* pData = (BYTE*)pItem->GetCharData();
        if (!pData)
        {
            *pwResult = 3;
            return;
        }
        CInstanceCOS* pCOS = (CInstanceCOS*)((CharData*)pData)->m_pRecord;
        if (!pCOS || (pCOS->State & 1))
        {
            *pwResult = 3;
            return;
        }
        const RefObjChar* pRefChar = static_cast<const RefObjChar*>(pCOS->m_pRefObj);
        pCOS->SetColumn(&InstanceCOSData::State, (BYTE)(pCOS->State ^ 1));
        pCOS->SetColumn(&InstanceCOSData::HP, pRefChar->MaxHP);
        pCOS->SetColumn(&InstanceCOSData::MP, pRefChar->MaxMP);
        float fHGP = (float)((int)((WORD)pCOS->HGP * 100) / 10000.0);
        if (fHGP < 30.0)
            pCOS->SetColumn(&InstanceCOSData::HGP, (short)3000);
        std::string strName(pCOS->GetName());
        AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
        if (!pJob->Init((DWORD_PTR)pCOS, COS_OP_UPDATE, OwnerPC(), (DWORD_PTR)pItem))
        {
            pJob->ReturnToPool();
            *pwResult = 0x1811;
            return;
        }
        if (!GameDBJob_Post(pJob, 1))
        {
            *pwResult = 0x1811;
            return;
        }
        GetSingleton_CLogBuilder()->LogChar(strName.c_str(), OwnerPC(), 0xD9, 0, 0);
        *pwResult = 1;
        return;
    }
    case 9:
    {
        // The HGP of a summoned pet: Params[0] percent more, up to 100 (10000).
        DWORD dwCOSID = pMsg->ReadForwardOnly<DWORD>();
        if (GObj_Cast(OwnerPC())->IsPC() != 1)
            BSAssertFail();
        CGObj* pCOSObj = GObj_Cast((CGObjChar*)OwnerPC()->m_COSManager.FindCOS(dwCOSID));
        if (!pCOSObj || !pCOSObj->IsGoldPet())
        {
            *pwResult = 3;
            return;
        }
        CInstanceCOS* pCOS = static_cast<CInstanceCOS*>(pCOSObj->m_pRecord);
        float fHGP = (float)((int)((WORD)pCOS->HGP * 100) / 10000.0);
        if (!(fHGP < 99.0f))
        {
            *pwResult = 0x18B3;
            return;
        }
        const RefObjItem* pRef =
            static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
        int nAdd = pRef->Params[0].Param * 10000 / 100;
        if (nAdd < 1 || nAdd >= 10000)
            BSAssertFail();
        DWORD dwOldHGP = (WORD)pCOS->HGP;
        DWORD dwHGP = dwOldHGP + nAdd;
        if (dwHGP < 1)
            dwHGP = 1;
        else if (dwHGP >= 10000)
            dwHGP = 10000;
        pCOS->SetColumn(&InstanceCOSData::HGP, (short)dwHGP);
        // The subject of the job is the old HGP value (the record is not passed).
        AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
        if (!pJob->Init(dwOldHGP, COS_OP_UPDATE_HGP, OwnerPC(), (DWORD_PTR)pCOSObj))
        {
            pJob->ReturnToPool();
            *pwResult = 0x1811;
            return;
        }
        if (!GameDBJob_Post(pJob, 1))
        {
            *pwResult = 0x1811;
            return;
        }
        *pdwTarget = dwCOSID;
        *pwResult = 1;
        return;
    }
    default:
        BSAssertFail();
        return;
    }
}

void CGItemExpendable::ExtendPetRentTime(CMsg* pMsg, WORD* pwResult, int* pnUsed, DWORD_PTR dwArg4)
{
    WORD wTypeID;
    if (((*GetTID(&wTypeID) >> 11) & 0x1F) != 12)
    {
        BSAssertFail();
        return;
    }
    // The rent time of the pet of a summoner item: Params[0] minutes more.
    BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
    CGItem* pSummoner = NULL;
    CInstanceCOS* pCOS = (CInstanceCOS*)FindSummonerItem(bySlot, &pSummoner, pwResult);
    if (*pwResult != 1)
        return;
    const RefObjCommonRow* pRefCOS = pCOS->m_pRefObj;
    if (!pRefCOS)
        BSAssertFail();
    WORD wCOSTypeID = pRefCOS->TypeID;
    if (!RefTypeID_Is(wCOSTypeID, 1, 1, 2, 3, 4))
    {
        *pwResult = 0x18B8;
        return;
    }
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    TIMESTAMP_STRUCT ts = pCOS->RentEndTime;
    CDateTime dtNow = CDateTime::GetCurrent();
    CDateTime dtEnd(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
    if ((dtEnd - dtNow).GetTotalSeconds() <= 0)
        dtEnd = CDateTime(dtNow);
    CDateTime dtNew = dtEnd + CTimeSpan(0, 0, pRef->Params[0].Param, 0);
    ts.year = (SQLSMALLINT)dtNew.GetYear();
    ts.month = (SQLUSMALLINT)dtNew.GetMonth();
    ts.day = (SQLUSMALLINT)dtNew.GetDay();
    ts.hour = (SQLUSMALLINT)dtNew.GetHour();
    ts.minute = (SQLUSMALLINT)dtNew.GetMinute();
    ts.second = (SQLUSMALLINT)dtNew.GetSecond();
    pCOS->SetColumn(&InstanceCOSData::RentEndTime, ts);
    if (!(pCOS->State & 1))
        pCOS->SetColumn(&InstanceCOSData::State, (BYTE)(pCOS->State | 1));
    AQ_COSManipulator* pJob = AQ_COSManipulator::Alloc();
    if (!pJob->Init(pSummoner->m_dwGameID, COS_OP_UPDATE_RENTTIME,
                    OwnerPC(), (DWORD_PTR)pCOS))
    {
        pJob->ReturnToPool();
        *pwResult = 2;
        return;
    }
    if (!GameDBJob_Post(pJob, 1))
    {
        *pwResult = 2;
        return;
    }
    std::string strName("!!Nonamed!!");
    if (pCOS->GetName() && lstrlenA(pCOS->GetName()) > 0)
        strName.assign(pCOS->GetName());
    char szDesc[0x400];
    StringCchPrintfA(szDesc, 0x400, " TargetCOS ID[%d] Name[%s]", pCOS->ID, strName.c_str());
    std::string strLog;
    GM_FormatTimestamp(&strLog, &ts);
    strLog.append(szDesc);
    GetSingleton_CLogBuilder()->LogChar(strLog.c_str(), OwnerPC(), 0xDB, 0, 0);
    *pwResult = 1;
}

// ---------------------------------------------------------------------------------------------
// The siege skill items (slots 329 and 330)

void CGItemExpendable::UseSiegeSkillOnEnemy(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    // A skill (Params[0]) on an enemy of the siege (game ID DWORD).
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    if (GObj_Cast(OwnerPC())->IsPC() != 1)
        BSAssertFail();
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        *pwResult = 0x18E2;
        return;
    }
    CGObj* pTarget = GObj_Cast(CGame::FindObjectByID(dwTargetID));
    if (!pTarget)
    {
        *pwResult = 3;
        return;
    }
    if (pTarget->IsSiegeObjectType2() || pTarget->IsSiegeStruct() || pTarget->IsNPCNPC())
    {
        *pwResult = 0x18ED;
        return;
    }
    if (!g_pRegionManager->CanSee((GOBJ_PLACE*)Place(GObj_Cast(OwnerPC())),
                                  (GOBJ_PLACE*)Place(pTarget), 0))
    {
        *pwResult = 0x18ED;
        return;
    }
    if ((OwnerPC())->IsRiding() == 1)
    {
        *pwResult = 0x183E;
        return;
    }
    CGObjPC* pPC = OwnerPC();
    if (pTarget->IsPC())
    {
        // No skill on the own guild or alliance.
        if (pPC->GetGuildID() &&
            ((CGObjPC*)pTarget)->GetGuildID() == pPC->GetGuildID())
        {
            *pwResult = 0x18EC;
            return;
        }
        if (pPC->GetAllianceID() &&
            pPC->GetAllianceID() == ((CGObjPC*)pTarget)->GetAllianceID())
        {
            *pwResult = 0x18EC;
            return;
        }
    }
    else if (pTarget->IsCOS())
    {
        // The guild or alliance of the pet's owner.
        CGObjPC* pCOSOwner = (CGObjPC*)((const CGObjCOS*)pTarget)->m_pOwner;
        if (pPC->GetGuildID() && pCOSOwner->GetGuildID() == pPC->GetGuildID())
        {
            *pwResult = 0x18EC;
            return;
        }
        if (pPC->GetAllianceID() &&
            pCOSOwner->GetAllianceID() == pPC->GetAllianceID())
        {
            *pwResult = 0x18EC;
            return;
        }
    }
    else if (pTarget->IsSiegeObject())
    {
        // A siege object: the guild of slot 402.
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(
            ((CGObjSiegeObject*)pTarget)->GetOwnerGuildID());
        if (pGuild)
        {
            if (((CGObjSiegeObject*)pTarget)->GetOwnerGuildID() == pPC->GetGuildID())
            {
                *pwResult = 0x18EC;
                return;
            }
            if (pPC->GetAllianceID() &&
                pGuild->GetAllianceIDChecked() == pPC->GetAllianceID())
            {
                *pwResult = 0x18EC;
                return;
            }
        }
    }
    GOBJ_POSITION pos;
    if (!GetSingleton_CGameWorldMgr()->IsSiegeWorld(GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID))
    {
        *pwResult = 0x18E1;
        return;
    }
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    int nSkillID = pRef ? pRef->Params[0].Param : 0;
    if (!OwnerPC()->m_SkillBlock.UseSkillOnTarget((DWORD)nSkillID, dwTargetID))
        return;
    *pwResult = 1;
}

void CGItemExpendable::UseSiegeSkillOnStruct(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    // A skill (Params[0]) on a damaged structure of the own fortress within Range.
    DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
    if (GObj_Cast(OwnerPC())->IsPC() != 1)
        BSAssertFail();
    if (!GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
    {
        *pwResult = 0x18E2;
        return;
    }
    CGObj* pTarget = GObj_Cast(CGame::FindObjectByID(dwTargetID));
    if (!pTarget)
    {
        *pwResult = 3;
        return;
    }
    if (!pTarget->IsSiegeStruct() || (((CGObjSiegeStruct*)pTarget)->GetState() & 1) ||
        pTarget->GetMaxHP() == pTarget->GetCurHP())
    {
        *pwResult = 0x18ED;
        return;
    }
    CGObjPC* pPC = OwnerPC();
    CGObj* pOwner = GObj_Cast(pPC);
    GOBJ_POSITION pos;
    if (!GetSingleton_CGameWorldMgr()->IsSiegeWorld(pOwner->GetWorldID(&pos)->wGameWorldID))
    {
        *pwResult = 0x18E1;
        return;
    }
    DWORD dwFortressID = GetSingleton_CGameWorldMgr()->OnLoginInSiegeWorld(
        pOwner->GetWorldID(&pos)->wGameWorldID);
    CSiegeFortress* pFortress =
        GetSingleton_CSiegeFortressMgr()->FindFortress(dwFortressID);
    if (!pFortress)
    {
        *pwResult = 3;
        return;
    }
    if (pFortress->GetOwnerGuild() &&
        ((CGuildCommon*)pFortress->GetOwnerGuild())->GetID() != pPC->GetGuildID())
    {
        *pwResult = 0x18E5;
        return;
    }
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GetRecord()->m_pRefObj);
    if (!pRef)
    {
        *pwResult = 2;
        return;
    }
    GuildMember* pMember = GObjPC_GetGuild(pPC)->FindMember(pPC->GetCharID());
    if (!pMember)
        BSAssertFail();
    if (!(pMember->GetSiegeAuthority() & *(const BYTE*)&pRef->Params[4].Param))
    {
        *pwResult = 0x18E6;
        return;
    }
    if (!g_pRegionManager->CanSee((GOBJ_PLACE*)Place(pOwner),
                                  (GOBJ_PLACE*)Place(pTarget), 0))
    {
        *pwResult = 0x18ED;
        return;
    }
    const GOBJ_PLACE* pTo = Place(pTarget);
    const GOBJ_PLACE* pFrom = Place(pOwner);
    Vector3 vTo;
    vTo.x = pTo->x;
    vTo.y = pTo->y;
    vTo.z = pTo->z;
    Vector3 vFrom;
    vFrom.x = pFrom->x;
    vFrom.y = pFrom->y;
    vFrom.z = pFrom->z;
    WORD wTargetRegion;
    WORD wOwnerRegion;
    const WORD* pwTargetRegion = pTarget->GetRegionID(&wTargetRegion);
    const WORD* pwOwnerRegion = pOwner->GetRegionID(&wOwnerRegion);
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vFrom, &vTo, pwOwnerRegion, pwTargetRegion);
    float fDistance = vOffset.Length();
    if (!((double)(int)pRef->Range >= fDistance))
    {
        *pwResult = 0x18EA;
        return;
    }
    int nSkillID = pRef->Params[0].Param;
    if (!OwnerPC()->m_SkillBlock.UseSkillOnTarget((DWORD)nSkillID, dwTargetID))
        return;
    *pwResult = 1;
}

CDateTime* CGItemExpendable::GetRentExtension(CGObj* pCOSObj, CGItem* pItem, int* pnMinutes,
                                              CDateTime* pdtEnd)
{
    CDateTime dtNow = CDateTime::GetCurrent();
    CDateTime dtEnd = CGItemExpendable::RentEnd(pCOSObj);
    int nMinutes = (dtEnd - dtNow).GetTotalMinutes();
    int nCount = pItem->GetStockCount() < nMinutes ? pItem->GetStockCount() : nMinutes;
    *pnMinutes = nCount;
    *pdtEnd += CTimeSpan(nCount * 60);
    return pdtEnd;
}

WORD CGItemExpendable::CheckRentTime(CGObj* pCOSObj, CGItem* pItem, const RefObjItem* pRef)
{
    WORD wTypeID;
    if (!GObj_Cast((CGObjChar*)pCOSObj)->IsSilkPet() ||
        !CGItemExpendable::Is3_3_13_15(*pItem->GetTID(&wTypeID)) || !(pRef->Params[5].Param & 2))
    {
        return 3;
    }
    CDateTime dtNow = CDateTime::GetCurrent();
    CDateTime dtEnd = CGItemExpendable::RentEnd(pCOSObj);
    return (WORD)(((dtEnd - dtNow).GetTotalMinutes() <= 2) + 1);
}

WORD CGItemExpendable::CheckDataStreams(CGObj* pTarget)
{
    if (!pTarget)
    {
        pTarget = GObj_Cast(m_pOwner);
        if (!pTarget)
            return 2;
    }
    const RefObjItem* pRef =
        static_cast<const RefObjItem*>(GObj_Cast(this)->m_pRecord->m_pRefObj);
    CGObjPC* pPC = (CGObjPC*)pTarget;
    if (pPC->vf374() &&
        pPC->vf374()->HasJobWithID(TIMED_JOB_COMPOSITE_ITEM, pRef->ID))
    {
        return 0x1894;
    }
    WORD wTypeID;
    const RefObjItemLinkTables::DataStreamMap& streams = pRef->pLinkTables->mapAll;
    for (RefObjItemLinkTables::DataStreamMap::const_iterator it = streams.begin();
         it != streams.end(); ++it)
    {
        sDataStream* pStream = it->second;
        DWORD dwTag = pStream->m_dw04;
        switch (dwTag)
        {
        case 'BCS1':
        {
            // INC_INVENTORY_SIZE (1): the inventory grows by the first value.
            int nKind = pStream->GetStatusKind();
            if (!nKind)
                return 2;
            if (pPC->HasCompositeItemJob(COMPOSITE_WORK_BUFF_CHAR_STATUS, nKind))
                return 0x1894;
            if (pTarget->IsGoldPet())
            {
                if (!CGItemExpendable::Is3_3_13_15(*GetTID(&wTypeID)) ||
                    !(pRef->Params[5].Param & 1))
                    return 3;
            }
            else
            {
                if (!GObj_Cast((CGObjChar*)pTarget)->IsSilkPet())
                {
                    BSAssertFail();
                    return 2;
                }
                WORD wResult = CGItemExpendable::CheckRentTime(pTarget, this, pRef);
                if (wResult != 1)
                    return wResult;
            }
            if (nKind == 1)
            {
                DWORD dwSize = (DWORD)((const CGObjCOS*)pTarget)->m_Inventory.m_nCapacity;
                DWORD dwUsed = (DWORD)((const CGObjCOS*)pTarget)->m_Inventory.m_nSize;
                const std::vector<int>& vecValue =
                    static_cast<const BUF_CHARACTER_STATUS*>(pStream)->m_vecStatus;
                if (dwSize < dwUsed + vecValue.at(0))
                    return 2;
            }
            break;
        }
        case 'PSU1':
        {
            // A skill of the target's level ("%s_%03d" with a value) or of the name.
            const RefSkill* pSkill;
            if (static_cast<PSU*>(pStream)->m_nValue)
            {
                char szName[260];
                if (FAILED(StringCchPrintfA(szName, 0xFF, "%s_%03d", pStream->m_strName.c_str(),
                                            pTarget->GetLevel())))
                {
                    BSAssertFail();
                    return 5;
                }
                pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(std::string(szName));
            }
            else
            {
                pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(pStream->m_strName);
            }
            if (!pSkill)
            {
                BSAssertFail();
                return 2;
            }
            if (pPC->HasTimedJob(TIMED_JOB_SKILL, pSkill->GetID()))
                return 0x1894;
            if (!CTJ_SkillKeeper::CanEngage(pSkill->GetID(), static_cast<CGObjChar*>(pTarget)))
                return 2;
            if (GObj_Cast((CGObjChar*)pTarget)->IsSilkPet())
            {
                WORD wResult = CGItemExpendable::CheckRentTime(pTarget, this, pRef);
                if (wResult != 1)
                    return wResult;
            }
            else
            {
                if (!pTarget->IsGoldPet())
                {
                    BSAssertFail();
                    return 2;
                }
                if (!CGItemExpendable::Is3_3_13_15(*GetTID(&wTypeID)) ||
                    !(pRef->Params[5].Param & 1))
                    return 3;
            }
            break;
        }
        case 'UIL1':
        case 'BFI1':
        {
            const BYTE* pObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
            if (!pObj)
            {
                BSAssertFail();
                return 2;
            }
            if (pPC->HasCompositeItemJob((int)dwTag, ((const RefObjCommon*)pObj)->ID))
                return 0x1894;
            break;
        }
        case 'UIU1':
        {
            const BYTE* pObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
            if (!pObj)
            {
                BSAssertFail();
                return 2;
            }
            WORD wObjTypeID = ((const RefObjCommon*)pObj)->TypeID;
            if (InstanceItem_IsTypeID(wObjTypeID, 3, 13) && (wObjTypeID & 0xF800) == 0x2000 &&
                pPC->HasTimedJobOfCategory(TIMED_JOB_PREMIUM))
            {
                return 0x1894;
            }
            break;
        }
        case 'USU1':
        {
            const RefSkill* pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(pStream->m_strName);
            if (!pSkill)
            {
                BSAssertFail();
                return 2;
            }
            if (pPC->HasTimedJob(TIMED_JOB_SKILL, pSkill->GetID()))
                return 0x1894;
            if (!CTJ_SkillKeeper::CanEngage(pSkill->GetID(), static_cast<CGObjChar*>(pTarget)))
                return 2;
            break;
        }
        case 'UQL1':
            if (!g_pQuestManager)
                BSAssertFail();
            if (!g_pQuestManager->FindQuestByName(pStream->m_strName.c_str()))
            {
                BSAssertFail();
                return 2;
            }
            break;
        case 'USL1':
            break;
        default:
            BSAssertFail();
            break;
        }
    }
    return 1;
}

// sub_49F590
WORD CGItemExpendable::UseDataStreams(CGObjPC* pPC, int* pnMinutes)
{
    CGItem* pItem = this;
    WORD wResult = ((CGItemExpendable*)pItem)->CheckDataStreams(GObj_Cast(pPC));
    if (wResult != 1)
        return wResult;
    if (!pPC)
    {
        pPC = (CGObjPC*)pItem->GetOwner();
        if (!pPC)
            return 2;
    }

    const RefObjItem* pRef = pItem->GetRefItem();
    CDateTime dtBase((__time32_t)time(NULL));
    dtBase += CTimeSpan(pRef->Params[0].Param);

    const RefObjItemLinkTables::DataStreamMap& mapStreams = pRef->pLinkTables->mapAll;
    CDateTime dtEnd;
    for (RefObjItemLinkTables::DataStreamMap::const_iterator it = mapStreams.begin();
         it != mapStreams.end(); ++it)
    {
        const sDataStream* pStream = it->second;
        DWORD dwTag = pStream->m_dw04;
        DWORD dwID = 0;
        switch (dwTag)
        {
        case DATA_STREAM_PSU1:
        {
            const RefSkill* pSkill;
            if (((const PSU*)pStream)->m_nValue)
            {
                // The skill of the level: "<name>_<level>".
                char szName[256];
                const char* pszName = pStream->m_strName.c_str();
                if (StringCchPrintfA(szName, 0xFF, "%s_%03d", pszName,
                                     GObj_Cast(pPC)->GetLevel()))
                {
                    BSAssertFail();
                    return 5;
                }
                std::string strName(szName);
                pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(strName);
            }
            else
            {
                pSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(pStream->m_strName);
            }
            if (!pSkill)
            {
                BSAssertFail();
                return 2;
            }
            dwID = pSkill->GetID();
            dtEnd = (__time32_t)time(NULL);
            if (pItem->IsTimeLimitItem(pRef, 2))
            {
                CGItemExpendable::GetRentExtension(GObj_Cast(pPC), pItem, pnMinutes, &dtEnd);
            }
            else
            {
                if (!pItem->IsTimeLimitItem(pRef, 1))
                {
                    BSAssertFail();
                    return 2;
                }
                dtEnd += CTimeSpan((LONG)pSkill->GetDurationSec());
            }
            if (!pItem->RegisterTimedJob(pPC, 0, pSkill->GetID(), dtEnd.GetTime(),
                                        0, 1, 0, 0, 0))
            {
                BSAssertFail();
                return 2;
            }
            break;
        }
        case DATA_STREAM_USU1:
        {
            const RefSkill* pSkill =
                GetSingleton_CGameReferenceData()->FindSkillByCodeName(pStream->m_strName);
            if (!pSkill)
            {
                BSAssertFail();
                return 2;
            }
            dwID = pSkill->GetID();
            dtEnd = (__time32_t)time(NULL);
            dtEnd += CTimeSpan((LONG)pSkill->GetDurationSec());
            if (!pItem->RegisterTimedJob(pPC, 0, pSkill->GetID(), dtEnd.GetTime(),
                                        0, 1, 0, 0, 0))
            {
                BSAssertFail();
                return 2;
            }
            break;
        }
        case DATA_STREAM_BFI1:
        {
            const RefObjCommon* pObj = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
            if (!pObj)
            {
                BSAssertFail();
                return 2;
            }
            WORD wTypeID = pObj->TypeID;
            dwID = pObj->ID;
            // Only a 3-3-3 object of TypeID4 4 gets a timed job; the notice is sent anyway.
            if (TypeID_Is3_3_3(&wTypeID) && (wTypeID & 0xF800) == 0x2000)
            {
                dtEnd = (__time32_t)time(NULL);
                dtEnd += CTimeSpan(((const BUFF_ITEM*)pStream)->m_nValue);
                if (!pItem->RegisterTimedJob(pPC, 5, pRef->ID, dtEnd.GetTime(),
                                            DATA_STREAM_BFI1, pObj->ID, 0, 0, 0))
                {
                    BSAssertFail();
                    return 2;
                }
            }
            break;
        }
        case DATA_STREAM_BCS1:
        {
            const BUF_CHARACTER_STATUS* pStatus = (const BUF_CHARACTER_STATUS*)pStream;
            BYTE byKind = pStream->GetStatusKind();
            dwID = byKind;
            if (!byKind)
                return 2;
            dtEnd = (__time32_t)time(NULL);
            if (!pItem->IsTimeLimitItem(pRef, 2))
            {
                BSAssertFail();
                return 2;
            }
            CGItemExpendable::GetRentExtension(GObj_Cast(pPC), pItem, pnMinutes, &dtEnd);
            int nValue = pStatus->m_vecStatus.at(0);
            // A failed registration returns 2 without an assert here.
            if (!pItem->RegisterTimedJob(pPC, 5, pRef->ID, dtEnd.GetTime(),
                                        DATA_STREAM_BCS1, byKind, nValue, 0, 0))
            {
                return 2;
            }
            break;
        }
        case DATA_STREAM_UIL1:
        {
            const UsedObjectLimit* pLimit = (const UsedObjectLimit*)pStream;
            const RefObjCommon* pObj = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
            if (!pObj)
            {
                BSAssertFail();
                return 2;
            }
            dwID = pObj->ID;
            // The remaining count: one less for the target P.
            DWORD dwRemain = (WORD)pLimit->m_nValue2;
            if (pLimit->m_nTarget == sDataStream::TARGET_P)
            {
                if ((WORD)dwRemain)
                    dwRemain += 0xFFFF;
                else
                    BSAssertFail();
            }
            dtEnd = (__time32_t)time(NULL);
            dtEnd += CTimeSpan(pLimit->m_nValue1);
            DWORD dwCounts = ((DWORD)(WORD)dwRemain << 16) | (WORD)pLimit->m_nValue2;
            if (!pItem->RegisterTimedJob(pPC, 5, pRef->ID, dtBase.GetTime(),
                                        DATA_STREAM_UIL1, pObj->ID, pLimit->m_nValue1,
                                        dtEnd.GetTime(), dwCounts))
            {
                BSAssertFail();
                return 2;
            }
            break;
        }
        case DATA_STREAM_UQL1:
        {
            const UsedObjectLimit* pLimit = (const UsedObjectLimit*)pStream;
            const char* pszName = pStream->m_strName.c_str();
            const BYTE* pQuest =
                GetSingleton_CQuestManager()->FindQuestByName(pszName);
            if (!pQuest)
            {
                BSAssertFail();
                return 2;
            }
            WORD wCount = (WORD)pLimit->m_nValue2;
            dwID = (DWORD)((const RefQuest*)pQuest)->ID;
            dtEnd = (__time32_t)time(NULL);
            dtEnd += CTimeSpan(pLimit->m_nValue1);
            __time32_t tEnd = dtEnd.GetTime();
            DWORD dwCounts = ((DWORD)wCount << 16) | (WORD)pLimit->m_nValue2;
            if (!pItem->RegisterTimedJob(pPC, 5, pRef->ID, tEnd, DATA_STREAM_UQL1,
                                        (DWORD)((const RefQuest*)pQuest)->ID, pLimit->m_nValue1,
                                            tEnd,
                                        dwCounts))
            {
                BSAssertFail();
                return 2;
            }
            break;
        }
        case DATA_STREAM_UIU1:
        {
            const RefObjItem* pObj = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
            if (!pObj)
            {
                BSAssertFail();
                return 2;
            }
            WORD wTypeID = pObj->TypeID;
            dwID = pObj->ID;
            if (TypeID_Is3_3_13(&wTypeID) && (wTypeID & 0xF800) == 0x2000)
            {
                // Kind 3: Params[0] of the object as the end time.
                if (!pItem->RegisterTimedJob(pPC, 3, pObj->ID, pObj->Params[0].Param, 0, 0,
                                            0, 0, 0))
                {
                    BSAssertFail();
                    return 2;
                }
            }
            else
            {
                if (!TypeID_Is3_3_3_10(&wTypeID))
                    break;
                const RefObjItem* pJobObj = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pStream->m_strName);
                if (!pJobObj)
                {
                    BSAssertFail();
                    return 2;
                }
                int nJobID = pJobObj->Params[1].Param;
                int nValue = pJobObj->Params[2].Param;
                int nSeconds = pJobObj->Params[0].Param;
                dtEnd = (__time32_t)time(NULL);
                dtEnd += CTimeSpan(nSeconds);
                if (((CGObjPC*)pItem->GetOwner())->HasTimedJob(TIMED_JOB_CHAR_PARAM, nJobID))
                    return 6292;
                if (!pItem->RegisterTimedJob(pPC, 10, pJobObj->ID, dtEnd.GetTime(), nJobID,
                                            nValue, 0, 0, 0))
                {
                    BSAssertFail();
                    return 2;
                }
            }
            break;
        }
        default:
            BSAssertFail();
            return 2;
        }

        if (!dwID || !pPC->vf374())
        {
            BSAssertFail();
            return 2;
        }
        switch (dwTag)
        {
        case DATA_STREAM_BCS1:
            pItem->NotifyTimedJob(pPC, 0x79, dwTag, 0, dwID);
            break;
        case DATA_STREAM_PSU1:
        case DATA_STREAM_USU1:
            pItem->NotifyTimedJob(pPC, 0x6E, dwTag, 0, dwID);
            break;
        case DATA_STREAM_UIL1:
        case DATA_STREAM_BFI1:
        case DATA_STREAM_UQL1:
            // The low byte of UsedObjectLimit::m_nValue2 (+0x2C).
            // BUG(GS-473): a BFI1 tag is a BUFF_ITEM of 0x2C bytes; the byte is read past it.
            pItem->NotifyTimedJob(pPC, 0x79, dwTag,
                                  (BYTE)((const UsedObjectLimit*)pStream)->m_nValue2,
                                 dwID);
            break;
        }
    }
    return 1;
}

// sub_49FF20
WORD CGItemExpendable::UseResurrection(DWORD dwAmount, CGObjChar* pPC, DWORD dwExpRate,
                                       DWORD dwRecoverRate)
{
    if (GObj_Cast(pPC)->GetLifeState() != 2)
        return 6279;

    DWORD dwLostExp = (DWORD)abs((int)static_cast<CGObjPC*>(pPC)->m_dwLostExp); // +0x1CE0
    pPC->ReturnToTown(1);
    float fRate = (float)((double)dwExpRate / 100.0);
    if (GObj_Cast(pPC)->m_pLifeState[0x0C] == 2)
        fRate = (float)(fRate * 0.5);
    float fExp = (float)((double)dwLostExp * fRate);
    DWORD dwExp = (DWORD)(int)fExp;
    float fRest = (float)(fExp - (double)dwExp);
    if (fRest > 0.000001f)
        ++dwExp;
    if (dwExp)
        GObj_Cast(pPC)->OffsetExpPoint(0, dwExp, 0, 0, 0, 0);

    int nHP = 0;
    int nMP = 0;
    if (dwAmount)
    {
        nHP = (int)dwAmount;
        nMP = (int)dwAmount;
    }
    else if (dwRecoverRate)
    {
        float fRecover = (float)((double)dwRecoverRate / 100.0);
        nHP = (int)((double)GObj_Cast(pPC)->GetMaxHP() * fRecover);
        nMP = (int)((double)GObj_Cast(pPC)->GetMaxMP() * fRecover);
    }
    pPC->Recover(nHP, nMP, (WORD)8);

    CTrainingCampCommon* pCamp = static_cast<CGObjPC*>(pPC)->m_pTrainingCamp;
    if (pCamp && pCamp->IsMemberLeader((DWORD)GObj_Cast(pPC)->GetID64()) == 1)
        static_cast<CTrainingCamp*>(pCamp)->RefreshLeaderHonorBuffs();
    return 1;
}

// sub_4A00C0
WORD CGItemExpendable::UseReturnScroll(CMsg* pMsg, CGObjPC* pPC, int nParam0, int nParam1)
{
    GOBJ_POSITION pos;
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    if (!pMgr->CanReturnTo(GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID))
        return 6389;
    pMgr = GetSingleton_CGameWorldMgr();
    if (pMgr->Sub5F6C90(*(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos)))
        return 6266;
    if (GObj_Cast(pPC)->QB_IsBlocked(0x20000))
        return 6239;
    if (GObj_Cast(pPC)->GetTeleportState())
        return 6237;
    if (pPC->StateBlock()[0x0C] == 2)
        return 6261;
    if (GObj_Cast(pPC)->IHaveCart())
        return 6238;

    const RefOptionalTeleport* pTeleport = NULL;
    BYTE byKind;
    *pMsg >> byKind;
    WORD wRegionID;
    Vector3 vPos;
    WORD wWorldID;
    switch (byKind)
    {
    case 2:
        if (!((CGObjChar*)pPC)->GetReturnPointA(&wRegionID, &vPos, &wWorldID))
            return 6277;
        break;
    case 3:
        if (!((CGObjChar*)pPC)->GetReturnPointB(&wRegionID, &vPos, &wWorldID))
            return 6278;
        break;
    case 7:
    {
        // An optional teleport of the reference data (+0xA8C) by the DWORD of the packet.
        DWORD dwTeleportID;
        *pMsg >> dwTeleportID;
        pTeleport = GetSingleton_CGameReferenceData()->FindOptionalTeleport(dwTeleportID);
        if (!pTeleport || !**(const WORD* const*)&pTeleport->dwRegion)
        {
            BSAssertFail();
            return 2;
        }
        if (!pTeleport->IsLevelInRange(GObj_Cast(pPC)->GetLevel()))
            return 6397;
        wWorldID = pTeleport->WorldID;
        break;
    }
    default:
        return 2;
    }

    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
    if (!pWorld)                                // a target world this server does not have
        return 2;
    DWORD dwResult = 0;
    if (!pWorld->CanEnter(pPC, &dwResult))
        return (WORD)dwResult;
    if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(wWorldID) == 1)
    {
        if (GObj_Cast(pPC)->GetJobState() != 4)
            return 6377;
        if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() == 1)
            return 6386;
    }

    ((CGObjChar*)pPC)->StopMove(pPC->PrepareWorldEntry(), 1);
    ((CGObjChar*)pPC)->SetTeleportState((DWORD_PTR)pTeleport, (BYTE)((nParam1 == 0) + 1), 3,
                    (float)(DWORD)nParam0, byKind);
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 11, 4, byKind);
    return 1;
}

// sub_4A0380
WORD CGItemExpendable::UseResurrectScroll(CGObjPC* pPC, int nParam0, int nParam1,
                                          const std::string* pDesc2, const std::string* pDesc3)
{
    if (GObj_Cast(pPC)->QB_IsBlocked(0x20000))
        return 6239;
    if (GObj_Cast(pPC)->GetTeleportState())
        return 6237;
    if (pPC->StateBlock()[0x0C] == 2)
        return 6261;
    GOBJ_POSITION pos;
    if (GetSingleton_CSiegeFortressMgr()->IsSiegeRunning() == 1)
    {
        WORD wWorldID = GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID;
        if (GetSingleton_CGameWorldMgr()->IsSiegeWorld(wWorldID) == 1)
            return 6379;
    }
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    if (pMgr->Sub5F6C90(*(const DWORD*)GObj_Cast(pPC)->GetWorldID(&pos)))
        return 6266;

    BYTE byState = (BYTE)((nParam1 == 0) + 1);
    if (Util_StrCmpNoCase(pDesc2->c_str(), "RESURRECT") &&
        Util_StrCmpNoCase(pDesc2->c_str(), "THIEFDEN"))
    {
        return 2;
    }

    DWORD_PTR dwTeleport;
    DWORD dwThiefDen;
    if (!Util_StrCmpNoCase(pDesc2->c_str(), "THIEFDEN"))
    {
        if (GObj_Cast(pPC)->GetJobState() != 2)
            return 6250;
        // The teleport (+0x190) of the reference object named by Params[3].
        const RefObjCommon* pObj = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(*pDesc3);
        if (!pObj || !pObj->pTeleport)
            return 2;
        dwThiefDen = 1;
        dwTeleport = (DWORD_PTR)pObj->pTeleport;
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 11, 2, 0);
    }
    else
    {
        if (GObj_Cast(pPC)->IHaveCart())
            return 6238;
        dwThiefDen = 0;
        dwTeleport = 0;
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 11, 1, 0);
    }
    GObj_Cast(pPC)->SaveCurPosAsLastTelPosition();
    ((CGObjChar*)pPC)->StopMove(pPC->PrepareWorldEntry(), 1);
    ((CGObjChar*)pPC)->SetTeleportState(dwTeleport, byState, 3, (float)(DWORD)nParam0,
                    dwThiefDen);
    return 1;
}

// sub_4A05B0
WORD CGItemExpendable::CheckHwanItem(CGObjChar* pPC)
{
    if (!pPC)
        return 2;
    if (GObj_Cast(pPC)->GetLifeState() == 2)
        return 6281;
    if (GObj_Cast(pPC)->GetBodyMode() == 1)
        return 6350;
    return ((CInstancePC*)GObj_Cast(pPC)->m_pRecord)->RemainHwanCount != 5 ? 1 : 6206;
}

// sub_4A0600
WORD CGItemExpendable::UseHwanItem(CGObjChar* pPC, BYTE byValue)
{
    WORD wResult = CGItemExpendable::CheckHwanItem(pPC);
    if (wResult == 1)
    {
        pPC->StopMove(((CGObjPC*)pPC)->PrepareWorldEntry(), 1);
        static_cast<CGObjPC*>(pPC)->AddHwanCount(byValue, 0);
    }
    return wResult;
}

// sub_4A0650
void CGItemExpendable::UseTimedJobItem(CGItem* pItem, WORD* pwResult)
{
    *pwResult = 2;
    const RefObjItem* pRef = pItem->GetRefItem();
    int nSeconds = pRef->Params[0].Param;
    int nJobID = pRef->Params[1].Param;
    int nValue = pRef->Params[2].Param;
    CDateTime dtEnd((__time32_t)time(NULL));
    dtEnd += CTimeSpan(nSeconds);

    CGObjPC* pOwner = (CGObjPC*)pItem->GetOwner();
    if (pOwner->vf374() &&
        pOwner->vf374()->HasCharParamJob(nJobID))
    {
        *pwResult = 6292;
        return;
    }
    __int64 nItemID = pItem->GetSerial();
    if (pOwner->RegisterTimedJob(10, pRef->ID, dtEnd.GetTime(), nJobID, nValue, 0, 0, 0,
                                nItemID, 0) == 1)
    {
        *pwResult = 1;
    }
}

// sub_4A0780
void CGItemExpendable::RegisterCollectionBook(CGObjChar* pPC, CGItem* pItem, WORD* pwResult)
{
    if (!pPC || !GObj_Cast(pPC)->IsPC())
    {
        *pwResult = 6206;
        return;
    }
    if (GObj_Cast(pPC)->IsRegisteredCollectionBook_Item2(
            (DWORD_PTR)GObj_Cast(pItem)->GetCodeName()) == 1)
    {
        *pwResult = 6168;
        return;
    }
    if (!static_cast<CGObjPC*>(pPC)->RegisterCollectionBookItem(GObj_Cast(pItem)->GetCodeName()))
    {
        *pwResult = 2;
        return;
    }
    *pwResult = 1;

    std::string strCodeName(GObj_Cast(pItem)->GetCodeName());
    const BYTE* pQuest =
        GetSingleton_CGameReferenceData()->FindQuestByName(strCodeName);
    if (pQuest)
    {
        GetSingleton_CLogBuilder()->LogChar(GObj_Cast(pItem)->GetCodeName(), (CGObjPC*)pPC, 243,
                                            ((const RefCollectionBookItem*)pQuest)->ThemeID,
                                            ((const RefCollectionBookItem*)pQuest)->SlotIndex);
    }
}

// sub_4A08E0
void __stdcall CGItemExpendable::EnterInstanceWorld(CGItem* pItem, CGObjChar* pPC, WORD* pwResult)
{
    if (!pPC || !GObj_Cast(pPC)->IsPC())
    {
        *pwResult = 6206;
        return;
    }
    const CRegion* pRegion = GObj_Cast(pPC)->m_pRegion;
    if (pRegion && pRegion->m_pRef->IsBattleField == 1)
    {
        *pwResult = 6219;
        return;
    }

    const RefObjItem* pRef = pItem->GetRefItem();
    const BYTE* pWorld =
        (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName(pRef->Params[1].Desc);
    if (!pWorld || !pRef)
    {
        *pwResult = 6206;
        return;
    }
    BYTE byMaxLevel = (BYTE)pRef->Params[3].Param;
    BYTE byMinLevel = (BYTE)pRef->Params[2].Param;
    if (byMinLevel > GObj_Cast(pPC)->GetLevel() || GObj_Cast(pPC)->GetLevel() > byMaxLevel)
    {
        *pwResult = 6225;
        return;
    }
    if ((BYTE)pRef->Params[5].Param == 7)
    {
        const BYTE* pParty = static_cast<CGObjPC*>(pPC)->GetParty();
        if (!pParty || GObj_Cast(pPC)->GetJID() != ((const CParty*)pParty)->m_dwMasterJID)
        {
            *pwResult = 6223;
            return;
        }
    }

    sGameWorldCreateParam param;
    param.m_dw0 = GObj_Cast(pPC)->GetJID();
    param.m_b4 = 9;
    param.m_dw8 = pRef->ID;
    param.m_b12 = 5;
    param.m_b13 = 0;
    param.m_dwDuration = (DWORD)((const RefGameWorld*)pWorld)->WorldDurationTime;
    param.m_dwEmptyRemainTime = (DWORD)((const RefGameWorld*)pWorld)->WorldEmptyRemainTime;
    param.m_b24 = 0;
    DWORD dwKey = GameWorld_MakeKey(*(const DWORD*)pWorld, 1);
    WORD wResult = GetSingleton_CGameWorldMgr()->CreateInstanceWorld(pPC, &dwKey,
                                                                     &param);
    if (wResult == 1)
    {
        *pwResult = 1;
    }
    else
    {
        *pwResult = 6206;
        if (wResult == 7)
            *pwResult = 6226;
    }
}

// sub_4A1D30
const BYTE* CReferenceData::FindQuestByName(const std::string& strName)
{
    return MapFindValue(reinterpret_cast<RefByNameMap&>(m_mapCollectionBookItem), strName);
}

// sub_4A1F00
const RefOptionalTeleport* CReferenceData::FindOptionalTeleport(DWORD dwID)
{
    return reinterpret_cast<const RefOptionalTeleport*>(
        MapFindValue(reinterpret_cast<RefByIDMap&>(m_mapOptionalTeleport), dwID));
}

// sub_4A1ED0
BOOL RefOptionalTeleport::IsLevelInRange(BYTE byLevel) const
{
    WORD wMin = LevelMin;
    if (wMin)
    {
        WORD wMax = LevelMax;
        if (wMax && (byLevel < wMin || byLevel > wMax))
            return FALSE;
    }
    return TRUE;
}

// sub_4A2030
const BYTE* CReferenceData::FindA34ByName(const std::string& strName)
{
    RefVector& vec = reinterpret_cast<RefVector&>(m_vecSiegeStructUpgrade);
    for (RefVector::iterator it = vec.begin(); it != vec.end(); ++it)
    {
        const BYTE* pEntry = *it;
        if (IsSameString(((const RefSiegeStructUpgrade*)pEntry)->Structname.c_str(),
                         strName.c_str(), 0x10001))
            return pEntry;
    }
    return NULL;
}

// sub_4A21E0
DWORD CReferenceData::FindFortressIDOfWorld(const std::string& strWorldCodeName)
{
    const BYTE* pWorld = (const BYTE*)FindGameWorldByCodeName(strWorldCodeName);
    if (!pWorld)
        return 0;
    std::string strFortress("");
    if (!GetParamString("REF_SIEGE_FORTRESS", ((const RefGameWorld*)pWorld)->ConfigGroupCodeName128,
                        strFortress))
    {
        return 0;
    }
    RefVector& vec = reinterpret_cast<RefVector&>(m_vecSiegeFortress);
    for (RefVector::iterator it = vec.begin(); it != vec.end(); ++it)
    {
        const BYTE* pFortress = *it;
        if (IsSameString(((const RefSiegeFortress*)pFortress)->CodeName128.c_str(),
                         strFortress.c_str(), 0x10001))
            return (DWORD)((const RefSiegeFortress*)pFortress)->FortressID;
    }
    return 0;
}

// sub_4A23D0 / sub_4A2490: the "STRING" value pszName of the config group strGroup (the group is
// the key of the multimap, the name is compared with the row's ValueCodeName128).
BOOL CReferenceData::GetParamString(const char* pszName, const std::string& strGroup,
                                    std::string& strOut)
{
    std::string strName(pszName, strlen(pszName));
    RefParamMap& params = reinterpret_cast<RefParamMap&>(m_mapGameWorldConfig);
    RefParamMap::iterator itEnd = params.upper_bound(strGroup);
    for (RefParamMap::iterator it = params.lower_bound(strGroup); it != itEnd; ++it)
    {
        const BYTE* pParam = it->second;
        if (IsSameString(((const RefGameWorldConfig*)pParam)->ValueCodeName128.c_str(),
                         strName.c_str(), 0) &&
            IsSameString(((const RefGameWorldConfig*)pParam)->Type.c_str(), "STRING", 0))
        {
            strOut.assign(((const RefGameWorldConfig*)pParam)->Value, 0, std::string::npos);
            return TRUE;
        }
    }
    return FALSE;
}

// sub_4A25C0
DWORD_PTR CReferenceData::GetObjListValue(const std::string& strCodeName, BYTE byIndex)
{
    if (!strCodeName.size() || (BYTE)(byIndex - 1) > 0x6D)
        return 0;
    const BYTE* pObj = FindObjByCodeName(strCodeName);
    if (!pObj)
        return 0;
    RefListByIDMap& lists = reinterpret_cast<RefListByIDMap&>(m_mapSiegeLvlSummonMonster);
    RefListByIDMap::iterator it = lists.find(((const RefObjCommon*)pObj)->OrgObjID);
    if (it == lists.end() || !it->second)
        return 0;
    return it->second->at(byIndex - 1);
}

// sub_4A2B00
BOOL CReferenceData::HasA0CValue(DWORD dwValue, DWORD dwKey)
{
    RefByIDMultiMap& entries = reinterpret_cast<RefByIDMultiMap&>(m_mmapSiegeFortressGuard);
    std::pair<RefByIDMultiMap::iterator, RefByIDMultiMap::iterator> range =
        entries.equal_range(dwKey);
    for (RefByIDMultiMap::iterator it = range.first; it != range.second; ++it)
    {
        if ((DWORD)((const RefSiegeFortressGuardData*)it->second)->GuardRefObjID == dwValue)
            return TRUE;
    }
    return FALSE;
}

// sub_4A2CE0
DWORD_PTR RefValueListMap_Get(const std::string& strKey, RefValueListMap* pMap, BYTE byIndex)
{
    RefValueListMap::iterator it = pMap->find(strKey);
    if (it == pMap->end())
        return 0;
    std::vector<DWORD_PTR>* pList = it->second;
    // BUG(GS-471): the size is checked against byIndex, the entry read is byIndex - 1: the last
    // entry is never returned and byIndex 0 throws out_of_range.
    if (pList->size() <= byIndex)
        return 0;
    return pList->at(byIndex - 1);
}
