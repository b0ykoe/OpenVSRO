#include "gfx/gfxmainframe/LogViewer.h"

#include <shellapi.h>                  // ExtractIconExA (WIN32_LEAN_AND_MEAN leaves it out)

#include "gfx/gfxmainframe/LogViewerMgr.h"

// 0x11116B0
CLogViewer* CLogViewer::s_pCreating = NULL;

namespace
{
    enum
    {
        ID_EDIT     = 100,
        ID_SAVE     = 200
    };
}

// 0xBBB3D0
CLogViewer::CLogViewer()
    : m_pManager(NULL)
{
    m_strName = "";
    m_strLogFolder = "";
}

// 0xBBB140
CLogViewer::~CLogViewer()
{
}

// 0xBBB460
BOOL CLogViewer::Create(CLogViewerMgr* pManager, DWORD dwHandle, BOOL bEnableSave, int nWidth,
                        int nHeight, const char* szName, const char* szLogFolder,
                        HBRUSH hbrBackground)
{
    HICON hIconLarge = NULL;
    HICON hIconSmall = NULL;
    m_strName = LString(szName);
    m_strLogFolder = LString(szLogFolder);
    m_dwHandle = dwHandle;
    m_bEnableSave = bEnableSave;
    m_pManager = pManager;
    if (pManager == NULL)
    {
        return FALSE;
    }

    ExtractIconExA("cmd.exe", 0, &hIconLarge, &hIconSmall, 1);
    WNDCLASSEXA wc;
    wc.style = CS_VREDRAW | CS_HREDRAW | CS_OWNDC;
    wc.lpfnWndProc = StaticWndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hIcon = hIconLarge;
    wc.hIconSm = hIconSmall;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = hbrBackground;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = szName;
    wc.cbSize = sizeof(WNDCLASSEXA);
    RegisterClassExA(&wc);

    m_nWidth = nWidth;
    m_nHeight = nHeight;
    int x = GetSystemMetrics(SM_CXSCREEN) - nWidth;
    s_pCreating = this;
    m_hWnd = CreateWindowExA(WS_EX_APPWINDOW, szName, szName, WS_OVERLAPPEDWINDOW, x, 0,
                             m_nWidth, m_nHeight, NULL, NULL, GetModuleHandleA(NULL), this);
    s_pCreating = NULL;
    if (m_hWnd == NULL)
    {
        return FALSE;
    }
    ShowWindow(m_hWnd, SW_SHOW);
    return TRUE;
}

// 0xBBAE30
BOOL CLogViewer::Close()
{
    // BUG(CL-002): DestroyWindow sends WM_DESTROY, whose handler has the manager delete this
    // object; m_hWnd is then read from freed memory and WM_DESTROY is sent once more to the
    // destroyed window.
    DestroyWindow(m_hWnd);
    SendMessageA(m_hWnd, WM_DESTROY, 0, 0);
    return TRUE;
}

// 0xBBAE60
BOOL CLogViewer::ClearLog()
{
    return SetWindowTextA(m_hEdit, "");
}

// 0xBBAE70
BOOL CLogViewer::AddLog(const char* szText)
{
    // Caret to the end, then insert there (undoable).
    SendMessageA(m_hEdit, EM_SETSEL, 0, -1);
    SendMessageA(m_hEdit, EM_SETSEL, (WPARAM)-1, -1);
    SendMessageA(m_hEdit, EM_REPLACESEL, TRUE, (LPARAM)szText);
    return TRUE;
}

// 0xBBAEC0
BOOL CLogViewer::AddHeader(const char* szTitle)
{
    SYSTEMTIME st;
    char szText[256];
    GetLocalTime(&st);
    wsprintfA(szText, "[ %s ]\r\n", szTitle);
    AddLog(szText);
    wsprintfA(szText, "[ Day : %d.%d.%d ]\r\n", st.wYear, st.wMonth, st.wDay);
    AddLog(szText);
    wsprintfA(szText, "[ Time : H :%d M : %d S : %d ]\r\n", st.wHour, st.wMinute, st.wSecond);
    AddLog(szText);
    return TRUE;
}

