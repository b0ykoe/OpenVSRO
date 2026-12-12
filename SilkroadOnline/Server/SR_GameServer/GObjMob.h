#pragma once

#include <winsock2.h>
#include <windows.h>
#include <string>

#include "BSLib/ChunkAllocator.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/GameServerExtern.h"
#include "BSLib/SingletonT.h"

class CByteStream;

class CGameEventArg;
class CEDA_ObjSpawner;

class CGEventDaemon;

class CGObjMob;

// GObjMob.cpp: the monster (CGObjMob): its rarity (+0x1CD8: the class in the low nibble, the
// type in the high nibble), the life timers, the drops of its inventory, the unique kill notice,
// the monster pair of a summon and the PANDORA_BOX_100LV event handlers; the pool of the
// monsters and its getter GObjPool_New1_2_1 (GObjFactory.h).

// The rarity classes of the low nibble of +0x1CD8 (slot 75 GetMonsterClass): 1, 4, 6 make the
// monster bigger (slot 344) and faster (slot 215); 3 is a unique monster (slot 398 notice).
enum
{
    MOB_CLASS_UNIQUE    = 3,
};

// The link of a monster pair (+0x1D1C, sub_4C2710 / sub_4C2740): 0 the partner takes the full
// damage of the monster's death, 1 only the links are cleared.
enum
{
    MOB_LINK_SHARE_DEATH    = 0,
    MOB_LINK_UNLINK         = 1,
};

// ---------------------------------------------------------------------------------------------
// CGObjMob (vftable 0xAEDDAC, 400 slots; CBase at +4 with vftable 0xAEE3F0): runtime class
// 0xADEB68 ("CGObjMob", 0x1D28 bytes, no factory, base CGObjNPC 0xADEB54). The bodies of slots
// 317, 318, 356, 357, 394 and 395 are of GS45 (0x52A8E0, 0x52D710, 0x5298C0, 0x52CA70, 0x529110,
// 0x52BF20).
//
// Members (by offset):
//   +1CD8 BYTE m_byRarity, +1CDC float m_fRarityScale (sub_4C1550), +1CE0 DWORD m_dwLifeTime
//   (ms left, -1: none), +1CE4 DWORD m_dwRandom (rand() % 256 at reset, a BYTE in the spawn
//   stream), +1CE8 / +1CEC the quest timer and its flag, +1CF0 / +1CF4 the world timer and its
//   flag, +1CF8 std::string m_strDaemonName (the event daemon that spawned the monster),
//   +1D14 BYTE m_bySummonValue, +1D18 CGObjMob* m_pLinkedMob, +1D1C BYTE m_byLinkType,
//   +1D20 DWORD m_dw1D20, +1D24 DWORD m_dw1D24; sizeof 0x1D28.

class CGObjMob : public CGObjNPC
{
    BS_DECLARE_RUNTIME_CLASS(CGObjMob)                  // CBase slot 0 (0x4C0E60)

public:
    // CGObjMob::ctor (0x4C0F10; the pool block constructor of sub_4C2BB0)
    CGObjMob();
    // CGObjMob::dtor (0x4C0F90; deleting sub_4C2EB0 through the CBase thunk 0x4C3420)
    virtual ~CGObjMob();

