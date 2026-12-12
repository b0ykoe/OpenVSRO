#include "CIFEdit.h"
#include "ScreenPrimitives.h"                  // DrawScreenFilledRect (0x842230)
#include "CGFontTexture.h"                      // the text layout of the box (CTextBoard::FontTexture)
#include "CNGFontCharManager.h"                 // SNGFont (the font record behind a font handle)
#include "CIFVerticalScroll.h"                  // the multi-line box's scroll bar
#include "CGFXMainFrame.h"                      // g_pMainFrame: the game window, the current process
#include "CProcess.h"                           // the current process (a click outside the box)
#include "CControler.h"                         // g_pControler: the game's input handling
#include "CGame.h"                              // g_Game.m_settings.dwLanguage
#include "SIFColorVertex.h"                     // the caret quad
#include "IFDrawHelpers.h"                      // the cached FVF / texture binds, the render-state flush
#include "StringConvert.h"                      // WideToMulti / MultiToWide
#include "SGWndRuntimeClass.h"
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include <algorithm>                            // std::remove
#include <stdio.h>                              // vswprintf_s / swprintf_s / swscanf_s
#include <stdarg.h>                             // va_list
#include <string.h>                             // memcpy / memmove / memset / wcslen / wcscpy_s
#include <new>                                  // placement new
#include "CRStateMgr.h"                      // g_RStateMgr (0x01112428)

// --- runtime-class records ---
// 0x00EE9540 (registered at 0xD6A710): "CIFEdit", sizeof 0xB480, base CIFStatic.
SGWndRuntimeClass g_CIFEditRuntimeClass("CIFEdit", CIFEdit::CreateObject, CIFEdit::DestroyObject,
                                        &g_CIFStaticRuntimeClass, sizeof(CIFEdit), 0);

// 0xD9ADE4: the CIFEdit message map {base map 0xD9E6CC (CIFWnd's), entries 0xEB5D00}: 0x4006 -> OnMove
// (0x634C80), 0x4008 -> OnFocusChanged (0x634CB0), command 2 from control 1 -> OnScrollBarCommand
// (0x634D10); filled by the dynamic initializer 0xD6A740.
BEGIN_MSGMAP(CIFEdit, CIFWnd)
    MSGMAP_ENTRY(0x4006, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CIFEdit::OnMove)           // 0x634C80
    MSGMAP_ENTRY(0x4008, 0x0, 0, 0, MSGSIG_V_WPARAM_LPARAM, CIFEdit::OnFocusChanged)   // 0x634CB0
    MSGMAP_ENTRY(0x2, 0x1, 1, 1, MSGSIG_V_MESSAGE_HWND, CIFEdit::OnScrollBarCommand)   // 0x634D10
END_MSGMAP()

DWORD CIFEdit::s_dwLastEditStyle = 0;   // 0x00EE9538
int   CIFEdit::s_bSyncingText = 0;      // 0x00EE953C

DWORD g_dwImeProperty = 0;              // 0x0110F9C0
UINT  g_nImeCodePage = 0;               // 0x0110F9C4
int   g_nImeLanguage = 0;               // 0x0110F9C8

// --- foreign functions (thiscall members modelled as typed pointers; the first parameter is ECX) ------

// Free functions (unported).
#include "TextUtil.h"   // FormatInt / FormatInt64Grouped / WStringLessNoCase
// 0x841F30: a screen-space line in a colour.
extern void DrawScreenLine(int x1, int y1, int x2, int y2, DWORD dwColor, float fZ);
#include "ScreenPrimitives.h"   // DrawSegmentedHorizontalLine (0x842090)

namespace
{
    const DWORD   kPlaceholderTextColor  = 0xFF3B457A;   // SetFontOption of a placeholder box
    const DWORD   kCompositionLineColor  = 0xFF969696;
    const DWORD   kCompositionTargetColor = 0xFFFFFFFF;
    const int     kDefaultMaxLength      = 512;
    const UINT    kMaxLengthLimit        = 0x1000;
    const int     kBufferFullLength      = 4095;
    const __int64 kNumberLimit           = 999999999999999999LL;
    const int     kScrollBarWidth        = 16;
    const int     kScrollBarInset        = 48;           // the bar is 48 pixels shorter than the box
    const UINT    kCaretBlinkRate        = 5;            // CETime frames per second
    const int     kCaretScrollMargin     = 40;           // pixels kept left of the caret
    const size_t  kNumberBufferChars     = 0x100;
    const size_t  kFormatBufferChars     = 0x1000;
    const UINT    kMaxNumberDigits       = 18;
    const UINT    kImeComposeLength      = 0x2002;       // ImmGetCompositionStringW buffer bytes
    const UINT    kImeAttrLength         = 0x1001;
    const UINT    kImeClauseLength       = 0x4004;
    const DWORD   kTextCopyBytes         = 0x2001;       // the original's odd byte count (one wchar short)

