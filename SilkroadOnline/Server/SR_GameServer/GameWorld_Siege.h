#pragma once
#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <vector>
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/EventHandlers.h"     // CEVENTHandler

class CSiegeFortress;

// ---------------------------------------------------------------------------------------------
// CGameWorld_Siege (vftable 0xB00FDC, 62 slots, 0x90 bytes; ctor 0x600C60): the world of a
// fortress war. Layer 1 is the battlefield; the fortress (slot 59) owns the structures and the
// guilds of the war (CSiegeFortress::GetWarGuilds).

// One timer of the siege world: set, and the tick it was set at.
struct SIEGE_WORLD_TIMER
{
    BYTE    bSet;           // +0
    DWORD   dwTick;         // +4
};

class CGameWorld_Siege : public CGameWorld
{
public:
    // CGameWorld_Siege::ctor (0x600C60): the timers 0, no fortress, +84 1, +88 / +8C 0 (+80 is
    // not set).
    CGameWorld_Siege();
    // sub_600D20 (scalar deleting CGameWorld_Siege::vf00 0x600D00): only the base destructor.
    virtual ~CGameWorld_Siege();

    // CGameWorld_Siege::vf10 (0x600DB0): the kinds 0 .. 5 go to slots 11, 12, 55 .. 58 (the
    // world ID asserted first); another kind is asserted (eax: the assert's).
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CGameWorld_Siege::vf16 (0x600F60, chunk 109): the timers of the world (asserted and ended
    // at the first set timer while there is no fortress): 0 every 30 s the item forges
    // (CheckItemForges); 1 after 5 s UpdateWarPlayers(0) once; 2 UpdateWarPlayers(2) once, then
    // timer 5 and +0x8C cleared; 3 the seconds left of 300 s into +0x88, then +0x84 1 and +0x88
    // 0; 5 the seconds left of 180 s into +0x8C, then 0. Every 30 s (timer 4's tick, whether
    // set or not) slot 37.
    virtual void Update();                                                          // 16
    // CGameWorld_Siege::vf28 (0x600C50): 11.0.
    virtual float GetEntryUntouchableTime();                                        // 28
    // CGameWorld_Siege::vf32 (0x6019F0): the FortressID of the fortress (record asserted), 0
    // without a fortress.
    virtual int Slot32();                                                           // 32
    // CGameWorld_Siege::vf36 (0x601700): the owner guild returns to a structure point of mode 2
    // of its world, an alliance guild to one of mode 1, another guild of the war to its own
    // structure (CSiegeFortress::GetStructTeleportPos); else, and for a player without a guild,
    // the fortress point (GetDefaultReturnPoint). FALSE (asserted; "Failed to
    // GetTeleportFortressGatePos" logged when no point is found) without the fortress.
    virtual BOOL GetReturnPoint(CGObjPC* pPC, WORD* pwWorld, WORD* pwRegion,
                                Vector3* pPos);                                     // 36
    // CGameWorld_Siege::vf37 (0x601860): the structure info (0x385F, WriteStructInfo) to every
    // player of layer 1 (one CAgentMsg); nothing without the fortress, layer 1 or an object in
    // it. eax: the release's result (else 0 / the layer count).
    virtual int Slot37();                                                           // 37
    // CGameWorld_Siege::vf38 (0x6019A0): the structure info to the player (dwPC: CGObjPC*;
    // asserted without the fortress).
    virtual void Slot38(DWORD_PTR dwPC);                                                // 38
    // CGameWorld_Siege::vf39 / vf40 (0x601A10 / 0x601B10): the players of layer 1 whose guild
    // is (39) / the objects of layer 1 minus the players whose guild is (40) in the war
    // (GetWarGuilds). 0 (asserted) without layer 1 or the fortress.
    virtual int Slot39();                                                           // 39
    virtual int Slot40();                                                           // 40
    // CGameWorld_Siege::vf41 / vf42 (0x601C20 / 0x601C40): the DWORDs +0x84 / +0x88.
    virtual int Slot41();                                                           // 41
    virtual int Slot42();                                                           // 42
    // CGameWorld_Siege::vf43 (0x601690): the gate point of the fortress (its m_dw78 in the
    // teleport map +0xB8 of the reference data). 0 (asserted) without the fortress or point.
    virtual int GetFortressGatePos(WORD* pwWorld, WORD* pwRegion, Vector3* pPos);   // 43
    // CGameWorld_Siege::vf44 (0x601C50): slot 45 is 0.
    virtual int Slot44();                                                           // 44

    // Slots 55 .. 58 (the kinds 2 .. 5 of slot 10): 55 / 56 / 58 call slot 61 with 0 / 2 / 1;
    // 57 sets the DWORD +0x8C to 180 and timer 5 and sends 0x385F {10, FortressID} to layer 1
    // (slot 25).
    virtual int Slot55(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD dwArg2);  // 55
    virtual int Slot56(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD dwArg2);  // 56
    virtual int Slot57(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD dwArg2);  // 57
    virtual int Slot58(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD dwArg2);  // 58
    // CGameWorld_Siege::vf59 (0x600C30) / vf60 (0x600C40): the fortress of the world (+0x7C);
    // slot 59 returns it.
    virtual CSiegeFortress* SetFortress(CSiegeFortress* pFortress);                 // 59
    virtual CSiegeFortress* GetFortress();                                          // 60
    // CGameWorld_Siege::vf61 (0x601100): kind 0 sets timer 1, kind 1 timer 3 and starts the
    // siege (StartSiege), kind 2 timer 2; another kind is asserted. Always 1.
    virtual int Slot61(DWORD dwKind);                                               // 61

    // GetTickCount_wrap_7 (0x600D70; world in esi; sub_5F5B60 after slot 59): every timer
    // cleared, then the first one set to now; eax the tick.
    DWORD ResetTimers();
    // CGameWorld_Siege::SetField_0x88 (0x601C30, world in eax, value in ecx) / SetField_0x8C
    // (0x601C70): eax: this.
    CGameWorld_Siege* SetDword88(DWORD dwValue);
    CGameWorld_Siege* SetDword8C(DWORD dwValue);
    // sub_601400 (__stdcall world; slot 61 kind 1): the DWORD +0x84 0, +0x88 300; every guild
    // of the war gets the fortress guild info in world 1 / layer 1 (CGameWorldMgr::
    // SendFortressGuildInfo); the players of layer 1 not in the war get the fortress info, the
    // others are moved to a structure point of mode 1 (slot 222 with mode 2). 1; 0 (asserted)
    // without layer 1 or the fortress.
    int StartSiege();
    // sub_601C90 (world in edi): a structure point of mode 1 of the fortress (Slot32) into the
    // outputs; 1, 0 without one.
    int GetDefaultReturnPoint(WORD* pwWorld, WORD* pwRegion, Vector3* pPos);
    // sub_601170 (__stdcall world, kind; Update timers 1 / 2; chunk 109): the players of layer 1
    // (a NULL object asserted). Kind 2 (the siege end): the rank buff ends (EndRankBuff) and a
    // player whose guild is not on the owner side (m_setOwnerGuild) moves to the fortress gate
    // (slot 222, mode 2); then the guild sets are emptied and the battle records freed. Other
    // kinds: a player of another guild than the owner guild (or with no owner) moves to the
    // gate; for kind 0 an owner player gets the fortress info B. Nothing (asserted) without
    // layer 1, the gate point or the fortress.
    void UpdateWarPlayers(DWORD dwKind);

public:
    // +4C timers: 0 ResetTimers, 1 slot 61 kind 0, 2 kind 2, 3 kind 1, 5 slot 57.
    SIEGE_WORLD_TIMER       m_aTimer[6];        // +4C
    CSiegeFortress*         m_pFortress;        // +7C slot 59
    DWORD                   m_dw80;             // +80
    DWORD                   m_dw84;             // +84 (1) slot 41, 0 by StartSiege
    DWORD                   m_dw88;             // +88 slot 42, SetDword88
    DWORD                   m_dw8C;             // +8C slot 45, SetDword8C

private:
    int CountWarPlayers(int* pnUsers);
};

C_ASSERT(FIELD_OFFSET(CGameWorld_Siege, m_aTimer) == 0x4C);

C_ASSERT(FIELD_OFFSET(CGameWorld_Siege, m_pFortress) == 0x7C);

C_ASSERT(sizeof(CGameWorld_Siege) == 0x90);

// ---------------------------------------------------------------------------------------------
// The event handlers of the Roc top world (0x24 bytes each, base CEVENTHandler; the constructors
// 0x5FF8B0 .. 0x600000 are the base constructor and the vftable, the destructors the base
// destructor). Their slot 1 comes with chunks 94 / 95 / 108 (OnTimer, OnSealStoneSpawnMonsterDead) / 110.

#define ROCTOP_WORLD_EVENT_HANDLER(Name)                                                    \
    class Name : public CEVENTHandler                                                       \
    {                                                                                       \
    public:                                                                                 \
        virtual int Handle(CGameEventArg* pArg);                                            \
    };                                                                                      \
    C_ASSERT(sizeof(Name) == 0x24);

namespace ROCTOP_WORLD_EVENT_HANDLERS
{
ROCTOP_WORLD_EVENT_HANDLER(OnUpdate_InitialSpawn)                   // slot 1 0x5FE7D0
ROCTOP_WORLD_EVENT_HANDLER(OnUpdate)                                // slot 1 0x5FEE10
ROCTOP_WORLD_EVENT_HANDLER(OnTimer_Second)                          // slot 1 0x5FD6E0
ROCTOP_WORLD_EVENT_HANDLER(OnTimer)                                 // slot 1 0x5FD840 (spirits)
ROCTOP_WORLD_EVENT_HANDLER(OnTimer_Second_WorldClosed)              // slot 1 0x5FD220
ROCTOP_WORLD_EVENT_HANDLER(OnRocDead)                               // slot 1 0x5FE000
ROCTOP_WORLD_EVENT_HANDLER(OnTimer_Second_SendMessageTimeRemaining) // slot 1 0x5FD0B0
ROCTOP_WORLD_EVENT_HANDLER(OnSealStoneSpawnMonsterDead)             // slot 1 0x5FE610
ROCTOP_WORLD_EVENT_HANDLER(OnSoulDead)                              // slot 1 0x5FD4A0
ROCTOP_WORLD_EVENT_HANDLER(OnSealStoneDead)                         // slot 1 0x5FE580
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_RocFront (vftable 0xB00824, 55 slots; ctor 0x5FBCA0 = the base and the vftable, so
// 0x4C bytes like CGameWorld; dtor sub_5FBD20 only the base destructor, deleting slot 0
// 0x5FBD00): the world in front of the Roc mountain. Declared by chunk 80; the update handlers
// (0x24 bytes, the base constructor and the vftable: 0x5FCD90 / 0x5FCDF0) get their slot 1
// with chunk 94, the other handlers of the world (OnPartyStatusChanged 0xB00904, OnDead
// 0xB00910, OnLeaveWorld 0xB0091C; ctors 0x5FC7F0 / 0x5FC790 / 0x5FC850: the base and the
// vftable) come with chunk 95. OnUpdate_InitialSpawn hangs OnDead on the Tahomet Roc monster and
// OnLeaveWorld / OnPartyStatusChanged on the layer.

namespace ROCFRONT_WORLD_EVENT_HANDLERS
{
ROCTOP_WORLD_EVENT_HANDLER(OnUpdate_InitialSpawn)                   // slot 1 0x5FC420
ROCTOP_WORLD_EVENT_HANDLER(OnUpdate)                                // slot 1 0x5FCA00
ROCTOP_WORLD_EVENT_HANDLER(OnPartyStatusChanged)                    // slot 1 0x5FBD70
ROCTOP_WORLD_EVENT_HANDLER(OnDead)                                  // slot 1 0x5FBE10

// OnLeaveWorld (0x28 bytes): +0x24 the OnPartyStatusChanged handler of the same layer, switched
// off when a player leaves.
class OnLeaveWorld : public CEVENTHandler
{
public:
    // 0x5FC850: the base and the vftable; +0x24 stays unset (set right after by
    // OnUpdate_InitialSpawn), NULL here.
    OnLeaveWorld() : m_pPartyHandler(NULL) {}
    virtual int Handle(CGameEventArg* pArg);                        // slot 1 0x5FC3B0

public:
    CEVENTHandler*  m_pPartyHandler;    // +24 set by OnUpdate_InitialSpawn
};

C_ASSERT(sizeof(OnLeaveWorld) == 0x28);
}

class CGameWorld_RocFront : public CGameWorld
{
public:
    CGameWorld_RocFront() {}
    virtual ~CGameWorld_RocFront() {}

    // Slot 10 (sub_5EE6B0, the folded body of CGameWorld_RocTop::Slot10): the world ID must be
    // the reference's (asserted otherwise, 0). eax: the reference.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CGameWorld_RocFront::vf13 (0x5FCCA0): CGameWorld::CreateLayer; a new layer gets the
    // handlers OnUpdate_InitialSpawn and OnUpdate (kind 2, event 19). eax: the layer.
    virtual CGameWorldLayer* CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult);                          // 13
    // CGameWorld_RocFront::vf14 (0x5FCF30): CGameWorld::OnObjectEnter; an object without event
    // handlers is asserted; otherwise only IsMonster and IsPC (twice for a player) are called
    // (the registrations of the source are empty). al: the base's result.
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CGameWorld_RocFront::vf15 (0x5FCF90): CGameWorld::OnPCLeave, then IsPC of the player
    // (result unused). al: the base's result.
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15
};

C_ASSERT(sizeof(CGameWorld_RocFront) == 0x4C);

// ---------------------------------------------------------------------------------------------
// CGameWorld_RocTop (vftable 0xB00DEC, 55 slots, 0x50 bytes; ctor 0x5FCFE0, dtor sub_5FD060): the
// instance world of the Roc top (INS_ROC_TOP). A new layer gets its RocTop_* layer data and the
// update handlers; the Roc and the seal stone monsters get their timers and death handlers when
// they enter; the manager g_pRocTopManager keeps the key of the open layer.

class CGameWorld_RocTop : public CGameWorld
{
public:
    // CGameWorld_RocTop::ctor (0x5FCFE0): the base, then m_dw3C 1.
    CGameWorld_RocTop();
    // sub_5FD060 (scalar deleting CGameWorld_RocTop::vf00 0x5FD040): only the base destructor.
    virtual ~CGameWorld_RocTop();

