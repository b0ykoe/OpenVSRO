#pragma once

// Owner drawn image button of the launcher's dialogs (vftable 0x494a9c, message map 0x4949fc,
// 0xB0 bytes): the image holds the states side by side (normal, then hover and pressed when
// the flags ask for them). The dialogs subclass the button with DDX_Control and then call
// LoadButtonImage.
class CDlgHoverButton : public CButton
{
public:
    enum
    {
        IMAGE_HOVER     = 0x01,     // the image has a hover state
        IMAGE_PRESSED   = 0x02,     // the image has a pressed state
        DRAW_TEXT       = 0x04,     // m_strText is drawn over the image
    };

    // 0x440c60. The destructor (0x440ce0, deleting 0x440d80) is the generated one.
    CDlgHoverButton();

    // 0x4408d0: loads pszImage and computes the source position of each state. With nRows the
    // image holds nRows rows of states and nRow picks one (the launcher always passes 0, 0).
    void LoadButtonImage(const char* pszImage, int nRow, UINT nRows, BYTE byFlags);

protected:
    // 0x440810: the hand cursor.
    virtual void PreSubclassWindow();                                       // 20
    // 0x440a60
    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);              // 78

    // Message handlers (map order)
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);                    // 0x4428f0
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x4409b0
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);      // 0x4407f0
    afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);             // 0x440a00
    afx_msg LRESULT OnMouseHover(WPARAM wParam, LPARAM lParam);             // 0x440a20

    // GetMessageMap 0x440a50, GetThisMessageMap 0x440a40
    DECLARE_MESSAGE_MAP()

public:
    // Source position of a state in the image.
    struct STATE_POS
    {
        WORD    x;
        WORD    y;
    };

    BYTE        m_byFlags;          // +54  IMAGE_* / DRAW_TEXT
    BOOL        m_bHover;           // +58
    BOOL        m_bTracking;        // +5C  TrackMouseEvent is active
    CRect       m_rcClient;         // +60
    CBitmap     m_bmpImage;         // +70
    BITMAP      m_bm;               // +78
    CBitmap     m_bmp90;            // +90  not used
    HCURSOR     m_hCursor;          // +98  not initialised
    WORD        m_wWidth;           // +9C  width of one state
    WORD        m_wHeight;          // +9E
    CString     m_strText;          // +A0  never set by the launcher
    STATE_POS   m_posNormal;        // +A4
    STATE_POS   m_posHover;         // +A8
    STATE_POS   m_posPressed;       // +AC
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_byFlags) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_rcClient) == 0x60);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_bmpImage) == 0x70);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_bm) == 0x78);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_hCursor) == 0x98);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_strText) == 0xA0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgHoverButton, m_posPressed) == 0xAC);
// VC++ 2005 layout: C_ASSERT(sizeof(CDlgHoverButton) == 0xB0);
