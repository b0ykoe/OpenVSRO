#include "SR_GameServer/Enchant_Reinforce.h"

#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_BindOptionWithItem.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GItemStorage.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/Enchant_SocketStoneInserter.h"
#include <new>
#include <string>
#include "BSNet/Msg.h"
#include "SR_GameServer/Bless_AvatarItemWithNPC.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/Enchant_EnchantAvatarItem.h"
#include "SR_GameServer/Enchant_SocketMaker.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "BSLib/DB/Database.h"

namespace
{

enum
{
    MAGPARAM_ATHA   = 0x61746861,   // 'atha' keeps the item when it would be destroyed
    MAGPARAM_LUCK   = 0x6C75636B,   // 'luck' +5 to the ratio
    MAGPARAM_SOLI   = 0x736F6C69,   // 'soli' keeps the durability
    MAGPARAM_ASTR   = 0x61737472,   // 'astr' the plus falls to 4 instead of 0
    MAGPARAM_DURA   = 0x64757261,   // 'dura'
};

// The results of the reinforcement.
enum
{
    REINFORCE_ERR_NO_ITEMS          = 0x5407,   // the storage item holds nothing
    REINFORCE_ERR_KIND              = 0x5409,   // the elixir does not fit the item kind
    REINFORCE_ERR_DEGREE            = 0x540A,   // the probability item has another degree
    REINFORCE_ERR_MAX_PLUS          = 0x540F,   // the plus is 250
    REINFORCE_ERR_WRONG_ITEM        = 0x5410,
    REINFORCE_ERR_ENTRY_USED        = 0x5412,
    REINFORCE_ERR_NO_ATHA           = 0x5420,
    REINFORCE_ERR_HAS_OPTION        = 0x5426,   // the item has a type 2 binding option
    REINFORCE_ERR_GRADE             = 0x5427,   // the stone's ItemClass is below the grade
};

// The _LogItem operations.
const BYTE LOG_ITEM_REINFORCE_SUCCESS   = 0x5A;

const BYTE LOG_ITEM_REINFORCE_FAIL      = 0x5B;

const BYTE LOG_ITEM_UPPER_REINFORCE     = 0xA0;

// The instance table of the binding options (CInstanceBindingOptionWithItem).
const unsigned int SHARD_TABLE_BINDING_OPTION = 51;

inline WORD GetTypeID(CGItem* pItem)
{
    WORD wTypeID;
    return *((CGObj*)pItem)->GetTID(&wTypeID);
}

inline const RefObjItem* GetRefItem(CGItem* pItem)
{
    return static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
}

inline int GetRefParam(const RefObjItem* pRef, int nIndex)
{
    return pRef ? pRef->Params[nIndex].Param : 0;
}

inline RefMagicOptTables& GameRef_GetMagicOpt()
{
    return GetSingleton_CGameReferenceData()->m_MagicOpt;
}

// The target record back to the database (sub_9742D0 + AQ_BrutalQuery).
void PostItemUpdate(CGItem* pItem)
{
    std::string strQuery;
    pItem->GetRecord()->BuildUpdate(strQuery, -1);
    if (strQuery.size())
        AQ_BrutalQuery::Post(strQuery);
}

// The answers.
const WORD MSG_REINFORCE_ACK        = 0xB150;

const WORD MSG_STONE_ENCHANT_ACK    = 0xB151;

const WORD MSG_AVATAR_ENCHANT       = 0x34A8;

// The results of the requests.
enum
{
    MAKESTUFF_ERR_NOT_EQUIP         = 0x5408,
    MAKESTUFF_ERR_DEVIL_SPIRIT      = 0x540F,
    MAKESTUFF_ERR_NO_COUNT          = 0x5413,   // a request with no item
    MAKESTUFF_ERR_INVALID_SLOT      = 0x5414,
    MAKESTUFF_ERR_DB_JOB            = 0x5428,   // result flag 0x40
};

// The character state the requests set and clear (slot 171).
const DWORD CHAR_STATE_MAKESTUFF = 15;

// The stream 0xCD3A80 (g_PCDataStream) attached to a packet (sub_42C8F0).
inline CMsgStream& PCDataStream_Attach(CMsg* pMsg)
{
    CMsgStream& stream = g_PCDataStream;
    new (&stream) CMsgStream(pMsg);
    return stream;
}

// The answer of a failed make-stuff request by its kind (3, 6, 8: 0xB150; 4, 5: 0xB151; 7:
// 0x34A8); nothing for another kind.
void SendMakeStuffError(CGObjPC* pPC, BYTE byKind, WORD wResult)
{
    switch (byKind)
    {
    case 3:
    case 6:
    case 8:
        pPC->SendError(MSG_REINFORCE_ACK, wResult);
        break;
    case 4:
    case 5:
        pPC->SendError(MSG_STONE_ENCHANT_ACK, wResult);
        break;
    case 7:
        pPC->SendError(MSG_AVATAR_ENCHANT, wResult);
        break;
    }
}

// The enchant object of a make-stuff kind (sub_506740 / sub_507CF0); NULL for kind 6 and any
// other.
CEnchant* CreateEnchant(CGObjPC* pPC, BYTE byKind)
{
    switch (byKind)
    {
    case MAKESTUFF_KIND_REINFORCE:
        return new CEnchant_Reinforce(pPC);
    case MAKESTUFF_KIND_MAGIC_STONE:
        return new CEnchant_EnchantMagicStone(pPC);
    case MAKESTUFF_KIND_ATTR_STONE:
        return new CEnchant_EnchantAttrStone(pPC);
    case MAKESTUFF_KIND_AVATAR:
        return new CEnchant_EnchantAvatarItem(pPC);
    case MAKESTUFF_KIND_UPPER_REINFORCE:
        return new CEnchant_UpperReinforce(pPC);
    }
    return NULL;
}

// CEnchant has no virtual destructor: the binary frees every enchant object with a plain
// operator delete and leaks the text of an avatar enchantment. The avatar enchantment, the only
// one with a member to destroy, is deleted through its own type.
inline void FreeEnchant(CEnchant* pEnchant)
{
    CEnchant_EnchantAvatarItem* pAvatar = dynamic_cast<CEnchant_EnchantAvatarItem*>(pEnchant);
    if (pAvatar)
    {
        delete pAvatar;
        return;
    }
    operator delete(pEnchant);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CEnchant_Reinforce

CEnchant_Reinforce::CEnchant_Reinforce(CGObjPC* pPC)
    : CEnchant(pPC)
{
}

WORD CEnchant_Reinforce::SetItem(DWORD dwSlot, CGItem* pItem)
{
    int nIndex;
    if (pItem->IsEquip())
    {
        if (pItem->GetRecord()->OptLevel >= 250)
            return REINFORCE_ERR_MAX_PLUS;
        nIndex = 0;
    }
    else if (pItem->IsReinforceRecipe())
    {
        nIndex = 1;
    }
    else if (!pItem->IsReinforceProbUP())
    {
        // sub_44A930: the storage item 3-2-3-1.
        if (!InstanceItem_IsTypeID(GetTypeID(pItem), 2, 3, 1))
            return REINFORCE_ERR_WRONG_ITEM;
        if (static_cast<CGItemStorage*>(pItem)->CountStoredItems() < 1)
            return REINFORCE_ERR_NO_ITEMS;
        nIndex = 1;
    }
    else
    {
        nIndex = 3;
    }
    PC_MAKESTUFF_ENTRY* pEntry = GetEntries() + nIndex;
    if (pEntry->dw4)
        return REINFORCE_ERR_ENTRY_USED;
    pEntry->dwSlot = dwSlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = 1;
    return 1;
}

WORD CEnchant_Reinforce::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult != 1)
        return wResult;
    wResult = Slot05();
    if (wResult != 1)
        return wResult;
    int nRatio = SumSuccessRatio();
    if (nRatio < 10)
        nRatio = 10;
    else if (nRatio >= 100)
        nRatio = 100;
    if (rand() % 100 >= nRatio)
    {
        OnFail(pdwFlags);
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_REINFORCE_FAIL,
                                            (BYTE)GetEntry(0)->dwSlot, 0xFF, *pdwFlags, 0, NULL,
                                            NULL, 0);
    }
    else
    {
        PC_MAKESTUFF_ENTRY* pEntry = GetEntry(0);
        WORD wBefore = ((CGItem*)pEntry->dw4)->GetOptLevel(TRUE, 0);
        BlessItem(pdwFlags);
        DWORD dwLog = wBefore | ((DWORD)((CGItem*)pEntry->dw4)->GetOptLevel(TRUE, 0) << 16);
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_REINFORCE_SUCCESS,
                                            (BYTE)pEntry->dwSlot, 0xFF, dwLog, 0, NULL, NULL, 0);
    }
    if (!(*pdwFlags & 0x10))
    {
        CGItem* pTarget = GetTarget();
        if (*pdwFlags)
            static_cast<CGItemEquip*>(pTarget)->UpdateStats(0);
        PostItemUpdate(pTarget);
    }
    return 1;
}

