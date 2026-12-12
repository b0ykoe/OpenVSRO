#include "CNIFEdit.h"
#include "CIFEdit.h"                            // g_dwImeProperty / g_nImeCodePage / g_nImeLanguage (shared IME state)
#include "CNGFontTexture.h"                     // the text layout of the box (m_font), DrawLine
#include "CNGFontCharManager.h"                 // SNGFont (the font record behind a font handle)
#include "CNIFVerticalScroll.h"                 // the multi-line box's scroll bar
#include "CGFXMainFrame.h"                      // g_pMainFrame: the game window, the current process
#include "CProcess.h"                           // the current process (a click outside the box)
#include "CControler.h"                         // g_pControler: the game's input handling
#include "CD3DApplication.h"                    // g_nBackBufferWidth / g_nBackBufferHeight
#include "CRStateMgr.h"                         // g_RStateMgr (0x01112428)
#include "StringConvert.h"                      // WideToMulti / MultiToWide
#include "SGWndRuntimeClass.h"
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include <algorithm>                            // std::remove
#include <stdio.h>                              // vswprintf_s / swprintf_s / swscanf_s
#include <stdarg.h>                             // va_list
#include <string.h>                             // memcpy / memmove / memset / wcslen / wcscpy_s
#include <new>                                  // placement new
#include "CNInterfaceResource.h"   // g_NInterfaceResource: the sriflib settings (0x115DD40)

// --- runtime-class records ---
// 0x0115E010 (registered at 0xD648A0): "CNIFEdit", sizeof 0xB468, base CNIFStatic.
SGWndRuntimeClass g_CNIFEditRuntimeClass("CNIFEdit", CNIFEdit::CreateObject, CNIFEdit::DestroyObject,
                                         &g_CNIFStaticRuntimeClass, sizeof(CNIFEdit), 0);

// 0xE15F10: the CNIFEdit message map {entries 0xEE5F18}: OnMove (0x47C640), OnFocusChanged (0x47C670),
// OnScrollBarCommand (0x47C6D0); filled by the dynamic initializer 0xD648B0.
BEGIN_MSGMAP(CNIFEdit, CNIFWnd)
    MSGMAP_ENTRY(0x4006, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CNIFEdit::OnMove)           // 0x47C640
    MSGMAP_ENTRY(0x4008, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CNIFEdit::OnFocusChanged)   // 0x47C670
    MSGMAP_ENTRY(0x2, 0x1, 1, 1, MSGSIG_V_MESSAGE_HWND, CNIFEdit::OnScrollBarCommand)   // 0x47C6D0
END_MSGMAP()

DWORD CNIFEdit::s_dwLastEditStyle = 0;   // 0x01119FE8
int   CNIFEdit::s_bSyncingText = 0;      // 0x0111A034

// Free functions (unported).
#include "TextUtil.h"   // FormatInt / FormatInt64Grouped / WStringLessNoCase

namespace
{
    const DWORD   kPlaceholderBackColor  = 0xFF3B457A;   // the background of a placeholder box
    const DWORD   kCompositionLineColor  = 0xFF969696;
    const DWORD   kCompositionTargetColor = 0xFFFFFFFF;
    const int     kDefaultMaxLength      = 512;
    const UINT    kMaxLengthLimit        = 0x1000;
    const int     kBufferFullLength      = 4095;
    const int     kScrollBarWidth        = 16;
    const int     kScrollBarInset        = 48;           // the bar is 48 pixels shorter than the box
    const UINT    kCaretBlinkRate        = 5;            // CETime frames per second
    const int     kCaretScrollMargin     = 40;           // pixels kept left of the caret
    const size_t  kNumberBufferChars     = 0x100;
    const size_t  kFormatBufferChars     = 0x1000;
    const UINT    kImeComposeLength      = 0x2002;       // ImmGetCompositionStringW buffer bytes
    const UINT    kImeAttrLength         = 0x1001;
    const UINT    kImeClauseLength       = 0x4004;
    const DWORD   kTextCopyBytes         = 0x2001;       // the original's odd byte count (one wchar short)
    const int     kDashStep              = 4;            // DrawDottedUnderline: a 3-pixel dash every 4 pixels

    enum
    {
        IME_LANGUAGE_OTHER       = 0,
        IME_LANGUAGE_CHS         = 1,
        IME_LANGUAGE_CHT         = 2,
        IME_LANGUAGE_JAPANESE    = 3,
        GAME_LANGUAGE_NO_IME     = 4,    // g_NInterfaceResource.m_byLanguage with the IME off
        COMPOSITION_ATTR_INPUT   = 0,    // ATTR_INPUT
        COMPOSITION_ATTR_TARGET  = 1,    // ATTR_TARGET_CONVERTED
        NIFWND_STYLE_PASSWORD    = 0x02, // CNIFWnd::m_dwStyle: mask the text
        NIFWND_STYLE_NO_FOCUS    = 0x10,
        CONTROL_SCROLL_BAR       = 1,
        NOTIFY_TEXT_CHANGED      = 2,
        WND_MSG_STYLE_CHANGED    = 0x400B,
    };

    // A pre-transformed untextured vertex (D3DFVF_XYZRHW) of the underline helpers.
    struct SScreenVertex
    {
        float x, y, z, rhw;
    };

    // A pre-transformed coloured vertex (D3DFVF_XYZRHW | D3DFVF_DIFFUSE) of the caret quad.
    struct SScreenColorVertex
    {
        float x, y, z, rhw;
        DWORD dwColor;
    };

    // The texture-factor colour as the untextured stage-0 colour (the state set of DrawLine).
    void BeginFactorColor(DWORD dwColor)
    {
        g_RStateMgr.SetRenderState(D3DRS_TEXTUREFACTOR, dwColor);
        g_RStateMgr.SetFVF(D3DFVF_XYZRHW);
        g_RStateMgr.SetTexture(0, NULL);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    }

    // 0x47B280 (index name DrawDottedUnderline): a dashed horizontal line from x1 to x2 at y in the
    // composition line colour.
    void DrawDottedUnderline(int x1, int y, int x2)
    {
        BeginFactorColor(kCompositionLineColor);
        bool bLast = false;
        for ( int x = x1 + kDashStep; !bLast; x += kDashStep )
        {
            int xEnd = x;
            if ( x >= x2 )
            {
                xEnd = x2;
                bLast = true;
            }
            const SScreenVertex aVertices[2] =
            {
                { (float)(x - 3), (float)y, 1.0f, 0.1f },
                { (float)xEnd,    (float)y, 1.0f, 0.1f },
            };
            g_RStateMgr.DrawPrimitiveUP(D3DPT_LINELIST, 1, aVertices, sizeof(SScreenVertex));
        }
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    }

