#include "SR_GameServer/GChestOP.h"

C_ASSERT(FIELD_OFFSET(CGChestOP, m_bInUse) == 0x08);

// The pool initializers are not in this part (name string user sub_4BE350); CGChestOP::vf44
// (0x4BBF20).
GSTORAGEOP_IMPLEMENT_POOL(CGChestOP)

// sub_4BC070
BOOL CGChestOP::CanStoreThisItem(CGStorage* pStorage, CGItem* pItem)
{
    return CanStoreNonSpecialty(pItem);
}

// CGChestOP::vf39 (0x4BBF50)
BOOL CGChestOP::AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg)
{
    return pStorage->AttachLinkedStorages((PCData*)dwArg, 0);
}
