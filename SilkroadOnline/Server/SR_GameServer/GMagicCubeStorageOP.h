#pragma once

#include "SR_GameServer/GStorageOPPool.h"

// The operations of the magic cube (storage type 6, GStorageOP.cpp): stacks of one item kind
// filled from slot 0 on; items are pushed onto and popped from the last stack, each as a
// sub-operation of the storage update. vftable 0xAECBF4 (45 slots), 0x0C bytes; pooled (500,
// "CGMagicCubeStorageOP"). Slot 27 stays the base's 0x559000.
class CGMagicCubeStorageOP : public CGStorageOP
{
public:
    // CGMagicCubeStorageOP::vf02 (0x4BC370): nSlot is the STORAGE_UPDATE.
    virtual CGItem* PopItemByUpdate(CGStorage* pStorage, INT_PTR nSlot);              // 2
    // CGMagicCubeStorageOP::vf20 (0x4BC570)
    virtual int CountItemsHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, int nEnd,
                                        RefObjCommon* pRefObj);                 // 20
    // CGMagicCubeStorageOP::vf38 (0x4BC150): dwArg1 is the STORAGE_UPDATE, dwArg2 the source
    // storage.
    virtual BOOL PushItem(CGStorage* pStorage, DWORD_PTR dwArg1, DWORD_PTR dwArg2);       // 38
    // CGMagicCubeStorageOP::vf40 (0x4BC4F0): dwArg is the item.
    virtual BOOL CanPushItem(CGStorage* pStorage, DWORD_PTR dwArg);                   // 40
    // CGMagicCubeStorageOP::vf41 (0x4BC0C0)
    virtual BYTE GetLatestAvailableSlot(CGStorage* pStorage);                     // 41

    // CGMagicCubeStorageOP::vf44 (0x4BC090)
    GSTORAGEOP_DECLARE_POOL(CGMagicCubeStorageOP)

private:
    // MaxStack of the reference item of the record (asserts that it is resolved).
    static int GetMaxStack(CInstanceItem* pRecord);
};

C_ASSERT(sizeof(CGMagicCubeStorageOP) == 0x0C);
