#include "SR_GameServer/GObjCOS_Pet.h"

#include <string.h>

#include <list>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GStorageOP.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/Transaction.h"

#include <map>
#include <strsafe.h>
#include "BSNet/NetEngineLog.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/Party.h"
#include "BSLib/Util/TimeSpan.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "ServerCommon/RefDataShop.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "NavMesh_new/RegionID.h"

namespace
{

// The pick-up answer 0xB0C5 (result 2, command 8): the error, the pet and the item.
void SendPickError(CGObjChar* pTo, WORD wError, DWORD dwPetID, DWORD dwItemID)
{
    CMsg* pMsg = pTo->AllocMsgForPeer(0xB0C5);
    BYTE byResult = 2;
    BYTE byCommand = 8;
    *pMsg << byResult;
    *pMsg << byCommand;
    *pMsg << wError;
    *pMsg << dwPetID;
    *pMsg << dwItemID;
    pTo->SendMsgToPeer(pMsg);
}

const char s_szGObjCOSPetFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjCOS_Pet.cpp";

// The HGP of a pet in percent (10000 is full), as a float.
inline float COS_GetHGPPercent(WORD wHGP)
{
    return (float)((int)(wHGP * 100) / 10000.0);
}

// The level data: Exp_C (+8) and GUST_Mob_Exp (+0x1C) of RefLevelData.
inline __int64 LevelData_GetExp(const BYTE* pLevelData)
{
    return ((const RefLevelData*)pLevelData)->Exp_C;
}

inline int LevelData_GetGustMobExp(const BYTE* pLevelData)
{
    return ((const RefLevelData*)pLevelData)->GUST_Mob_Exp;
}

// The share of the experience of one attacker or party (the mapped part of the 0x2C-byte node
// of sub_4C4C60 / sub_4C4CE0; the key is pKey).
struct COS_EXP_SHARE
{
    BYTE            bParty;         // +00 pKey is a party
    void*           pKey;           // +04 the party or the character
    DWORD           dwDamage;       // +08 the sum of the damage
    DWORD           dw0C;           // +0C copied from a local the original never sets
    CGObjChar*      pTop;           // +10 the attacker with the most damage of the share
    DWORD           dwTopDamage;    // +14
};

typedef std::map<DWORD_PTR, COS_EXP_SHARE> COSExpShareMap;

// 0x30C9 kind 3 to the owner: the experience the pet got and its source.
void SendExpChange(CGObjCOS_GoldPet* pPet, __int64 nExp, DWORD dwSource)
{
    CGObjChar* pOwner = pPet->m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0x30C9);
    BYTE byKind = 3;
    *pMsg << pPet->m_dwGameID;
    *pMsg << byKind;
    *pMsg << nExp;
    *pMsg << dwSource;
    pPet->m_pOwner->SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// The storage operation request (sub_4D8BF0)


// The fields a storage operation request carries after the operation byte, in read order.
enum STORAGE_REQUEST_FIELD
{
    SRF_END,
    SRF_BY02,       // BYTE  +02 m_by02
    SRF_BY03,       // BYTE  +03 m_bySrcSlot
    SRF_BY04,       // BYTE  +04 m_bySlot
    SRF_W06,        // WORD  +06 m_wCount
    SRF_DW0C,       // DWORD +0C m_dw0C
    SRF_DW30,       // DWORD +30 m_dw30
    SRF_DW34,       // DWORD +34 m_dwOwnerID
    SRF_DW44,       // DWORD +44 m_adwParam[3]
    SRF_DW118,      // DWORD +118 m_dw118
    SRF_GOLD,       // __int64: the gold price (currency 0)
    SRF_SHOP,       // operation 0x18: WORD +12, BYTE +14, +02, +03, the string +11C, WORD +06,
                    // __int64 (the price of currency 4), DWORD +0C
    SRF_INVALID     // BSAssertFail (cases 25, 37, 38 and every operation above 43)
};

const int STORAGE_REQUEST_OPERATION_COUNT = 44;

const int STORAGE_REQUEST_MAX_FIELDS = 6;

// The switch of sub_4D8BF0 (44 cases, byte_4D9000 / jpt_4D8C36) as a table, one row per
// operation; the shared tails of the asm give each row the read order below.
const BYTE s_abyStorageRequestFields[STORAGE_REQUEST_OPERATION_COUNT]
                                    [STORAGE_REQUEST_MAX_FIELDS] =
{
    { SRF_BY03, SRF_BY04, SRF_W06, SRF_END },                       // 0x00
    { SRF_BY03, SRF_BY04, SRF_W06, SRF_DW0C, SRF_END },             // 0x01
    { SRF_BY03, SRF_BY04, SRF_DW0C, SRF_END },                      // 0x02
    { SRF_BY03, SRF_BY04, SRF_DW0C, SRF_END },                      // 0x03
    { SRF_BY03, SRF_END },                                          // 0x04
    { SRF_BY03, SRF_END },                                          // 0x05
    { SRF_DW0C, SRF_END },                                          // 0x06
    { SRF_BY03, SRF_END },                                          // 0x07
    { SRF_BY02, SRF_BY03, SRF_W06, SRF_DW0C, SRF_END },             // 0x08
    { SRF_BY03, SRF_W06, SRF_DW0C, SRF_END },                       // 0x09
    { SRF_GOLD, SRF_END },                                          // 0x0A
    { SRF_GOLD, SRF_END },                                          // 0x0B
    { SRF_GOLD, SRF_END },                                          // 0x0C
    { SRF_GOLD, SRF_END },                                          // 0x0D
    { SRF_BY04, SRF_END },                                          // 0x0E
    { SRF_BY03, SRF_END },                                          // 0x0F
    { SRF_DW30, SRF_BY03, SRF_BY04, SRF_W06, SRF_END },             // 0x10
    { SRF_DW30, SRF_DW0C, SRF_END },                                // 0x11
    { SRF_DW30, SRF_BY03, SRF_END },                                // 0x12
    { SRF_DW30, SRF_BY02, SRF_BY03, SRF_W06, SRF_DW0C, SRF_END },   // 0x13
    { SRF_DW30, SRF_BY03, SRF_W06, SRF_DW0C, SRF_END },             // 0x14
    { SRF_BY04, SRF_END },                                          // 0x15
    { SRF_BY03, SRF_END },                                          // 0x16
    { SRF_DW118, SRF_BY03, SRF_END },                               // 0x17
    { SRF_SHOP, SRF_END },                                          // 0x18
    { SRF_INVALID, SRF_END },                                       // 0x19
    { SRF_DW0C, SRF_BY03, SRF_BY04, SRF_END },                      // 0x1A
    { SRF_DW0C, SRF_BY03, SRF_BY04, SRF_END },                      // 0x1B
    { SRF_DW34, SRF_DW0C, SRF_END },                                // 0x1C
    { SRF_BY03, SRF_BY04, SRF_W06, SRF_DW0C, SRF_END },             // 0x1D
    { SRF_BY03, SRF_BY04, SRF_DW0C, SRF_END },                      // 0x1E
    { SRF_BY03, SRF_BY04, SRF_DW0C, SRF_END },                      // 0x1F
    { SRF_GOLD, SRF_END },                                          // 0x20
    { SRF_GOLD, SRF_END },                                          // 0x21
    { SRF_END },                                                    // 0x22
    { SRF_BY03, SRF_BY04, SRF_END },                                // 0x23
    { SRF_BY03, SRF_BY04, SRF_END },                                // 0x24
    { SRF_INVALID, SRF_END },                                       // 0x25
    { SRF_INVALID, SRF_END },                                       // 0x26
    { SRF_BY03, SRF_BY04, SRF_W06, SRF_END },                       // 0x27
    { SRF_DW44, SRF_BY03, SRF_BY04, SRF_W06, SRF_END },             // 0x28
    { SRF_END },                                                    // 0x29
    { SRF_BY04, SRF_END },                                          // 0x2A
    { SRF_BY02, SRF_BY03, SRF_W06, SRF_DW0C, SRF_END },             // 0x2B
};

// The gold limits of a request: operations 0x0A and 0x18 / the others.
const __int64 STORAGE_REQUEST_GOLD_LIMIT_SMALL = 100000000;

const __int64 STORAGE_REQUEST_GOLD_LIMIT = 1000000000;

// RefPrice::SetCost (0x49F5B0, ServerCommon/RefDataShop.cpp) inlined on the price block +0x88 of
// the update (STORAGE_UPDATE::GetPrice; the currency is a constant, so its two range asserts are
// gone): a second silk price is asserted and nothing is set.
void StorageRequest_SetCost(STORAGE_UPDATE* pUpdate, int nCurrency, __int64 nCost)
{
    if (nCost >= 0x7FFFFFFFFFFFFFFFi64)
        BSAssertFail();
    if (RefPrice::GetCurrencyTypeTable()[nCurrency] == 3 &&
        ((const RefPrice*)&pUpdate->m_List)->GetSilkCost())
    {
        BSAssertFail();
        return;
    }
    pUpdate->m_List.nCount |= 1 << nCurrency;
    pUpdate->m_List.anValue[nCurrency] = nCost;
}

}  // namespace

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Pet, NULL, NULL, &CGObjCOS::classCGObjCOS)

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Pet

