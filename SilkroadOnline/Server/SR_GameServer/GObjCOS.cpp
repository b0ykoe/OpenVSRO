#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/AITactics.h"

#include <string.h>

#include <string>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSNet/NetEngineLog.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RecordT.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjMoverByCmd.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/GStorageOP.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"

#include "SR_GameServer/GObjCOS_Pet.h"
#include <list>
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/Region.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/Party.h"
#include "SR_GameServer/TrijobMgr.h"

namespace
{

const char s_szGObjCOSFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjCOS.cpp";

// The TypeIDs of the inventory tests of slots 186 / 188.
enum
{
    COS_TID_TRADE_GOODS     = 0x46C,
    COS_TID_188             = 0x146C,
};

// The 12-byte position of the move-to-place command (sub_4240A0, CMsg::Read of 12 bytes).
struct COS_CMD_POS
{
    float   x;
    float   y;
    float   z;
};

// The argument of event 11 (slot 401).
struct COS_FOLLOW_ARG
{
    DWORD   dwKind;         // 1
    DWORD   dwOwnerID;      // the game ID of the owner
};

// The answer 0xB0C5 to the owner: result 2, the command, the error, this COS (and an ID).
void SendCommandError(CGObjCOS* pCOS, BYTE byCommand, WORD wError)
{
    CGObjChar* pOwner = pCOS->m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0xB0C5);
    BYTE byResult = 2;
    *pMsg << byResult;
    *pMsg << byCommand;
    *pMsg << wError;
    *pMsg << pCOS->m_dwGameID;
    pCOS->m_pOwner->SendMsgToPeer(pMsg);
}

}  // namespace

// The life state block of a character (+0x30): +6 blocks the move commands of its COS, +0x0C is
// the murder state.
BYTE CGObjChar::GetLifeStateByte(int nIndex)
{
    return m_pLifeState[nIndex];
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS, NULL, NULL, &CGObjNPC::classCGObjNPC)

// The pool of the COS objects (the dynamic initializer sub_4D2F50, exit function sub_4D3020;
// PopFree sub_4D33F0, AllocItemBlock sub_4D3710, Free sub_4D30E0). The name of the pool is
// passed by the initializer's caller (not in the dumps); the class name as for the other pools.
CChunkAllocatorST<CGObjCOS> CGObjCOS::s_Pool(NULL, 0, 500, "CGObjCOS");

// sub_4D1860 (CGObjFactory::NewObject, TypeID 1-2-3 without a class of its own)
CGObj* GObjPool_New1_2_3()
{
    return GObjPool_New(CGObjCOS::s_Pool);
}

// ---------------------------------------------------------------------------------------------
// CGObjCOS

CGObjCOS::CGObjCOS()
{
}

CGObjCOS::~CGObjCOS()
{
}

void CGObjCOS::Reset()
{
    CGObjNPC::Reset();
    m_pOwner = NULL;
}

void CGObjCOS::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjCOS");
}

void CGObjCOS::SetID64(__int64 nID64)
{
    CInstanceCOS* pRecord = (CInstanceCOS*)m_pRecord;
    DBRecord_SetColumn(pRecord, CInstanceCOS::s_TableInfo, pRecord->ID, (int)nID64, 0);
}

int CGObjCOS::OnTownGuardCreated()
{
    int nResult = CGObjChar::OnTownGuardCreated();
    if (!nResult)
        return nResult;
    if (m_pOwner && (m_pOwner->GetBodyMode() == 3 || m_pOwner->GetBodyMode() == 4))
        SetBodyMode(m_pOwner->GetBodyMode(), 0xFF, 0.0f, 0);
    return 1;
}

