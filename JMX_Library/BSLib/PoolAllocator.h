#pragma once

#include <stddef.h>
#include <new>

#include "BSLib/PoolAlloc.h"

// std-compatible allocator over the launcher's locked CPoolAlloc. allocate follows the checks of the library's
// _Allocate (a count of 0 still asks the pool for 0 bytes); deallocate passes the byte size.
template <class T>
class CPoolAllocator
{
public:
    typedef T               value_type;
    typedef T*              pointer;
    typedef const T*        const_pointer;
    typedef T&              reference;
    typedef const T&        const_reference;
    typedef size_t          size_type;
    typedef ptrdiff_t       difference_type;

    template <class U>
    struct rebind
    {
        typedef CPoolAllocator<U> other;
    };

    CPoolAllocator() throw()
    {
    }

    CPoolAllocator(const CPoolAllocator&) throw()
    {
    }

    template <class U>
    CPoolAllocator(const CPoolAllocator<U>&) throw()
    {
    }

    template <class U>
    CPoolAllocator& operator=(const CPoolAllocator<U>&)
    {
        return *this;
    }

    pointer address(reference r) const
    {
        return &r;
    }

    const_pointer address(const_reference r) const
    {
        return &r;
    }

    // Instances such as 0x411c70, 0x432cd0, 0x447b60, 0x450470.
    pointer allocate(size_type n)
    {
        if (n <= 0)
        {
            n = 0;
        }
        else if (((size_t)-1) / n < sizeof(T))
        {
            throw BS_BAD_ALLOC();
        }
        return static_cast<pointer>(CPoolAlloc<true>::Allocate(n * sizeof(T)));
    }

    pointer allocate(size_type n, const void*)
    {
        return allocate(n);
    }

    // Instances such as 0x403ec0.
    void deallocate(pointer p, size_type n)
    {
        CPoolAlloc<true>::Deallocate(p, n * sizeof(T));
    }

    void construct(pointer p, const T& val)
    {
        ::new (static_cast<void*>(p)) T(val);
    }

    void destroy(pointer p)
    {
        p->~T();
    }

    size_t max_size() const throw()
    {
        size_t n = (size_t)-1 / sizeof(T);
        return 0 < n ? n : 1;
    }
};

template <class T, class U>
inline bool operator==(const CPoolAllocator<T>&, const CPoolAllocator<U>&) throw()
{
    return true;
}

template <class T, class U>
inline bool operator!=(const CPoolAllocator<T>&, const CPoolAllocator<U>&) throw()
{
    return false;
}

// The framework's own containers (BSLib/BSAlloc.h) allocate through the pool as well. Every
// object of the launcher link, the framework libraries included, is compiled with
// /DBS_CONTAINER_ALLOCATOR_HEADER=<BSLib/PoolAllocator.h> so that all of them see the same
// container types.
#ifndef BS_CONTAINER_ALLOCATOR_HEADER
#error The launcher is built with BS_CONTAINER_ALLOCATOR_HEADER (see BSLib/BSAlloc.h); the client is not (its std::allocator is pooled, BSLib/allocator.h).
#endif
#define BS_CONTAINER_ALLOCATOR CPoolAllocator
