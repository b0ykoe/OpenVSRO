#pragma once

#include <list>
#include <string>
#include <vector>

#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include <winsock2.h>
#include <windows.h>
#include <sqltypes.h>
#include "SR_GameServer/GObjPCProvidedB.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/InstanceItem.h"        // STORAGE_UPDATE

class CGObjPC;

class CGObjChar;

class CGObjPC;

class CGItem;

class CInstanceItem;

class CInstanceBindingOptionWithItem;

struct RefPrice;

class CGStorage;

// AQ_StorageUpdater (vftable 0xAE5688, 0x1D8 bytes; AsyncQuery_Storage.cpp): the statements of
// one inventory / storage operation (STORAGE_UPDATE, operation m_Update.m_byOperation). Init
// builds them from the update, Execute runs them; operations that create an item read its new
// database ID (m_nResult) and serial (m_nSerial) back, and the item gets them in OnComplete.
class AQ_StorageUpdater : public AQ_Base
{
    AQ_JOB_PARTS(AQ_StorageUpdater)
public:
    typedef std::list<std::string>                      StringList;
    typedef std::list<CInstanceBindingOptionWithItem*>  OptionList;

    // AQ_StorageUpdater::ctor (0x4595d0)
    AQ_StorageUpdater();
    // sub_4596D0 (deleting vf00 0x461280): ReleaseId, then the members.
    virtual ~AQ_StorageUpdater();                                           // 0

    // AQ_StorageUpdater::vf02 (0x459e60)
    virtual void ReleaseId();                                               // 2
    // AQ_StorageUpdater::vf06 (0x45ce90)
    virtual bool Execute();                                                 // 6
    // AQ_StorageUpdater::vf07 (0x45d4a0): the new item gets its database ID; the player is
    // told (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    // AQ_StorageUpdater::vf08 (0x45d780): logged with the statements; the player is told.
    virtual bool OnFail();                                                  // 8
    // AQ_StorageUpdater::vf09 (0x459ee0): the player of the JID (asserted) is busy (slot 342).
    virtual void OnPost();                                                  // 9
    // AQ_StorageUpdater::vf10 (0x459f20): the player of the JID, if it is still the same
    // player, is free again.
    virtual void OnUnpost();                                                // 10
    // AQ_StorageUpdater::vf11 (0x45d940): the player of the update is set again; the storage
    // owner is the player itself or its pet with m_dwOwnerID.
    virtual void SetPlayer(CGObjPC* pPC);                                   // 11
    // AQ_StorageUpdater::vf12 (0x45a5d0): the statement of operation 24 (a cash item bought into
    // the inventory of pPC).
    virtual BOOL BuildBuyCashItem(CGObjPC* pPC);                            // 12
    // AQ_StorageUpdater::vf13 (0x45cb70): Execute of operation 24.
    virtual bool DoWorkBuyCashItem();                                       // 13

    // AQ_StorageUpdater::Init (0x459f70, the update in ecx, the job pushed; CGObjPC slots 139 /
    // 140, the buy back sub_42AAE0, sub_50FA50): the owner task, a copy of the update and its
    // statements. FALSE (mostly asserted and logged with the source line) on failure.
    BOOL Init(STORAGE_UPDATE* pUpdate);

private:
    // sub_45D390: the operations whose statement returns the new item (Execute reads the ID).
    BOOL HasItemResult() const;
    // sub_45D3F0: the operations whose new item takes its binding options along.
    BOOL NeedsBindingOptions() const;
    // sub_45D440: the operations whose new item takes its rent info along.
    BOOL NeedsRentInfo() const;

