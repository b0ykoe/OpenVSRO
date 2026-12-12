// CCharacter: a character of a user with its DB records (the _Char row, the items, the
// inventory and avatar inventory lists, the binding options of the items).

#include "SR_ShardManager/User.h"

#include <stdlib.h>
#include <string.h>

#include "BSNet/Msg.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/MainProcess.h"
#include "SR_ShardManager/ShardData.h"
#include "SR_ShardManager/ShardExtern.h"
#include "SR_ShardManager/TrainingCamp.h"
#include "SR_ShardManager/Guild.h"

namespace
{

enum
{
    SHARD_TABLE_CHAR            = 1,
    SHARD_TABLE_INVENTORY_ITEM  = 4,
    SHARD_TABLE_DELETED_CHAR    = 0x10,
    SHARD_TABLE_ITEM            = 0x1A,
    SHARD_TABLE_BINDING_OPTION  = 0x33,

    MAX_LOBBY_INVENTORY         = 9,
    MAX_LOBBY_AVATAR            = 5,
};

template <class T>
T* Asserted(T* p)
{
    if (!p)
        BSAssertFail();
    return p;
}

// The start spots of a new character (table 0x781B88): three per country, region and position.
struct START_SPOT
{
    WORD    wRegionID;
    float   fX;
    float   fY;
    float   fZ;
};

const START_SPOT s_StartSpot[6] =
{
    { 0x62A8, 960.0f, 20.0f, 420.0f },
    { 0x62A8, 958.0f, 60.0f, 1087.0f },
    { 0x61A8, 951.0f, 20.0f, 170.0f },
    { 0x6B4F, 1205.0f, 80.0f, 396.0f },
    { 0x694D, 1466.0f, 79.0f, 1488.0f },
    { 0x694D, 1466.0f, 79.0f, 1488.0f },
};

} // namespace

CCharacter::CCharacter()
{
    m_pRecord = NULL;
    m_DeleteTime.m_time = (__time32_t)-1;
    m_pWorldPos = NULL;
}

CCharacter::~CCharacter()
{
    ReleaseDBRecords();
}

const char* CCharacter::GetName() const
{
    return m_pRecord->CharName16.c_str();
}

void CCharacter::ReleaseDBRecords()
{
    if (!g_pShardDB)
    {
        BSAssertFail();
        if (!g_pShardDB)
            return;
    }
    if (m_pRecord)
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_CHAR);
        if (pTable)
            pTable->FreeRecord(m_pRecord);
        m_pRecord = NULL;
    }
    if (!m_vecItem.empty())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_ITEM);
        if (!pTable)
            BSAssertFail();
        for (size_t i = 0; i < m_vecItem.size(); ++i)
            pTable->FreeRecord(m_vecItem.at(i));
        m_vecItem.erase(m_vecItem.begin(), m_vecItem.end());
    }
    // The world position record is not given back here.
    m_pWorldPos = NULL;
    if (m_lstInventory.size())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_INVENTORY_ITEM);
        if (pTable)
            CDBObjectList_DetachAndClear(&m_lstInventory, pTable);
        else
            BSAssertFail();
        m_lstInventory.clear();
    }
    if (m_lstAvatar.size())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_INVENTORY_ITEM);
        if (pTable)
            CDBObjectList_DetachAndClear(&m_lstAvatar, pTable);
        else
            BSAssertFail();
        m_lstAvatar.clear();
    }
    if (m_mapBindingOption.size())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_BINDING_OPTION);
        if (pTable)
        {
            for (BindingOptionMap::iterator it = m_mapBindingOption.begin();
                 it != m_mapBindingOption.end(); ++it)
                pTable->FreeRecord(it->second);
        }
        else
        {
            BSAssertFail();
        }
        m_mapBindingOption.clear();
    }
}

void CCharacter::SetDeleteState(BYTE byState)
{
    // The deleted flag is stored without marking an update group.
    DBRecord_SetColumn(m_pRecord, CInstancePC::s_TableInfo, m_pRecord->Deleted, byState, 0);
    if (byState == 1)
        m_DeleteTime = CDateTime::GetCurrent();
    else
        m_DeleteTime.m_time = (__time32_t)-1;
}

