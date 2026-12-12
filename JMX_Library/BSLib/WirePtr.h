#pragma once

#include <windows.h>

// The pointers inside structures that go over the network or come out of a file as they are (the
// certification lists of ServerFramework\ServerBody.h: "set locally"). The originals send the
// structure with the pointer in it, so the slot is 4 bytes wide for every other server, old or
// new. BS_WIRE_PTR(T) is a T* in an x86 build and a 4-byte handle of one in an x64 build.
#ifdef _WIN64

// The handle of a pointer: 0 for NULL, the same handle for the same address. The table only
// grows (by the number of different addresses), any thread may ask.
DWORD BSWireHandle_FromPtr(const void* p);
// NULL for 0 and for a number that was never given out (the slot as another process sent it).
void* BSWireHandle_ToPtr(DWORD dwHandle);

template <class T>
class BSWirePtr
{
public:
    BSWirePtr& operator=(T* p)
    {
        m_dwHandle = BSWireHandle_FromPtr(p);
        return *this;
    }

    operator T*() const     { return (T*)BSWireHandle_ToPtr(m_dwHandle); }
    T* operator->() const   { return (T*)BSWireHandle_ToPtr(m_dwHandle); }

private:
    DWORD   m_dwHandle;     // no constructor: the structures are read, written and cleared raw
};

#define BS_WIRE_PTR(T) BSWirePtr< T >

#else

#define BS_WIRE_PTR(T) T*

#endif