int CGObjCOS::CalcInventorySize(BYTE byOwnerLevel)
{
    const RefObjChar* pRef = (const RefObjChar*)m_pRecord->m_pRefObj;
    int nMax = pRef->InventorySize;
    if (!nMax)
        return 0;

    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    int nValue = 10 * ((CReferenceData*)pRefData)->m_MagicOpt.GetDropGoldMin(byOwnerLevel);
    int nLevelValue = (int)((double)nValue * 0.125);
    WORD wRarity = pRef->Rarity;
    WORD wFactor = GetRarityFactor(&wRarity);
    if (!wFactor)
        wFactor = pRef->Speed2;

    WORD wTypeID;
    WORD wTID = *GetTID(&wTypeID);
    int nSize;
    if ((wTID & 2) && (wTID & 0x1C) == 4 && (wTID & 0x60) == 0x40 && (wTID & 0x780) == 0x180
        && (wTID & 1))
    {
        nSize = (int)(40.0 / ((double)wFactor / 1.399999976158142)
                      * ((double)(nLevelValue * 0x990) / 11796.0));
    }
    else
    {
        nSize = (int)((double)(nLevelValue * 0x990) / 11796.0 * (40.0 / (double)wFactor));
    }

    // CLAMP(nSize, 1, nMax) of GObjCOS.cpp line 166.
    int nMin = 1;
    if (nMax < 1)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     1.0, (double)nMax, s_szGObjCOSFile, 166);
        nSize = nMin;
    }
    else if (nSize < 1)
    {
        return 1;
    }
    if (nSize >= nMax)
        nSize = nMax;
    return nSize;
}

int CGObjCOS::CreateInventory(DWORD_PTR dwArg1)
{
    CharData* pData = (CharData*)dwArg1;
    const RefObjChar* pRef = (const RefObjChar*)m_pRecord->m_pRefObj;
    int nCapacity = pRef->InventorySize;
    if (!nCapacity)
        return 1;
    CGObjChar* pOwner = CGame::FindObjectByID(pData->m_dw4C);
    if (!pOwner)
        return 0;
    int nSize = CalcInventorySize(pOwner->GetMaxLevel());
    if (pData->m_vecInventorySlot.size() > (unsigned int)nSize)
    {
        BSAssertFail();
        nSize = (int)pData->m_vecInventorySlot.size();
    }
    return m_Inventory.Init(nSize, nCapacity, 2, this, &pData->m_listItem,
                            &pData->m_listBindingOption, &pData->m_listRentItemInfo,
                            (PCDATA_ITEM_ENTRY*)&pData->m_vecInventorySlot) != 0;
}

// sub_4DDCC0 (the body of CGObjPC::GetID64, GObjPC.cpp, in the vftables of every COS)
__int64 CGObjCOS::GetID64()
{
    return (__int64)(DWORD)((CInstanceCOS*)m_pRecord)->ID;
}

const char* CGObjCOS::GetOwnerName()
{
    if (!m_pOwner)
        return "Unknown";
    if (m_pOwner->GetJobState() == 4)
        return m_pOwner->GetCharName();
    return m_pOwner->GetNickName();
}

void CGObjCOS::WriteToStream(CByteStream* pStream, int nMode)
{
    if (nMode == 1)
    {
        pStream->Write<DWORD>(m_dwGameID);
        m_pRecord->Write(pStream, 1);
        m_Inventory.WriteToStream(pStream, 1);
    }
    else
    {
        CGObjNPC::WriteToStream(pStream, nMode);
        if (IsCart() == 1)
        {
            std::string strName("Unknown");
            BYTE byJobState = 4;
            BYTE byMurderState = 0;
            if (m_pOwner)
            {
                const char* pszName = GetOwnerName();
                strName.assign(pszName, strlen(pszName));
                byJobState = m_pOwner->GetJobState();
                byMurderState = m_pOwner->GetLifeStateByte(0x0C);
            }
            pStream->WriteString(strName.c_str());
            pStream->Write<BYTE>(byJobState).Write<BYTE>(byMurderState);
        }
    }
    if (IsCart() == 1)
        pStream->Write<DWORD>(m_pOwner ? m_pOwner->m_dwGameID : 0);
}