// The items of inventory slots 0..8, then the binding options of every inventory item; only the
// options of type 2 are kept (by item ID64).
BOOL CCharacter::SelectInventory()
{
    if (m_lstInventory.size())
        BSAssertFail();
    CDBTable* pItemTable = (Asserted(g_pShardDB))->GetTable(SHARD_TABLE_INVENTORY_ITEM);
    if (!pItemTable)
        BSAssertFail();
    char szQuery[0xC00];
    if (StringCchPrintfA_wrap(szQuery, 0xC00,
                              "SELECT ITEM.* FROM _Inventory AS INV JOIN _ITEMS AS ITEM WITH "
                              "(NOLOCK) ON INV.ItemID = ITEM.ID64 WHERE INV.CharID=%d AND "
                              "INV.Slot>=%d AND INV.Slot<%d AND INV.ItemID<>0 ORDER BY INV.Slot "
                              "ASC",
                              m_pRecord->CharID, 0, MAX_LOBBY_INVENTORY))
    {
        BSAssertFail();
        return FALSE;
    }
    std::string strQuery(szQuery);
    if (!pItemTable->SelectCustom(strQuery, 1, &m_lstInventory, 0))
        return FALSE;
    if (m_lstInventory.size() > MAX_LOBBY_INVENTORY)
        BSAssertFail();
    CDBTable* pOptionTable = (Asserted(g_pShardDB))->GetTable(SHARD_TABLE_BINDING_OPTION);
    if (StringCchPrintfA_wrap(szQuery, 0xC00,
                              "SELECT BIND.* FROM _Inventory INV JOIN _ITEMS IT ON "
                              "INV.ItemID=IT.ID64 JOIN _BindingOptionWithItem BIND ON "
                              "IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t  WHERE "
                              "INV.CharID=%d AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
                              m_pRecord->CharID))
    {
        BSAssertFail();
        return FALSE;
    }
    strQuery.clear();
    strQuery.assign(szQuery);
    CDBRecordList lstOption;
    if (!pOptionTable->SelectCustom(strQuery, 1, &lstOption, 0))
    {
        if (lstOption.size())
            CDBObjectList_DetachAndClear(&lstOption, pOptionTable);
        return FALSE;
    }
    CDBRecordList::iterator it = lstOption.begin();
    while (it != lstOption.end())
    {
        CInstanceBindingOptionWithItem* pOption = (CInstanceBindingOptionWithItem*)*it;
        if (pOption->bOptType == 2)
        {
            m_mapBindingOption.insert(std::make_pair(pOption->nItemDBID, (CDBRecord*)pOption));
            ++it;
        }
        else
        {
            pOptionTable->FreeRecord(pOption);
            it = lstOption.erase(it);
        }
    }
    return TRUE;
}

BOOL CCharacter::SelectInventoryForAvatar()
{
    if (m_lstAvatar.size())
        BSAssertFail();
    CDBTable* pTable = (Asserted(g_pShardDB))->GetTable(SHARD_TABLE_INVENTORY_ITEM);
    if (!pTable)
        BSAssertFail();
    char szQuery[0xC00];
    if (StringCchPrintfA_wrap(szQuery, 0xC00,
                              "SELECT ITEM.* FROM _InventoryForAvatar AS INVAVA JOIN _ITEMS AS "
                              "ITEM WITH (NOLOCK) ON INVAVA.ItemID = ITEM.ID64 \t\t\t\t\t\t\t\t"
                              "\t\t\t\t  WHERE INVAVA.CharID=%d AND INVAVA.Slot>=%d AND "
                              "INVAVA.Slot<%d AND INVAVA.ItemID<>0 ORDER BY INVAVA.Slot ASC",
                              m_pRecord->CharID, 0, MAX_LOBBY_AVATAR))
    {
        BSAssertFail();
        return FALSE;
    }
    std::string strQuery(szQuery);
    if (!pTable->SelectCustom(strQuery, 1, &m_lstAvatar, 0))
        return FALSE;
    if (m_lstAvatar.size() > MAX_LOBBY_AVATAR)
        BSAssertFail();
    return TRUE;
}

