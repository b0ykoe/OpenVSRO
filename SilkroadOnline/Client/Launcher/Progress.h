#pragma once

#include "Launcher/MemDC.h"

// Gauge of the download window (vftable 0x4954e4, message map 0x495628, 0xB8 bytes): a
// background (a resource bitmap or black), the gauge image drawn up to the position and, centred
// in white, the text set by SetText or else the percentage. The owner creates it with
// CWnd::Create, then calls InitBuffer and SetGaugeImage.
class CProgress : public CWnd
{
public:
    // 0x4433f0. The destructor (0x4434a0, deleting 0x443540) is the generated one.
    CProgress();

    // 0x443560: background of the resource bitmap nBitmapID, black when 0.
    void InitBuffer(UINT nBitmapID);
    // 0x4436b0
    void SetGaugeImage(const char* pszImage);
    // 0x443790: draws the gauge at nPos of m_nRange.
    BOOL SetPos(UINT nPos);
    // 0x443b90: the range and the text (NULL: the percentage), position 0.
    BOOL SetText(UINT nRange, const char* pszText);
    // 0x43ebd0
    LPSTR GetText()
    {
        return m_strText.GetBuffer(0);
    }

protected:
    // 0x443360: the background into the back buffer.
    BOOL DrawBackground();

    // Message handlers (map order)
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);                    // 0x4439a0
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x443320
    afx_msg void OnDestroy();                                               // 0x4433b0

    // GetMessageMap 0x443c10, GetThisMessageMap 0x443c00
    DECLARE_MESSAGE_MAP()

public:
    CRect       m_rcClient;         // +54
    IMAGE_DC    m_back;             // +64
    IMAGE_DC    m_bg;               // +78
    IMAGE_DC    m_gauge;            // +8C
    UINT        m_nRange;           // +A0
    DWORD       m_dwA4;             // +A4  only cleared
    DWORD       m_dwA8;             // +A8  only cleared
    CString     m_strText;          // +AC
    HGDIOBJ     m_hOldFont;         // +B0
    HFONT       m_hFont;            // +B4
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CProgress, m_rcClient) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CProgress, m_back) == 0x64);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CProgress, m_gauge) == 0x8C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CProgress, m_nRange) == 0xA0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CProgress, m_strText) == 0xAC);
// VC++ 2005 layout: C_ASSERT(sizeof(CProgress) == 0xB8);