CGObjCOS_Pet::CGObjCOS_Pet()
{
}

CGObjCOS_Pet::~CGObjCOS_Pet()
{
}

void CGObjCOS_Pet::Reset()
{
    CGObjCOS::Reset();
    m_pLevelData = NULL;
}

DWORD CGObjCOS_Pet::GetJID()
{
    if (!m_pOwner)
        BSAssertFail();
    return m_pOwner->GetJID();
}

void CGObjCOS_Pet::Release()
{
    CGObjCOS::Release();
    m_TimedJobMgr.Clear();
}

int CGObjCOS_Pet::OnTownGuardCreated()
{
    return CGObjCOS::OnTownGuardCreated() != 0;
}

void CGObjCOS_Pet::OnTick1s()
{
    m_TimedJobMgr.Update(1.0f);
}

void CGObjCOS_Pet::BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID)
{
    CGObjCOS::BackupDB(nArg1, nArg2, dwGameID);
    if (nArg2 & 0x100)
        m_TimedJobMgr.CollectUpdateQueries((TimedJobQueryList*)nArg1);
}

// dwArg1: the finished job (AQ_Base*), dwArg2: it succeeded.
void CGObjCOS_Pet::OnAsyncQueryResult(DWORD_PTR dwArg1, DWORD dwArg2)
{
    AQ_Base* pJob = (AQ_Base*)dwArg1;
    int nType = pJob->m_nType;
    if (dwArg2)
    {
        if (nType == AQ_TYPE_TIMED_JOB)
        {
            AQ_TimedJob* pTimedJobAQ = (AQ_TimedJob*)pJob;
            m_TimedJobMgr.OnJobInserted((DWORD)pTimedJobAQ->m_nResult,
                                        pTimedJobAQ->m_pTimedJob);
        }
        pJob->OnUnpost();
        return;
    }
    LogPrintf(0x1000000, "AQ Failed! Log out!! [AQType: %d]", nType);
    ((CGObjPC*)m_pOwner)->Disconnect(4);
}

BOOL CGObjCOS_Pet::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                              DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjCOS::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    CharData* pData = (CharData*)dwArg5;
    if (!pData || !pData->m_dw4C)
    {
        BSAssertFail();
        return FALSE;
    }
    if (!(((CInstanceCOS*)m_pRecord)->State & 1))
        SetLifeState(2, 0xFF, 0.0f);
    return TRUE;
}

void CGObjCOS_Pet::WriteToStream(CByteStream* pStream, int nMode)
{
    CInstanceCOS* pRecord = (CInstanceCOS*)m_pRecord;
    if (nMode == 1)
    {
        pStream->Write<DWORD>(m_dwGameID);
        m_pRecord->Write(pStream, 1);
        pStream->WriteString(pRecord->CharName.c_str());
        m_Inventory.WriteToStream(pStream, 1);
    }
    else
    {
        CGObjNPC::WriteToStream(pStream, nMode);
        // The name of the pet is only shown while the owner is a thief.
        std::string strName("");
        if (m_pOwner && m_pOwner->GetJobState() == 4)
            strName.assign(pRecord->CharName, 0, std::string::npos);
        pStream->WriteString(strName.c_str());

        std::string strOwner("Unknown");
        if (IsGoldPet() == 1)
        {
            BYTE byJobState = 4;
            BYTE byMurderState = 0;
            if (m_pOwner)
            {
                const char* pszOwner = GetOwnerName();
                strOwner.assign(pszOwner, strlen(pszOwner));
                byJobState = m_pOwner->GetJobState();
                byMurderState = m_pOwner->m_pLifeState[0x0C];
            }
            pStream->WriteString(strOwner.c_str());
            pStream->Write<BYTE>(byJobState).Write<BYTE>(byMurderState);
        }
        else if (IsSilkPet() == 1)
        {
            BYTE byJobState = 4;
            if (m_pOwner)
            {
                strOwner = GetOwnerName();
                byJobState = m_pOwner->GetJobState();
            }
            pStream->WriteString(strOwner.c_str()).Write<BYTE>(byJobState);
        }
    }
    pStream->Write<DWORD>(m_pOwner ? m_pOwner->m_dwGameID : 0);
}