// The lobby entry: object, name, scale, level, experience, strength, intellect, stat points,
// HP, MP, the deleted flag (and the minutes until the permanent deletion), the guild (1 member,
// 2 master, the guild name for a master of a renamed guild), the training camp, the inventory
// items (RefItemID and plus with the binding option) and the avatar items.
void CCharacter::WriteLobbyInfo(CMsg* pMsg)
{
    CInstancePC* pRec = m_pRecord;
    pMsg->WriteBytes(&pRec->RefObjID, 4);
    Msg_WriteString(pMsg, pRec->CharName16.c_str());
    pMsg->WriteBytes(&pRec->Scale, 1);
    pMsg->WriteBytes(&pRec->CurLevel, 1);
    pMsg->WriteBytes(&pRec->ExpOffset, 8);
    pMsg->WriteBytes(&pRec->Strength, 2);
    pMsg->WriteBytes(&pRec->Intellect, 2);
    pMsg->WriteBytes(&pRec->RemainStatPoint, 2);
    pMsg->WriteBytes(&pRec->HP, 4);
    pMsg->WriteBytes(&pRec->MP, 4);
    pMsg->WriteBytes(&pRec->Deleted, 1);
    if (m_pRecord->Deleted)
    {
        if (m_DeleteTime.m_time == (__time32_t)-1)
            BSAssertFail();
        CDateTime dtNow = CDateTime::GetCurrent();
        CTimeSpan Remain = CShardMaintainer::GetRemainUntilPermanentDelete(dtNow, m_DeleteTime);
        DWORD dwMinutes = (DWORD)Remain.GetTotalMinutes();
        if (dwMinutes < 1)
            dwMinutes = 1;
        else if (dwMinutes >= 0x7FFFFFFF)
            dwMinutes = 0x7FFFFFFF;
        pMsg->WriteBytes(&dwMinutes, 4);
    }

    CInstancePC* pChar = m_pRecord;
    CGuild* pGuild = NULL;
    BYTE byGuild = 0;
    if (pChar->GuildID)
    {
        Asserted(g_pGuildManager);
        pGuild = g_pGuildManager->FindGuildT(pChar->GuildID);
        if (pGuild)
            byGuild = (pGuild->IsMemberMaster(m_pRecord->CharID) == 1) ? 2 : 1;
    }
    pMsg->WriteBytes(&byGuild, 1);
    std::string strGuildName;
    BYTE byRenamed = 0;
    if (byGuild == 2 && pGuild)
    {
        pGuild->GetName(strGuildName);
        byRenamed = Util_StrContainsAtSign(strGuildName) ? 1 : 0;
    }
    pMsg->WriteBytes(&byRenamed, 1);
    if (byRenamed)
        Msg_WriteString(pMsg, strGuildName.c_str());

    BYTE byCamp = 0;
    CTrainingCampCommon* pCamp =
        Asserted(g_pTrainingCampManager)->FindCampByChar(m_pRecord->CharID);
    if (pCamp)
        byCamp = (BYTE)((pCamp->IsMemberLeader(m_pRecord->CharID) != 0) + 1);
    pMsg->WriteBytes(&byCamp, 1);

    if (m_lstInventory.size() > MAX_LOBBY_INVENTORY)
        BSAssertFail();
    BYTE byCount = (BYTE)m_lstInventory.size();
    pMsg->WriteBytes(&byCount, 1);
    for (CDBRecordList::iterator it = m_lstInventory.begin(); it != m_lstInventory.end(); ++it)
    {
        CInstanceItem* pItem = (CInstanceItem*)*it;
        BYTE byPlus = pItem->OptLevel;
        BindingOptionMap::iterator itOption = m_mapBindingOption.find(pItem->ID64);
        if (itOption != m_mapBindingOption.end())
            byPlus += (BYTE)((CInstanceBindingOptionWithItem*)itOption->second)->nOptValue;
        pMsg->WriteBytes(&pItem->RefItemID, 4);
        pMsg->WriteBytes(&byPlus, 1);
    }

    if (m_lstAvatar.size() > MAX_LOBBY_AVATAR)
        BSAssertFail();
    byCount = (BYTE)m_lstAvatar.size();
    pMsg->WriteBytes(&byCount, 1);
    for (CDBRecordList::iterator it = m_lstAvatar.begin(); it != m_lstAvatar.end(); ++it)
    {
        CInstanceItem* pItem = (CInstanceItem*)*it;
        pMsg->WriteBytes(&pItem->RefItemID, 4);
        pMsg->WriteBytes(&pItem->OptLevel, 1);
    }
}

