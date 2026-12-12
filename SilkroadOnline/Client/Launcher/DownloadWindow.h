#pragma once

#include "Launcher/resource.h"

class CProgress;
struct CLIENTNET_SHARED;

// Progress window of the patch download (vftable 0x49439c, message map 0x4944f8, 0xB4 bytes),
// created by CDownloadMgr::Start over the main window: a gauge for the whole download and one
// for the current file with its path. Both gauges stay hidden until ShowProgress.
class CDownloadWindow : public CDialog
{
public:
    enum { IDD = IDD_DOWNLOAD_WINDOW };

    // 0x43e7a0. The destructor (0x43e830, deleting 0x43e8a0) is the generated one.
    CDownloadWindow(CWnd* pParent = NULL);

    // 0x43ed60: gauges and back buffers, then the background into the back buffer.
    BOOL Init();
    // 0x43ea60: shows the window and the gauges (only when both exist).
    void ShowProgress();
    // 0x43eda0
    BOOL UpdateProgress(const CLIENTNET_SHARED* pShared);

protected:
    // 0x4301a0 (empty, shared with other empty functions)
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x43e710
    virtual BOOL OnInitDialog();                                            // 82

    // 0x43e8c0 (pParent is not used)
    void CreateProgress(CWnd* pParent);
    // 0x43e720
    void ReleaseProgress();
    // 0x43ec00
    void CreateBackBuffers();
    // 0x43eac0
    BOOL DrawBackground();

    // Message handlers (map order)
    afx_msg void OnClose();                                                 // 0x43eb50
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x43eb00

    // GetMessageMap 0x43ebc0, GetThisMessageMap 0x43ebb0
    DECLARE_MESSAGE_MAP()

public:
    CRect       m_rcClient;         // +74
    CDC         m_dcBack;           // +84  back buffer
    CBitmap*    m_pOldBitmapBack;   // +94
    CDC         m_dcBg;             // +98  bitmap_g.dat
    CBitmap*    m_pOldBitmapBg;     // +A8
    CProgress*  m_pTotalProgress;   // +AC  ID 145
    CProgress*  m_pFileProgress;    // +B0  ID 146, with the file path
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDownloadWindow, m_rcClient) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDownloadWindow, m_dcBack) == 0x84);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDownloadWindow, m_dcBg) == 0x98);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDownloadWindow, m_pTotalProgress) == 0xAC);
// VC++ 2005 layout: C_ASSERT(sizeof(CDownloadWindow) == 0xB4);