    // The code pages of g_nImeLanguage 0..3 (0x00EB5CC8; entry 0 is not used: GetACP).
    const UINT kImeCodePages[4] = { 949, 936, 950, 932 };

    enum
    {
        IME_LANGUAGE_OTHER       = 0,
        IME_LANGUAGE_CHS         = 1,
        IME_LANGUAGE_CHT         = 2,
        IME_LANGUAGE_JAPANESE    = 3,
        GAME_LANGUAGE_NO_IME     = 4,    // SClientSettings::dwLanguage with the IME off
        COMPOSITION_ATTR_INPUT   = 0,    // ATTR_INPUT
        COMPOSITION_ATTR_TARGET  = 1,    // ATTR_TARGET_CONVERTED
        IFWND_STYLE_PASSWORD     = 0x02, // CIFWnd::m_dwStyle: mask the text
        IFWND_STYLE_NO_FOCUS     = 0x10,
        CONTROL_SCROLL_BAR       = 1,
        NOTIFY_TEXT_CHANGED      = 2,
        WND_MSG_STYLE_CHANGED    = 0x400B,
    };

    // Strip the thousands separators of a grouped number.
    void RemoveGroupSeparators(LWString& str)
    {
        str.erase(std::remove(str.begin(), str.end(), L','), str.end());
    }

    // 0x6362D0 (index name TruncateStringDbcsSafe): cut *pstr to nMaxBytes without splitting a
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

    // 0x636BD0 (index name GetClipboardText): the Unicode text of the clipboard, empty when none.
    LWString GetClipboardText()
    {
        LWString strText;
        if ( IsClipboardFormatAvailable(CF_UNICODETEXT) && OpenClipboard(g_pMainFrame->GetHWnd()) )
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
}

// 0x635390
DWORD UpdateImeLayoutInfo(HKL hKeyboardLayout)
{
    if ( !hKeyboardLayout )
        hKeyboardLayout = GetKeyboardLayout(0);
    switch ( LOWORD((DWORD_PTR)hKeyboardLayout) )
    {
    case MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL):   // 0x404
        g_nImeLanguage = IME_LANGUAGE_CHT;
        g_nImeCodePage = kImeCodePages[IME_LANGUAGE_CHT];
        break;
    case MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT):              // 0x411
        g_nImeLanguage = IME_LANGUAGE_JAPANESE;
        g_nImeCodePage = kImeCodePages[IME_LANGUAGE_JAPANESE];
        break;
    case MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED):    // 0x804
        g_nImeLanguage = IME_LANGUAGE_CHS;
        g_nImeCodePage = kImeCodePages[IME_LANGUAGE_CHS];
        break;
    default:                                                      // Korean (0x412) included
        g_nImeLanguage = IME_LANGUAGE_OTHER;
        g_nImeCodePage = GetACP();
        break;
    }
    g_dwImeProperty = ImmGetProperty(hKeyboardLayout, IGP_PROPERTY);
    return g_dwImeProperty;
}

// 0x635CC0
CIFEdit::CIFEdit()   // : CIFStatic() (0x64D5F0); m_caretTimer (0xBA9CC0), m_strMultiByte empty
{
    m_layoutValue1 = 0;
    SetCanFocus(1);
    m_dwEditStyle = 0;
    s_dwLastEditStyle = 0;
    m_nMaxNumber = -1;
    m_nMaxBytes = -1;
    m_nMinNumber = 0;
    m_bClampMax = 0;
    m_bClampMin = 0;
    m_bPlaceholder = 0;
    m_nMaxLength = kDefaultMaxLength;
    m_pScrollBar = NULL;
    m_nLastCaretIndex = 0;
    m_hSavedImc = NULL;
    m_hEdit = NULL;   // (left unset by the original until OnCreate)
    m_nCaret = 0;
    m_nCursor = 0;
    m_nLength = 0;
    memset(m_szText, 0, sizeof(m_szText));
    m_bComposing = 0;
    m_bShowCompositionTarget = 0;
    m_nCompositionBytes = 0;
    m_b460 = 1;
    m_bIsNT = GetVersion() < 0x80000000;
    OnInputLanguageChanged(NULL);
}