void CCharacter::ApplyRename(const std::string& strName)
{
    if (!m_pRecord || !strName.size())
        return;
    m_pRecord->SetColumn(&InstancePCData::CharName16, strName);
    // The rename is stored by the integration query: no update group stays marked.
    m_pRecord->m_qwDirty = 0;
    DWORD dwGuildID = m_pRecord->GuildID;
    if (!dwGuildID)
        return;
    Asserted(g_pGuildManager);
    CGuild* pGuild = g_pGuildManager->FindGuildT(dwGuildID);
    if (pGuild)
        pGuild->MemberRename(m_pRecord->CharID, strName);
}

// CharCreate_GetStartPosition (0x42bb20): the town gate teleport of the new character's
// country (STORE_EU_GATE for 1, STORE_CH_GATE otherwise) and one of its three start spots.
void CharCreate_GetStartPosition(DWORD* pdwTeleportObjID, WORD* pwRegionID,
                                 const RefObjCommon* pRefObj, float* pfPos)
{
    BYTE byCountry = pRefObj->Country;
    std::string strCodeName;
    if (byCountry && byCountry == 1)
        strCodeName.assign("STORE_EU_GATE", 13);
    else
        strCodeName.assign("STORE_CH_GATE", 13);
    if (!strCodeName.size())
        BSAssertFail();
    RefObjCommon* pGate = Asserted(g_pReferenceData)->FindRefObjByCodeName(strCodeName);
    if (!pGate || !pGate->ID)
        BSAssertFail();
    if (!pGate->pTeleport)
        BSAssertFail();
    *pdwTeleportObjID = pGate->ID;
    const START_SPOT& Spot = s_StartSpot[byCountry * 3 + rand() % 3];
    *pwRegionID = Spot.wRegionID;
    pfPos[0] = Spot.fX;
    pfPos[1] = Spot.fY;
    pfPos[2] = Spot.fZ;
}

// CCharacter::GetTrainingCampID (0x42c270, CUser::SelectCharacter): the training camp of the
// character's CharID, 0 without one.
DWORD CCharacter::GetTrainingCampID()
{
    DWORD dwCharID = m_pRecord->CharID;
    if (!g_pTrainingCampManager)
        BSAssertFail();
    CTrainingCampCommon* pCamp = g_pTrainingCampManager->FindCampByChar(dwCharID);
    if (!pCamp)
        return 0;
    return pCamp->GetID();
}

