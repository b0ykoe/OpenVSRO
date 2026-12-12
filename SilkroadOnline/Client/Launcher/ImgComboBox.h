#pragma once

// Owner painted drop-down list of the configuration window (vftable 0x494e34, message map
// 0x494d24, 0x104 bytes): the item area is a stretched box image, the button an image with the
// states normal, dropped and hover stacked vertically, and the selected text is drawn centred
// in white.
class CImgComboBox : public CComboBox
{
public:
    // Button state.
    enum
    {
        STATE_NORMAL    = 0,
        STATE_HOVER     = 1,
        STATE_DROPPED   = 2,
    };

    // Image of a button state (0x18 bytes; constructor 0x440e30, destructor 0x440da0).
    struct STATE_IMAGE
    {
        int     cx;                 // +0   not initialised
        int     cy;                 // +4
        CDC     dc;                 // +8
    };

    // 0x441310
    CImgComboBox();
    // 0x4413d0 (deleting 0x4416e0)
    virtual ~CImgComboBox();

    // 0x440db0: keeps nID.
    virtual BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);  // 77

    // 0x441470: the item and button rectangles from the combo box, the box image pszBox and
    // the button image pszButton (three states stacked), and the list's background brush.
    BOOL LoadImages(const char* pszBox, const char* pszButton);
    // 0x440f50: WM_SETFONT and the font of the selected text.
    void SetItemFont(CFont* pFont);
    // 0x440dc0: moves the item area's right and bottom edges (the button follows the item's
    // top and bottom).
    void OffsetItemRect(int dx, int dy);
    // 0x440df0: moves the selected text inside the item area.
    void OffsetListRect(int dx, int dy);

protected:
    // Message handlers (map order)
    afx_msg void OnPaint();                                                 // 0x440fe0
    afx_msg LRESULT OnMouseHover(WPARAM wParam, LPARAM lParam);             // 0x440e40
    afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);             // 0x440e70
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x440ea0
    afx_msg void OnCbnKillfocus();                                          // 0x440ef0
    afx_msg void OnCbnDropdown();                                           // 0x440f10
    // 0x440f40, both (identical code folded into one function).
    afx_msg void OnCbnCloseup();
    afx_msg void OnCbnSelchange();
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);         // 0x440f80

    // GetMessageMap 0x4412f0, GetThisMessageMap 0x4412e0
    DECLARE_MESSAGE_MAP()

public:
    UINT            m_nID;              // +54  from Create
    BOOL            m_bSingleImage;     // +58  set by LoadImages: one image, three states
    CRect           m_rcItem;           // +5C
    int             m_nBoxWidth;        // +6C
    int             m_nBoxHeight;       // +70
    CDC             m_dcBox;            // +74
    CRect           m_rcButton;         // +84
    STATE_IMAGE     m_aStates[3];       // +94  only [0] is loaded
    STATE_IMAGE*    m_pState;           // +DC
    BYTE            m_byState;          // +E0  STATE_*
    BOOL            m_bTracking;        // +E4  TrackMouseEvent is active
    CFont*          m_pItemFont;        // +E8
    int             m_nTextOffsetX;     // +EC
    int             m_nTextOffsetY;     // +F0
    CBrush          m_brBack;           // +F4  background of the list
    COLORREF        m_crBack;           // +FC
    COLORREF        m_crText;           // +100
};

C_ASSERT(sizeof(CImgComboBox::STATE_IMAGE) == 0x18);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_nID) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_rcItem) == 0x5C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_dcBox) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_rcButton) == 0x84);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_aStates) == 0x94);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_pState) == 0xDC);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_pItemFont) == 0xE8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgComboBox, m_brBack) == 0xF4);
// VC++ 2005 layout: C_ASSERT(sizeof(CImgComboBox) == 0x104);