// 0x635C10 (scalar deleting 0x635E10, CTextBoard thunk 0x635CA0)
CIFEdit::~CIFEdit()
{
    // m_strMultiByte, m_caretTimer, then ~CIFStatic (0x64D690) - implicit.
}

// 0x635E30
CIFEdit* CIFEdit::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CIFEdit));
    if ( !pBlock )
        return NULL;
    return new (pBlock) CIFEdit();
}

// 0x634B70
void CIFEdit::DestroyObject(CIFEdit* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1.
    if ( pObject )
    {
        pObject->~CIFEdit();
        MemCacheFree(pObject);
    }
}

// slot 0 (0x635C90)
void* CIFEdit::GetClassMetadataAddress()
{
    return &g_CIFEditRuntimeClass;
}

// slot 1 (0x635CB0): the dword at record+0x0C (0xEE954C).
int CIFEdit::GetClassMetadataValue()
{
    return (int)g_CIFEditRuntimeClass.pParent;
}

// slot 3 (0x634BA0)
void* CIFEdit::GetSharedDispatchMetadata()
{
    return &g_CIFEditMessageMap;
}

// slot 10 (0x637A60)
char CIFEdit::OnCreate(int nParam)
{
    m_hEdit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE, -100, -100, 200, 14,
                              g_pMainFrame->GetHWnd(), NULL, NULL, NULL);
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
    if ( g_Game.m_settings.dwLanguage == GAME_LANGUAGE_NO_IME && !m_hSavedImc )
        m_hSavedImc = ImmAssociateContext(m_hEdit, NULL);
    m_caretTimer.SetFrameRate(kCaretBlinkRate);
    m_bCaretVisible = 0;
    return CIFStatic::OnCreate(nParam);
}

// slot 11 (0x634BB0)
char CIFEdit::OnDestroy()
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

// slot 12 (0x635530)
void CIFEdit::UpdateChildrenAndOrder()
{
    int nCaretIndex = GetCaretIndex(1);
    if ( nCaretIndex != m_nLastCaretIndex )
    {
        m_nLastCaretIndex = nCaretIndex;
        EnsureCaretVisible();
    }
    if ( m_caretTimer.Update() )
        m_bCaretVisible = !m_bCaretVisible;
    CIFWnd::UpdateChildrenAndOrder();
}

// slot 19 (0x634BF0)
void CIFEdit::OnWndMessage(const MSG* pMsg)
{
    if ( pMsg->message == WND_MSG_STYLE_CHANGED && (m_dwStyle & IFWND_STYLE_PASSWORD) )
        SetWindowLongA(m_hEdit, GWL_STYLE, GetWindowLongA(m_hEdit, GWL_STYLE) | ES_PASSWORD);
    CIFStatic::OnWndMessage(pMsg);
}

// slot 46 (0x634DA0)
const wchar_t* CIFEdit::GetText()
{
    return m_szText;
}

// slot 49 (0x634D30)
char CIFEdit::SetTextFormatted(const wchar_t* pszFormat, ...)
{
    wchar_t szBuffer[kFormatBufferChars];
    va_list args;
    va_start(args, pszFormat);
    vswprintf_s(szBuffer, kFormatBufferChars, pszFormat, args);
    va_end(args);
    SetText(szBuffer);
    return 1;
}

// slot 52 (0x635B70)
char CIFEdit::SetNumberTextGrouped(__int64 nValue, int /*nUnused*/)
{
    LWString strNumber;
    FormatInt64Grouped(&strNumber, nValue, 3, NULL);
    SetText(strNumber.c_str());
    return 1;
}

// CTextBoard slot 4 (0x6356C0)
void CIFEdit::DrawText()
{
    // (The original reads the laid-out text size for an EDIT_STYLE_NO_ARROWS box and drops it.)
    ApplyTextureFactor(0);
    FontTexture().DrawTextAt((int)m_fTextLeft, (int)m_fTextTop, 0xFF);
    RestoreTextureAlphaModes();
}

// 0x634C80
int CIFEdit::OnMove(int /*wParam*/, int /*lParam*/)
{
    RebuildGeometry();
    return 1;
}

// 0x634CB0
int CIFEdit::OnFocusChanged(int wParam, int /*lParam*/)
{
    // (The original logs "SetFocus %d" / "ReleaseFocus %d" with the control id through a no-op.)
    if ( wParam && !HasStyle(IFWND_STYLE_NO_FOCUS) )
        ::SetFocus(m_hEdit);
    return 1;
}