    // 0x47B410 (index name DrawRectangle): a white filled rectangle (x1, y1) - (x2, y2).
    void DrawFilledRectangle(int x1, int y1, int x2, int y2)
    {
        const SScreenVertex aVertices[4] =
        {
            { (float)x1, (float)y1, 1.0f, 0.1f },
            { (float)x2, (float)y1, 1.0f, 0.1f },
            { (float)x2, (float)y2, 1.0f, 0.1f },
            { (float)x1, (float)y2, 1.0f, 0.1f },
        };
        BeginFactorColor(kCompositionTargetColor);
        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertices, sizeof(SScreenVertex));
        g_RStateMgr.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    }

    // Strip the thousands separators of a grouped number.
    void RemoveGroupSeparators(LWString& str)
    {
        str.erase(std::remove(str.begin(), str.end(), L','), str.end());
    }

    // 0x47CE00 (the sriflib copy of CIFEdit's 0x6362D0): cut *pstr to nMaxBytes without splitting a
    // double-byte character (a lead byte has the high bit set).
    void TruncateMultiByte(LString* pstr, int nMaxBytes)
    {
        const char* psz = pstr->c_str();
        int nLength = nMaxBytes;
        int i = 0;
        for ( ; i < nMaxBytes; ++i )
        {
            if ( psz[i] < 0 )
                ++i;
        }
        if ( i > nMaxBytes )
            nLength = nMaxBytes - 1;
        pstr->resize(nLength);
    }

    // 0x47E020 (index name GetClipboardText): the Unicode text of the clipboard, empty when none.
    LWString GetClipboardText()
    {
        LWString strText;
        HWND hOwner = g_pMainFrame ? g_pMainFrame->GetHWnd() : NULL;
        if ( IsClipboardFormatAvailable(CF_UNICODETEXT) && OpenClipboard(hOwner) )
        {
            HANDLE hData = GetClipboardData(CF_UNICODETEXT);
            if ( hData )
            {
                const wchar_t* pszData = static_cast<const wchar_t*>(GlobalLock(hData));
                if ( pszData )
                {
                    strText.assign(pszData);
                    GlobalUnlock(hData);
                }
            }
            CloseClipboard();
        }
        return strText;
    }

    // The game window (NULL before the main frame exists).
    HWND GetGameWindow()
    {
        return g_pMainFrame ? g_pMainFrame->GetHWnd() : NULL;
    }
}

// 0x46D920
void SetNIFClippedViewport(const RECT* pRect)
{
    D3DVIEWPORT9 viewport;
    viewport.X = pRect->left > 0 ? pRect->left : 0;
    viewport.Y = pRect->top > 0 ? pRect->top : 0;
    viewport.Width = (pRect->left < 0 ? pRect->left : 0) + pRect->right;
    viewport.Height = (pRect->top < 0 ? pRect->top : 0) + pRect->bottom;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    g_RStateMgr.m_pDevice->SetViewport(&viewport);
}

// 0x46D9A0
void ResetViewport()
{
    D3DVIEWPORT9 viewport;
    viewport.X = 0;
    viewport.Y = 0;
    viewport.Width = g_nBackBufferWidth;
    viewport.Height = g_nBackBufferHeight;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    g_RStateMgr.m_pDevice->SetViewport(&viewport);
}

// 0x47AB20
CNIFEdit::CNIFEdit()   // : CNIFStatic() (0x481F20); m_caretTimer (0xBA9CC0), m_strMultiByte empty
{
    m_layoutValue1 = 0;
    SetCanFocus(1);
    m_dwEditStyle = 0;
    s_dwLastEditStyle = 0;
    m_nMinNumber = 0;
    m_nMaxNumber = -1;
    m_bClampMax = 0;
    m_bClampMin = 0;
    m_bPlaceholder = 0;
    m_nMaxBytes = -1;
    m_nMaxLength = kDefaultMaxLength;
    m_pScrollBar = NULL;
    m_nLastCaretIndex = 0;
    m_hSavedImc = NULL;
    m_nClipMode = 0;
    m_hEdit = NULL;   // (left unset by the original until OnCreate)
    m_nCaret = 0;
    m_nCursor = 0;
    m_nLength = 0;
    memset(m_szText, 0, sizeof(m_szText));
    m_bComposing = 0;
    m_bShowCompositionTarget = 0;
    m_nCompositionBytes = 0;
    m_b448 = 1;
    m_bIsNT = GetVersion() < 0x80000000;
}

// 0x47AD10 (scalar deleting 0x47AC70, CNIFTextBoard thunk 0x47EF40)
CNIFEdit::~CNIFEdit()
{
    // m_strMultiByte, m_caretTimer, then ~CNIFStatic (0x481FF0) - implicit.
}

// 0x47AA60
CNIFEdit* CNIFEdit::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CNIFEdit));
    if ( !pBlock )
        return NULL;
    return new (pBlock) CNIFEdit();
}

// 0x47AAD0
void CNIFEdit::DestroyObject(CNIFEdit* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1.
    if ( pObject )
    {
        pObject->~CNIFEdit();
        MemCacheFree(pObject);
    }
}

// slot 0 (0x47AA40)
void* CNIFEdit::GetClassMetadataAddress()
{
    return &g_CNIFEditRuntimeClass;
}

// slot 1 (0x47AA50): the dword at record+0x0C (0x115E01C).
int CNIFEdit::GetClassMetadataValue()
{
    return (int)g_CNIFEditRuntimeClass.pParent;
}

// slot 3 (0x47AB10)
void* CNIFEdit::GetSharedDispatchMetadata()
{
    return &g_CNIFEditMessageMap;
}

// slot 10 (0x47AE00)
char CNIFEdit::OnCreate(int /*nParam*/)
{
    m_hEdit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE, -100, -100, 200, 14,
                              GetGameWindow(), NULL, NULL, NULL);
    SetWindowLongPtrA(m_hEdit, GWLP_USERDATA, (LONG_PTR)this);
    m_pfnEditWndProc = (WNDPROC)GetWindowLongPtrA(m_hEdit, GWLP_WNDPROC);
    SetWindowLongPtrA(m_hEdit, GWLP_WNDPROC, (LONG_PTR)StaticWndProc);
    m_dwImeSentence = 0;
    m_dwImeConversion = 0;
    HIMC hImc = ImmGetContext(m_hEdit);
    if ( hImc )
    {
        ImmGetConversionStatus(hImc, &m_dwImeConversion, &m_dwImeSentence);
        ImmReleaseContext(m_hEdit, hImc);
    }
    if ( g_NInterfaceResource.m_byLanguage == GAME_LANGUAGE_NO_IME && !m_hSavedImc )
        m_hSavedImc = ImmAssociateContext(m_hEdit, NULL);
    m_caretTimer.SetFrameRate(kCaretBlinkRate);
    m_bCaretVisible = 0;
    return 1;
}

// slot 11 (0x47AF00)
char CNIFEdit::OnDestroy()
{
    if ( m_hSavedImc )
    {
        ImmAssociateContext(m_hEdit, m_hSavedImc);
        m_hSavedImc = NULL;
    }
    HWND hEdit = m_hEdit;
    m_hEdit = NULL;
    DestroyWindow(hEdit);
    return 1;
}

// slot 12 (0x47AF40)
void CNIFEdit::UpdateChildrenAndOrder()
{
    int nCaretIndex = GetCaretIndex(1);
    if ( nCaretIndex != m_nLastCaretIndex )
    {
        m_nLastCaretIndex = nCaretIndex;
        EnsureCaretVisible();
    }
    if ( m_caretTimer.Update() )
        m_bCaretVisible = !m_bCaretVisible;
    CNIFWnd::UpdateChildrenAndOrder();
}

// slot 19 (0x47AFB0)
void CNIFEdit::OnWndMessage(const MSG* pMsg)
{
    if ( pMsg->message == WND_MSG_STYLE_CHANGED && (m_dwStyle & NIFWND_STYLE_PASSWORD) )
        SetWindowLongA(m_hEdit, GWL_STYLE, GetWindowLongA(m_hEdit, GWL_STYLE) | ES_PASSWORD);
    CNIFStatic::OnWndMessage(pMsg);
}

