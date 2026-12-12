#pragma once

#include <stddef.h>           // offsetof
#include "BSLib/PoolStl.h"    // LList, LWString
#include "CIFWnd.h"
#include "SWhisperLine.h"

struct SGWndRuntimeClass;
class CIFTextBox;
class CIFEdit;
class CIFStatic;
class CIFSelectableArea;
class CIFVerticalScroll;
class CIFChatModeViewer;
class CIFWhisperList;

// CIFChatViewer (RTTI .?AVCIFChatViewer@@, IFChatViewer.cpp): the chat window (interface control 1):
// five chat boards (CIFTextBox: all / party / guild / union / training camp) behind five tab buttons,
// the input line with its sent-message history, the whisper list, the chat mode menu, a vertical
// scroll bar and the "cannot chat" cooldown label (resinfo\ifchatviewer.txt, section "Create"). The
// window height cycles through 7 modes (0: collapsed to the input line). sizeof 0x4CC (the factory
// CreateObject 0x7AF5C0 allocates 1228 bytes). Runtime-class record 0xEEC168 (registered at 0xD71870,
// deleter 0x7A97D0), base CIFWnd.
//
// Primary vtable 0xDBBA44 (CIFWnd's 49 slots + 2 new); overrides:
//   0 0x7AA620 GetClassMetadataAddress   1 0x7AA640 GetClassMetadataValue   2 0x7AB900 ~CIFChatViewer
//   3 0x7A9960 GetSharedDispatchMetadata 4 0x7A9970 ReturnMinusOneForArgument (tab ids 100..104 -> 100)
//   5 0x7A9F70 OnTimer                  10 0x7AB920 OnCreate           13 0x7A99A0 DispatchEnabledPhases
//  23 0x7A9B60 SetVisible              36 0x7A9A00 OnMouseWheel
//  new: 49 0x7AAA50 AppendWideText  50 0x7AC940 AppendAnsiText
// Secondary (CTextBoard, 0xDBB9FC): only slot 0 0x7AA630 (dtor thunk).
// Message map 0xDBB6F0 (entries 0xEBEB88, filled by 0xD71880): OnKeyDownSubmitChat 0x7AD400,
// TogglePinned 0x7A99B0, ToggleWhisperList 0x7A99D0, CycleChatHeight 0x7AC2A0, OnChatTabClicked
// 0x7AC2D0, OnChatLineClicked 0x7AC310 (the five boards), ToggleModeViewer 0x7A9F10.
class CIFChatViewer : public CIFWnd
{
public:
    // --- CIFWnd slot overrides ---
    // slot 0 (0x7AA620): the CIFChatViewer runtime-class record (0xEEC168).
    virtual void* GetClassMetadataAddress();
    // slot 1 (0x7AA640): the record's +0x0C dword (0xEEC174, its base-class link).
    virtual int GetClassMetadataValue();
    // slot 2: real destructor 0x7AA530 (scalar deleting 0x7AB900 frees through MemCacheFree).
    virtual ~CIFChatViewer();
    // slot 3 (0x7A9960): the message map 0xDBB6F0.
    virtual void* GetSharedDispatchMetadata();
    // slot 4 (0x7A9970): the tab ids 100..104 share the handler entry of 100; else -1.
    virtual int ReturnMinusOneForArgument(void* pId);
    // slot 5 (0x7A9F70): timer 82, once a second: "cannot chat (n)" on the cooldown label; at the end
    // the input is cleared and enabled again.
    virtual void OnTimer(DWORD dwTimerId);
    // slot 10 (0x7AB920): the layout, the tab buttons, the boards, the mode menu lines, the tooltips;
    // tab 0 selected. AL=1.
    virtual char OnCreate(int nParam);
    // slot 13 (0x7A99A0): CIFWnd's draw.
    virtual int DispatchEnabledPhases();
    // slot 23 (0x7A9B60): the auto-off button (control 12) follows, then CIFWnd's.
    virtual int SetVisible(unsigned char bVisible);
    // slot 36 (0x7A9A00): the wheel scrolls the boards. 1.
    virtual int OnMouseWheel(int nKeys, int nDelta, int x, int y);

    // --- new virtual slots 49-50 ---
    // slot 49 (0x7AAA50): a wide line on the "all" board in dwColor.
    virtual void AppendWideText(const wchar_t* pszText, DWORD dwColor, DWORD dwMaskValue);
    // slot 50 (0x7AC940): a narrow line on the "all" board in dwColor.
    virtual void AppendAnsiText(const char* pszText, DWORD dwColor, DWORD dwMaskValue);

public:
    // 0x7AD2D0
    CIFChatViewer();

