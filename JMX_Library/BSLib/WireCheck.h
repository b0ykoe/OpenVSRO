#pragma once

#include <stddef.h>

// The packet check of an x64 build (not in the originals; docs\MODERNIZE.md). With WIRE_CHECK=1
// (targets.py) every type that is written into or read from a message, a byte stream or a
// reference data row leaves a symbol with its name and its size in the .obj.
// tools\check_packets.py compares those symbols of an x86 and an x64 build: they have to be the
// same, as both builds have to read and write the same bytes. Other builds compile nothing here.
#ifdef OPENVSRO_WIRE_CHECK

template <class T, size_t nSize>
struct BSWireType
{
    static __declspec(noinline) void Mark()
    {
        static volatile long s_nMark;
        s_nMark = 1;
    }
};

#define BS_WIRE_TYPE(T) BSWireType<T, sizeof(T)>::Mark()

// For a raw "pointer, size" member: an overload that notes the type behind the pointer.
#define BS_WIRE_RAW_OVERLOADS(ret, WriteName, ReadName, size_type)                          \
    template <class T> ret WriteName(const T* pSrc, size_type nSize)                        \
    {                                                                                       \
        BS_WIRE_TYPE(T);                                                                    \
        return WriteName((const void*)pSrc, nSize);                                         \
    }                                                                                       \
    template <class T> ret ReadName(T* pDst, size_type nSize)                               \
    {                                                                                       \
        BS_WIRE_TYPE(T);                                                                    \
        return ReadName((void*)pDst, nSize);                                                \
    }

#else

#define BS_WIRE_TYPE(T) ((void)0)

#endif
