#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjMob.h"

#include <deque>
#include <map>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"

#include "SR_GameServer/EventHandlers.h"
#include <stdlib.h>
#include <set>
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataDrop.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GObjPCTokenMap.h"
#include "SR_GameServer/MapFind.h"

// EventHandlers.cpp: the leaf functions of the game event handlers (GS88): the handler object
// CEVENTHandler (GObjMob.h) and the handler table CEventHandlers (GObj.h). The rest of both
// classes comes with a later chunk.

// 0xD6A9F0: the event handlers of the game (provided by GS88).
extern CEventHandlers* g_pGlobalEventHandlers;

namespace
{

typedef std::map<DWORD, const BYTE*> RefByIDMap;

typedef std::multimap<DWORD, const BYTE*> RefByIDMultiMap;

typedef std::vector<const BYTE*> RefVector;

// CompareStringA(0x400, dwFlags) == CSTR_EQUAL, the length of psz2 taken first.
inline BOOL IsSameString(const char* psz1, const char* psz2, DWORD dwFlags)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, dwFlags, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

}  // namespace

// sub_63BBC0
BOOL CReferenceData::IsFortressRequestNPC(DWORD dwFortressID, const std::string& strName)
{
    RefVector& vec = reinterpret_cast<RefVector&>(m_vecSiegeFortress);
    RefVector::iterator itEnd = vec.end();
    for (RefVector::iterator it = vec.begin(); it != itEnd; ++it)
    {
        const BYTE* pFortress = *it;
        if ((DWORD)((const RefSiegeFortress*)pFortress)->FortressID != dwFortressID)
            continue;
        if (IsSameString(((const RefSiegeFortress*)pFortress)->RequestNPCName128.c_str(),
                         strName.c_str(), 0x10001))
            return TRUE;
    }
    return FALSE;
}

// sub_63BCA0
const BYTE* CReferenceData::FindItemForge(DWORD dwRefItemID, DWORD dwFortressID)
{
    RefByIDMultiMap& forges = reinterpret_cast<RefByIDMultiMap&>(m_mmapSiegeFortressItemForge);
    std::pair<RefByIDMultiMap::iterator, RefByIDMultiMap::iterator> range =
        forges.equal_range(dwFortressID);
    for (RefByIDMultiMap::iterator it = range.first; it != range.second; ++it)
    {
        if ((DWORD)((const RefSiegeFortressItemForgeData*)it->second)->RefItemID == dwRefItemID)
            return it->second;
    }
    return NULL;
}

// sub_63C1B0
DWORD CReferenceData::IsSiegeBlessBuff(DWORD dwRefBuffID)
{
    RefByIDMap& buffs = reinterpret_cast<RefByIDMap&>(m_mapSiegeBlessBuff);
    for (RefByIDMap::iterator it = buffs.begin(); it != buffs.end(); ++it)
    {
        if ((DWORD)((const RefSiegeBlessBuffData*)it->second)->RefBlessBuffID == dwRefBuffID)
            return ((DWORD_PTR)it->second & ~0xFFu) | 1;
    }
    return (DWORD_PTR)&buffs & ~0xFFu;
}

// GetTickCount_wrap_8 (handler in esi; the constructors of the derived handlers)
CEVENTHandler::CEVENTHandler()
{
    m_dwKind = 3;
    m_dwEvent = 32;
    m_pList = NULL;
    m_pHandlers = NULL;
    m_byActive = 1;
    m_dwTick = GetTickCount();
    m_dwNextTick = 0;
    m_dwInterval = 0;
}

// GetTickCount_wrap_9
// sub_63CC90 (chunk 95: the carried ledger's "already" pointed at SR_ShardManager's
// ServerFramework::CTrigger::~CTrigger, which is no body of this class): only the vftable.
CEVENTHandler::~CEVENTHandler()
{
}

// CEVENTHandler::vf01 (0x63CCA0, chunk 95; inherited by handlers without their own slot 1)
int CEVENTHandler::Handle(CGameEventArg* /*pArg*/)
{
    return 2;
}

// sub_63CCB0 (chunk 95).
void CEVENTHandler::Unlink()
{
    m_pList->Unlink(this, 1);
}

// GetTickCount_wrap_9
DWORD CEVENTHandler::SetTimer(DWORD dwDelay, DWORD dwInterval)
{
    DWORD dwTick = GetTickCount();
    m_dwTick = dwTick;
    m_dwNextTick = dwDelay + dwTick;
    m_dwInterval = dwInterval;
    return m_dwNextTick;
}