    // 0x7AF5C0: factory create entry of the runtime-class record: MemCacheAlloc(0x4CC) + ctor; NULL
    // when the allocation fails.
    static CIFChatViewer* CreateObject();
    // 0x7A97D0: deleting destructor (slot 2, flags 1) on a non-null object.
    static void DestroyObject(CIFChatViewer* pObject);

    // --- message-map handlers ---
    // 0x7A99B0: pin / unpin the window.
    void TogglePinned();
    // 0x7A99D0: show / hide the whisper list (control 51).
    void ToggleWhisperList();
    // 0x7A9F10: show / hide the chat mode menu (control 42) and place it above control 7.
    void ToggleModeViewer();
    // 0x7AC2A0: the next height mode (0..6), the layout, the menu position.
    void CycleChatHeight();
    // 0x7AC2D0: the clicked tab button's board; else the input gets the focus.
    void OnChatTabClicked();
    // 0x7AC310: a click on a board line: the sender name before ':' (without a known "(...)" tag)
    // starts a whisper to it.
    void OnChatLineClicked(const int* pInfo, const void* pArgument);
    // 0x7AD400: the keys of the input line (Enter sends, Esc leaves, Tab is eaten): the first character
    // selects the chat type ($ # @ / % &), lines without a prefix count for the anti-spam cooldown, the
    // "/" lines run ProcessChatCommand; afterwards the input keeps the prefix of the type / board.
    int  OnKeyDownSubmitChat(int nKey, int nParam2, int nParam3);

    // --- window state ---
    // 0x7A9A40: the keyboard focus back to the game window and the parent.
    void RestoreGameFocus();
    // 0x7A9A80: bCollapsed: the tab buttons and pages hide (else they show, with the current tab's page).
    void SetCollapsed(BYTE bCollapsed);
    // 0x7A9B90
    CIFEdit* GetInputEdit() { return m_pInputEdit; }
    // 0x7A9A70 (inline): the input line gets the focus.
    void FocusInput();
    // 0x7A9BB0: the input waits nSeconds (timer 82).
    void StartChatCooldown(int nSeconds);
    // 0x7A9BD0: show / hide the input controls (with the boards when the window is not collapsed).
    void ShowChatViewerControls(BYTE bShow);
    // 0x7A9D00 (inline)
    BYTE IsPinned() const { return m_bPinned; }
    // 0x7A9D10: (x, y) is on the window or the whisper list, or the input has the focus.
    bool ContainsScreenPoint(int x, int y);
    // 0x7A9D60: the chat mode menu above control 7.
    void PositionModeViewer();
    // 0x7AA690: board nTab becomes the shown one (its tab selected, its page shown, its prefix in the
    // input).
    void SelectChatTab(int nTab);
    // 0x7AAC20: the window, boards, scroll bar and input placed for the height mode.
    void UpdateLayout();

    // --- chat lines ---
    // 0x7AA2B0: the last whisper target.
    LWString GetLastWhisperTarget();
    // 0x7AB230: "$name message" split into the name and the message (asserts the '$').
    static SWhisperLine SeparateWhisperName(LWString strLine);
    // 0x7AB470: the input starts a whisper to *pName (not to the player himself).
    void SetWhisperPrefix(const LWString* pName);
    // 0x7AB5C0: the last whisper target (not the player himself).
    void UpdateWhisperTarget(const LWString* pName);
    // 0x7ACA30: a chat line of type nType: on the "all" board (line ids 1..251; type 255 without) and
    // on the board of its channel; types 2 / 3 / 10 / 255 also go to the four channel boards.
    void AppendChatMessage(int nType, DWORD dwColor, const wchar_t* pszText, int nUnused, DWORD dwMaskValue);
    // 0x7ACFD0: a whisper partner: into the whisper list, the last target.
    void RememberWhisperTarget(const LWString* pName);
    // 0x7ADF70: the "/" chat commands (trade, party, return scrolls, COS, friend / guild invite, block,
    // reply, whisper); true when one was carried out.
    bool ProcessChatCommand(const wchar_t* pszLine);

