#include "CObjChild.h"
#include "SGWndRuntimeClass.h"
#include <stddef.h>
#include <new>                                  // placement new
#include "EngineCommon/MemPoolManager.h"        // MemCacheAlloc / MemCacheFree
#include "gfx/gfxmainframe/FrameTime.h"        // g_dwFrameTime
#include "CGFXMainFrame.h"                     // g_pMainFrame: the current process
#include "CProcess.h"                          // RegisterHandler / UnregisterHandler

// The timer table is a real pooled LList<STimerEntry> (see CObjChild.h), so the original's list
// insert (0x571A90) / size-check (0x5727C0) / sentinel free (0x402AE0) and the checked-iterator
// diagnostics (0x5722B0 / 0x572860, "invalid list<T> argument") are the inlined library operations
// of that member; the list manages its own nodes.

// 0x0110F818 (registered at 0xD78D1D): "CObjChild", sizeof 0x20, base CObj.
SGWndRuntimeClass g_CObjChildRuntimeClass("CObjChild", CObjChild::CreateObject, CObjChild::DestroyObject,
                                          &g_CObjRuntimeClass, sizeof(CObjChild), 0);
// 0x00E08E2C: the root message map (no base map). Its entry table (0x0110F838, .bss) holds only the
// end entry, whose null handler the dynamic initializer 0xD78D90 stores.
BEGIN_ROOT_MSGMAP(CObjChild)
END_MSGMAP()

STimerListNode* CObjChild::s_pTimerObjects = NULL;   // 0x0110F7C0
STimerEntry*    CObjChild::s_pCurrentTimer = NULL;   // 0x0110F808

// 0xB92C90
CObjChild::CObjChild()
{
    // The CObj base ctor runs first (installs the CObj vptr); the compiler then installs the CObjChild
    // vptr, matching the original's single vftable store. m_timers self-constructs empty (allocate
    // sentinel + zero count). Only the node's owner is zeroed; its links stay uninitialized (exact).
    m_timerNode.pOwner = NULL;
}

// 0xB92B80
CObjChild::~CObjChild()
{
    // The compiler installs the CObjChild vptr at entry and the CObj vptr on the way out (base dtor).
    // A non-empty table means the object is in the timer-owner list: empty the table and unlink. The
    // second (unconditional) clear and the sentinel free are the implicit m_timers destructor.
    if (!m_timers.empty())
    {
        m_timers.clear();
        m_timerNode.Unlink();
    }
}

// 0x5D2890
CObjChild::CObjChild(const CObjChild& src)
    : m_timers(src.m_timers)   // 0x5D24C0: deep copy-construct the timer table
{
    // BUG-adjacent (preserved, not assigned an id): the timer node (+0x04..+0x10) is shallow-copied,
    // so the copy shares the source's list links/head cell without being linked itself. If the copy
    // is later unlinked, the source's neighbours are rewired. G31 cannot prove a reachable fault
    // without the copy-use contract, so no CL id is allocated; the aliasing is reproduced faithfully.
    m_timerNode = src.m_timerNode;
}

// 0xB92D00
CObjChild* CObjChild::CreateObject()
{
    void* pBlock = MemCacheAlloc(sizeof(CObjChild));
    if (!pBlock)
        return NULL;
    return new (pBlock) CObjChild();
}

// 0xB92880
void CObjChild::DestroyObject(CObjChild* pObject)
{
    // The original calls the scalar deleting destructor (slot 2) with flags 1: virtual destruction,
    // then MemCacheFree of the block.
    if (pObject)
    {
        pObject->~CObjChild();
        MemCacheFree(pObject);
    }
}

// 0x5D2910 (slot 0)
void* CObjChild::GetClassMetadataAddress()
{
    return &g_CObjChildRuntimeClass;
}

// 0x5D2920 (slot 1)
int CObjChild::GetClassMetadataValue()
{
    return (int)g_CObjChildRuntimeClass.pParent;
}

