#pragma once

#include "Launcher/ArticleManager.h"
#include "Launcher/ClientNet.h"
#include "Launcher/DivisionInfo.h"
#include "Launcher/DlgHoverButton.h"
#include "Launcher/DownloadMgr.h"
#include "BSLib/PoolStl.h"
#include "Launcher/resource.h"

class CConfigWindow;
class CImgStaticWnd;

// Messages of the launcher's own windows to the main dialog (besides the CLIENT_WM_*
// notifications of the network part, Launcher/ClientProcess.h).
enum
{
    LAUNCHER_WM_SHOW_PANEL          = WM_USER + 0x6F,   // 0x46F wParam panel (LAUNCHER_PANEL)
    LAUNCHER_WM_CLOSE_PANEL         = WM_USER + 0x70,   // 0x470 hides the panel, wParam as for
                                                        //       HidePanel; shows the articles
    LAUNCHER_WM_SHOW_ARTICLE        = WM_USER + 0x71,   // 0x471 wParam article 0..3
    LAUNCHER_WM_DIVISION_SELECTED   = WM_USER + 1000,   // 0x7E8 connects unless connecting
};

// Panels of the dialog's right side (one is shown at a time).
enum LAUNCHER_PANEL
{
    PANEL_NONE      = 0,    // never created
    PANEL_ARTICLE   = 1,    // the notices (CArticleManager's window)
    PANEL_CONFIG    = 2,    // CConfigWindow
    PANEL_COUNT     = 3,
};

// The launcher's main window (vftable 0x493754, message map 0x4938b0), a modeless dialog that
// CBSClientApp::InitInstance creates. OnInitDialog checks the mutexes, loads the images and the
// server configuration, kills other launchers and builds the window; the user picks a division
// (unless there is only one), then the dialog connects to a gateway of it through g_pClientNet.
// The network part reports the patch check and the download with the CLIENT_WM_* messages; the
// start button runs sro_client.exe with the dialog's window handle, the content ID, the division
// and the gateway ID on its command line.
class CBSClientDlg : public CDialog
{
public:
    enum { IDD = IDD_SILKROAD_DIALOG };

    // 0x437460. The destructor (0x4376d0, deleting 0x437890) is the generated one.
    CBSClientDlg(CWnd* pParent = NULL);

    // 0x4317e0, PreTranslateDialogMessage (shared with CAgreement): swallows the Escape key.
    virtual BOOL PreTranslateMessage(MSG* pMsg);                            // 64

protected:
    // 0x432290
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x437c40
    virtual BOOL OnInitDialog();                                            // 82
    // 0x40e820 (the shared empty function): Enter and Escape do not end the dialog.
    virtual void OnOK();                                                    // 84
    virtual void OnCancel();                                                // 85

    // Set-up (OnInitDialog)
    // 0x434080: client path = launcher directory; reads the Division value of the launcher's
    // registry key into g_byDivision (0xFF without it). False when the key cannot be opened
    // or created.
    bool InitClientPath();
    // 0x4378c0: DIVISIONINFO.TXT, SV.T (version) and GATEPORT.TXT; false after a message box.
    bool LoadServerConfig();
    // 0x436f60: the divisions and the text table of the content ID.
    bool LoadDivisionInfo();
    // 0x435a80: memory DCs of the back buffer, the background and the patch image.
    void CreateBackBuffers();
    // 0x433940: background, version text and (while downloading) the patch image into the back
    // buffer.
    void DrawBackground();
    // 0x432a00
    void CreateChildWindows();
    // 0x4323f0: the hidden configuration panel.
    void CreateConfigWindow();
    // 0x432520: articles, division window, Korean tool bar and the image buttons.
    void CreateControls();
    // 0x431730
    void LoadButtonImages();
    // 0x432870: Korean service: the review image for 3 seconds.
    void ShowReviewWindow();

    // Panels
    // 0x432a10
    void ShowPanel(BYTE byPanel);
    // 0x4324d0: hides the current panel (the article too when byNext is PANEL_ARTICLE).
    void HidePanel(BYTE byNext);

    // Network
    // 0x436130: gateways of g_byDivision in random order into m_mapGateways.
    void BuildGatewayMap();
    // 0x436aa0: CClientNet::Start with the gateways; the gateway ID on success.
    BYTE ConnectGateway(DWORD* pdwUnused);
    // 0x436df0: false (after a message box, the division window shown again) on failure.
    bool Connect();
    // 0x432320
    void ShowDivisionWindow();
    // 0x4356c0: DirectX 9.0b or newer, then the start button; otherwise the DirectX page.
    void CheckDirectX();

    // Shutdown
    // 0x435580: destroys the child windows, runs the replacer after a download, posts WM_QUIT
    // and frees the DCs, the launcher mutex and the divisions.
    void ReleaseAll();
    // 0x4332e0: Replacer.exe of the client directory replaces the downloaded files.
    void RunReplacer();
    // 0x4316a0 / 0x4316b0 (hMutex is not used)
    void SetLauncherMutex(HANDLE hMutex);
    void CloseLauncherMutex(HANDLE hMutex);
    // 0x4316e0
    void DestroyConfigWindow();

