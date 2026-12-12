#pragma once

#include <winsock2.h>

#include "BSNet/UdpPing.h"
#include "Launcher/DivisionInfo.h"
#include "Launcher/DivisionStatus.h"
#include "Launcher/ImgScrollBar.h"
#include "BSLib/PoolStl.h"
#include "Launcher/resource.h"

class CDivisionInfoButton;

// Round-trip times of the division window's CUdpPingClient: wParam's low word is the division's
// index, its high word non-zero when the gateway did not answer; lParam the time in ms.
enum { DIVISION_WM_PING = WM_USER + 2000 };    // 0xBD0

typedef LVector<DIVISION_STATUS>::Type DivisionStatusVector;
typedef LVector<CDivisionInfoButton*>::Type DivisionButtonVector;

// The division list (vftable 0x49664c, message map 0x4967b0, 0x258 bytes), created and owned by
// CDivisionManager: one CDivisionInfoButton per division with its name, ping and recommendation.
// Every 10 seconds one random gateway of each division is pinged over UDP. A click selects the
// division and lets the main window connect.
class CDivisionWindow : public CDialog
{
public:
    enum { IDD = IDD_DIVISION_WINDOW };

    // 0x451aa0. The destructor (0x451b70, deleting 0x451df0) is the generated one.
    CDivisionWindow(CWnd* pParent = NULL);

    // 0x452450: one entry per division of pDivisions ("N/A" ping), the ping targets, back
    // buffers, buttons and the titles.
    void SetDivisions(DivisionVector* pDivisions);
    // 0x451000: titles into the back buffer, then the window is invalidated.
    BOOL Redraw();
    // 0x450400: stops the ping timer.
    BOOL KillPingTimer();

protected:
    // 0x4505e0: back buffer and background (bg_division_<n>.dat).
    void CreateBackBuffers();
    // 0x4507c0: background and the titles into the back buffer.
    void DrawBackBuffer();
    // 0x451f10: the buttons below each other from element 11 of launcher\refresources.txt.
    void CreateButtons();
    // 0x450330: the (hidden) scroll bar at element 10.
    BOOL CreateScrollBar();
    // 0x450500: strHost is a dotted address or resolves. A free function in the original.
    static bool IsValidHost(LString strHost);

    // Message handlers (map order)
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x450410
    afx_msg void OnClose();                                                 // 0x450460
    afx_msg void OnTimer(UINT_PTR nIDEvent);                                // 0x4503d0
    afx_msg void OnDestroy();                                               // 0x451e10
    afx_msg LRESULT OnSelect(WPARAM wParam, LPARAM lParam);                 // 0x451860
    afx_msg LRESULT OnPing(WPARAM wParam, LPARAM lParam);                   // 0x451910

    // GetMessageMap 0x452360, GetThisMessageMap 0x451f00
    DECLARE_MESSAGE_MAP()

public:
    CDC                     m_dcBack;               // +74
    CBitmap*                m_pOldBitmapBack;       // +84
    CDC                     m_dcBg;                 // +88  bg_division_<n>.dat
    DWORD                   m_dw98;                 // +98  set to 0, not used
    CRect                   m_rcClient;             // +9C
    CImgScrollBar           m_ScrollBar;            // +AC  never shown
    DivisionStatusVector    m_vecStatus;            // +200 one per division
    DivisionButtonVector    m_vecButtons;           // +210
    CUdpPingClient          m_UdpPing;              // +220
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_dcBack) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_dcBg) == 0x88);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_rcClient) == 0x9C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_ScrollBar) == 0xAC);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_vecStatus) == 0x200);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_vecButtons) == 0x210);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDivisionWindow, m_UdpPing) == 0x220);
// VC++ 2005 layout: C_ASSERT(sizeof(CDivisionWindow) == 0x258);
