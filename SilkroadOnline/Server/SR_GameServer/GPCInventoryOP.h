#pragma once

#include "SR_GameServer/GStorageOPPool.h"

// The operations of a player's inventory (storage type 0, GStorageOP.cpp): the equipment slots
// 0 .. 12 (7 also holds the arrows / bolts), the bag from slot 13 on.
// vftable 0xAEC7A4 (45 slots), 0x0C bytes; pooled (500, "CGPCInventoryOP").
class CGPCInventoryOP : public CGStorageOP
{
public:
    // CGPCInventoryOP::vf25 (0x4BB460)
    virtual BYTE RandomSelectNonEmptySlotForDeathPenalty(CGStorage* pStorage,
                                                         DWORD dwArg);          // 25
    // sub_4BC070
    virtual BOOL CanStoreThisItem(CGStorage* pStorage, CGItem* pItem);            // 27
    // CGPCInventoryOP::vf31 (0x4BB3E0)
    virtual void RefreshEquipParamEntryForPC(CGStorage* pStorage, DWORD dwArg);   // 31
    // CGPCInventoryOP::vf33 (0x4BB020)
    virtual BOOL CheckEquipsetIntegrity(CGStorage* pStorage);                     // 33
    // CGPCInventoryOP::vf39 (0x4BB580): dwArg is the PCData of the player.
    virtual BOOL AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg);     // 39
    // CGPCInventoryOP::vf42 (0x4BB680): dwArg1 the SetID, dwArg2 the OptLevel (BYTE).
    virtual void ApplySetItemOptLevel2ThisGroup(CGStorage* pStorage, DWORD_PTR dwArg1,
                                                DWORD dwArg2);                  // 42
    // CGPCInventoryOP::vf43 (0x4BB730)
    virtual void UpdateRentItemInEquipSlot(CGStorage* pStorage);                  // 43

    // CGPCInventoryOP::vf44 (0x4BAFF0)
    GSTORAGEOP_DECLARE_POOL(CGPCInventoryOP)
};

C_ASSERT(sizeof(CGPCInventoryOP) == 0x0C);