// 0x634D10
void CIFEdit::OnScrollBarCommand(int /*wParam*/, int /*lParam*/)
{
}

// 0x635070
HIMC CIFEdit::SetEditStyle(DWORD dwStyle)
{
    HIMC hResult = (HIMC)dwStyle;
    m_dwEditStyle = dwStyle;
    s_dwLastEditStyle = dwStyle;
    if ( (m_dwEditStyle & EDIT_STYLE_MULTILINE) && !m_pScrollBar )
    {
        // Along the right edge, 16 pixels from the top, 48 pixels shorter than the box: {x, y, cx, cy}.
        RECT rcBar = { m_nExtentX - kScrollBarWidth, kScrollBarWidth, kScrollBarWidth, m_nExtentY - kScrollBarInset };
        m_pScrollBar = static_cast<CIFVerticalScroll*>(CGWnd::CreateWnd(this, &g_CIFVerticalScrollRuntimeClass, &rcBar,
                                                                   CONTROL_SCROLL_BAR, 0));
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
    else if ( g_Game.m_settings.dwLanguage != GAME_LANGUAGE_NO_IME && m_hSavedImc )
    {
        hResult = ImmAssociateContext(m_hEdit, m_hSavedImc);
        m_hSavedImc = NULL;
    }
    return hResult;
}

// 0x635190
DWORD CIFEdit::RemoveEditStyle(DWORD dwStyle)
{
    if ( m_dwEditStyle & dwStyle )
        m_dwEditStyle ^= dwStyle;
    s_dwLastEditStyle = dwStyle;
    return m_dwEditStyle;
}

// 0x634F80
UINT CIFEdit::SetMaxLength(UINT nLength)
{
    if ( nLength > kMaxLengthLimit )
        nLength = kMaxLengthLimit;
    else if ( nLength == 0 )
        nLength = 1;
    // The original stores the limit in m_nMaxBytes (+0x3FC), the IME-code-page byte limit the
    // character input and the name checks count; m_nMaxLength keeps its default.
    m_nMaxBytes = (int)nLength;
    return nLength;
}

// 0x634EE0
void CIFEdit::SetNumericLowerBound(__int64 nMin)
{
    m_nMinNumber = nMin > -kNumberLimit ? nMin : -kNumberLimit;
}

// 0x634F20
void CIFEdit::SetMaxNumber(__int64 nMax)
{
    m_nMaxNumber = nMax < kNumberLimit ? nMax : kNumberLimit;
}

// 0x634EA0
bool CIFEdit::IsFocused()
{
    return ::GetFocus() == m_hEdit && CGWnd::GetFocusWindow() == this;
}

// 0x634C50
int CIFEdit::GetCaretIndex(int bWithComposition) const
{
    int nIndex = m_nCaret;
    if ( bWithComposition && m_bComposing )
        ++nIndex;
    return nIndex;
}

// 0x635030
void CIFEdit::SetHighlighted(unsigned char bHighlighted)
{
    m_bPlaceholder = bHighlighted;
    SetFontOption(bHighlighted ? kPlaceholderTextColor : 0);
}

// 0x6351B0
void CIFEdit::SetWidth(int nWidth)
{
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) )
        nWidth -= kScrollBarWidth;
    FontTexture().SetMaxWidth(nWidth);
}

