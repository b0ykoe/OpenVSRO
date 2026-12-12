#include "SR_GameServer/GObjPCTokenMap.h"

#include "BSLib/BSDebug.h"
#include "BSLib/Util/DateTimeUtil.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_ShardManager/PackedDateTime.h"      // PackedDateTime_GetLocal (copy below)

#include "BSLib/StdextHash.h"
#include <string>
#include <vector>
#include "BSNet/Msg.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/OpenMarketAgent.h"          // CTimedJobManager
#include "SR_GameServer/GObjPC_COSManager.h"
#include <math.h>
#include <new>
#include <strsafe.h>
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Formulae.h"
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemCOSSummoner.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjCOS_Mercenary.h"
#include "SR_GameServer/GObjPC_Calls.h"       // CGObjPC::MountCOS / CGObjPC::DismountCOS
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/BuyBackItem.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/GObjChar.h"

namespace
{

// The gold limits of an operation: 0x0A and 0x18 / the others (as in STORAGE_UPDATE::Read).
const __int64 STORAGE_MSG_GOLD_LIMIT_SMALL = 100000000;

const __int64 STORAGE_MSG_GOLD_LIMIT = 1000000000;

// The answer form of the operations that have one.
const int STORAGE_MSG_MODE_ANSWER = 1;

// The moved stacks of an operation (0x00, 0x23 / 0x24 answers): their count, then per stack
// the operation of the update and the slots and the count of the stack.
void WriteSubStacks(CMsg* pMsg, const STORAGE_UPDATE* pUpdate)
{
    BYTE byCount = (BYTE)pUpdate->m_vecSub.size();
    *pMsg << byCount;
    for (size_t i = 0; i < pUpdate->m_vecSub.size(); ++i)
    {
        const STORAGE_UPDATE& sub = pUpdate->m_vecSub.at(i);
        *pMsg << pUpdate->m_byOperation;
        *pMsg << sub.m_bySrcSlot;
        *pMsg << sub.m_bySlot;
        *pMsg << sub.m_wCount;
    }
}

}  // namespace

