#include "CGWndBase.h"
#include "BSLib/BSDebug.h"   // BSAssertDialog (0x49E490)
#include "CGWnd.h"                              // the CGWnd helpers the base calls on `this`
#include "SGWndRuntimeClass.h"
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include <new>                                  // placement new
#include <intrin.h>                             // __debugbreak

// The owned child list at +0x78 is a real pooled LList<CGWndBase*> member (see CGWndBase.h), so the
// original's intrusive-list allocate/link/erase/fault thunks are the inlined operations of that
// member. The base reaches CGWnd's helpers (HitTestPoint, BubbleMessage, SendCommandMessage,
// ReleaseCapture) and CGWnd's slot 37 on `this`: every live CGWndBase is a CGWnd (the class note).


// CGWndBase runtime-class record (built by the unported class-registration code).
// 0x0110F630 (registered at 0xD78CF0): "CGWndBase", sizeof 0x84, base CObjChild.
SGWndRuntimeClass g_CGWndBaseRuntimeClass("CGWndBase", CGWndBase::CreateObject, CGWndBase::DestroyObject,
                                          &g_CObjChildRuntimeClass, sizeof(CGWndBase), 0);

LList<CGWndBase*>::Type CGWndBase::s_topLevelWindows;   // 0x0110F618
int CGWndBase::s_nInputConsumed = 0;                    // 0x0110F610
int CGWndBase::s_nInputSkipOnce = 0;                    // 0x0110F614

// The CGWnd view of a base window (every live CGWndBase is a CGWnd; see the class note).
static CGWnd* AsWnd(CGWndBase* pWnd)
{
    return static_cast<CGWnd*>(pWnd);
}

// 0xB8FCD0
CGWndBase::CGWndBase()   // : CObjChild() runs first (installs the base vptr, builds the timer table)
{
    // The CGWndBase vptr install at +0x00 is compiler-emitted; m_children self-constructs empty. Field
    // stores mirror the original; the gate bytes +0x60..+0x64, reorder rank +0x29 and anchor offsets
    // +0x72/+0x74 are deliberately left untouched (exact - CGWnd's ctor supplies the gates).
    m_byReorderKind = 0;
    m_nActive = 1;
    m_pParent = 0;
    m_nControlId = 0;
    m_hgWnd = 0;
    m_byTopLevel = 0;
    m_pTopLevelWindows = 0;
    m_dwCreateParam = 0;
    m_wAnchorMode = 0;
    m_nPosX = 0;
    m_nPosY = 0;
    m_nExtentX = 0;
    m_nExtentY = 0;
    m_nListLockWrite = 0;
    m_nListLockRead = 0;

    int hitAdjustZero[4] = { 0, 0, 0, 0 };
    SetHitAdjust(hitAdjustZero);
}

// 0xB912C0
CGWndBase::~CGWndBase()   // ~CObjChild() runs after this body (base dtor, exact)
{
    // The CGWndBase vptr reinstall at entry is compiler-emitted.
    if ( m_byTopLevel )
    {
        // Unlink this window from the process-global top-level list (first match only).
        for ( LList<CGWndBase*>::Type::iterator it = s_topLevelWindows.begin();
              it != s_topLevelWindows.end(); ++it )
        {
            if ( *it == this )
            {
                s_topLevelWindows.erase(it);
                break;
            }
        }
    }

    // CGWnd::DestroyWnd clears the window id before the destroy entry runs.
    if ( m_hgWnd && !BSAssertDialog(75, ".\\gwndbase.cpp", "!m_hgWnd") )
        __debugbreak();

    // The owned child list frees its own nodes in the implicit m_children destructor that runs next; it
    // holds child pointers only, so the child windows themselves are not freed here (as in the original).
}

// 0xB8FDB0
CGWndBase* CGWndBase::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CGWndBase));
    if ( !pBlock )
        return NULL;
    return new (pBlock) CGWndBase();
}

// 0xB8F850
void CGWndBase::DestroyObject(CGWndBase* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1: virtual destruction,
    // then MemCacheFree of the block.
    if ( pObject )
    {
        pObject->~CGWndBase();
        MemCacheFree(pObject);
    }
}

