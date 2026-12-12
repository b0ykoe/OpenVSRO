#pragma once

#include "Launcher/resource.h"

// Terms of use dialog (vftable 0x492990, message map 0x49293c), shown modally by
// CBSClientApp::InitInstance for the Taiwan service before anything else. The text comes from
// config\agreement.txt in Media.pk2 (UTF-16 with byte order mark); the launcher only goes on
// when the dialog ends with IDOK and IDC_AGREE is checked. The two check boxes exclude each
// other and both enable the OK button.
class CAgreement : public CDialog
{
public:
    enum { IDD = IDD_AGREEMENT };

    // 0x4305e0. The destructor (0x4306c0, deleting 0x430740) is the generated one.
    CAgreement(CWnd* pParent = NULL);

    // 0x4317e0, PreTranslateDialogMessage (shared with CBSClientDlg): swallows the Escape key.
    virtual BOOL PreTranslateMessage(MSG* pMsg);                            // 64

protected:
    // 0x430300
    virtual void DoDataExchange(CDataExchange* pDX);                        // 61
    // 0x4308d0: loads the text and clears both check boxes.
    virtual BOOL OnInitDialog();                                            // 82

    // 0x430760: opens Media.pk2 through the application, reads config\agreement.txt into
    // m_strText and releases Media.pk2 again. Always TRUE.
    BOOL LoadAgreement();
    // 0x430070: the text after the byte order mark of a UTF-16 buffer of nSize bytes in the
    // ANSI code page, allocated with operator new; its length goes to *pnLength.
    char* ConvertUnicodeText(const BYTE* pData, int nSize, int* pnLength);

    // 0x430120 / 0x4300e0
    afx_msg void OnBnClickedAgree();
    afx_msg void OnBnClickedDisagree();

    // GetMessageMap 0x430460, GetThisMessageMap 0x430350
    DECLARE_MESSAGE_MAP()

public:
    CButton m_btnOK;            // +74  IDOK
    int     m_nDisagree;        // +C8  IDC_DISAGREE
    int     m_nAgree;           // +CC  IDC_AGREE
    CString m_strText;          // +D0  IDC_AGREEMENT_TEXT
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CAgreement, m_btnOK) == 0x74);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CAgreement, m_nDisagree) == 0xC8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CAgreement, m_strText) == 0xD0);
// VC++ 2005 layout: C_ASSERT(sizeof(CAgreement) == 0xD4);