WORD CEnchant_Reinforce::CheckItems()
{
    WORD wResult = CEnchant::CheckItems();
    if (wResult != 1)
        return wResult;
    WORD wTargetTID = GetTypeID(GetTarget());
    CGItem* pElixir = GetStone();
    DWORD dwKinds;
    DWORD dwKinds2;
    if (InstanceItem_IsTypeID(GetTypeID(pElixir), 2, 3, 1))
    {
        // The elixir inside the storage item.
        CGItem* pInner = pElixir->GetLinkedStorage()->GetItem(0);
        if (!pInner)
        {
            BSAssertFail();
            return 2;
        }
        const RefObjItem* pRef = GetRefItem(pInner);
        dwKinds = pRef ? pRef->Params[0].Param : 0;
        dwKinds2 = pRef ? pRef->Params[4].Param : 0;
    }
    else
    {
        const RefObjItem* pRef = GetRefItem(GetStone());
        dwKinds = pRef ? pRef->Params[0].Param : 0;
        dwKinds2 = pRef ? pRef->Params[4].Param : 0;
    }
    WORD wTID3 = (wTargetTID >> 7) & 0xF;
    for (int nShift = 24; wTID3 != (BYTE)(dwKinds >> nShift) &&
                          wTID3 != (BYTE)(dwKinds2 >> nShift);)
    {
        nShift -= 8;
        if (nShift < 0)
            return REINFORCE_ERR_KIND;
    }
    return 1;
}

