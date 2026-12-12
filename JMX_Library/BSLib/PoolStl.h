#pragma once

#include <deque>
#include <functional>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// The client's container allocator is std::allocator_nonthread (the RTTI name; the unlocked pool),
// the launcher's CPoolAllocator (the locked pool).
#ifdef SRO_CLIENT
#include "BSLib/allocator_nonthread.h"
#define POOLSTL_ALLOCATOR std::allocator_nonthread
#else
#include "BSLib/PoolAllocator.h"
#define POOLSTL_ALLOCATOR CPoolAllocator
#endif

// Containers of the launcher's and the game client's own classes (moved here from the launcher
// folder, LauncherStl.h, so that both share it). The original's containers allocate through the
// pooled allocator (0x4031f0 / 0x406020) while plain new / delete use the CRT, so the pool is
// a container allocator rather than a replaced operator new.

template <class T>
struct LVector
{
    typedef std::vector<T, POOLSTL_ALLOCATOR<T> > Type;
};

template <class T>
struct LList
{
    typedef std::list<T, POOLSTL_ALLOCATOR<T> > Type;
};

template <class T>
struct LDeque
{
    typedef std::deque<T, POOLSTL_ALLOCATOR<T> > Type;
};

template <class K, class V, class Pr = std::less<K> >
struct LMap
{
    typedef std::map<K, V, Pr, POOLSTL_ALLOCATOR<std::pair<const K, V> > > Type;
};

template <class K, class V, class Pr = std::less<K> >
struct LMultiMap
{
    typedef std::multimap<K, V, Pr, POOLSTL_ALLOCATOR<std::pair<const K, V> > > Type;
};

template <class K, class V>
struct LHashMap
{
    typedef stdext::hash_map<K, V, stdext::hash_compare<K, std::less<K> >,
                             POOLSTL_ALLOCATOR<std::pair<const K, V> > > Type;
};

template <class T>
struct LHashSet
{
    typedef stdext::hash_set<T, stdext::hash_compare<T, std::less<T> >, POOLSTL_ALLOCATOR<T> > Type;
};

template <class T, class Pr = std::less<T> >
struct LSet
{
    typedef std::set<T, Pr, POOLSTL_ALLOCATOR<T> > Type;
};

typedef std::basic_string<char, std::char_traits<char>, POOLSTL_ALLOCATOR<char> > LString;
// Wide strings of the game client (sro_client keeps the launcher's container types).
typedef std::basic_string<wchar_t, std::char_traits<wchar_t>, POOLSTL_ALLOCATOR<wchar_t> > LWString;
