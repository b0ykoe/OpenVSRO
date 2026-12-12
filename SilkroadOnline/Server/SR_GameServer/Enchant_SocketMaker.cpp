#include "SR_GameServer/Enchant_SocketMaker.h"

#include <stdlib.h>
#include <time.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_BindOptionWithItem.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/Enchant_EnchantAvatarItem.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataShop.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GItemEquip.h"
#include "BSLib/DB/Database.h"

namespace
{

// The instance table of the binding options (CInstanceBindingOptionWithItem).
const unsigned int SHARD_TABLE_BINDING_OPTION = 51;

// The _LogItem operation of a socket change; the "item" argument carries the job and the
// parameter the kind (1 new socket, 2 stone inserted, 3 stone erased).
const BYTE LOG_ITEM_SOCKET = 0x9F;

inline WORD GetTypeID(CGItem* pItem)
{
    WORD wTypeID;
    return *((CGObj*)pItem)->GetTID(&wTypeID);
}

inline const RefObjItem* GetRefItem(CGItem* pItem)
{
    return static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
}

// sub_504520 (CEnchant_SocketMaker / CEnchant_SocketStoneEraser slot 0): an equipment into
// entry 0 of the object.
WORD SocketSetTarget(CEnchant* pEnchant, DWORD dwSlot, CGItem* pItem)
{
    if (!pItem)
        return 2;
    if (!pItem->IsEquip())
        return SOCKET_ERR_WRONG_ITEM;
    if (pEnchant->m_aEntry[0].dw4)
        return SOCKET_ERR_ENTRY_USED;
    pEnchant->m_aEntry[0].dwSlot = dwSlot;
    pEnchant->m_aEntry[0].dw4 = (DWORD_PTR)pItem;
    pEnchant->m_aEntry[0].dw8 = 1;
    return 1;
}

// sub_504810 (CEnchant_SocketMaker / CEnchant_SocketStoneEraser slot 2): the items of the
// object's entries out of the inventory (DelItem_EXT kind 6 for an item 3-2-3-1), the target
// only with bWithTarget.
void SocketConsumeItems(CEnchant* pEnchant, BOOL bWithTarget)
{
    int nResult = 0;
    for (int i = 0; i < 5; ++i)
    {
        CEnchant::Entry& entry = pEnchant->m_aEntry[i];
        CGItem* pItem = (CGItem*)entry.dw4;
        if (!pItem || (i == 0 && !bWithTarget))
            continue;
        if (InstanceItem_IsTypeID(GetTypeID(pItem), 2, 3, 1))
            pEnchant->m_pPC->DelItem_EXT(6, (BYTE)entry.dwSlot, entry.dw8, (DWORD_PTR)&nResult, 4,
                                         0);
        else
            pEnchant->m_pPC->DelItem_EXT(0, (BYTE)entry.dwSlot, entry.dw8, (DWORD_PTR)&nResult, 4,
                                         0);
    }
}

// The table of the binding options, the way the socket functions check it: both the short
// vector and a NULL table assert.
CDBTable* GetBindingOptionTable()
{
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(SHARD_TABLE_BINDING_OPTION);
    if (!pTable)
        BSAssertFail();
    return pTable;
}

// sub_505150 (stone in eax, target in esi): Params[1] of the stone names the item kind it fits:
// 1 the weapons, 2 the armor parts of TypeID4 3.
WORD CheckStoneKind(CGItem* pStone, CGItem* pTarget)
{
    const RefObjItem* pRef = GetRefItem(pStone);
    if (!pRef)
        return SOCKET_ERR_STONE_KIND;
    int nKind = pRef->Params[1].Param;
    WORD wTypeID = GetTypeID(pTarget);
    WORD wTID3 = wTypeID & 0x780;
    WORD wTID4 = wTypeID & 0xF800;
    if (nKind == 1)
    {
        // BUG(GS-792): TypeID3 6 (weapon) is tested only together with TypeID4 2; an item of
        // any kind with TypeID4 3 .. 15 passes.
        if ((wTID3 == 0x300 && wTID4 == 0x1000) || (wTID4 >= 0x1800 && wTID4 <= 0x7800))
            return 1;
        return SOCKET_ERR_STONE_KIND;
    }
    if (nKind != 2 ||
        (wTID3 != 0x80 && wTID3 != 0x100 && wTID3 != 0x180 && wTID3 != 0x480 && wTID3 != 0x500 &&
         wTID3 != 0x580))
    {
        return SOCKET_ERR_STONE_KIND;
    }
    if (wTID4 != 0x1800)
        return SOCKET_ERR_STONE_KIND;
    return 1;
}

// sub_5048E0 / sub_504C00: the first item 3-3-11-nTypeID4 of the inventory (slots 13 up to
// the inventory size, inclusive) goes to entry 1 of the object.
WORD SocketFindStone(CEnchant* pEnchant, int nTypeID4)
{
    CGObjPC* pPC = pEnchant->m_pPC;
    int nLast = pPC->m_Inventory.m_nSize;
    for (int nSlot = 13; nSlot <= nLast; ++nSlot)
    {
        CGItem* pItem = pPC->GetInventoryItem(nSlot);
        if (pItem && InstanceItem_IsTypeID(GetTypeID(pItem), 3, 11, nTypeID4))
        {
            pEnchant->m_aEntry[1].dwSlot = nSlot;
            pEnchant->m_aEntry[1].dw4 = (DWORD_PTR)pItem;
            pEnchant->m_aEntry[1].dw8 = 1;
            break;
        }
    }
    return pEnchant->m_aEntry[1].dw4 != 0 ? 1 : SOCKET_ERR_NO_STONE;
}

}  // namespace

