#pragma once

#include <list>
#include <string>

#include "BSLib/DB/Database.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/GStorageOP.h"

class CGObjPC;

// What an AQ_CharDataLoader loads (+0x28).
enum
{
    CHAR_DATA_LOAD_NONE         = -1,
    CHAR_DATA_LOAD_CHAR         = 0,    // the character of a login (answered to the lobby)
    CHAR_DATA_LOAD_CHEST        = 1,
    CHAR_DATA_LOAD_COS          = 2,
    CHAR_DATA_LOAD_MEMO         = 3,    // the messenger memos
    CHAR_DATA_LOAD_GUILD_CHEST  = 5,    // +0x38 is the shard ID
};

// The storage kinds of CharData::LoadStorage (also the first argument of the stored procedure
// _DelExpiredRentItemInStorage).
enum
{
    CHAR_STORAGE_INVENTORY      = 0,    // _Inventory by CharID
    CHAR_STORAGE_CHEST          = 1,    // _Chest by UserJID
    CHAR_STORAGE_COS            = 2,    // _InvCOS by COSID
    CHAR_STORAGE_GUILD_CHEST    = 4,    // _GuildChest by GuildID
    CHAR_STORAGE_AVATAR         = 5,    // _InventoryForAvatar by CharID
};

// AQ_CharDataLoader (vftable 0xAE3510): loads the data of a character from the shard database
// (the lobby: the login; the chest, COS, memo and guild chest requests of a player).
class AQ_CharDataLoader : public AQ_Base
{
    AQ_JOB_PARTS(AQ_CharDataLoader)
public:
    // AQ_CharDataLoader::ctor (0x43c400)
    AQ_CharDataLoader();
    // sub_43C4A0 (deleting vf00 0x446450): ReleaseId, then the members.
    virtual ~AQ_CharDataLoader();                                           // 0

    // AQ_CharDataLoader::vf02 (0x43d1e0)
    virtual void ReleaseId();                                               // 2
    // AQ_CharDataLoader::vf06 (0x43d980): the load of m_nTarget; false on failure.
    virtual bool Execute();                                                 // 6
    // AQ_CharDataLoader::vf07 (0x43e360): always true.
    virtual bool OnComplete();                                              // 7
    // AQ_CharDataLoader::vf08 (0x43e510): always true.
    virtual bool OnFail();                                                  // 8
    // AQ_CharDataLoader::vf09 (0x43d220): a chest load marks the player busy (slot 342 1).
    virtual void OnPost();                                                  // 9
    // AQ_CharDataLoader::vf10 (0x43d260)
    virtual void OnUnpost();                                                // 10

    // sub_43D140 (JID in ebx, job in esi, __stdcall): asserts JID and character ID; character
    // data still held is asserted and released first.
    void Init(DWORD dwJID, DWORD dwCharID, int nTarget, DWORD_PTR dw34);

    // sub_43E770 (list in ecx, job in edx, __stdcall): the COS of the summon items of the
    // inventory (added to the COS of pCOSList, NULL for none) become the entries of
    // m_Data.m_vecCharData, each with its timed jobs and, with bLoadInventory, its inventory;
    // the magic cubes of the inventory get their linked storage (m_Data.m_mapItemEntry).
    bool LoadCOS(CDBRecordList* pCOSList, BOOL bLoadInventory);

public:
    int             m_nTarget;          // +28 CHAR_DATA_LOAD_*
    DWORD           m_dwJID;            // +2C
    DWORD           m_dwCharID;         // +30
    DWORD_PTR       m_dw34;             // +34
    DWORD           m_dwShardID;        // +38 the guild chest load
    DWORD           m_dw3C;             // +3C
    PCData          m_Data;             // +40
    CDBRecordList   m_listMemo;         // +130 slot 0x15 (CInstanceMemo)
    CDBRecordList   m_listBlocked;      // +13C slot 0x24 (CInstanceBlockedWhispererEntity)
};

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_nTarget) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_dwJID) == 0x2C);

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_dwShardID) == 0x38);

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_Data) == 0x40);

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_listMemo) == 0x130);

C_ASSERT(FIELD_OFFSET(AQ_CharDataLoader, m_listBlocked) == 0x13C);

C_ASSERT(sizeof(AQ_CharDataLoader) == 0x148);

AQ_JOB_POOL_DECL(AQ_CharDataLoader);

AQ_JOB_POOL_DECL(AQ_CharDataSaver);

// DB_Select_INVENTORYFORLINKEDSTORAGE (0x43eec0, __stdcall): the slots and the items of the
// storage linked to an item (the magic cube). FALSE on failure.
BOOL DB_Select_INVENTORYFORLINKEDSTORAGE(__int64 nLinkedItemID, PCDATA_ITEM_ENTRY* pEntry);

// DB_Select_CharCollectionBook (0x43f1b0, __stdcall): the collection book of the character
// (slot 0x37) into pData->m_listCollectionBook. FALSE on failure.
BOOL DB_Select_CharCollectionBook(PCData* pData, DWORD dwCharID);

