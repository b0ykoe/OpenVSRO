#pragma once

#include <stdexcept>

// Container addresses some ported functions return because the originals' code left them in eax:
// the head (end) node of a std::list / std::set / std::map, the end pointer of a std::vector.
// The VC++ 2005 code read them as iterator._Mynode() and vector iterator ._Myptr; these helpers
// give the same values with the current MSVC library (C++ library internals: the node pointer
// of an iterator is its _Ptr member there).

// The node an iterator of a std::list / std::set / std::map points at (end(): the head node).
template <class It>
inline void* StlNodePointer(const It& it)
{
    return static_cast<void*>(it._Ptr);
}

// One past the last element of a std::vector (NULL for a vector that never allocated).
template <class V>
inline const void* StlEndPointer(const V& vec)
{
    return vec.data() + vec.size();
}

// The check VC++ 2005's checked iterators made before erasing or dereferencing a std::map /
// std::set / std::list iterator: end() threw std::out_of_range ("invalid map/set<T> iterator"
// with _SECURE_SCL_THROWS=1). The current library checks neither at _ITERATOR_DEBUG_LEVEL=1 (it
// is undefined behaviour there), so the ported code that relies on the throw calls this first.
template <class C, class It>
inline void StlCheckNotEnd(const C& c, const It& it)
{
    if (it == c.end())
        throw std::out_of_range("invalid map/set<T> iterator");
}
