#pragma once

#include "BSLib/PoolStl.h"

class CBitmapCheckButton;

typedef LVector<CBitmapCheckButton*>::Type CheckButtonGroup;

// Owner drawn radio style button of the configuration window (vftable 0x4945dc, message map
// 0x494718, 0xE8 bytes). The image holds two states side by side: the left half unchecked, the
// right half checked. Clicking checks the button and unchecks the others of its group. The
// creator sets m_pszImage after Create; the image is loaded by the first WM_DRAWITEM.
class CBitmapCheckButton : public CButton
{
public:
    // 0x43fb10. The destructor (0x43fc70, deleting 0x43fed0) is the generated one.
    CBitmapCheckButton();

    // 0x43f610
    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);              // 78

    // 0x43f470
    void SetChecked(BYTE bChecked)
    {
        m_bChecked = bChecked;
    }
    BYTE IsChecked() const
    {
        return m_bChecked;
    }
    // 0x43fef0: checks this button and unchecks the group (this button is not redrawn).
    void Check();
    // 0x43ff00
    void AddToGroup(CBitmapCheckButton* pButton);

protected:
    // 0x43f480: loads m_pszImage into the memory DCs and redraws the button.
    BOOL LoadStateImage();
    // 0x43fda0
    void UncheckGroup();

    // 0x43fe30 (BN_CLICKED reflected)
    afx_msg void OnBnClicked();

    // GetMessageMap 0x43ff20, GetThisMessageMap 0x43fec0
    DECLARE_MESSAGE_MAP()

public:
    BYTE                m_bLoaded;          // +54  0 not yet, 1 loaded, 2 the image is missing
    BYTE                m_bChecked;         // +55
    CRect               m_rcClient;         // +58
    CDC                 m_dcMem;            // +68  the image, 2 * client width
    CBitmap             m_bmpMem;           // +78
    CBitmap*            m_pOldBitmapMem;    // +80
    CDC                 m_dcImage;          // +84
    CBitmap             m_bmpImage;         // +94
    CBitmap*            m_pOldBitmapImage;  // +9C
    CBitmap             m_bmpSize;          // +A0  only for the image size
    BITMAP              m_bm;               // +A8
    CBitmap             m_bmpC0;            // +C0  not used
    int                 m_nHalfWidth;       // +C8  width of one state in the image
    int                 m_nHeight;          // +CC
    DWORD               m_dwD0;             // +D0  only cleared
    const char*         m_pszImage;         // +D4  not initialised
    CheckButtonGroup    m_vecGroup;         // +D8  the other buttons of the group
};

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_bLoaded) == 0x54);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_dcMem) == 0x68);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_dcImage) == 0x84);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_bm) == 0xA8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_nHalfWidth) == 0xC8);
// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CBitmapCheckButton, m_pszImage) == 0xD4);
// VC++ 2005 layout: C_ASSERT(sizeof(CBitmapCheckButton) == 0xE8);
