#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"

class CGEventDaemon;
struct EDA_SpawnGObj;
struct RefObjCommon;
struct ED_POS;
struct NavPlace;

// EventDaemon.h: the leaf functions of the game server's event daemons (CGEventDaemon, a game
// object linked in CClassLink<CGEventDaemon> 0xC826E0 .., pooled at 0xD15588) and of their
// actions (CEventDaemon_Action and the CEDA_* actions; CGEventDaemon: GEventDaemon.h). The classes
// come with later chunks.

// CEventDaemon_Action (vftable 0xB02290, 5 slots; scalar deleting destructor 0x60EA80): the
// base of the actions of an event daemon (CEDA_MessageShower, CEDA_ObjSpawner) with two DWORDs.
class CEventDaemon_Action
{
public:
    // 0x60EA80 (scalar deleting): only the vftable store.
    virtual ~CEventDaemon_Action() {}                                       // 0 (0x60EA80)
    // CEventDaemon_Action::vf01 (0x60EC30): stores both values; TRUE.
    virtual BOOL Init(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                      // 1
    // CEventDaemon_Action::vf02 (0x60EA70): clears both values; FALSE.
    virtual BOOL Reset();                                                   // 2
    // Slot 3 is pure here (CEDA_MessageShower::vf03 0x60EC90, CEDA_ObjSpawner::vf03 0x60EDD0):
    // the action at a tick of the daemon (CGEventDaemon::OnTick: the tick, the tick count).
    virtual void OnTick(DWORD dwTick, DWORD dwTickCount) = 0;               // 3
    // Slot 4: the release to the pool of the derived action (CEDA_MessageShower::vf04 0x60EC60,
    // CEDA_ObjSpawner::vf04 0x60ED90).
    virtual void Release() = 0;                                             // 4

public:
    DWORD_PTR   m_dwParam1;     // +04
    DWORD_PTR   m_dwParam2;     // +08
};

// CEDA_ObjSpawner (vftable 0xB022C0, 0x18 bytes; pooled, CQue_CEDA_ObjSpawner 0xD15518): the
// action that spawns the monsters (and the pandora box mobs) or items of an EDA_SpawnGObj.
// m_dwParam1 is the daemon (CGEventDaemon), m_dwParam2 the spawn description (EDA_SpawnGObj).
class CEDA_ObjSpawner : public CEventDaemon_Action
{
public:
    // CEDA_ObjSpawner::ctor (0x60EB50, inlined in sub_610A10): both values 0, the level -1,
    // the spawn index 0.
    CEDA_ObjSpawner()
        : m_nLevel(-1),
          m_dwSpawnIndex(0)
    {
        m_dwParam1 = 0;
        m_dwParam2 = 0;
    }
    // CEDA_ObjSpawner::dtor (0x60EBB0; vector deleting 0x610D90): the vftables only.
    virtual ~CEDA_ObjSpawner() {}
    // CEDA_ObjSpawner::vf02 (0x60EDC0): both values 0 and the level -1; FALSE.
    virtual BOOL Reset();                                                   // 2
    // CEDA_ObjSpawner::vf03 (0x60EDD0): kind 0 SpawnMonsters, kind 1 SpawnItems; another kind
    // is asserted.
    virtual void OnTick(DWORD dwTick, DWORD dwTickCount);                   // 3
    // CEDA_ObjSpawner::vf04 (0x60ED90): the in-use byte goes, then the pool (no reset);
    // "why do you about to delete already deleted !!! [CEDA_ObjSpawner]" and an assert when it
    // was not in use.
    virtual void Release();                                                 // 4
    void ResetForPool() {}

    // sub_60ED80 (CGEventDaemon::Initialize for action type 0): an action from the pool, the
    // in-use byte set (no constructor call: the pool blocks are constructed).
    static CEDA_ObjSpawner* New();

    CGEventDaemon* GetDaemon() const { return (CGEventDaemon*)m_dwParam1; }
    EDA_SpawnGObj* GetSpawnData() const { return (EDA_SpawnGObj*)m_dwParam2; }

