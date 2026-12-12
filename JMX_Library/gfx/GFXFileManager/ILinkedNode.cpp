#include "ILinkedNode.h"

#include <stdlib.h>
#include <string.h>

// ILinkedNode.cpp: one text of a CWin32ListCtrl row. The name buffer comes from operator new and
// is freed with free (operator new is malloc in this CRT; the original pairs them so).

// 0x1000FC74
ILinkedNode::ILinkedNode()
    : m_pszName(NULL), m_nData(0), m_dw0C(0), m_dw10(1), m_pOwner(NULL), m_pPrev(NULL),
      m_pNext(NULL)
{
}

// 0x10010399 (scalar deleting destructor); body 0x1001036F
ILinkedNode::~ILinkedNode()
{
    // The rest of the chain goes with this node.
    if (m_pNext != NULL)
        delete m_pNext;
    m_pNext = NULL;
    m_pPrev = NULL;
    m_pOwner = NULL;
    ClearName();
}

// 0x1000FD46 (slot 1 through the jmp stub 0x100100E9)
void ILinkedNode::ClearName()
{
    if (m_pszName != NULL)
        free(m_pszName);
    m_pszName = NULL;
    m_nData = 0;
}

// 0x1000FC98
BOOL ILinkedNode::Init(const char* pszName, INT_PTR nData)
{
    if (pszName != NULL && strlen(pszName) != 0)
    {
        m_pszName = (char*)operator new(strlen(pszName) + 1);
        strcpy(m_pszName, pszName);
    }
    m_nData = nData;
    return TRUE;
}

// 0x1000FCE9
BOOL ILinkedNode::SetName(const char* pszName)
{
    if (m_pszName != NULL)
        free(m_pszName);
    m_pszName = NULL;
    if (pszName != NULL && strlen(pszName) != 0)
    {
        m_pszName = (char*)operator new(strlen(pszName) + 1);
        strcpy(m_pszName, pszName);
    }
    return TRUE;
}
