// Smoke test of a toolchain of toolchain\env.cmd:
//     cl /nologo /O2 /MT /EHsc toolchain\test\hello.cpp && hello.exe
// prints the compiler version: _MSC_VER 1950 or later for Visual Studio 2026 (MSVC v145), 1400 for
// TOOLSET=vc80.
#include <windows.h>
#include <map>
#include <string>
#include <cstdio>

#if _MSC_VER != 1400 && _MSC_VER < 1950
#error toolchain\env.cmd should give MSVC v145 (_MSC_VER 1950+) or VC++ 2005 (1400).
#endif

int main()
{
    std::map<int, std::string> m;
    m[1] = "map";
    std::printf("%s _MSC_FULL_VER=%d sizeof(std::map)=%u\n", m[1].c_str(), _MSC_FULL_VER, (unsigned)sizeof(m));
    return GetCurrentProcessId() ? 0 : 1;
}
