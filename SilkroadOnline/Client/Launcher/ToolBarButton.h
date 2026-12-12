#pragma once

// Owner drawn text button of the Korean tool bar (vftable 0x4968cc, message map 0x496a10, 0xAC
// bytes), created by CToolBarManager: row byIndex of the tool bar background image with the
// button's text right aligned, underlined under the mouse. A click goes to
// CToolBarManager::OnButtonClicked.
class CToolBarButton : public CButton
{
public:
    // 0x452880. The destructor (0x4527f0, deleting 0x452900) is the generated one.
    explicit CToolBarButton(BYTE byIndex);

    // 0x452920: the hand cursor.
    virtual void PreSubclassWindow();                                       // 20
    // 0x452db0
    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);              // 78

protected:
    // 0x452b40: memory DCs (back buffer, background) and the two fonts.
    void CreateBackBuffers();
    // 0x4529e0: the button's row of the background into the back buffer.
    BOOL DrawBackground();

    // Message handlers (map order)
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x452a90
    afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);             // 0x452ae0
    afx_msg LRESULT OnMouseHover(WPARAM wParam, LPARAM lParam);             // 0x452b00
    afx_msg void OnBnClicked();                                             // 0x452a70
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);                    // 0x452d80
    afx_msg void OnClose();                                                 // 0x452b20
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);      // 0x452860

    // GetMessageMap 0x452f50, GetThisMessageMap 0x452f40
    DECLARE_MESSAGE_MAP()

public:
    BYTE        m_byIndex;              // +54  row of the background and text
    CRect       m_rcClient;             // +58
    DWORD       m_dw68;                 // +68  not used
    BOOL        m_bHover;               // +6C
    BOOL        m_bTracking;            // +70  TrackMouseEvent is active
    HCURSOR     m_hCursor;              // +74
    CDC         m_dcBack;               // +78
    CBitmap*    m_pOldBitmapBack;       // +88
    CDC         m_dcBg;                 // +8C  Launcher_Europe\bg_4.dat / bg_5.dat
    DWORD       m_dw9C;                 // +9C  not used
    HFONT       m_hFont;                // +A0
    HFONT       m_hFontHover;           // +A4  underlined
    HGDIOBJ     m_hOldFont;             // +A8
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CToolBarButton, m_byIndex) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CToolBarButton, m_bHover) == 0x6C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CToolBarButton, m_dcBack) == 0x78);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CToolBarButton, m_dcBg) == 0x8C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CToolBarButton, m_hFont) == 0xA0);
// VC++ 2005 layout: C_ASSERT(sizeof(CToolBarButton) == 0xAC);