WORD CGObjCOS_Pet::CheckPickItem(DWORD dwArg1)
{
    if (!m_pOwner)
        return 2;
    CGObj* pItem = NULL;
    WORD wResult = 3;
    CanPickItem(dwArg1, &wResult, 2000.0f, &pItem);
    if (wResult == 1 || wResult == 4)
        return pItem->IsSpecialty() != 1 ? 1 : 0x18B1;
    return wResult;
}

WORD CGObjCOS_Pet::SelectPickReceiver(CGItem* pItem, STORAGE_UPDATE* pUpdate)
{
    if (!pItem)
    {
        BSAssertFail();
        return 3;
    }
    if (pItem->IsSpecialty() == 1)
    {
        if (pItem->IsSpecialty())
            BSAssertFail();
        return 3;
    }

    BOOL bToOwner = FALSE;
    if (pItem->IsGold() == 1)
    {
        bToOwner = TRUE;
    }
    else
    {
        WORD wTypeID;
        if (InstanceItem_IsTypeID(*pItem->GetTID(&wTypeID), 3, 9) == 1
            && CompareStringA(0x400, 0, pItem->GetCodeName(), 0x13, "ITEM_QNO_RM_ARCHEMY",
                              0x13) != CSTR_EQUAL)
        {
            bToOwner = TRUE;
        }
        else if (!pItem->CanTrade() || !pItem->CanDrop())
        {
            bToOwner = TRUE;
        }
    }
    if (bToOwner)
    {
        pUpdate->m_byOperation = 0x1C;
        pUpdate->m_pPC2 = (CGObjPC*)m_pOwner;
        pUpdate->m_dw30 = m_pOwner->m_dwGameID;
        pUpdate->m_dwOwnerID = m_dwGameID;
        return 1;
    }

    // A party that shares the items: the members in turn, the first one alive in the world of
    // the owner and in range gets the item.
    BYTE* pParty = static_cast<CGObjPC*>(m_pOwner)->GetParty();
    if (!pParty || !(((const CParty*)pParty)->m_byType & 2))
        return 1;
    CGObjChar* pReceiver = NULL;
    if ((int)((CParty*)pParty)->m_listMember.size() <= 0)
        return 1;
    for (int nIndex = 0; nIndex < (int)((CParty*)pParty)->m_listMember.size(); ++nIndex)
    {
        DWORD dwJID = CParty::RotateMembers(pParty);
        if (!dwJID)
            break;
        pReceiver = (CGObjChar*)CGame::FindPCByJID(dwJID);
        if (!pReceiver)
            continue;
        // BUG(GS-631): a member that is not alive or in another world stays the candidate.
        if (pReceiver->GetLifeState() != 1)
            continue;
        GOBJ_POSITION ownerWorld;
        GOBJ_POSITION receiverWorld;
        const GOBJ_POSITION* pOwnerWorld = m_pOwner->GetWorldID(&ownerWorld);
        if (*(const DWORD*)pReceiver->GetWorldID(&receiverWorld) != *(const DWORD*)pOwnerWorld)
            continue;

        const GOBJ_PLACE& receiverPlace = pReceiver->GetPlace();
        const GOBJ_PLACE& petPlace = GetPlace();
        Vector3 vTo;
        Vector3 vFrom;
        vTo.x = receiverPlace.x;
        vTo.y = receiverPlace.y;
        vTo.z = receiverPlace.z;
        vFrom.x = petPlace.x;
        vFrom.y = petPlace.y;
        vFrom.z = petPlace.z;
        WORD wReceiverRegion;
        WORD wPetRegion;
        const WORD* pReceiverRegion = pReceiver->GetRegionID(&wReceiverRegion);
        const WORD* pPetRegion = GetRegionID(&wPetRegion);
        Vector3 vOffset;
        RegionID::GetOffset(&vOffset, &vTo, &vFrom, pPetRegion, pReceiverRegion);
        if (vOffset.Length() <= 1000.0)
            break;
        pReceiver = NULL;
    }

    if (pReceiver && pReceiver != m_pOwner)
    {
        if (pReceiver->IsPC() != 1)
            BSAssertFail();
        pUpdate->m_dwOwnerID = m_dwGameID;
        pUpdate->m_pPC = (CGObjPC*)pReceiver;
        pUpdate->m_byOperation = 0x1C;
        pUpdate->m_pPC2 = (CGObjPC*)pReceiver;
        pUpdate->m_dw30 = pReceiver->m_dwGameID;
        if (pReceiver->m_Inventory.FindFirstEmptySlot(13) == 0xFF)
        {
            CGObjCOS* pPet = static_cast<CGObjPC*>(pReceiver)->m_COSManager.FindSilkPet();
            if (!pPet)
                return 0x1807;
            pUpdate->m_pPC = (CGObjPC*)pPet->m_pOwner;
            pUpdate->m_byOperation = 0x11;
            pUpdate->m_pPC2 = (CGObjPC*)pPet;
            pUpdate->m_dw30 = pPet->m_dwGameID;
        }
    }
    return 1;
}

