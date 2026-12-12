#pragma once

#include "Launcher/resource.h"

// Modal choice between the two home page channels (vftable 0x494184, message map 0x494308,
// runtime class 0x494164, 0x11C bytes), shown by the home page button for the Korean service.
// Each channel button opens its link of launcher\reflinkurl.txt in Internet Explorer and ends
// the dialog with 0.
class CDlgSelectHomePage : public CDialog
{
    // 0x43c110 GetRuntimeClass
    DECLARE_DYNAMIC(CDlgSelectHomePage)

public:
    enum { IDD = IDD_SELECT_HOMEPAGE };

    // 0x43c1a0. The destructor (0x43c120, deleting 0x43c230) is the generated one.
    CDlgSelectHomePage(CWnd* pParent = NULL);

protected:
    // 0x43c250
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x43c280: the channel names (UILM_STT_CHANNEL_01 / 02) on the buttons; TRUE.
    virtual BOOL OnInitDialog();                                            // 82

    // 0x43c2f0
    void OpenLink(int nLink);

    // Message handlers (map order)
    afx_msg void OnBnClickedChannel1();                                     // 0x43c3d0
    afx_msg void OnBnClickedChannel2();                                     // 0x43c3f0
    afx_msg void OnDestroy();                                               // 0x43c190

    // GetMessageMap 0x43c420, GetThisMessageMap 0x43c410
    DECLARE_MESSAGE_MAP()

public:
    CButton m_btnChannel1;      // +74  IDC_HOMEPAGE_CHANNEL_1
    CButton m_btnChannel2;      // +C8  IDC_HOMEPAGE_CHANNEL_2
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgSelectHomePage, m_btnChannel1) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CDlgSelectHomePage, m_btnChannel2) == 0xC8);
// VC++ 2005 layout: C_ASSERT(sizeof(CDlgSelectHomePage) == 0x11C);