    // AQ_StorageUpdater::Init_7 (0x45b5a0): a move / merge / split / swap inside one storage.
    BOOL BuildMoveInStorage(STORAGE_UPDATE* pSub, CGStorage* pStorage, DWORD dwJID,
                            DWORD dwCharID);
    // AQ_StorageUpdater::Init_6 (0x45c9a0): a move between two storages (the item ID given).
    BOOL BuildMoveBetweenStorages(STORAGE_UPDATE* pSub, CGStorage* pFrom, CGStorage* pTo,
                                  __int64 nItemID);
    // AQ_StorageUpdater::Init_2 (0x45a840): the item of slot m_bySrcSlot leaves pStorage.
    BOOL BuildDeleteItem(CGObjPC* pPC, CGStorage* pStorage, __int64 nOwnerID);
    // sub_45A9A0: a new item in slot m_bySlot of pStorage (BuildQuery_AddItem).
    BOOL BuildAddItem(DWORD dwCharID, CGObjPC* pPC, CGStorage* pStorage);
    // AQ_StorageUpdater::Init_3 (0x45ada0): the statement of a new item with magic parameters.
    BOOL BuildAddItemMagic(CGItem* pItem, DWORD dwCharID, char* pszSql);
    // AQ_StorageUpdater::Init_4 (0x45af70): chest / guild chest / avatar inventory moves and the
    // gold of the chests.
    BOOL BuildChestMove(CGObjPC* pPC);
    // sub_45BB60: a sold item bought back (operation 0x22).
    BOOL BuildRestoreSoldItem(CGObjPC* pPC, CGStorage* pStorage, DWORD dwCharID);
    // AQ_StorageUpdater::Init_5 (0x45b970): the same for an item with magic parameters.
    BOOL BuildRestoreSoldItemMagic(CGItem* pItem, DWORD dwCharID, __int64 nGold, char* pszSql);
    // sub_45BFD0: the _Bind_Option_Manager statements of the binding options of the new item.
    BOOL BuildBindingOptions(CGItem* pItem);
    // sub_45C270 (DoWork_AddBindingOption)
    bool DoWorkAddBindingOption();
    // sub_45C580: the _Rent_Info_Manager statement of the new item.
    BOOL BuildRentInfo(CGItem* pItem);
    // sub_45C7D0 (DoWork_AddRentInfo)
    bool DoWorkAddRentInfo();
    // sub_45D5D0: the item in slot m_bySlot of pStorage gets m_nResult / m_nSerial.
    BOOL SetItemDBID(CGStorage* pStorage);

public:
    STORAGE_UPDATE  m_Update;           // +028
    StringList      m_listQuery;        // +160 the statements of the operation
    StringList      m_listBindQuery;    // +16C the _Bind_Option_Manager statements
    OptionList      m_listOption;       // +178 their binding options (not owned)
    StringList      m_listRentQuery;    // +184 the _Rent_Info_Manager statement
    DWORD           m_dwJID;            // +190 slot 2 of the player of the update
    DWORD           m_dwOwnerID;        // +194 the object ID of the storage owner
    __int64         m_nResult;          // +198 the return value (the new item ID)
    __int64         m_n1A0;             // +1A0 cleared by ReleaseId only
    __int64         m_nSerial;          // +1A8 the serial of the item
    DWORD           m_dwCharID;         // +1B0 slot 224 of the storage owner
    std::string     m_str1B4;           // +1B4 cleared by Init / ReleaseId only
    CGItem*         m_pItem;            // +1D0 the item the result goes to
    DWORD           m_dw1D4;            // +1D4 cleared only
};

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_Update) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_listQuery) == 0x160);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_listOption) == 0x178);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_dwJID) == 0x190);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_nResult) == 0x198);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_nSerial) == 0x1A8);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_str1B4) == 0x1B4);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdater, m_pItem) == 0x1D0);

C_ASSERT(sizeof(AQ_StorageUpdater) == 0x1D8);

AQ_JOB_POOL_DECL(AQ_StorageUpdater);

// The price block of an update (+0x88): the 0x88 bytes the update code calls STORAGE_UPDATE_LIST
// are a RefPrice (mask, then 16 amounts) in the package item code.
inline const RefPrice& STORAGE_UPDATE::GetPrice() const
{
    return *(const RefPrice*)&m_List;
}

// The statement of a _Rent_Info_Manager call for the rent info of pItem (the formatting shared
// by sub_45C580 and sub_45EA30); the result of StringCchPrintfA.
HRESULT AQ_FormatRentInfo(char* pszSql, CGItem* pItem);

// The parameters of a _Rent_Info_Manager call: the return value (int output).
bool AQ_ExecRentInfo(const std::string& strQuery, const char* pszFunction, int nLine);

// ---------------------------------------------------------------------------------------------
// Provided by GS19 / GS20 / GS27 / GS34 .. GS41 (CGObj, CGObjChar, CGObjPC, CGItem, CGStorage)

