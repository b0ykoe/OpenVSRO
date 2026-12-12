#pragma once

#include <vector>

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GStorage.h"

class CGStorage;
class CGItem;
class CGObj;
class CByteStream;
struct CharData;
struct RefObjCommon;
struct STORAGE_UPDATE;

// The operations of one storage type (GStorageOP.cpp). CGStorage (+0x18 the storage type) hands
// every call to the operation object of its type (sub_4A6A50: -1 CGStorageOP, 0
// CGPCInventoryOP, 1 CGNPCInventoryOP, 2 CGCOSInventoryOP, 3 CGChestOP, 4 CGGuildChestOP,
// 5 CGAvatarInventoryOP, 6 CGMagicCubeStorageOP); the storage is the first argument of each
// slot. Slots that only a derived operation supports log "## Illegal Function Entered!##".
// vftable 0xAEC6EC (45 slots), 8 bytes; pooled (s_Pool 0xCD31E0, 500, "CGStorageOP").
class CGStorageOP
{
public:
    // Slot 0 (0x4B9AB0, not in the dump of this part).
    virtual ~CGStorageOP() {}                                                   // 0

    // CGStorageOP::vf01 (0x4B9BE0): the item goes into the empty slot and gets the owner.
    virtual BOOL SetItem(CGStorage* pStorage, int nSlot, CGItem* pItem);          // 1
    // 0x559000 (ReturnConst_0): CGMagicCubeStorageOP pops its items through this slot.
    virtual CGItem* PopItemByUpdate(CGStorage* pStorage, INT_PTR nSlot) { return NULL; } // 2
    // CGStorageOP::vf03 (0x4B9B50): the item leaves the slot.
    virtual CGItem* PopItem(CGStorage* pStorage, int nSlot);                      // 3
    // CGStorageOP::vf04 (0x4B9AC0): the item moves into an empty slot.
    virtual BOOL MoveItem(CGStorage* pStorage, int nFrom, int nTo);               // 4
    // CGStorageOP::vf05 (0x4B9BA0)
    virtual CGItem* GetItem(CGStorage* pStorage, int nSlot);                      // 5
    // CGStorageOP::vf06 (0x4B9C60): nCount of the stack go into a new item in the empty slot.
    virtual CGItem* SplitItemTo(CGStorage* pStorage, int nFrom, int nTo, int nCount); // 6
    // CGStorageOP::vf07 (0x4B9DB0): both slots must hold an item.
    virtual BOOL SwapItem(CGStorage* pStorage, int nSlot1, int nSlot2);           // 7
    // CGStorageOP::vf08 (0x4B9E40): the slot of the update (+03 / +04 by nIndex) is removed;
    // a player's or a pet's update is logged first.
    virtual void RemoveItemByUpdate(CGStorage* pStorage, STORAGE_UPDATE* pUpdate, 
                                    int nIndex);                                // 8
    // CGStorageOP::vf09 (0x4B9EF0): the item leaves the slot and the game.
    virtual void RemoveItem(CGStorage* pStorage, int nSlot);                      // 9
    // CGStorageOP::vf10 (0x4B9F20): 0xFF when there is none.
    virtual BYTE FindFirstEmptySlot(CGStorage* pStorage, int nFirst);             // 10
    // CGStorageOP::vf11 (0x4B9F80): the empty slots from nFirst on (0xFF past the end).
    virtual BYTE FindTotalEmptySlot(CGStorage* pStorage, int nFirst);             // 11
    // CGStorageOP::vf12 (0x4BA5F0): an item with the reference object of pItem.
    virtual CGItem* FindSameItem(CGStorage* pStorage, BOOL bInDB, CGItem* pItem, int nFirst, 
                                 BYTE* pbySlot);                                // 12
    // CGStorageOP::vf13 (0x4BA130): an item that matches the non-zero TypeID fields.
    virtual CGItem* FindItemHasSameTID(CGStorage* pStorage, BOOL bInDB, int nFirst, int nEnd, 
                                       WORD wTypeID, BYTE* pbySlot);            // 13
    // CGStorageOP::vf14 (0x4BA380)
    virtual CGItem* FindItemHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, 
                                          int nEnd, RefObjCommon* pRefObj, 
                                          BYTE* pbySlot);                       // 14
    // CGStorageOP::vf15 (0x4B9FF0): from slot 13 in the inventory, 0 in a pet, a chest or a
    // guild chest; 0 for the other types.
    virtual BYTE FindItemSlot(CGStorage* pStorage, CGItem* pItem);                // 15
    // CGStorageOP::vf16 (0x4BA040): 0xFF when the item is not there.
    virtual BYTE FindItemSlotFrom(CGStorage* pStorage, CGItem* pItem, int nFirst);  // 16
    // CGStorageOP::vf17 (0x4BA460)
    virtual CGItem* FindItemByDBIDInRange(CGStorage* pStorage, __int64 nID64, int nFirst,
                                          int nEnd);                            // 17
    // CGStorageOP::vf18 (0x4BA420): the range of FindItemSlot.
    virtual CGItem* FindItemByDBID(CGStorage* pStorage, __int64 nID64);           // 18
    // CGStorageOP::vf19 (0x4B9D40): the count of pItem that fits on the stack in the slot.
    virtual int CountCanBeMerged(CGStorage* pStorage, int nSlot, CGItem* pItem);  // 19
    // CGStorageOP::vf20 (0x4BA270): the summed stack counts.
    virtual int CountItemsHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, int nEnd, 
                                        RefObjCommon* pRefObj);                 // 20
    // CGStorageOP::vf21 (0x4BA310): adds the equipment slots (0 .. 12) holding an item of the
    // set to *pbyCount.
    virtual void CountItemsOfSet(CGStorage* pStorage, int nSetID, BYTE* pbyCount);  // 21
    // CGStorageOP::vf22 (0x4BA500): the occupied (nOccupied 1) or empty (0) slots; nEnd -1 is
    // the slot count.
    virtual int CountItem(CGStorage* pStorage, int nFirst, int nEnd, int nOccupied);  // 22
    // CGStorageOP::vf23 (0x4BA570)
    virtual int CountEmptySlot(CGStorage* pStorage, int nFirst, int nEnd);        // 23
    // CGStorageOP::vf24 (0x4BA090)
    virtual CGItem* GetFirstItem(CGStorage* pStorage, int nFirst, int nEnd, BYTE* pbySlot);  // 24
    // CGStorageOP::vf25 (0x4BA100): illegal here.
    virtual BYTE RandomSelectNonEmptySlotForDeathPenalty(CGStorage* pStorage, 
                                                         DWORD dwArg);          // 25
    // CGStorageOP::vf26 (0x4BA590)
    virtual BOOL ItemExists(CGStorage* pStorage, int nFirst);                     // 26
    // 0x559000 (ReturnConst_0); CGNPCInventoryOP 1, CGCOSInventoryOP / CGPCInventoryOP /
    // CGChestOP / CGGuildChestOP their own.
    virtual BOOL CanStoreThisItem(CGStorage* pStorage, CGItem* pItem) { return 0; }  // 27
    // CGStorageOP::vf28 (0x4BA6A0): the items lose their database ID.
    virtual void MakeAllItemOfflined(CGStorage* pStorage);                        // 28
    // CGStorageOP::vf29 (0x4BA720): the slot count, the item count and the items.
    virtual void WriteToStream(CGStorage* pStorage, CByteStream* pStream, int nMode);  // 29
    // CGStorageOP::vf30 (0x4BA880): the item count and the items of a slot range.
    virtual void WriteRangeToStream(CGStorage* pStorage, int nFirst, int nEnd,
                                    CByteStream* pStream, int nMode);           // 30
    // CGStorageOP::vf31 (0x4BA910): illegal here.
    virtual void RefreshEquipParamEntryForPC(CGStorage* pStorage, DWORD dwArg);   // 31
    // CGStorageOP::vf32 (0x4BA940): the COS summoner items take their COS data out of the
    // vector; data left over is released and logged.
    virtual void RefreshEngagedCOSItem(CGStorage* pStorage, 
                                       std::vector<CharData>* pvecData);        // 32
    // CGStorageOP::vf33 (0x4BAAB0): illegal here.
    virtual BOOL CheckEquipsetIntegrity(CGStorage* pStorage);                     // 33
    // CGStorageOP::vf34 (0x4BAAE0): illegal here.
    virtual BOOL CheckAvatarsetIntegrity(CGStorage* pStorage);                    // 34
    // CGStorageOP::vf35 (0x4BAB10): item slot 322 of every item.
    virtual void ProtectItemsFromPenaltyDrop(CGStorage* pStorage, int nProtect);  // 35
    // CGStorageOP::vf36 (0x4BAB70): a new item from a new _Items record goes into the slot.
    virtual BOOL InsertItemWithCreatedItemInDataBase(CGStorage* pStorage, DWORD dwArg, 
                                                     __int64 nID64, __int64 nSerial, 
                                                     int nRefItemID, BYTE bySlot, int nData, 
                                                     BYTE byOptLevel, DWORD dw28, DWORD dw2C, 
                                                     BYTE byMagParamNum, 
                                                     const __int64* pMagParams);  // 36
    // CGStorageOP::vf37 .. vf43 (0x4BAEA0 .. 0x4BAFC0): illegal here.
    virtual void CheckRentalItemValidity(CGStorage* pStorage);                    // 37
    virtual BOOL PushItem(CGStorage* pStorage, DWORD_PTR dwArg1, DWORD_PTR dwArg2);       // 38
    virtual BOOL AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg);     // 39
    virtual BOOL CanPushItem(CGStorage* pStorage, DWORD_PTR dwArg);                   // 40
    virtual BYTE GetLatestAvailableSlot(CGStorage* pStorage);                     // 41
    virtual void ApplySetItemOptLevel2ThisGroup(CGStorage* pStorage, DWORD_PTR dwArg1, 
                                                DWORD dwArg2);                  // 42
    virtual void UpdateRentItemInEquipSlot(CGStorage* pStorage);                  // 43
    // CGStorageOP::vf44 (0x4B9A80): back to the pool.
    virtual void Release();                                                       // 44

