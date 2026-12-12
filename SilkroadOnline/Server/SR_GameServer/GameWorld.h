#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "ServerCommon/GameWorldCommon.h"
#include "SR_GameServer/AIHive.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameTriggerCommon.h"   // GameTriggerVariableMap
#include "SR_GameServer/EventHandlers.h"       // CEVENTHandler (BATTLE_ARENA_EVENT_HANDLERS)
#include "ServerCommon/RefRecords.h"          // RefGameWorld, RefInstanceWorldStartPosData

// GameWorld.h: the game server's game worlds (CGameWorld, vftable 0xAFF5E4, 55 slots) and their
// layers (instances; CGameWorldLayer, vftable 0xB000EC). The worlds are created by
// CGameWorldMgr (GameWorldMgr.h) per _RefGame_World row: CGameWorld_Default 0x4C, the siege
// world CGameWorld_Siege 0x90, CGameWorld_Flag 0x54 (operator new sizes in sub_5F5B60). The
// layers come from a pool (CQue_CGameWorldLayer); a world keeps them in its slot vector +0x0C
// (index = layer ID). GameWorldLayer.cpp / GameWorldSiege.cpp hold the members ported so far;
// the other members and slots come with the chunks of their classes.

class CGObjPC;

class CGItem;

class CMsg;

class CWorldMap;

class CSiegeFortress;

struct GOBJ_ENTRY_POINT;

struct RefTeleportLinkedEvent;
class CRegion;

class CGameWorldLayer;

class CGameTriggerVariable;

struct CharData;

class CDBTable;

struct RefObjCommon;

struct sGameWorldCreateParam;

// Slot 0 (deleting, argument 1) of the world context controller (CGameWorld +0x38;
// CWorldContextController, WorldContextController.h; the member pointers are still void*).
// WorldContextController_Delete: the deleting destructor of CWorldContextController (slot 0, 0x6049C0; LINKGAP pass 3).

// ---------------------------------------------------------------------------------------------
// CGameWorld (0x4C bytes; ctor sub_5EB360, dtor CGameWorld::dtor 0x5EB410)
//
// Slots without a name yet are declared with the argument count of their ret; the shared stubs
// of the vftable: ReturnConst_0_6 (0x559C70, return 0), ReturnConst_1_3 (0x5ECFD0, return 1),
// sub_5ECF80 (assert, return 0), nullsub_7 (0x934DA0, 3 arguments).

class CGameWorld
{
public:
    typedef std::vector<CGameWorldLayer*>   LayerVector;
    typedef std::list<CGameWorldLayer*>     LayerList;

