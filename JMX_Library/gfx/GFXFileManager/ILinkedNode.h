#pragma once

#include <windows.h>

class ILinkedList;

// ILinkedNode.h: ILinkedNode (RTTI .?AVILinkedNode@@, vftable 0x10032D78, 3 slots, 0x20 bytes), one
// text of a CWin32ListCtrl row (the row's ILinkedList holds one node per column). Allocated with
// operator new(0x20) by CWin32ListCtrl::InsertItem / AddItem.

class ILinkedNode
{
public:
    // 0x1000FC74
    ILinkedNode();
    // 0x10010399 (scalar deleting destructor, slot 0); body 0x1001036F: deletes m_pNext (and so
    // the rest of the chain), then ClearName.
    virtual ~ILinkedNode();
    // Slot 1 (0x100100E9, a jmp to the body 0x1000FD46): the name freed, m_pszName / m_nData 0.
    virtual void ClearName();
    // 0x1000FC98 (slot 2): a copy of pszName (when not empty) and nData.
    virtual BOOL Init(const char* pszName, INT_PTR nData);

    // 0x1000FCE9: the old name freed, a copy of pszName (when not empty).
    BOOL SetName(const char* pszName);

public:
    char*           m_pszName;  // +04 operator new(strlen + 1)
    INT_PTR         m_nData;    // +08
    // +0C / +10: set by the constructor (0 / 1), not read by any function of the dump.
    DWORD           m_dw0C;     // +0C
    DWORD           m_dw10;     // +10
    ILinkedList*    m_pOwner;   // +14 set by ILinkedList::Add
    ILinkedNode*    m_pPrev;    // +18
    ILinkedNode*    m_pNext;    // +1C
};

C_ASSERT(FIELD_OFFSET(ILinkedNode, m_pszName) == 4);
C_ASSERT(FIELD_OFFSET(ILinkedNode, m_pOwner) == 0x14);
C_ASSERT(FIELD_OFFSET(ILinkedNode, m_pNext) == 0x1C);
C_ASSERT(sizeof(ILinkedNode) == 0x20);