// dwArg1: the storage request (CMsg*).
void CGObjCOS_Pet::StorageOperation(DWORD_PTR dwArg1)
{
    CMsg* pMsg = (CMsg*)dwArg1;
    STORAGE_UPDATE update;
    update.Read(pMsg);
    CGObjChar* pOwner = m_pOwner;
    update.m_pPC = (CGObjPC*)pOwner;
    update.m_pPC2 = (CGObjPC*)this;
    update.m_dw30 = m_dwGameID;
    update.m_dwOwnerID = m_dwGameID;
    if (update.m_byOperation != 0x11)
        return;

    CGItem* pItem = (CGItem*)CGame::FindObjectByID(update.m_dw0C);
    WORD wResult;
    if (!pOwner || !pItem)
    {
        wResult = 2;
    }
    else if (pItem->m_pOwner)
    {
        wResult = 3;
    }
    else if (!pOwner->IsPC())
    {
        wResult = 2;
    }
    else
    {
        GOBJ_PLACE itemPlace = pItem->GetPlace();
        update.m_adwParam[1] = pItem->GetRefObjID();
        WORD wTypeID;
        update.m_adwParam[2] = *pItem->GetTID(&wTypeID);
        update.m_adwParam[3] = (DWORD)((CInstanceItem*)pItem->m_pRecord)->Data;
        BOOL bGold = pItem->IsGold();
        if (pItem->GetID64())
        {
            BSAssertFail();
            const char* pszCreater = pItem->GetCreaterName();
            int nStock = pItem->GetStockCount();
            LogPrintf(0x2000000, "ItemName: %s, stock_count: %d, CreaterName: %s",
                      pItem->GetCodeName(), nStock, pszCreater);
            pItem->SetID64(0);
        }

        wResult = SelectPickReceiver(pItem, &update);
        if (wResult == 1)
        {
            CGObjChar* pPC = (CGObjChar*)update.m_pPC;
            if (pPC->IsChar() != 1 || pPC->IsPC() != 1)
                BSAssertFail();
            if (((CGObjChar*)update.m_pPC)->m_pLifeState[4] == 1)
            {
                wResult = 0x189C;
            }
            else
            {
                wResult = update.m_pPC2->PickItemIntoInventory(pItem, &update);
                if (wResult == 1)
                {
                    if (!bGold && static_cast<CGObjPC*>(m_pOwner)->GetParty())
                        static_cast<CGObjPC*>(m_pOwner)->m_pParty->NotifyPickedItem(&update);

                    // The pet turns to the item: the angle from the picker to the item.
                    CGObjChar* pPicker = (CGObjChar*)update.m_pPC2;
                    const GOBJ_PLACE& pickerPlace = pPicker->GetPlace();
                    Vector3 vFrom;
                    vFrom.x = pickerPlace.x;
                    vFrom.y = pickerPlace.y;
                    vFrom.z = pickerPlace.z;
                    WORD wPickerRegion;
                    const WORD* pPickerRegion = pPicker->GetRegionID(&wPickerRegion);
                    Vector3 vOffset;
                    RegionID::GetOffset(&vOffset, &itemPlace.pos, &vFrom, pPickerRegion,
                                     &itemPlace.wRegionID);
                    float fAngle = (float)(GameMath_Atan2(vOffset.z, vOffset.x)
                                           * 57.29578018188477);
                    BYTE byAngle = (BYTE)(int)(fAngle / 360.0 * 255.0);
                    CMsg* pTurn = GameMsg_Alloc(0x3036);
                    *pTurn << m_dwGameID;
                    *pTurn << byAngle;
                    SendToRegion(this, pTurn);

                    wResult = update.Post();
                    if (wResult == 1)
                        return;
                }
            }
        }
    }

    CGObjChar* pTarget = (CGObjChar*)update.m_pPC2;
    if (!pTarget)
    {
        BSAssertFail();
        return;
    }
    if (pTarget->IsCOS() == 1)
    {
        if (update.m_byOperation != 0x1C && wResult == 0x1807)
            wResult = 0x18B4;
        if (pTarget != this)
        {
            CGObjChar* pTargetOwner = ((CGObjCOS*)pTarget)->m_pOwner;
            if (pTargetOwner)
                SendPickError(pTargetOwner, wResult, pTarget->m_dwGameID, update.m_dw0C);
            SendPickError(m_pOwner, 0x189C, m_dwGameID, update.m_dw0C);
        }
        else
        {
            CMsg* pAnswer = m_pOwner->AllocMsgForPeer(0xB0C5);
            BYTE byResult = 2;
            BYTE byCommand = 8;
            *pAnswer << byResult;
            *pAnswer << byCommand;
            *pAnswer << wResult;
            *pAnswer << pTarget->m_dwGameID;
            *pAnswer << update.m_dw0C;
            ((CGObjCOS*)pTarget)->m_pOwner->SendMsgToPeer(pAnswer);
        }
    }
    else if (pTarget->IsPC() == 1)
    {
        // The error of the pick is not passed on to a player.
        WORD wError = 0x189C;
        if (pTarget == m_pOwner && wResult == 0x1807)
        {
            BYTE* pParty = static_cast<CGObjPC*>(pTarget)->GetParty();
            if (!pParty || !(((const CParty*)pParty)->m_byType & 2))
                wError = 0x18B5;
        }
        SendPickError(m_pOwner, wError, m_dwGameID, update.m_dw0C);
    }
}

void CGObjCOS_Pet::UseItem(CMsg* pMsg)
{
    int nCount = 0;
    WORD wTypeID = 0;
    DWORD dwJobArg = 0;
    BYTE bySlot;
    *pMsg >> bySlot;
    *pMsg >> wTypeID;

    WORD wResult = 1;
    BOOL bUsed = FALSE;
    WORD wItemTID;
    DWORD dwRefObjID = 0;
    DWORD dwItemTypeID = 0;
    if ((BYTE)(bySlot - 13) > 0x62)
    {
        wResult = 0x1806;
    }
    else
    {
        CGItem* pItem = m_pOwner->GetInventoryItem(bySlot);
        if (!pItem)
        {
            wResult = 0x1809;
        }
        else if (!pItem->IsPotion())
        {
            pMsg->SkipRemaining();
            wResult = 2;
        }
        else if (GetLifeState() != 1)
        {
            pMsg->SkipRemaining();
            wResult = 0x1889;
        }
        else if (!pItem->CanUse())
        {
            wResult = 0x183E;
        }
        else if (*pItem->GetTID(&wItemTID) != wTypeID)
        {
            wResult = 3;
        }
        else if (!pItem->HasID64())
        {
            wResult = 3;
        }
        else if (pItem->IsExpendables() == 1 && pItem->GetStockCount() <= 0)
        {
            BSAssertFail();
            pItem->SetStockCount(1);
            wResult = 0x1814;
        }
        else if (pItem->CheckReqLevel(this, &wResult))
        {
            dwRefObjID = pItem->GetRefObjID();
            WORD wTID;
            dwItemTypeID = *pItem->GetTID(&wTID);
            pItem->SetItemLock(1);
            wResult = pItem->DoJob(&nCount, pMsg, (DWORD_PTR)&dwJobArg);
            pItem->SetItemLock(0);
            if (nCount)
            {
                if (wResult == 1)
                    pItem->SetStockCount(nCount);
            }
            else if (!m_pOwner->DelItem_EXT(0, bySlot, (DWORD)-1, (DWORD_PTR)&wResult, 2, 0))
            {
                wResult = 0x1811;
            }
            bUsed = (wResult == 1);
        }
        // A failed requirement check answers with the error it set (1 when it set none).
    }

    if (bUsed)
    {
        CMsg* pAnswer = m_pOwner->AllocMsgForPeer(0xB0C5);
        BYTE byResult = 1;
        BYTE byCommand = 0x0A;
        WORD wSentTypeID = (WORD)dwItemTypeID;
        *pAnswer << byResult;
        *pAnswer << byCommand;
        *pAnswer << bySlot;
        *pAnswer << wSentTypeID;
        m_pOwner->SendMsgToPeer(pAnswer);
        CMsg* pUse = GameMsg_Alloc(0x305C);
        *pUse << m_dwGameID;
        *pUse << dwRefObjID;
        SendToRegion(this, pUse);
        return;
    }

    pMsg->SkipRemaining();
    CMsg* pAnswer = m_pOwner->AllocMsgForPeer(0xB04C);
    BYTE byCommand = 0x0A;
    BYTE byResult = 2;
    *pAnswer << byCommand;
    *pAnswer << byResult;
    *pAnswer << wResult;
    m_pOwner->SendMsgToPeer(pAnswer);
    if (wResult == 0x1814 || wResult == 0x1811)
    {
        LogPrintf(0x1000000, "COS::UseItem error occurred!! [error_code: %d]", wResult);
        ((CGObjPC*)m_pOwner)->Disconnect(4);
    }
}