    // sub_5EB360 (__stdcall): the members empty, reference / map / +3C 0 (the controller +38
    // is left as it is).
    CGameWorld();
    // CGameWorld::vf00 (scalar deleting, 0x5EB3F0) / CGameWorld::dtor (0x5EB410): Release
    // (slot 4's body, not virtual), then the members.
    virtual ~CGameWorld();                                                          // 0
    // CGameWorld::vf01 (0x5EB4D0): the reference, slots 2 and 3, then the variables of the
    // scope "Gameworld" (owner: the world ID); the result of LoadVariables.
    virtual int Init(const RefGameWorld* pRef);                                     // 1
    // CGameWorld::vf02 (0x5EB500): one layer slot per layer of the reference (WorldMaxCount
    // + 1) and layer 0 from the pool; the new layer.
    virtual CGameWorldLayer* InitLayers();                                          // 2
    // CGameWorld::vf03 (0x5EB540): the _RefInstance_World_Start_Pos rows of the world go to
    // m_vecStartPos.
    virtual void CollectStartPositions();                                           // 3
    // CGameWorld::vf04 (0x5EB5D0; also from CGameWorld::dtor): every layer back to the pool,
    // the slots and the free list emptied, the controller deleted, the map and the reference
    // cleared.
    virtual void Release();                                                         // 4
    // CGameWorld::vf05 (0x5EB720; CGameWorldMgr::ResetWorlds): every layer but layer 0 is
    // reset (its slot 5) and moves from its slot to the free list.
    virtual void ResetLayers();                                                     // 5
    // CGameWorld::vf06 (0x5EB9A0; CGameWorldMgr::SpawnMonster): a new object of the reference
    // object in the world at the place. The arguments: world / region, the owner (CGObj*; its
    // DWORD +8 goes to the character data), the reference (RefObjChar), the nest key (int*:
    // NULL or { nest ID, hive ID }), the tactics (RefTacticsRow*; NULL: the reference tactics
    // of the spawn kind), the place, the angle, the spawn kind byte, the character data
    // (CharData*; NULL: a COS record is made here) and the home radius of the tactics. NULL on
    // failure.
    virtual void* SpawnObject(DWORD dwWorldRegion, INT_PTR nOwner, const BYTE* pRefObj,
                              INT_PTR nArg6,
                              INT_PTR nAI, GOBJ_PLACE* pPlace, float fAngle, DWORD dwFlags,
                              INT_PTR nArg11, float f3);                                // 6
    // CGameWorld::vf07 (0x5EBF30; slots 7 and 8 are this one body, used by SpawnObject for the
    // TypeIDs 1-2-5 / 1-2-4): the NPC of the character data (*ppData) at the place; NULL
    // (asserted) without data. The other arguments are not used.
    virtual CGObjChar* CreateSpawnObject(DWORD dwWorldRegion, const RefObjCommon* pRef,
                                         CharData** ppData, CharData* pLocalData,
                                         CDBTable** ppTable, int* pbLocalData);     // 7
    virtual CGObjChar* CreateSpawnObject2(DWORD dwWorldRegion, const RefObjCommon* pRef,
                                          CharData** ppData, CharData* pLocalData,
                                          CDBTable** ppTable, int* pbLocalData);    // 8
    // CGameWorld::vf09 (0x5EB2C0): the world map (+0x08).
    virtual void SetWorldMap(CWorldMap* pMap);                                      // 9
    // CGameWorld::vf10 (0x5EB7E0): dispatches by the kind to slots 11 / 12 (CGameWorld_Siege
    // also 55 .. 58).
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    virtual int Slot11(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD_PTR dwArg2);  // 11
    virtual int Slot12(const WORD* pwWorldID, DWORD_PTR dwArg1, DWORD_PTR dwArg2);  // 12
    // CGameWorld::vf13 (0x5EB830): a layer (from the free list; when it is empty, with
    // WorldMaxCount the first empty slot >= 1 gets a new pool layer, else a new pool layer) is
    // set up (its slot 4) and put into slot wLayerID. *pbyResult: 1, 8 for layer 0
    // (asserted), 7 when no slot is free (NULL then).
    virtual CGameWorldLayer* CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult);                          // 13
    // CGameWorld::vf14 (0x5EC010): a player enters the layer's object map (by JID) and the
    // layer's triggers get event 0x20101 {world / layer, JID}; other objects only need the
    // layer. 1; 8 without the layer, 14 at the user limit (not for a GM), 10 when the JID is
    // there already (both asserted but 14). The derived worlds add their handlers.
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CGameWorld::vf15 (0x5EC290; CGameWorldMgr::OnPCLeave): the player leaves the layer's
    // object map; a kind 1 layer that becomes empty tells the shard manager (0x7C14: 3, world,
    // layer). 1; 2 without the layer, 11 when the player is not in it (both asserted).
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15
    // CGameWorld::vf16 (0x5EC3D0): the 300 ms pass (CGameWorldMgr::Update): slot 6 of every
    // layer.
    virtual void Update();                                                          // 16
    // CGameWorld::vf17 (0x5EC430): the layer leaves its slot for the free list (a layer with
    // objects left is asserted and its map emptied) and the objects of world / layer are
    // expelled (CGame::ExpelObjectsOfWorld). 1; 0 (asserted) without the layer.
    virtual BYTE CloseLayer(WORD wLayerID);                                         // 17
    // Slot 18 (+0x48; CGameWorld 1): whether the item may be put into equipment slot 8 here.
    virtual BOOL CheckEquipItem(CGItem* pItem);                                     // 18
    // Slot 19 (+0x4C; CGameWorld 0; CDataDrivenGameWorld: INS_SIEGE_DUNGEON).
    virtual int IsSiegeDungeon();                                                   // 19
    // CGameWorld::vf20 (0x5EC5B0; GameMsg3833_CheckEnterWorld, MainProcess): 1 when the world
    // has no user limit, for layer 0 and for a GM (slot 335 is 1); else 1 below the limit, 14
    // at it; 2 without the player / reference (asserted) or the layer. ax: the upper half of
    // eax is the binary's leftover, 0 here.
    virtual DWORD CheckEnter(CGObjPC* pPC, WORD wLayerID);                          // 20
    // Slot 21 (+0x54; CGameWorld 1; CDataDrivenGameWorld 0x60A230): FALSE with the error code
    // in *pdwResult when the player may not go there.
    virtual BOOL CanEnter(CGObjPC* pPC, DWORD* pdwResult);                          // 21
    // CGameWorld::vf22 (0x5EC670): the controller (+0x38); returns it.
    virtual void* SetWorldContextController(void* pController);                     // 22
    // Slot 23 (+0x5C, Obj::GetField_0xE 0x8240B0): the DWORD +0x38.
    virtual void* GetWorldContextController();                                      // 23
    // CGameWorld::vf24 (0x5EC680): the packet to the players of every layer (one CAgentMsg);
    // the message is not released here.
    virtual void SendToAll(CMsg* pMsg);                                             // 24
    // CGameWorld::vf25 (0x5EC7D0): the packet to the players of the layer, then marked read and
    // released. 1; 2 (asserted, the message kept) without the layer.
    virtual int SendToInstance(WORD wLayerID, CMsg* pMsg);                          // 25
    // Slots 26 (+0x68) / 27 (+0x6C): the entry of the player. Slot 27 tells the kind (1 a fixed
    // instance, 3 one slot 26 creates, 30 refused) and the instance in *pdwInstance; slot 26
    // creates it (1, 15 when the world is being created, else the entry result).
    virtual WORD CreateEntry(CGObjPC* pPC, DWORD* pdwInstance);                     // 26
    virtual BYTE GetEntryKind(CGObjPC* pPC, DWORD* pdwInstance);                    // 27
    // Slot 28 (+0x70; CGameWorld 6.0, CGameWorld_Siege 11.0, CDataDrivenGameWorld
    // GAMEWORLD_ENTRY_UNTOUCHABLE_TIME): the untouchable time of an entering player (the value
    // of his body mode 2, slot 198).
    virtual float GetEntryUntouchableTime();                                        // 28
    // CGameWorld::vf29 (0x5EB2E0): the squad size of the monsters of the world.
    virtual DWORD GetSquadMax();                                                    // 29
    // Slot 30 (+0x78): a world the item may not be used in.
    virtual BOOL Slot30();                                                          // 30
    virtual int Slot31();                                                           // 31
    virtual int Slot32();                                                           // 32
    // CGameWorld::vf33 / vf34 (0x5EC900 / 0x5ECA40): SendToInstance for the players of the
    // alliance / guild only (both log "SendMsgToGameWorldAllianceUser").
    virtual int SendToLayerAlliance(WORD wLayerID, DWORD dwAllianceID, CMsg* pMsg); // 33
    virtual int SendToLayerGuild(WORD wLayerID, DWORD dwGuildID, CMsg* pMsg);       // 34
    // CGameWorld::vf35 (0x5ECB80): SendToAll for the players of the guild.
    virtual void SendToGuild(DWORD dwGuildID, CMsg* pMsg);                          // 35
    // Slot 36 (+0x90): the return point of the player in the world (world, region,
    // position); FALSE without one.
    virtual BOOL GetReturnPoint(CGObjPC* pPC, WORD* pwWorld, WORD* pwRegion, 
                                Vector3* pPos);                                       // 36
    virtual int Slot37();                                                           // 37
    virtual void Slot38(DWORD_PTR dwArg);                                                  // 38
    virtual int Slot39();                                                           // 39
    virtual int Slot40();                                                           // 40
    virtual int Slot41();                                                           // 41
    virtual int Slot42();                                                           // 42
    // CGameWorld::vf43 (0x5ECF70): asserted; 0. CGameWorld_Siege: the gate point of the
    // fortress (world, region, position).
    virtual int GetFortressGatePos(WORD* pwWorld, WORD* pwRegion, Vector3* pPos);   // 43
    virtual int Slot44();                                                           // 44
    // Slot 45 (+0xB4; CGameWorld_Siege 0x601C80: the DWORD +0x8C).
    virtual DWORD Slot45();                                                         // 45
    // CGameWorld::vf46 (0x5EBF60): the players of the guild in the layer get the fortress
    // guild info (CGObjPC::SendFortressGuildInfo). Without the layer: asserted.
    virtual void SendFortressGuildInfo(WORD wLayerID, DWORD dwGuildID);             // 46
    // Slot 47 (CDataDrivenGameWorld 0x609760): the world / layer pair { world, layer } names an
    // existing layer (asserted otherwise).
    virtual BYTE CheckWorldLayer(const WORD* pwWorldLayer);                         // 47
    // Slots 48 (+0xC0; CGameWorld 1; CDataDrivenGameWorld: ENTER_LIMIT_CONDITION_RIDE_COS_NOT_
    // RIDING is not 1; CGameWorld_RocTop: 0 for INS_ROC_TOP) / 49 (+0xC4; CGameWorld 0;
    // CDataDrivenGameWorld: USER_COUNTING_ON_TEMPLE_ASSOCIATION).
    virtual int IsCosRidingAllowed();                                               // 48
    virtual int IsUserCountingOnTemple();                                           // 49
    // Slot 50 (+0xC8; CGameWorld 0): the entry point of the player.
    virtual int GetEntryPoint(CGObjPC* pPC, WORD* pwWorldID, GOBJ_ENTRY_POINT* pPoint); // 50
    // CGameWorld::vf51 (0x5ECFE0): the trigger variable of the scope: "Gameworld" the world's
    // own, "Layer" / "Trigger" through the layer (CGameWorldLayer::FindTriggerVariable);
    // another scope is asserted. NULL without one.
    virtual CGameTriggerVariable* FindTriggerVariable(WORD wLayerID, const std::string* pName,
                                                      const std::string* pScope,
                                                      DWORD dwTriggerID);           // 51
    // Slots 52 (+0xD0; NoOp_8; CDataDrivenGameWorld: CONTROL_NOTIFY_SPAWN_UNIQUE_MONSTER_MSG,
    // when set no unique spawn notice goes out) / 53 (+0xD4; NoOp_9; CDataDrivenGameWorld:
    // DO_NOT_SPAWN_MONSTER_OVER_MAX_SERVICE_LEVEL, when set a monster above level 110 is not
    // spawned); 0 here.
    virtual int IsUniqueSpawnMsgControlled();                                       // 52
    virtual int IsNoSpawnOverMaxLevel();                                            // 53
    // Slot 54 (+0xD8; sub_513590): the entry the shard manager completes; 1 with the instance
    // in *pdwInstance, 15 when the world is being created, else the entry result.
    virtual WORD CreateRelayEntry(CGObjPC* pPC, DWORD* pdwInstance);                // 54

    // The reference of the world (_RefGame_World). GetRef gives the row as bytes for the older
    // callers that read it by offset.
    const BYTE* GetRef() const { return (const BYTE*)m_pRef; }
    const RefGameWorld* GetRefRow() const { return m_pRef; }
    WORD GetID() const { return (WORD)m_pRef->ID; }
    CWorldMap* GetWorldMap() const { return m_pWorldMap; }
    // sub_5ECFB0 (world in eax; sub_419900, sub_5F80B0, sub_67A820): the world map (+0x08) is
    // set and its server index (the folded CWorldMap getter 0x53BFA0) is this game server's
    // (g_wGameServerIndex).
    BOOL IsOnThisServer() const;                            // 0x5ECFB0
    // j_STL_vector_Xran_128 (0x5EC640, world in eax, layer in cx; not STL): NULL above the
    // layer count of the reference (WORD +0x22), else the slot of the layer (a checked index).
    CGameWorldLayer* GetLayer(WORD wLayerID)
    {
        if ((WORD)m_pRef->WorldMaxCount < wLayerID)
            return NULL;
        return m_vecLayer.at(wLayerID);
    }
    // sub_5EC530 (world in esi; CGameWorldMgr::CreateInstanceWorld): a new layer can be made:
    // the world may be returned to (CanReturnTo) or a slot from 1 on is empty.
    BOOL HasFreeLayerSlot();
    LayerVector* GetLayers() { return &m_vecLayer; }
    LayerList* GetLayerList() { return &m_listLayer; }

    // sub_5ECCE0 / sub_5ECE20 (world in eax, layer in dx; CGameWorldMgr::GiveExpToGuildMembers /
    // ...AllianceMembers): every player (slot 7, dynamic cast) of the layer (m_vecLayer.at)
    // whose guild ID (alliance ID: guild ID set and alliance ID) matches gets the experience of
    // the level row (+0x1C) times nMultiplier (slot 92). A NULL layer, or a level without a
    // row, is asserted and ends the loop.
    void GiveExpToGuildMembers(WORD wLayerID, DWORD dwGuildID, __int64 nMultiplier);
    void GiveExpToAllianceMembers(WORD wLayerID, DWORD dwAllianceID, __int64 nMultiplier);

