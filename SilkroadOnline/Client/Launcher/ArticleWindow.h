#pragma once

#include "Launcher/HTMLDrawer.h"
#include "Launcher/ImgScrollBar.h"
#include "Launcher/MemDC.h"
#include "Launcher/resource.h"

struct CLIENT_NOTICE;

// Notice panel of the main window (vftable 0x495794, message map 0x4958f0, 0x278 bytes), created
// and owned by CArticleManager: the text of the selected notice, laid out by CHTMLDrawer over
// the background image, with a scroll bar from 10 lines on. Links under the mouse are
// highlighted (timer 100) and open in the browser on a click.
class CArticleWindow : public CDialog
{
public:
    enum { IDD = IDD_ARTICLE_WINDOW };

    // 0x44af30. The destructor (0x44b030, deleting 0x44b170) is the generated one.
    CArticleWindow(CWnd* pParent = NULL);

    // 0x44b5a0: client rectangle, back buffers, scroll bar, background.
    BOOL Init();
    // 0x44b5d0: lays the notice text out and shows it from the first line.
    BOOL ShowNotice(const CLIENT_NOTICE* pNotice);
    // 0x44b100: the main window passes its mouse wheel on: one line per notch.
    BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);

protected:
    // 0x4301a0 (empty, shared with other empty functions)
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x44af00: the scroll bar's notifications redraw the text.
    virtual BOOL OnCommand(WPARAM wParam, LPARAM lParam);                   // 58
    // 0x43e710 (shared with CDownloadWindow)
    virtual BOOL OnInitDialog();                                            // 82

    // 0x44b270
    void CreateBackBuffers();
    // 0x44add0
    void CreateControls();
    // 0x44a8d0
    void CreateScrollBar();
    // 0x44a940: the background image into the back buffer.
    BOOL DrawBackground();
    // 0x44aa90: background and text into the back buffer (when visible).
    void Redraw();
    // 0x44ae00: Redraw, then the text part of the window is invalidated.
    BOOL RedrawText();

    // 0x44aaf0: opens pszUrl with the shell, or else with the .htm handler of the registry.
    HINSTANCE OpenUrl(LPCSTR pszUrl, int nShowCmd);
    // 0x44a830: the default value of hKey\pszSubKey into pszData (MAX_PATH).
    LONG GetRegKey(HKEY hKey, LPCSTR pszSubKey, LPSTR pszData);

    // Message handlers (map order)
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x44aa40
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);                  // 0x44ae70
    afx_msg void OnDestroy();                                               // 0x44a9f0
    afx_msg void OnTimer(UINT_PTR nIDEvent);                                // 0x44ac10
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);      // 0x44ad50
    // 0x4318d0: the map's WM_MOUSEWHEEL handler only passes the message on.
    afx_msg BOOL OnMouseWheelDefault(UINT nFlags, short zDelta, CPoint pt);

    // GetMessageMap 0x44b190, GetThisMessageMap 0x44b0f0
    DECLARE_MESSAGE_MAP()

public:
    CHTMLDrawer     m_HTMLDrawer;       // +74
    CHTMLFont       m_Font;             // +B0  base font of the notices
    CImgScrollBar   m_ScrollBar;        // +D0
    IMAGE_DC        m_back;             // +224 back buffer
    IMAGE_DC        m_bg;               // +238 background image (old bitmap never stored)
    CRect           m_rcClient;         // +24C
    DWORD           m_dw25C;            // +25C never used
    COLORREF        m_crLink;           // +260 hovered links
    bool            m_bLinkUnderline;   // +264
    CString         m_str268;           // +268 not used
    HCURSOR         m_hLinkCursor;      // +26C the hand cursor
    HCURSOR         m_hOldCursor;       // +270
    bool            m_bOverLink;        // +274
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_HTMLDrawer) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_Font) == 0xB0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_ScrollBar) == 0xD0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_back) == 0x224);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_bg) == 0x238);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_rcClient) == 0x24C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_str268) == 0x268);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CArticleWindow, m_bOverLink) == 0x274);
// VC++ 2005 layout: C_ASSERT(sizeof(CArticleWindow) == 0x278);
