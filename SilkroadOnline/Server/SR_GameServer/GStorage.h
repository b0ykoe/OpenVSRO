#pragma once

#include <windows.h>
#include <list>
#include <string>
#include <vector>

#include "BSLib/DB/Database.h"

class CByteStream;
class CGItem;
class CGObjChar;
class CGStorageOP;
class CInstanceRentItemInfo;
struct CharData;
struct RefObjCommon;
struct PCDATA_ITEM_ENTRY;
struct STORAGE_UPDATE;
class CGObj;
struct PCData;

// GStorage.cpp: the item slots of a character or a storage item (the inventory of a player at
// +0x1C10, a second storage at +0x1C34, the storage of CGItemStorage at +0x190). The slot
// operations go through the static operator of the storage type (CGStorageOP, sub_4A6A50).
// The first part of the file (up to SplitItemTo) is here; the rest (from sub_4B80F0) is GS28's.

// ---------------------------------------------------------------------------------------------
// CGStorage (vftable 0xAED54C, 1 slot: the deleting destructor 0x4B7540; 0x24 bytes)

typedef std::vector<CGItem*> GItemVector;
typedef std::list<std::string> StringList;

class CGStorage
{
public:
    // sub_4B74E0 (__stdcall; CGObjPC::ctor, CGItemStorage::ctor)
    CGStorage();
    // CGStorage::dtor (0x4B7560): the items are removed, then the vector goes.
    virtual ~CGStorage();                                                   // 0

    // sub_4B75D0 (__stdcall; the slot 214 of the characters and of CGItemStorage): every item
    // is removed from the game, the slots are dropped and the storage is unset.
    void Clear();
    // sub_4B7680 (available size in eax, capacity in ecx; the slot 349 of the characters,
    // CGItemStorage): sets the storage up and fills the slots with the item records of pItems
    // (taken from the list); pEntry gives the slot of every record (else the order), the rent
    // infos are attached on the way. 0 on failure.
    int Init(int nAvailable, int nCapacity, int nType, CGObjChar* pOwner, CDBRecordList* pItems,
             void* pInitData, CDBRecordList* pRentInfos, PCDATA_ITEM_ENTRY* pEntry);
    // sub_4B7B50 (storage in ebx; CGObjCOS::vf320, CGObjPC::vf320): the UPDATE statement of
    // group 2 of every item with a database ID (the groups 0 / 1 are cleared first) into
    // pQueries; nothing for type 1 or an unset storage.
    void CollectUpdateQueries(StringList* pQueries);
    // sub_4B7D80 (storage in eax, size in cl; CBuffCharacterStatusForPet::vf01, sub_4E73D0): the
    // used size; the capacity grows to it (the slots too when it does not shrink). TRUE.
    BOOL SetSize(BYTE bySize);
    // sub_4B7DE0 (__stdcall; CGObjNPC::vf398): the same as Clear (a second copy).
    void Clear2();

    // sub_4B7E90 (storage in esi; slot, item pushed; CGStorage::SetItem, line 622): slot 1 of the
    // operator.
    BOOL SetItem(int nSlot, CGItem* pItem);
    // sub_4B7F10 (storage in esi, slot pushed; CGStorage::PopItem, line 656): slot 3.
    CGItem* PopItem(int nSlot);
    // sub_4B7F80 (storage in esi; slots pushed; CGStorage::MoveItem, line 690): slot 4.
    BOOL MoveItem(int nFrom, int nTo);
    // sub_4B8000 (storage in esi, slot pushed; CGStorage::GetItem, line 724): slot 5; NULL for
    // an empty slot.
    CGItem* GetItem(int nSlot);
    // sub_4B8070 (storage in esi; slots, count pushed; CGStorage::SplitItemTo, line 758): slot 6;
    // the new item (eax of the slot), NULL on failure.
    CGItem* SplitItemTo(int nFrom, int nTo, int nCount);

    // sub_4B7A50 (rent infos in eax, item pushed): the rent info of the item's ID64 is attached
    // to the item and taken from the list; FALSE (asserted) when it does not attach.
    static BOOL AttachRentInfo(CDBRecordList* pRentInfos, CGItem* pItem);
    // sub_4B7CF0 (item in eax; CGPCInventoryOP::vf25): an item with a database ID that is not
    // bound (+0x15C), no quest / event or cash item, slot 286 set, no container and no equipment
    // of rarity 2 or 6.
    static BOOL IsMovableItem(CGItem* pItem);