WORD CEnchant_Reinforce::Slot05()
{
    PC_MAKESTUFF_ENTRY* pEntry = GetEntry(0);
    CGItem* pTarget = (CGItem*)pEntry->dw4;
    if (!pTarget)
        return ENCHANT_ERR_NO_TARGET;
    int nDegree = pTarget->GetDegree();
    CGItem* pProb = (CGItem*)GetEntry(3)->dw4;
    if (pProb && nDegree != GetRefParam(GetRefItem(pProb), 0))
        return REINFORCE_ERR_DEGREE;
    if (!GetEntry(4)->dw4)
        return 1;
    WORD wID = 0;
    WORD wHigh;
    DWORD dwValue;
    mfunc_desc* pDesc;
    if (((CGItem*)pEntry->dw4)->FindMagParam(MAGPARAM_ATHA, &wHigh, &dwValue, &pDesc, &wID) ==
        -1)
    {
        return REINFORCE_ERR_NO_ATHA;
    }
    return 1;
}

BOOL CEnchant_Reinforce::ConsumeMagParam(DWORD dwCode, DWORD* pdwOut)
{
    *pdwOut = 0;
    WORD wID = 0;
    DWORD dwValue = 0;
    mfunc_desc* pDesc = NULL;
    WORD wHigh;
    PC_MAKESTUFF_ENTRY* pEntry = GetEntry(0);
    int nIndex = ((CGItem*)pEntry->dw4)->FindMagParam(dwCode, &wHigh, &dwValue, &pDesc, &wID);
    if (nIndex == -1)
        return FALSE;
    if (dwValue <= 1)
        ((CGItem*)pEntry->dw4)->RemoveMagParam(nIndex);
    else
        ((CGItem*)pEntry->dw4)->SetMagParam(nIndex, wID, dwValue - 1);
    // +14 of the descriptor (the maximum of a range).
    *pdwOut = static_cast<const mfunc_single_range*>(pDesc)->m_dwMax;
    return TRUE;
}

