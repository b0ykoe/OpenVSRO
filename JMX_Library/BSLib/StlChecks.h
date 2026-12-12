#pragma once

// What a failed check of the C++ library's checked iterators and subscripts does. Included into
// every compile ahead of the source (/FI, targets.py), so that it is in place before any library
// header.
//
// The originals were built with VC++ 2005's checked iterators (_SECURE_SCL=1) and
// _SECURE_SCL_THROWS=1: an out-of-range subscript or a bad iterator threw std::out_of_range, and
// the ported code relies on that in places (docs/original-bugs). The current library's checked
// mode is _ITERATOR_DEBUG_LEVEL=1 (targets.py); a failed check calls _MSVC_STL_DOOM_FUNCTION,
// which by default ends the process at once (__fastfail). Here it throws std::out_of_range again,
// with the current library's message ("vector subscript out of range", ...).
//
// Differences from VC++ 2005 that remain:
// - the current library declares many checked operations noexcept (iterator *, ++, --, erase):
//   a throw out of one of them ends in std::terminate wherever the compiler keeps the noexcept
//   boundary, instead of reaching a catch;
// - erasing or dereferencing the end() of a std::map / std::set / std::list is not checked at
//   level 1 (it is undefined behaviour); the ported code that relies on the old throw does the
//   check itself.
//
// OPENVSRO_STL_CHECKS_INVALID_PARAMETER (GFXFileManager.dll, built without _SECURE_SCL_THROWS
// like its original): a failed check goes to the CRT's invalid parameter handler instead.

#ifdef __cplusplus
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
#endif