    // The operator of the storage type for the slot operations; logged with the owner's name
    // and asserted without one (NULL also without an owner).
    CGStorageOP* GetOP(const char* pszFunction, int nLine);

public:
    GItemVector     m_vecItem;      // +04
    CGObjChar*      m_pOwner;       // +14
    int             m_nType;        // +18 -1: unset
    int             m_nCapacity;    // +1C
    int             m_nSize;        // +20 the slots in use

public:
    // Former free functions (R4b, CGStorage placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGStorage.
    BOOL IsValid();                                         // 0x466D70
    // sub_4B7AE0 (type in al, kind pushed; CGStorageOP::vf08, sub_4E73D0): types 0, 1 and 16 for
    // every kind but 2, types 9 and 20 for any kind.
    static BOOL CheckType(BYTE byType, BYTE byKind);        // 0x4B7AE0
    // sub_4B80F0: 0 / 0.
    BOOL SwapItem(int nSlot1, int nSlot2);                  // 0x4B80F0
    // sub_4B8170
    void RemoveItem(int nSlot);                             // 0x4B8170
    // sub_4B81E0
    void RemoveItemByUpdate(STORAGE_UPDATE* pUpdate, int nIndex); // 0x4B81E0
    // sub_4B8260: 0 / 0xFF.
    BYTE FindFirstEmptySlot(int nFirst);                    // 0x4B8260
    // sub_4B82E0: 0 / 0.
    BYTE FindTotalEmptySlot(int nFirst);                    // 0x4B82E0
    // sub_4B8350: only items with a database ID; NULL / NULL.
    CGItem* FindSameItem(CGItem* pItem, int nFirst, BYTE* pbySlot); // 0x4B8350
    // sub_4B83D0: NULL / NULL.
    // 0x4B83D0
    CGItem* FindItemHasSameTID(BOOL bInDB, int nFirst, int nEnd, WORD wTypeID, BYTE* pbySlot);
    // sub_4B8460: only items with a database ID; NULL / NULL.
    // 0x4B8460
    CGItem* FindItemHasSameRefObj(int nFirst, int nEnd, RefObjCommon* pRefObj, BYTE* pbySlot);
    // sub_4B84F0: 0 / 0xFF.
    BYTE FindItemSlotFrom(CGItem* pItem, int nFirst);       // 0x4B84F0
    // sub_4B8570: 0 / 0xFF.
    BYTE FindItemSlot(CGItem* pItem);                       // 0x4B8570
    // sub_4B85F0: NULL / NULL.
    CGItem* FindItemByDBID(__int64 nID64);                  // 0x4B85F0
    // sub_4B8670: 0 / 0.
    int CountCanBeMerged(int nSlot, CGItem* pItem);         // 0x4B8670
    // sub_4B86F0: 0 / 0.
    // 0x4B86F0
    int CountItemsHasSameRefObj(BOOL bInDB, int nFirst, int nEnd, RefObjCommon* pRefObj);
    // sub_4B8770: 0 / 0.
    int CountItem(int nFirst, int nEnd, int nOccupied);     // 0x4B8770
    // sub_4B87F0 (storage in eax): CountItem(nFirst, nEnd, 0); 0 / 0.
    int CountEmptySlot(int nFirst, int nEnd);               // 0x4B87F0
    // sub_4B8870: the first item before nEnd; NULL / NULL.
    CGItem* GetFirstItem(int nEnd, BYTE* pbySlot);          // 0x4B8870
    // sub_4B88F0: 0 / 0xFF.
    BYTE RandomSelectNonEmptySlotForDeathPenalty(DWORD dwArg); // 0x4B88F0
    // sub_4B8970: 0 / 0xFF.
    BOOL ItemExists(int nFirst);                            // 0x4B8970
    // sub_4B89F0: 0 / 0.
    BOOL CanStoreThisItem(CGItem* pItem);                   // 0x4B89F0
    // sub_4B8A60
    void MakeAllItemOfflined();                             // 0x4B8A60
    // sub_4B8AD0 (storage in ecx; CGObjPC / CGObjCOS slot 294): an unknown storage type writes
    // the owner and the items to the fatal log.
    void WriteToStream(CByteStream* pStream, int nMode);    // 0x4B8AD0
    // sub_4B8C30 (storage in ecx): the slot range into g_PCDataStream (mode 1).
    void WriteRangeToPCData(int nFirst, int nEnd);          // 0x4B8C30
    // sub_4B8D90
    void RefreshEquipParamEntryForPC(DWORD dwArg);          // 0x4B8D90
    // sub_4B8E00
    void RefreshEngagedCOSItem(std::vector<CharData>* pvecData); // 0x4B8E00
    // sub_4B8E70: 0 / 0.
    BOOL CheckEquipsetIntegrity();                          // 0x4B8E70
    // sub_4B8EE0: 0 / 0.
    BOOL CheckAvatarsetIntegrity();                         // 0x4B8EE0
    // sub_4B8F50
    void ProtectItemsFromPenaltyDrop(int nProtect);         // 0x4B8F50
    // sub_4B8FC0: no OptLevel and no magic parameters; 0 / 0.
    // 0x4B8FC0
    BOOL InsertItemWithCreatedItemInDataBase(DWORD dwArg, __int64 nID64, __int64 nSerial,
                                             int nRefItemID, BYTE bySlot, int nData);
    // sub_4B9060
    void CheckRentalItemValidity();                         // 0x4B9060
    // sub_4B90D0
    void ApplySetItemOptLevel2ThisGroup(DWORD_PTR dwArg1, DWORD dwArg2); // 0x4B90D0
    // sub_4B9150: 0 / 0.
    BOOL PushItem(DWORD_PTR dwArg1, DWORD_PTR dwArg2);              // 0x4B9150
    // sub_4B91D0 (operation slot 2): NULL / NULL.
    CGItem* PopItemByUpdate(INT_PTR nSlot);                     // 0x4B91D0
    // sub_4B9240: 0 / 0.
    BOOL AttachLinkedStorageToItem(DWORD_PTR dwArg);            // 0x4B9240
    // sub_4B92B0: 0 / 0.
    BOOL CanPushItem(DWORD_PTR dwArg);                          // 0x4B92B0
    // sub_4B9320: 0 / 0xFF.
    BYTE GetLatestAvailableSlot();                          // 0x4B9320
    // sub_4B93A0
    void UpdateRentItemInEquipSlot();                       // 0x4B93A0
    WORD MoveItemTo(STORAGE_UPDATE* pUpdate, CGStorage* pTo); // 0x523F70
    // The entry points the other parts call.
    void Construct();                                       // rewrite helper
    void Destruct();                                        // rewrite helper
    void DumpToFatalLog(int nFirst, int nEnd);              // rewrite helper
    CGStorageOP* FindOP(const char* pszFunc, int nLine);    // rewrite helper
    // rewrite helper
    int LoadItems(int nRowLimit, int nType, DWORD_PTR dwOwner, CDBRecordList* pItems, INT_PTR nArg5,
                  INT_PTR nArg6, PCDATA_ITEM_ENTRY* pEntry);
    BOOL PutItem(int nSlot, CGItem* pItem);                 // rewrite helper

public:
    // Former free functions (R4b2, CGStorage placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    CGObj* GetOwner();                                      // rewrite helper
    int GetType();                                          // rewrite helper
    DWORD GetTypeDword();                                   // rewrite helper
    GItemVector& GetSlots()                                 // +04 the slots
    {
        return m_vecItem;
    }