// 0x634DF0
void CIFEdit::EnsureCaretVisible()
{
    if ( !m_pScrollBar )
        return;
    CGFontTexture& font = FontTexture();
    const int nLineHeight = font.m_nLineSpacing + font.GetFont()->pointSize;
    const int nVisibleLines = (m_nExtentY + font.m_nLineSpacing) / nLineHeight;
    if ( font.GetLineCount() <= nVisibleLines )
        return;
    CGFontTexture::SExtent16 extent;
    font.MeasureText(&extent, m_nLastCaretIndex);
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

// The scroll range block of SetText (0x635EA0) and SyncTextFromBuffer (0x636330).
void CIFEdit::UpdateScrollRange()
{
    CGFontTexture& font = FontTexture();
    const int nLineHeight = font.m_nLineSpacing + font.GetFont()->pointSize;
    const int nVisibleLines = (m_nExtentY + font.m_nLineSpacing) / nLineHeight;
    const int nHiddenLines = font.GetLineCount() - nVisibleLines;
    if ( nHiddenLines < 1 )
    {
        m_pScrollBar->SetPos(0);
        m_pScrollBar->SetChildrenEnabled(0);
        return;
    }
    m_pScrollBar->SetChildrenEnabled(1);
    const float fTrackLength = (float)(m_nExtentY - kScrollBarInset);
    if ( nHiddenLines != m_pScrollBar->m_nMax )
    {
        const int nPos = m_pScrollBar->m_nPos;
        m_pScrollBar->Initialize((short)(int)fTrackLength, 0, nHiddenLines, 1);
        m_pScrollBar->SetPos(nPos);
        EnsureCaretVisible();
    }
}

// 0x635580
POINT* CIFEdit::GetCharacterPosition(POINT* pOut, int nIndex)
{
    RECT rcClient;   // {x, y, cx, cy}
    GetClientAreaRect(&rcClient);
    const int nRight = rcClient.left + rcClient.right;
    const int nBottom = rcClient.top + rcClient.bottom;
    CGFontTexture& font = FontTexture();
    const int nTextWidth = font.GetTextWidth();
    const int nTextHeight = font.GetTextHeight();

    // The text rect alignment of CIFStatic (layout value 1: horizontal, 2: vertical; other values
    // leave the coordinate as it was).
    switch ( m_layoutValue1 )
    {
    case 0: pOut->x = rcClient.left; break;
    case 1: pOut->x = rcClient.left + (nRight - nTextWidth - rcClient.left) / 2; break;
    case 2: pOut->x = nRight - nTextWidth; break;
    }
    switch ( m_layoutValue2 )
    {
    case 0: pOut->y = rcClient.top; break;
    case 1: pOut->y = rcClient.top + (nBottom - nTextHeight - rcClient.top) / 2; break;
    case 2: pOut->y = nBottom - nTextHeight; break;
    }

    int nScrolled = 0;
    if ( HasEditStyle(EDIT_STYLE_MULTILINE) )
    {
        nScrolled = m_pScrollBar->m_nPos * (font.m_nLineSpacing + font.GetFont()->pointSize);
    }
    CGFontTexture::SExtent16 extent;
    font.MeasureText(&extent, nIndex);
    pOut->y += extent.cy;
    pOut->x += extent.cx;
    if ( m_pScrollBar )
        pOut->y -= nScrolled;
    return pOut;
}

// 0x635460
int CIFEdit::GetCharacterWidth(int nIndex) const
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

// 0x6354E0
void CIFEdit::ClearTextBuffer()
{
    memset(m_szText, 0, sizeof(m_szText));
    m_nCaret = 0;
    m_nCursor = 0;
    m_nLength = 0;
}

// 0x635720
void CIFEdit::ClearPlaceholder()
{
    if ( m_bPlaceholder )
    {
        SetText(L"");
        SetHighlighted(0);
    }
}

// 0x6352A0
int CIFEdit::InsertCompositionText(int* pnInserted)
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

// 0x6354B0
void CIFEdit::ReleaseImeContext()
{
    HIMC hImc = ImmGetContext(m_hEdit);
    if ( hImc )
        ImmReleaseContext(m_hEdit, hImc);
}

// 0x635750
void CIFEdit::RefreshImeText()
{
    // The copy of the text up to the caret is made and dropped (nothing reads it).
    wchar_t* pszCopy = new wchar_t[m_nCaret + 1];
    HideCaret(m_hEdit);
    memcpy(pszCopy, m_szText, m_nCaret * sizeof(wchar_t));
    pszCopy[m_nCaret] = 0;
    ShowCaret(m_hEdit);
    if ( !(g_dwImeProperty & IME_PROP_AT_CARET) )
        ReleaseImeContext();
    delete[] pszCopy;
}

// 0x6357E0
void CIFEdit::BeginImeComposition()
{
    if ( m_nLength >= kBufferFullLength )
        ClearTextBuffer();
    memcpy(m_szSaved, m_szText, kTextCopyBytes);
}

// 0x635820
int CIFEdit::OnImeComposition(WPARAM /*wParam*/, LPARAM lParam)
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
        if ( g_nImeLanguage != IME_LANGUAGE_OTHER )
        {
            if ( lParam & GCS_COMPATTR )
                m_nCompositionAttrs = ImmGetCompositionStringW(hImc, GCS_COMPATTR, m_abCompositionAttr, kImeAttrLength);
            if ( lParam & GCS_CURSORPOS )
                m_nCompositionCursor = ImmGetCompositionStringW(hImc, GCS_CURSORPOS, NULL, 0);
            if ( lParam & GCS_COMPCLAUSE )
                ImmGetCompositionStringW(hImc, GCS_COMPCLAUSE, m_adwCompositionClause, kImeClauseLength);
            if ( g_nImeLanguage == IME_LANGUAGE_CHT || g_nImeLanguage == IME_LANGUAGE_CHS )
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
            if ( g_nImeLanguage == IME_LANGUAGE_JAPANESE )
                m_nCaret = m_nCursor + m_nCompositionBytes / 2;
            else if ( g_nImeLanguage != IME_LANGUAGE_OTHER )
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

// 0x635A70
void CIFEdit::OnInputLanguageChanged(HKL hKeyboardLayout)
{
    UpdateImeLayoutInfo(hKeyboardLayout);
    RefreshImeText();
}

// 0x635A90
void CIFEdit::PositionImeCandidateWindow()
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
    if ( g_nImeLanguage == IME_LANGUAGE_JAPANESE )
        GetCharacterPosition(&ptTarget, m_nCursor + m_nCompositionCursor);
    else
        GetCharacterPosition(&ptTarget, m_nTargetStart);
    const int nFontHeight = FontTexture().GetFont()->tm[0].tmHeight;
    candidate.ptCurrentPos.x = ptTarget.x + 100;
    candidate.ptCurrentPos.y = ptCaret.y + nFontHeight + 102;
    candidate.rcArea.left = candidate.ptCurrentPos.x;
    candidate.rcArea.top = candidate.ptCurrentPos.y - nFontHeight;
    candidate.rcArea.right = candidate.ptCurrentPos.x + 20;
    candidate.rcArea.bottom = candidate.ptCurrentPos.y;
    ImmSetCandidateWindow(hImc, &candidate);
    ImmReleaseContext(m_hEdit, hImc);
}

// slot 45 (0x635EA0)
char CIFEdit::SetText(const wchar_t* pszText)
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
        FontTexture().SetAllColorSlots(dwColor);
    }
    CIFWnd::SetText(strText.c_str());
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