// slot 36 (0x47C6E0)
int CNIFEdit::OnMouseWheel(int /*nKeys*/, int nDelta, int /*x*/, int /*y*/)
{
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) && m_pScrollBar )
    {
        const short nNotches = (short)nDelta;
        if ( nNotches > 0 )
            m_pScrollBar->SetPos(m_pScrollBar->m_nPos - m_pScrollBar->m_nLineStep);
        else if ( nNotches < 0 )
            m_pScrollBar->SetPos(m_pScrollBar->m_nLineStep + m_pScrollBar->m_nPos);
    }
    return 1;
}

// slot 48 (0x47CCC0)
const wchar_t* CNIFEdit::GetText()
{
    return m_szText;
}

// slot 50 (0x47C750)
char CNIFEdit::SetTextFormatted(const wchar_t* pszFormat, ...)
{
    wchar_t szBuffer[kFormatBufferChars];
    va_list args;
    va_start(args, pszFormat);
    vswprintf_s(szBuffer, kFormatBufferChars, pszFormat, args);
    va_end(args);
    SetText(szBuffer);
    return 1;
}

// slot 51 (0x47CC20)
char CNIFEdit::SetNumberTextGrouped(__int64 nValue, int /*nUnused*/)
{
    LWString strNumber;
    FormatInt64Grouped(&strNumber, nValue, 3, NULL);
    SetText(strNumber.c_str());
    return 1;
}

// CNIFTextBoard slot 4 (0x47BDD0)
void CNIFEdit::DrawText()
{
    ApplyTextRenderState(0);
    m_font.DrawTextAt((int)m_fTextLeft, (int)m_fTextTop, 0xFF);
    RestoreTextRenderState();
}

// 0x47C640
int CNIFEdit::OnMove(int /*wParam*/, int /*lParam*/)
{
    // (The original also reads the window position and drops it.)
    RebuildGeometry();
    return 1;
}

// 0x47C670
int CNIFEdit::OnFocusChanged(int wParam, int /*lParam*/)
{
    // (The original logs "SetFocus %d" / "ReleaseFocus %d" with the control id through a no-op.)
    if ( wParam && !(m_dwStyle & NIFWND_STYLE_NO_FOCUS) )
        ::SetFocus(m_hEdit);
    return 1;
}

// 0x47C6D0
void CNIFEdit::OnScrollBarCommand(int /*wParam*/, int /*lParam*/)
{
}

// 0x47D860
HIMC CNIFEdit::SetEditStyle(DWORD dwStyle)
{
    HIMC hResult = (HIMC)dwStyle;
    m_dwEditStyle = dwStyle;
    s_dwLastEditStyle = dwStyle;
    if ( (m_dwEditStyle & EDIT_STYLE_MULTILINE) && !m_pScrollBar )
    {
        // Along the right edge, 16 pixels from the top, 48 pixels shorter than the box: {x, y, cx, cy}.
        RECT rcWindow;   // {x, y, cx, cy}
        GetRect(&rcWindow);
        RECT rcBar = { rcWindow.right - kScrollBarWidth, kScrollBarWidth, kScrollBarWidth,
                       rcWindow.bottom - kScrollBarInset };
        m_pScrollBar = static_cast<CNIFVerticalScroll*>(CGWnd::CreateWnd(this, &g_CNIFVerticalScrollRuntimeClass,
                                                                         &rcBar, CONTROL_SCROLL_BAR, 0));
        hResult = (HIMC)m_pScrollBar;
    }
    if ( m_dwEditStyle & EDIT_STYLE_NUMERIC )
    {
        if ( !m_hSavedImc )
        {
            m_hSavedImc = ImmAssociateContext(m_hEdit, NULL);
            hResult = m_hSavedImc;
        }
    }
    else if ( g_NInterfaceResource.m_byLanguage != GAME_LANGUAGE_NO_IME && m_hSavedImc )
    {
        hResult = ImmAssociateContext(m_hEdit, m_hSavedImc);
        m_hSavedImc = NULL;
    }
    return hResult;
}

// 0x47D970
DWORD CNIFEdit::RemoveEditStyle(DWORD dwStyle)
{
    s_dwLastEditStyle = dwStyle;
    if ( m_dwEditStyle & dwStyle )
        m_dwEditStyle ^= dwStyle;
    return m_dwEditStyle;
}

// 0x47D760
UINT CNIFEdit::SetMaxLength(UINT nLength)
{
    if ( nLength > kMaxLengthLimit )
        nLength = kMaxLengthLimit;
    else if ( nLength == 0 )
        nLength = 1;
    // The original stores the limit in m_nMaxBytes (+0x3E4), the IME-code-page byte limit the
    // character input and the name checks count; m_nMaxLength keeps its default.
    m_nMaxBytes = (int)nLength;
    return nLength;
}

// 0x47D3F0
bool CNIFEdit::IsFocused()
{
    return ::GetFocus() == m_hEdit && CGWnd::GetFocusWindow() == this;
}

int CNIFEdit::GetCaretIndex(int bWithComposition) const
{
    int nIndex = m_nCaret;
    if ( bWithComposition && m_bComposing )
        ++nIndex;
    return nIndex;
}

// 0x47D810
void CNIFEdit::SetHighlighted(unsigned char bHighlighted)
{
    m_bPlaceholder = bHighlighted;
    const DWORD dwBackColor = bHighlighted ? kPlaceholderBackColor : 0;
    m_dwBackColor = dwBackColor;
    m_font.SetBackColor(dwBackColor);
}

// 0x47D990
void CNIFEdit::SetWidth(int nWidth)
{
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) )
        nWidth -= kScrollBarWidth;
    m_font.SetMaxWidth(nWidth);
}

// 0x47E740
void CNIFEdit::ShowScrollBar(unsigned char bVisible)
{
    if ( m_pScrollBar )
        m_pScrollBar->SetVisible(bVisible);
}

// 0x47E760
int CNIFEdit::GetScrollMaximum() const
{
    return m_pScrollBar ? m_pScrollBar->m_nMax : 0;
}

// 0x47E7A0
void CNIFEdit::SetScrollPositionAndCaret(int nPos)
{
    if ( m_pScrollBar )
    {
        m_nLastCaretIndex = GetCaretIndex(1);
        m_pScrollBar->SetPos(nPos);
    }
}

// 0x47CD10
void CNIFEdit::EnsureCaretVisible()
{
    if ( !m_pScrollBar )
        return;
    RECT rcWindow;   // {x, y, cx, cy}
    GetRect(&rcWindow);
    const int nLineHeight = m_font.m_nLineSpacing + m_font.m_pFont->pointSize;
    const int nVisibleLines = (rcWindow.bottom + m_font.m_nLineSpacing) / nLineHeight;
    if ( m_font.m_nLineCount <= nVisibleLines )
        return;
    CNGFontTexture::SExtent16 extent;
    m_font.MeasureText(&extent, m_nLastCaretIndex);
    int nLine = extent.cy / nLineHeight;
    const int nTopLine = m_pScrollBar->m_nPos;
    if ( nLine >= nTopLine )
    {
        if ( nLine < nVisibleLines + nTopLine )
            return;
        nLine = nLine - nVisibleLines + 1;
    }
    m_pScrollBar->SetPos(nLine);
}