// ---------------------------------------------------------------------------------------------

WORD CGObjCOS::GetHGP(CGObj* pObj)
{
    return (WORD)((CInstanceCOS*)pObj->m_pRecord)->HGP;
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_GoldPet, NULL, NULL, &CGObjCOS_Pet::classCGObjCOS_Pet)

// The pool of the gold pets (the dynamic initializer sub_4D70C0, exit function sub_4D7190;
// PopFree sub_4D7630, AllocItemBlock sub_4D7B10, Free sub_4D7250).
CChunkAllocatorST<CGObjCOS_GoldPet> CGObjCOS_GoldPet::s_Pool(NULL, 0, 500, "CGObjCOS_GoldPet");

// sub_4D5B80 (CGObjFactory::NewObject, TypeID 1-2-3, the gold pet)
CGObj* GObjPool_New1_2_3_3()
{
    return GObjPool_New(CGObjCOS_GoldPet::s_Pool);
}

// ---------------------------------------------------------------------------------------------
// CGObjCOS_GoldPet

CGObjCOS_GoldPet::CGObjCOS_GoldPet()
{
}

CGObjCOS_GoldPet::~CGObjCOS_GoldPet()
{
}

void CGObjCOS_GoldPet::Reset()
{
    CGObjCOS_Pet::Reset();
    m_fHungerLoss = 0.0f;
}

void CGObjCOS_GoldPet::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjCOS_GoldPet");
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_SilkPet, NULL, NULL, &CGObjCOS_Pet::classCGObjCOS_Pet)

// The pool of the silk pets (the dynamic initializer sub_4D72F0, exit function sub_4D73C0;
// PopFree sub_4D77C0, AllocItemBlock 0x4D7E10 in GS33's dump, Free sub_4D7480).
CChunkAllocatorST<CGObjCOS_SilkPet> CGObjCOS_SilkPet::s_Pool(NULL, 0, 500, "CGObjCOS_SilkPet");

// sub_4D6DD0 (CGObjFactory::NewObject, TypeID 1-2-3, the silk pet)
CGObj* GObjPool_New1_2_3_4()
{
    return GObjPool_New(CGObjCOS_SilkPet::s_Pool);
}

// ---------------------------------------------------------------------------------------------
// CGObjCOS_SilkPet

CGObjCOS_SilkPet::CGObjCOS_SilkPet()
{
}

CGObjCOS_SilkPet::~CGObjCOS_SilkPet()
{
}

void CGObjCOS_SilkPet::Reset()
{
    CGObjCOS_Pet::Reset();
}

void CGObjCOS_GoldPet::Release()
{
    CGObjCOS_Pet::Release();
}

void CGObjCOS_GoldPet::BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID)
{
    CGObjCOS_Pet::BackupDB(nArg1, nArg2, dwGameID);
}

BOOL CGObjCOS_GoldPet::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                                  DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjCOS_Pet::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    m_fHungerLoss = 0.0f;
    SetBodyMode(2, 0, 6.0f, 0);
    return TRUE;
}

void CGObjCOS_GoldPet::PostInitialize()
{
    CGObjChar::PostInitialize();
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    m_pLevelData = pRefData->GetLevelData(GetLevel());
    if (!m_pLevelData)
        BSAssertFail();
    if (COS_GetHGPPercent((WORD)((CInstanceCOS*)m_pRecord)->HGP) < 30.0)
        ApplyHungerPenalty();
}

void CGObjCOS_GoldPet::ApplyHungerPenalty()
{
    static const int s_anParam[] = { 13, 14, 15, 16, 5, 6, 11, 9 };
    for (int i = 0; i < (int)(sizeof(s_anParam) / sizeof(s_anParam[0])); ++i)
        m_Param.Set(s_anParam[i], 3, 0, 50.0f);
    m_Param.Update();
}

void CGObjCOS_GoldPet::Update(float fElapsed)
{
    CGObjCOS::Update(fElapsed);
    if (!m_pOwner)
        return;

    CInstanceCOS* pRecord = (CInstanceCOS*)m_pRecord;
    const RefObjChar* pRef = (const RefObjChar*)pRecord->m_pRefObj;
    if (!(0.000001f < pRef->DecreaseHGPPerSec))
        BSAssertFail();
    float fLoss = pRef->DecreaseHGPPerSec * fElapsed;
    m_fHungerLoss = m_fHungerLoss + fLoss;
    if (!(1.0f <= m_fHungerLoss))
        return;
    DWORD dwLoss = (DWORD)(int)m_fHungerLoss;
    m_fHungerLoss -= (float)dwLoss;

    if (dwLoss >= (WORD)pRecord->HGP)
    {
        pRecord->SetColumn(&InstanceCOSData::HGP, (short)0);
        Despawn();
        return;
    }
    float fOldPercent = COS_GetHGPPercent((WORD)pRecord->HGP);
    pRecord->SetColumn(&InstanceCOSData::HGP, (short)((WORD)pRecord->HGP - dwLoss));
    float fNewPercent = COS_GetHGPPercent((WORD)pRecord->HGP);
    // The HGP goes to the database and the owner each time it falls below a 10 % step.
    if ((int)fOldPercent % 10 != 0)
        return;
    if ((int)fNewPercent % 10 == 0)
        return;
    if (fOldPercent >= 30.0 && fNewPercent < 30.0)
        ApplyHungerPenalty();

    std::string strQuery;
    if (pRecord->BuildUpdate(strQuery, 9) == 1)                         // sub_9742D0
    {
        AQ_BrutalQuery* pJob = AQ_BrutalQuery::Alloc();
        if (!pJob->Init(strQuery.c_str()))
        {
            BSAssertFail();
            pJob->ReturnToPool();
        }
        else
        {
            GameDBJob_Post(pJob, 1);
        }
    }
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x30C9);
    BYTE byKind = 4;
    WORD wHGP = (WORD)pRecord->HGP;
    *pMsg << m_dwGameID;
    *pMsg << byKind;
    *pMsg << wHGP;
    m_pOwner->SendMsgToPeer(pMsg);
}