    // sub_4C1030 (slot 0)
    virtual void Reset();                                   // 0
    // CGObjMob::vf75 (0x4C1C60)
    virtual BYTE GetMonsterClass();                         // 75
    // CGObjMob::vf184 (0x4C1E40): pPlace gets the place (GOBJ_PLACE*), pwAngle the angle in
    // degrees; the trap message 0x330F goes to the region and the monster dies.
    virtual int REH_OnTrapped(DWORD dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3); // 184
    // CGObjMob::vf191 (0x4C21B0): event 30 (on) / 31 (off) of the command source.
    virtual BOOL ActivateAI(DWORD dwArg1);                  // 191
    // CGObjMob::vf192 (0x4C1C70)
    virtual BYTE GetMonsterType();                          // 192
    // CGObjMob::vf193 (0x4C0DD0): type 1 of the high nibble.
    virtual int IsPartySupportMonster();                    // 193
    // CGObjMob::vf211 (0x4C1700): the life timers.
    virtual void Update(float fElapsed);                    // 211
    // CGObjMob::vf212 (0x4C10C0): dwArg5 is the spawn argument (+0x50: the rarity).
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    // CGObjMob::vf213 (0x4C0EB0): back to s_Pool.
    virtual void FreeToPool(CGObj** ppObj);                 // 213
    // j_CGObjNPC::vf214 (0x4C10B0, a jump to CGObjNPC::vf214)
    virtual void Release() { CGObjNPC::Release(); }        // 214
    // CGObjMob::vf215 (0x4C1690): the speeds scaled by the rarity.
    virtual void PostInitialize();                          // 215
    // 0x699D80 (folded: an assert, then retn 8; C111 - formerly an empty body)
    virtual void SetID64(__int64 nID64) { BSAssertFail(); } // 223
    // sub_4DDCC0 (folded): the DWORD +0x20 of the record, the high DWORD 0.
    virtual __int64 GetID64()
    {
        return (__int64)(DWORD)((CInstanceCOS*)m_pRecord)->ID;
    }                                                       // 224
    // CGObjMob::vf235 (0x4C1270): a monster outside a region (or in a region whose block +0x10
    // has no BYTE +2) dies.
    virtual void SetRegion(void* pRegion);                  // 235
    // CGObjMob::vf236 (0x4C1E00): event 13 of the command source first.
    virtual BOOL ChangeRegionLink(void* pLink, DWORD dwArg2, BYTE byReason); // 236
    // CGObjMob::vf294 (0x4C1930)
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    // Provided by GS45: CGObjMob::vf317 (0x52A8E0) / vf318 (0x52D710).
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);  // 317
    // 318
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    // CGObjMob::vf322 (0x4C1C30): a hit keeps a thief / hunter monster 20 s longer.
    virtual void OnDamageDealt(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3); // 322
    // CGObjMob::vf344 (0x4C1BF0): BCRadius scaled by the rarity.
    virtual WORD GetBCRadius();                             // 344
    // CGObjMob::vf346 (0x4C19F0): the HP parameter 3 by the rarity.
    virtual void LoadRefParams(DWORD dwArg1);               // 346
    // CGObjMob::vf349 (0x4C12B0): the drops of the monster into its inventory; dwArg1 is the
    // spawn argument (+0x50: the rarity).
    virtual int CreateInventory(DWORD_PTR dwArg1);              // 349
    // Provided by GS45: CGObjMob::vf356 (0x5298C0) / vf357 (0x52CA70).
    virtual int IsEnemyDefault(DWORD_PTR dwArg1);               // 356
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);               // 357
    // CGObjMob::vf359 (0x4C15C0)
    virtual float vf359();                                  // 359
    // CGObjMob::vf362 (0x4C1B00): MaxContain of the reference object as HP.
    virtual void RegenerateHPMP();                          // 362
    // CGObjMob::vf364 (0x4C2070) / vf366 (0x4C1F30): events 31 / 20 of kind 1.
    virtual void OnTick1s();                                // 364
    virtual void OnTick60s();                               // 366
    // Provided by GS45: CGObjMob::vf394 (0x529110) / vf395 (0x52BF20).
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 394
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 395
    // CGObjMob::vf397 (0x4C1840): the roll of a player (TRUE: it gets the drop).
    virtual BOOL CanDropItem(CGObjChar* pChar, CGItem* pItem); // 397
    // CGObjMob::vf398 (0x4C1C80): the kill notice of a unique monster (0x7808 / 0x300C to the
    // shard manager), then CGObjNPC::DropItems.
    virtual int DropItems(CGObjChar* pChar);                // 398

    // sub_4C1550 (monster in esi): the scale of the rarity class.
    void InitRarityScale();
    // sub_4C21E0 (__thiscall): the event daemon of the monster ends and is killed.
    void KillEventDaemon();
    // sub_4C2410 / sub_4C2560 (monster in esi; the event daemon part): the handlers of a
    // monster of a PANDORA_BOX_100LV daemon; sub_4C2560 marks the box itself (special kind 1).
    void RegisterSummonedMobDeadHandler();
    void RegisterPandoraDeadHandler();
    // sub_4C26C0 (monster in eax, value in cl): special kind 2 with its value.
    void SetSummoned(BYTE byValue);
    // sub_4C26E0 (monster in eax): the value of special kind 2, else 0.
    BYTE GetSummonedValue();
    // sub_4C2700 (__thiscall) / sub_4C2710 (monster in eax, type in dl, partner in ecx) /
    // sub_4C2730 (monster in eax): the partner of a monster pair.
    BOOL HasLinkedMob();
    void LinkMob(BYTE byType, CGObjMob* pPartner);
    void UnlinkMob();
    // sub_4C2740 (monster in esi; CGObjChar::vf306): the pair is broken when the monster dies.
    void BreakMobLink(INT_PTR nArg1);

