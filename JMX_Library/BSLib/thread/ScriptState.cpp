#include "BSLib/thread/ScriptState.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

CScriptState g_EventScriptState;    // 0xD67548

CScriptState g_QuestScriptState;    // 0xD23718

// sub_976650
void CScriptState::Open()
{
    if (m_pMainState == NULL)
    {
        lua_State* L = luaL_newstate();
        m_pMainState = L;
        m_pState = L;
    }
}

// sub_976590
CScriptState::CScriptState()
{
    if (m_pMainState == NULL)
    {
        lua_State* L = luaL_newstate();
        m_pMainState = L;
        luaL_openlibs(L);
    }
}

// sub_9765C0
CScriptState::~CScriptState()
{
    if (m_pMainState)
        lua_close(m_pMainState);
}

// 0x976640
void CScriptState::Close()
{
    // Every event closes the one shared state at the exit of the process. The original closed it
    // again and again (a crash when the game server ends before its start is complete).
    if (!m_pState)
        return;
    lua_close(m_pState);
    if (m_pMainState == m_pState)
        m_pMainState = NULL;
    m_pState = NULL;
}

// sub_9765D0
BOOL CScriptState::OpenLibState()
{
    lua_State* L = luaL_newstate();
    m_pState = L;
    if (!L)
        return FALSE;
    luaopen_base(L);
    luaopen_string(m_pState);
    luaopen_table(m_pState);
    return TRUE;
}

// sub_9769D0
const char* CScriptState::CheckTopString()
{
    return luaL_checklstring(m_pMainState, -1, NULL);
}

// sub_976A30
bool CScriptState::DoFile(const char* pszFullPath)
{
    std::string strFile = ScriptState_ResolveFileName(pszFullPath);
    if (luaL_loadfile(m_pMainState, strFile.c_str()) != 0)
        return false;
    if (lua_pcall(m_pMainState, 0, LUA_MULTRET, 0) != 0)
        return false;
    return true;
}

// sub_976C20
bool CScriptState::Register(lua_CFunction fn, const char* pszName)
{
    lua_pushcclosure(m_pMainState, fn, 0);
    lua_setfield(m_pMainState, LUA_GLOBALSINDEX, pszName);
    return true;
}

// sub_976670. Drive 3, the other parts 0x100 characters (_splitpath_s). Each name is built as
// ((drive + directory) + file name) + extension; the second one is assigned into the result.
std::string ScriptState_ResolveFileName(const char* pszFullPath)
{
    char szDrive[4];
    char szDir[256];
    char szFilename[256];
    char szExt[256];
    _splitpath_s(pszFullPath, szDrive, 3, szDir, 0x100, szFilename, 0x100, szExt, 0x100);

    std::string strPath = std::string(szDrive) + szDir + szFilename + ".LUA";
    FILE* pFile;
    fopen_s(&pFile, strPath.c_str(), "r");
    if (!pFile)
    {
        strPath = std::string(szDrive) + szDir + szFilename + ".sct";
        fopen_s(&pFile, strPath.c_str(), "r");
        if (!pFile)
            return strPath;
    }
    fclose(pFile);
    return strPath;
}

// sub_976B70: the pcall is the inlined lua_pcall of DoFile (no arguments, LUA_MULTRET, no
// error function).
bool CScriptState::DoString(const char* pszText)
{
    if (luaL_loadbuffer(m_pMainState, pszText, strlen(pszText), "?") != 0)
        return false;
    return lua_pcall(m_pMainState, 0, LUA_MULTRET, 0) == 0;
}

// sub_976C40
const char* CScriptState::OptString(int nArg)
{
    return luaL_optlstring(m_pMainState, nArg, NULL, NULL);
}

// sub_976C90
double CScriptState::OptNumber(int nArg, double dDefault)
{
    return luaL_optnumber(m_pMainState, nArg, dDefault);
}

// sub_976CC0
void CScriptState::PushNumber(double dValue)
{
    lua_pushnumber(m_pMainState, dValue);
}