// The slot lists (GS11)

// sub_44A9D0 (__stdcall): the vector resized to the number of slot records (new values 0),
// then the slot (CInstanceSlot slot 9) of every record by its position.
void SlotList_ToVector(CDBRecordList* pSlots, CharData::ValueVector* pVector);

// ---------------------------------------------------------------------------------------------
// Defined by GS35 (CGObjPC)

// ---------------------------------------------------------------------------------------------
// Provided by GS72 (the messenger manager 0xD6A998) and GS34 / GS36 (CGObjPC)

// sub_5D74F0 / sub_5D6F00 / sub_5D6C50 (the memo load): CMessengerMgr::FindMessenger,
// CMessenger::TakeMemos and CMessenger::NotifyUnreadMemos (MessengerMgr.h, chunk 75).

// slot 373 (+0x5D4) of the player: the answer of a load or save job (job, TRUE / FALSE).
// GObjPC_OnCharDataLoaded: CGObjPC::OnAsyncQueryResult (slot 373, 0x4E9440; LINKGAP pass 3).

// slot 320 (+0x500) of the player: appends its save statements to pList.
// GObjPC_BuildSaveQueries: CGObjPC::BackupDB (slot 320, 0x4E63F0; list, mask, game ID; LINKGAP pass 3).

class CMsg;

// One item of a trade side (RTTI trade_item, vftable 0xAE3508, 0x18 bytes; deleting destructor
// 0x43bff0). The copy made for a job (inlined in TRADE_SIDE::CopyTo) takes +08, +09 and +10
// only; +04 and +0C are never set.
class trade_item
{
public:
    trade_item() {}
    trade_item(const trade_item& src)
    {
        m_bySlot = src.m_bySlot;
        m_byDestSlot = src.m_byDestSlot;
        m_nDBID = src.m_nDBID;
    }
    virtual ~trade_item() {}                                                // 0

public:
    // +04: padding after the vfptr (8-byte aligned class: __int64 m_nDBID)
    BYTE        m_bySlot;       // +08
    BYTE        m_byDestSlot;   // +09 the slot in the receiver's inventory
    DWORD       m_dw0C;         // +0C
    __int64     m_nDBID;        // +10 the DBID of the item
};

C_ASSERT(FIELD_OFFSET(trade_item, m_bySlot) == 0x08);

C_ASSERT(FIELD_OFFSET(trade_item, m_nDBID) == 0x10);

C_ASSERT(sizeof(trade_item) == 0x18);

// What one player of a trade gives (0x40 bytes): the player, a name, the gold and the items.
struct TRADE_SIDE
{
    typedef std::list<trade_item*> ItemList;

    // sub_43C010
    TRADE_SIDE();
    // sub_43C080
    ~TRADE_SIDE();

    // sub_43C110 (side in edi): the values, the items (deleted) and the name.
    void Clear();
    // trade_item::ctor of the analysis (0x43C170): the values and the name into *pDest and a
    // copy of every item appended to its list (the list is not emptied first). Returns false
    // (the result of the last loop compare).
    bool CopyTo(TRADE_SIDE* pDest) const;
    // sub_47EF00 (__stdcall; CTradeMgr::SendSideItems): the ID, the item count (BYTE) and per
    // item of the list (found by its DBID in the inventory of the side's player, asserted) the
    // inventory slot (only with bWithSlot), the index and the item (mode 1), through the
    // shared stream g_PCDataStream.
    void WriteItems(CMsg* pMsg, BOOL bWithSlot) const;

    DWORD           dwID;       // +00
    std::string     strName;    // +04
    DWORD           dwCharID;   // +20
    DWORD           dwStep;     // +24
    __int64         nGold;      // +28
    ItemList        listItem;   // +30
};

C_ASSERT(FIELD_OFFSET(TRADE_SIDE, strName) == 0x04);

C_ASSERT(FIELD_OFFSET(TRADE_SIDE, nGold) == 0x28);

C_ASSERT(FIELD_OFFSET(TRADE_SIDE, listItem) == 0x30);

C_ASSERT(sizeof(TRADE_SIDE) == 0x40);

// The kinds of a trade (TRADE_INFO::nContext of an AQ_ItemXChanger).
enum
{
    TRADE_CONTEXT_EXCHANGE      = 0,    // two players (CTradeMgr, 0xD6A95C)
    TRADE_CONTEXT_FMARKET_SELL  = 1,
    TRADE_CONTEXT_FMARKET_BUY   = 2,
    TRADE_CONTEXT_PC_3          = 3,    // answered to the player of side 1 (slot 373)
    TRADE_CONTEXT_PC_4          = 4,
};

// ---------------------------------------------------------------------------------------------
// CFMarketManager is in FleaMarket.h

class CFMarketManager;

// ---------------------------------------------------------------------------------------------
// Provided by the storage part

class CGObjChar;

class CGItem;