void CGObjCOS::SendOwnerState(BYTE byMask)
{
    if (!IsCart() && !IsGoldPet())
        return;
    // The trijob bit is dropped before anything is sent, so its value never goes out.
    byMask &= ~4;
    if (!byMask)
        return;

    BYTE byJobState = 4;
    BYTE byMurderState = 0;
    BYTE byTrijob = 0;
    CMsg* pMsg = GameMsg_Alloc(0x30CA);
    *pMsg << m_dwGameID;
    *pMsg << byMask;
    if (m_pOwner)
    {
        if (byMask & 1)
        {
            byJobState = m_pOwner->GetJobState();
            *pMsg << byJobState;
        }
        if (byMask & 2)
        {
            byMurderState = m_pOwner->GetLifeStateByte(0x0C);
            *pMsg << byMurderState;
        }
        if (byMask & 4)
        {
            byTrijob = ((CGObjPC*)m_pOwner)->GetTradeScaleLevel();
            *pMsg << byTrijob;
        }
    }
    else
    {
        if (byMask & 1)
            *pMsg << byJobState;
        if (byMask & 2)
            *pMsg << byMurderState;
        if (byMask & 4)
            *pMsg << byTrijob;
    }
    SendToRegion(this, pMsg);
}

int CGObjCOS::DropItems(CGObjChar* pKiller)
{
    if (!IsCart())
        return 1;
    m_Inventory.MakeAllItemOfflined();
    return CGObjNPC::DropItems(pKiller);
}

void CGObjCOS::BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID)
{
    if (nArg2 & 8)
        CGObjChar::BackupDB(nArg1, nArg2, dwGameID);
    if (nArg2 & 4)
        m_Inventory.CollectUpdateQueries((StringList*)nArg1);
}

int CGObjCOS::FollowOwner()
{
    if (m_pCmdSource && m_pOwner)
    {
        COS_FOLLOW_ARG arg;
        arg.dwKind = 1;
        arg.dwOwnerID = m_pOwner->m_dwGameID;
        return m_pCmdSource->OnEvent(11, (DWORD_PTR)&arg, 0);
    }
    BSAssertFail();
    return SetLifeState(3, 0xFF, 0.0f);
}

void CGObjCOS::UseItem(CMsg* pMsg)
{
    BSAssertFail();
}

void CGObjCOS::DetachFromOwner()
{
    if (!m_pOwner)
        return;
    if (IsSilkPet())
        m_SkillBlock.RemoveOwnerBuffs(m_pOwner);
    if (m_pCmdSource)
        m_pCmdSource->OnEvent(12, m_pOwner->m_dwGameID, 0);
    SendRemovedToOwner();
    m_pOwner = NULL;
    SetLifeState(3, 0xFF, 0.0f);
}

void CGObjCOS::SendRemovedToOwner()
{
    if (!m_pOwner)
        return;
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x30C9);
    BYTE byKind = 1;
    *pMsg << m_dwGameID;
    *pMsg << byKind;
    m_pOwner->SendMsgToPeer(pMsg);
}

void CGObjCOS::FollowOwnerSpeedMode()
{
    if (!m_pOwner)
        return;
    m_pCmdSource->OnEvent(9, 0, 0);
    SetSpeedMode(((CGObjMobile*)m_pOwner)->m_Move.bySpeedMode);
}

void CGObjCOS::NotifyCmdSource10()
{
    m_pCmdSource->OnEvent(10, 0, 0);
}