// 0x636330
void CIFEdit::SyncTextFromBuffer()
{
    m_strMultiByte.clear();
    if ( !m_hEdit || (GetEditStyle() & EDIT_STYLE_READ_ONLY) )
        return;

    wchar_t* pszText = m_szText;
    s_bSyncingText = 1;
    const int nLength = (int)wcslen(m_szText);
    wchar_t szMasked[TEXT_BUFFER_CHARS];
    if ( HasStyle(IFWND_STYLE_PASSWORD) )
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
        CIFWnd::SetText(pszText);

    if ( !HasEditStyle(EDIT_STYLE_NUMERIC) )
    {
        CIFWnd::SetText(pszText);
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
            if ( (nValue > GetMaxNumber() || wcslen(pszText) > kMaxNumberDigits) && m_bClampMax )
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
                CIFEdit::SetText(szNumber);
            }
            else
            {
                CIFWnd::SetText(pszText);
            }
        }
        else if ( !m_bPlaceholder )
        {
            m_wstrText.assign(L"0");
            CIFEdit::SetText(L"0");
        }
        else
        {
            CIFWnd::SetText(pszText);
        }
    }

    EnsureCaretVisible();
    GetParent()->BubbleMessage(GetControlId(), NOTIFY_TEXT_CHANGED, NULL, NULL);
    s_bSyncingText = 0;
}

// 0x636920
__int64 CIFEdit::GetNumericValue()
{
    LWString strText(GetText());
    if ( HasEditStyle(EDIT_STYLE_GROUPED) && HasEditStyle(EDIT_STYLE_NUMERIC) )
    {
        RemoveGroupSeparators(strText);
        wchar_t szDigits[TEXT_BUFFER_CHARS];
        swprintf_s(szDigits, TEXT_BUFFER_CHARS, L"%s", strText.c_str());
        strText.assign(szDigits);
    }
    if ( strText.empty() )
        return 0;
    __int64 nValue = 0;
    swscanf_s(strText.c_str(), L"%I64d", &nValue);
    return nValue;
}

// 0x637A30
LRESULT CALLBACK CIFEdit::StaticWndProc(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    CIFEdit* pEdit = reinterpret_cast<CIFEdit*>(GetWindowLongPtrA(hWnd, GWLP_USERDATA));
    return pEdit->EditWndProc(hWnd, nMsg, wParam, lParam);
}

