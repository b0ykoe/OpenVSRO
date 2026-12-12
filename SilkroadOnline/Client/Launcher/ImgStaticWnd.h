#pragma once

#include "Launcher/MemDC.h"

// Messages to a CImgStaticWnd.
enum
{
    // wParam the state: 2 draws the selected image with the bold font and white text.
    IMGSTATIC_WM_SETSTATE   = WM_USER + 100,    // 0x464
};

// Clickable image static of the main window (the article tabs and the review picture; vftable
// 0x495184, message map 0x495400, 0xD8 bytes). Without m_bImageOnly it draws its window text
// over the part of the normal image under it (the parent's background), over the hover image
// while the mouse is on it, or over the selected image in state 2. A click sends
// LAUNCHER_WM_SHOW_ARTICLE with m_byID to the parent.
class CImgStaticWnd : public CStatic
{
public:
    // 0x442810. The destructor (0x442710, deleting 0x4428d0) is the generated one.
    CImgStaticWnd();

    // 0x4432f0: keeps byID and loads the images (TRUE when all three are loaded).
    BOOL SetImages(BYTE byID, BYTE byD1, const char* pszNormal, const char* pszHover,
                   const char* pszSelected);
    // 0x442c00: the WM_CLOSE handler's clean-up, called directly by the main window.
    void ReleaseImages();

protected:
    // 0x442980: SS_NOTIFY and the hand cursor.
    virtual void PreSubclassWindow();                                       // 20
    // 0x4427e0
    virtual BOOL OnNotify(WPARAM wParam, LPARAM lParam, LRESULT* pResult);  // 59
    // 0x4427a0
    virtual BOOL PreTranslateMessage(MSG* pMsg);                            // 64

    // 0x442af0: client rectangle and its position in the parent.
    BOOL CalcRects();
    // 0x442f40: back buffer, the three images and the fonts.
    BOOL LoadImages(const char* pszNormal, const char* pszHover, const char* pszSelected);

    // Message handlers (map order)
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);                    // 0x4428f0
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x442900
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);      // 0x4427b0
    afx_msg void OnStnClicked();                                            // 0x442a90
    afx_msg void OnPaint();                                                 // 0x442c10
    afx_msg HBRUSH CtlColor(CDC* pDC, UINT nCtlColor);                      // 0x4427d0
    afx_msg void OnClose();                                                 // 0x442bb0
    afx_msg LRESULT OnSetState(WPARAM wParam, LPARAM lParam);               // 0x442ad0

    // GetMessageMap 0x442f30, GetThisMessageMap 0x442f20
    DECLARE_MESSAGE_MAP()

public:
    IMAGE_DC    m_back;             // +54
    IMAGE_DC    m_normal;           // +68
    IMAGE_DC    m_selected;         // +7C
    IMAGE_DC    m_hover;            // +90
    HCURSOR     m_hCursor;          // +A4
    CRect       m_rcClient;         // +A8
    CRect       m_rcInParent;       // +B8
    HFONT       m_hFontBold;        // +C8  state 2
    HFONT       m_hFontNormal;      // +CC
    BYTE        m_byID;             // +D0  wParam of LAUNCHER_WM_SHOW_ARTICLE
    BYTE        m_byD1;             // +D1  not used
    BYTE        m_byState;          // +D2  IMGSTATIC_WM_SETSTATE
    BYTE        m_bHover;           // +D3  the mouse is captured over the window
    DWORD       m_bImageOnly;       // +D4  draw the normal image only (the review picture)
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_back) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_hover) == 0x90);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_hCursor) == 0xA4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_rcInParent) == 0xB8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_byID) == 0xD0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgStaticWnd, m_bImageOnly) == 0xD4);
// VC++ 2005 layout: C_ASSERT(sizeof(CImgStaticWnd) == 0xD8);