void CGObjCOS_GoldPet::WriteVitalInfo(BYTE byMode, CMsg* pMsg)
{
    byMode &= ~2;
    *pMsg << byMode;
    if (byMode & 1)
    {
        int nHP = GetCurHP();
        *pMsg << nHP;
    }
    if (byMode & 8)
        *pMsg << (WORD)((CInstanceCOS*)m_pRecord)->HGP;
    if (byMode & 4)
        m_AbnormalStatus.WriteVitalInfo(pMsg);
}

void CGObjCOS_GoldPet::LevelUp(BYTE byOldLevel, BYTE byNewLevel)
{
    if (byOldLevel >= byNewLevel)
    {
        BSAssertFail();
        return;
    }
    CInstanceCOS* pRecord = (CInstanceCOS*)m_pRecord;
    pRecord->SetColumn(&InstanceCOSData::Lvl, byNewLevel);
    const RefObjCommon* pRef = (const RefObjCommon*)pRecord->m_pRefObj;
    if (!pRef)
        BSAssertFail();

    // The reference object of the new level: one step along DescStrID128 per level (an empty
    // name keeps the object).
    const RefObjCommon* pNewRef = pRef;
    int nSteps = (BYTE)(byNewLevel - byOldLevel);
    do
    {
        if (pNewRef->DescStrID128.size())
        {
            pNewRef = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pNewRef->DescStrID128);
        }
    }
    while (--nSteps);
    if (!pNewRef)
        return;

    if (CGObjPC::MutateCOS(this, (const BYTE*)pNewRef, m_pOwner) != 1)
    {
        LogPrintf(0x2000001, "Mutate COS Failed!!! COS[%d] Lvl[%d -> %d]", pRef->ID, byOldLevel,
                  byNewLevel);
        return;
    }
    m_pLevelData = GetSingleton_CGameReferenceData()->GetLevelData(byNewLevel);
    CMsg* pMsg = GameMsg_Alloc(0x3054);
    *pMsg << m_dwGameID;
    SendToRegion(this, pMsg);
    NotifyRelations(8);
}

// nArg1: the source of the experience; dwValue / nArg3: the experience; nArg4 / nArg5: the
// skill experience (only tested for 0). The original returns what the last call left in eax.
BOOL CGObjCOS_GoldPet::OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                                      INT_PTR nArg6)
{
    DWORD dwSource = (DWORD)nArg1;
    __int64 nExp = (__int64)(((unsigned __int64)(DWORD)nArg3 << 32) | (DWORD)dwValue);
    __int64 nSkillExp = (__int64)(((unsigned __int64)(DWORD)nArg5 << 32) | (DWORD)nArg4);

    CGObjChar* pOwner = m_pOwner;
    if (pOwner)
    {
        float fRate = static_cast<CGObjPC*>(pOwner)->m_fDropRate;
        if (fRate == 0.0f)
            return FALSE;
        if (nExp > 0)
            nExp = (int)((double)nExp * fRate);
        if (nSkillExp > 0)
            nSkillExp = (int)(fRate * (double)nSkillExp);
    }

    CInstanceCOS* pRecord = (CInstanceCOS*)m_pRecord;
    if (nExp > 0 && pOwner
        && (pRecord->Lvl >= 110 || pRecord->Lvl >= m_pOwner->GetLevel()))
    {
        // The pet does not pass the level of its owner (or 110): the experience stops one
        // below the next level.
        __int64 nNew = pRecord->ExpOffset + nExp;
        __int64 nMax = LevelData_GetExp(m_pLevelData);
        if (nNew >= nMax)
        {
            nNew = nMax - 1;
            nExp = (int)((DWORD)nNew - (DWORD)pRecord->ExpOffset);
        }
        if (nExp > 0)
        {
            if (pRecord->ExpOffset == nNew)
                return FALSE;
            pRecord->SetColumn(&InstanceCOSData::ExpOffset, nNew);
            SendExpChange(this, nExp, dwSource);
            m_pOwner->BackupData(8, m_dwGameID);
            return FALSE;
        }
    }

    if (!nExp && !nSkillExp)
        return FALSE;

    BYTE byOldLevel = GetLevel();
    int nLevel = byOldLevel;
    const BYTE* pLevelData = m_pLevelData;
    int nOldPercent = (int)(pRecord->ExpOffset * 100 / LevelData_GetExp(pLevelData));
    int nNewPercent = nOldPercent;
    if (byOldLevel < 140)
    {
        __int64 nNew = pRecord->ExpOffset + nExp;
        if (nNew >= 0)
        {
            const RefObjChar* pRef = (const RefObjChar*)pRecord->m_pRefObj;
            if (!pRef)
                BSAssertFail();
            if (pRef)
            {
                // Each passed level leads to the reference object of DescStrID128 and its
                // level data.
                while (nNew >= LevelData_GetExp(pLevelData))
                {
                    nNew -= LevelData_GetExp(pLevelData);
                    ++nLevel;
                    if (pRef->DescStrID128.size())
                    {
                        pRef = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindObjByCodeName(pRef->DescStrID128);
                    }
                    if (!pRef)
                        break;
                    pLevelData = GetSingleton_CGameReferenceData()->GetLevelData(pRef->Lvl);
                }
            }
            if (nNew < 0)
                nNew = 0;
        }
        else
        {
            nNew = 0;
        }
        pRecord->SetColumn(&InstanceCOSData::ExpOffset, nNew);
        if (nLevel != byOldLevel)
        {
            if (nLevel <= byOldLevel)
                BSAssertFail();
            LevelUp(byOldLevel, (BYTE)nLevel);
        }
    }
    if (pLevelData)
        nNewPercent = (int)(pRecord->ExpOffset * 100 / LevelData_GetExp(pLevelData));

    if (!m_pOwner)
        return FALSE;
    if (nOldPercent != nNewPercent || byOldLevel != nLevel)
    {
        m_pOwner->BackupData(8, m_dwGameID);
        BYTE byLevel = GetLevel();
        __int64 nID64 = GetID64();
        char szDesc[0x400];
        StringCchPrintfA(szDesc, 0x400, "%I64d,%d", nID64, byLevel);
        GetSingleton_CLogBuilder()->LogChar(szDesc, (CGObjPC*)m_pOwner, 0xD6, nOldPercent,
                                            nNewPercent);
    }
    if (m_pOwner)
        SendExpChange(this, nExp, dwSource);
    return FALSE;
}

