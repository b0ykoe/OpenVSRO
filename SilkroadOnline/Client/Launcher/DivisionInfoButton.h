#pragma once

// Entry of the division window the button shows (Launcher/DivisionStatus.h).
struct DIVISION_STATUS;

// Messages between the division window and its buttons.
enum
{
    // To the window, wParam the button's index: the button was clicked. To a button: it is
    // the selected one.
    DIVISION_WM_SELECT      = WM_USER + 100,    // 0x464
    // To a button: it is no longer selected.
    DIVISION_WM_DESELECT    = WM_USER + 200,    // 0x4C8
    // To a button: redraw.
    DIVISION_WM_REDRAW      = WM_USER + 300,    // 0x52C
};

// Owner drawn entry of the division window (vftable 0x494754, message map 0x494890, 0xBC
// bytes): the background is the row byIndex of bg_division_<n>.dat; DrawItem adds the
// division's text and the selection / hover image.
class CDivisionInfoButton : public CButton
{
public:
    // 0x43ffd0. The destructor (0x43ff30, deleting 0x440060) is the generated one.
    CDivisionInfoButton(BYTE byIndex, DIVISION_STATUS* pStatus);

    // 0x440430
    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);              // 78

protected:
    // 0x4401d0: memory DCs (back buffer, background, selection image) and the font.
    void CreateBackBuffers();
    // 0x4400c0: the button's row of the background into the back buffer.
    BOOL DrawBackground();

    // Message handlers (map order)
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x440160
    afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);             // 0x43ffb0
    afx_msg LRESULT OnMouseHover(WPARAM wParam, LPARAM lParam);             // 0x43ffc0
    afx_msg void OnBnClicked();                                             // 0x440130
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);                    // 0x4403e0
    afx_msg void OnClose();                                                 // 0x4401b0
    afx_msg LRESULT OnSelect(WPARAM wParam, LPARAM lParam);                 // 0x452b00
    afx_msg LRESULT OnDeselect(WPARAM wParam, LPARAM lParam);               // 0x440080
    afx_msg LRESULT OnRedraw(WPARAM wParam, LPARAM lParam);                 // 0x4400a0

    // GetMessageMap 0x440420, GetThisMessageMap 0x440410
    DECLARE_MESSAGE_MAP()

public:
    BYTE                m_byIndex;              // +54
    DIVISION_STATUS*    m_pStatus;              // +58
    CRect               m_rcClient;             // +5C
    BOOL                m_bSelected;            // +6C
    BOOL                m_bHover;               // +70
    BOOL                m_bTracking;            // +74  TrackMouseEvent is active
    CDC                 m_dcBack;               // +78
    CBitmap*            m_pOldBitmapBack;       // +88
    CDC                 m_dcBg;                 // +8C  bg_division_<n>.dat
    DWORD               m_dw9C;                 // +9C  not used
    CDC                 m_dcSelect;             // +A0  division_select.dat
    CBitmap*            m_pOldBitmapSelect;     // +B0
    HFONT               m_hFont;                // +B4
    HGDIOBJ             m_hOldFont;             // +B8
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_byIndex) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_rcClient) == 0x5C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_dcBack) == 0x78);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_dcBg) == 0x8C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_dcSelect) == 0xA0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionInfoButton, m_hFont) == 0xB4);
// VC++ 2005 layout: C_ASSERT(sizeof(CDivisionInfoButton) == 0xBC);
