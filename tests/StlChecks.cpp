// StlChecks.cpp: a wrong index, iterator or pointer ends in the caller's catch (...).
//
// The servers run every message handler inside a catch (...): a bad index from a message or a
// NULL object drops the message, and the server goes on. That needs every failed check of the C++
// library to throw out of the functions it is made in, with every compiler of the build: VC++ 2005
// threw (_SECURE_SCL_THROWS=1), the current library ends the process unless BSLib\Toolset.h and
// tools\gen_stl.py change it. Every case runs in a process of its own (StlChecks.exe <number>),
// without an argument the exe runs all of them. (--begin() of a map is no case: VC++ 2005 does not
// check it.)

#include <windows.h>
#include <exception>
#include <stdio.h>
#include <stdlib.h>

#include <deque>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "BSLib/StdextHash.h"

namespace
{

struct SObject
{
    int                             anPad[40];
    std::vector<int>                v;
    std::map<int, int>              m;
    std::list<int>                  l;
    std::deque<int>                 d;
    std::string                     s;
    stdext::hash_map<int, int>      h;
    std::set<int>                   t;
};

volatile int    g_nBig = 50;
volatile int    g_nSink;
SObject* volatile g_pNull;

// The check in a function of its own that is not inlined, like an accessor in another object file.
__declspec(noinline) int VectorAt(const std::vector<int>& v, int i) { return v[i]; }
__declspec(noinline) void MapErase(std::map<int, int>& m, int nKey) { m.erase(m.find(nKey)); }
__declspec(noinline) int MapValue(std::map<int, int>& m, int nKey) { return m.find(nKey)->second; }

struct SThrowingDestructor
{
    std::vector<int>* pVector;
    __declspec(noinline) ~SThrowingDestructor() { g_nSink = (*pVector)[g_nBig]; }
};

struct SPayload
{
    int     nValue;
    int Get() const { return nValue; }
};

#define CASE(text, ...) case __LINE__ - CASE_FIRST: if (bName) return text; { __VA_ARGS__; } break;

enum { CASE_FIRST = __LINE__ + 11 };

// Runs one case, or returns its name.
const char* Run(int nCase, bool bName)
{
    SObject* pObj = bName ? NULL : new SObject;
    if (pObj)
    {
        pObj->v.push_back(1); pObj->l.push_back(1); pObj->d.push_back(1); pObj->m[1] = 1; pObj->s = "a"; pObj->h[1] = 1; pObj->t.insert(1);
    }
    switch (nCase) {
    CASE("vector[]", g_nSink = pObj->v[g_nBig])
    CASE("vector[] in a function", g_nSink = VectorAt(pObj->v, g_nBig))
    CASE("vector[] negative", g_nSink = pObj->v[-g_nBig])
    CASE("vector[] = value", pObj->v[g_nBig] = 1)
    CASE("vector.at()", g_nSink = pObj->v.at(g_nBig))
    CASE("*vector.end()", g_nSink = *pObj->v.end())
    CASE("++vector.end()", std::vector<int>::iterator it = pObj->v.end(); ++it)
    CASE("--vector.begin()", std::vector<int>::iterator it = pObj->v.begin(); --it)
    CASE("vector iterator + n", g_nSink = *(pObj->v.begin() + g_nBig))
    CASE("vector.begin() of an empty one", pObj->v.clear(); g_nSink = *pObj->v.begin())
    CASE("deque[]", g_nSink = pObj->d[g_nBig])
    CASE("*deque.end()", g_nSink = *pObj->d.end())
    CASE("string[]", g_nSink = pObj->s[g_nBig])
    CASE("string.at()", g_nSink = pObj->s.at(g_nBig))
    CASE("string.substr()", g_nSink = (int)pObj->s.substr(g_nBig).size())
    CASE("string.erase()", pObj->s.erase(g_nBig, 1))
    CASE("*string.end()", g_nSink = *pObj->s.end())
    CASE("*list.end()", g_nSink = *pObj->l.end())
    CASE("++list.end()", std::list<int>::iterator it = pObj->l.end(); ++it)
    CASE("--list.begin()", std::list<int>::iterator it = pObj->l.begin(); --it)
    CASE("*list.begin() of an empty one", pObj->l.clear(); g_nSink = *pObj->l.begin())
    CASE("map.find()->second, not found", g_nSink = pObj->m.find(9)->second)
    CASE("the same in a function", g_nSink = MapValue(pObj->m, 9))
    CASE("map.find()->second = value", pObj->m.find(9)->second = 1)
    CASE("++map.end()", std::map<int, int>::iterator it = pObj->m.end(); ++it)
    CASE("map.begin()->first of an empty one", pObj->m.clear(); g_nSink = pObj->m.begin()->first)
    CASE("map.erase(end())", pObj->m.erase(pObj->m.end()))
    CASE("map.erase(find()), not found", MapErase(pObj->m, 9))
    CASE("set.erase(end())", pObj->t.erase(pObj->t.end()))
    CASE("*set.find(), not found", g_nSink = *pObj->t.find(9))
    CASE("hash_map.find()->second, not found", g_nSink = pObj->h.find(9)->second)
    CASE("a failed check in a destructor", SThrowingDestructor x; x.pVector = &pObj->v)
    CASE("NULL object: vector.size()", g_nSink = (int)g_pNull->v.size())
    CASE("NULL object: vector.empty()", g_nSink = g_pNull->v.empty())
    CASE("NULL object: vector[]", g_nSink = g_pNull->v[0])
    CASE("NULL object: string.c_str()", g_nSink = *g_pNull->s.c_str())
    CASE("NULL object: map.find()", g_nSink = g_pNull->m.find(1) == g_pNull->m.end())
    CASE("NULL object: list.begin()", g_nSink = *g_pNull->l.begin())
    CASE("NULL object: hash_map.find()", g_nSink = g_pNull->h.find(1) == g_pNull->h.end())
    CASE("NULL object: string copy", std::string x(g_pNull->s); g_nSink = (int)x.size())
    CASE("NULL object: member function", g_nSink = ((SPayload*)(void*)g_pNull)->Get())
    CASE("division by zero", int nZero = g_nBig - 50; g_nSink = g_nBig / nZero)
    default:
        return NULL;
    }
    return "";
}

void OnTerminate()
{
    printf("std::terminate\n");
    fflush(stdout);
    _exit(3);
}

int RunOne(int nCase)
{
    std::set_terminate(OnTerminate);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    try
    {
        Run(nCase, false);
    }
    catch (...)
    {
        return 0;
    }
    printf("no exception\n");
    return 1;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc > 1)
        return RunOne(atoi(argv[1]));
    char szExe[MAX_PATH];
    GetModuleFileNameA(NULL, szExe, sizeof(szExe));
    int nFailed = 0;
    int nCase = 0;
    for (; Run(nCase, true); ++nCase)
    {
        char szCmd[MAX_PATH + 32];
        sprintf_s(szCmd, sizeof(szCmd), "\"%s\" %d", szExe, nCase);
        STARTUPINFOA si = { sizeof(si) };
        PROCESS_INFORMATION pi;
        DWORD dwExit = (DWORD)-1;
        if (CreateProcessA(NULL, szCmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        {
            WaitForSingleObject(pi.hProcess, INFINITE);
            GetExitCodeProcess(pi.hProcess, &dwExit);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        if (dwExit)
        {
            printf("FAILED  %-40s exit code %08lX\n", Run(nCase, true), dwExit);
            ++nFailed;
        }
    }
    printf("StlChecks: %d cases, %d failed\n", nCase, nFailed);
    return nFailed != 0;
}