// 0xB8FD90 (slot 0)
void* CGWndBase::GetClassMetadataAddress()
{
    return &g_CGWndBaseRuntimeClass;
}

// 0xB8FDA0 (slot 1): the dword at record+0x0C (0x0110F63C).
int CGWndBase::GetClassMetadataValue()
{
    return (int)g_CGWndBaseRuntimeClass.pParent;
}

// 0xB90A80 (slot 7)
int CGWndBase::AppendChildReference(CGWndBase* pChild)
{
    m_children.push_back(pChild);
    return 0;   // original EAX was the list count-adjust residue (incidental, unused by callers)
}

// 0xB90AC0 (slot 8)
void* CGWndBase::PrependChildReference(CGWndBase* pChild)
{
    m_children.push_front(pChild);
    return &m_children.front();   // original returned the new node's back-link (incidental residue)
}

// 0xB913D0 (slot 9)
void CGWndBase::RemoveChildReference(CGWndBase* pChild)
{
    LockChildList(2);
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        if ( *it == pChild )
        {
            m_children.erase(it);     // removes the first match only; the size drops with it
            break;
        }
    }
    UnlockChildList(2);
}

// 0xB8F1F0 (slot 10)
char CGWndBase::OnCreate(int /*nParam*/)
{
    return 1;
}

// 0xB8F200 (slot 11)
char CGWndBase::OnDestroy()
{
    return 1;
}

// 0xB92070 (slot 12)
void CGWndBase::UpdateChildrenAndOrder()
{
    if ( !m_bVisible )
        return;

    UpdateChildrenAndOrder();          // slot 12 via [vptr+0x30]: the per-window update hook

    // Two function-local static scratch maps rank -> window (0x0110F65C for the tail requests, kind 1;
    // 0x0110F650 for the head requests, kind 2), guarded by bits 1/2 of 0x0110F668, freed at exit.
    // Multimaps: two requests of one rank (the byte rank wraps) both come back, in request order
    // (the original's maps keep only the later window and drop the earlier one from the list).
    static LMultiMap<int, CGWndBase*>::Type s_tailRequests;
    static LMultiMap<int, CGWndBase*>::Type s_headRequests;
    s_tailRequests.clear();
    s_headRequests.clear();

    // 1) Pull every alive child with a pending request out of the list, keyed by its request rank.
    LList<CGWndBase*>::Type::iterator it = m_children.begin();
    while ( it != m_children.end() )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && (pChild->m_byReorderKind == 1 || pChild->m_byReorderKind == 2) )
        {
            LMultiMap<int, CGWndBase*>::Type& requests =
                (pChild->m_byReorderKind == 1) ? s_tailRequests : s_headRequests;
            pChild->m_byReorderKind = 0;
            LockChildList(2);
            it = m_children.erase(it);
            UnlockChildList(2);
            requests.insert(LMultiMap<int, CGWndBase*>::Type::value_type(pChild->m_byReorderRank, pChild));
        }
        else
        {
            ++it;
        }
    }

    // 2) Re-insert in rank order: tail requests appended (the last request ends topmost), head
    // requests pushed to the front (the last request ends bottom-most).
    LockChildList(2);
    for ( LMultiMap<int, CGWndBase*>::Type::iterator req = s_tailRequests.begin(); req != s_tailRequests.end(); ++req )
        m_children.push_back(req->second);
    for ( LMultiMap<int, CGWndBase*>::Type::iterator req = s_headRequests.begin(); req != s_headRequests.end(); ++req )
        m_children.push_front(req->second);
    UnlockChildList(2);

    // 3) Recurse (non-virtually) into the alive non-top-level children, then the top-level list.
    LockChildList(1);
    for ( it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && !pChild->m_byTopLevel )
            pChild->CGWndBase::UpdateChildrenAndOrder();
    }
    UnlockChildList(1);

    if ( m_pTopLevelWindows )
    {
        LList<CGWndBase*>::Type& topLevel = *m_pTopLevelWindows;
        for ( it = topLevel.begin(); it != topLevel.end(); ++it )
            (*it)->CGWndBase::UpdateChildrenAndOrder();
    }
}