public:
    // +0x00 vftable 0xAFF5E4
    const RefGameWorld*     m_pRef;             // +04 slot 1
    CWorldMap*              m_pWorldMap;        // +08 slot 9 (its map +0x0C: the regions)
    LayerVector             m_vecLayer;         // +0C by layer ID (0 the first layer)
    LayerList               m_listLayer;        // +1C the free layers
    std::vector<RefInstanceWorldStartPosData*> m_vecStartPos; // +28 slot 3
    void*                   m_pController;      // +38 slots 22 / 23 (deleted by slot 4)
    DWORD                   m_dw3C;             // +3C
    GameTriggerVariableMap  m_mapVariable;      // +40 the variables of the scope "Gameworld"

public:
    // Former free functions (R4b, CGameWorld placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    std::map<DWORD, CRegion*>* GetRegionMap();              // rewrite helper (RegionMap*)
};

C_ASSERT(FIELD_OFFSET(CGameWorld, m_vecLayer) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGameWorld, m_listLayer) == 0x1C);

C_ASSERT(FIELD_OFFSET(CGameWorld, m_vecStartPos) == 0x28);

C_ASSERT(FIELD_OFFSET(CGameWorld, m_mapVariable) == 0x40);

C_ASSERT(FIELD_OFFSET(CGameWorld, m_pController) == 0x38);

