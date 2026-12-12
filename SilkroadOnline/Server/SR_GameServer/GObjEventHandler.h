#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <set>

#include "BSLib/ChunkAllocator.h"

class CGObj;

// GObjEventHandler.cpp: the pooled event handlers of a game object (CGObj +0x144, slots
// 78 .. 83): sEventHandler (one registration), CEventHandlerList (the handlers of one event) and
// CGObjEventHandler (the lists of an object). A raised event reaches the quest manager
// (g_pQuestManager) with the ID of each handler that passes the filter (sEventHandler::CanRaise).

// sEventHandler (vftable 0xAFA610, 1 slot, 0x14 bytes).
struct sEventHandler
{
    // sEventHandler::vf00 (0x56AB90): back to the pool; logged and asserted when it is there
    // already.
    virtual void Release();                                                 // 0

    // Nothing is reset when a handler goes back to the pool.
    void ResetForPool()
    {
    }

    BYTE        m_bInUse;           // +04
    BYTE        m_ab05[3];          // +05
    DWORD       m_dwType;           // +08 asserted 1 when the event is raised
    DWORD       m_dwID;             // +0C quest / event ID; a list holds one handler of an ID
    DWORD       m_dwEvent;          // +10 the event (the key of the list)

    // Former free functions (R4b, EventHandler_* placeholders): the address of each body. The
    // static ones take no sEventHandler.
    // sub_56AB60 (__thiscall, this unused): a handler of the pool, marked in use.
    static sEventHandler* New();                            // 0x56AB60
    // sub_56AB70 (the pointer in esi): a handler in use goes back to the pool; *ppHandler = NULL.
    static void Delete(sEventHandler** ppHandler);          // 0x56AB70
    // sub_56AD90 (event in eax, object in ebx; ID, argument pushed): whether the event reaches the
    // quest manager for the handler ID. 0 for a player whose drop rate is not 1.0 (except event 1
    // and argument 1); 1 for event IDs from 10000 and the events without a check; otherwise the
    // quest manager's check of the event.
    static int CanRaise(int nEvent, CGObj* pObj, DWORD_PTR dwID, DWORD_PTR dwArg); // 0x56AD90

    // 0xCE2268 (NULL, 0, 500, "sEventHandler"; AllocItemBlock 0x56D430).
    static CChunkAllocatorST<sEventHandler> s_Pool;
};

C_ASSERT(FIELD_OFFSET(sEventHandler, m_dwID) == 0x0C);
C_ASSERT(sizeof(sEventHandler) == 0x14);

// CEventHandlerList (vftable 0xAFA618, 1 slot): the handlers of one event.
class CEventHandlerList
{
public:
    // CEventHandlerList::vf00 (0x56ACA0): the list emptied, back to the pool; logged and
    // asserted when it is there already.
    virtual void Release();                                                 // 0

    // The reset of Release before the list goes back to the pool.
    void ResetForPool()
    {
        m_listHandler.clear();
    }

    // sub_56ACE0 (list in eax): appends the handler; 0 when the list has one of its ID.
    BYTE Add(sEventHandler* pHandler);
    // sub_56AD50 (list in eax, handler in edx): removes the handler; 0 when it is not there.
    BYTE Remove(sEventHandler* pHandler);

    std::list<sEventHandler*>   m_listHandler;  // +04
    BYTE                        m_bInUse;       // +10

    // 0xCE2328 (NULL, 0, 500, "CEventHandlerList"; the pool's constructor sub_56C190).
    static CChunkAllocatorST<CEventHandlerList> s_Pool;

public:
    // Former free functions (R4b, CEventHandlerList placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CEventHandlerList.
    // sub_56AC40: a list of the pool (the pool's Alloc inlined), marked in use.
    static CEventHandlerList* New();                        // 0x56AC40
    // sub_56AC70 (the pointer in edi): a list in use is emptied and goes back to the pool;
    // *ppList = NULL.
    static void Delete(CEventHandlerList** ppList);         // 0x56AC70
    int RaiseAll(CGObj* pObj, int nEvent, DWORD dwFilterID, DWORD_PTR dwArg); // 0x56AFB0
    // 0x56B0D0
    INT_PTR RaiseOne(CGObj* pObj, sEventHandler* pTarget, DWORD dwArg2, DWORD_PTR dwArg3);
};

C_ASSERT(FIELD_OFFSET(CEventHandlerList, m_bInUse) == 0x10);
C_ASSERT(sizeof(CEventHandlerList) == 0x14);

// CGObjEventHandler (vftable 0xAFA620, 2 slots, 0x24 bytes): the event handler lists of a
// game object.
class CGObjEventHandler
{
public:
    // sub_56B170 (the pool's block constructor; +04 / +08 are not set).
    CGObjEventHandler();
    // CGObjEventHandler::vf00 (0x56AC00): the handlers released (ClearHandlers), back to the
    // pool; logged and asserted when it is there already.
    virtual void Release();                                                 // 0
    // sub_56B280 (vector_deleting_dtor 0x56DD70).
    virtual ~CGObjEventHandler();                                           // 1

    // The reset of Release before the object goes back to the pool.
    void ResetForPool()
    {
        ClearHandlers();
    }

    // sub_56ABC0: a new list from its pool (+4 = 1).
    static CGObjEventHandler* New();                        // 0x56ABC0
    // sub_56ABD0: the handlers released, the list back to its pool, *ppList = NULL.
    static void Delete(CGObjEventHandler** ppList);         // 0x56ABD0

    // 0x9C0260 (a folded setter): the owner (+8).
    void SetOwner(CGObj* pOwner)
    {
        m_pOwner = pOwner;
    }

    // sub_56B2F0: every list and every handler back to its pool, both emptied.
    void ClearHandlers();
    // sub_56B620: the list of the event; a new one from the pool (asserted empty) when the event
    // has none.
    CEventHandlerList* GetList(DWORD dwEvent);

    // The handlers of CGObj slots 78 .. 83 (CGObj +0x144 is the list).
    void* Register(DWORD dwType, DWORD dwID, DWORD dwEvent);                // 0x56B440
    int Unregister(DWORD_PTR dwHandler);                                        // 0x56B4B0
    INT_PTR RaiseEvent(DWORD_PTR dwID, DWORD dwEvent, DWORD dwArg3, DWORD_PTR dwArg4);  // 0x56B570
    int RaiseEvent2(int nEvent, int nArg2, void* pParam);                   // 0x56B540
    void* RaiseEventSingle(DWORD_PTR dwHandler, DWORD dwArg2, DWORD_PTR dwArg3);    // 0x56B5A0

    typedef std::set<sEventHandler*>                HandlerSet;
    typedef std::map<DWORD, CEventHandlerList*>     ListMap;

    BYTE        m_bInUse;           // +04
    BYTE        m_ab05[3];          // +05
    CGObj*      m_pOwner;           // +08 (SetOwner)
    HandlerSet  m_setHandler;       // +0C every registered handler
    ListMap     m_mapList;          // +18 event -> its list

    // 0xCE22C8 (NULL, 0, 500, "CGObjEventHandler"; the pool's constructor sub_56BF10).
    static CChunkAllocatorST<CGObjEventHandler> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CGObjEventHandler, m_pOwner) == 0x08);
C_ASSERT(FIELD_OFFSET(CGObjEventHandler, m_setHandler) == 0x0C);
C_ASSERT(FIELD_OFFSET(CGObjEventHandler, m_mapList) == 0x18);
C_ASSERT(sizeof(CGObjEventHandler) == 0x24);