#pragma warning(push)
#pragma warning(disable: 4700 4701)   // the closed-gate path returns EAX untouched (original)
// 0xB8F210 (slot 13)
int CGWndBase::DispatchEnabledPhases()
{
    if ( m_bVisible && m_byPhaseGate )
    {
        this->DispatchEnabledPhases();     // slot 13 via [vptr+0x34]: self-recurses on a bare base
        this->OnPhaseMiddle();             // slot 14 via [vptr+0x38]
        return this->OnPhaseLast();        // slot 15 via [vptr+0x3C], tail
    }
    int residue;
    return residue;
}
#pragma warning(pop)

// 0xB8F240 (slot 14), raw body C3 - no-op, EAX untouched.
#ifdef _WIN64
int CGWndBase::OnPhaseMiddle() { return 0; }
#else
__declspec(naked) int CGWndBase::OnPhaseMiddle()
{
    __asm { ret }
}
#endif

// 0xB8F250 (slot 15), raw body C3 - no-op, EAX untouched.
#ifdef _WIN64
int CGWndBase::OnPhaseLast() { return 0; }
#else
__declspec(naked) int CGWndBase::OnPhaseLast()
{
    __asm { ret }
}
#endif

// 0xB8F260 (slot 16): tail jump to the base DispatchEnabledPhases body (static, not a virtual call).
int CGWndBase::DispatchEnabledPhasesAlias()
{
    return CGWndBase::DispatchEnabledPhases();
}

// 0xB8F380 (slot 18)
char CGWndBase::RejectMessageArgument(const MSG* /*pMsg*/)
{
    return 0;
}

// 0xB8F3C0 (slot 19), raw body C2 04 00 - no-op with one argument, EAX untouched.
#ifdef _WIN64
void CGWndBase::OnWndMessage(const MSG* /*pMsg*/) {}
#else
__declspec(naked) void CGWndBase::OnWndMessage(const MSG* /*pMsg*/)
{
    __asm { ret 4 }
}
#endif

// 0xB90C00 (slot 20): byte-identical to RequestTailReorderAlternate (0xB90BD0).
char CGWndBase::RequestTailReorder()
{
    unsigned char rank = m_pParent->GetMaxPendingReorderRank();
    if ( !m_byReorderKind || rank != m_byReorderRank )
        m_byReorderRank = ++rank;
    m_byReorderKind = 1;
    return (char)rank;
}

// 0xB8F500 (slot 23)
int CGWndBase::SetVisible(unsigned char bVisible)
{
    m_bVisible = bVisible;
    if ( !bVisible )
        AsWnd(this)->ReleaseCapture();
    return AsWnd(this)->SendCommandMessage(0x4004, bVisible, 0);
}

// 0xB8F270
void CGWndBase::LockChildList(char byMask)
{
    if ( (byMask & 1) != 0 )
    {
        if ( m_nListLockWrite && !BSAssertDialog(276, ".\\gwndbase.cpp", "m_lnListLockWrite == 0") )
            __debugbreak();
        ++m_nListLockRead;
    }
    if ( (byMask & 2) != 0 )
    {
        if ( m_nListLockWrite && !BSAssertDialog(283, ".\\gwndbase.cpp", "m_lnListLockWrite == 0") )
            __debugbreak();
        if ( m_nListLockRead && !BSAssertDialog(284, ".\\gwndbase.cpp", "m_lnListLockRead == 0") )
            __debugbreak();
        ++m_nListLockWrite;
    }
}

// 0xB8F300
void CGWndBase::UnlockChildList(char byMask)
{
    if ( (byMask & 1) != 0 )
    {
        if ( !m_nListLockRead && !BSAssertDialog(294, ".\\gwndbase.cpp", "m_lnListLockRead") )
            __debugbreak();
        --m_nListLockRead;
    }
    if ( (byMask & 2) != 0 )
    {
        if ( !m_nListLockWrite && !BSAssertDialog(301, ".\\gwndbase.cpp", "m_lnListLockWrite") )
            __debugbreak();
        --m_nListLockWrite;
    }
}

// 0xB8F440
int CGWndBase::SetHitAdjust(const int* pAdjust)
{
    m_hitAdjust[0] = pAdjust[0];
    m_hitAdjust[1] = pAdjust[1];
    m_hitAdjust[2] = pAdjust[2];
    m_hitAdjust[3] = pAdjust[3];
    return pAdjust[3];
}