// 0xB924F0 (slot 3)
void* CObjChild::GetSharedDispatchMetadata()
{
    return &g_CObjChildMessageMap;
}

// 0x46FDA0 (slot 4)
int CObjChild::ReturnMinusOneForArgument(void* /*arg*/)
{
    return -1;
}

// 0x46FD90 (slot 5)
void CObjChild::OnTimer(DWORD /*dwTimerId*/)
{
}

// 0x46FD80 (slot 6)
int CObjChild::ReturnZeroForArgument(void* /*arg*/)
{
    return 0;
}

// 0xB92970
void CObjChild::RegisterWithCurrentProcess(int nArg)
{
    if ( CProcess* pProcess = g_pMainFrame->m_pProcess )
        pProcess->RegisterHandler(this, nArg);
}

// 0xB92990
void CObjChild::UnregisterFromCurrentProcess()
{
    if ( CProcess* pProcess = g_pMainFrame->m_pProcess )
        pProcess->UnregisterHandler(this);
}

// 0xB93320
DWORD CObjChild::AddTimer(DWORD dwTimerId, DWORD dwIntervalMs)
{
    if (!dwTimerId)
        return 0;
    if (!dwIntervalMs)
        dwIntervalMs = 1;
    if (HasTimer(dwTimerId))
        return 0;

    STimerEntry entry;
    entry.dwTimerId      = dwTimerId;
    entry.dwIntervalMs   = dwIntervalMs;
    entry.dwLastFireTime = g_dwFrameTime;
    entry.dwFireCount    = 0;
    entry.byFlags        = STimerEntry::TIMER_ALIVE | STimerEntry::TIMER_ENABLED;

    // First timer of the object: enter the timer-owner list.
    if (m_timers.empty())
        m_timerNode.LinkFront(this, &s_pTimerObjects);
    m_timers.push_back(entry);
    return dwTimerId;
}

// 0xB93170
int CObjChild::KillTimer(DWORD dwTimerId)
{
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if (it->dwTimerId != dwTimerId)
            continue;
        it->byFlags   = 0;               // dead: purged by the next UpdateTimers
        it->dwTimerId = 0;
        return 1;
    }
    return 0;
}

// 0xB931C0
void CObjChild::ClearAllTimers()
{
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if (it->byFlags)
        {
            it->byFlags   = 0;
            it->dwTimerId = 0;
        }
    }
}

// 0xB93200
int CObjChild::HasTimer(DWORD dwTimerId)
{
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if (it->dwTimerId == dwTimerId)
            return 1;
    }
    return 0;
}

// 0xB93240
int CObjChild::EnableTimer(DWORD dwTimerId)
{
    if (!dwTimerId)
        return 0;
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if (it->dwTimerId != dwTimerId)
            continue;
        it->byFlags |= STimerEntry::TIMER_ENABLED;
        return 1;
    }
    return 0;
}

// 0xB93290
int CObjChild::DisableTimer(DWORD dwTimerId)
{
    if (!dwTimerId)
        return 0;

    // The original's checked-iterator fault path (a non-advancing diagnostic that could spin on a
    // malformed list) is not reproduced: the std::list walk always advances.
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if (it->dwTimerId != dwTimerId)
            continue;
        it->byFlags &= (BYTE)~STimerEntry::TIMER_ENABLED;
        return 1;
    }
    return 0;
}