// The scroll range block of SetText (0x47C7C0) and SyncTextFromBuffer (0x47CE50).
void CNIFEdit::UpdateScrollRange()
{
    RECT rcWindow;   // {x, y, cx, cy}
    GetRect(&rcWindow);
    const int nLineHeight = m_font.m_nLineSpacing + m_font.m_pFont->pointSize;
    const int nHiddenLines = m_font.m_nLineCount - (rcWindow.bottom + m_font.m_nLineSpacing) / nLineHeight;
    if ( nHiddenLines < 1 )
    {
        m_pScrollBar->SetPos(0);
        m_pScrollBar->SetButtonsEnabled(0);
        return;
    }
    m_pScrollBar->SetButtonsEnabled(1);
    if ( nHiddenLines != m_pScrollBar->m_nMax )
    {
        const int nPos = m_pScrollBar->m_nPos;
        m_pScrollBar->SetupVertical((short)(rcWindow.bottom - kScrollBarInset), 0, nHiddenLines, 1);
        m_pScrollBar->SetPos(nPos);
        EnsureCaretVisible();
    }
}

// 0x47B040
POINT* CNIFEdit::GetCharacterPosition(POINT* pOut, int nIndex)
{
    RECT rcContent;   // {x, y, cx, cy}
    GetContentRectangle(&rcContent);
    const int nRight = rcContent.left + rcContent.right;
    const int nBottom = rcContent.top + rcContent.bottom;
    const int nTextWidth = m_font.m_nTextWidth;
    const int nTextHeight = m_font.m_nTextHeight;

    // The text rect alignment of CNIFStatic (layout value 1: horizontal, 2: vertical; other values
    // leave the coordinate as it was).
    switch ( m_layoutValue1 )
    {
    case 0: pOut->x = rcContent.left; break;
    case 1: pOut->x = rcContent.left + (nRight - nTextWidth - rcContent.left) / 2; break;
    case 2: pOut->x = nRight - nTextWidth; break;
    }
    switch ( m_layoutValue2 )
    {
    case 0: pOut->y = rcContent.top; break;
    case 1: pOut->y = rcContent.top + (nBottom - nTextHeight - rcContent.top) / 2; break;
    case 2: pOut->y = nBottom - nTextHeight; break;
    }

    int nScrolled = 0;
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) )
    {
        nScrolled = m_pScrollBar->m_nPos * (m_font.m_nLineSpacing + m_font.m_pFont->pointSize);
    }
    CNGFontTexture::SExtent16 extent;
    m_font.MeasureText(&extent, nIndex);
    pOut->y += extent.cy;
    pOut->x += extent.cx;
    if ( m_pScrollBar )
        pOut->y -= nScrolled;
    return pOut;
}

// 0x47DEB0
int CNIFEdit::GetCharacterWidth(int nIndex) const
{
    int nWidth = 1;
    const wchar_t* pch = m_szText;
    for ( int i = 0; i <= nIndex; ++i, ++pch )
    {
        if ( *pch < 0xD800 || *pch > 0xDBFF )
        {
            nWidth = 1;
        }
        else
        {
            nWidth = 2;
            ++i;
            ++pch;
        }
    }
    return nWidth;
}

// 0x47DFD0
void CNIFEdit::ClearTextBuffer()
{
    memset(m_szText, 0, sizeof(m_szText));
    m_nCaret = 0;
    m_nCursor = 0;
    m_nLength = 0;
}

// 0x47CDB0
void CNIFEdit::ClearPlaceholder()
{
    if ( m_bPlaceholder )
    {
        SetText(L"");
        SetHighlighted(0);
    }
}

// 0x47DDC0
int CNIFEdit::InsertCompositionText(int* pnInserted)
{
    wchar_t szTail[TEXT_BUFFER_CHARS + 1];
    const int nTailChars = m_nLength - m_nCursor;
    memcpy(szTail, &m_szText[m_nCursor], nTailChars * sizeof(wchar_t));
    szTail[nTailChars] = 0;
    if ( m_nCompositionBytes % 2 )
        ++m_nCompositionBytes;
    const int nInserted = m_nCompositionBytes / 2;
    memcpy(&m_szText[m_nCursor], m_szComposition, m_nCompositionBytes);
    memcpy(&m_szText[m_nCursor + nInserted], szTail, nTailChars * sizeof(wchar_t));
    m_szText[nInserted + m_nLength] = 0;
    *pnInserted = nInserted;
    return 1;
}

// 0x47DA00
void CNIFEdit::RefreshImeText()
{
    // The copy of the text up to the caret is made and dropped (nothing reads it).
    wchar_t* pszCopy = new wchar_t[m_nCaret + 1];
    HideCaret(m_hEdit);
    memcpy(pszCopy, m_szText, m_nCaret * sizeof(wchar_t));
    pszCopy[m_nCaret] = 0;
    ShowCaret(m_hEdit);
    if ( !(g_dwImeProperty & IME_PROP_AT_CARET) )
    {
        HIMC hImc = ImmGetContext(m_hEdit);
        if ( hImc )
            ImmReleaseContext(m_hEdit, hImc);
    }
    delete[] pszCopy;
}

// 0x47DAC0
void CNIFEdit::BeginImeComposition()
{
    if ( m_nLength >= kBufferFullLength )
        ClearTextBuffer();
    memcpy(m_szSaved, m_szText, kTextCopyBytes);
}

// 0x47DB20
int CNIFEdit::OnImeComposition(LPARAM lParam)
{
    HIMC hImc = ImmGetContext(m_hEdit);
    if ( !hImc )
        return 1;
    if ( m_bComposing )
        memcpy(m_szText, m_szSaved, sizeof(m_szText));

    int nInserted;
    if ( lParam & GCS_RESULTSTR )
    {
        m_bShowCompositionTarget = 0;
        m_nCompositionBytes = ImmGetCompositionStringW(hImc, GCS_RESULTSTR, m_szComposition, kImeComposeLength);
        if ( m_nCompositionBytes > 0 )
        {
            ClearPlaceholder();
            InsertCompositionText(&nInserted);
            memcpy(m_szSaved, m_szText, sizeof(m_szSaved));
            m_nLength += nInserted;
            m_nCursor += nInserted;
            m_nCaret = m_nCursor;
        }
    }
    else if ( lParam & GCS_COMPSTR )
    {
        if ( !(g_dwImeProperty & IME_PROP_AT_CARET) )
            return 0;
        m_nCompositionBytes = ImmGetCompositionStringW(hImc, GCS_COMPSTR, m_szComposition, kImeComposeLength);
        // (The attribute read tests CIFEdit's keyboard-layout language, the target clause the
        // sriflib IME language.)
        if ( g_nImeLanguage != IME_LANGUAGE_OTHER )
        {
            if ( lParam & GCS_COMPATTR )
                m_nCompositionAttrs = ImmGetCompositionStringW(hImc, GCS_COMPATTR, m_abCompositionAttr, kImeAttrLength);
            if ( lParam & GCS_CURSORPOS )
                m_nCompositionCursor = ImmGetCompositionStringW(hImc, GCS_CURSORPOS, NULL, 0);
            if ( lParam & GCS_COMPCLAUSE )
                ImmGetCompositionStringW(hImc, GCS_COMPCLAUSE, m_adwCompositionClause, kImeClauseLength);
            if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_CHT || g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_CHS )
            {
                // The target clause: the run of converted characters from the cursor.
                m_bShowCompositionTarget = 1;
                int nTarget = 0;
                for ( int i = m_nCompositionCursor; i < m_nCompositionAttrs; ++i, ++nTarget )
                {
                    if ( m_abCompositionAttr[i] != COMPOSITION_ATTR_TARGET )
                        break;
                }
                nInserted = nTarget;
                m_nTargetStart = m_nCompositionCursor + m_nCursor;
                m_nTargetEnd = nTarget + m_nTargetStart;
            }
        }
        if ( m_nCompositionBytes > 0 )
        {
            ClearPlaceholder();
            InsertCompositionText(&nInserted);
            if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_JAPANESE )
                m_nCaret = m_nCursor + m_nCompositionBytes / 2;
            else if ( g_NInterfaceResource.m_byImeLanguage != IME_LANGUAGE_OTHER )
                m_nCaret = m_nCursor + m_nCompositionCursor;
        }
    }
    else
    {
        m_nCompositionBytes = 0;
    }
    ImmReleaseContext(m_hEdit, hImc);
    RefreshImeText();
    return 1;
}