// 0x506380 / 0x504D00 for the three socket classes.
#define SOCKET_DEFINE_CONST_SLOTS(Class)                                            \
    WORD Class::Slot05()                                                            \
    {                                                                               \
        return 1;                                                                   \
    }                                                                               \
    int Class::GetSuccessRatio()                                                    \
    {                                                                               \
        return 100;                                                                 \
    }                                                                               \
    int Class::SumSuccessRatio()                                                    \
    {                                                                               \
        return 100;                                                                 \
    }

// ---------------------------------------------------------------------------------------------
// CEnchant_SocketMaker

CEnchant_SocketMaker::CEnchant_SocketMaker(CGObjPC* pPC, BYTE bySocket)
    : CEnchant(pPC)
{
    m_bySocket = bySocket;
}

WORD CEnchant_SocketMaker::SetItem(DWORD dwSlot, CGItem* pItem)
{
    return SocketSetTarget(this, dwSlot, pItem);
}

WORD CEnchant_SocketMaker::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult != 1)
        return wResult;
    CGItem* pTarget = (CGItem*)m_aEntry[0].dw4;
    const RefObjItem* pRef = GetRefItem(pTarget);
    DWORD dwMax = pRef ? (DWORD)pRef->Params[15].Param : 0;
    if (pTarget->GetBindingOption1() >= dwMax)
        return SOCKET_ERR_SOCKETS_FULL;
    if (pTarget->GetSocketState(m_bySocket))
        return SOCKET_ERR_SOCKET_EXISTS;
    return BlessItem(pdwFlags);
}

void CEnchant_SocketMaker::ConsumeItems(BOOL bWithTarget)
{
    SocketConsumeItems(this, bWithTarget);
}

WORD CEnchant_SocketMaker::CheckItems()
{
    CGItem* pTarget = (CGItem*)m_aEntry[0].dw4;
    if (!pTarget)
        return SOCKET_ERR_NO_TARGET;
    if (!m_aEntry[1].dw4)
        return SOCKET_ERR_NO_STONE;
    const RefObjItem* pRef = GetRefItem(pTarget);
    if (pRef && pRef->Params[15].Param > 0)
        return 1;
    return SOCKET_ERR_NO_SOCKETS;
}

SOCKET_DEFINE_CONST_SLOTS(CEnchant_SocketMaker)

WORD CEnchant_SocketMaker::BlessItem(DWORD* pdwFlags)
{
    CDBTable* pTable = GetBindingOptionTable();
    if (!pTable)
        return 2;
    CInstanceBindingOptionWithItem* pOption =
        (CInstanceBindingOptionWithItem*)((CDBTable*)pTable)->CreateRecord();
    pOption->InitData();
    CGItem* pTarget = (CGItem*)m_aEntry[0].dw4;
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nItemDBID, pTarget->GetID64());
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nSlot, m_bySocket);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::bOptType, (BYTE)1);
    pOption->m_qwDirty = 0;
    AQ_BindOptionWithItem* pJob = AQ_BindOptionWithItem::Alloc();
    if (!pJob->Init(m_pPC, BIND_OPTION_KIND_0, pOption))
    {
        pJob->ReturnToPool();
        ((CDBTable*)pTable)->FreeRecord(pOption);
        return 2;
    }
    if (!GameDBJob_Post(pJob, 1))
        return 2;
    pTarget->AddBindingOption(1, pOption);
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_SOCKET, (BYTE)m_aEntry[1].dwSlot,
                                        (BYTE)m_aEntry[0].dwSlot, 1, 0, (CGItem*)pJob,
                                        (const void*)1, 0);
    *pdwFlags = 1;
    return 1;
}