// CCharacter::DBLoad (0x42b270): the _Char row of dwCharID, the rows of table 0x1A (the one
// with byte +0x48 == 1 is also the world position), the lobby inventories and, for a deleted
// character, the deletion time of its _DeletedChar row. FALSE when a query fails or the
// deleted character has no _DeletedChar row (the records loaded so far stay bound).
BOOL CCharacter::DBLoad(DWORD dwCharID)
{
    if (m_pRecord)
        BSAssertFail();
    CDBRecordList lst;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_CHAR);
    if (!pTable->SelectByKey(1, &lst, 1, 1, dwCharID) || !lst.size())
        return FALSE;
    if (lst.size() != 1)
        BSAssertFail();
    m_pRecord = static_cast<CInstancePC*>(lst.front());
    lst.clear();
    m_pRecord->ResolveRefObj();

    char szWhere[128];
    memset(szWhere, 0, sizeof(szWhere));
    if (StringCchPrintfA_wrap(szWhere, 0x80, "WHERE CharID = %d", dwCharID))
        BSAssertFail();
    pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_ITEM);
    if (!pTable->SelectWhere(szWhere, 1, &lst, 0))
    {
        BSAssertFail();
        return FALSE;
    }
    if (lst.size())
    {
        for (CDBRecordList::iterator it = lst.begin(); it != lst.end(); ++it)
        {
            CDBRecord* pRecord = *it;
            if (((const CCharInstanceGameWorldData*)pRecord)->IsActivated == 1)
            {
                if (m_pWorldPos)
                    BSAssertFail();
                m_pWorldPos = (CCharInstanceGameWorldData*)pRecord;
            }
            m_vecItem.push_back(pRecord);
        }
        lst.clear();
    }
    if (!SelectInventory())
        return FALSE;
    if (!SelectInventoryForAvatar())
        return FALSE;
    if (m_pRecord->Deleted)
    {
        lst.clear();
        pTable = GetSingleton_CShardDB()->GetTable(SHARD_TABLE_DELETED_CHAR);
        pTable->SelectByKey(1, &lst, 0, 1, dwCharID);
        if (!lst.size())
        {
            LogPrintf(0x2000001, "%d	INVALID CHARACTER EXISTS!", m_pRecord->CharID);
            return FALSE;
        }
        const TIMESTAMP_STRUCT& ts =
            static_cast<CInstanceDeletedChar*>(lst.front())->DeletedDate;
        m_DeleteTime = CDateTime(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
        CDBObjectList_DetachAndClear(&lst,
            GetSingleton_CShardDB()->GetTable(SHARD_TABLE_DELETED_CHAR));
    }
    return TRUE;
}

namespace
{

// The TypeID group of the ranged weapons (bow 0x3000, crossbow 0x6000 in the high bits) and of
// the items that keep the class of the character unchecked.
BOOL IsTypeIDGroup1_3_1_6(WORD wTypeID)
{
    return (wTypeID & 2) == 0 && (wTypeID & 0x1C) == 0xC && (wTypeID & 0x60) == 0x20 &&
           (wTypeID & 0x780) == 0x300;
}

// The byte the statement takes for an item: its durability (Dur.L) cut to an int.
BYTE ItemDurByte(RefObjCommon* pItem)
{
    return (BYTE)(int)static_cast<RefObjItem*>(pItem)->Dur.L;
}

} // namespace