public:
    bool    m_bInUse;   // +04

    // sub_4BC690 / sub_4BC750 (dynamic initializer and its atexit destructor), sub_4BDB00 /
    // sub_4BDB50 (name), CQue_CGStorageOP::vf00 / sub_4BC850.
    static CChunkAllocatorST<CGStorageOP> s_Pool;

public:
    // Former free functions (R4b, CGStorageOP placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGStorageOP.
    // sub_4A6A50 (type in eax; GObjChar.cpp): the operation object of the storage type (-1 .. 6);
    // NULL (asserted) for an unknown type.
    static CGStorageOP* GetByType(int nType);               // 0x4A6A50

protected:
    // sub_4BC070 (slot 27 of CGPCInventoryOP, CGChestOP and CGGuildChestOP; one body in the
    // binary): a specialty good (slot 22) cannot be stored.
    static BOOL CanStoreNonSpecialty(CGItem* pItem);
    // The integrity logs of slots 33 / 34: owner name, slot, item code name (taken first).
    static void LogIntegrity(const char* pszFormat, const char* pszItem, int nSlot, CGObj* pOwner);
    // The slots that only a derived operation supports: logged with this file's name, asserted.
    static void LogIllegal(const char* pszFunc, int nLine);
};

C_ASSERT(sizeof(CGStorageOP) == 8);

// ---------------------------------------------------------------------------------------------
// CGStorage: the calls into the operation object of the storage type (GStorage.cpp lines 792 ..
// 2121, sub_4B80F0 .. sub_4B93A0; storage in esi unless noted). Each asserts an owner first;
// an unknown storage type is logged with the owner's name and asserted. The return values of
// both failures are given per function.


// ---------------------------------------------------------------------------------------------
// The members of CGStorage (GStorage.h) the operations use.

// +14 the owner (a player or a pet).
inline CGObj* CGStorage::GetOwner()
{
    return GObj_Cast(m_pOwner);
}
// +18 the storage type (see CGStorageOP).
inline int CGStorage::GetType()
{
    return m_nType;
}

// sub_4B8000 (CGStorage::GetItem): CGStorage::GetItem, GStorage.h. sub_4B7AE0 (the update is one
// that the item log records): CGStorage::CheckType, GStorage.h.

// The CGItem slots the operations call (304 vf304, 312 vf312 split, 314 vf314 stack count,
// 319 / 320 GetSerial / SetSerial, 321 SetOwner, 322 vf322) and CGItem::GetMergeCount
// (sub_490230): GItem.h.