// 0xB933D0
void CObjChild::UpdateTimers()
{
    const BYTE byLive = STimerEntry::TIMER_ALIVE | STimerEntry::TIMER_ENABLED;

    // Fire pass. OnTimer may add (push_back) or kill timers of this object; both keep the walk valid.
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); ++it)
    {
        if ((it->byFlags & byLive) == byLive && g_dwFrameTime - it->dwLastFireTime >= it->dwIntervalMs)
        {
            ++it->dwFireCount;
            s_pCurrentTimer = &*it;
            OnTimer(it->dwTimerId);
            it->dwLastFireTime = g_dwFrameTime;
        }
    }
    s_pCurrentTimer = NULL;

    // Purge pass: drop every killed timer (flags 0).
    for (LList<STimerEntry>::Type::iterator it = m_timers.begin(); it != m_timers.end(); )
    {
        if (it->byFlags)
            ++it;
        else
            it = m_timers.erase(it);
    }

    if (m_timers.empty())
        m_timerNode.Unlink();
}

// 0xB934D0
void CObjChild::UpdateAllObjectTimers()
{
    // The cursor is advanced before the owner runs, and STimerListNode::Unlink advances it again when
    // an owner unlinks the node it stands on, so owners may leave the list during the walk.
    for (STimerListNode::s_pCursor = s_pTimerObjects; STimerListNode::s_pCursor; )
    {
        STimerListNode* pNode = STimerListNode::s_pCursor;
        STimerListNode::s_pCursor = pNode->pNext;
        pNode->pOwner->UpdateTimers();
    }
}

// 0x5D2930 (slot 2): scalar deleting destructor. The compiler emits this thunk from the virtual
// ~CObjChild; it is documented here for the address map. It calls ~CObjChild, frees this via
// MemCacheFree (0xB96130) when flags bit 0 is set, and returns the original this.

// 0xB92790
int CObjChild::DispatchMessageToHandlers(UINT nId, DWORD dwMessage, const MSG* pMsg, int* pDepth)
{
    if ( pDepth )
    {
        if ( *pDepth <= 0 )
            return 0;
        --*pDepth;
    }

    UINT nCommand = dwMessage;
    UINT nCode = 1;
    if ( dwMessage != (DWORD)-1 && HIWORD(dwMessage) )
    {
        nCode = HIWORD(dwMessage);
        nCommand = LOWORD(dwMessage);
    }
    else if ( dwMessage != (DWORD)-1 )
    {
        nCommand = LOWORD(dwMessage);
    }

    int nMappedId = ReturnMinusOneForArgument((void*)(DWORD_PTR)nId);   // slot 4
    if ( nMappedId != -1 )
        nId = (UINT)nMappedId;

    // Slot 3 returns the class's message map (declared as void* by the overrides).
    const SMsgMap* pMap = static_cast<const SMsgMap*>(GetSharedDispatchMetadata());
    for ( ; pMap; pMap = pMap->pBaseMap )
    {
        const SMsgMapEntry* pEntry = FindMessageMapEntry(pMap->pEntries, nCode, nCommand, nId);
        if ( pEntry )
            return InvokeMessageHandler(this, nId, pEntry, pMsg);
    }
    return 0;
}

// 0xB92500
const SMsgMapEntry* FindMessageMapEntry(const SMsgMapEntry* pEntries, UINT nCode, UINT nCommand, UINT nId)
{
    for ( const SMsgMapEntry* pEntry = pEntries; pEntry->nSig; ++pEntry )
    {
        if ( pEntry->nCode == nCode && pEntry->nCommand == nCommand && nId >= pEntry->nFirstId
             && nId <= pEntry->nLastId )
            return pEntry;
    }
    return NULL;
}

// The handler forms of InvokeMessageHandler: the stored code address called on the adjusted object.
typedef int  (__thiscall* PFN_MSG_I)(void* pThis);
typedef int  (__thiscall* PFN_MSG_I_U)(void* pThis, UINT_PTR n);
typedef int  (__thiscall* PFN_MSG_I_UU)(void* pThis, UINT_PTR n1, UINT_PTR n2);
typedef int  (__thiscall* PFN_MSG_I_UUU)(void* pThis, UINT_PTR n1, UINT_PTR n2, UINT_PTR n3);
typedef int  (__thiscall* PFN_MSG_I_MSG)(void* pThis, MSG* pMsg);
typedef int  (__thiscall* PFN_MSG_I_MSG_U)(void* pThis, MSG* pMsg, UINT_PTR n);