    // CEDA_ObjSpawner::DecideMonsterToSpawn (0x60EE10, __stdcall action, tick): mode 1 the
    // reference object of the list (in order with m_by20: the spawn index, or tick - 1 when it
    // is no pandora; else random; the end of the list finishes the pandora and gives NULL); mode
    // 0 a random monster of the level (m_by20: the levels in order from m_byCount up to m_by25,
    // else a random level of the range). NULL (logged) when there is none.
    const RefObjCommon* DecideMonsterToSpawn(int nTick);
    // sub_60F070 (tick in ecx, tick count in eax, action pushed; OnTick kind 0): a pandora (mode 1)
    // with a box: tick 1 registers the box, the last tick finishes it, every tick lowers its HP;
    // monsters spawn only while none of its own lives. Then m_by19 (1 .. 100) monsters of
    // DecideMonsterToSpawn (TypeID 1-1-2-1 only) within 50 of the place, each sent to a place
    // within 50 of the move place (m_byPosMode 0). A pandora counts the spawn and its box casts
    // the attack skill. Nothing (logged) when a place has no cell.
    void SpawnMonsters(int nTick, int nTickCount);
    // sub_60F450 (action in eax): the box gets the daemon's job name and its dead handler.
    void RegisterPandora();
    // sub_60F4A0 (action in eax): a pandora box takes the damage of its max HP and is
    // forgotten.
    void FinishPandora();
    // sub_60F4F0 (tick count in ebx; action, tick pushed): the HP of the box (per mille) is
    // lowered to the remaining time; a box without a record is logged ("Invalid Pandora") and
    // forgotten.
    void UpdatePandoraHP(int nTickCount, int nTick);
    // sub_60F620 (__stdcall action): the box uses MSKILL_EVENT_PANDORA_ATTACK01.
    void CastPandoraSkill();
    // sub_60FC60 (action in ebx; position, reference object, count pushed; sub_60F710): an item
    // of the reference object (a new record of instance table 4) dropped at the position in
    // the daemon's world. 1, or 0 (the record released or the item removed) on failure.
    int SpawnItem(const ED_POS* pPos, const RefObjCommon* pRef, WORD wCount);
    // sub_60F710 (__stdcall action; OnTick kind 1): m_by19 items of the reference m_dw27C (the
    // count 1 .. 100): SpawnEquipItem with the plus m_by280 (1 .. 8) and the flags m_by284 for an
    // equipment item, else SpawnItem with the stack m_w282 (1 .. MaxStack); the clamped values
    // are stored back.
    void SpawnItems();
    // sub_60F8A0 (plus in cl, reference in edx; action, position, flags pushed): an equipment
    // item dropped at the position (flag 1 variance, flag 2 MATTR_NOT_REPARABLE). 1 or 0.
    int SpawnEquipItem(const ED_POS* pPos, const RefObjCommon* pRef, BYTE byPlus, BYTE byFlags);
    // sub_60EF40 (place in edi, out in esi, range pushed): a random place 0 .. fRange from the
    // place (the distance in three bands: 50 % the outer, 30 % the middle, 20 % the inner
    // third); TRUE when the move to it is free (ResolveMove 0), else the place itself and FALSE.
    static BOOL GetRandomPlace(const NavPlace* pFrom, NavPlace* pOut, float fRange);

public:
    BYTE    m_bInUse;           // +0C
    int     m_nLevel;           // +10 the level cursor of mode 0 with m_by20 (-1: not started)
    DWORD   m_dwSpawnIndex;     // +14 the spawns of a pandora

    // 0xD15518 (dynamic initializer sub_610130, no arguments: 500 per block).
    static CChunkAllocatorST<CEDA_ObjSpawner> s_Pool;
};

C_ASSERT(sizeof(CEDA_ObjSpawner) == 0x18);

// CEDA_MessageShower (vftable 0xB022A8, 0x10 bytes; pooled, CQue_CEDA_MessageShower 0xB022D8):
// the action that shows the texts of an EDA_ShowMsg.
class CEDA_MessageShower : public CEventDaemon_Action
{
public:
    // CEDA_MessageShower::ctor (0x60EAA0): both values 0.
    CEDA_MessageShower()
    {
        m_dwParam1 = 0;
        m_dwParam2 = 0;
    }
    // vector deleting 0x610D30: the vftables only.
    virtual ~CEDA_MessageShower() {}
    // CEDA_MessageShower::vf03 (0x60EC90): text (tick - 1) % count of the description to every
    // player (0x300C {0x0C0B, text}, CGameWorldMgr::Broadcast, which releases it). No text:
    // asserted.
    virtual void OnTick(DWORD dwTick, DWORD dwTickCount);                   // 3
    // CEDA_MessageShower::vf04 (0x60EC60): an action in use goes back to the pool (no reset);
    // else "why do you about to delete already deleted !!! [CEDA_MessageShower]" and an assert.
    virtual void Release();                                                 // 4

    // sub_60EC50 (CGEventDaemon::Initialize for action type 1): an action from the pool, the
    // in-use byte set.
    static CEDA_MessageShower* New();

public:
    BYTE    m_bInUse;           // +0C

    // 0xD154B8 (dynamic initializer sub_60FEB0, no arguments: 500 per block).
    static CChunkAllocatorST<CEDA_MessageShower> s_Pool;
};

C_ASSERT(sizeof(CEDA_MessageShower) == 0x10);
