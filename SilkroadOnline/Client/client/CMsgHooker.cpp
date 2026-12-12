#include "CMsgHooker.h"

// ---- hook state globals (file scope; addresses in comments) --------------------------------------
static HHOOK   g_hMsgHook        = 0;   // 0xEE7C6C  SetWindowsHookExA result
static WNDPROC g_pfnPrevWndProc  = 0;   // 0xEE7C68  previous window procedure
static DWORD   g_dwHookTick[256] = {0}; // 0xEE7C70  tick of the last real keypress per vkey ([0]=any)

static const DWORD INJECT_TIMEOUT_MS = 0x1388;   // 5000 ms liveness window

// ---- free callbacks the installer wires in (not class members) -----------------------------------
// 0x56E090: keyboard hook. Stamps the tick of the last real keypress for the pressed vkey (and [0]).
static LRESULT CALLBACK MsgHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0)
    {
        g_dwHookTick[0] = GetTickCount();
        g_dwHookTick[(BYTE)wParam] = g_dwHookTick[0];   // quirk: [0] doubles as VK 0x00 and "any key"
    }
    return CallNextHookEx(g_hMsgHook, nCode, wParam, lParam);
}

// 0x56E0D0: wndproc subclass. Rejects keyboard messages that arrived without the hook having stamped a
// recent real keypress (synthetic/injected input).
static LRESULT CALLBACK MsgHookWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    DWORD dwNow = GetTickCount();
    if (uMsg == WM_KEYDOWN)
    {
        // quirk: an unseen vkey has tick 0, so dwNow - 0 > 5000 swallows it after 5 s of uptime.
        if (dwNow - g_dwHookTick[(BYTE)wParam] > INJECT_TIMEOUT_MS)
            return 1;   // handled -> swallow the injected key
    }
    else if (uMsg == WM_CHAR)
    {
        if (dwNow - g_dwHookTick[0] > INJECT_TIMEOUT_MS)
            return 0;   // swallow
    }
    if (uMsg == WM_DESTROY)
        UnhookWindowsHookEx(g_hMsgHook);
    return CallWindowProcA(g_pfnPrevWndProc, hWnd, uMsg, wParam, lParam);
}

// ---- ctor and the singleton ----------------------------------------------------------------------
CMsgHooker::CMsgHooker()
    : m_dwReserved(0)
{
    g_pMsgHooker = this;
}

CMsgHooker  g_MsgHooker;                    // 0xEB0220
CMsgHooker* g_pMsgHooker = &g_MsgHooker;    // 0xEECD4C (static-init pointer assignment)

// ---- slot 3: the one real method -----------------------------------------------------------------
BOOL CMsgHooker::InstallHooks(HWND hWnd)
{
    g_hMsgHook = SetWindowsHookExA(WH_KEYBOARD, MsgHookProc, NULL, GetCurrentThreadId());
    g_pfnPrevWndProc = (WNDPROC)GetWindowLongPtrA(hWnd, GWLP_WNDPROC);
    SetWindowLongPtrA(hWnd, GWLP_WNDPROC, (LONG_PTR)MsgHookWndProc);
    return TRUE;
}

// ---- constant stub slots (still virtual-called; port as real virtuals) ---------------------------
BOOL CMsgHooker::Slot0()           { return TRUE; }
BOOL CMsgHooker::Slot1()           { return TRUE; }
BOOL CMsgHooker::Slot2(DWORD)      { return FALSE; }
BOOL CMsgHooker::Slot4()           { return TRUE; }
BOOL CMsgHooker::Slot5(DWORD)      { return TRUE; }
BOOL CMsgHooker::Slot6()           { return TRUE; }
BOOL CMsgHooker::Slot7()           { return TRUE; }

// ---- the stripped free functions -------------------------------------------------------------------
// 0x56E040
BOOL MsgHooker_Startup()
{
    return TRUE;
}

// 0x56E050
BOOL MsgHooker_Shutdown()
{
    return TRUE;
}