// GetTickCount_wrap_10: the callers test al only.
DWORD CEVENTHandler::CheckTimer()
{
    DWORD dwTick = GetTickCount();
    DWORD dwNext = m_dwNextTick;
    m_dwTick = dwTick;
    if (!dwNext)
        return (dwTick & ~0xFFu) | 1;
    if (dwTick < dwNext)
        return dwTick & ~0xFFu;
    DWORD dwInterval = m_dwInterval;
    if (!dwInterval)
        return 1;
    m_dwNextTick = dwInterval + dwNext;
    return (m_dwNextTick & ~0xFFu) | 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the construction and the clearing of CEventHandlers

// sub_63CE10: the vftable, the three handler maps and the links (the members' constructors).
CEventHandlers::CEventHandlers()
{
}

// sub_63CEF0: Clear, then the links (their destructor takes every handler out of its table)
// and the handler maps.
CEventHandlers::~CEventHandlers()
{
    Clear();
}

// sub_63CF70 (handlers in eax).
void CEventHandlers::Clear()
{
    m_mapLink.RemoveAll();
    for (int nKind = 0; nKind < 3; ++nKind)
    {
        HandlerMap& handlers = m_amapHandler[nKind];
        for (HandlerMap::iterator it = handlers.begin(); it != handlers.end(); ++it)
        {
            CEVENTHandler* pHandler = it->second;
            if (pHandler)
            {
                delete pHandler;
                it->second = NULL;
            }
        }
        handlers.clear();
    }
}

// sub_63D450. The binary returns al; the upper bits of eax are the address of the kind's map
// (empty map) or of a local iterator, which no caller reads.
BOOL CEventHandlers::HasNoHandler(int nKind, int nEvent)
{
    CEventHandlers::HandlerMap& handlers = m_amapHandler[nKind];
    if (handlers.size() == 0)
        return TRUE;
    return handlers.find(nEvent) == handlers.end();
}

// sub_63D070: the handler's list defaults to the table's own links.
int CEventHandlers::AddHandler(int nKind, int nEvent, CEVENTHandler* pHandler, LinkMap* pList)
{
    pHandler->m_dwKind = nKind;
    pHandler->m_dwEvent = nEvent;
    pHandler->m_pHandlers = this;
    m_amapHandler[nKind].insert(std::make_pair(nEvent, pHandler));
    if (pList)
        pHandler->m_pList = pList;
    else
        pHandler->m_pList = &m_mapLink;
    pHandler->m_pList->insert(std::make_pair(this, pHandler));
    return 0;
}

// sub_63D0D0: the checked tree iterators are walked as plain iterators.
int CEventHandlers::RemoveHandler(CEVENTHandler* pHandler, BYTE bUnlink)
{
    if (bUnlink == 1 && pHandler->m_pList)
        pHandler->m_pList->Unlink(pHandler, 0);
    for (int i = 0; i < 3; ++i)
    {
        HandlerMap& handlers = m_amapHandler[i];
        if (!handlers.size())
            continue;
        for (HandlerMap::iterator it = handlers.begin(); it != handlers.end(); ++it)
        {
            CEVENTHandler* pEntry = it->second;
            if (pEntry && pHandler == pEntry)
            {
                pEntry->m_byActive = 0;
                return 0;
            }
        }
    }
    return 2;
}

// sub_63D190: the active handlers of the event are copied into a local deque first, so a
// handler may change the map. Each one runs (slot 1) when its timer is due, with the argument
// rewound (+0x88); 1 stops the loop (0), 3 returns 3, 4 unlinks the handler and returns 4,
// others than 0 / 2 assert.
int CEventHandlers::Fire(int nKind, int nEvent, CEventArg* pArg)
{
    HandlerMap& handlers = m_amapHandler[nKind];
    if (!handlers.size())
        return 2;
    if (handlers.find(nEvent) == handlers.end())
        return 2;
    std::deque<CEVENTHandler*> queue;
    HandlerMap::iterator itEnd = handlers.upper_bound(nEvent);
    for (HandlerMap::iterator it = handlers.lower_bound(nEvent); it != itEnd; ++it)
    {
        CEVENTHandler* pHandler = it->second;
        if (!pHandler)
            BSAssertFail();
        if (pHandler->m_byActive == 1)
            queue.push_back(it->second);
    }
    while (!queue.empty())
    {
        CEVENTHandler* pHandler = queue.front();
        queue.pop_front();
        ((CGameEventArg*)pArg)->m_dwPos = 0;
        if (!pHandler->m_byActive)
            continue;
        int nResult = 2;
        if ((BYTE)pHandler->CheckTimer() == 1)
            nResult = pHandler->Handle((CGameEventArg*)pArg);
        switch (nResult)
        {
        case 0:
        case 2:
            break;
        case 1:
            return 0;
        case 3:
            return 3;
        case 4:
            pHandler->Unlink();
            return 4;
        default:
            BSAssertFail();
            break;
        }
    }
    return 0;
}

// sub_63C360
void CEventHandlerLinks::Unlink(CEVENTHandler* pHandler, BYTE bRemove)
{
    for (iterator it = begin(); it != end(); ++it)
    {
        CEventHandlers* pHandlers = it->first;
        CEVENTHandler* pEntry = it->second;
        if (!pHandlers || !pEntry)
        {
            BSAssertFail();
            continue;
        }
        if (pEntry == pHandler)
        {
            if (bRemove == 1)
                pHandlers->RemoveHandler(pEntry, 0);
            erase(it);
            return;
        }
    }
}

// sub_63C400
void CEventHandlerLinks::UnlinkEvent12()
{
    for (iterator it = begin(); it != end(); ++it)
    {
        CEventHandlers* pHandlers = it->first;
        CEVENTHandler* pEntry = it->second;
        if (!pHandlers || !pEntry)
        {
            BSAssertFail();
            continue;
        }
        if (!pEntry->m_dwKind && pEntry->m_dwEvent == 12)
        {
            pHandlers->RemoveHandler(pEntry, 0);
            erase(it);
            return;
        }
    }
}

// sub_63D4A0: the global handlers (sub_63E5D0, the pointer is not checked), then the own ones
// (the check of sub_63D450 inlined). al as in HasNoHandler.
BOOL CEventHandlers::IsEventBlocked(int nKind, int nEvent)
{
    BOOL bResult = g_pGlobalEventHandlers->HasNoHandlerOfEvent(nEvent, nKind);
    if (!bResult)
        return bResult;
    return HasNoHandler(nKind, nEvent);
}

// sub_63C4A0. The links are walked with checked iterators; erase returns the next one. The
// final clear finds an empty tree (it frees the nodes the loop left, none).
void CEventHandlerLinks::RemoveAll()
{
    iterator it = begin();
    while (it != end())
    {
        CEventHandlers* pHandlers = it->first;
        CEVENTHandler* pEntry = it->second;
        if (!pHandlers)
            BSAssertFail();
        else if (!pEntry)
            BSAssertFail();
        else
            pHandlers->RemoveHandler(pEntry, 0);
        it = erase(it);
    }
    clear();
}

// sub_63CD60: RemoveAll, then the multimap destructor (sub_63CDC0).
CEventHandlerLinks::~CEventHandlerLinks()
{
    RemoveAll();
}

// sub_63E560. 0..2 and 3 come back unchanged; a higher result asserts and is returned too.
int CEventHandlers::FireChecked(int nKind, int nEvent, CEventArg* pArg)
{
    unsigned int nResult = (unsigned int)Fire(nKind, nEvent, pArg);
    if (nResult > 2 && nResult != 3)
        BSAssertFail();
    return (int)nResult;
}

// ---------------------------------------------------------------------------------------------
// Chunk 84: the global event handlers of the game (0xD15908, 0x40 bytes, no vftable of its own)

CEventHandlers* g_pGlobalEventHandlers = NULL;

namespace
{

class CGlobalEventHandlers;

// The singleton step of the global table: asserts that there is none yet and publishes the
// handlers (the first member, at the address of the object) before the members are built;
// cleared after they are gone.
class CGlobalEventHandlersRegistrar
{
public:
    CGlobalEventHandlersRegistrar();
    ~CGlobalEventHandlersRegistrar()
    {
        g_pGlobalEventHandlers = NULL;
    }
};

// The handlers fired around the quest events (17, 18) and the link list that follows them
// (+0x34): AddBeforeHandler without a list links the quests' handlers there.
class CGlobalEventHandlers : public CGlobalEventHandlersRegistrar
{
public:
    CEventHandlers      m_Handlers;     // +00
    CEventHandlerLinks  m_Links;        // +34
};

C_ASSERT(sizeof(CGlobalEventHandlers) == 0x40);

CGlobalEventHandlersRegistrar::CGlobalEventHandlersRegistrar()
{
    if (g_pGlobalEventHandlers)
        BSAssertFail();
    g_pGlobalEventHandlers = &static_cast<CGlobalEventHandlers*>(this)->m_Handlers;
}

// sub_63E470: the static initialiser (singleton step, sub_63CE10, sub_63CD10 on +0x34). Its
// atexit destructor sub_63E4F0: sub_63CD60 on +0x34, sub_63CEF0, the pointer cleared.
CGlobalEventHandlers g_GlobalEventHandlers;

}  // namespace
