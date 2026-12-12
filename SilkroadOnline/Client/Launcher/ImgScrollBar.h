#pragma once

// Vertical image scroll bar of the article and division windows (vftable 0x49504c, message map
// 0x494f7c, 0x154 bytes): up arrow, thumb, down arrow and track are launcher images, the arrows
// with three states side by side (normal, hover, pressed). Every position change is posted to
// the parent as WM_COMMAND with the bar's control ID; the parent reads GetPos.
class CImgScrollBar : public CWnd
{
public:
    // Images of the bar.
    enum
    {
        PART_UP     = 0,
        PART_THUMB  = 1,
        PART_DOWN   = 2,
        PART_BACK   = 3,
        PART_COUNT  = 4,
    };

    // Timers: repeated scrolling while a button is held, and the hover check.
    enum
    {
        TIMER_LINE_UP   = 1,
        TIMER_LINE_DOWN = 2,
        TIMER_PAGE_UP   = 3,
        TIMER_PAGE_DOWN = 4,
        TIMER_HOVER     = 5,
    };

    // 0x442250. The destructor (0x442300, deleting 0x4426f0) is the generated one.
    CImgScrollBar();

    // 0x442390: loads the four images and creates the bar at (x, y) with the track image's
    // size. Range 0, line step 1, page step 10.
    BOOL CreateBar(CWnd* pParent, UINT nID, int x, int y, const char* pszUp,
                   const char* pszThumb, const char* pszDown, const char* pszBack);
    // 0x4417c0
    BOOL SetRange(int nRange, int nLineStep, int nPageStep);
    // 0x4417b0
    int GetPos() const;
    // 0x442200: ScrollBy when the bar is visible (the owners' mouse wheel).
    void Scroll(int nDelta);

    // 0x4417f0: swallows the Escape key.
    virtual BOOL PreTranslateMessage(MSG* pMsg);                            // 64

protected:
    // 0x441700: arrow and thumb rectangles and the thumb's track from the image sizes.
    BOOL UpdateRects();
    // 0x441820: the bar into the back buffer, then the back buffer into pDC.
    BOOL Draw(CDC* pDC);
    // 0x441b00: moves the position by nDelta, places the thumb and notifies the parent.
    void ScrollBy(int nDelta);
    // 0x441c20: the position from a dragged thumb.
    void SyncPosToThumb();
    // Posts WM_COMMAND with the control ID to the parent and invalidates the bar (inlined).
    void NotifyParent();
    // GetDC, Draw, ReleaseDC (inlined).
    void Redraw();

    // Message handlers (map order)
    afx_msg void OnPaint();                                                 // 0x441e30
    afx_msg void OnDestroy();                                               // 0x441960
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);                  // 0x441eb0
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);                    // 0x4419b0
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);                    // 0x442060
    afx_msg void OnSetFocus(CWnd* pOldWnd);                                 // 0x441790
    afx_msg void OnTimer(UINT_PTR nIDEvent);                                // 0x441ce0

    // GetMessageMap 0x442240, GetThisMessageMap 0x442230
    DECLARE_MESSAGE_MAP()

public:
    CBitmap     m_aBitmaps[PART_COUNT];     // +54
    CDC         m_aDCs[PART_COUNT];         // +74
    CRect       m_rcUp;                     // +B4
    CRect       m_rcThumb;                  // +C4
    CRect       m_rcDown;                   // +D4
    CRect       m_rcE4;                     // +E4  not used
    BYTE        m_byUpState;                // +F4  0 normal, 1 hover, 2 pressed
    BYTE        m_byThumbState;             // +F5  2 while dragged
    BYTE        m_byDownState;              // +F6
    int         m_anWidth[PART_COUNT];      // +F8  arrows: a third of the image
    int         m_anHeight[PART_COUNT];     // +108
    CDC         m_dcBack;                   // +118
    int         m_nRange;                   // +128
    int         m_nPos;                     // +12C
    int         m_nThumbMin;                // +130 highest thumb top
    int         m_nThumbMax;                // +134 lowest thumb top
    CPoint      m_ptDrag;                   // +138
    CPoint      m_ptPage;                   // +140 where the track was clicked
    int         m_nLineStep;                // +148
    int         m_nPageStep;                // +14C
    CWnd*       m_pOldFocus;                // +150
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_aBitmaps) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_aDCs) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_rcUp) == 0xB4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_byUpState) == 0xF4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_anWidth) == 0xF8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_dcBack) == 0x118);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_nRange) == 0x128);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_ptDrag) == 0x138);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CImgScrollBar, m_pOldFocus) == 0x150);
// VC++ 2005 layout: C_ASSERT(sizeof(CImgScrollBar) == 0x154);