// 0x636CD0
LRESULT CIFEdit::EditWndProc(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    switch ( nMsg )
    {
    case WM_SETFOCUS:
        if ( m_bPlaceholder )
            SetFontOption(kPlaceholderTextColor);
        break;

    case WM_KILLFOCUS:
    {
        if ( m_bPlaceholder )
            SetHighlighted(0);
        HIMC hImc = ImmGetContext(m_hEdit);
        if ( hImc )
        {
            if ( m_bComposing && g_nImeLanguage != IME_LANGUAGE_OTHER )
                ImmNotifyIME(hImc, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
            ImmReleaseContext(m_hEdit, hImc);
        }
        break;
    }

    case WM_INPUTLANGCHANGE:
        OnInputLanguageChanged((HKL)lParam);
        break;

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
        if ( (m_dwStyle & IFWND_STYLE_PASSWORD) && wParam != VK_RETURN && wParam != VK_TAB )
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
        HideCompositionTarget();
        if ( g_nImeLanguage == IME_LANGUAGE_OTHER )
            memcpy(m_szText, m_szSaved, kTextCopyBytes);
        return 0;

    case WM_IME_COMPOSITION:
        if ( g_nImeLanguage == IME_LANGUAGE_CHT )
            PositionImeCandidateWindow();
        if ( OnImeComposition(wParam, lParam) )
            SyncTextFromBuffer();
        if ( g_nImeLanguage == IME_LANGUAGE_CHT )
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

    case WM_PASTE:
    case WM_UNDO:
        return 0;
    }
    return CallWindowProcA(m_pfnEditWndProc, hWnd, nMsg, wParam, lParam);
}

// slot 17 (0x637290)
char CIFEdit::DispatchInputTree(MSG* pMsg)
{
    const int nLeft = m_nPosX;
    const int nTop = m_nPosY;
    const int nRight = m_nPosX + m_nExtentX;
    const int nBottom = m_nPosY + m_nExtentY;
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
            SetFocusWindow();
            return 1;
        }
        CGWnd* pFocus = CGWnd::GetFocusWindow();
        if ( pFocus && pFocus->GetWindowId() == GetWindowId() )
        {
            ::SetFocus(g_pMainFrame->GetHWnd());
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
                ::SetFocus(g_pMainFrame->GetHWnd());
                GetParent()->SetFocusWindow();
                g_pMainFrame->m_pProcess->CGWnd::DispatchInputTree(pMsg);
            }
        }
        return 1;

    case WM_MOUSEMOVE:
        if ( g_pControler->IsMouseButtonDown(1) )
        {
            ::SetFocus(g_pMainFrame->GetHWnd());
            GetParent()->SetFocusWindow();
        }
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
            }
            else
            {
                if ( !HasEditStyle(EDIT_STYLE_NOTIFY_KEYS) )
                    break;
                GetParent()->BubbleMessage(0, pMsg->message << 16, pMsg, NULL);
                m_strMultiByte.clear();
            }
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
            MultiByteToWideChar(g_nImeCodePage, 0, reinterpret_cast<LPCSTR>(&dwMultiByte), 1, &wch, 1);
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