WORD CEnchant_SocketMaker::FindStone()
{
    return SocketFindStone(this, 10);
}

// ---------------------------------------------------------------------------------------------
// CEnchant_SocketStoneEraser

CEnchant_SocketStoneEraser::CEnchant_SocketStoneEraser(CGObjPC* pPC, BYTE bySocket)
    : CEnchant(pPC)
{
    m_bySocket = bySocket;
}

WORD CEnchant_SocketStoneEraser::SetItem(DWORD dwSlot, CGItem* pItem)
{
    return SocketSetTarget(this, dwSlot, pItem);
}

WORD CEnchant_SocketStoneEraser::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult != 1)
        return wResult;
    if (((CGItem*)m_aEntry[0].dw4)->GetSocketState(m_bySocket) == 2)
        return BlessItem(pdwFlags);
    return SOCKET_ERR_SOCKET_EMPTY;
}

void CEnchant_SocketStoneEraser::ConsumeItems(BOOL bWithTarget)
{
    SocketConsumeItems(this, bWithTarget);
}

WORD CEnchant_SocketStoneEraser::CheckItems()
{
    if (!m_aEntry[0].dw4)
        return SOCKET_ERR_NO_TARGET;
    return m_aEntry[1].dw4 != 0 ? 1 : SOCKET_ERR_NO_STONE;
}

SOCKET_DEFINE_CONST_SLOTS(CEnchant_SocketStoneEraser)

WORD CEnchant_SocketStoneEraser::BlessItem(DWORD* pdwFlags)
{
    CGItem* pTarget = (CGItem*)m_aEntry[0].dw4;
    CInstanceBindingOptionWithItem* pOption = pTarget->GetBindOption(m_bySocket);
    if (!pOption)
    {
        // The 64-bit item ID goes to %I64d, and the source file, function and line are passed
        // (the original passes neither).
        __int64 nItemID = pTarget->GetID64();
        DWORD dwJID = m_pPC->GetJID();
        LogPrintf(0x1000000,
                  "## Invalid socket slot used!! [Slot:%d / JID:%d / ITEMDBID:%I64d] ## %s %s %d",
                  m_bySocket, dwJID, nItemID, __FILE__, __FUNCTION__, __LINE__);
        return SOCKET_ERR_INVALID_SLOT;
    }
    int nOldOptID = pOption->nOptID;
    BYTE byOldOptLvl = pOption->nOptLvl;
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptID, 0);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptLvl, (BYTE)0);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptValue, 0);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nParam1, 0);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nParam2, 0);
    AQ_BindOptionWithItem* pJob = AQ_BindOptionWithItem::Alloc();
    if (!pJob->Init(m_pPC, BIND_OPTION_KIND_1, pOption))
    {
        pJob->ReturnToPool();
        return 2;
    }
    if (!GameDBJob_Post(pJob, 1))
        return 2;
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_SOCKET, (BYTE)m_aEntry[1].dwSlot,
                                        (BYTE)m_aEntry[0].dwSlot, (DWORD)nOldOptID,
                                        (__int64)byOldOptLvl, (CGItem*)pJob, (const void*)3, 0);
    *pdwFlags = 1;
    return 1;
}

WORD CEnchant_SocketStoneEraser::FindStone()
{
    return SocketFindStone(this, 9);
}

// ---------------------------------------------------------------------------------------------
// CEnchant_SocketStoneInserter

CEnchant_SocketStoneInserter::CEnchant_SocketStoneInserter(CGObjPC* pPC, BYTE bySocket)
    : CEnchant(pPC)
{
    m_bySocket = bySocket;
}

