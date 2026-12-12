#include "SR_GameServer/GameTriggerEvent_WORLD_ENTRANCE.h"

#include "BSLib/BSDebug.h"
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameReferenceData
#include "SR_GameServer/GameTriggerAction.h"   // CGameTrigger::OnEvent

// GameTriggerEvent_WORLD_ENTRANCE.cpp: the leaf events of the game triggers and the event
// factory (0x698980 .. 0x69DA90). The members of the ported chunks only.

// sub_699A30 .. sub_699B70 (CGameTriggerEvent_*::Create)
#define GAME_TRIGGER_DEFINE_CREATE(Class)                                                   \
    Class* Class::Create()                                                                  \
    {                                                                                       \
        return PoolObject_Alloc<Class>();                                                   \
    }

GAME_TRIGGER_DEFINE_CREATE(CGameTriggerEvent_WORLD_CREATE)          // sub_699A30
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerEvent_WORLD_ENTRANCE)        // sub_699A80
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerEvent_SELECT_TALK_WINDOW)    // sub_699AD0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerEvent_POSITION_EVENTZONE)    // sub_699B20
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerEvent_MONSTER_KILL)          // sub_699B70

// The constructor and slot 4 of a leaf event (CGameTriggerEvent_MONSTER_KILL::ctor 0x699900 /
// vf04 0x699B80; the other leaf classes come with chunks 81 / 87 / 96). The constructor calls
// CGameTriggerCommon's slot 1 directly (not the event's), then clears the trigger.
#define GAME_TRIGGER_DEFINE_LEAF(Class)                                                     \
    Class::Class()                                                                          \
    {                                                                                       \
        CGameTriggerCommon::Clear();                                                        \
        m_pTrigger = NULL;                                                                  \
    }                                                                                       \
    void Class::Release()                                                                   \
    {                                                                                       \
        PoolObject_Release(this, #Class);                                                   \
    }

GAME_TRIGGER_DEFINE_LEAF(CGameTriggerEvent_MONSTER_KILL)            // 0x699900 / 0x699B80
GAME_TRIGGER_DEFINE_LEAF(CGameTriggerEvent_WORLD_CREATE)            // 0x6995B0 / 0x699A40
GAME_TRIGGER_DEFINE_LEAF(CGameTriggerEvent_WORLD_ENTRANCE)          // 0x699690 / 0x699A90
GAME_TRIGGER_DEFINE_LEAF(CGameTriggerEvent_SELECT_TALK_WINDOW)      // 0x699770 / 0x699AE0

// CGameTriggerEvent_POSITION_EVENTZONE::ctor (0x699850, chunk 96): only the base and the
// vftable (no Clear, the trigger left as the base sets it).
CGameTriggerEvent_POSITION_EVENTZONE::CGameTriggerEvent_POSITION_EVENTZONE()
{
}

// CGameTriggerEvent_POSITION_EVENTZONE::vf04 (0x699B30, chunk 96)
void CGameTriggerEvent_POSITION_EVENTZONE::Release()
{
    PoolObject_Release(this, "CGameTriggerEvent_POSITION_EVENTZONE");
}

// sub_699620 / sub_699700 / sub_6997E0 / sub_699970: the leaf destructors (CGameTriggerCommon's slot 1
// called directly, the trigger NULL, then ~CGameTriggerEvent sub_67D360).
#define GAME_TRIGGER_DEFINE_LEAF_DTOR(Class)                                                \
    Class::~Class()                                                                         \
    {                                                                                       \
        CGameTriggerCommon::Clear();                                                        \
        m_pTrigger = NULL;                                                                  \
    }

GAME_TRIGGER_DEFINE_LEAF_DTOR(CGameTriggerEvent_WORLD_CREATE)       // sub_699620 (chunk 111)
GAME_TRIGGER_DEFINE_LEAF_DTOR(CGameTriggerEvent_WORLD_ENTRANCE)     // sub_699700
GAME_TRIGGER_DEFINE_LEAF_DTOR(CGameTriggerEvent_SELECT_TALK_WINDOW) // sub_6997E0
GAME_TRIGGER_DEFINE_LEAF_DTOR(CGameTriggerEvent_MONSTER_KILL)       // sub_699970

// sub_6998B0: only the base.
CGameTriggerEvent_POSITION_EVENTZONE::~CGameTriggerEvent_POSITION_EVENTZONE()
{
}

// The pool of the leaf (0xD16B70; its dynamic initializer, chunk 28, passes no init function and
// 500 items per block).
CChunkAllocatorST<CGameTriggerEvent_MONSTER_KILL> CGameTriggerEvent_MONSTER_KILL::s_Pool(
    NULL, 0, 500, "CGameTriggerEvent_MONSTER_KILL");

// The pool of CGameTriggerEvent_WORLD_CREATE (0xD169F0; its dynamic initializer near 0x699EB0
// sets 500 items per block like the one of 0xD16B70).
CChunkAllocatorST<CGameTriggerEvent_WORLD_CREATE> CGameTriggerEvent_WORLD_CREATE::s_Pool(
    NULL, 0, 500, "CGameTriggerEvent_WORLD_CREATE");

// The pools of CGameTriggerEvent_SELECT_TALK_WINDOW (0xD16AB0, dynamic initializer sub_69A3A0)
// and CGameTriggerEvent_POSITION_EVENTZONE (0xD16B10, sub_69A620): 500 items per block like
// the one of 0xD16B70.
CChunkAllocatorST<CGameTriggerEvent_SELECT_TALK_WINDOW>
    CGameTriggerEvent_SELECT_TALK_WINDOW::s_Pool(NULL, 0, 500,
                                                 "CGameTriggerEvent_SELECT_TALK_WINDOW");
CChunkAllocatorST<CGameTriggerEvent_POSITION_EVENTZONE>
    CGameTriggerEvent_POSITION_EVENTZONE::s_Pool(NULL, 0, 500,
                                                 "CGameTriggerEvent_POSITION_EVENTZONE");

// sub_6999F0: slot 3 of the five leaf events (one folded body): the trigger of the event (when
// set) gets the event. The binary leaves the trigger's / the test's eax; FireEvents ignores it.
#define GAME_TRIGGER_DEFINE_ON_EVENT(Class)                                                 \
    int Class::OnEvent(const DWORD* pdwType, CGameEventArg* pArg)                           \
    {                                                                                       \
        CGameTrigger* pTrigger = m_pTrigger;                                                \
        if (pTrigger)                                                                       \
            pTrigger->OnEvent(pdwType, pArg);                                               \
        return 0;                                                                           \
    }

GAME_TRIGGER_DEFINE_ON_EVENT(CGameTriggerEvent_WORLD_CREATE)
GAME_TRIGGER_DEFINE_ON_EVENT(CGameTriggerEvent_WORLD_ENTRANCE)
GAME_TRIGGER_DEFINE_ON_EVENT(CGameTriggerEvent_SELECT_TALK_WINDOW)
GAME_TRIGGER_DEFINE_ON_EVENT(CGameTriggerEvent_POSITION_EVENTZONE)
GAME_TRIGGER_DEFINE_ON_EVENT(CGameTriggerEvent_MONSTER_KILL)

// sub_699DA0
// sub_699CF0 (chunk 95)
void CGameTriggerEventComposite::ReleaseEvents()
{
    for (size_t i = 0; !m_vecEvent.empty() && i < m_vecEvent.size(); ++i)
        m_vecEvent[i]->Release();
    m_vecEvent.clear();
}

// sub_699CC0 (chunk 95)
int CGameTriggerEventComposite::ResetEvents()
{
    if (!m_vecEvent.empty())
        ReleaseEvents();
    return 1;
}

// CGameTriggerEventComposite::vf04 (0x699D90, chunk 95).
void CGameTriggerEventComposite::Release()
{
    ReleaseEvents();
}

// sub_699DA0
int CGameTriggerEventComposite::AddEvent(CGameTriggerEvent* pEvent)
{
    if (!pEvent)
        return 0;
    m_vecEvent.push_back(pEvent);
    return 1;
}

// CGameTriggerEvent::vf01 (chunk 60)
void CGameTriggerEvent::Clear()
{
    CGameTriggerCommon::Clear();
    m_pTrigger = NULL;
}

// CGameTriggerEvent::vf05 (chunk 60): the second column of the row (Value) is the ID of its
// _RefTriggerCommon row; the reference data is asserted.
int CGameTriggerEvent::Init(const RefTriggerEvent* pRef, CGameTrigger* pTrigger)
{
    if (!pRef || !pTrigger)
        return 0;
    const RefTriggerCommon* pCommon = GetSingleton_CGameReferenceData()->FindTriggerCommon(pRef->Value);
    if (!CGameTriggerCommon::SetFromRef(pCommon))
        return 0;
    m_pTrigger = pTrigger;
    return 1;
}

// sub_699BC0: the switch over TID2 / TID3 of the common row (asm; the low bytes of the
// shorts).
CGameTriggerEvent* CGameTriggerEvent::Create(const RefTriggerEvent* pRef, CGameTrigger* pTrigger)
{
    if (!pRef || !pTrigger)
    {
        BSAssertFail();
        return NULL;
    }
    const RefTriggerCommon* pCommon = GetSingleton_CGameReferenceData()->FindTriggerCommon(pRef->Value);
    CGameTriggerEvent* pEvent = NULL;
    BOOL bKnown = FALSE;
    if (pCommon && (BYTE)pCommon->TID1 == 1)
    {
        BYTE byTID2 = (BYTE)pCommon->TID2;
        BYTE byTID3 = (BYTE)pCommon->TID3;
        bKnown = TRUE;
        if (byTID2 == 1 && byTID3 == 1)
            pEvent = CGameTriggerEvent_WORLD_CREATE::Create();
        else if (byTID2 == 1 && byTID3 == 2)
            pEvent = CGameTriggerEvent_WORLD_ENTRANCE::Create();
        else if (byTID2 == 2 && byTID3 == 1)
            pEvent = CGameTriggerEvent_SELECT_TALK_WINDOW::Create();
        else if (byTID2 == 3 && byTID3 == 1)
            pEvent = CGameTriggerEvent_POSITION_EVENTZONE::Create();
        else if (byTID2 == 4 && byTID3 == 1)
            pEvent = CGameTriggerEvent_MONSTER_KILL::Create();
        else
            bKnown = FALSE;
    }
    if (!bKnown)
    {
        BSAssertFail();
        return NULL;
    }
    if (!pEvent)
        return NULL;
    if (pEvent->Init(pRef, pTrigger) != 1)
    {
        pEvent->Release();                      // a failed set-up goes back to its pool
        return NULL;
    }
    return pEvent;
}

// ---------------------------------------------------------------------------------------------
// 0x699D80 (C111): one folded body "assert, retn 8" for CGameTriggerEventComposite's slot 3,
// the slots 3 of CGameTriggerAction_CREATEOBJECT_STRUCT / _SWITCH_TELEPORT (and slot 223 of
// CGObjMob / CGObjPC, inline in their headers). eax: the assert's (0 here).

int CGameTriggerEventComposite::OnEvent(const DWORD* /*pdwType*/, CGameEventArg* /*pArg*/)
{
    BSAssertFail();
    return 0;
}

INT_PTR CGameTriggerAction_CREATEOBJECT_STRUCT::Execute(const DWORD* /*pdwType*/,
                                                   CGameEventArg* /*pArg*/)
{
    BSAssertFail();
    return 0;
}

INT_PTR CGameTriggerAction_SWITCH_TELEPORT::Execute(const DWORD* /*pdwType*/,
                                                    CGameEventArg* /*pArg*/)
{
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The pool of CGameTriggerEvent_WORLD_ENTRANCE (LINKGAP pass; no init function, 500 per block,
// the name from its SetName instance 0x69AE80).
CChunkAllocatorST<CGameTriggerEvent_WORLD_ENTRANCE> CGameTriggerEvent_WORLD_ENTRANCE::s_Pool(NULL, 0, 500,
    "CGameTriggerEvent_WORLD_ENTRANCE");                            // 0xD16A50, initializer 0x69A120