WORD CGObjCOS::OnOwnerCommand(CMsg* pMsg)
{
    if (!CanControl())
    {
        pMsg->SkipRemaining();
        return 0x4407;
    }

    BYTE byCommand = pMsg->ReadForwardOnly<BYTE>();
    switch (byCommand)
    {
    case 1:     // move
    {
        if (m_pOwner->GetLifeStateByte(6))
        {
            pMsg->SkipRemaining();
            return 1;
        }
        if (m_pOwner->GetMotionState() == 15)
        {
            pMsg->SkipRemaining();
            return 0x4407;
        }
        if (IsAttackableCOS() && static_cast<AI::CTactics*>(m_pCmdSource)->m_aTarget[0].dwID)
            m_pCmdSource->OnEvent(0x13, 0, 0);
        GOBJ_MOVE_INFO move;
        memset(&move, 0, sizeof(move));
        move.Read(pMsg, FALSE);
        CMsg* pCmd = m_pCmdSource->AllocCmdMsg(0x7021);
        move.Write(pCmd, FALSE);
        if (!m_pCmdSource->PushCmd(pCmd))
        {
            pCmd->SkipRemaining();
            m_pCmdSource->ReleaseCmdMsg(pCmd);
        }
        return 1;
    }

    case 2:     // attack
    {
        DWORD dwTargetID = pMsg->ReadForwardOnly<DWORD>();
        CGObjChar* pTarget = CGame::FindObjectByID(dwTargetID);
        if (!pTarget || !pTarget->IsChar())
            return 3;
        if (GetBodyMode() == 2)
        {
            SendCommandError(this, 2, 0x3009);
            return 1;
        }
        if (pTarget->IsCOS() == 1 || pTarget->IsPC() == 1)
        {
            if (pTarget->IsCOS() == 1)
                pTarget = ((CGObjCOS*)pTarget)->m_pOwner;
            DWORD dwError = 0x3009;
            if (!CheckAttackable((INT_PTR)pTarget, 0, (INT_PTR)&dwError))
            {
                SendCommandError(this, 2, (WORD)dwError);
                return 3;
            }
        }
        m_pCmdSource->OnEvent(0x19, dwTargetID, 0);
        if (m_pOwner)
            m_pOwner->m_SkillBlock.EndBuffsByFlags(2, NULL);
        return 1;
    }

    case 3:     // turn
    case 4:
    {
        if (m_pOwner->GetMotionState() == 15)
        {
            pMsg->SkipRemaining();
            return 0x4407;
        }
        WORD wValue = pMsg->ReadForwardOnly<WORD>();
        // A command the source does not take is released as in case 1 (the binary keeps it).
        CMsg* pCmd = m_pCmdSource->AllocCmdMsg(byCommand == 3 ? 0x7023 : 0x7024);
        *pCmd << wValue;
        if (!m_pCmdSource->PushCmd(pCmd))
        {
            pCmd->SkipRemaining();
            m_pCmdSource->ReleaseCmdMsg(pCmd);
        }
        return 1;
    }

    case 5:
        m_pCmdSource->OnEvent(0x1A, 0, 0);
        return 1;

    case 6:     // move to a place
    {
        GOBJ_PLACE place;
        place.x = 0.0f;
        place.y = 0.0f;
        place.dw00 = 0;
        place.z = 0.0f;
        place.dw04 = 0;
        place.wRegionID = 0;
        *pMsg >> place.wRegionID;
        pMsg->Read(*(COS_CMD_POS*)&place.x);
        if (!RegionID::IsNear(&GetPlace().wRegionID, &place.wRegionID))
            return 4;
        m_pCmdSource->OnEvent(0x1B, (DWORD_PTR)&place, 0);
        return 1;
    }

    case 8:     // pick up (silk pets)
    {
        if (!IsSilkPet())
        {
            pMsg->SkipRemaining();
            return 3;
        }
        DWORD dwItemID = pMsg->ReadForwardOnly<DWORD>();
        if (m_pCmdSource->OnEvent(0x1C, dwItemID, 0) == 1)
            return 1;
        CMsg* pAnswer = m_pOwner->AllocMsgForPeer(0xB0C5);
        BYTE byResult = 2;
        BYTE byCommand = 8;
        WORD wError = 0x189C;
        *pAnswer << byResult;
        *pAnswer << byCommand;
        *pAnswer << wError;
        *pAnswer << m_dwGameID;
        *pAnswer << dwItemID;
        m_pOwner->SendMsgToPeer(pAnswer);
        return 1;
    }

    case 9:
        m_pCmdSource->OnEvent(0x17, 0, 0);
        return 1;

    case 10:    // use an item
        UseItem(pMsg);
        return 1;

    case 11:
        m_pCmdSource->OnEvent(0x1D, 0, 0);
        return 1;

    default:
        BSAssertFail();
        return 1;
    }
    return 1;
}