int CEnchant_Reinforce::GetItemRatio(CGItem* pItem, int nOptLevel)
{
    if (!pItem->IsReinforceRecipe() && !pItem->IsReinforceProbUP() &&
        !InstanceItem_IsTypeID(GetTypeID(pItem), 2, 3, 1))
    {
        return 0;
    }
    if (InstanceItem_IsTypeID(GetTypeID(pItem), 2, 3, 1))
    {
        CGItem* pInner = pItem->GetLinkedStorage()->GetItem(0);
        if (!pInner)
        {
            BSAssertFail();
            return 0;
        }
        pItem = pInner;
    }
    // Params[1 .. 3] hold four ratios each (plus 0 .. 3, 4 .. 7, 8 .. 11 and above), the first
    // in the high byte.
    int nParam = nOptLevel / 4 + 1;
    if (nParam < 1)
        nParam = 1;
    else if (nParam >= 3)
        nParam = 3;
    int nByte = nOptLevel >= 12 ? 3 : nOptLevel % 4;
    BYTE byShift = (BYTE)(3 - nByte);
    const RefObjItem* pRef = GetRefItem(pItem);
    if (!pRef)
        return 0;
    return (BYTE)((DWORD)pRef->Params[nParam].Param >> (8 * byShift));
}

int CEnchant_Reinforce::GetSuccessRatio()
{
    int nOptLevel = GetTarget()->GetRecord()->OptLevel;
    int nRatio = GetItemRatio(GetStone(), nOptLevel);
    CGItem* pProb = (CGItem*)GetEntry(3)->dw4;
    if (pProb)
    {
        if (nRatio >= 100)
            return nRatio;
        nRatio += GetItemRatio(pProb, nOptLevel);
    }
    if (nRatio < 100)
    {
        DWORD dwOut = 0;
        if (ConsumeMagParam(MAGPARAM_LUCK, &dwOut) == 1)
            nRatio += 5;
    }
    return nRatio;
}

// ---------------------------------------------------------------------------------------------
// The steps of the tick