// 0x47DEF0
void CNIFEdit::PositionImeCandidateWindow()
{
    HIMC hImc = ImmGetContext(m_hEdit);
    if ( !hImc )
        return;
    CANDIDATEFORM candidate;
    candidate.dwIndex = 0;
    candidate.dwStyle = CFS_EXCLUDE | CFS_POINT | CFS_RECT;   // 0x83
    POINT ptCaret;
    GetCharacterPosition(&ptCaret, m_nCaret);
    POINT ptTarget;
    if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_JAPANESE )
        GetCharacterPosition(&ptTarget, m_nCursor + m_nCompositionCursor);
    else
        GetCharacterPosition(&ptTarget, m_nTargetStart);
    const int nFontHeight = m_font.m_pFont->tm[0].tmHeight;
    candidate.ptCurrentPos.x = ptTarget.x + 100;
    candidate.ptCurrentPos.y = ptCaret.y + nFontHeight + 102;
    candidate.rcArea.left = candidate.ptCurrentPos.x;
    candidate.rcArea.top = candidate.ptCurrentPos.y - nFontHeight;
    candidate.rcArea.right = candidate.ptCurrentPos.x + 20;
    candidate.rcArea.bottom = candidate.ptCurrentPos.y;
    ImmSetCandidateWindow(hImc, &candidate);
    ImmReleaseContext(m_hEdit, hImc);
}