    // Slot 10 (sub_5EE6B0, shared with the battle arena, Chin, flag and Roc front worlds):
    // the world ID must be the reference's (asserted otherwise). eax: the reference (or the
    // assert's result), the callers ignore it.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CGameWorld_RocTop::vf13 (0x5FF660): CGameWorld::CreateLayer; a new layer gets the
    // RocTop_* data (Initialstage 0, the last time now, the four spirit counters 1, the rest 0),
    // the handlers OnUpdate_InitialSpawn and OnUpdate (kind 2, event 19), then Initialstage 1.
    // In every case m_dwCloseTick is now + 600000.
    virtual CGameWorldLayer* CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult);                          // 13
    // CGameWorld_RocTop::vf14 (0x5FFA50): CGameWorld::OnObjectEnter; a monster MOB_RM_ROC gets
    // its timers (OnTimer_Second 1 h, OnTimer every 5 min, OnTimer_Second_WorldClosed 3.5 h, six
    // remaining time messages), OnRocDead and becomes RocTop_pRocObject; MOB_RM_TAHOMET_ROC /
    // MOB_RM_WINGTRIBEKNIGHT get OnSealStoneSpawnMonsterDead; every monster is logged, every
    // player logs the user count of the layer. An object without handlers is asserted. al: the
    // base's result.
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CGameWorld_RocTop::vf15 (0x600300): CGameWorld::OnPCLeave, then the user count of the
    // layer is logged for a player. al: the base's result.
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15
    // CGameWorld_RocTop::vf16 (0x600350, chunk 110).
    virtual void Update();                                                          // 16
    // CGameWorld_RocTop::vf20 (0x6004E0): in INS_ROC_TOP a player riding a COS or with a cart
    // may not enter (0x1C30); else CGameWorld::CheckEnter.
    virtual DWORD CheckEnter(CGObjPC* pPC, WORD wLayerID);                          // 20
    // CGameWorld_RocTop::vf47 (0x600460): an existing layer of the key becomes the manager's
    // world key (1); else asserted, 0.
    virtual BYTE CheckWorldLayer(const WORD* pwWorldLayer);                         // 47
    // CGameWorld_RocTop::vf48 (0x6004B0): 0 for INS_ROC_TOP, else 1.
    virtual int IsCosRidingAllowed();                                               // 48

public:
    DWORD   m_dwCloseTick;      // +4C set by slot 13
};

C_ASSERT(FIELD_OFFSET(CGameWorld_RocTop, m_dwCloseTick) == 0x4C);

C_ASSERT(sizeof(CGameWorld_RocTop) == 0x50);