public:
    BYTE                m_byRarity;             // +1CD8
    BYTE                m_pad1CD9[3];           // +1CD9
    float               m_fRarityScale;         // +1CDC
    DWORD               m_dwLifeTime;           // +1CE0 ms left, 0xFFFFFFFF: none
    DWORD               m_dwRandom;             // +1CE4
    int                 m_nQuestTimer;          // +1CE8 ms
    BOOL                m_bQuestTimer;          // +1CEC
    int                 m_nWorldTimer;          // +1CF0 ms
    BOOL                m_bWorldTimer;          // +1CF4 also quadruples slot 397
    std::string         m_strDaemonName;        // +1CF8
    BYTE                m_bySummonValue;        // +1D14
    BYTE                m_pad1D15[3];           // +1D15
    CGObjMob*           m_pLinkedMob;           // +1D18
    BYTE                m_byLinkType;           // +1D1C MOB_LINK_*
    BYTE                m_pad1D1D[3];           // +1D1D
    DWORD               m_dw1D20;               // +1D20 0 after slot 0; the hive ID of the
                                                //       nest (CGameWorld::SpawnObject)
    DWORD               m_dw1D24;               // +1D24

    // The pool of the monsters (0xCD34E0; dynamic initializer sub_4C27D0, exit destructor
    // sub_4C28A0): 500 per block, "CGObjMob" (sub_4C2A70).
    static CChunkAllocatorST<CGObjMob> s_Pool;

public:
    // Former free functions (R4b, CGObjMob placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // The first action (the object spawner) of the daemon of m_strDaemonName.
    CEDA_ObjSpawner* FindEventDaemon();                     // 0x4C2280
    void FireTickEvent(int nEvent);                         // rewrite helper
    // CGObjMob: sub_4C2700 (__thiscall) / sub_4C2730 (in eax); defined in GObjMob.cpp
    // (CGObjMob::HasLinkedMob / UnlinkMob).
    BOOL Sub4C2700();                                       // rewrite helper
    void Sub4C2730();                                       // rewrite helper

public:
    // Former free functions (R4b2, CGObjMob placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_4C0DF0 (__stdcall monster, out): a copy of the name of the monster's event daemon.
    std::string GetDaemonName();                            // rewrite helper
};

C_ASSERT(FIELD_OFFSET(CGObjMob, m_byRarity) == 0x1CD8);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_fRarityScale) == 0x1CDC);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_dwLifeTime) == 0x1CE0);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_nQuestTimer) == 0x1CE8);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_bWorldTimer) == 0x1CF4);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_strDaemonName) == 0x1CF8);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_bySummonValue) == 0x1D14);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_pLinkedMob) == 0x1D18);

C_ASSERT(FIELD_OFFSET(CGObjMob, m_byLinkType) == 0x1D1C);

C_ASSERT(sizeof(CGObjMob) == 0x1D28);

// sub_4C2280 (__stdcall): the event daemon of the monster (NULL without a name or a daemon).
class CGEventDaemon;

namespace PANDORA_BOX_100LV
{

// sub_63D070: CEventHandlers::AddHandler (GObj.h).

// The event handlers of a PANDORA_BOX_100LV daemon (vftables 0xAEE404 / 0xAEE410; the
// destructors sub_4C2510 / sub_4C2670 are CEVENTHandler's). The argument holds the dead object
// and a second DWORD; both return 2.

// A monster summoned by the box died: the summon counter (+0x274 of the daemon's +8 block) goes
// down.
class OnSummonedMobDead : public CEVENTHandler
{
public:
    OnSummonedMobDead() {}                                  // 0x4C2490
    virtual int Handle(CGameEventArg* pArg);                // 1 (0x4C2340)
};

// The box died: its daemon ends.
class OnPandoraDead : public CEVENTHandler
{
public:
    OnPandoraDead() {}                                      // 0x4C25F0
    virtual int Handle(CGameEventArg* pArg);                // 1 (0x4C23B0)
};

}  // namespace PANDORA_BOX_100LV

// ---------------------------------------------------------------------------------------------
// Provided by other parts: what GObjMob.cpp calls.

// SkillGlobal.h (sub_5893E0): the RefObjID of MOB_AUTOMOB (0xC82628).
extern DWORD g_dwAutoMobRefObjID;

// The event daemon manager (0xD6A9AC, CEventDaemonMgr in GEventDaemon.h); sub_4C27B0 is its
// getter.
class CEventDaemonMgr;

#define g_pEventDaemonMgr (CSingletonT<CEventDaemonMgr>::ms_pInstance)

GAME_SINGLETON_GETTER(CEventDaemonMgr, GetSingleton_CEventDaemonMgr, g_pEventDaemonMgr) // 0x4C27B0

// sub_6121A0 / sub_612240: CGEventDaemon::FindFirstActionByName / KillByName (GEventDaemon.h).
// sub_60F4A0: CEDA_ObjSpawner::FinishPandora (EventDaemon_Action.h).

// sub_615A60: CManager_D6A9B4::GetEntryValue20 (Manager_D6A9B4.h; 1: no notice and no slot
// 398).
// GS77: NoOp_8 (0x5F9910; manager in ecx, world ID in ax): slot 52 (+0xD0) of the game world
// (0 without one).
class CGameWorldMgr;

// CGameWorldMgr::IsUniqueSpawnMsgControlled: GameWorldMgr.h.
// sub_7245C0 (the item records the monster drops): CRefDropData::GenerateMonsterDrops
// (ServerCommon\RefDataDrop.h).
class CReferenceData;