// slot 47 (0x47C7C0)
char CNIFEdit::SetText(const wchar_t* pszText)
{
    // NULL gives 0 for every box (the original goes on with it in a numeric box).
    if ( !pszText )
        return 0;

    m_strMultiByte.clear();
    if ( m_bComposing )
    {
        HIMC hImc = ImmGetContext(m_hEdit);
        if ( hImc )
        {
            ImmNotifyIME(hImc, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(m_hEdit, hImc);
        }
    }
    const bool bChanged = m_wstrText.compare(0, m_wstrText.size(), pszText, wcslen(pszText)) != 0;
    LWString strText(pszText);
    if ( HasEditStyle(EDIT_STYLE_GROUPED) && HasEditStyle(EDIT_STYLE_NUMERIC) && wcslen(pszText) )
    {
        // Re-group the number and colour it by its size.
        RemoveGroupSeparators(strText);
        __int64 nValue = 0;
        DWORD dwColor = 0;
        swscanf_s(strText.c_str(), L"%I64d", &nValue);
        LWString strGrouped;
        FormatInt64Grouped(&strGrouped, nValue, 3, &dwColor);
        strText.assign(strGrouped, 0, LWString::npos);
        m_font.SetAllColorSlots(dwColor);
    }
    CNIFWnd::SetText(strText.c_str());
    wcscpy_s(m_szText, TEXT_BUFFER_CHARS, strText.c_str());
    const int nLength = (int)wcslen(m_szText);
    m_nCaret = nLength;
    m_nLength = nLength;
    m_nCursor = nLength;
    if ( m_pScrollBar )
    {
        UpdateScrollRange();
        EnsureCaretVisible();
    }
    if ( !s_bSyncingText && bChanged )
        GetParent()->BubbleMessage(GetControlId(), NOTIFY_TEXT_CHANGED, NULL, NULL);
    return 1;
}

// 0x47CE50
void CNIFEdit::SyncTextFromBuffer()
{
    m_strMultiByte.clear();
    if ( !m_hEdit || (GetEditStyle() & EDIT_STYLE_READ_ONLY) )
        return;

    wchar_t* pszText = m_szText;
    s_bSyncingText = 1;
    const int nLength = (int)wcslen(m_szText);
    wchar_t szMasked[TEXT_BUFFER_CHARS];
    if ( m_dwStyle & NIFWND_STYLE_PASSWORD )
    {
        for ( int i = 0; i < nLength; ++i )
            szMasked[i] = L'*';
        szMasked[nLength] = 0;
        pszText = szMasked;
    }

    bool bSetDone = false;
    if ( m_nMaxBytes == -1 )
    {
        if ( nLength > m_nMaxLength )
        {
            pszText[m_nMaxLength] = 0;
            SetText(pszText);
            bSetDone = true;
        }
    }
    else
    {
        // (The original calls the interface library's copies of the two conversions, 0x497D50 /
        // 0x497B80.)
        WideToMulti(pszText, &m_strMultiByte);
        if ( (int)m_strMultiByte.size() > m_nMaxBytes )
        {
            TruncateMultiByte(&m_strMultiByte, m_nMaxBytes);
            MultiToWide(m_strMultiByte.c_str(), &m_wstrText);
            wchar_t szCut[TEXT_BUFFER_CHARS];
            memcpy(szCut, m_wstrText.c_str(), (m_wstrText.size() + 1) * sizeof(wchar_t));
            SetText(szCut);
            bSetDone = true;
        }
    }
    if ( !bSetDone )
        CNIFWnd::SetText(pszText);

    if ( !HasEditStyle(EDIT_STYLE_NUMERIC) )
    {
        CNIFWnd::SetText(pszText);
        if ( m_pScrollBar )
            UpdateScrollRange();
    }
    else
    {
        if ( HasEditStyle(EDIT_STYLE_GROUPED) && HasEditStyle(EDIT_STYLE_NUMERIC) )
        {
            LWString strDigits(pszText);
            RemoveGroupSeparators(strDigits);
            swprintf_s(pszText, TEXT_BUFFER_CHARS, L"%s", strDigits.c_str());
        }
        if ( wcslen(pszText) )
        {
            __int64 nValue = 0;
            swscanf_s(pszText, L"%I64d", &nValue);
            wchar_t szNumber[kNumberBufferChars];
            swprintf_s(szNumber, kNumberBufferChars, L"%I64d", nValue);
            wchar_t szClamped[kNumberBufferChars];
            if ( nValue > GetMaxNumber() && m_bClampMax )
            {
                swprintf_s(szClamped, kNumberBufferChars, L"%I64d", GetMaxNumber());
                SetText(szClamped);
            }
            else if ( nValue < GetMinNumber() && m_bClampMin )
            {
                swprintf_s(szClamped, kNumberBufferChars, L"%I64d", GetMinNumber());
                SetText(szClamped);
            }
            else if ( HasEditStyle(EDIT_STYLE_GROUPED) && HasEditStyle(EDIT_STYLE_NUMERIC) )
            {
                SetText(pszText);
            }
            else if ( wcscmp(szNumber, pszText) != 0 )
            {
                CNIFEdit::SetText(szNumber);
            }
            else
            {
                CNIFWnd::SetText(pszText);
            }
        }
        else if ( !m_bPlaceholder )
        {
            m_wstrText.assign(L"0");
            CNIFEdit::SetText(L"0");
        }
        else
        {
            CNIFWnd::SetText(pszText);
        }
    }

    EnsureCaretVisible();
    GetParent()->BubbleMessage(GetControlId(), NOTIFY_TEXT_CHANGED, NULL, NULL);
    s_bSyncingText = 0;
}

// 0x47D9D0
LRESULT CALLBACK CNIFEdit::StaticWndProc(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    CNIFEdit* pEdit = reinterpret_cast<CNIFEdit*>(GetWindowLongPtrA(hWnd, GWLP_USERDATA));
    return pEdit->EditWndProc(hWnd, nMsg, wParam, lParam);
}

// 0x47E150
LRESULT CNIFEdit::EditWndProc(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    switch ( nMsg )
    {
    case WM_SETFOCUS:
        if ( m_bPlaceholder )
            SetHighlighted(1);
        break;

    case WM_KILLFOCUS:
    {
        if ( m_bPlaceholder )
            SetHighlighted(0);
        HIMC hImc = ImmGetContext(m_hEdit);
        if ( hImc )
        {
            if ( m_bComposing && g_NInterfaceResource.m_byImeLanguage != IME_LANGUAGE_OTHER )
                ImmNotifyIME(hImc, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
            ImmReleaseContext(m_hEdit, hImc);
        }
        break;
    }

    case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS;

    case WM_KEYDOWN:
    case WM_KEYUP:
        if ( HasEditStyle(EDIT_STYLE_NO_INPUT) )
            return 0;
        if ( GetKeyState(VK_CONTROL) < 0 )
        {
            if ( wParam == 'A' || wParam == 'C' || wParam == 'X' || wParam == 'Z' )
                return 0;
            if ( wParam == 'V' )
            {
                if ( !HasEditStyle(EDIT_STYLE_PASTE) )
                    return 0;
                if ( nMsg == WM_KEYDOWN )
                {
                    // Paste at the cursor when it fits the buffer.
                    LWString strClip = GetClipboardText();
                    const int nClip = (int)strClip.size();
                    if ( nClip && (unsigned int)(nClip + m_nLength) < kMaxLengthLimit )
                    {
                        ClearPlaceholder();
                        memmove(&m_szText[nClip + m_nCursor], &m_szText[m_nCursor],
                                (m_nLength - m_nCursor) * sizeof(wchar_t));
                        memcpy(&m_szText[m_nCursor], strClip.c_str(), nClip * sizeof(wchar_t));
                        m_szText[nClip + m_nLength] = 0;
                        m_nLength += nClip;
                        m_nCursor += nClip;
                        m_nCaret += nClip;
                        SyncTextFromBuffer();
                    }
                }
                return 0;
            }
        }
        if ( GetKeyState(VK_SHIFT) < 0 )
        {
            if ( wParam == VK_HOME || wParam == VK_END )
                SetHighlighted(1);
            if ( wParam == VK_INSERT )
                return 0;
        }
        if ( (GetEditStyle() & EDIT_STYLE_READ_ONLY)
          || ((GetEditStyle() & EDIT_STYLE_NO_ARROWS)
              && (wParam == VK_RIGHT || wParam == VK_LEFT || wParam == VK_UP || wParam == VK_DOWN)) )
            return 0;
        g_pControler->WindowProc(hWnd, nMsg, wParam, lParam);
        if ( CGWnd::GetFocusWindow() == this )
            break;
        return 0;

    case WM_CHAR:
        g_pControler->WindowProc(hWnd, nMsg, wParam, lParam);
        if ( (m_dwStyle & NIFWND_STYLE_PASSWORD) && wParam != VK_RETURN && wParam != VK_TAB )
            break;
        return 0;

    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        g_pControler->WindowProc(hWnd, nMsg, wParam, lParam);
        return 0;

    case WM_IME_STARTCOMPOSITION:
        m_bComposing = 1;
        BeginImeComposition();
        if ( g_dwImeProperty & IME_PROP_AT_CARET )
            return 0;
        break;

    case WM_IME_ENDCOMPOSITION:
        m_bComposing = 0;
        if ( !(g_dwImeProperty & IME_PROP_AT_CARET) )
            break;
        m_bShowCompositionTarget = 0;
        if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_OTHER )
            memcpy(m_szText, m_szSaved, kTextCopyBytes);
        return 0;

    case WM_IME_COMPOSITION:
        if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_CHT )
            PositionImeCandidateWindow();
        if ( OnImeComposition(lParam) )
            SyncTextFromBuffer();
        if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_CHT )
            return 0;
        if ( g_dwImeProperty & IME_PROP_AT_CARET )
            return 0;
        break;

    case WM_COMMAND:
        if ( HIWORD(wParam) == EN_CHANGE )
            return 1;
        break;

    case WM_IME_NOTIFY:
        if ( wParam == IMN_OPENCANDIDATE )
            PositionImeCandidateWindow();
        break;

    case WM_CUT:
    case WM_COPY:
        if ( m_dwStyle & NIFWND_STYLE_PASSWORD )
            return 0;
        break;

    case WM_PASTE:
    case WM_UNDO:
        return 0;
    }
    return CallWindowProcA(m_pfnEditWndProc, hWnd, nMsg, wParam, lParam);
}