WORD CEnchant_SocketStoneInserter::SetItem(DWORD dwSlot, CGItem* pItem)
{
    if (!pItem)
        return 2;
    int nIndex;
    if (pItem->IsEquip())
    {
        nIndex = 0;
    }
    else
    {
        // sub_5081E0: the socket stone 3-3-11-8.
        if (!InstanceItem_IsTypeID(GetTypeID(pItem), 3, 11, 8))
            return SOCKET_ERR_WRONG_ITEM;
        nIndex = 1;
    }
    PC_MAKESTUFF_ENTRY* pEntry = GetEntries() + nIndex;
    if (pEntry->dw4)
        return SOCKET_ERR_ENTRY_USED;
    pEntry->dwSlot = dwSlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = 1;
    return 1;
}

WORD CEnchant_EnchantMagicStone::CheckItems()
{
    return CEnchant::CheckItems();
}

WORD CEnchant_SocketStoneInserter::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult == 1)
        return BlessItem(pdwFlags);
    return wResult;
}

WORD CEnchant_SocketStoneInserter::CheckItems()
{
    return CEnchant::CheckItems();
}

SOCKET_DEFINE_CONST_SLOTS(CEnchant_SocketStoneInserter)

WORD CEnchant_SocketStoneInserter::BlessItem(DWORD* pdwFlags)
{
    CGItem* pTarget = GetTarget();
    CGItem* pStone = GetStone();
    CInstanceBindingOptionWithItem* pOption = pTarget->GetBindOption(m_bySocket);
    if (!pOption)
        return SOCKET_ERR_NO_SOCKET;
    if (pOption->nOptID)
        return SOCKET_ERR_SOCKET_USED;
    CInstanceItem::BindingOptionList* pList = pTarget->FindBindingOptions(1);
    DWORD dwStoneID = pStone->GetRefObjID();
    CInstanceItem::BindingOptionList::iterator it = pList->begin();
    while (it != pList->end() && (DWORD)(*it)->nParam1 != dwStoneID)
        ++it;
    if (it != pList->end())
        return SOCKET_ERR_SAME_STONE;
    int nStoneDegree = pStone->GetDegree();
    if (pTarget->GetDegree() < nStoneDegree)
        return SOCKET_ERR_DEGREE;
    if (CheckStoneKind(pStone, pTarget) != 1)
        return SOCKET_ERR_STONE_KIND;

    const RefObjItem* pRef = GetRefItem(pStone);
    DWORD dwGroupID = pRef ? (DWORD)pRef->Params[0].Param : 0;
    CReferenceData::RefMagicOptGroupVector vecRow;
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    if (!pRefData->GetMagicOptGroup(dwGroupID, vecRow))
    {
        BSAssertFail();
        LogPrintf(0x2000000, "Invalid RefMagicOptGroup ID is used!! [MagicOptGroupID:%d]",
                  dwGroupID);
        return 2;
    }
    // BUG(GS-793): the global random generator is seeded with the time on every insertion.
    srand(1);
    srand((unsigned int)time(NULL));
    // The lowest MLevel of the last row and three random rows; the row count is cut to a BYTE
    // (an empty group throws in at()).
    BYTE byLast = (BYTE)(vecRow.size() - 1);
    RefMagicOptGroup* pRow = vecRow.at(byLast);
    int nCount = byLast + 1;
    BYTE byPick = 0;
    do
    {
        BYTE byIndex = (BYTE)(abs(rand()) % nCount);
        if (pRow->MLevel > vecRow.at(byIndex)->MLevel)
            pRow = vecRow.at(byIndex);
        ++byPick;
    }
    while (byPick < 3);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptID, (int)pRow->MagicOptID);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptLvl, pRow->MLevel);
    pOption->SetColumn(&InstanceBindingOptionWithItemData::nParam1, (int)pStone->GetRefObjID());
    AQ_BindOptionWithItem* pJob = AQ_BindOptionWithItem::Alloc();
    if (!pJob->Init(m_pPC, BIND_OPTION_KIND_1, pOption))
    {
        pJob->ReturnToPool();
        return 2;
    }
    if (!GameDBJob_Post(pJob, 1))
        return 2;
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_SOCKET, (BYTE)GetEntry(1)->dwSlot,
                                        (BYTE)GetEntry(0)->dwSlot, (DWORD)pOption->nOptID,
                                        (__int64)pOption->nOptLvl, (CGItem*)pJob,
                                        (const void*)2, 0);
    *pdwFlags = 1;
    return 1;
}