// 0xB90B00
CGWnd* CGWndBase::GetChildById(int nControlId)
{
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && pChild->m_nControlId == nControlId )
        {
            UnlockChildList(1);
            return AsWnd(pChild);
        }
    }
    UnlockChildList(1);
    return NULL;
}

// 0xB90B70
unsigned char CGWndBase::GetMaxPendingReorderRank()
{
    unsigned char maxRank = 0;
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && pChild->m_byReorderKind && maxRank < pChild->m_byReorderRank )
            maxRank = pChild->m_byReorderRank;
    }
    UnlockChildList(1);
    return maxRank;
}

// 0xB90BD0
char CGWndBase::RequestTailReorderAlternate()
{
    unsigned char rank = m_pParent->GetMaxPendingReorderRank();
    if ( !m_byReorderKind || rank != m_byReorderRank )
        m_byReorderRank = ++rank;
    m_byReorderKind = 1;
    return (char)rank;
}

// 0xB90C30
char CGWndBase::RequestHeadReorder()
{
    unsigned char rank = m_pParent->GetMaxPendingReorderRank();
    if ( !m_byReorderKind || rank != m_byReorderRank )
        m_byReorderRank = ++rank;
    m_byReorderKind = 2;
    return (char)rank;
}

// 0xB90C60 (also reached through the stdcall forwarder 0xB90DB0)
int CGWndBase::TranslateSubtree(int dx, int dy)
{
    m_nPosX += dx;
    m_nPosY += dy;
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && !pChild->m_byTopLevel )
            pChild->TranslateSubtree(dx, dy);
    }
    UnlockChildList(1);
    AsWnd(this)->SendCommandMessage(0x4006, 0, 0);
    AsWnd(this)->OnGeometryChanged();      // CGWnd slot 37 via [vptr+0x94]
    return 0;   // original EAX: residue of the slot-37 call (void hook)
}

// 0xB90CF0 (also reached through the stdcall forwarder 0xB90D90)
int CGWndBase::SetPosition(int newX, int newY)
{
    int dy = newY - m_nPosY;
    int dx = newX - m_nPosX;
    m_nPosY = newY;
    m_nPosX = newX;
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && !pChild->m_byTopLevel )
            pChild->TranslateSubtree(dx, dy);
    }
    UnlockChildList(1);
    AsWnd(this)->OnGeometryChanged();      // CGWnd slot 37 via [vptr+0x94]
    return 0;   // original EAX: residue of the slot-37 call (void hook)
}

// 0xB90E30
void CGWndBase::ApplyAnchoring()
{
    unsigned short wMode = m_wAnchorMode;
    if ( wMode && m_pParent )
    {
        RECT  rcParent;    // parent {x, y, cx, cy}
        POINT ptPos;       // own position
        SIZE  szSize;      // own size
        m_pParent->GetRect(&rcParent);
        AsWnd(this)->GetPosition(&ptPos);
        AsWnd(this)->GetSize(&szSize);

        // The centring modes average (x + extent) pairs exactly as the original (signed /2).
        int newX;
        switch ( (unsigned char)(wMode >> 8) )
        {
          case 1: newX = rcParent.left + m_nAnchorOffsetX; break;
          case 2: newX = m_nAnchorOffsetX + (rcParent.left + rcParent.right) / 2 - (szSize.cx + ptPos.x) / 2; break;
          case 3: newX = m_nAnchorOffsetX + (rcParent.right + rcParent.left) / 2; break;
          case 4: newX = m_nAnchorOffsetX + (rcParent.right + rcParent.left) / 2 - szSize.cx - ptPos.x; break;
          case 5: newX = m_nAnchorOffsetX - szSize.cx + rcParent.right + rcParent.left; break;
          default: newX = ptPos.x; break;
        }
        int newY;
        switch ( wMode & 0xF )
        {
          case 1: newY = rcParent.top + m_nAnchorOffsetY; break;
          case 2: newY = m_nAnchorOffsetY + (rcParent.top + rcParent.bottom) / 2 - (szSize.cy + ptPos.y) / 2; break;
          case 3: newY = m_nAnchorOffsetY + (rcParent.bottom + rcParent.top) / 2; break;
          case 4: newY = m_nAnchorOffsetY + (rcParent.bottom + rcParent.top) / 2 - szSize.cy - ptPos.y; break;
          case 5: newY = m_nAnchorOffsetY - szSize.cy + rcParent.bottom + rcParent.top; break;
          default: newY = ptPos.y; break;
        }
        if ( newX != ptPos.x || newY != ptPos.y )
            SetPosition(newX, newY);
    }
}

