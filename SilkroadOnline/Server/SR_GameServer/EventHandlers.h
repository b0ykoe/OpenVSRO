#pragma once
#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "BSLib/StdextHash.h"

#include "ServerCommon/RefDataDrop.h"     // the drop helpers, g_nRandLow / g_nRandHigh

// CEventArg: the base of the arguments the game passes to the event handlers of its objects
// (CGame::RemoveObject builds one on the stack). Only the vtable is set by the constructor
// (sub_411260, inlined in many callers) and the destructor (scalar deleting 0x411270); the
// members of the argument classes are of the event part.
class CEventArg
{
public:
    CEventArg() {}                              // sub_411260
    virtual ~CEventArg() {}                     // 0 (0x411270)
};

class CEVENTHandler;                        // GObjMob.h

// ---------------------------------------------------------------------------------------------
// The links of event handlers to their handler tables (0xC bytes, a std::multimap keyed by the
// table): CEventHandlers::m_mapLink, the list of a handler (CEVENTHandler::m_pList) and the
// lists of the quests. Its destructor first takes every handler out of its table.

class CEventHandlers;

class CEventHandlerLinks : public std::multimap<CEventHandlers*, CEVENTHandler*>
{
public:
    // sub_63CD60 (__stdcall list; ~CEventHandlers, the quests): RemoveAll, then the tree.
    ~CEventHandlerLinks();

    // sub_63C4A0 (list in eax; CEventHandlers::Clear 0x63CF70, the destructor): every link
    // switches its handler off in its table (RemoveHandler without unlink; a link without
    // table or handler asserts) and is erased; then the (empty) tree is cleared.
    void RemoveAll();
    // sub_63C360 (__thiscall list; handler, bRemove; CEVENTHandler::Unlink (sub_63CCB0, chunk 30),
    // CEventHandlers::RemoveHandler): the first link of the handler leaves the list (with
    // bRemove after RemoveHandler on its table); a link without table or handler asserts and is
    // skipped.
    void Unlink(CEVENTHandler* pHandler, BYTE bRemove);
    // sub_63C400 (list in ebx; the quests' OnAbortQuest): the first link of a kind 0 handler of
    // event 12 is removed from its table (RemoveHandler without unlink) and leaves the list.
    void UnlinkEvent12();
};

C_ASSERT(sizeof(CEventHandlerLinks) == 0xC);

// ---------------------------------------------------------------------------------------------
// Provided by GS88: CEventHandlers (vftable 0xB04578, 0x34 bytes), the event handlers of a game
// object (+0x40) and of a game world layer (+0x34). Kind 0 is fired before, kind 2 after an
// action; the events used here: 3 (enter world), 4 (leave world).

class CEventHandlers
{
public:
    // The handlers of one kind by event (sub_63D750 / sub_63DA70 insert without a duplicate
    // check) and the links of the handlers to their handler tables (the list of a handler,
    // CEVENTHandler::m_pList; sub_63C330 / sub_63C820 insert, keyed by the table).
    typedef std::multimap<int, CEVENTHandler*>              HandlerMap;
    typedef CEventHandlerLinks                              LinkMap;

    // sub_63CE10 (__stdcall)
    CEventHandlers();
    // sub_63CEF0 (scalar deleting 0x63CE80)
    virtual ~CEventHandlers();

    // sub_63D4A0 (kind in eax; handlers, event pushed): TRUE when the event is not fired.
    BOOL IsEventBlocked(int nKind, int nEvent);
    // sub_63D450 (kind in eax, handlers in ecx, event pushed; through sub_63E5D0): TRUE when
    // no handler of the kind is registered for the event.
    BOOL HasNoHandler(int nKind, int nEvent);
    // sub_63E5D0 (handlers in ecx, event in eax, kind pushed; sub_63D4A0 with the global
    // handlers): HasNoHandler with the registers swapped.
    BOOL HasNoHandlerOfEvent(int nEvent, int nKind);
    // sub_63D190 (handlers in ecx): fires the event with the argument; 3: a handler took it
    // (CGObjChar slot 309).
    int Fire(int nKind, int nEvent, CEventArg* pArg);
    // sub_63E560 (argument in eax, kind in edx, event in ecx; handlers pushed; the quest
    // manager, the player's quest manager): Fire; a result above 3 asserts. The result.
    int FireChecked(int nKind, int nEvent, CEventArg* pArg);
    // sub_63CF70 (handlers in eax): the links removed (RemoveAll), then every handler of the
    // three kinds deleted (slot 0) and the maps emptied (CGObj slot 214).
    void Clear();
    // sub_63D070 (kind in eax, event in ecx, handler in edi; handlers, list pushed; the game
    // worlds, the monsters, the quests): the handler gets its kind, event and table, joins the
    // event and is linked in pList (NULL: the table's own m_mapLink). eax 0.
    int AddHandler(int nKind, int nEvent, CEVENTHandler* pHandler, LinkMap* pList);
    // sub_63E5A0 (handler in eax, list in ebx, handlers in esi, event pushed; the quests'
    // vf55; TriggeredActor.cpp by the address): a NULL handler is asserted (and added anyway);
    // AddHandler of kind 0 with the list, or without one the link list that follows the
    // handlers in their owner (+0x34; the quests keep a CEventHandlerLinks there). eax 0.
    int AddBeforeHandler(int nEvent, CEVENTHandler* pHandler, LinkMap* pList); // 0x63E5A0
    // sub_63D0D0 (__stdcall handlers, handler, bUnlink; the quests' OnLeaveWorld, sub_63C360 /
    // sub_63C400): with bUnlink the handler first leaves its list (no removal there); the
    // handler is switched off (+0x20 0) where a map holds it: 0, else 2. It stays in the map.
    int RemoveHandler(CEVENTHandler* pHandler, BYTE bUnlink);

public:
    HandlerMap          m_amapHandler[3];   // +04 kind 0 (before), 1, 2 (after)
    LinkMap             m_mapLink;          // +28
};

