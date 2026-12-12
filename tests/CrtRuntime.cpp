// CrtRuntime.cpp: the C run-time behaviour the programs depend on.
//
//     CrtRuntime.exe [<result file>]
//
// Writes what the CRT and library functions used by the servers return, for ordinary and for bad
// arguments. tests\expected\CrtRuntime.txt is the output of the VC++ 2005 SP1 build (the compiler
// of the originals); the output of every build has to be the same (targets.py "tests").
//
// Known differences of the current CRT, left out here because no program depends on them: atof
// reads "0x10" (VC++ 2005: 0), "inf" and "nan"; strtoul of a negative number out of range;
// sscanf(NULL) calls the invalid parameter handler instead of faulting (both end in catch (...));
// _gmtime64 accepts years after 3000; printf("%n") to a FILE ends the process.
//
// An x64 build has its own expected file (CrtRuntime_x64.txt) with two differences: %p prints 16
// digits, and the two fopen(NULL) lines are missing. There the CRT is compiled so that an
// exception cannot leave fopen, _wfopen, fopen_s (a NULL name), fgets, fseek (a NULL file) and
// getenv: the int of the invalid parameter handler ends the process. The servers call none of
// them like that.

#include <windows.h>
#include <algorithm>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <mbctype.h>
#include <mbstring.h>
#include <process.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <list>
#include <map>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"