    // The loops of operation slots 31 / 43 / 39 CGPCInventoryOP and CGAvatarInventoryOP (CGChestOP
    // for slot 39) inline (GStorage.cpp).
    void RefreshEquipParamEntry(DWORD dwMode, int nSlots, bool bAvatar);
    void UpdateRentItems(int nSlots);
    BOOL AttachLinkedStorages(PCData* pData, int nFirst);
    // sub_4B2450 (update in edi, storage pushed; sub_523860, sub_523EC0, sub_5248A0, sub_526F20):
    // moves the count of the update from slot +3 to slot +4: a move into an empty slot, a split, a
    // merge into a stack of the same item or a swap (+1 the kind: 0 move, 1 merge, 2 split, 3
    // swap).
    WORD MoveItemInside(STORAGE_UPDATE* pUpdate);
    // The first slot after the equipment (13 for the type 0 inventory, else 0).
    int GetFirstItemSlot() const
    {
        return m_nType != 0 ? 0 : 13;
    }
};

C_ASSERT(sizeof(GItemVector) == 0x10);
C_ASSERT(FIELD_OFFSET(CGStorage, m_vecItem) == 0x04);
C_ASSERT(FIELD_OFFSET(CGStorage, m_pOwner) == 0x14);
C_ASSERT(FIELD_OFFSET(CGStorage, m_nType) == 0x18);
C_ASSERT(FIELD_OFFSET(CGStorage, m_nCapacity) == 0x1C);
C_ASSERT(FIELD_OFFSET(CGStorage, m_nSize) == 0x20);
C_ASSERT(sizeof(CGStorage) == 0x24);


// sub_4A6A50 (the operator of the type) and the CGStorageOP slots: GStorageOP.h.