// sub_4B8000 (CGStorage::GetItem): CGStorage::GetItem, GStorage.h.

// sub_4B87F0 (CGStorage::CountEmptySlot; 13, -1 pushed): CGStorage::CountEmptySlot, GStorageOP.h.

// +0x18 of a storage (asserted 0 for operation 4 of a move).
inline DWORD CGStorage::GetTypeDword()
{
    return (DWORD)m_nType;
}

// sub_4FC0C0 (the pet of a player with the object ID): CGObjPC_COSManager::FindCOS.

// GItem_SetRentItemID: CGItemStorage::LoadEmptyStorage (slot 325, 0x4A2F90; operation 42; LINKGAP pass 3).

// The rent info accessors and the binding option ID setter of the record are members of
// CInstanceItem (ServerCommon\InstanceRecords.h, bodies in ServerCommon\ShardDB.cpp).

class CGuildManager;

// The other storage jobs of AsyncQuery_Storage.cpp: AQ_SlotUpdater (the record of a stacked
// item), AQ_StorageExpander (a larger inventory or storage) and AQ_StorageUpdaterForPacakageItem
// (a package item bought into a storage).

// AQ_SlotUpdater (vftable 0xAE56C4, 0x178 bytes): the UPDATE statement of the item a storage
// operation left behind (dirty group 2 of its record).
class AQ_SlotUpdater : public AQ_Base
{
    AQ_JOB_PARTS(AQ_SlotUpdater)
public:
    typedef std::list<std::string> StringList;

    // AQ_SlotUpdater::ctor (0x4597f0)
    AQ_SlotUpdater();
    // sub_459880 (deleting vf00 0x4612e0): only the members (no ReleaseId).
    virtual ~AQ_SlotUpdater() {}                                            // 0

    // AQ_SlotUpdater::vf02 (0x45d9b0)
    virtual void ReleaseId();                                               // 2
    // AQ_SlotUpdater::vf06 (0x45dc80): every statement; false at the first error.
    virtual bool Execute();                                                 // 6
    // AQ_SlotUpdater::vf07 (0x45dd50): the players of the update again; the player is told
    // (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    // AQ_SlotUpdater::vf08 (0x45dd90)
    virtual bool OnFail();                                                  // 8
    // nullsub_1 (0x66b100)
    virtual void OnPost() {}                                                // 9
    virtual void OnUnpost() {}                                              // 10

    // AQ_SlotUpdater::Init (0x45d9e0, job in ecx, update in edx; sub_50FA50): the owner task,
    // a copy of the update and, for a merge / split / an added stack below its maximum, the
    // UPDATE statement of the item. FALSE (logged and asserted) when the update is not usable.
    BOOL Init(STORAGE_UPDATE* pUpdate);

public:
    STORAGE_UPDATE  m_Update;       // +028
    DWORD           m_dwJID;        // +160 slot 2 of the player of the update
    DWORD           m_dwOwnerID;    // +164 the object ID of the storage owner
    StringList      m_listQuery;    // +168
};

C_ASSERT(FIELD_OFFSET(AQ_SlotUpdater, m_Update) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_SlotUpdater, m_dwJID) == 0x160);

C_ASSERT(FIELD_OFFSET(AQ_SlotUpdater, m_listQuery) == 0x168);

C_ASSERT(sizeof(AQ_SlotUpdater) == 0x178);

AQ_JOB_POOL_DECL(AQ_SlotUpdater);

// AQ_StorageExpander (vftable 0xAE56F8, 0x50 bytes): the UPDATE statement of an inventory that
// grows (kind 0, InventorySize of the character record) or of the record +0x21D8 of the player
// (kind 3).
class AQ_StorageExpander : public AQ_Base
{
    AQ_JOB_PARTS(AQ_StorageExpander)
public:
    // AQ_StorageExpander::ctor (0x459900)
    AQ_StorageExpander();
    // sub_459980 (deleting vf00 0x461340): only the members.
    virtual ~AQ_StorageExpander() {}                                        // 0

