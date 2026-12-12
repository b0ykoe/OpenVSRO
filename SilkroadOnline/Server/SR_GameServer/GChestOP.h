#pragma once

#include "SR_GameServer/GStorageOPPool.h"

// The operations of a player's storage chest (storage type 3, GStorageOP.cpp). vftable
// 0xAECA84 (45 slots), 0x0C bytes; pooled (500, "CGChestOP").
class CGChestOP : public CGStorageOP
{
public:
    // sub_4BC070
    virtual BOOL CanStoreThisItem(CGStorage* pStorage, CGItem* pItem);            // 27
    // CGChestOP::vf39 (0x4BBF50): dwArg is the PCData of the player.
    virtual BOOL AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg);     // 39

    // CGChestOP::vf44 (0x4BBF20)
    GSTORAGEOP_DECLARE_POOL(CGChestOP)
};

C_ASSERT(sizeof(CGChestOP) == 0x0C);
