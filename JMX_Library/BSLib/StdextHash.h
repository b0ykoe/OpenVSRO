#pragma once

// stdext::hash_map / hash_multimap / hash_set / hash_multiset / hash_compare for the current
// MSVC library, which no longer has the non-standard <hash_map> and <hash_set> of VC++ 2005
// (deprecated in favour of the C++11 unordered containers, then removed). The code keeps the VC++ 2005 names and template parameters
// (stdext::hash_map<K, V, stdext::hash_compare<K, Pr>, Alloc>); the containers are the standard
// unordered containers:
// - the hash is stdext::hash_value of the key (std::hash, strings of any allocator hashed by
//   their characters), the equality the equivalence of the traits' ordering predicate
//   (!(a < b) && !(b < a)), as in hash_compare;
// - the allocator is passed on unchanged (the pooled BSLib allocators rebind like any other);
// - the iteration order is the unordered container's, not the VC++ 2005 bucket order of the
//   originals.

#include <stddef.h>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace stdext
{

template <class K>
inline size_t hash_value(const K& key)
{
    return std::hash<K>()(key);
}

// Strings of every allocator (std::string, LString, LWString, ...): FNV-1a over the characters.
template <class C, class T, class A>
inline size_t hash_value(const std::basic_string<C, T, A>& key)
{
    const unsigned char* p = reinterpret_cast<const unsigned char*>(key.data());
    size_t n = key.size() * sizeof(C);
    size_t h = 2166136261U;
    for (size_t i = 0; i < n; ++i)
    {
        h ^= p[i];
        h *= 16777619U;
    }
    return h;
}

template <class K, class Pr = std::less<K> >
class hash_compare
{
public:
    enum
    {
        bucket_size = 1,    // the VC++ 2005 traits constants
        min_buckets = 8
    };

    hash_compare() : comp()
    {
    }

    hash_compare(Pr pred) : comp(pred)
    {
    }

    size_t operator()(const K& key) const
    {
        return hash_value(key);
    }

    bool operator()(const K& left, const K& right) const
    {
        return comp(left, right);
    }

protected:
    Pr comp;
};

namespace detail
{

// The hasher and the key equality of the unordered container, from the hash_compare traits.
template <class K, class Tr>
struct HashOf
{
    size_t operator()(const K& key) const
    {
        return Tr()(key);
    }
};

template <class K, class Tr>
struct EquivalentOf
{
    bool operator()(const K& left, const K& right) const
    {
        Tr tr;
        return !tr(left, right) && !tr(right, left);
    }
};

} // namespace detail

template <class K, class V, class Tr = hash_compare<K, std::less<K> >,
          class A = std::allocator<std::pair<const K, V> > >
using hash_map = std::unordered_map<K, V, detail::HashOf<K, Tr>, detail::EquivalentOf<K, Tr>, A>;

template <class K, class V, class Tr = hash_compare<K, std::less<K> >,
          class A = std::allocator<std::pair<const K, V> > >
using hash_multimap =
    std::unordered_multimap<K, V, detail::HashOf<K, Tr>, detail::EquivalentOf<K, Tr>, A>;

template <class K, class Tr = hash_compare<K, std::less<K> >, class A = std::allocator<K> >
using hash_set = std::unordered_set<K, detail::HashOf<K, Tr>, detail::EquivalentOf<K, Tr>, A>;

template <class K, class Tr = hash_compare<K, std::less<K> >, class A = std::allocator<K> >
using hash_multiset =
    std::unordered_multiset<K, detail::HashOf<K, Tr>, detail::EquivalentOf<K, Tr>, A>;

} // namespace stdext