C_ASSERT(FIELD_OFFSET(CEventHandlers, m_mapLink) == 0x28);

C_ASSERT(sizeof(CEventHandlers) == 0x34);

class CGameEventArg;

// ---------------------------------------------------------------------------------------------
// Provided by GS88: the event handler objects (CEVENTHandler, vftable 0xB0456C, 0x24 bytes:
// constructor GetTickCount_wrap_8 0x63CC30 and the timer helpers in EventHandlers.cpp,
// destructor sub_63CC90, slot 1 0x63CCA0) and sub_63D070 (kind in eax, event in ecx, handler in
// edi; handlers, list pushed): the handler is added to the event of the handlers (pList NULL:
// the handlers' own list +0x28).

class CEVENTHandler
{
public:
    CEVENTHandler();                                        // GetTickCount_wrap_8
    virtual ~CEVENTHandler();                               // 0 (sub_63CC90)
    virtual int Handle(CGameEventArg* pArg);                // 1 (0x63CCA0)

    // GetTickCount_wrap_9 (handler in esi; the timer handlers of the Roc top world and the
    // quest NPCs): the next fire time is now + dwDelay, then every dwInterval (0: once). Returns
    // the next fire time.
    DWORD SetTimer(DWORD dwDelay, DWORD dwInterval);
    // GetTickCount_wrap_10 (handler in esi; sub_63D190): the tick is taken; TRUE without a
    // fire time or when it passed (the next one is moved by the interval). al is the result;
    // the upper bits of eax are those of the tick or the new fire time (see EventHandlers.cpp).
    DWORD CheckTimer();
    // sub_63CCB0 (handler in eax; EventHandlers.cpp): CEventHandlerLinks::Unlink of the
    // handler's list with bRemove 1.
    void Unlink();

public:
    DWORD               m_dwTick;               // +04 GetTickCount()
    DWORD               m_dwNextTick;           // +08 0: no timer
    DWORD               m_dwInterval;           // +0C 0: fires once
    DWORD               m_dwKind;               // +10 3
    DWORD               m_dwEvent;              // +14 32
    CEventHandlers::LinkMap* m_pList;           // +18
    CEventHandlers*     m_pHandlers;            // +1C
    BYTE                m_byActive;             // +20 1
    BYTE                m_pad21[3];             // +21
};

C_ASSERT(sizeof(CEVENTHandler) == 0x24);

class CReferenceData;

class CInstanceItem;

struct RefObjItem;

struct RefOptionalTeleport;

struct ITEM_OPTION_BLOCK;

// GameRefDataLookup.cpp: lookups of the game server's reference data (CReferenceData,
// GS121) used by the expendable items, the quests and the siege. The containers are reached by
// their offsets until the class is ported (as in GameRefData.cpp).

// The collection book themes of the reference data (NULL without one): sub_6A0C30 (reference
// data in eax, name in edi; CBasicQuest::vf19, sub_69E9B0) by code name (+0xB70), sub_6A0DD0
// (reference data in eax, ID pushed; CBasicQuest::vf54, the collection book) by ID (+0xB64).
// sub_6A0B30 (theme ID in eax, reference data pushed, slot in esi; sub_69EC00): the item of the
// slot of the theme (1 .. the item count - 1), NULL for another slot or an unknown theme.
struct RefCollectionBookTheme;

struct RefCollectionBookItem;

// RefOptionalTeleport::IsLevelInRange (sub_4A1ED0): RefRecords.h.

// sub_4A2CE0 (key in eax, map in ecx; sub_49AFE0, sub_49DC80): value byIndex of the list of the
// key, 0 when the list is not longer than byIndex.
typedef stdext::hash_map<std::string, std::vector<DWORD_PTR>*> RefValueListMap;

DWORD_PTR RefValueListMap_Get(const std::string& strKey, RefValueListMap* pMap, BYTE byIndex);

// The siege lookups of the reference data (chunk 3).

// _AddMagicOptions, ItemDrop_AddReturnScroll and the ItemVariance_* helpers of the drops
// (RefItemDrop.obj): ServerCommon\RefDataDrop.h.
