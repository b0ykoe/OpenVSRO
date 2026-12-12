#pragma once

// std::allocator of the game client build (SRO_CLIENT). Included only by BSLib/ClientStl/xmemory,
// which takes the place of the library's <xmemory> on the client include path and renames the
// library's own allocator out of the way.
//
// sro_client's plain std containers allocate through a pooled, locked node allocator: CQue's
// deque, CSynchObject::m_strName, CMassiveMsg's message vector, CIDPool's deque, the narrow
// std::string members of the client records, CGlobalEffectManager's hash_map ... all free through
// 0x40F7B0 (Deallocate of the locked pool, spin lock 0x115E9B4) and allocate through 0x406700.
// The same shared source compiled for the servers uses the library's std::allocator (operator
// new / delete), so the client build's std::allocator itself is the pooled one: the class keeps
// its name (no allocator type of another name appears in any client RTTI name) and the shape of
// the library's allocator; allocate is the library's _Allocate with the pool in place of operator
// new (instances 0x40FFC0 for char, 0x445580 for 4-byte elements), deallocate passes the byte
// size to the pool (0x445FC0). The unlocked twin is std::allocator_nonthread
// (BSLib/allocator_nonthread.h).

#include <new>

#include "BSLib/PoolAlloc.h"

#ifdef SRO_CLIENT

_STD_BEGIN

template<class _Ty>
class allocator
    : public _Allocator_base<_Ty>
{
public:
    typedef _Allocator_base<_Ty> _Mybase;
    typedef typename _Mybase::value_type value_type;
    typedef value_type* pointer;
    typedef value_type& reference;
    typedef const value_type* const_pointer;
    typedef const value_type& const_reference;

    typedef size_t size_type;
    typedef ptrdiff_t difference_type;

    template<class _Other>
    struct rebind
    {
        typedef allocator<_Other> other;
    };

    pointer address(reference _Val) const
    {
        return &_Val;
    }

    const_pointer address(const_reference _Val) const
    {
        return &_Val;
    }

    allocator() _THROW0()
    {
    }

    allocator(const allocator<_Ty>&) _THROW0()
    {
    }

    template<class _Other>
    allocator(const allocator<_Other>&) _THROW0()
    {
    }

    template<class _Other>
    allocator<_Ty>& operator=(const allocator<_Other>&)
    {
        return *this;
    }

    // 0x445FC0 (4-byte elements)
    void deallocate(pointer _Ptr, size_type _Count)
    {
        CPoolAlloc<true>::Deallocate(_Ptr, _Count * sizeof(_Ty));
    }

    // 0x40FFC0 (char), 0x445580 (4-byte elements)
    pointer allocate(size_type _Count)
    {
        if (_Count <= 0)
        {
            _Count = 0;
        }
        else if (((size_t)(-1) / _Count) < sizeof(_Ty))
        {
            throw bad_alloc(0);
        }
        return static_cast<pointer>(CPoolAlloc<true>::Allocate(_Count * sizeof(_Ty)));
    }

    pointer allocate(size_type _Count, const void*)
    {
        return allocate(_Count);
    }

    void construct(pointer _Ptr, const _Ty& _Val)
    {
        _Construct(_Ptr, _Val);
    }

    void destroy(pointer _Ptr)
    {
        _Destroy(_Ptr);
    }

    size_t max_size() const _THROW0()
    {
        size_t _Count = (size_t)(-1) / sizeof(_Ty);
        return 0 < _Count ? _Count : 1;
    }
};

template<class _Ty, class _Other>
inline bool operator==(const allocator<_Ty>&, const allocator<_Other>&) _THROW0()
{
    return true;
}

template<class _Ty, class _Other>
inline bool operator!=(const allocator<_Ty>&, const allocator<_Other>&) _THROW0()
{
    return false;
}

template<>
class allocator<void>
{
public:
    typedef void _Ty;
    typedef _Ty* pointer;
    typedef const _Ty* const_pointer;
    typedef _Ty value_type;

    template<class _Other>
    struct rebind
    {
        typedef allocator<_Other> other;
    };

    allocator() _THROW0()
    {
    }

    allocator(const allocator<_Ty>&) _THROW0()
    {
    }

    template<class _Other>
    allocator(const allocator<_Other>&) _THROW0()
    {
    }

    template<class _Other>
    allocator<_Ty>& operator=(const allocator<_Other>&)
    {
        return *this;
    }
};

_STD_END

#endif // SRO_CLIENT