void STORAGE_UPDATE::Write(CMsg* pMsg, int nMode)
{
    *pMsg << m_byOperation;

    // RefPrice::SetCost of currency 0 inlined: the clamped gold amount (+0x90) is set again; a
    // second silk price is asserted and nothing is set.
    __int64 nLimit = (m_byOperation == 0x0A || m_byOperation == 0x18)
                   ? STORAGE_MSG_GOLD_LIMIT_SMALL : STORAGE_MSG_GOLD_LIMIT;
    __int64 nGold = m_List.anValue[0];
    if (nGold < 0)
        nGold = 0;
    else if (nGold >= nLimit)
        nGold = nLimit;
    if (RefPrice::GetCurrencyTypeTable()[0] == 3 &&
        ((const RefPrice*)&m_List)->GetSilkCost())
    {
        BSAssertFail();
    }
    else
    {
        m_List.nCount |= 1;
        m_List.anValue[0] = nGold;
    }

    BYTE byOperation = m_byOperation;
    switch (byOperation)
    {
    case 0x00:
    case 0x10:
        if (byOperation == 0x10)
            *pMsg << m_dw30;
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        *pMsg << m_wCount;
        if (nMode == STORAGE_MSG_MODE_ANSWER && m_byOperation == 0x00)
            WriteSubStacks(pMsg, this);
        break;

    case 0x01:
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        *pMsg << m_wCount;
        if (nMode != STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_dw0C;
        break;

    case 0x02:
    case 0x03:
    case 0x1E:
    case 0x1F:
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        if (nMode != STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_dw0C;
        break;

    case 0x04:
        *pMsg << m_bySrcSlot;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_bySlot;
        break;

    case 0x05:
        *pMsg << m_bySrcSlot;
        break;

    case 0x06:
    case 0x11:
    case 0x1C:
        if (byOperation == 0x11)
            *pMsg << m_dw30;
        else if (byOperation == 0x1C)
            *pMsg << m_dwOwnerID;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_bySlot;
        else
            *pMsg << m_dw0C;
        break;

    case 0x07:
    case 0x12:
    case 0x17:
        if (byOperation == 0x12)
            *pMsg << m_dw30;
        if (m_byOperation == 0x17)
            *pMsg << m_dw118;
        *pMsg << m_bySrcSlot;
        break;

    case 0x08:
    case 0x13:
    case 0x2B:
        if (byOperation == 0x13)
            *pMsg << m_dw30;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
        {
            // The slots of the bought stacks, then (0x2B) the moved stacks.
            BYTE bySlots = (BYTE)m_vec64.size();
            *pMsg << m_by02;
            *pMsg << m_bySrcSlot;
            *pMsg << bySlots;
            for (int i = 0; i < bySlots; ++i)
                *pMsg << m_vec64.at(i);
            *pMsg << m_wCount;
            if (m_byOperation == 0x2B)
            {
                BYTE byCount = (BYTE)m_vecSub.size();
                *pMsg << byCount;
                for (int i = 0; i < byCount; ++i)
                {
                    *pMsg << m_vecSub.at(i).m_bySrcSlot;
                    *pMsg << m_vecSub.at(i).m_wCount;
                }
            }
        }
        else
        {
            *pMsg << m_by02;
            *pMsg << m_bySrcSlot;
            *pMsg << m_wCount;
            *pMsg << m_dw0C;
        }
        break;

    case 0x09:
    case 0x14:
        if (byOperation == 0x14)
            *pMsg << m_dw30;
        *pMsg << m_bySrcSlot;
        *pMsg << m_wCount;
        *pMsg << m_dw0C;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_byIndex;
        break;

    case 0x0A:
        if (m_List.anValue[0] >= 0xFFFFFFFFi64)
            BSAssertFail();
        *pMsg << m_List.anValue[0];
        break;

    case 0x0B:
    case 0x0C:
    case 0x0D:
    case 0x20:
    case 0x21:
        if (m_List.anValue[0] == 0x7FFFFFFFFFFFFFFFi64)
            BSAssertFail();
        *pMsg << m_List.anValue[0];
        break;

    case 0x0E:
    case 0x15:
        *pMsg << m_bySlot;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_by08;
        break;

    case 0x0F:
    case 0x16:
        *pMsg << m_bySrcSlot;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_by08;
        break;

    case 0x18:
        if (nMode != STORAGE_MSG_MODE_ANSWER)
        {
            if (m_List.anValue[4] >= 0xFFFFFFFFi64)
                BSAssertFail();
            *pMsg << m_w12;
            *pMsg << m_by14;
            *pMsg << m_by02;
            *pMsg << m_bySrcSlot;
            *pMsg << m_str11C;
            *pMsg << m_wCount;
            *pMsg << m_List.anValue[4];
            *pMsg << m_dw0C;
        }
        else
        {
            BYTE bySlots = (BYTE)m_vec64.size();
            *pMsg << m_w12;
            *pMsg << m_by14;
            *pMsg << m_by02;
            *pMsg << m_bySrcSlot;
            *pMsg << bySlots;
            for (std::vector<BYTE>::const_iterator it = m_vec64.begin();
                 it != m_vec64.end(); ++it)
            {
                BYTE bySlot = *it;
                *pMsg << bySlot;
            }
            *pMsg << m_wCount;
        }
        break;

    case 0x1A:
    case 0x1B:
        *pMsg << m_dw0C;
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        break;

    case 0x1D:
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        *pMsg << m_wCount;
        if (nMode != STORAGE_MSG_MODE_ANSWER)
            *pMsg << m_dw0C;
        break;

    case 0x22:
        if (nMode == STORAGE_MSG_MODE_ANSWER)
        {
            *pMsg << m_bySlot;
            *pMsg << m_byIndex;
            *pMsg << m_wCount;
        }
        break;

    case 0x23:
    case 0x24:
        *pMsg << m_bySrcSlot;
        if (nMode == STORAGE_MSG_MODE_ANSWER)
        {
            *pMsg << m_bySlot;
            *pMsg << m_wCount;
            WriteSubStacks(pMsg, this);
        }
        else
        {
            *pMsg << m_bySlot;
        }
        break;

    case 0x27:
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        *pMsg << m_wCount;
        break;

    case 0x28:
        pMsg->WriteDword(m_adwParam[3]);
        *pMsg << m_bySrcSlot;
        *pMsg << m_bySlot;
        *pMsg << m_wCount;
        break;

    case 0x29:
        if (nMode == STORAGE_MSG_MODE_ANSWER)
        {
            BYTE byValue = (BYTE)m_adwParam[2];
            *pMsg << byValue;
            pMsg->WriteDword(m_adwParam[3]);
            *pMsg << m_wCount;
        }
        break;

    case 0x2A:
        *pMsg << m_bySlot;
        break;

    default:
        BSAssertFail();
        break;
    }
}

BOOL TypeID_Is4_1_1_1(const WORD* pwTypeID)
{
    WORD w = *pwTypeID;
    return !(w & 2) && (w & 0x1C) == 0x10 && (w & 0x60) == 0x20 && (w & 0x780) == 0x80 &&
           (w & 0xF800) == 0x800;
}

DWORD* SystemTime_Pack(const SYSTEMTIME* pTime, DWORD* pdwOut)
{
    DWORD dw = ((DWORD)pTime->wSecond << 6) | (pTime->wMinute & 0x3F);
    dw = (dw << 5) | (pTime->wHour & 0x1F);
    dw = (dw << 5) | (pTime->wDay & 0x1F);
    dw = (dw << 4) | (pTime->wMonth & 0x0F);
    dw = (dw << 6) | ((pTime->wYear - 16) & 0x3F);
    *pdwOut = dw;
    return pdwOut;
}

void* DwordPtrMap_Find(DwordPtrMap* pMap, DWORD dwKey)
{
    DwordPtrMap::iterator it = pMap->find(dwKey);
    if (it == pMap->end())
        return NULL;
    return it->second;
}

void ITEM_OPTION_BLOCK::Reset()
{
    dwFlags |= 0xF;
    byOptLevel = 0;
    nVariance = 0;
    dwData = 0;
    byMagParamNum = 0;
    for (int i = 0; i < 12; ++i)
    {
        dwFlags |= 2;
        anMagParam[i] = 0;
    }
    dwFlags = 0;
}

void CInstanceItem::CopyColumns(const CInstanceItem* pSrc)
{
    m_pRefObj = pSrc->m_pRefObj;
    SetColumn(&InstanceItemData::ID64, pSrc->ID64);
    SetColumn(&InstanceItemData::RefItemID, pSrc->RefItemID);
    SetColumn(&InstanceItemData::OptLevel, pSrc->OptLevel);
    SetColumn(&InstanceItemData::Variance, pSrc->Variance);
    SetColumn(&InstanceItemData::Data, pSrc->Data);
    // sub_42FC40
    SetColumn(&InstanceItemData::CreaterName, std::string(pSrc->CreaterName));
    SetColumn(&InstanceItemData::MagParamNum, pSrc->MagParamNum);
    if (pSrc->MagParamNum)
    {
        unsigned int i = 0;
        do
        {
            SetMagParam(i, pSrc->MagParam[i]);
            ++i;
        } while (i < pSrc->MagParamNum);
    }
    SetColumn(&InstanceItemData::Serial64, pSrc->Serial64);
}

DWORD CReferenceData::FindQuestID(const std::string* pstrCodeName)
{
    CReferenceData::RefQuestMap& map = m_mapQuest;
    for (CReferenceData::RefQuestMap::iterator it = map.begin(); it != map.end(); ++it)
    {
        const RefQuest* pQuest = it->second;
        if (pQuest->CodeName == *pstrCodeName)
            return pQuest->ID;
    }
    return 0;
}

LONG Timestamp_GetSpanToNow(int nUnit, const TIMESTAMP_STRUCT* pFrom)
{
    TIMESTAMP_STRUCT now;
    GM_GetLocalTimestamp(&now);
    return Timestamp_GetSpan(pFrom, nUnit, &now);
}

void CInstancePC::SetPosition(const Vector3* pPos)
{
    SetColumn(&InstancePCData::PosX, pPos->x);
    SetColumn(&InstancePCData::PosY, pPos->y);
    SetColumn(&InstancePCData::PosZ, pPos->z);
}

// sub_4F9A30
void CPublisher::AddObserver(CObserver* pObserver)
{
    if (m_setObservers.find(pObserver) == m_setObservers.end())
    {
        pObserver->m_pPublisher = this;
        m_setObservers.insert(pObserver);                           // sub_4FDD00
    }
}

// sub_4F9A90
void CGObjRelation::Observe(CGObjChar* pTarget, DWORD dwMask, int nRange)
{
    m_dwMask = dwMask;
    m_nRange = nRange;
    if (m_pOwner && m_pOwner != pTarget->m_RelationMgr.m_pOwner)
    {
        Detach(0);
        pTarget->m_RelationMgr.m_Publisher.AddObserver(this);
    }
}

CChunkAllocatorST<COSData> COSData::s_Pool(NULL, 0, 500, "COSData");

CChunkAllocatorST<CharData> CGObjPC_COSManager::s_CharDataPool(NULL, 0, 500,
                                                               "COSManager::CharData");

// ---------------------------------------------------------------------------------------------
// COSData

void COSData::Delete()
{
    if (m_bInUse)
    {
        m_bInUse = 0;
        m_dwItemID = 0;
        m_pCOS = NULL;
        s_Pool.Free(this);
        return;
    }
    LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]", "COSData");
    BSAssertFail();
}

COSData* COSData::New()
{
    COSData* pData = s_Pool.Alloc();
    pData->m_bInUse = 1;
    return pData;
}

void COSData::Destroy(COSData** ppData)
{
    COSData* pData = *ppData;
    if (!pData)
        return;
    if (pData->m_bInUse)
    {
        pData->m_bInUse = 0;
        (*ppData)->m_dwItemID = 0;
        (*ppData)->m_pCOS = NULL;
        s_Pool.Free(*ppData);
    }
    *ppData = NULL;
}

// The game server's copy of PackedDateTime_GetLocal (SR_ShardManager/PackedDateTime.h; the
// shard manager's is 0x43F8C0): sub_4F9320 lies in this range (0x4F3DD0 .. 0x4F9B50) with the
// same arithmetic (GetLocalTime; year - 16, month, day, hour, minute, second; retn 4).
void PackedDateTime_GetLocal(DWORD* pdwOut)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    *pdwOut = ((BYTE)st.wYear - 16) & 0x3F
            | (((st.wMonth & 0xF)
                | (16 * ((st.wDay & 0x1F)
                         | (32 * ((st.wHour & 0x1F)
                                  | (32 * ((st.wSecond << 6) | (st.wMinute & 0x3F)))))))) << 6);
}
