#pragma once

#include <string>

#include <winsock2.h>
#include <windows.h>

// ScriptState.h: CScriptState (8 bytes), the Lua state the quest scripts (0xD23718) and the event
// scripts (0xD67548) run in, and the few Lua 5.1 entry points the game server calls.
//
// Lua 5.1 is linked statically into the original (0x9C1460 .. 0x9DC3B9, library code). The tree
// has no lua.h yet; the declarations below are the Lua 5.1 C API ones.

struct lua_State;
typedef int (*lua_CFunction)(lua_State* L);

#define LUA_GLOBALSINDEX    (-10002)
#define LUA_MULTRET         (-1)

extern "C"
{
    lua_State*  luaL_newstate(void);
    void        lua_close(lua_State* L);
    void        lua_pushcclosure(lua_State* L, lua_CFunction fn, int n);
    void        lua_setfield(lua_State* L, int idx, const char* k);
    int         luaL_loadfile(lua_State* L, const char* filename);              // sub_9C2360
    int         lua_pcall(lua_State* L, int nargs, int nresults, int errfunc);
    const char* luaL_checklstring(lua_State* L, int narg, size_t* l);
    int         luaopen_base(lua_State* L);
    int         luaopen_string(lua_State* L);                                   // sub_9C7110
    int         luaopen_table(lua_State* L);
    int         luaL_loadbuffer(lua_State* L, const char* buff, size_t sz, const char* name);
    const char* luaL_optlstring(lua_State* L, int narg, const char* def, size_t* l);
    double      luaL_optnumber(lua_State* L, int narg, double def);
    void        lua_pushnumber(lua_State* L, double n);
    void        luaL_openlibs(lua_State* L);                                    // sub_9C26E0
}

class CScriptState
{
public:
    // sub_976650 (state in esi): the state is made once (luaL_newstate, inlined in the original:
    // lua_newstate with the default allocator, then the panic function sub_9C2680 stored in the
    // global state +0x58). Both members point to it.
    void Open();
    // sub_976590 (state in esi, returns it): the constructor; its only callers are the dynamic
    // initializers of the two global states (0xACF520 g_QuestScriptState, 0xAD1060
    // g_EventScriptState). Like Open, but only m_pMainState gets the new state (luaL_newstate
    // inlined), and every standard library is opened into it (luaL_openlibs). The members are
    // not set first: the check relies on the zero-filled static storage of the globals.
    CScriptState();
    // sub_9765C0 (state in eax; the atexit destructors 0xAD3940 / 0xAD7AD0 of the two globals):
    // lua_close of m_pMainState when there is one (m_pState is left alone).
    ~CScriptState();

    // 0x976640 (__cdecl, only for the event scripts' state 0xD67548: the object is a constant
    // in the original): lua_close of m_pState, which is NULL after it.
    void Close();

    // sub_976C20 (function in eax, state in ebx, name in edi): lua_register of the function
    // under the name into the main state. Returns 1 (mov al, 1; the upper bytes of eax are what
    // lua_setfield left).
    bool Register(lua_CFunction fn, const char* pszName);

    // sub_976A30 (__thiscall, path pushed; chunk 60): the script file of the path
    // (ScriptState_ResolveFileName: .LUA, else .sct) is loaded (luaL_loadfile) and run
    // (lua_pcall inlined: no arguments, LUA_MULTRET, no error function) in the main state.
    // true when both succeed (al 1), else false.
    bool DoFile(const char* pszFullPath);
    // sub_976B70 (state in eax, text in edi; CBasicQuest's script functions):
    // the text is loaded as the chunk "?" (luaL_loadbuffer inlined: lua_load with the string
    // reader) and run like DoFile in the main state. true when both succeed (al).
    bool DoString(const char* pszText);
    // sub_976C40 (state in eax, argument in ecx; the quest script functions sub_869D70 ..;
    // ScriptState.cpp): the string argument of the main state, NULL for none / nil
    // (luaL_optlstring inlined: anything else that is no string raises "string expected").
    const char* OptString(int nArg);
    // sub_976C90 (state in eax, argument in esi, default pushed; the quest script functions;
    // ScriptState.cpp): the number argument, dDefault for none / nil (luaL_optnumber inlined;
    // the result in st0).
    double OptNumber(int nArg, double dDefault);
    // sub_976CC0 (state in eax, number pushed; the quest script functions): the
    // number goes onto the main state's stack (lua_pushnumber inlined). eax: the lua_State.
    void PushNumber(double dValue);
    // sub_9765D0 (__cdecl, only for the event scripts' state 0xD67548; chunk 60): a new Lua
    // state (luaL_newstate inlined: lua_newstate, the panic function sub_9C2680) goes into
    // m_pState only (m_pMainState stays); without it 0. Else the base (with "coroutine"),
    // string and table libraries are opened into it (luaopen_base / luaopen_table inlined) and
    // 1 is returned.
    BOOL OpenLibState();
    // sub_9769D0 (__cdecl, only for the event scripts' state 0xD67548; chunk 60): the string on
    // the top of the main state's stack (luaL_checklstring(L, -1, NULL) inlined: a number is
    // converted in place, anything else raises the Lua error "string expected").
    const char* CheckTopString();

    lua_State*  m_pMainState;   // +00
    lua_State*  m_pState;       // +04
};

C_ASSERT(sizeof(CScriptState) == 8);

// 0xD67548: the event scripts' state (dynamic initializer 0xAD1060: constructed with the standard
// libraries in m_pMainState; atexit destructor 0xAD7AD0).
extern CScriptState g_EventScriptState;

// 0xD23718: the quest scripts' state (QuestManager / QuestScriptLua; dynamic initializer
// 0xACF520: constructed with the standard libraries in m_pMainState; atexit destructor
// 0xAD3940).
extern CScriptState g_QuestScriptState;

// sub_976670: the script file of a path: <drive><dir><name>.LUA when it exists, else
// <drive><dir><name>.sct.
std::string ScriptState_ResolveFileName(const char* pszFullPath);