void CGObjCOS_GoldPet::LoseExpOnDeath(CGObjChar* pKiller)
{
    if (!pKiller)
        return;
    BYTE byPvP = (BYTE)CGObjPC::GetAbnormalPvPValue(pKiller, m_pOwner);
    if (byPvP == 2 || byPvP == 6)
        return;
    BOOL bMurderer = FALSE;
    if (m_pOwner)
        bMurderer = m_pOwner->m_pLifeState[0x0C] == 2;

    const BYTE* pLevelData = m_pLevelData;
    int nMax;
    int nLoss;
    if (pKiller->IsPC())
    {
        if (bMurderer == 1)
        {
            nMax = (int)((double)LevelData_GetExp(pLevelData) * 0.019999999552965164);
            nLoss = LevelData_GetGustMobExp(pLevelData) * 100;
        }
        else
        {
            nMax = (int)((double)LevelData_GetExp(pLevelData) * 0.004000000189989805);
            nLoss = LevelData_GetGustMobExp(pLevelData) * 20;
        }
    }
    else
    {
        if (bMurderer != 1)
        {
            nMax = (int)((double)LevelData_GetExp(pLevelData) * 0.019999999552965164);
            nLoss = LevelData_GetGustMobExp(pLevelData) * 100;
        }
        else
        {
            nMax = (int)((double)LevelData_GetExp(pLevelData) * 0.05999999865889549);
            nLoss = LevelData_GetGustMobExp(pLevelData) * 300;
        }
    }
    nMax /= 2;

    // CLAMP(nLoss, 1, nMax) of GObjCOS_Pet.cpp line 1637.
    if (nMax < 1)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     1.0, (double)nMax, s_szGObjCOSPetFile, 1637);
        nLoss = 1;
        if (nLoss >= nMax)
            nLoss = nMax;
    }
    else if (nLoss < 1)
    {
        nLoss = 1;
    }
    else if (nLoss >= nMax)
    {
        nLoss = nMax;
    }
    if (nLoss <= 0)
        return;
    __int64 nExp = -nLoss;
    OffsetExpPoint(m_dwGameID, (DWORD)nExp, (int)(nExp >> 32), 0, 0, 0);
}

void CGObjCOS_GoldPet::OnDeath(DWORD_PTR dwArg1)
{
    if (GetLifeState() != 2)
        return;
    CGObjChar* pKiller = DistributeExp(dwArg1);
    if (pKiller && pKiller->IsPC() == 1)
        static_cast<CGObjPC*>(pKiller)->OnKillNPC(this);
    LoseExpOnDeath(pKiller);
}

CGObjChar* CGObjCOS_GoldPet::DistributeExp(DWORD_PTR dwArg1)
{
    COSExpShareMap mapShare;
    COS_EXP_SHARE share;
    share.bParty = 0;
    share.pKey = NULL;
    share.dwDamage = 0;
    share.dw0C = 0;
    share.pTop = NULL;
    share.dwTopDamage = 0;

    // The damage of every attacker into its share: a player of a party that shares the
    // experience (bit 0) into the party's, a COS into its owner's.
    for (NPCDamageMap::iterator it = m_mapDamage.begin(); it != m_mapDamage.end(); ++it)
    {
        DWORD dwDamage = it->second.dwDamage;
        if (!dwDamage)
            continue;
        CGObjChar* pChar = CGame::FindObjectByID(it->second.dwAttackerID);
        if (!pChar)
            continue;
        if (pChar->IsCOS() == 1)
            pChar = ((CGObjCOS*)pChar)->m_pOwner;
        if (!pChar)
            continue;
        share.bParty = 0;
        BYTE* pParty = NULL;
        if (pChar->IsPC() == 1)
            pParty = static_cast<CGObjPC*>(pChar)->GetParty();
        if (pParty && (((const CParty*)pParty)->m_byType & 1))
        {
            share.bParty = 1;
            share.pKey = pParty;
        }
        else
        {
            share.bParty = 0;
            share.pKey = pChar;
        }

        // 0x9A25C0 (named STL_tree_LowerBound_32 in the database) is a find.
        COSExpShareMap::iterator itShare = mapShare.find((DWORD_PTR)share.pKey);
        if (itShare == mapShare.end())
        {
            share.dwDamage = dwDamage;
            share.pTop = pChar;
            share.dwTopDamage = dwDamage;
            mapShare.insert(COSExpShareMap::value_type((DWORD_PTR)share.pKey, share));
        }
        else if (itShare->second.bParty == share.bParty && itShare->second.pKey == share.pKey)
        {
            itShare->second.dwDamage += dwDamage;
            if (itShare->second.dwTopDamage < dwDamage)
            {
                itShare->second.pTop = pChar;
                itShare->second.dwTopDamage = dwDamage;
            }
        }
    }

    // The share with the most damage (the first of equal ones) names the top attacker.
    COS_EXP_SHARE* pBest = NULL;
    DWORD dwMax = 0;
    COSExpShareMap::iterator itShare;
    for (itShare = mapShare.begin(); itShare != mapShare.end(); ++itShare)
    {
        if (itShare->second.dwDamage > dwMax)
        {
            pBest = &itShare->second;
            dwMax = itShare->second.dwDamage;
        }
    }
    CGObjChar* pTopAttacker = NULL;
    if (pBest)
        pTopAttacker = pBest->pTop;

    for (itShare = mapShare.begin(); itShare != mapShare.end(); ++itShare)
    {
        if (itShare->second.bParty)
        {
            ((CParty*)itShare->second.pKey)->ShareKillExp(pTopAttacker, this,
                                                          itShare->second.dwDamage,
                                                          (WORD*)dwArg1);
            continue;
        }
        CGObjChar* pChar = (CGObjChar*)itShare->second.pKey;
        float fRate = 1.0f;
        if (pChar->IsPC() == 1 && static_cast<CGObjPC*>(pChar)->GetParty())
        {
            // BUILD: the first two lines were lost in restructure R4a (375c825); restored from
            // acc63b7 with the member form of GObjPC_GetPartyMemberCount (0x4EA230).
            fRate = (float)((double)(static_cast<CGObjPC*>(
                                (CGObjChar*)itShare->second.pKey)->GetPartyMemberCount() - 1)
                            * 0.029999999329447746 + 1.0);
        }
        if (pChar->IsPC() == 1)
            static_cast<CGObjPC*>((CGObjChar*)itShare->second.pKey)->GainKillExp(
                this, itShare->second.dwDamage, fRate, -1);
    }
    return pTopAttacker;
}

