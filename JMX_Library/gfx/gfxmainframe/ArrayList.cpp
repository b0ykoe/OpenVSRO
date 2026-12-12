#include "gfx/gfxmainframe/ArrayList.h"

#include <string.h>

// 0xBAF9E0
CArrayList::CArrayList(ArrayListType Type, UINT BytesPerEntry)
{
    if (Type == AL_REFERENCE)
        BytesPerEntry = sizeof(void*);
    m_ArrayListType = Type;
    m_pData = NULL;
    m_BytesPerEntry = BytesPerEntry;
    m_NumEntries = 0;
    m_NumEntriesAllocated = 0;
}

// 0xBAFA10
CArrayList::~CArrayList()
{
    if (m_pData != NULL)
        delete[] (BYTE*)m_pData;
}

// 0xBAFA30
HRESULT CArrayList::Add(void* pEntry)
{
    if (m_BytesPerEntry == 0)
        return E_FAIL;
    if (m_pData == NULL || m_NumEntries + 1 > m_NumEntriesAllocated)
    {
        UINT NumEntriesAllocatedNew;
        if (m_NumEntriesAllocated == 0)
            NumEntriesAllocatedNew = 16;
        else
            NumEntriesAllocatedNew = m_NumEntriesAllocated * 2;
        void* pDataNew = new BYTE[NumEntriesAllocatedNew * m_BytesPerEntry];
        if (pDataNew == NULL)
            return E_OUTOFMEMORY;
        if (m_pData != NULL)
        {
            memcpy(pDataNew, m_pData, m_NumEntries * m_BytesPerEntry);
            delete[] (BYTE*)m_pData;
        }
        m_pData = pDataNew;
        m_NumEntriesAllocated = NumEntriesAllocatedNew;
    }
    if (m_ArrayListType == AL_VALUE)
        memcpy((BYTE*)m_pData + m_NumEntries * m_BytesPerEntry, pEntry, m_BytesPerEntry);
    else
        *((void**)m_pData + m_NumEntries) = pEntry;
    m_NumEntries++;
    return S_OK;
}

// 0xBAFAF0. eax: memmove's destination (void here). An entry at or past the end is ignored (the
// original has no range check and wraps the unsigned byte count of the move).
void CArrayList::Remove(UINT_PTR Entry)
{
    if (Entry >= m_NumEntries)
        return;
    m_NumEntries--;
    BYTE* pData = (BYTE*)m_pData + Entry * m_BytesPerEntry;
    memmove(pData, pData + m_BytesPerEntry, (m_NumEntries - Entry) * m_BytesPerEntry);
}

// 0xBAFB20
void* CArrayList::GetPtr(UINT Entry)
{
    if (m_ArrayListType == AL_VALUE)
        return (BYTE*)m_pData + Entry * m_BytesPerEntry;
    return *((void**)m_pData + Entry);
}

// 0xBAFB50 (memcmp inline)
bool CArrayList::Contains(void* pEntryData)
{
    for (UINT iEntry = 0; iEntry < m_NumEntries; iEntry++)
    {
        if (m_ArrayListType == AL_VALUE)
        {
            if (memcmp(GetPtr(iEntry), pEntryData, m_BytesPerEntry) == 0)
                return true;
        }
        else
        {
            if (GetPtr(iEntry) == pEntryData)
                return true;
        }
    }
    return false;
}