void CGObjPC::ExecuteMakeStuff()
{
    PC_MAKESTUFF_STATE& state = m_MakeStuff;
    WORD wResult;
    CEnchant* pEnchant = NULL;
    switch (state.by01)
    {
    case MAKESTUFF_KIND_REINFORCE:
    case MAKESTUFF_KIND_MAGIC_STONE:
    case MAKESTUFF_KIND_ATTR_STONE:
    case MAKESTUFF_KIND_AVATAR:
    case MAKESTUFF_KIND_UPPER_REINFORCE:
        pEnchant = CreateEnchant(this, state.by01);
        break;
    case 6:
        break;
    default:
        BSAssertFail();
        break;
    }
    if (!pEnchant)
    {
        wResult = 2;
    }
    else
    {
        DWORD dwFlags = 0;
        wResult = pEnchant->Execute(&dwFlags);
        if (wResult == 1 && (dwFlags & 0x40))
            wResult = MAKESTUFF_ERR_DB_JOB;
        if (wResult == 1 && !(dwFlags & 0x40))
        {
            BYTE byDestroyed = (dwFlags & 0x10) != 0;
            BYTE bySuccess = (BYTE)(dwFlags & 1);
            CMsg* pMsg = NULL;
            BOOL bKnownKind = TRUE;
            switch (state.by01)
            {
            case MAKESTUFF_KIND_REINFORCE:
            case MAKESTUFF_KIND_UPPER_REINFORCE:
                pMsg = AllocMsgForPeer(MSG_REINFORCE_ACK);
                break;
            case MAKESTUFF_KIND_MAGIC_STONE:
            case MAKESTUFF_KIND_ATTR_STONE:
                pMsg = AllocMsgForPeer(MSG_STONE_ENCHANT_ACK);
                break;
            case 6:
                BSAssertFail();
                bKnownKind = FALSE;
                break;
            case MAKESTUFF_KIND_AVATAR:
                pMsg = AllocMsgForPeer(MSG_AVATAR_ENCHANT);
                break;
            }
            if (bKnownKind)
            {
                BYTE byOne = 1;
                BYTE byTwo = 2;
                pMsg->WriteBytes(&byOne, 1);
                pMsg->WriteBytes(&byTwo, 1);
                pMsg->WriteBytes(&bySuccess, 1);
                CMsgStream& stream = PCDataStream_Attach(pMsg);
                PC_MAKESTUFF_ENTRY* pEntries = pEnchant->GetEntries();
                stream.Write<BYTE>((BYTE)pEntries->dwSlot);
                if (bySuccess == 1)
                {
                    ((CGItem*)pEntries->dw4)->WriteToStream(&stream, 1);
                }
                else
                {
                    stream.Write<BYTE>(byDestroyed);
                    if (!byDestroyed)
                        ((CGItem*)pEntries->dw4)->WriteToStream(&stream, 1);
                }
                stream.Detach(pMsg);
                pEnchant->ConsumeItems(byDestroyed);
                BOOL bLast = ++state.dw0E == state.dw0A;
                state.dw06 = 0;
                if (bLast)
                {
                    state.Reset();
                    SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
                }
                FreeEnchant(pEnchant);
                SendMsgToPeer(pMsg);
                return;
            }
        }
    }
    SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
    if (pEnchant)
        FreeEnchant(pEnchant);
    SendMakeStuffError(this, state.by01, wResult);
    state.Reset();
}

int CEnchant_Reinforce::SumSuccessRatio()
{
    int nRatio = GetSuccessRatio();
    return nRatio + (int)m_pPC->GetParam(173);
}

void CEnchant_Reinforce::SetOptLevel(BYTE byOptLevel)
{
    if (byOptLevel >= 250)
        byOptLevel = 250;
    CInstanceItem* pRecord = GetTarget()->GetRecord();
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->OptLevel, byOptLevel, 3);
}

WORD CEnchant_Reinforce::BlessItem(DWORD* pdwFlags)
{
    CGItem* pTarget = GetTarget();
    if (!pTarget)
        BSAssertFail();
    SetOptLevel((BYTE)(pTarget->GetRecord()->OptLevel + 1));
    *pdwFlags = 1;
    return 0;
}

void CEnchant_Reinforce::DecreaseMaxDurability()
{
    PC_MAKESTUFF_ENTRY* pEntry = GetEntry(0);
    if (!pEntry->dw4)
    {
        BSAssertFail();
        return;
    }
    std::string strName;
    strName.assign("MATTR_DEC_MAXDUR", 16);
    RefMagicOptLevel* pLevel = CGItem::FindMagicOptLevel3(strName);
    const RefObjCommon* pRef = ((CGItem*)pEntry->dw4)->GetRecord()->m_pRefObj;
    WORD wID = 0;
    DWORD dwValue = 0;
    if (GameRef_GetMagicOpt().IsApplicableByName(strName, pRef))
    {
        WORD wHigh;
        int nIndex = ((CGItem*)pEntry->dw4)->FindMagParam(MAGPARAM_DURA, &wHigh, &dwValue, NULL,
                                        &wID);
        if (nIndex == -1)
            wID = pLevel->ID;
        DWORD dwNew = dwValue + pLevel->pDesc->Random();
        if (dwNew < 1)
            dwNew = 1;
        else if (dwNew >= 99)
            dwNew = 99;
        if (nIndex == -1)
            ((CGItem*)pEntry->dw4)->AddMagParam(wID, dwNew);
        else
            ((CGItem*)pEntry->dw4)->SetMagParam(nIndex, wID, dwNew);
    }
}