// 0xB91A40 (slot 22)
int CGWndBase::SetExtent(int cx, int cy)
{
    if ( m_nExtentX == cx && m_nExtentY == cy )
        return cx;   // no change: residual EAX is the incoming cx
    m_nExtentX = cx;
    m_nExtentY = cy;
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && !pChild->m_byTopLevel && pChild->m_wAnchorMode )
            pChild->ApplyAnchoring();
    }
    // WM_SIZE (5 << 16) to this window only (depth 1); lParam packs the new extent. hwnd/message/time/
    // pt of the local MSG stay unset as in the original.
    MSG msg;
    msg.wParam = 0;
    msg.lParam = m_nExtentX | (m_nExtentY << 16);
    int nDepth = 1;
    AsWnd(this)->BubbleMessage(0, 0x50000, &msg, &nDepth);
    AsWnd(this)->OnGeometryChanged();      // CGWnd slot 37 via [vptr+0x94]
    return 0;   // original EAX: residue of the slot-37 call (void hook)
}

// 0xB91B00 (slot 21): tail-forward to SetExtent (the compiler's argument-shuffle is a no-op).
int CGWndBase::SetExtentAlias(int cx, int cy)
{
    return CGWndBase::SetExtent(cx, cy);   // `jmp 0xB91A40`: direct, not through the vtable
}

// 0xB91B20
void CGWndBase::SetAnchoring(unsigned char byModeHi, short nOffsetX, unsigned char byModeLo, short nOffsetY)
{
    m_nAnchorOffsetX = nOffsetX;
    m_wAnchorMode = (unsigned short)((byModeHi << 8) | byModeLo);
    m_nAnchorOffsetY = nOffsetY;
    ApplyAnchoring();
}

// 0xB91440 (slot 17)
char CGWndBase::DispatchInputTree(MSG* pMsg)
{
    if ( !m_bVisible || !m_bEnabled )
        return 0;

    // 1) The top-level windows first, topmost (last) first. Non-virtual recursion.
    if ( m_pTopLevelWindows )
    {
        LList<CGWndBase*>::Type& topLevel = *m_pTopLevelWindows;
        for ( LList<CGWndBase*>::Type::reverse_iterator it = topLevel.rbegin(); it != topLevel.rend(); ++it )
        {
            if ( (*it)->CGWndBase::DispatchInputTree(pMsg) )
                return 1;
        }
    }

    // 2) While a top-level child is visible, it is modal: input inside this window is swallowed.
    char bTopLevelChildShown = 0;
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::reverse_iterator it = m_children.rbegin(); it != m_children.rend(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && pChild->m_byTopLevel && pChild->m_bVisible )
            bTopLevelChildShown = 1;
    }
    UnlockChildList(1);
    if ( bTopLevelChildShown )
        return AsWnd(this)->HitTestPoint(pMsg->pt.x, pMsg->pt.y) ? 1 : 0;

    // 3) Normal children, topmost (last) first, recurse; the routing-state globals can force or skip.
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::reverse_iterator it = m_children.rbegin(); it != m_children.rend(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && !pChild->m_byTopLevel )
        {
            char bHandled = pChild->CGWndBase::DispatchInputTree(pMsg);
            if ( s_nInputConsumed )
                bHandled = 1;
            if ( s_nInputSkipOnce )
                s_nInputSkipOnce = 0;
            else if ( bHandled )
            {
                UnlockChildList(1);
                return 1;
            }
        }
    }
    UnlockChildList(1);

    // 4) Handle it here. Key messages bubble as commands (WM_KEYDOWN/KEYUP/CHAR keep their code,
    // WM_SYSKEYDOWN/SYSKEYUP become 0x100/0x101); mouse messages hit-test (the capture window gets them
    // even when missed) and go to OnMouseWheel or the per-window slot-17 hook.
    UINT nMessage = pMsg->message;
    int nDepth = 1;
    switch ( nMessage )
    {
      case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR:
        return AsWnd(this)->BubbleMessage(0, nMessage << 16, pMsg, &nDepth);
      case WM_SYSKEYDOWN:
        return AsWnd(this)->BubbleMessage(0, 0x1000000, pMsg, &nDepth);
      case WM_SYSKEYUP:
        return AsWnd(this)->BubbleMessage(0, 0x1010000, pMsg, &nDepth);
      default:
      {
        char bHit = AsWnd(this)->HitTestPoint(pMsg->pt.x, pMsg->pt.y);
        if ( !bHit && this != CGWnd::s_pCaptureWindow )
            return 0;
        if ( nMessage == 0x020A )          // WM_MOUSEWHEEL
            return AsWnd(this)->OnMouseWheel(0, HIWORD(pMsg->wParam), pMsg->pt.x, pMsg->pt.y) != 0;
        if ( s_nInputConsumed )
            return 1;
        return DispatchInputTree(pMsg);   // slot 17 via [vptr+0x44]: the per-window input hook
      }
    }
}