C_ASSERT(sizeof(CGameWorld) == 0x4C);

// ---------------------------------------------------------------------------------------------
// CGameWorld_Default (vftable 0xAFFE54, 55 slots; ctor 0x5F0A20: the base and the vftable;
// deleting slot 0 0x5F0A80, dtor sub_5F0AA0 only the base destructor; so 0x4C bytes): the
// world "INS_DEFAULT" (CGameWorldMgr::Initialize). Only slot 16 differs: nullsub_1, the 300 ms
// pass does nothing.

class CGameWorld_Default : public CGameWorld
{
public:
    CGameWorld_Default() {}
    virtual ~CGameWorld_Default() {}

    virtual void Update() {}                                                        // 16
};

C_ASSERT(sizeof(CGameWorld_Default) == 0x4C);

// ---------------------------------------------------------------------------------------------
// The handlers the battle arena world adds (0x24 bytes each: the CEVENTHandler base and the
// vftable).

#define BATTLE_ARENA_EVENT_HANDLER(Name)                                                    \
    class Name : public CEVENTHandler                                                       \
    {                                                                                       \
    public:                                                                                 \
        virtual int Handle(CGameEventArg* pArg);                                            \
    };                                                                                      \
    C_ASSERT(sizeof(Name) == 0x24);

namespace BATTLE_ARENA_EVENT_HANDLERS
{
// OnUpdate_OnPlayStarted (0x5EE570): {player}: the arena of the player's world whose slot time
// is over (CBattleArenaManager::IsSlotTimeOver 1) is told the play started (NotifyPlayStarted
// with its +2C) and the handler unlinks itself; 1, else 2.
BATTLE_ARENA_EVENT_HANDLER(OnUpdate_OnPlayStarted)      // slot 1 0x5EE570
// OnUpdate_Arena (0x5EE640): {player}: CBattleArenaManager::UpdateArena of the player's world;
// its 0 unlinks the handler. The result; 2 without a player.
BATTLE_ARENA_EVENT_HANDLER(OnUpdate_Arena)              // slot 1 0x5EE640
// OnSelectObj (0x5EEAE0): {player, NPC}: the arena of the player's world gets slot 6; 0, or 2
// without a player / NPC / arena.
BATTLE_ARENA_EVENT_HANDLER(OnSelectObj)                 // slot 1 0x5EEAE0 (chunk 93)
// OnDead (0x5EE9A0): {victim, killer}: a player victim in an arena whose table value (kind,
// m_by32) is 0 goes to the arena's slot 7; 1, else 2.
BATTLE_ARENA_EVENT_HANDLER(OnDead)                      // slot 1 0x5EE9A0 (chunk 93)
// OnResurrectMyChar (0x5EEA70): {player}: CBattleArenaManager::OnResurrect (the manager
// asserted); 3, or 2 without a player.
BATTLE_ARENA_EVENT_HANDLER(OnResurrectMyChar)           // slot 1 0x5EEA70 (chunk 93)
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_Chins (vftable 0xAFFD74, 55 slots; ctor 0x5EEFC0 __stdcall: the base
// (sub_5EB360), the vftable, +3C 1; dtor sub_5EF040 only the base destructor, deleting slot 0
// 0x5EF020; so 0x4C bytes like CGameWorld): the base of the Qin-Shi tomb floor worlds
// (CGameWorld_Chins_Floor5 / 6, EventArg.h). Only slot 10 differs from CGameWorld.

class CGameWorld_Chins : public CGameWorld
{
public:
    CGameWorld_Chins()
    {
        m_dw3C = 1;
    }
    virtual ~CGameWorld_Chins() {}

    // Slot 10 (sub_5EE6B0, the folded body of CGameWorld_RocTop::Slot10): the world ID must be
    // the reference's (asserted otherwise, 0). eax: the reference.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
};

C_ASSERT(sizeof(CGameWorld_Chins) == 0x4C);

// ---------------------------------------------------------------------------------------------
// CGameWorld_BattleArena (vftable 0xAFF6F4, 55 slots; ctor 0x5EE4A0 = the base and the vftable,
// so 0x4C bytes like CGameWorld; dtor sub_5EE520 only the base destructor): the battle arena
// worlds. The slots not listed are CGameWorld's.

class CGameWorld_BattleArena : public CGameWorld
{
public:
    CGameWorld_BattleArena() {}
    virtual ~CGameWorld_BattleArena() {}

    // Slot 10 (sub_5EE6B0, the folded body of CGameWorld_RocTop::Slot10): the world ID must be
    // the reference's (asserted otherwise, 0). eax: the reference.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CGameWorld_BattleArena::vf13 (0x5EE6D0): CGameWorld::CreateLayer; when the battle arena
    // manager (asserted) knows the world (BattleArena_HasGameWorld 1) the new layer gets the
    // handlers OnUpdate_OnPlayStarted and OnUpdate_Arena (kind 2, event 19). Without a layer
    // "failed CGameWorld_BattleArena::CreateWorld()".
    virtual CGameWorldLayer* CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult);                          // 13
    // CGameWorld_BattleArena::vf14 (0x5EEB90): CGameWorld::OnObjectEnter; a player gets the
    // handlers OnSelectObj (event 28), OnDead (2) and OnResurrectMyChar (29), then slot 198 (2,
    // 0, 6.0, 0). An object without handlers is asserted. al: the base's result.
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CGameWorld_BattleArena::vf15 (0x5EEF70): CGameWorld::OnPCLeave; a player then leaves his
    // arena (CBattleArenaManager::OnMemberEvent with event 2; the manager asserted). al: the
    // base's result.
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15
};

C_ASSERT(sizeof(CGameWorld_BattleArena) == 0x4C);

// ---------------------------------------------------------------------------------------------
// The handlers the flag world adds (0x24 bytes each: the CEVENTHandler base and the vftable,
// constructors 0x5F1600 .. 0x5F2120, the implicit destructors; their slot 1 comes with later
// chunks).

namespace FLAG_WORLD_EVENT_HANDLERS
{
BATTLE_ARENA_EVENT_HANDLER(OnUpdate_InitialSpawn)       // slot 1 0x5F0C00
BATTLE_ARENA_EVENT_HANDLER(OnUpdate_OnPlayStarted)      // slot 1 0x5F0C90
BATTLE_ARENA_EVENT_HANDLER(OnUpdate_FlagChecker)        // slot 1 0x5F0D40
// OnEventZoneEntered (0x5F1A70, chunk 93): {object, zone, DWORD}: 1 when the zone is a gate
// whose team scored (CFlagWorldManager::GetGateTeamScore); else a character stops (slot 300
// with its move angle, 1) and a player gets 0x34B1 {0xFF, 8}: 3. 2 without object or zone.
BATTLE_ARENA_EVENT_HANDLER(OnEventZoneEntered)          // slot 1 0x5F1A70
// OnDropItems (0x5F0BC0, chunk 93): {object}: 3 for a monster, else 2.
BATTLE_ARENA_EVENT_HANDLER(OnDropItems)                 // slot 1 0x5F0BC0
BATTLE_ARENA_EVENT_HANDLER(OnSelectObj)                 // slot 1 0x5F1BB0
BATTLE_ARENA_EVENT_HANDLER(OnDead)                      // slot 1 0x5F1870
// OnResurrectMyChar (0x5F1A00, chunk 93): {player}: CFlagWorldManager::OnResurrect (the
// manager asserted); 3, or 2 without a player.
BATTLE_ARENA_EVENT_HANDLER(OnResurrectMyChar)           // slot 1 0x5F1A00
}

// ---------------------------------------------------------------------------------------------
// CGameWorld_Flag (vftable 0xAFFF84, 55 slots, 0x54 bytes; ctor 0x5F0AF0: the base, the vftable,
// +4C 0; dtor sub_5F0B70 only the base destructor, deleting slot 0 0x5F0B50): the flag (capture
// the flag) worlds. The slots not listed are CGameWorld's.

class CGameWorld_Flag : public CGameWorld
{
public:
    CGameWorld_Flag()
    {
        m_dw4C = 0;
    }
    virtual ~CGameWorld_Flag() {}