void CEnchant_Reinforce::OnFail(DWORD* pdwFlags)
{
    int nOptLevel = GetTarget()->GetRecord()->OptLevel;
    *pdwFlags = 8;
    if (nOptLevel >= 5)
    {
        if (rand() % 100 >= 50)
            *pdwFlags |= 2;
        else if (!GetTarget()->IsCashItem())
            *pdwFlags |= 0x10;
    }
    DWORD dwOut = 0;
    if ((*pdwFlags & 0x10) && ConsumeMagParam(MAGPARAM_ATHA, &dwOut) == 1)
        *pdwFlags &= ~0x10;
    if (*pdwFlags & 2)
    {
        dwOut = 0;
        if (ConsumeMagParam(MAGPARAM_SOLI, &dwOut) == 1)
            *pdwFlags &= ~2;
    }
    if (*pdwFlags & 0x10)
        return;
    if (*pdwFlags & 2)
        DecreaseMaxDurability();
    if (!(*pdwFlags & 8))
        return;
    if (nOptLevel >= 4)
    {
        dwOut = 0;
        if (ConsumeMagParam(MAGPARAM_ASTR, &dwOut) == 1)
        {
            SetOptLevel(4);
            return;
        }
    }
    else if (!nOptLevel)
    {
        *pdwFlags &= ~8;
        return;
    }
    SetOptLevel(0);
}

// ---------------------------------------------------------------------------------------------
// CEnchant_UpperReinforce

CEnchant_UpperReinforce::CEnchant_UpperReinforce(CGObjPC* pPC)
    : CEnchant(pPC)
{
    m_pOption = NULL;
}

CEnchant_UpperReinforce::~CEnchant_UpperReinforce()
{
}

WORD CEnchant_UpperReinforce::SetItem(DWORD dwSlot, CGItem* pItem)
{
    int nIndex;
    if (pItem->IsEquip())
    {
        if (pItem->GetRecord()->OptLevel >= 250)
            return REINFORCE_ERR_MAX_PLUS;
        nIndex = 0;
    }
    else if (pItem->IsReinforceType4())
    {
        nIndex = 1;
    }
    else
    {
        return REINFORCE_ERR_WRONG_ITEM;
    }
    GetEntry(nIndex)->dwSlot = dwSlot;
    GetEntry(nIndex)->dw4 = (DWORD_PTR)pItem;
    GetEntry(nIndex)->dw8 = 1;
    return 1;
}

WORD CEnchant_UpperReinforce::Execute(DWORD* pdwFlags)
{
    *pdwFlags = 0;
    WORD wResult = CheckItems();
    if (wResult != 1)
        return wResult;
    wResult = Slot05();
    if (wResult != 1)
        return wResult;
    PC_MAKESTUFF_ENTRY* pEntry = GetEntry(0);
    WORD wBefore = ((CGItem*)pEntry->dw4)->GetOptLevel(TRUE, 0);
    wResult = BlessItem(pdwFlags);
    if (wResult != 1)
        return wResult;
    DWORD dwLog = wBefore | ((DWORD)((CGItem*)pEntry->dw4)->GetOptLevel(TRUE, 0) << 16);
    PostBindOption(pdwFlags);
    // The plus values go in the "item" argument.
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_UPPER_REINFORCE,
                                        (BYTE)GetEntry(1)->dwSlot, (BYTE)GetEntry(0)->dwSlot, 0, 0,
                                        (CGItem*)(DWORD_PTR)dwLog, NULL, 0);
    return 1;
}

WORD CEnchant_UpperReinforce::CheckItems()
{
    return 1;
}