// slot 13 (0x637B70)
int CIFEdit::DispatchEnabledPhases()
{
    RECT rcWindow;   // {x, y, cx, cy}
    GetRect(&rcWindow);
    SetClippedViewport(&rcWindow);
    RECT rcClient;   // {x, y, cx, cy}
    GetClientAreaRect(&rcClient);
    m_fTextLeft = (float)rcClient.left;
    m_fTextTop = (float)rcClient.top;
    m_fTextRight = (float)(rcClient.left + rcClient.right);
    m_fTextBottom = (float)(rcClient.top + rcClient.bottom);
    // (The original copies the window text into a local string it never reads.)

    CGFontTexture& font = FontTexture();
    const float fTextWidth = (float)font.GetTextWidth();
    const short nTextHeight = font.GetTextHeight();
    const float fTextHeight = (float)nTextHeight;

    // The text rect, aligned in the client rect.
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
        m_fTextTop = m_fTextTop - (float)((font.m_nLineSpacing + font.GetFont()->pointSize) * m_pScrollBar->m_nPos);
    }
    else
    {
        const float fVisibleWidth = (float)(rcClient.right - 5);
        if ( fVisibleWidth < fTextWidth )
        {
            const int nOldLeft = (int)m_fTextLeft;
            m_fTextRight = fVisibleWidth + (float)rcClient.left;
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
            fCaretTop = (float)(unsigned int)(rcClient.top + ((unsigned int)(rcClient.bottom - font.GetFontVariant() - 2) >> 1));
        else if ( m_layoutValue2 == 2 )
            m_fTextTop = m_fTextBottom - (float)font.GetFont()->pointSize;
    }
    CGFontTexture::SExtent16 extent;
    font.MeasureText(&extent, GetCaretIndex(1));
    fCaretLeft = (float)extent.cx + fCaretLeft;
    fCaretTop = (float)extent.cy + fCaretTop;
    const float fCaretBottom = (float)((float)reinterpret_cast<SNGFont*>(m_fontContextHandle)->pointSize + fCaretTop + 2.0);
    float fCaretRight = (float)(fCaretLeft + 2.0);

    // A text scrolled left of the box follows a caret that comes within 40 pixels of the left edge.
    const float fClientLeft = (float)rcClient.left;
    if ( m_fTextLeft < fClientLeft && (float)(rcClient.left + kCaretScrollMargin) >= fCaretLeft )
    {
        const float fToEdge = fClientLeft - m_fTextLeft;
        const float fToMargin = (float)(fClientLeft - fCaretLeft + 40.0);
        const float fScroll = fToMargin <= fToEdge ? fToMargin : fToEdge;
        fCaretLeft = fCaretLeft + fScroll;
        fCaretRight = fScroll + fCaretRight;
        m_fTextLeft = m_fTextLeft + fScroll;
        m_fTextRight = fScroll + m_fTextRight;
    }

    CIFWnd::DispatchEnabledPhases();

    if ( m_bCaretVisible && IsFocused() && !HasEditStyle(EDIT_STYLE_NO_INPUT) )
    {
        const DWORD dwCaretColor = font.m_dwDefaultColor;
        SIFColorVertex aVertices[4];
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
        g_RStateMgr.SetFVF(SIFColorVertex::FVF);
        g_RStateMgr.SetTexture(0, NULL);
        ApplyTextureFactor(0);
        g_RStateMgr.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, aVertices, sizeof(SIFColorVertex));
        RestoreTextureAlphaModes();
    }

    // The IME composition underlines (an IME that leaves the composition to the box).
    const int nWindowTop = m_nPosY;
    if ( m_bComposing && (g_dwImeProperty & IME_PROP_AT_CARET) && g_nImeLanguage != IME_LANGUAGE_OTHER )
    {
        POINT ptStart;
        GetCharacterPosition(&ptStart, m_nCursor);
        int nLineLeft = ptStart.x + nShift;
        const int nFontHeight = font.GetFont()->tm[0].tmHeight;
        if ( g_nImeLanguage == IME_LANGUAGE_JAPANESE )
        {
            // One line per clause: thin dashes for input, a thick bar for the converted target,
            // a plain line for the others.
            for ( const DWORD* pClause = m_adwCompositionClause; *pClause != (DWORD)m_nCompositionAttrs; ++pClause )
            {
                POINT ptEnd;
                GetCharacterPosition(&ptEnd, m_nCursor + pClause[1]);
                const int nLineRight = ptEnd.x + nShift;
                const int nLineY = ptEnd.y + nFontHeight;
                const BYTE byAttr = m_abCompositionAttr[*pClause];
                if ( byAttr == COMPOSITION_ATTR_INPUT )
                    DrawSegmentedHorizontalLine(nLineLeft, nLineY, nLineRight - 1, 4, kCompositionLineColor);
                else if ( byAttr == COMPOSITION_ATTR_TARGET )
                    DrawScreenFilledRect(nLineLeft, nLineY, nLineRight - 1, nLineY + 1, kCompositionTargetColor);
                else
                    DrawScreenLine(nLineLeft, nLineY, nLineRight - 1, nLineY, kCompositionLineColor, 1.0f);
                nLineLeft = nLineRight;
            }
        }
        else
        {
            POINT ptEnd;
            GetCharacterPosition(&ptStart, m_nCursor);
            GetCharacterPosition(&ptEnd, m_nCursor + m_nCompositionBytes / 2);
            const int nLineY = ptStart.y + nFontHeight + nWindowTop;
            DrawScreenLine(nLineLeft, nLineY, ptEnd.x - ptStart.x + nLineLeft, nLineY, kCompositionTargetColor, 1.0f);
        }
    }
    if ( m_bShowCompositionTarget )
        font.Render((int)m_fTextLeft, (int)m_fTextTop, m_nTargetStart, m_nTargetEnd);

    RestoreFullViewport();
    return 0;
}