int CGObjCOS::IHaveTradeItem()
{
    if (!m_Inventory.m_pOwner || m_Inventory.m_nType == -1)
        return 0;
    BYTE bySlot = 0xFF;
    return m_Inventory.FindItemHasSameTID(FALSE, 0, m_Inventory.m_nSize,
                                       COS_TID_TRADE_GOODS, &bySlot) != NULL;
}

int CGObjCOS::GetWorldLayerEventHandlers2()
{
    if (!m_Inventory.m_pOwner || m_Inventory.m_nType == -1)
        return 0;
    BYTE bySlot = 0xFF;
    return m_Inventory.FindItemHasSameTID(FALSE, 0, m_Inventory.m_nSize,
                                       COS_TID_188, &bySlot) != NULL;
}

int CGObjCOS::IsTraderSideJob()
{
    if (!m_pOwner)
        BSAssertFail();
    return m_pOwner->IsTraderSideJob();
}

int CGObjCOS::IsThiefSideJob()
{
    if (!m_pOwner)
        BSAssertFail();
    return m_pOwner->IsThiefSideJob();
}

int CGObjCOS::IsJobEnemy(DWORD_PTR dwArg1)
{
    if (!m_pOwner)
        BSAssertFail();
    return m_pOwner->IsJobEnemy(dwArg1);
}

__int64 CGObjCOS::GetInventoryValue()
{
    int nSize = m_Inventory.m_nSize;
    __int64 nValue = 0;
    for (int nSlot = 0; nSlot < nSize; ++nSlot)
    {
        CGItem* pItem = m_Inventory.GetItem(nSlot);
        if (!pItem)
            continue;
        int nCount = pItem->GetStockCount();
        nValue += (__int64)(pItem->GetRefPrice() * nCount);
    }
    return nValue;
}

void CGObjCOS::Update(float fElapsed)
{
    CGObjChar::Update(fElapsed);
}

BOOL CGObjCOS::StartMove(const GOBJ_MOVE_INFO* pInfo)
{
    if (CGObjMobile::StartMove(pInfo) != 1)
        return FALSE;
    if (m_pOwner && m_pOwner->IsRiding() == 1 && static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide() == this)
        m_pOwner->StartMove(pInfo);
    return TRUE;
}

void CGObjCOS::StopMove(float fAngle, int nArg2)
{
    CGObjChar::StopMove(fAngle, nArg2);
    if (m_pOwner && m_pOwner->IsRiding() && m_pOwner->IsMoving()
        && static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide() == this)
    {
        m_pOwner->StopMove(fAngle, nArg2);
    }
}

void CGObjCOS::StopTurn(float fAngle)
{
    CGObjMobile::StopTurn(fAngle);
    if (m_pOwner && m_pOwner->IsRiding() && static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide() == this)
        m_pOwner->StopTurn(fAngle);
}

void CGObjCOS::UpdateSpeed()
{
    CGObjChar::UpdateSpeed();
    if (m_pOwner && m_pOwner->IsRiding() && static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide() == this)
        m_pOwner->UpdateSpeed();
}

// The original returns what the last call left in eax (the owner's slot 336 or the owner
// pointer when the owner does not ride this); the rewrite returns the result of the own move.
int CGObjCOS::MoveBy(const Vector3* pStep)
{
    int nResult = CGObjMobile::MoveBy(pStep);
    if (m_pOwner && m_pOwner->IsRiding() == 1 && static_cast<CGObjPC*>(m_pOwner)->m_COSManager.GetRide() == this)
    {
        // The place is copied field by field; its WORD +0x0A is not set.
        const GOBJ_PLACE& cur = GetPlace();
        GOBJ_PLACE place;
        place.dw00 = cur.dw00;
        place.dw04 = cur.dw04;
        place.wRegionID = cur.wRegionID;
        place.x = cur.x;
        place.y = cur.y;
        place.z = cur.z;
        if (m_pOwner->vf392((DWORD_PTR)pStep) == 1)
            nResult = m_pOwner->MoveToPlace(place, 0);
    }
    return nResult;
}