// 0xB91750
char CGWndBase::BroadcastMessage(int nCode, int wParam, int lParam)
{
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::reverse_iterator it = m_children.rbegin(); it != m_children.rend(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive )
            pChild->BroadcastMessage(nCode, wParam, lParam);
    }
    UnlockChildList(1);
    AsWnd(this)->SendCommandMessage(nCode, wParam, lParam);
    return 1;
}

// 0xB917F0
char CGWndBase::CollectWindowsAtPoint(int x, int y, LList<CGWndBase*>::Type* pOut)
{
    if ( !m_bVisible )
        return 0;
    LockChildList(1);
    for ( LList<CGWndBase*>::Type::reverse_iterator it = m_children.rbegin(); it != m_children.rend(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive )
            pChild->CollectWindowsAtPoint(x, y, pOut);
    }
    UnlockChildList(1);
    if ( !AsWnd(this)->HitTestPoint(x, y) )
        return 0;
    if ( pOut )
        pOut->push_back(this);
    return 1;
}

// 0xB918E0
char CGWndBase::FindWindowsAtPoint(int x, int y, LList<CGWndBase*>::Type* pOut)
{
    pOut->clear();
    return CollectWindowsAtPoint(x, y, pOut);
}

// 0xB91910
CGWndBase* CGWndBase::FindTopWindowAtPoint(int x, int y)
{
    if ( !m_bVisible )
        return NULL;

    if ( m_pTopLevelWindows )
    {
        LList<CGWndBase*>::Type& topLevel = *m_pTopLevelWindows;
        for ( LList<CGWndBase*>::Type::reverse_iterator it = topLevel.rbegin(); it != topLevel.rend(); ++it )
        {
            CGWndBase* pFound = (*it)->FindTopWindowAtPoint(x, y);
            if ( pFound )
                return pFound;
        }
    }

    LockChildList(1);
    for ( LList<CGWndBase*>::Type::reverse_iterator it = m_children.rbegin(); it != m_children.rend(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive && pChild->m_bVisible )
        {
            CGWndBase* pFound = pChild->FindTopWindowAtPoint(x, y);
            if ( pFound )
            {
                UnlockChildList(1);
                return pFound;
            }
        }
    }
    UnlockChildList(1);
    return AsWnd(this)->HitTestPoint(x, y) ? this : NULL;
}

// 0xB91E50
int CGWndBase::CollectChildControlIds(LVector<int>::Type* pOut)
{
    LockChildList(1);
    pOut->clear();
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive )
            pOut->push_back(pChild->m_nControlId);
    }
    UnlockChildList(1);
    return (int)pOut->size();
}

// 0xB91F10
int CGWndBase::CollectChildWindowIds(LVector<DWORD>::Type* pOut)
{
    LockChildList(1);
    pOut->clear();
    for ( LList<CGWndBase*>::Type::iterator it = m_children.begin(); it != m_children.end(); ++it )
    {
        CGWndBase* pChild = *it;
        if ( pChild->m_nActive )
            pOut->push_back(pChild->m_hgWnd);
    }
    UnlockChildList(1);
    return (int)pOut->size();
}