    enum
    {
        TAB_COUNT          = 5,
        TIMER_COOLDOWN     = 82,
        HEIGHT_MODE_COUNT  = 7,     // 0 (collapsed) .. 6
        CONTROL_AUTO_OFF   = 12,
    };

public:
    LList<LWString>::Type           m_listHistory;          // +0x36C sent lines
    LList<LWString>::Type::iterator m_itHistory;            // +0x378 the history cursor
    LWString                        m_astr380[4];           // +0x380 (OnKeyDownSubmitChat)
    BYTE                            m_byRecentSendCount;    // +0x3F0 anti-spam: lines sent recently (max 6)
    BYTE                            m_abyPad3F1[3];         // +0x3F1
    int                             m_nCooldownSeconds;     // +0x3F4 StartChatCooldown (ctor 10)
    BYTE                            m_bCanChat;             // +0x3F8 0 during the cooldown
    BYTE                            m_abyPad3F9[3];         // +0x3F9
    DWORD                           m_adwSendTimes[7];      // +0x3FC anti-spam: the last send times
    BYTE                            m_abyLineSeq[TAB_COUNT];// +0x418 line ids per board (1..251)
    BYTE                            m_abyPad41D[3];         // +0x41D
    int                             m_nCurrentTab;          // +0x420
    BYTE                            m_byChatMode;           // +0x424 the message type of the input prefix
    BYTE                            m_abyPad425[3];         // +0x425
    int                             m_nHeightMode;          // +0x428 0 .. 6 (ctor 2)
    int                             m_nVisibleRows;         // +0x42C 4 * m_nHeightMode (ctor 8)
    BYTE                            m_abyUnused430[0x14];   // +0x430 (not accessed)
    CIFWnd*                         m_pAutoOffButton;       // +0x444 control 12
    CIFWnd*                         m_pWhisperListButton;   // +0x448 control 14
    CIFTextBox*                     m_pCurrentBoard;        // +0x44C
    CIFTextBox*                     m_apBoards[TAB_COUNT];  // +0x450 controls 16..19, 30
    CIFWnd*                         m_pSettingButton;       // +0x464 control 15
    CIFStatic*                      m_pCooldownLabel;       // +0x468 control 52
    DWORD                           m_adw46C[3];            // +0x46C (ctor 0)
    CIFWnd*                         m_apTabPages[TAB_COUNT];// +0x478 controls 20, 22, 21, 23, 31
    BYTE                            m_bPinned;              // +0x48C
    BYTE                            m_abyPad48D[3];         // +0x48D
    CIFWnd*                         m_pModeButton;          // +0x490 control 41
    CIFChatModeViewer*              m_pModeViewer;          // +0x494 control 42
    CIFWhisperList*                 m_pWhisperList;         // +0x498 control 51
    CIFVerticalScroll*              m_pScrollBar;           // +0x49C control 24
    CIFEdit*                        m_pInputEdit;           // +0x4A0 control 11
    CIFSelectableArea**             m_ppTabButtons;         // +0x4A4 operator new array (ids 100..104)
    DWORD                           m_dw4A8;                // +0x4A8 (ctor 0)
    BYTE                            m_bCollapsed;           // +0x4AC SetCollapsed (ctor 1)
    BYTE                            m_abyPad4AD[3];         // +0x4AD
    LWString                        m_strLastWhisperTarget; // +0x4B0

private:
    CIFChatViewer(const CIFChatViewer&);            // not defined
    CIFChatViewer& operator=(const CIFChatViewer&); // not defined
};

// VC++ 2005 layout: C_ASSERT(sizeof(CIFChatViewer) == 0x4CC);
C_ASSERT(offsetof(CIFChatViewer, m_listHistory)          == 0x36C);
C_ASSERT(offsetof(CIFChatViewer, m_itHistory)            == 0x378);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_astr380)              == 0x380);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_byRecentSendCount)    == 0x3F0);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_nCooldownSeconds)     == 0x3F4);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_bCanChat)             == 0x3F8);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_adwSendTimes)         == 0x3FC);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_abyLineSeq)           == 0x418);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_nCurrentTab)          == 0x420);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_byChatMode)           == 0x424);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_nHeightMode)          == 0x428);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pAutoOffButton)       == 0x444);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pCurrentBoard)        == 0x44C);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_apBoards)             == 0x450);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pSettingButton)       == 0x464);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pCooldownLabel)       == 0x468);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_apTabPages)           == 0x478);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_bPinned)              == 0x48C);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pModeButton)          == 0x490);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pWhisperList)         == 0x498);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_pInputEdit)           == 0x4A0);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_ppTabButtons)         == 0x4A4);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_bCollapsed)           == 0x4AC);
// VC++ 2005 layout: C_ASSERT(offsetof(CIFChatViewer, m_strLastWhisperTarget) == 0x4B0);

// 0x00EEC168: the CIFChatViewer runtime-class record (defined in CIFChatViewer.cpp).
extern SGWndRuntimeClass g_CIFChatViewerRuntimeClass;