// 0xBBAF90
BOOL CLogViewer::SaveLog()
{
    char szBuffer[1024];
    if (m_strLogFolder != "")
    {
        wsprintfA(szBuffer, "%s\\[[Log_%d]]_%s.txt", m_strLogFolder.c_str(), m_dwHandle,
                  m_strName.c_str());
    }
    else
    {
        wsprintfA(szBuffer, "[[Log_%d]]_%s.txt", m_dwHandle, m_strName.c_str());
    }
    HANDLE hFile = CreateFileA(szBuffer, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        return FALSE;
    }

    wsprintfA(szBuffer, "Save Log File... =>[[Log_%d]]_%s.txt", m_dwHandle, m_strName.c_str());
    AddHeader(szBuffer);
    UINT nLines = (UINT)SendMessageA(m_hEdit, EM_GETLINECOUNT, 0, 0);
    for (UINT i = 0; i < nLines; ++i)
    {
        memset(szBuffer, 0, sizeof(szBuffer));
        // BUG(CL-001): EM_GETLINE takes the buffer size from the first WORD of the buffer; the
        // text "1" makes it 0x31, so only the first 49 characters of each line are saved.
        wsprintfA(szBuffer, "%d", 1);
        LRESULT nLength = SendMessageA(m_hEdit, EM_GETLINE, i, (LPARAM)szBuffer);
        if (nLength != 0)
        {
            // The line is not terminated by EM_GETLINE: the source of this wsprintfA (the same
            // buffer) ends at the zeroes left by the memset.
            wsprintfA(szBuffer, "%s\r\n", szBuffer);
            DWORD dwWritten;
            WriteFile(hFile, szBuffer, nLength + 2, &dwWritten, NULL);
        }
    }
    CloseHandle(hFile);
    return TRUE;
}

// 0xBBB350
LRESULT CALLBACK CLogViewer::StaticWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_CREATE)
    {
        if (s_pCreating != NULL)
        {
            s_pCreating->WndProc(hWnd, WM_CREATE, wParam, lParam);
        }
        return 0;
    }

    CLogViewer* pViewer = (CLogViewer*)GetWindowLongPtrA(hWnd, GWLP_USERDATA);
    if (pViewer != NULL)
    {
        return pViewer->WndProc(hWnd, uMsg, wParam, lParam);
    }
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

// 0xBBB1A0
LRESULT CALLBACK CLogViewer::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
    {
        m_hEdit = CreateWindowExA(0, "Edit", NULL,
                                  WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | ES_MULTILINE
                                      | ES_AUTOVSCROLL | ES_READONLY,
                                  100, 100, 200, 200, hWnd, (HMENU)ID_EDIT,
                                  GetModuleHandleA(NULL), NULL);
        m_hEditBrush = CreateSolidBrush(RGB(0, 0, 0));
        if (m_bEnableSave)
        {
            HMENU hMenu = CreateMenu();
            HMENU hFileMenu = CreatePopupMenu();
            AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hFileMenu, "File(F)");
            AppendMenuA(hFileMenu, MF_STRING, ID_SAVE, "Save(S)");
            SetMenu(hWnd, hMenu);
        }
        SetWindowLongPtrA(hWnd, GWLP_USERDATA, (LONG_PTR)this);
        return 0;
    }

    case WM_DESTROY:
        m_pManager->Remove(m_dwHandle);
        return 0;

    case WM_SIZE:
        MoveWindow(m_hEdit, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
        break;

    case WM_COMMAND:
        if (m_bEnableSave && LOWORD(wParam) == ID_SAVE)
        {
            SaveLog();
        }
        break;

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wParam, RGB(255, 255, 255));
        SetBkColor((HDC)wParam, RGB(0, 0, 0));
        return (LRESULT)m_hEditBrush;
    }
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}