namespace
{

FILE* g_fp;
unsigned int g_uRnd = 7;

int Rnd(int nRange)
{
    g_uRnd = g_uRnd * 1664525 + 1013904223;
    return (int)((g_uRnd >> 8) % (unsigned int)nRange);
}

unsigned int Hash(unsigned int h, const char* psz)
{
    for (; *psz; ++psz)
        h = (h ^ (unsigned char)*psz) * 16777619u;
    return h;
}

// The exception type a call ends with: 'i' int (BSAssertFailAndThrow), 'u' unsigned int (the SE
// translator), '?' another, '-' none.
#define THROWS(code)                                                                             \
    {                                                                                            \
        char c = '-';                                                                            \
        try { code; } catch (int) { c = 'i'; } catch (unsigned int) { c = 'u'; } catch (...) { c = '?'; } \
        fprintf(g_fp, "  %c  %s\n", c, #code);                                                   \
    }

void Printf()
{
    char sz[512];
    fprintf(g_fp, "printf\n");
#define P(...) sprintf_s(sz, sizeof(sz), __VA_ARGS__); fprintf(g_fp, "  [%s]\n", sz)
    P("%d %i %u %ld %lu", -5, 7, 4000000000u, -9L, 9UL);
    P("%I64d %I64u %I64x", -1234567890123i64, 18446744073709551615ui64, 0xABCDEF0123456789ui64);
    P("%02d %03d %04d %2d %-4d| %+d", 3, 3, 3, 3, 3, 3);
    P("%x %X %08x %08X %04X %02x %#x %0x", 255, 255, 48879, 48879, 10, 10, 10, 10);
    P("%08lX %lX %p", 48879L, 48879L, (void*)0x1234);
    P("%c%c%c %5s|%-5s|%.2s", 'a', 'b', 'c', "xy", "xy", "xyz");
    P("%s", (const char*)NULL);
    P("%S %hs %ls", L"wide", "narrow", L"wide");
    P("%f %.2f %.3f %0.2f %.0f %8.3f", 1.5, 2.345, -0.0005, 1e10, 2.5, 3.14159);
    P("%f %.10f", (double)123456.789f, 0.1);
    P("%g %g %g", 0.5, 100000.0, 1234.5);
    P("%d%%", 50);
    P("%*d %.*f", 6, 42, 3, 1.0 / 3.0);
    unsigned int h = 2166136261u;
    for (int i = 0; i < 200000; ++i)
    {
        // Values as the code prints them: floats and prices / rates with decimals.
        float fValue = (float)Rnd(1 << 24);
        volatile float f = fValue / (float)(1 + Rnd(4096));
        double d = f;
        sprintf_s(sz, sizeof(sz), "%f %.3f", d, d);
        h = Hash(h, sz);
    }
    fprintf(g_fp, "  200000 random floats with %%f %%.3f: %08x\n", h);

    fprintf(g_fp, "bounded printf\n");
    for (int n = 3; n < 8; ++n)
    {
        memset(sz, '#', 16);
        int r = _snprintf_s(sz, n, _TRUNCATE, "%s", "abcde");
        fprintf(g_fp, "  _snprintf_s(%d, _TRUNCATE) = %d [%s]\n", n, r, sz);
    }
#undef P
}

void Scanf()
{
    fprintf(g_fp, "scanf\n");
    unsigned int a = 1, b = 2, c = 3, d = 4;
    float f = 9.0f;
    int n = sscanf_s("1F ffffffff 12 -7", "%x %x %d %d", &a, &b, &c, &d);
    fprintf(g_fp, "  %d: %x %x %d %d\n", n, a, b, c, d);
    n = sscanf_s("0x1f,zz", "%x %x", &a, &b);
    fprintf(g_fp, "  %d: %x\n", n, a);
    n = sscanf_s("", "%d", &a);
    fprintf(g_fp, "  empty %d\n", n);
    n = sscanf_s("99999999999", "%d", &a);
    fprintf(g_fp, "  too large %d: %d\n", n, a);
    n = sscanf_s("1.25e2", "%f", &f);
    fprintf(g_fp, "  %d: %f\n", n, f);
    n = sscanf_s("5.1.2600.2180", "%d.%d.%d.%d", &a, &b, &c, &d);
    fprintf(g_fp, "  %d: %d %d %d %d\n", n, a, b, c, d);

    static const char* const s_apsz[] = { "12", " 34x", "-5", "", "abc", "2147483648", "4294967295",
                                          "-9999999999", "+7", "1e3", ".5", "1,5" };
    for (int i = 0; i < _countof(s_apsz); ++i)
    {
        const char* psz = s_apsz[i];
        fprintf(g_fp, "  \"%s\": atoi %d atol %ld _atoi64 %I64d atof %f\n", psz, atoi(psz),
                atol(psz), _atoi64(psz), atof(psz));
    }
    unsigned int h = 2166136261u;
    for (int i = 0; i < 100000; ++i)
    {
        char sz[64];
        int nWhole = Rnd(100000);
        sprintf_s(sz, sizeof(sz), "%d.%05d", nWhole, Rnd(100000));
        float x = (float)atof(sz);
        unsigned int u;
        memcpy(&u, &x, 4);
        h = (h ^ u) * 16777619u;
    }
    fprintf(g_fp, "  100000 random decimals as float: %08x\n", h);
}

void Strings()
{
    fprintf(g_fp, "strings\n");
    char sz[64];
    char szDrive[8], szDir[64], szName[64], szExt[16];
    _splitpath_s("C:\\a b\\c.d\\file.name.txt", szDrive, 8, szDir, 64, szName, 64, szExt, 16);
    fprintf(g_fp, "  %s|%s|%s|%s\n", szDrive, szDir, szName, szExt);
    _makepath_s(sz, sizeof(sz), "C", "dir\\sub", "name", "cfg");
    fprintf(g_fp, "  %s\n", sz);
    char szTok[] = ",a,,b;c";
    char* pCtx = NULL;
    for (char* p = strtok_s(szTok, ",;", &pCtx); p; p = strtok_s(NULL, ",;", &pCtx))
        fprintf(g_fp, "  token %s\n", p);
    _itoa_s(-255, sz, sizeof(sz), 16);
    fprintf(g_fp, "  _itoa %s\n", sz);
    fprintf(g_fp, "  _stricmp %d %d %d\n", _stricmp("ABC", "abc"), _stricmp("a", "B") < 0,
            _stricmp("a_", "aB") < 0);
    fprintf(g_fp, "  _stricmp above 127 %d\n", _stricmp("\xC4", "\xE4") == 0);
    fprintf(g_fp, "  tolower %d isalpha %d isspace %d\n", tolower(0xC4), isalpha(0xC4) != 0,
            isspace(0xA0) != 0);
    // A message name may hold double byte characters; the code page is the system's.
    fprintf(g_fp, "  _getmbcp is the system's %d\n", _getmbcp() == (int)GetACP() || !_getmbcp());
}

void Time()
{
    fprintf(g_fp, "time\n");
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = 111; t.tm_mon = 7; t.tm_mday = 16; t.tm_hour = 12; t.tm_isdst = -1;
    time_t v = mktime(&t);
    struct tm u;
    localtime_s(&u, &v);
    fprintf(g_fp, "  %d %d-%d-%d %d:%d wday %d yday %d, time_t %d bytes\n", v == -1, u.tm_year, u.tm_mon,
            u.tm_mday, u.tm_hour, u.tm_min, u.tm_wday, u.tm_yday, (int)sizeof(time_t));
    memset(&t, 0, sizeof(t));
    t.tm_year = 111; t.tm_mon = 12; t.tm_mday = 32; t.tm_isdst = -1;   // carried into the next month
    mktime(&t);
    fprintf(g_fp, "  carried %d-%d-%d\n", t.tm_year, t.tm_mon, t.tm_mday);
    __time64_t big = 0x3FFFFFFFFi64;
    fprintf(g_fp, "  gmtime %d\n", _gmtime64(&big) ? _gmtime64(&big)->tm_year : -1);
    char sz[32];
    memset(&t, 0, sizeof(t));
    t.tm_year = 111; t.tm_mday = 5;
    strftime(sz, sizeof(sz), "%Y-%m-%d %H:%M:%S", &t);
    fprintf(g_fp, "  strftime %s\n", sz);
}

void Random()
{
    fprintf(g_fp, "rand\n ");
    srand(12345);
    unsigned int h = 2166136261u;
    for (int i = 0; i < 100000; ++i)
    {
        int n = rand();
        if (i < 8)
            fprintf(g_fp, " %d", n);
        h = (h ^ (unsigned int)n) * 16777619u;
    }
    fprintf(g_fp, " ... %08x\n", h);
}

struct SItem
{
    int     nKey;
    int     nID;
};

bool LessKey(const SItem& a, const SItem& b) { return a.nKey < b.nKey; }
bool LessKeyPtr(const SItem* a, const SItem* b) { return a->nKey < b->nKey; }
int __cdecl CompareKey(const void* a, const void* b)
{
    return ((const SItem*)a)->nKey - ((const SItem*)b)->nKey;
}

// The order of equal elements (the sorts of the servers compare a level or a rate only).
void Sort()
{
    fprintf(g_fp, "sort\n");
    static const int s_anCount[] = { 2, 5, 10, 31, 32, 33, 40, 41, 100, 1000 };
    for (int n = 0; n < _countof(s_anCount); ++n)
    {
        std::vector<SItem> v(s_anCount[n]);
        for (size_t i = 0; i < v.size(); ++i)
        {
            v[i].nKey = Rnd(8);
            v[i].nID = (int)i;
        }
        std::vector<SItem> q = v;
        std::list<SItem> l(v.begin(), v.end());
        std::vector<SItem*> p;
        for (size_t i = 0; i < v.size(); ++i)
            p.push_back(new SItem(v[i]));
        std::sort(v.begin(), v.end(), LessKey);
        std::sort(p.begin(), p.end(), LessKeyPtr);
        l.sort(LessKey);
        qsort(&q[0], q.size(), sizeof(SItem), CompareKey);
        unsigned int h1 = 2166136261u, h2 = h1, h3 = h1, h4 = h1;
        std::list<SItem>::iterator it = l.begin();
        bool bOrdered = true;
        for (size_t i = 0; i < v.size(); ++i, ++it)
        {
            h1 = (h1 ^ v[i].nID) * 16777619u;
            h2 = (h2 ^ p[i]->nID) * 16777619u;
            h3 = (h3 ^ it->nID) * 16777619u;
            h4 = (h4 ^ q[i].nID) * 16777619u;
            if (i && (v[i].nKey < v[i - 1].nKey || q[i].nKey < q[i - 1].nKey))
                bOrdered = false;
        }
        fprintf(g_fp, "  %4d: std::sort %08x %08x list.sort %08x qsort %08x ordered %d\n",
                s_anCount[n], h1, h2, h3, h4, bOrdered);
    }
}

// The handler of the servers (BSInstallSETranslator): a bad argument throws int, an access
// violation unsigned int.
void Handlers()
{
    BSInstallSETranslator();
    g_dwBSDebugFlags[0] = g_dwBSDebugFlags[1] = 0;
    fprintf(g_fp, "bad arguments\n");
    char sz[8];
    static const char* const s_pszLong = "a text longer than the buffer";
    char* volatile pNull = NULL;
    const char* volatile pszNull = NULL;
    THROWS(strcpy_s(sz, sizeof(sz), s_pszLong))
    THROWS(strcat_s(sz, 4, s_pszLong))
    THROWS(strcpy_s(pNull, 8, "a"))
    THROWS(strcpy_s(sz, sizeof(sz), pszNull))
    THROWS(sprintf_s(sz, sizeof(sz), "%s", s_pszLong))
    THROWS(sprintf_s(sz, sizeof(sz), pszNull))
    THROWS(_snprintf_s(sz, sizeof(sz), _TRUNCATE, "%s", s_pszLong))
    THROWS(_snprintf_s(sz, sizeof(sz), 7, "%s", s_pszLong))
    THROWS(_snprintf_s(sz, sizeof(sz), 20, "%s", s_pszLong))
    THROWS(strncpy_s(sz, sizeof(sz), s_pszLong, 20))
    THROWS(strncpy_s(sz, sizeof(sz), s_pszLong, _TRUNCATE))
    THROWS(memcpy_s(sz, 2, s_pszLong, 8))
    THROWS(_itoa_s(123456789, sz, 4, 10))
    THROWS(atoi(pszNull))
    THROWS(_atoi64(pszNull))
    THROWS(atof(pszNull))
    THROWS(_stricmp(pszNull, "a"))
    THROWS(_splitpath_s("C:\\a\\a long file name.txt", NULL, 0, NULL, 0, sz, 8, NULL, 0))
    THROWS(strtok_s(NULL, ",", &(char*&)pNull))
#ifndef _WIN64
    THROWS(fopen(pszNull, "r"))
    THROWS(fopen("x", pszNull))
#endif
    THROWS(fclose(NULL))
    THROWS(fprintf(NULL, "a"))
    THROWS({ time_t t = -5; struct tm u; localtime_s(&u, &t); })
    THROWS({ struct tm u; memset(&u, 0xFF, sizeof(u)); char szT[8]; strftime(szT, 8, "%Y", &u); })
    THROWS(*(volatile int*)pNull = 1)
    THROWS(g_uRnd = (unsigned int)strlen(pszNull))
    THROWS({ volatile int nZero = 0; nZero = 5 / nZero; })
    THROWS(malloc((size_t)-64))
    THROWS(std::vector<int> v; v.reserve((size_t)-1))
    THROWS(std::string s((size_t)-8, 'a'))
    THROWS(operator new((size_t)-64))
}

unsigned int g_uStaticOrder = 1;

struct SStatic
{
    SStatic(int n) { g_uStaticOrder = g_uStaticOrder * 10 + n; }
};

SStatic g_Static1(1);
SStatic g_Static2(2);
int g_nDynamic = Rnd(10) >= 0 ? 4 : 0;
SStatic g_Static3(3);

// The floating point unit as the CRT starts it: 53 bits, to nearest, no exceptions.
void Fpu()
{
    fprintf(g_fp, "fpu\n");
#ifdef _M_IX86
    fprintf(g_fp, "  control word %08x\n", _controlfp(0, 0) & (_MCW_PC | _MCW_RC | _MCW_EM));
#else
    fprintf(g_fp, "  control word %08x\n", (_controlfp(0, 0) & (_MCW_RC | _MCW_EM)) | _PC_53);
#endif
    volatile double dZero = 0.0;
    volatile double dBig = 1e30;
    fprintf(g_fp, "  (int)1e30 %08x (int)NaN %08x\n", (int)dBig, (int)(dZero / dZero));
    fprintf(g_fp, "  (__int64)1e30 %I64x (DWORD)-1.5 %08x (DWORD)3e9 %08x\n", (__int64)dBig,
            (DWORD)(double)(dZero - 1.5), (DWORD)(double)(dZero + 3e9));
    fprintf(g_fp, "  (BYTE)300.7 %d (WORD)-1.0 %d\n", (int)(BYTE)(int)(dZero + 300.7),
            (int)(WORD)(int)(dZero - 1.0));
}

} // namespace

int main(int argc, char** argv)
{
    g_fp = stdout;
    if (argc > 1 && fopen_s(&g_fp, argv[1], "w"))
        return 2;
    setvbuf(g_fp, NULL, _IONBF, 0);
    fprintf(g_fp, "static initialisers in order: %u %d\n", g_uStaticOrder, g_nDynamic);
    Printf();
    Scanf();
    Strings();
    Time();
    Random();
    Sort();
    Fpu();
    Handlers();
    fclose(g_fp);
    return 0;
}