    // Message handlers (map order)
    afx_msg HCURSOR OnQueryDragIcon();                                      // 0x4315b0
    afx_msg void OnBnClickedExit();                                         // 0x435a10
    afx_msg void OnBnClickedHomepage();                                     // 0x432e00
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x433be0
    afx_msg void OnBnClickedStart();                                        // 0x433130
    afx_msg void OnDestroy();                                               // 0x435a50
    afx_msg LRESULT OnNcHitTest(CPoint point);                              // 0x4317d0
    afx_msg void OnClose();                                                 // 0x432390
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);        // 0x4323b0
    afx_msg void OnBnClickedOption();                                       // 0x432bb0
    afx_msg void OnBnClickedGuide();                                        // 0x432f70
    afx_msg void OnBnClickedMovie();                                        // 0x433050
    afx_msg void OnBnClickedDivision();                                     // 0x432360
    afx_msg LRESULT OnShowPanel(WPARAM wParam, LPARAM lParam);              // 0x432b50
    afx_msg LRESULT OnClosePanel(WPARAM wParam, LPARAM lParam);             // 0x432b60
    afx_msg LRESULT OnShowArticle(WPARAM wParam, LPARAM lParam);            // 0x432b80
    afx_msg LRESULT OnUnhandledMsg(WPARAM wParam, LPARAM lParam);           // 0x431650
    afx_msg LRESULT OnPatchResult(WPARAM wParam, LPARAM lParam);            // 0x436340
    afx_msg LRESULT OnNotices(WPARAM wParam, LPARAM lParam);                // 0x432af0
    afx_msg LRESULT OnDownloadStart(WPARAM wParam, LPARAM lParam);          // 0x432330
    afx_msg LRESULT OnFileReceived(WPARAM wParam, LPARAM lParam);           // 0x431660
    afx_msg LRESULT OnDownloadProgress(WPARAM wParam, LPARAM lParam);       // 0x431680
    afx_msg LRESULT OnDownloadDone(WPARAM wParam, LPARAM lParam);           // 0x4366a0
    afx_msg LRESULT OnDownloadError(WPARAM wParam, LPARAM lParam);          // 0x435940
    afx_msg LRESULT OnDownloadCanceled(WPARAM wParam, LPARAM lParam);       // 0x435920
    afx_msg LRESULT OnDivisionSelected(WPARAM wParam, LPARAM lParam);       // 0x437430
    afx_msg void OnTimer(UINT_PTR nIDEvent);                                // 0x432bf0

    // GetMessageMap 0x437c30, GetThisMessageMap 0x4378b0
    DECLARE_MESSAGE_MAP()

public:
    CDlgHoverButton     m_btnMovie;             // +74   IDC_BTN_MOVIE
    CDlgHoverButton     m_btnGuide;             // +124  IDC_BTN_GUIDE
    CDlgHoverButton     m_btnStart;             // +1D4  IDC_BTN_START
    CDlgHoverButton     m_btnOption;            // +284  IDC_BTN_OPTION
    CDlgHoverButton     m_btnHomepage;          // +334  IDC_BTN_HOMEPAGE
    CDlgHoverButton     m_btnExit;              // +3E4  IDC_BTN_EXIT
    HICON               m_hIcon;                // +494
    CRect               m_rcClient;             // +498
    CDC                 m_dcBack;               // +4A8  back buffer
    CBitmap*            m_pOldBitmapBack;       // +4B8
    CDC                 m_dcBg;                 // +4BC  background image
    CBitmap*            m_pOldBitmapBg;         // +4CC
    CDC                 m_dcPatch;              // +4D0  \Launcher\patch.dat
    CBitmap*            m_pOldBitmapPatch;      // +4E0  not initialised
    BYTE                m_byCurPanel;           // +4E4  LAUNCHER_PANEL
    CWnd*               m_apPanels[PANEL_COUNT];// +4E8
    CConfigWindow*      m_pConfigWindow;        // +4F4
    CDownloadMgr        m_DownloadMgr;          // +4F8
    CArticleManager     m_ArticleMgr;           // +52C
    BOOL                m_bRunReplacer;         // +54C  set when the download is done
    DWORD               m_dwNewVersion;         // +550  of the download, for Replacer.exe
    CString             m_strClientPath;        // +554  launcher directory
    CString             m_str558;               // +558  not used
    GatewayAddrMap      m_mapGateways;          // +55C
    BYTE                m_byGatewayID;          // +568  of the connected gateway, 0xFF before
    WORD                m_wGatewayPort;         // +56A  GATEPORT.TXT
    DWORD               m_dwVersion;            // +56C  SV.T
    BYTE                m_byState;              // +570  0, 1 patch check, 2 downloading
    DivisionVector      m_vecDivisions;         // +574
    DWORD               m_dw584;                // +584  not used
    BOOL                m_bReviewShown;         // +588
    CImgStaticWnd*      m_pReviewWnd;           // +58C
    HANDLE              m_hLauncherMutex;       // +590  "Silkroad Online Launcher"
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_btnMovie) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_hIcon) == 0x494);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_dcBack) == 0x4A8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_dcPatch) == 0x4D0);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_byCurPanel) == 0x4E4);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_DownloadMgr) == 0x4F8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_ArticleMgr) == 0x52C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_strClientPath) == 0x554);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_mapGateways) == 0x55C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_byGatewayID) == 0x568);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_dwVersion) == 0x56C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_vecDivisions) == 0x574);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBSClientDlg, m_bReviewShown) == 0x588);
// VC++ 2005 layout: C_ASSERT(sizeof(CBSClientDlg) == 0x594);

// 0x4b8f64: content ID, the first byte of DIVISIONINFO.TXT (1 TestIn, 6 TestExt).
extern BYTE g_byContentID;
// 0x4b8f66: background set (0 bg_4 / homepage_4, 1 bg_5 / homepage_5), chosen at random by
// the dialog's constructor.
extern BYTE g_byBackgroundType;

// 0x433ff0: "SOFTWARE\Joymax\" + g_strServiceName (HKEY_LOCAL_MACHINE).
LString GetJoymaxRegistryKey();