void CGObjCOS_GoldPet::SendOwnerState(BYTE byMask)
{
    if (byMask & 4)
        byMask ^= 4;
    if (byMask)
        CGObjCOS::SendOwnerState(byMask);
}

void CGObjCOS_SilkPet::Update(float fElapsed)
{
    CGObjCOS::Update(fElapsed);
}

BOOL CGObjCOS_SilkPet::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                                  DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    return CGObjCOS_Pet::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5) != 0;
}

void CGObjCOS_SilkPet::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjCOS_SilkPet");
}

void CGObjCOS_SilkPet::Release()
{
    CGObjCOS_Pet::Release();
}

int CGObjCOS_SilkPet::CreateInventory(DWORD_PTR dwArg1)
{
    CharData* pData = (CharData*)dwArg1;
    const RefObjChar* pRef = (const RefObjChar*)m_pRecord->m_pRefObj;
    if (!m_Inventory.Init(28, pRef->InventorySize, 2, this, &pData->m_listItem,
                          &pData->m_listBindingOption, &pData->m_listRentItemInfo,
                          (PCDATA_ITEM_ENTRY*)&pData->m_vecInventorySlot))
    {
        LogPrintf(0x2000001, "Create Pet Inventory Failed!! COSID[%d]", (int)GetID64());
        return 0;
    }
    return 1;
}

void CGObjCOS_SilkPet::OnTick30s()
{
    CDateTime now = CDateTime::GetCurrent();
    const TIMESTAMP_STRUCT& end = ((CInstanceCOS*)m_pRecord)->RentEndTime;
    CDateTime timeEnd(end.year, end.month, end.day, end.hour, end.minute, end.second);
    if ((timeEnd - now).m_lSpan > 0)
        return;
    GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)m_pOwner, 0xD5, 0, 0);
    Despawn();
}

void STORAGE_UPDATE::Read(CMsg* pMsg)
{
    *pMsg >> m_byOperation;

    BYTE byOperation = m_byOperation;
    if (byOperation >= STORAGE_REQUEST_OPERATION_COUNT)
    {
        BSAssertFail();                                 // default case
    }
    else
    {
        for (const BYTE* pField = s_abyStorageRequestFields[byOperation]; *pField != SRF_END;
             ++pField)
        {
            switch (*pField)
            {
            case SRF_BY02:  *pMsg >> m_by02; break;
            case SRF_BY03:  *pMsg >> m_bySrcSlot; break;
            case SRF_BY04:  *pMsg >> m_bySlot; break;
            case SRF_W06:   *pMsg >> m_wCount; break;
            case SRF_DW0C:  *pMsg >> m_dw0C; break;
            case SRF_DW30:  *pMsg >> m_dw30; break;
            case SRF_DW34:  *pMsg >> m_dwOwnerID; break;
            case SRF_DW44:  pMsg->ReadDword(m_adwParam[3]); break;
            case SRF_DW118: *pMsg >> m_dw118; break;
            case SRF_GOLD:
                {
                    __int64 nGold;
                    *pMsg >> nGold;                     // CMsg_ReadQword_Either
                    StorageRequest_SetCost(this, 0, nGold);
                }
                break;
            case SRF_SHOP:
                {
                    __int64 nPrice;
                    *pMsg >> m_w12;
                    *pMsg >> m_by14;
                    *pMsg >> m_by02;
                    *pMsg >> m_bySrcSlot;
                    *pMsg >> m_str11C;
                    *pMsg >> m_wCount;
                    *pMsg >> nPrice;                    // CMsg_ReadQword_Either
                    *pMsg >> m_dw0C;
                    StorageRequest_SetCost(this, 4, nPrice);
                }
                break;
            default:
                BSAssertFail();                         // SRF_INVALID: the default case
                break;
            }
        }
    }

    // Every operation (the asserted ones too): the gold amount (+0x90) clamped and set again.
    __int64 nLimit = (byOperation == 0x0A || byOperation == 0x18)
                   ? STORAGE_REQUEST_GOLD_LIMIT_SMALL : STORAGE_REQUEST_GOLD_LIMIT;
    __int64 nGold = m_List.anValue[0];
    if (nGold < 0)
        nGold = 0;
    else if (nGold >= nLimit)
        nGold = nLimit;
    StorageRequest_SetCost(this, 0, nGold);
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Summoned, NULL, NULL, &CGObjCOS::classCGObjCOS)

// ---------------------------------------------------------------------------------------------
// CGObjCOS (GS32's class): slot 212 lies in this dump.

// CGObjCOS::vf212 (0x4D9520): CGObjNPC::Initialize; then the owner of the ID +0x4C of the spawn
// argument (asserted without argument or ID) must be a player (else asserted and cleared);
// then slots 346 (1) and 215.
BOOL CGObjCOS::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                          DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjNPC::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    if (!dwArg5 || !((const CharData*)dwArg5)->m_dw4C)
    {
        BSAssertFail();
        return FALSE;
    }
    m_pOwner = CGame::FindObjectByID(((const CharData*)dwArg5)->m_dw4C);
    if (!m_pOwner || !GObj_Cast(m_pOwner)->IsPC())
    {
        BSAssertFail();
        m_pOwner = NULL;
        return FALSE;
    }
    LoadRefParams(1);
    PostInitialize();
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Summoned

CGObjCOS_Summoned::CGObjCOS_Summoned()
{
}

CGObjCOS_Summoned::~CGObjCOS_Summoned()
{
}

void CGObjCOS_Summoned::Reset()
{
    CGObjCOS::Reset();
}

void CGObjCOS_Summoned::Release()
{
    CGObjCOS::Release();
}

int CGObjCOS_Summoned::SendOwnerEvent(DWORD dwKind)
{
    DWORD adwArg[2];
    adwArg[0] = dwKind;
    adwArg[1] = GObj_Cast(m_pOwner)->m_dwGameID;
    return m_pCmdSource->OnEvent(11, (DWORD_PTR)adwArg, 0);
}

int CGObjCOS_Summoned::FollowOwner()
{
    if (m_pCmdSource && m_pOwner)
        return SendOwnerEvent(2);
    BSAssertFail();
    return SetLifeState(3, 0xFF, 0.0f);
}

void CGObjCOS_Summoned::WriteRecordAndInventory(CByteStream* pStream)
{
    pStream->Write<DWORD>(m_dwGameID);
    m_pRecord->Write(pStream, 1);
    m_Inventory.WriteToStream(pStream, 1);
}