// slot 17 (0x47BE10)
char CNIFEdit::DispatchInputTree(MSG* pMsg)
{
    RECT rcWindow;   // {x, y, cx, cy}
    GetRect(&rcWindow);
    const int nLeft = rcWindow.left;
    const int nTop = rcWindow.top;
    const int nRight = rcWindow.left + rcWindow.right;
    const int nBottom = rcWindow.top + rcWindow.bottom;
    if ( m_dwEditStyle & EDIT_STYLE_SYSKEYS )
    {
        if ( pMsg->message == WM_SYSKEYDOWN || pMsg->message == WM_SYSKEYUP )
            pMsg->message -= WM_SYSKEYDOWN - WM_KEYDOWN;
    }

    bool bSync = false;
    switch ( pMsg->message )
    {
    case WM_LBUTTONDOWN:
    {
        const int nHitRight = HasEditStyle(EDIT_STYLE_MULTILINE) ? nRight - kScrollBarWidth : nRight;
        if ( pMsg->pt.x >= nLeft && pMsg->pt.x <= nHitRight && pMsg->pt.y >= nTop && pMsg->pt.y <= nBottom )
        {
            if ( HasEditStyle(EDIT_STYLE_READ_ONLY) )
                return 0;
            SetFocusWindow();
            return 1;
        }
        CGWnd* pFocus = CGWnd::GetFocusWindow();
        if ( pFocus && pFocus->GetWindowId() == GetWindowId() )
        {
            ::SetFocus(GetGameWindow());
            GetParent()->SetFocusWindow();
        }
        return 0;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        if ( pMsg->pt.x < nLeft || pMsg->pt.x > nRight || pMsg->pt.y < nTop || pMsg->pt.y > nBottom )
        {
            // Without a focus window there is nothing to leave (the original reads through NULL).
            CGWnd* pFocus = CGWnd::GetFocusWindow();
            if ( pFocus && pFocus->GetWindowId() == GetWindowId() )
            {
                ::SetFocus(GetGameWindow());
                GetParent()->SetFocusWindow();
                g_pMainFrame->m_pProcess->CGWnd::DispatchInputTree(pMsg);
            }
        }
        return 1;

    case WM_MOUSEMOVE:
        if ( !g_pControler->IsMouseButtonDown(1) )
            return 0;
        ::SetFocus(GetGameWindow());
        GetParent()->SetFocusWindow();
        return 0;

    case WM_KEYDOWN:
        switch ( pMsg->wParam )
        {
        case VK_END:
            if ( m_bPlaceholder )
                SetHighlighted(0);
            if ( m_nCursor != m_nLength )
            {
                m_nCursor = m_nLength;
                m_nCaret = m_nLength;
                RefreshImeText();
                bSync = true;
            }
            break;
        case VK_HOME:
            if ( m_bPlaceholder )
                SetHighlighted(0);
            if ( m_nCursor )
            {
                m_nCaret = 0;
                m_nCursor = 0;
                bSync = true;
            }
            break;
        case VK_LEFT:
            if ( m_bPlaceholder )
                SetHighlighted(0);
            if ( m_nCursor )
            {
                m_nCursor -= GetCharacterWidth(m_nCursor - 1);
                m_nCaret = m_nCursor;
                RefreshImeText();
                bSync = true;
            }
            break;
        case VK_RIGHT:
            if ( m_bPlaceholder )
                SetHighlighted(0);
            if ( m_nCursor != m_nLength )
            {
                m_nCursor += GetCharacterWidth(m_nCursor);
                m_nCaret = m_nCursor;
                RefreshImeText();
                bSync = true;
            }
            break;
        case VK_DELETE:
            if ( m_bPlaceholder )
            {
                ClearTextBuffer();
                m_szText[0] = 0;
                bSync = true;
            }
            else if ( m_nCursor != m_nLength )
            {
                const int nWidth = GetCharacterWidth(m_nCursor);
                memcpy(&m_szText[m_nCursor], &m_szText[m_nCursor + nWidth],
                       (m_nLength - m_nCursor - nWidth) * sizeof(wchar_t));
                m_nLength -= nWidth;
                m_szText[m_nLength] = 0;
                bSync = true;
            }
            break;
        }
        break;

    case WM_KEYUP:
        break;

    case WM_CHAR:
        switch ( pMsg->wParam )
        {
        case VK_BACK:
        {
            if ( m_dwEditStyle & EDIT_STYLE_READ_ONLY )
                break;
            ClearPlaceholder();
            if ( (GetEditStyle() & EDIT_STYLE_NUMERIC) && m_nCursor <= 1 )
            {
                wchar_t szZero[kNumberBufferChars];
                swprintf_s(szZero, kNumberBufferChars, L"%I64d", 0LL);
                SetText(szZero);
                m_strMultiByte.clear();
                break;
            }
            if ( !m_nCursor )
                break;
            const int nWidth = GetCharacterWidth(m_nCursor - 1);
            memcpy(&m_szText[m_nCursor - nWidth], &m_szText[m_nCursor], (m_nLength - m_nCursor) * sizeof(wchar_t));
            m_nLength -= nWidth;
            m_nCursor -= nWidth;
            m_nCaret -= nWidth;
            m_szText[m_nLength] = 0;
            bSync = true;
            break;
        }

        case VK_TAB:
        case VK_ESCAPE:
            if ( !HasEditStyle(EDIT_STYLE_NOTIFY_KEYS) )
                break;
            GetParent()->BubbleMessage(0, pMsg->message << 16, pMsg, NULL);
            return 1;

        case VK_RETURN:
            if ( !(m_dwEditStyle & EDIT_STYLE_READ_ONLY) && (m_dwEditStyle & EDIT_STYLE_MULTILINE) )
            {
                // A line break at the caret.
                const int nSize = (int)m_wstrText.size();
                if ( m_nLastCaretIndex <= nSize && m_nMaxLength > nSize )
                {
                    LWString strText = m_wstrText.substr(0, m_nLastCaretIndex);
                    LWString strTail = m_wstrText.substr(m_nLastCaretIndex, nSize);
                    strText.append(1, L'\n');
                    strText.append(strTail, 0, LWString::npos);
                    ++m_nLastCaretIndex;
                    SetText(strText.c_str());
                }
                return 1;
            }
            if ( !HasEditStyle(EDIT_STYLE_NOTIFY_KEYS) )
                break;
            GetParent()->BubbleMessage(0, pMsg->message << 16, pMsg, NULL);
            m_strMultiByte.clear();
            return 1;

        default:
        {
            // A character (one byte of the IME code page) at the cursor.
            DWORD dwMultiByte = (DWORD)pMsg->wParam;
            if ( dwMultiByte < 0x20 )
                break;
            ClearPlaceholder();
            if ( (GetEditStyle() & EDIT_STYLE_NUMERIC) && (dwMultiByte < L'0' || dwMultiByte > L'9') )
                break;
            wchar_t wch = 0;
            MultiByteToWideChar(g_nImeCodePage, 0, reinterpret_cast<LPCSTR>(&dwMultiByte), 1, &wch, 2);
            if ( !wch )
                return 0;   // (the original logs "WChar == 0 : %d" through a no-op)
            if ( m_nLength > kBufferFullLength )
                ClearTextBuffer();
            if ( m_nMaxBytes == -1 )
            {
                if ( (int)m_wstrText.size() >= m_nMaxLength )
                    return 1;
            }
            else if ( (int)m_strMultiByte.size() >= m_nMaxBytes )
            {
                return 1;
            }
            wchar_t szTail[TEXT_BUFFER_CHARS];
            memcpy(szTail, &m_szText[m_nCursor], (m_nLength - m_nCursor) * sizeof(wchar_t));
            m_szText[m_nCursor] = wch;
            memcpy(&m_szText[m_nCursor + 1], szTail, (m_nLength - m_nCursor) * sizeof(wchar_t));
            ++m_nLength;
            ++m_nCursor;
            ++m_nCaret;
            m_szText[m_nLength] = 0;
            wcscpy_s(m_szSaved, TEXT_BUFFER_CHARS, m_szText);
            bSync = true;
            break;
        }
        }
        break;

    default:
        return 1;
    }

    if ( bSync )
        SyncTextFromBuffer();
    if ( HasEditStyle(EDIT_STYLE_NOTIFY_ALL) )
        GetParent()->BubbleMessage(0, pMsg->message << 16, pMsg, NULL);
    return 1;
}

// slot 13 (0x47B5B0)
int CNIFEdit::DispatchEnabledPhases()
{
    RECT rcWindow;   // {x, y, cx, cy}
    GetRect(&rcWindow);
    SetNIFClippedViewport(&rcWindow);
    RECT rcContent;   // {x, y, cx, cy}
    GetContentRectangle(&rcContent);
    m_fTextLeft = (float)rcContent.left;
    m_fTextTop = (float)rcContent.top;
    m_fTextRight = (float)(rcContent.left + rcContent.right);
    m_fTextBottom = (float)(rcContent.top + rcContent.bottom);
    // (The original copies the window text into a local string it never reads.)

    const float fTextWidth = (float)m_font.m_nTextWidth;
    const short nTextHeight = m_font.m_nTextHeight;
    const float fTextHeight = (float)nTextHeight;

    // The text rect, aligned in the content rect.
    switch ( m_layoutValue1 )
    {
    case 0:
        m_fTextRight = m_fTextLeft + fTextWidth;
        break;
    case 1:
        m_fTextLeft = (float)((m_fTextRight - m_fTextLeft - fTextWidth) * 0.5 + m_fTextLeft);
        m_fTextRight = m_fTextLeft + fTextWidth;
        break;
    case 2:
        m_fTextLeft = (float)(m_fTextRight - fTextWidth - 2.0);
        break;
    }
    switch ( m_layoutValue2 )
    {
    case 0:
        m_fTextBottom = fTextHeight + m_fTextTop;
        break;
    case 1:
        m_fTextTop = (float)(0.5 * (m_fTextBottom - m_fTextTop - fTextHeight) + m_fTextTop);
        m_fTextBottom = fTextHeight + m_fTextTop;
        break;
    case 2:
        m_fTextTop = m_fTextBottom - fTextHeight;
        break;
    }

    // A single-line text wider than the box is moved left so that its end shows; nShift is how far.
    int nShift = 0;
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) )
    {
        m_fTextTop = m_fTextTop - (float)((m_font.m_nLineSpacing + m_font.m_pFont->pointSize) * m_pScrollBar->m_nPos);
    }
    else
    {
        const float fVisibleWidth = (float)(rcContent.right - 5);
        if ( fVisibleWidth < fTextWidth )
        {
            const int nOldLeft = (int)m_fTextLeft;
            m_fTextRight = fVisibleWidth + (float)rcContent.left;
            m_fTextLeft = m_fTextRight - fTextWidth;
            nShift = (int)(m_fTextLeft - (float)nOldLeft);
        }
    }

    // The caret: one line of the font high, 2 pixels wide.
    float fCaretLeft = m_fTextLeft;
    float fCaretTop = m_fTextTop;
    if ( nTextHeight == 0 )
    {
        if ( m_layoutValue2 == 1 )
            fCaretTop = (float)(unsigned int)(rcContent.top + ((unsigned int)(rcContent.bottom - m_font.GetFaceHeight() - 2) >> 1));
        else if ( m_layoutValue2 == 2 )
            m_fTextTop = m_fTextBottom - (float)m_font.m_pFont->pointSize;
    }
    CNGFontTexture::SExtent16 extent;
    m_font.MeasureText(&extent, GetCaretIndex(1));
    fCaretLeft = (float)extent.cx + fCaretLeft;
    fCaretTop = (float)extent.cy + fCaretTop;
    const float fCaretBottom = (float)((float)reinterpret_cast<SNGFont*>(m_fontContextHandle)->pointSize + fCaretTop + 2.0);
    float fCaretRight = (float)(fCaretLeft + 2.0);

    // A text scrolled left of the box follows a caret that comes within 40 pixels of the left edge.
    const float fContentLeft = (float)rcContent.left;
    if ( m_fTextLeft < fContentLeft && (float)(rcContent.left + kCaretScrollMargin) >= fCaretLeft )
    {
        const float fToEdge = fContentLeft - m_fTextLeft;
        const float fToMargin = (float)(fContentLeft - fCaretLeft + 40.0);
        const float fScroll = fToMargin <= fToEdge ? fToMargin : fToEdge;
        fCaretLeft = fCaretLeft + fScroll;
        fCaretRight = fScroll + fCaretRight;
        m_fTextLeft = m_fTextLeft + fScroll;
        m_fTextRight = fScroll + m_fTextRight;
    }

    CNIFWnd::DispatchEnabledPhases();

    if ( m_bCaretVisible && IsFocused() && !HasEditStyle(EDIT_STYLE_NO_INPUT) )
    {
        const DWORD dwCaretColor = m_font.m_dwDefaultColor;
        SScreenColorVertex aVertices[4];
        aVertices[0].x = fCaretLeft;   aVertices[0].y = fCaretTop;
        aVertices[1].x = fCaretRight;  aVertices[1].y = fCaretTop;
        aVertices[2].x = fCaretRight;  aVertices[2].y = fCaretBottom;
        aVertices[3].x = fCaretLeft;   aVertices[3].y = fCaretBottom;
        for ( int i = 0; i < 4; ++i )
        {
            aVertices[i].z = 1.0f;
            aVertices[i].rhw = 0.1f;
            aVertices[i].dwColor = dwCaretColor;
        }
        g_RStateMgr.SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        g_RStateMgr.SetTexture(0, NULL);
        ApplyTextRenderState(0);
        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertices, sizeof(SScreenColorVertex));
        RestoreTextRenderState();
    }

    // The IME composition underlines (an IME that leaves the composition to the box).
    POINT ptWindow;
    GetPosition(&ptWindow);
    if ( m_bComposing && (g_dwImeProperty & IME_PROP_AT_CARET) && g_NInterfaceResource.m_byImeLanguage != IME_LANGUAGE_OTHER )
    {
        POINT ptStart;
        GetCharacterPosition(&ptStart, m_nCursor);
        int nLineLeft = ptStart.x + nShift;
        const int nFontHeight = m_font.m_pFont->tm[0].tmHeight;
        if ( g_NInterfaceResource.m_byImeLanguage == IME_LANGUAGE_JAPANESE )
        {
            // One line per clause: dashes for input, a thick bar for the converted target, a plain
            // line for the others.
            for ( const DWORD* pClause = m_adwCompositionClause; *pClause != (DWORD)m_nCompositionAttrs; ++pClause )
            {
                POINT ptEnd;
                GetCharacterPosition(&ptEnd, m_nCursor + pClause[1]);
                const int nLineRight = ptEnd.x + nShift;
                const int nLineY = ptEnd.y + nFontHeight;
                const BYTE byAttr = m_abCompositionAttr[*pClause];
                if ( byAttr == COMPOSITION_ATTR_INPUT )
                    DrawDottedUnderline(nLineLeft, nLineY, nLineRight - 1);
                else if ( byAttr == COMPOSITION_ATTR_TARGET )
                    DrawFilledRectangle(nLineLeft, nLineY, nLineRight - 1, nLineY + 1);
                else
                    DrawLine(kCompositionLineColor, nLineLeft, nLineY, nLineRight - 1, nLineY, 1.0f);
                nLineLeft = nLineRight;
            }
        }
        else
        {
            POINT ptEnd;
            GetCharacterPosition(&ptStart, m_nCursor);
            GetCharacterPosition(&ptEnd, m_nCursor + m_nCompositionBytes / 2);
            const int nLineY = ptStart.y + nFontHeight + ptWindow.y;
            DrawLine(kCompositionTargetColor, nLineLeft, nLineY, ptEnd.x - ptStart.x + nLineLeft, nLineY, 1.0f);
        }
    }
    if ( m_bShowCompositionTarget )
        m_font.Render((int)m_fTextLeft, (int)m_fTextTop, m_nTargetStart, m_nTargetEnd);

    // The whole back buffer again.
    D3DVIEWPORT9 viewport;
    viewport.X = 0;
    viewport.Y = 0;
    viewport.Width = g_nBackBufferWidth;
    viewport.Height = g_nBackBufferHeight;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    g_RStateMgr.m_pDevice->SetViewport(&viewport);
    return 0;
}