WORD CEnchant_UpperReinforce::Slot05()
{
    CGItem* pTarget = GetTarget();
    const RefObjItem* pTargetRef = GetRefItem(pTarget);
    const RefObjItem* pStoneRef = GetRefItem(GetStone());
    if (!pTargetRef || !pStoneRef)
        return 2;
    CInstanceItem::BindingOptionList* pList = pTarget->FindBindingOptions(2);
    if (pList && pList->size())
        return REINFORCE_ERR_HAS_OPTION;
    ITEM_GRADE_INFO info;
    pTargetRef->GetGradeInfo(&info, 0);
    WORD wResult = pStoneRef->CheckGradeKind(&info);
    if (wResult != 1)
        return wResult;
    if (info.byKind != pStoneRef->Rarity)
        return REINFORCE_ERR_KIND;
    return pStoneRef->ItemClass < info.byGrade ? REINFORCE_ERR_GRADE : 1;
}

int CEnchant_UpperReinforce::GetSuccessRatio()
{
    return 0;
}

int CEnchant_UpperReinforce::SumSuccessRatio()
{
    return 0;
}

WORD CEnchant_UpperReinforce::BlessItem(DWORD* pdwFlags)
{
    CGItem* pStone = GetStone();
    CGItem* pTarget = GetTarget();
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(SHARD_TABLE_BINDING_OPTION);
    if (!pTable)
    {
        BSAssertFail();
        return 2;
    }
    if (!m_pOption)
        m_pOption = (CInstanceBindingOptionWithItem*)((CDBTable*)pTable)->CreateRecord();
    m_pOption->InitData();
    m_pOption->SetColumn(&InstanceBindingOptionWithItemData::nItemDBID, pTarget->GetID64());
    m_pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptID, (int)pStone->GetRefObjID());
    m_pOption->SetColumn(&InstanceBindingOptionWithItemData::bOptType, (BYTE)2);
    const RefObjItem* pRef = GetRefItem(pStone);
    m_pOption->SetColumn(&InstanceBindingOptionWithItemData::nOptValue, GetRefParam(pRef, 7));
    // CInstanceItem::AddBindingOption (sub_845FA0) always returns 1: the release below is
    // never reached.
    pTarget->AddBindingOption(2, m_pOption);
    const BOOL bAdded = TRUE;
    if (!bAdded)
    {
        ((CDBTable*)pTable)->FreeRecord(m_pOption);
        return 2;
    }
    *pdwFlags = 1;
    return 1;
}

void CEnchant_UpperReinforce::PostBindOption(DWORD* pdwFlags)
{
    if (*pdwFlags & 0x10)
        return;
    if (*pdwFlags)
        static_cast<CGItemEquip*>(GetTarget())->UpdateStats(0);
    AQ_BindOptionWithItem* pJob = AQ_BindOptionWithItem::Alloc();
    if (!pJob->Init(m_pPC, BIND_OPTION_KIND_0, m_pOption))
    {
        pJob->ReturnToPool();
        *pdwFlags = 0x40;
        return;
    }
    if (!GameDBJob_Post(pJob, 1))
        *pdwFlags = 0x40;
}

// ---------------------------------------------------------------------------------------------
// RefObjItem (the game server's part)

// sub_6BF210. Only the shifts 24, 16 and 8 are tried: byte 0 of both parameters is never
// compared. The binary returns the WORD in ax; the upper half of eax keeps the upper half of
// pInfo (the callers compare ax only).
WORD RefObjItem::CheckGradeKind(const ITEM_GRADE_INFO* pInfo) const
{
    DWORD dwParam4 = (DWORD)Params[4].Param;
    DWORD dwParam0 = (DWORD)Params[0].Param;
    WORD wTID3 = (WORD)((pInfo->wTypeID >> 7) & 0xF);
    int nShift = 24;
    do
    {
        if (wTID3 == (BYTE)(dwParam0 >> nShift) || wTID3 == (BYTE)(dwParam4 >> nShift))
            return 1;
        nShift -= 8;
    }
    while (nShift > 0);
    return 0x5409;
}