    // Slot 10 (sub_5EE6B0, the folded body of CGameWorld_RocTop::Slot10): the world ID must be
    // the reference's (asserted otherwise, 0). eax: the reference.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CGameWorld_Flag::vf13 (0x5F14D0): CGameWorld::CreateLayer; a new layer gets the handlers
    // OnUpdate_InitialSpawn, OnUpdate_OnPlayStarted and OnUpdate_FlagChecker (kind 2, event
    // 19). eax: the layer.
    virtual CGameWorldLayer* CreateLayer(DWORD dwInstanceID, WORD wLayerID, const DWORD* pdw14,
                                         const sGameWorldCreateParam* pParam,
                                         BYTE* pbyResult);                          // 13
    // CGameWorld_Flag::vf14 (0x5F1DB0): CGameWorld::OnObjectEnter; the object gets
    // OnEventZoneEntered (kind 1, event 25), a monster OnDropItems (kind 0, event 30), a player
    // OnSelectObj (28), OnDead (2) and OnResurrectMyChar (29), then slot 198 (2, 0, 6.0, 0). An
    // object without handlers is asserted. al: the base's result.
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CGameWorld_Flag::vf15 (0x5F23B0): CGameWorld::OnPCLeave; a player then leaves the flag
    // match (CFlagWorldManager::OnPlayerLeave; the manager asserted). al: the base's result.
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15

public:
    DWORD               m_dw4C;             // +4C
    DWORD               m_dw50;             // +50
};

C_ASSERT(sizeof(CGameWorld_Flag) == 0x54);
