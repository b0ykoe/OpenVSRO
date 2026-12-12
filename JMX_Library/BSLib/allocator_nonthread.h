#pragma once

// std::allocator_nonthread<T> of the game client build (SRO_CLIENT): the RTTI names it in the
// std namespace (".?AV?$allocator_nonthread@_W@std@@" inside CMemPool<.., std::basic_string<wchar_t,
// .., std::allocator_nonthread<wchar_t> >, ..>, std::n_vector<T, std::allocator_nonthread<T> > in the
// SEE* parameter templates). It allocates from the unlocked pool CPoolAlloc<false> (Allocate
// 0x401ED0, Deallocate 0x402AE0) and serves the client project's own containers (LString /
// LWString / LList ..., BSLib/PoolStl.h). allocate follows the checks of the library's _Allocate
// (a count of 0 still asks the pool for 0 bytes); deallocate passes the byte size. Whether the
// original derives it from _Allocator_base like std::allocator cannot be told (no code or RTTI
// difference); the launcher's CPoolAllocator shape is kept.

#include <stddef.h>
#include <new>

#include "BSLib/PoolAlloc.h"

#ifdef SRO_CLIENT

namespace std
{

template <class T>
class allocator_nonthread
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
        typedef allocator_nonthread<U> other;
    };

    allocator_nonthread() throw()
    {
    }

    allocator_nonthread(const allocator_nonthread&) throw()
    {
    }

    template <class U>
    allocator_nonthread(const allocator_nonthread<U>&) throw()
    {
    }

    template <class U>
    allocator_nonthread& operator=(const allocator_nonthread<U>&)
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

    pointer allocate(size_type n)
    {
        if (n <= 0)
        {
            n = 0;
        }
        else if (((size_t)-1) / n < sizeof(T))
        {
            throw std::bad_alloc();
        }
        return static_cast<pointer>(CPoolAlloc<false>::Allocate(n * sizeof(T)));
    }

    pointer allocate(size_type n, const void*)
    {
        return allocate(n);
    }

    void deallocate(pointer p, size_type n)
    {
        CPoolAlloc<false>::Deallocate(p, n * sizeof(T));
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
inline bool operator==(const allocator_nonthread<T>&, const allocator_nonthread<U>&) throw()
{
    return true;
}

template <class T, class U>
inline bool operator!=(const allocator_nonthread<T>&, const allocator_nonthread<U>&) throw()
{
    return false;
}

} // namespace std

#endif // SRO_CLIENT