    // AQ_StorageExpander::vf02 (0x45df10)
    virtual void ReleaseId();                                               // 2
    // AQ_StorageExpander::vf06 (0x45df30)
    virtual bool Execute();                                                 // 6
    // sub_450320 (shared with AQ_GDBSelector::OnComplete): the player of the JID gets the
    // answer (slot 373). Always true.
    virtual bool OnComplete();                                              // 7
    // AQ_StorageExpander::vf08 (0x45dfb0)
    virtual bool OnFail();                                                  // 8
    // AQ_StorageExpander::vf09 (0x45dfe0) / vf10 (0x45e010): the player of the JID (asserted)
    // is busy / free (slot 342).
    virtual void OnPost();                                                  // 9
    virtual void OnUnpost();                                                // 10

    // sub_45DE20 (player in eax, job in edi; amount, kind; CGObjPC slots 173 / 174): the owner
    // task and the statement. FALSE without a player, for another kind or without statement.
    BOOL Init(CGObjPC* pPC, int nAmount, int nKind);

public:
    DWORD       m_dwJID;            // +28
    DWORD       m_dwOwnerID;        // +2C the object ID of the player
    std::string m_strQuery;         // +30
    int         m_nKind;            // +4C 0 inventory, 3 the record +0x21D8
};

C_ASSERT(FIELD_OFFSET(AQ_StorageExpander, m_dwJID) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_StorageExpander, m_strQuery) == 0x30);

C_ASSERT(FIELD_OFFSET(AQ_StorageExpander, m_nKind) == 0x4C);

C_ASSERT(sizeof(AQ_StorageExpander) == 0x50);

AQ_JOB_POOL_DECL(AQ_StorageExpander);

// A row of _STRG_ADD_PACKAGEITEM (0x1B bytes, allocated per row by the row trigger).
#pragma pack(push, 1)
struct PACKAGE_ITEM_ROW
{
    BYTE    byOperation;    // +00 8, 19, 24 or 43
    DWORD   dwSlot;         // +01 the slot of the new item (kind 0) or a value (kind 2)
    BYTE    ab05[8];        // +05
    __int64 nValue;         // +0D the database ID of the item (kind 0), the currencies (kind 1)
    BYTE    ab15[4];        // +15
    BYTE    byKind;         // +19
    BYTE    bySubKind;      // +1A
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(PACKAGE_ITEM_ROW, nValue) == 0x0D);

C_ASSERT(FIELD_OFFSET(PACKAGE_ITEM_ROW, byKind) == 0x19);

C_ASSERT(sizeof(PACKAGE_ITEM_ROW) == 0x1B);

// AQ_StorageUpdaterForPacakageItem (vftable 0xAE572C, 0x1F0 bytes): a package item (operation 24
// a cash item) bought into a storage by _STRG_ADD_PACKAGEITEM; the rows it returns are sorted
// by kind, and the new items of a cash purchase get their rent info.
class AQ_StorageUpdaterForPacakageItem : public AQ_Base
{
    AQ_JOB_PARTS(AQ_StorageUpdaterForPacakageItem)
public:
    typedef std::vector<PACKAGE_ITEM_ROW*> RowVector;

    // AQ_StorageUpdaterForPacakageItem::ctor (0x459a00)
    AQ_StorageUpdaterForPacakageItem();
    // AQ_StorageUpdaterForPacakageItem::dtor (0x459b00, deleting vf00 0x4613a0): ReleaseId,
    // then the members.
    virtual ~AQ_StorageUpdaterForPacakageItem();                            // 0

    // AQ_StorageUpdaterForPacakageItem::vf02 (0x45e330): also frees the rows.
    virtual void ReleaseId();                                               // 2
    // AQ_StorageUpdaterForPacakageItem::vf06 (0x45e620)
    virtual bool Execute();                                                 // 6
    // AQ_StorageUpdaterForPacakageItem::vf07 (0x45e8c0): the player is told; without the player
    // a price in currency 3 goes back through the guild manager. Always true.
    virtual bool OnComplete();                                              // 7
    // AQ_StorageUpdaterForPacakageItem::vf08 (0x45e970)
    virtual bool OnFail();                                                  // 8
    // AQ_StorageUpdaterForPacakageItem::vf09 (0x45e9a0) / vf10 (0x45e9e0): slot 342 of the
    // player of the JID (asserted).
    virtual void OnPost();                                                  // 9
    virtual void OnUnpost();                                                // 10

    // AQ_StorageUpdaterForPacakageItem::Init (0x45e080, the update in ecx, the job pushed;
    // sub_50FA50): the owner task, a copy of the update and the statement.
    BOOL Init(STORAGE_UPDATE* pUpdate);