// 0xB92540
int InvokeMessageHandler(CObjChild* pTarget, UINT nId, const SMsgMapEntry* pEntry, const MSG* pMsg)
{
    if ( !pEntry->handler.pfn )
        return 1;

    void* pThis = reinterpret_cast<BYTE*>(pTarget) + pEntry->handler.nThisAdjust;
    void* pfn = pEntry->handler.pfn;
    // The signatures 44..47 pass the message itself; 44 / 45 use its +0x14 field (pt.x) as the
    // handler's "not handled" mark.
    MSG* pMutableMsg = const_cast<MSG*>(pMsg);
    BOOL bNotHandled;
    switch ( pEntry->nSig )
    {
    case MSGSIG_I_ID:
        return reinterpret_cast<PFN_MSG_I_U>(pfn)(pThis, nId);
    case MSGSIG_V_WPARAM_LPARAM:
        reinterpret_cast<PFN_MSG_I_UU>(pfn)(pThis, pMsg->wParam, pMsg->lParam);
        return 1;
    case MSGSIG_V:
        reinterpret_cast<PFN_MSG_I>(pfn)(pThis);
        return 1;
    case MSGSIG_V_ID:
        reinterpret_cast<PFN_MSG_I_U>(pfn)(pThis, nId);
        return 1;
    case MSGSIG_I_WPARAM_LOWORD_LPARAM:
        return reinterpret_cast<PFN_MSG_I_UUU>(pfn)(pThis, pMsg->wParam, LOWORD(pMsg->lParam), pMsg->lParam);
    case MSGSIG_V_WPARAM_POINT:
        reinterpret_cast<PFN_MSG_I_UUU>(pfn)(pThis, pMsg->wParam, LOWORD(pMsg->lParam), HIWORD(pMsg->lParam));
        return 1;
    case MSGSIG_I:
        return reinterpret_cast<PFN_MSG_I>(pfn)(pThis);
    case MSGSIG_V_MESSAGE_HWND:
        reinterpret_cast<PFN_MSG_I_UU>(pfn)(pThis, pMsg->message, (UINT_PTR)pMsg->hwnd);
        return 1;
    case MSGSIG_I_MESSAGE_HWND:
        return reinterpret_cast<PFN_MSG_I_UU>(pfn)(pThis, pMsg->message, (UINT_PTR)pMsg->hwnd);
    case MSGSIG_V_ID_MESSAGE_HWND:
        reinterpret_cast<PFN_MSG_I_UUU>(pfn)(pThis, nId, pMsg->message, (UINT_PTR)pMsg->hwnd);
        return 1;
    case MSGSIG_I_ID_MESSAGE_HWND:
        return reinterpret_cast<PFN_MSG_I_UUU>(pfn)(pThis, nId, pMsg->message, (UINT_PTR)pMsg->hwnd);
    case MSGSIG_V_MSG_RESULT:
        reinterpret_cast<PFN_MSG_I_MSG>(pfn)(pThis, pMutableMsg);
        bNotHandled = pMutableMsg->pt.x;
        pMutableMsg->pt.x = 0;
        return !bNotHandled;
    case MSGSIG_V_MSG_ID_RESULT:
        reinterpret_cast<PFN_MSG_I_MSG_U>(pfn)(pThis, pMutableMsg, nId);
        bNotHandled = pMutableMsg->pt.x;
        pMutableMsg->pt.x = 0;
        return !bNotHandled;
    case MSGSIG_V_MSG:
        reinterpret_cast<PFN_MSG_I_MSG>(pfn)(pThis, pMutableMsg);
        return 1;
    case MSGSIG_I_MSG:
        return reinterpret_cast<PFN_MSG_I_MSG>(pfn)(pThis, pMutableMsg);
    default:
        return 0;
    }
}
