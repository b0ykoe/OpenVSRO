#pragma once

// ArrayList.h: CArrayList (RTTI .?AVCArrayList@@, vftable 0xE0978C: the scalar deleting destructor
// only; 0x18 bytes), the growable array of the DirectX 9 SDK sample framework
// (dxutil.h / d3denumeration.cpp: adapter, device and device-combo lists of CD3DEnumeration /
// D3DAdapterInfo / D3DDeviceInfo / D3DDeviceCombo, the settings of the video options windows). Obj
// ArrayList.cpp (0xBAF9E0..0xBB0110; the other functions there are dxutil string / readme helpers
// and D3D helpers on the device global 0x1111478, not members). Class, method, member and enum
// names as in the SDK framework, whose code this is; the client's copy has a virtual destructor
// (the SDK's is not virtual). No DirectX header needed.

#include <windows.h>

// Entry storage of a CArrayList (SDK names).
enum ArrayListType
{
    AL_VALUE,       // entries copied into the array (m_BytesPerEntry bytes each)
    AL_REFERENCE,   // the array holds the pointers passed to Add
};

// CArrayList (vftable 0xE0978C, 1 slot), size 0x18.
class CArrayList
{
public:
    // 0xBAF9E0: AL_REFERENCE entries are pointer sized whatever BytesPerEntry says.
    CArrayList(ArrayListType Type, UINT BytesPerEntry = 0);
    // 0xBAFA10 (scalar deleting dtor 0xBB0070)
    virtual ~CArrayList();                                                      // 0

    // 0xBAFA30: E_FAIL without an entry size, E_OUTOFMEMORY when new returns NULL; the
    // array starts with 16 entries and doubles.
    HRESULT Add(void* pEntry);
    // 0xBAFAF0 (no caller): no range check; the entries after it move down.
    void Remove(UINT_PTR Entry);
    // 0xBAFB20: the entry's address (AL_VALUE) or the stored pointer (AL_REFERENCE); no check.
    void* GetPtr(UINT Entry);
    // inline
    UINT Count() { return m_NumEntries; }
    // 0xBAFB50: memcmp of the entry bytes (AL_VALUE) or pointer equality (AL_REFERENCE).
    bool Contains(void* pEntryData);
    // inline
    void Clear() { m_NumEntries = 0; }

protected:
    ArrayListType   m_ArrayListType;        // +04
    void*           m_pData;                // +08
    UINT            m_BytesPerEntry;        // +0C
    UINT            m_NumEntries;           // +10
    UINT            m_NumEntriesAllocated;  // +14
};

C_ASSERT(sizeof(CArrayList) == 0x18);