    // sub_45E490 (the row trigger of Execute, CClassTrigger slot 2)
    int OnQueryRow(DWORD_PTR dwQuery, DWORD_PTR dwUnused);

private:
    // sub_45E460 (__stdcall): a new row of 0x1B bytes, kept in m_vecRows.
    PACKAGE_ITEM_ROW* AllocRow();
    // sub_45EA20: operation 24 (a cash item).
    BOOL IsCashItemOperation() const;
    // sub_45EA30 (__stdcall): the _Rent_Info_Manager statement into m_strRentQuery.
    BOOL BuildRentInfo(CGItem* pItem);
    // sub_45EBD0 (job in ebx; DoWork_AddRentInfo)
    bool DoWorkAddRentInfo();

public:
    RowVector       m_vecItems;     // +028 kind 0, sub-kind 1: the new items
    RowVector       m_vecPriced;    // +038 kind 1 rows with a price in currency 1, 2, 3, 4 or 5
    RowVector       m_vec48;        // +048 kind 0, sub-kind 2
    RowVector       m_vecRows;      // +058 every row (owned)
    __int64         m_n68;          // +068 the DWORD +1 of a kind 2 row
    std::string     m_strQuery;     // +070
    DWORD           m_dwOwnerID;    // +08C the object ID of the storage owner
    std::string     m_strRentQuery; // +090
    DWORD           m_dwJID;        // +0AC slot 2 of the player
    DWORD           m_dwCharID;     // +0B0 slot 224 of the player
    DWORD           m_dwB4;         // +0B4 not used
    STORAGE_UPDATE  m_Update;       // +0B8
};

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_vecItems) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_vecRows) == 0x58);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_n68) == 0x68);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_strQuery) == 0x70);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_dwOwnerID) == 0x8C);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_strRentQuery) == 0x90);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_dwJID) == 0xAC);

C_ASSERT(FIELD_OFFSET(AQ_StorageUpdaterForPacakageItem, m_Update) == 0xB8);

C_ASSERT(sizeof(AQ_StorageUpdaterForPacakageItem) == 0x1F0);

AQ_JOB_POOL_DECL(AQ_StorageUpdaterForPacakageItem);

// AQ_StorageUpdaterForCashPacakageItem: only its pool is in the binary (dynamic initializer
// 0x462bb0 names it "AQ_StorageUpdaterForCashPacakageItem", exit function 0x462c70). No
// constructor, vftable or slot of the class was compiled in (nothing allocates it), so its
// members are unknown.
class AQ_StorageUpdaterForCashPacakageItem : public AQ_Base
{
public:
    // Only the pool (AQ_JOB_POOL); the class is never instantiated.
    static CChunkAllocatorST<AQ_StorageUpdaterForCashPacakageItem> s_Pool;
};

AQ_JOB_POOL_DECL(AQ_StorageUpdaterForCashPacakageItem);

// ---------------------------------------------------------------------------------------------
// Provided by GS21 / GS34 .. GS41 / GS70

// sub_5C7AA0 (manager in ecx, kind in ebx; guild ID, JID, amount): a change of a guild value
// (kind 6 by the package item job).
// GuildManager_ChangeValue: CGuildManager::SendGatheredSPChange (sub_5C7AA0: reason, guild ID, value, points; LINKGAP pass 3).

// The record of a player at +0x21D8 (CGObjPC::m_pRecord21D8, kind 3 of AQ_StorageExpander) and
// its slot 9 (+0x24, the amount pushed).
class CDBRecord;

// DBRecord21D8_Slot9: CInstanceChestInfo::AddChestSize (slot 9; the record +0x21D8 is the chest info; LINKGAP pass 3).

// The storage kinds of CGObjPC::GetStorage (the offsets of the storages in the object).
enum
{
    GOBJ_STORAGE_INVENTORY      = 0x1C10,   // every storage owner
    GOBJ_STORAGE_AVATAR         = 0x1C34,   // the avatar inventory of a player
    GOBJ_STORAGE_CHEST          = 0x1D74,   // the chest of a player
    GOBJ_STORAGE_GUILD_CHEST    = 0x1FD8,   // the guild chest of a player
};
