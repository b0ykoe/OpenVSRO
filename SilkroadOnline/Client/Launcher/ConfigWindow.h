#pragma once

#include "Launcher/DlgHoverButton.h"
#include "BSLib/PoolStl.h"
#include "Launcher/resource.h"

class CBitmapCheckButton;
class CImgComboBox;

// A screen resolution the configuration window offers.
struct CONFIG_RESOLUTION
{
    int nWidth;
    int nHeight;
};

C_ASSERT(sizeof(CONFIG_RESOLUTION) == 8);

typedef LVector<CONFIG_RESOLUTION>::Type ConfigResolutionVector;

// 0x4b8f74: filled by the first CConfigWindow constructor.
extern ConfigResolutionVector g_vecResolutions;

// The configuration panel of the main window (vftable 0x493fd4, message map 0x493f50, 0x1D0
// bytes): resolution, two graphic quality settings, brightness, sound on / off, the display
// mode buttons and (Global service) the client language. The settings are kept in
// <launcher dir>\silkcfg.dat, which the client reads; the OK button saves them and closes the
// panel (LAUNCHER_WM_CLOSE_PANEL to the main window). The dialog is created hidden by
// CBSClientDlg::CreateConfigWindow; Refresh loads the file again each time the panel is shown.
class CConfigWindow : public CDialog
{
public:
    enum { IDD = IDD_CONFIG_WINDOW };

    // 0x43b480. The destructor (0x43b730, deleting 0x43b840) is the generated one.
    CConfigWindow(CWnd* pParent = NULL);

    // 0x43b2d0: defaults, silkcfg.dat (written with the defaults when it cannot be read),
    // then the controls and the labels.
    void Refresh();

protected:
    // 0x438090
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x43bd60: Init, always TRUE.
    virtual BOOL OnInitDialog();                                            // 82

    // 0x43bbf0: languages (Global), fonts, controls, back buffers and labels; silkcfg.dat is
    // written with the defaults when it cannot be read.
    void Init();
    // 0x43b860: the language IDs of server_dep\<client>\TextData\manylanguage.txt.
    void LoadLanguages();
    // 0x439d30
    void CreateControls();
    // 0x438520: back buffer, and the main window's background with window_option.dat at the
    // panel's position.
    void CreateBackBuffers();
    // 0x4388c0: the panel's part of the background and the option labels into the back buffer.
    void DrawLabels();
    // 0x43af00: selects the current settings in the controls.
    void UpdateControls();
    // 0x439350: false when the file cannot be opened or its version is 4 or higher.
    bool Load();
    // 0x4395e0: false when the file cannot be created.
    bool Save();

    // Helpers of CreateControls (inline in the original).
    CBitmapCheckButton* CreateCheckButton(int nRefID, UINT nID);
    CImgComboBox* CreateComboBox(int nRefID, UINT nID);
    void AddComboText(CImgComboBox* pCombo, const char* pszText);

    // Message handlers (map order)
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);                                    // 0x4380c0
    afx_msg void OnDestroy();                                               // 0x438110
    afx_msg void OnBnClickedOK();                                           // 0x43b070
    afx_msg void OnPaint();                                                 // 0x438270

    // GetMessageMap 0x43b350, GetThisMessageMap 0x43b2c0
    DECLARE_MESSAGE_MAP()

public:
    CDlgHoverButton     m_btnOK;            // +74   IDC_CONFIG_OK
    CDC                 m_dcBack;           // +124  back buffer
    CBitmap*            m_pOldBitmapBack;   // +134
    CDC                 m_dcBg;             // +138  the main window's background
    CBitmap*            m_pOldBitmapBg;     // +148
    CBitmap             m_bmp14C;           // +14C  not used
    CBitmap             m_bmp154;           // +154  not used
    CBitmap             m_bmp15C;           // +15C  not used
    CRect               m_rcClient;         // +164
    HFONT               m_hFont;            // +174  labels
    HGDIOBJ             m_hOldFont;         // +178
    CFont               m_font;             // +17C  combo boxes
    DWORD               m_dwFileVersion;    // +184  3, written to silkcfg.dat
    // silkcfg.dat
    DWORD               m_dw188;            // +188  1
    int                 m_nWidth;           // +18C
    int                 m_nHeight;          // +190
    BYTE                m_byGraphic;        // +194  0 low .. 4 user defined
    BYTE                m_byBright;         // +195  0 .. 4
    BYTE                m_bChanged;         // +196
    BYTE                m_bSound;           // +197
    BYTE                m_byLanguage;       // +198  language ID (Global)
    BYTE                m_byGraphic2;       // +199  version 3
    BYTE                m_byMode;           // +19A  version 3: 1 or 2, the checked mode button
    // controls (control ID)
    CBitmapCheckButton* m_pSoundOn;         // +19C  1
    CBitmapCheckButton* m_pSoundOff;        // +1A0  2
    CImgComboBox*       m_pResolution;      // +1A4  3
    CImgComboBox*       m_pGraphic;         // +1A8  9
    CImgComboBox*       m_pBright;          // +1AC  5
    CImgComboBox*       m_pLanguage;        // +1B0  6   Global service only
    CImgComboBox*       m_pGraphic2;        // +1B4  10  not initialised
    CBitmapCheckButton* m_pMode1;           // +1B8  7
    CBitmapCheckButton* m_pMode2;           // +1BC  8
    LVector<int>::Type  m_vecLanguages;     // +1C0
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_btnOK) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_dcBack) == 0x124);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_dcBg) == 0x138);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_rcClient) == 0x164);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_font) == 0x17C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_dw188) == 0x188);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_byGraphic) == 0x194);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_byMode) == 0x19A);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_pSoundOn) == 0x19C);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_pMode2) == 0x1BC);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CConfigWindow, m_vecLanguages) == 0x1C0);
// VC++ 2005 layout: C_ASSERT(sizeof(CConfigWindow) == 0x1D0);
