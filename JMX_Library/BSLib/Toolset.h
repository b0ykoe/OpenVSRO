#pragma once

// What the compilers of the build (targets.py TOOLSET: VC++ 2005 SP1 and Visual Studio 2026) need
// to give the same program. Included into every compile ahead of the source (/FI, targets.py), C
// sources too, so that it is in place before any library header. It declares nothing the sources
// depend on in the VC++ 2005 build, which is the originals'.

// The value of a layout assert that depends on the C++ library or MFC of the compiler:
//     C_ASSERT(sizeof(CGame) == BS_LAYOUT(0x22E0, 0x2300));
// is 0x22E0 in the originals (VC++ 2005) and 0x2300 with the current library. Nearly all classes
// have the same layout with both (std::string 28, vector 16, list / map / set 12, hash_map 40
// bytes); the members that differ are the library's iterators (8 and 12 bytes) and MFC's classes.
#if defined(_MSC_VER) && _MSC_VER < 1900
#define BS_LAYOUT(vc2005, current) (vc2005)
#else
#define BS_LAYOUT(vc2005, current) (current)
#endif

// What the pooled allocators throw when the memory is used up. VC++ 2005's std::bad_alloc takes a
// message (the originals pass NULL), the current one takes none.
#if defined(_MSC_VER) && _MSC_VER < 1900
#define BS_BAD_ALLOC() std::bad_alloc(NULL)
#else
#define BS_BAD_ALLOC() std::bad_alloc()
#endif

// C_ASSERT pins the layouts of the originals, which are 32-bit: in an x64 build every class with a
// pointer has another one, so it checks nothing there. BS_WIRE_ASSERT is for what has to be the
// same everywhere: the structures that go over the network, come out of a file or are a row of the
// database. (The check of all packet types is tools\check_packets.py.)
#if defined(_WIN64) && defined(__cplusplus)
#include <windows.h>
#ifndef STRSAFE_NO_DEPRECATE
#define STRSAFE_NO_DEPRECATE
#endif
#include <strsafe.h>            // it defines C_ASSERT again, as <intsafe.h> does
#include <intsafe.h>
#undef C_ASSERT
// (The expression is still compiled: a sizeof lays a class template out with the packing in effect
// at the assert, and GObjPC_QuestManager.h depends on that.)
#define C_ASSERT(e) static_assert((e) || true, "x86 layout")
#endif
#if defined(_MSC_VER) && _MSC_VER < 1900
#define BS_WIRE_ASSERT(e) typedef char __C_ASSERT__[(e)?1:-1]
#else
#define BS_WIRE_ASSERT(e) static_assert(e, #e)
#endif

#if defined(__cplusplus) && _MSC_VER >= 1900

// What a failed check of the C++ library's checked iterators and subscripts does.
//
// The originals were built with VC++ 2005's checked iterators (_SECURE_SCL=1) and
// _SECURE_SCL_THROWS=1: an out-of-range subscript or a bad iterator threw std::out_of_range, and
// the message handlers rely on it (a bad index from a message ends in their catch (...)). The
// current library's checked mode is _ITERATOR_DEBUG_LEVEL=1 (targets.py); a failed check calls
// _MSVC_STL_DOOM_FUNCTION, which by default ends the process at once (__fastfail). Here it throws
// std::out_of_range again, with the current library's message ("vector subscript out of range").
// The library headers the build uses are the ones tools\gen_stl.py makes from the compiler's: the
// library declares the checked functions noexcept, and does not check the end() of a map or list.
//
// OPENVSRO_STL_CHECKS_INVALID_PARAMETER (GFXFileManager.dll, built without _SECURE_SCL_THROWS
// like its original): a failed check goes to the CRT's invalid parameter handler instead.
#ifndef _MSVC_STL_DOOM_FUNCTION
#ifdef OPENVSRO_STL_CHECKS_INVALID_PARAMETER
#include <corecrt.h>
#define _MSVC_STL_DOOM_FUNCTION(mesg) ::_invalid_parameter_noinfo_noreturn()
#else
// The library's own thrower (declared the same way in <xutility>, defined in the static CRT).
namespace std
{
extern "C++" [[noreturn]] void __cdecl _Xout_of_range(const char*);
}
#define _MSVC_STL_DOOM_FUNCTION(mesg) ::std::_Xout_of_range(mesg)
#endif
#endif

#endif // the current library