void CGObjCOS::SetSpeedMode(BYTE byMode)
{
    CGObjChar::SetSpeedMode(byMode);
    SendStateChange(1, (BYTE)((byMode != 0) + 2));
}

int CGObjCOS::CanChangeRegion(DWORD_PTR dwFrom, DWORD_PTR dwTo)
{
    if (!dwTo)
        return 0;
    if (!m_pOwner)
        return 0;
    if (!dwFrom || !IsCart() || m_pOwner->GetJobState() != 2 || !((CRegion*)dwFrom)->m_pRef->IsBattleField
        || ((CRegion*)dwTo)->m_pRef->IsBattleField)
    {
        return 1;
    }
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0x300C);
    WORD wError = 0xC01;
    *pMsg << wError;
    m_pOwner->SendMsgToPeer(pMsg);
    return 0;
}

void CGObjCOS::OnDeath(DWORD_PTR dwArg1)
{
    if (m_pOwner && IsVehicle() == 1)
    {
        CGObjChar* pAttacker = CGame::FindObjectByID(m_dwLastAttackerID);
        if ((BYTE)CGObjPC::GetAbnormalPvPValue(pAttacker, m_pOwner) == 2)
            return;
    }
    CGObjNPC::OnDeath(dwArg1);
}

int CGObjCOS::CountSpecialtyGoods()
{
    int nSize = m_Inventory.m_nSize;
    int nCount = 0;
    for (int nSlot = 0; nSlot < nSize; ++nSlot)
    {
        CGItem* pItem = m_Inventory.GetItem(nSlot);
        if (pItem && (pItem->IsSpecialty() || pItem->IsSpecialtyType2()))
            nCount += pItem->GetStockCount();
    }
    return nCount;
}

WORD CGObjCOS::GetRarityFactor(const WORD* pwRarity)
{
    switch (*pwRarity)
    {
    case 1:
        return 40;
    case 2:
        return 30;
    default:
        BSAssertFail();
        LogPrintf(0x2000001, "COS Rarity Input Error : Input Value = [ %d ]", *pwRarity);
        return 0;
    }
}

BS_IMPLEMENT_RUNTIME_CLASS(CGObjCOS_Cart, NULL, NULL, &CGObjCOS::classCGObjCOS)

// The pool of the carts (the dynamic initializer sub_4D3180, exit function sub_4D3250; PopFree
// sub_4D3580, AllocItemBlock sub_4D3A10, Free sub_4D3310).
CChunkAllocatorST<CGObjCOS_Cart> CGObjCOS_Cart::s_Pool(NULL, 0, 500, "CGObjCOS_Cart");

// sub_4D2DF0 (CGObjFactory::NewObject, TypeID 1-2-3, the cart)
CGObj* GObjPool_New1_2_3_2()
{
    return GObjPool_New(CGObjCOS_Cart::s_Pool);
}

CGObjCOS_Cart::CGObjCOS_Cart()
{
}

CGObjCOS_Cart::~CGObjCOS_Cart()
{
}

// sub_4D95C0 (also CGObjCOS_Summoned::Reset, GObjCOS_Summoned.cpp)
void CGObjCOS_Cart::Reset()
{
    CGObjCOS::Reset();
}

void CGObjCOS_Cart::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjCOS_Cart");
}

void CGObjCOS_Cart::Release()
{
    CGObjCOS::Release();
}

const char* CGObjCOS_Pet::GetCharName()
{
    return ((CInstanceCOS*)m_pRecord)->CharName.c_str();
}

CTimedJobManager* CGObjCOS_Pet::vf374()
{
    return &m_TimedJobMgr;
}

DWORD CParty::RotateMembers(BYTE* pParty)
{
    std::list<void*>& listMember = ((CParty*)pParty)->m_list20;
    if (listMember.empty())
        return 0;
    void* pMember = listMember.front();
    listMember.erase(listMember.begin());
    listMember.push_back(pMember);
    return ((sPartyMember*)pMember)->m_Info.m_dwID;
}