// CCharacter_DBAddNewChar (0x429c80, CUser::CreateCharacter): _AddNewChar for the pending
// create data of pUser with the start position, the four start items, the ammunition of a bow
// or crossbow and the shield of a one-handed sword or staff. The new CharID, 0 (assert) when
// the data does not fit together, 0 when the procedure fails.
int CCharacter_DBAddNewChar(CUser* pUser)
{
    sCharCreateData* pData = pUser->m_pCreateData;
    if (!pData || !pData->dwRefObjID)
    {
        BSAssertFail();
        return 0;
    }
    RefObjCommon* pRefChar = Asserted(g_pReferenceData)->FindRefObj(pData->dwRefObjID);
    if (!pRefChar)
        BSAssertFail();
    float afPos[3];
    DWORD dwTeleportObjID = 0;
    WORD wRegionID = 0;
    CharCreate_GetStartPosition(&dwTeleportObjID, &wRegionID, pRefChar, afPos);

    BYTE abItemDur[4] = { 0, 0, 0, 0 };
    BYTE byClass = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (!pData->adwItem[i])
            continue;
        RefObjCommon* pItem = Asserted(g_pReferenceData)->FindRefObj(pData->adwItem[i]);
        if (!pItem)
            BSAssertFail();
        if (pRefChar->Country != pItem->Country)
        {
            BSAssertFail();
            return 0;
        }
        WORD wTypeID = pItem->TypeID;
        if (!IsTypeIDGroup1_3_1_6(wTypeID))
        {
            BYTE byItemClass = (BYTE)((wTypeID >> 7) & 0xF);
            if (byClass && byClass != byItemClass)
            {
                BSAssertFail();
                return 0;
            }
            byClass = byItemClass;
        }
        abItemDur[i] = ItemDurByte(pItem);
    }

    if (!pData->adwItem[3])
        BSAssertFail();
    RefObjCommon* pWeapon = Asserted(g_pReferenceData)->FindRefObj(pData->adwItem[3]);
    if (!pWeapon)
        BSAssertFail();
    WORD wWeaponType = pWeapon->TypeID;
    DWORD dwAmmoID = 0;
    DWORD dwShieldID = 0;
    BYTE byShieldDur = 0;
    if (IsTypeIDGroup1_3_1_6(wWeaponType) && (wWeaponType & 0xF800) == 0x3000)
    {
        std::string strCodeName("ITEM_ETC_AMMO_ARROW_01_DEF", 0x1A);
        RefObjCommon* pAmmo = Asserted(g_pReferenceData)->FindRefObjByCodeName(strCodeName);
        dwAmmoID = Asserted(pAmmo)->ID;
    }
    else if (IsTypeIDGroup1_3_1_6(wWeaponType) && (wWeaponType & 0xF800) == 0x6000)
    {
        std::string strCodeName("ITEM_ETC_AMMO_BOLT_01_DEF", 0x19);
        RefObjCommon* pAmmo = Asserted(g_pReferenceData)->FindRefObjByCodeName(strCodeName);
        dwAmmoID = Asserted(pAmmo)->ID;
    }
    if ((RefItem_IsSwordWeaponType(wWeaponType) == 1 || RefItem_IsStaffWeaponType(wWeaponType))
        && !static_cast<RefObjItem*>(pWeapon)->TwoHanded)
    {
        RefObjCommon* pShield;
        if (pRefChar->Country == 0)
        {
            std::string strCodeName("ITEM_CH_SHIELD_01_A_DEF");
            pShield = Asserted(g_pReferenceData)->FindRefObjByCodeName(strCodeName);
        }
        else if (pRefChar->Country == 1)
        {
            std::string strCodeName("ITEM_EU_SHIELD_01_A_DEF");
            pShield = Asserted(g_pReferenceData)->FindRefObjByCodeName(strCodeName);
        }
        else
        {
            BSAssertFail();
            return 0;
        }
        dwShieldID = Asserted(pShield)->ID;
        RefObjCommon* pShieldItem = Asserted(g_pReferenceData)->FindRefObj(pShield->ID);
        if (!pShieldItem)
            BSAssertFail();
        byShieldDur = ItemDurByte(pShieldItem);
    }

    char szSql[0xC00];
    if (StringCchPrintfA_wrap(szSql, 0xC00,
            "{?=CALL _AddNewChar (%d, %d,'%s',%d,%d,%f,%f,%f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
            "%d,%d)}",
            pUser->m_LoginInfo.dwJID, pData->dwRefObjID, pData->strName.c_str(), pData->byScale,
            wRegionID, (double)afPos[0], (double)afPos[1], (double)afPos[2], dwTeleportObjID,
            pData->adwItem[0], pData->adwItem[1], pData->adwItem[2], pData->adwItem[3],
            dwShieldID, abItemDur[0], abItemDur[1], abItemDur[2], abItemDur[3], byShieldDur,
            dwAmmoID))
    {
        BSAssertFail();
        return 0;
    }
    __int64 nCharID = 0;
    int nResult = CDatabase::ExecDirectWithReturnValue(
        GetSingleton_CShardDB()->GetSession(), 0, szSql, 3, &nCharID);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "Failed To execute _AddNewChar ! [jid: %d, odbc err: %d]",
                  pUser->m_LoginInfo.dwJID, nResult);
        return 0;
    }
    return (int)nCharID;
}
