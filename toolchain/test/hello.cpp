// Smoke test of the toolchain (toolchain\env.cmd):
//     cl /nologo /O2 /MT /EHsc toolchain\test\hello.cpp && hello.exe
// prints the compiler version; Visual Studio 2026 (MSVC v145) is _MSC_VER 1950 or later, x86.
#include <windows.h>
#include <map>
#include <string>
#include <cstdio>

#if _MSC_VER < 1950
#error toolchain\env.cmd should give the Visual Studio 2026 compiler (MSVC v145, _MSC_VER 1950+).
#endif
#ifndef _M_IX86
#error The build targets x86: toolchain\env.cmd sets up the x86 compiler.
#endif

int main()
{
    std::map<int, std::string> m;
    m[1] = "msvc-v145";
    std::printf("%s _MSC_FULL_VER=%d sizeof(std::map)=%u\n", m[1].c_str(), _MSC_FULL_VER, (unsigned)sizeof(m));
    return GetCurrentProcessId() ? 0 : 1;
}
