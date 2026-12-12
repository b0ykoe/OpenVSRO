#pragma once

#include <windows.h>
#include <string.h>

#include "BSLib/BSDebug.h"
#include <winsock2.h>
#include <list>
#include <map>
#include <vector>
#include "BSLib/ChunkAllocator.h"
#include "ServerCommon/GameWorldCommon.h"
#include "SR_GameServer/AIHive.h"
#include "SR_GameServer/BoxOffice.h"           // CBoxOffice
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameTriggerCommon.h"   // GameTriggerEventMap, GameTriggerVariableMap
#include "SR_GameServer/TriggeredActor.h"      // CTriggeredActorMgr
#include "SR_GameServer/GameWorld.h"           // CGameWorld_Chins
#include "SR_GameServer/GameWorldLayer.h"
#include "BSLib/StdextHash.h"
#include <string>
#include "BSLib/SingletonT.h"

// GameWorldMgr.h: the game server's game world manager (CGameWorldMgr: static object 0xD0B380,
// g_pGameWorldMgr 0xD6A9A4, vftable 0xB00570) and the leaf functions of its box office
// (CBoxOffice at +0x38, the wickets CWicket).
//
// The destructors with an empty body are the implicit ones of their classes: CGameWorld_Chins
// (0x5EF040, base CGameWorld::~CGameWorld 0x5EB410) and the event handlers of the battle arena,
// flag and Roc front worlds (base ServerFramework::CTrigger::~CTrigger). Slot 16 of the derived
// worlds (0x5EE990) is a jump to CGameWorld::vf16.

class CGameWorld;

class CBoxOffice;

class CWicket;

class CMsg;

class CGObj;

class CGObjChar;

class CGObjPC;

class CCharInstanceGameWorldData;

class AQ_GameWorld;

struct transaction;

struct trs_wait_response;

struct trs_sm_gameworldjob;

struct GOBJ_PLACE;

struct GAME_GATE;

struct sGameWorldCreateParam;

// ---------------------------------------------------------------------------------------------
// CGameWorldMgr (0x54 bytes). The static constructor sub_5F5950 asserts that there is no manager
// yet, sets g_pGameWorldMgr and builds the members; the destructor sub_5F5AC0 (slot 0 0x5F5A00
// the scalar deleting destructor) frees the worlds of the map +0x04 (sub_5F6CC0), destroys the
// members in reverse order and clears g_pGameWorldMgr.
//
// Members whose binary function gets no manager (the callers assert the singleton and drop it):
// RequestGameWorlds, IsInstanceDataOpen (uses g_pGameWorldMgr itself), OnPCLeave, CreateTeleport,
// ToErrorCode, RunTriggerByCodeName and FireTriggerEvent (use g_pGameWorldMgr themselves).

class CGameWorldMgr : public CSingletonT<CGameWorldMgr>
{
public:
    typedef std::map<DWORD, CGameWorld*> WorldMap;                          // +0x04
    typedef stdext::hash_map<std::string, CGameWorld*> WorldByCodeNameMap;  // +0x10
    typedef std::map<DWORD, void*> WorldMap48;                              // +0x48

    CGameWorldMgr();                                        // sub_5F5950
    virtual ~CGameWorldMgr();                               // sub_5F5AC0 (chunk 75)

    // The worlds by ID (+0x04; CGameAI / CMap read it, the size as a WORD).
    WorldMap& GetWorlds()
    {
        return m_mapWorld;
    }
    CBoxOffice* GetBoxOffice()
    {
        return &m_BoxOffice;
    }

    // sub_5F5B60 (__stdcall manager; CGame start-up): a game world and a world context
    // controller per _RefGame_World row (by the code name; see the definition), the fortress of
    // a siege world, slot 1; the maps +0x04 / +0x10 (+0x48 for the arenas of this server). 1;
    // 0 (asserted) for a world ID there twice or when the box office refuses.
    BYTE Initialize();
    // sub_5F6B80 (world ID in ax): an ID 0 or above the world count is asserted like a missing
    // world; NULL then.
    CGameWorld* FindWorld(WORD wWorldID);
    // sub_5F6BF0 (code name in eax, manager in esi): the game world template of the code name in
    // the hash map +0x10, NULL without one; its +4 is the reference (WORD +0 the world ID), its
    // +8 the regions.
    CGameWorld* FindByCodeName(const std::string& strCodeName);
    // sub_5F6C40 (world ID in ax; sub_669F70): the world ID is a key of the map +0x48.
    BOOL HasWorld48(WORD wWorldID);
    // sub_5F6C90 (position DWORD pushed): slot 30 (+0x78) of the game world of the position's
    // world ID (asserted FALSE without one); a world the item may not be used in.
    BOOL Sub5F6C90(DWORD dwWorldRegion);
    // sub_5F6DF0 (chunk 52): asks the shard manager for the game worlds (0x7C10) when connected.
    void RequestGameWorlds();
    // sub_5F6E20 (record in eax; GameWorldContextEX::AddInstanceData): the world and the layer
    // of the record are open: the layer's DWORD +0x14 equals the record's OpenedTime packed
    // (RefObj_PackTypeID). A NULL record and the world ID 0xFFFF are asserted (FALSE / used).
    BOOL IsInstanceDataOpen(CCharInstanceGameWorldData* pData);
    // sub_5F6EB0 (place in eax): spawns the object at a random place within fRadius (fitted to
    // the map); without an owner and argument 6 both places must get a cell. A refused move
    // keeps the given place only with flags & 0x0F or a COS of TypeID 1-2-3-3 / 4; a collision
    // with a result pointer sets it to 1. The world (slot 6) creates the object; a unique
    // monster with bNotify 1 is announced to the shard manager (0x7808: 0x300C, 0x0C05, the
    // reference ID, region, position). Two monsters are traced in the log. The new object, NULL
    // on failure.
    void* SpawnMonster(GOBJ_PLACE* pPlace, DWORD dwWorldRegion, INT_PTR nOwner, const BYTE* pRefObj,
                       INT_PTR nArg6, INT_PTR nAI, float fAngle, float fRadius, BYTE byFlags,
                           INT_PTR nArg11,
                       INT_PTR nResultPtr, float f3, int bNotify);
    // sub_5F7330 (CGObj::vf172): slot 14 (OnObjectEnter) of the world of the low WORD with the
    // high WORD as the layer; 2 without the world, else the slot's al.
    BYTE EnterInstanceWorld(DWORD dwWorldLayer, CGObj* pObj);
    // sub_5F7360 (player in eax): slot 15 of the player's game world (+0x98) with the player and
    // its layer; asserted without a world.
    void OnPCLeave(CGObjPC* pPC);
    // sub_5F6D80 (manager in ebx; sub_5F7730): slot 5 of every world of the map +0x04 (a NULL
    // entry is skipped), then slot 3 of the box office +0x38; its result.
    int ResetWorlds();
    // sub_5F7440 (player in ecx, manager in edx; key, parameters pushed): the key {1, 1} enters
    // the default world (Sub5F7520); else the shard manager is asked for a new layer of the
    // world (RequestCreateWorld: 1, or 2 when it fails to start) when the world has a free
    // layer slot (CGameWorld::HasFreeLayerSlot), 7 when it has none. 2 without a player, 6
    // without the world.
    WORD CreateInstanceWorld(CGObjChar* pPC, const DWORD* pdwKey, sGameWorldCreateParam* pParam);
    // sub_5F7520 (player in edi, key in esi, manager in ebx): the player enters the world and
    // layer of the key (WORD world, WORD layer): 8 for a world or layer 0, 6 without the world,
    // the world's CheckEnter (slot 20) when it is not 1, else the box office's slot 7 (player,
    // key, -1): 1, or 9 when it refuses.
    WORD Sub5F7520(CGObjPC* pPC, const DWORD* pdwKey);
    // sub_5F7580 (object in eax, manager in ebx): the object goes back to world 1, layer 1: 2
    // without an object, 6 when it is there already; else event 27 (slot 81) and Sub5F7520.
    WORD LeaveWorld(CGObj* pObj);
    // sub_5F75F0 (manager in ecx, key in edi: WORD world, WORD layer): 0x7C16 {2, the key} to the
    // shard manager, 1; 6 without the world or the layer.
    BYTE Sub5F75F0(const WORD* pwKey);
    // sub_5F82D0 (player in edi; world ID, parameters pushed; the callers take the manager
    // singleton first, the function gets no object): a trs_sm_gameworldjob (query type 1) of the
    // player for the world, started in the overlapped job manager. 1; 0 when the start fails
    // (the job's OnFailure(2), then it is deleted).
    static int RequestCreateWorld(CGObjPC* pPC, DWORD dwWorldID,
                                  const sGameWorldCreateParam* pParam);   // 0x5F82D0
    // sub_5F7660 (job in eax, manager and result pushed; AQ_GameWorld::OnComplete / OnFail):
    // the job is asserted; the answer (TRUE) or the failure.
    void OnQueryDone(AQ_GameWorld* pJob, BOOL bSucceeded);
    // sub_5F7690 (job in esi, manager pushed): kind 0 hands the record to the box office
    // (OnTicketCreated with the requester's JID), kind 1 calls the box office's slot 9 with the
    // JID and the record's world / layer (world 0xFFFF asserted); another kind asserts.
    void OnGameWorldQueryDone(AQ_GameWorld* pJob);
    // sub_5F7700 (job in esi): kinds 0 / 1 assert and log "Async GameWorldQuery failed!!!
    // TYPE[%d] RequestorJID[%d]"; another kind only asserts.
    static void OnGameWorldQueryFailed(AQ_GameWorld* pJob);
    // sub_5F83B0 (job in ecx, packet pushed; trs_sm_gameworldjob::OnSuccess, which asserts the
    // manager; the function gets no manager): query type 1 only (else asserted):
    // OnCreateWorldResult.
    static void OnJobResult(trs_sm_gameworldjob* pJob, CMsg* pMsg);
    // sub_5F83D0 (packet in eax, job pushed): {WORD layer, DWORD, DWORD}; for the online
    // requester (+2C) the world of the job (+34; 0xFFFF asserted) must exist ("Confirmed
    // GameWorld is not exists!! ..." otherwise) with the layer ("Confirmed GameWorld Layer is not
    // exists!! ..." and asserted otherwise); then, for a non-zero m_Param.m_b24, the player's
    // slot 81 (RaiseEvent2) with that event, 0 and the world / layer DWORD.
    static void OnCreateWorldResult(trs_sm_gameworldjob* pJob, CMsg* pMsg);
    // sub_5F8510 (job in esi; trs_sm_gameworldjob::OnTimeout / OnFailure, the failed request
    // of query type 7): the answer opcode 0xBC14 is asserted; query type 1 goes to
    // OnCreateWorldFailed, another asserts.
    static void OnTrsFailed(transaction* pJob);
    // sub_5F8540 (job in eax): the answer opcode 0xBC14 is asserted; nothing else. eax: the job.
    static void OnCreateWorldFailed(transaction* pJob);
    // sub_5F8550 (job in esi; manager, answer pushed): the answer of a game world question.
    void OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer);
    // sub_5F85A0 (world ID in ax, manager in ecx; AINest, Game.cpp): only its low WORD is read;
    // the world may be returned to: the Type of its reference is 0. A world ID 0, above the
    // world count or not in the map asserts, FALSE.
    BOOL CanReturnTo(DWORD dwWorldID);
    // sub_5F8620 (manager in eax, packet in ebx; Game.cpp): the packet to every game world
    // (slot 24 SendToAll; a NULL world is asserted and used); then the packet's read position
    // goes to its write position and the network engine releases it (vf19).
    void Broadcast(CMsg* pMsg);
    // sub_5F86C0 (world / layer DWORD and packet pushed): slot 25 (SendToInstance) of the world
    // (low WORD) with the layer (the WORD at +2); TRUE when it returned non-zero, 0 (asserted)
    // without the world.
    BOOL SendToWorldLayer(DWORD dwWorldLayer, CMsg* pMsg);
    // sub_5F8A60 (__thiscall; world / layer DWORD and guild ID pushed; CGameWorld_Siege::
    // StartSiege): slot 46 of the world (low WORD) with the layer (the WORD at +2) and the
    // guild; asserted without the world.
    void SendFortressGuildInfo(DWORD dwWorldLayer, DWORD dwGuildID);
    // sub_5F87E0 (world / layer pushed; the Seth temple teleport, sub_52B040, keeps al): the
    // number of objects of the layer (its map +0x08 size); 0 (asserted) without the world or
    // the layer.
    DWORD GetLayerUserCount(DWORD dwWorldLayer);
    // sub_5F7400 (world pushed; sub_5BDF90, sub_5BE1A0, sub_61F130 .. sub_61F260): slot 10 of
    // the game world with the world DWORD's address, the kind, the value and 0; its result.
    INT_PTR Sub5F7400(DWORD dwWorld, WORD wKind, DWORD_PTR dwValue);
    // sub_5F8700 / sub_5F8740 (world / layer pushed; CSiegeFortress::CallWorldSlot33 / 34):
    // slot 33 / 34 of the game world; the first argument is the DWORD at the key's byte 2 (the
    // layer, the low WORD of dwArg1 above it). TRUE when the slot returned non-zero.
    BOOL Sub5F8700(DWORD dwWorldLayer, DWORD dwArg1, DWORD_PTR dwArg2);
    BOOL Sub5F8740(DWORD dwWorldLayer, DWORD dwArg1, DWORD_PTR dwArg2);
    // sub_5F8780 / sub_5F87B0 (world / layer pushed; CSiegeFortress::GiveExpToOwnerGuild /
    // ...Alliance): CGameWorld::GiveExpToGuildMembers / ...AllianceMembers in the layer.
    void GiveExpToGuildMembers(DWORD dwWorldLayer, DWORD dwGuildID, __int64 nMultiplier);
    void GiveExpToAllianceMembers(DWORD dwWorldLayer, DWORD dwAllianceID, __int64 nMultiplier);
    // sub_5F8810 / sub_5F8850 (world ID pushed; CSiegeFortress::CallWorldSlot39 / 40): slot 39
    // / 40 of a siege world (slot 31); 0 (asserted) otherwise.
    int Sub5F8810(WORD wWorldID);
    int Sub5F8850(WORD wWorldID);
    // sub_5F8890 (world pushed; sub_6232C0): slot 37 of the game world, 0 (asserted) without.
    int Sub5F8890(DWORD dwWorld);
    // sub_5F88C0 (world / layer, player pushed; CGObjPC::vf391): slot 38 of the game world of
    // the low WORD with the player (asserted to exist).
    void Sub5F88C0(DWORD dwWorldLayer, CGObjPC* pPC);
    // sub_5F88F0 (world pushed as a DWORD, only its low WORD goes to FindWorld): slot
    // 31 (+0x7C) of the game world, asserted 0 without one. 1 for a siege world (the weapon
    // ranges of sub_4AE590, the login position checks).
    BOOL IsSiegeWorld(DWORD dwWorld);
    // sub_5F8920 (manager in esi): 0 unless IsSiegeWorld is 1; slot 32 (+0x80) of the game world, the
    // fortress ID of the world (CGItemExpendable::vf330).
    DWORD OnLoginInSiegeWorld(WORD wGameWorldID);
    // sub_5F8960 / sub_5F89A0 (manager in esi, the world pushed; sub_61D3D0, sub_61D540): 0
    // unless the world is a siege world (IsSiegeWorld 1); slot 41 (+0xA4) / 42 (+0xA8) of the
    // game world (asserted to exist; 0 without it).
    DWORD GetSiegeWorldSlot41(DWORD dwWorld);
    DWORD GetSiegeWorldSlot42(DWORD dwWorld);
    // sub_5F89E0 (manager in esi, the world pushed): a siege world allows the attack of the
    // fortress gate (CGObjPC slot 395, 0x3046 when not): slot 44 (+0xB0) the same way.
    BOOL Sub5F89E0(DWORD dwWorld);
    // sub_5F8A20 (manager in esi, world key pushed; sub_61D540): 0 unless the world of the key
    // is a siege world (IsSiegeWorld 1); its slot 45 (asserted to exist; 0 without it).
    DWORD GetSiegeWorldSlot45(DWORD dwWorldKey);
    // sub_5F8D40 (code name in ecx, gate pushed): the teleport object of the code name (an
    // object of instance table 27) at the gate's place, with the gate's description as its
    // custom teleport (CGObj slot 77); the angle is random. NULL without the table, the
    // reference object or the object, or when the object cannot enter (it is removed then).
    CGObjChar* CreateTeleport(const char* pszCodeName, GAME_GATE* pGate);
    // sub_5F80B0 (packet in eax, manager pushed; the shard manager closes a layer): world and
    // layer (WORD each; world 0xFFFF asserted). Without the world, the layer or the wicket of
    // the key (box office slot 6) it is asserted. A siege dungeon wicket (kind 8) closes the
    // fortress dungeon; the layer's +0x6C becomes 1. Every player of the layer in that world /
    // layer goes to the world of its record, layer 1 (Sub5F7520); an empty layer of this
    // server tells the shard manager (0x7C14 {3, world, layer}).
    void OnCloseLayer(CMsg* pMsg);
    // sub_5F8AA0 (code name in ecx; gate, two values, owner pushed; CWicket::vf10 kind 9 takes
    // the manager singleton first, the function gets no object): a structure of the reference
    // object of the code name (an _STRUCT record of connection 27, its RefObjID set raw) at the
    // gate's world / instance; a structure (slot 17) gets slot 300 (byValue, the gate
    // condition's GetKind and value, dwRefItemID, the owner's name or "NoName"). It enters the
    // world at the gate's region / position with a random angle (flag 1) and gets the gate
    // description as its custom teleport (slot 77); else it is removed (CGame::RemoveObject).
    // NULL on failure (the record freed when the object could not be made).
    static CGObjChar* SpawnGateStruct(const char* pszCodeName, GAME_GATE* pGate, BYTE byValue,
                                      DWORD dwRefItemID, CGObjChar* pOwner);     // 0x5F8AA0
    // sub_5F8F90 (key pointer in edx; sub_60A7F0, sub_6232C0): slot 6 of the box office +0x38
    // with the key and 0; its result.
    void* Sub5F8F90(const DWORD* pdwKey);
    // sub_5F8FA0 (code name in edx, place in edi; flags, world key, radius pushed; the callers
    // take the manager singleton first): a monster of the code name is spawned at a random place
    // within fRadius of the place (CGameWorldMgr::SpawnMonster with a random angle, the AI of
    // the reference and the flags, the low nibble of byFlags, notified). NULL (asserted) for an
    // unknown code name or world, NULL for a place outside a loaded region or without a cell.
    static void* SpawnMonsterAt(const char* pszCodeName, GOBJ_PLACE* pPlace, BYTE byFlags,
                                const WORD* pwWorldKey, float fRadius);    // 0x5F8FA0
    // sub_5F9150 (__thiscall; CGameTriggerAction_MONSTER_LOAD_MONSTER slot 3): byCount (1 for 0,
    // at most 250) monsters of the code name around players of the world / layer of the key:
    // mode 1 every player, 2 every party master, 3 one random object (a player), 4 the object
    // of the ID dwID. 0 without the world, the layer, objects, or the picked object (mode 3 / 4;
    // a mode-4 ID that is not there gives 1); 0 (asserted) for another mode; else 1.
    int SpawnMonstersAroundUsers(int nMode, DWORD dwID, const char* pszCodeName, BYTE byFlags,
                                 BYTE byCount, const WORD* pwWorldKey, float fRadius);
    // NoOp_8 (0x5F9910; world ID in ax, manager in ecx; IDA's name is wrong, it is a jump into
    // the world's slot): slot 52 (+0xD0) of the game world (0 without one).
    int IsUniqueSpawnMsgControlled(WORD wWorldID);
    // sub_5F98D0 (__stdcall world / layer DWORD, trigger ID; the caller asserts the manager, the
    // function uses g_pGameWorldMgr itself; CGameTriggerAction_SWITCH_TRIGGER slot 3): the
    // trigger of the ID in the layer (WORD +2) of the world (low WORD), NULL without world,
    // layer or trigger.
    static CGameTrigger* FindTrigger(DWORD dwWorldLayer, DWORD dwTriggerID);
    // sub_5F9860 (manager in ecx; world / layer DWORD, name, scope, trigger ID pushed; the
    // VARIABLE actions' slot 3): slot 51 (FindTriggerVariable) of the world (low WORD) with the
    // layer (the DWORD at byte 2 of the key; only its WORD is used). NULL without the world.
    CGameTriggerVariable* FindTriggerVariable(DWORD dwWorldLayer, const std::string* pName,
                                              const std::string* pScope, DWORD dwTriggerID);
    // sub_5F9450 (world / layer key in eax, manager in ecx; ID, text, mode, type pushed; the
    // trigger message actions): 0x300C {WORD 0x0C1C, type, text} to players of the layer:
    // mode 1 every player, 2 every party master, 3 one random object (sent when it is a
    // player), 4 the object of the ID (1 when the ID is not there). 0 without the world, the
    // layer, objects or the picked object; 0 (asserted) for another mode; else 1.
    int SendNoticeToUsers(const WORD* pwWorldKey, DWORD dwID, const std::string* pText,
                          int nMode, BYTE byType);
    // sub_5F9750 (__stdcall target text; no manager): "TARGET_PLAYER_ALL" 1,
    // "TARGET_PLAYER_PARTY_MASTER" 2, "TARGET_PLAYER_RANDOM" 3, "TARGET_PLAYER_EVENT_USER" 4
    // (CompareStringA locale 0x400, flags 0); another text asserts, 0.
    static int ToTargetMode(const std::string* pTarget);
    // NoOp_9 (0x5F9930; world ID in ax, manager in ecx): slot 53 (+0xD4) of the game world (0 without
    // one); when set a monster above level 110 is not spawned.
    int IsNoSpawnOverMaxLevel(WORD wWorldID);
    // sub_5F9950 (result in eax, entry result in ecx): the error code of an entry result (the
    // WORD at pdwResult).
    void ToErrorCode(WORD* pwError, const DWORD* pdwResult);
    // sub_5F9A20 (name in ecx; world / layer, JID pushed; no manager): the trigger of the code
    // name in the layer of the world runs its actions (type 3, {world / layer, JID}). 1; 0
    // without the world, the layer or the trigger.
    static int RunTriggerByCodeName(const std::string* pName, DWORD dwWorldLayer, DWORD dwJID);
    // sub_5F9890 (world / layer pushed, type in ebx, argument in esi; no manager; CGameWorld::
    // OnObjectEnter, OnMsg3C15): the trigger events of the type in the layer of the world
    // (CGameWorldLayer::FireTriggerEvents); nothing without the world or the layer.
    static void FireTriggerEvent(DWORD dwWorldLayer, const DWORD* pdwType, CGameEventArg* pArg);
    // sub_5F7390 (in eax): slot 16 of every world of the map +0x04 (a NULL entry is skipped).
    void Update();
    // The shard manager's packets (GameMsg.cpp): sub_5F7730 (chunk 94) 0xBC10, sub_5F7B50
    // (manager in ebx) 0x3C15: the game world jobs (kind 1 a new layer, 2 a closed layer, 3
    // OnCloseLayer; see the definition).
    void OnMsgBC10(CMsg* pMsg);
    void OnMsg3C15(CMsg* pMsg);

private:
    // sub_5F6CC0 (manager in eax; the destructor): every world of the map +0x04 gets slot 4
    // (Release) and is deleted (a NULL entry is skipped); then the map is emptied.
    void DeleteWorlds();

private:
    // +0x00 vftable 0xB00570
    WorldMap            m_mapWorld;             // +0x04 (sub_5F9BC0)
    WorldByCodeNameMap  m_hashWorldByCodeName;  // +0x10 (sub_5F9D20)
    CBoxOffice          m_BoxOffice;            // +0x38 (sub_602E30 / sub_602F00)
    WorldMap48          m_map48;                // +0x48 (sub_5F9BC0)
};

C_ASSERT(sizeof(CGameWorldMgr) == 0x54);

// The world slots CGameWorldMgr calls (CGameWorld, GameWorld.h): Update (16), Slot30,
// SpawnObject (6), Slot05, OnPCLeave (15) and CheckEnter (20).

// Slot 45 (+0xB4) of a game world (CGameWorld_Siege: 0x601C80, a folded DWORD getter):
// CGameWorld::Slot45 (GameWorld.h).

// CBoxOffice's slots 3, 6, 7 and 10: BoxOffice.h.

// sub_5ECFB0: CGameWorld::IsOnThisServer (GameWorld.h).

// ---------------------------------------------------------------------------------------------
// CGameWorld_Chins_Floor5 / CGameWorld_Chins_Floor6 (vftables 0xB0057C / 0xB0065C, 55 slots,
// 0x4C bytes): the fifth and sixth floor of the Qin-Shi tomb. Ctors 0x5F57B0 / 0x5F5880
// (__stdcall: CGameWorld_Chins, then the vftable); dtors sub_5F5810 / sub_5F58E0 (the vftable,
// then CGameWorld_Chins's sub_5EF040), deleting slot 0 0x5F5860 / 0x5F5930. Only slot 47
// differs from CGameWorld_Chins.

class CGameWorld_Chins_Floor5 : public CGameWorld_Chins
{
public:
    CGameWorld_Chins_Floor5() {}
    virtual ~CGameWorld_Chins_Floor5() {}

    // CGameWorld_Chins_Floor5::vf47 (0x5EF090, chunk 110)
    virtual BYTE CheckWorldLayer(const WORD* pwWorldLayer);                         // 47
};

C_ASSERT(sizeof(CGameWorld_Chins_Floor5) == 0x4C);

class CGameWorld_Chins_Floor6 : public CGameWorld_Chins
{
public:
    CGameWorld_Chins_Floor6() {}
    virtual ~CGameWorld_Chins_Floor6() {}

    // CGameWorld_Chins_Floor6::vf47 (0x5EF9B0, chunk 110)
    virtual BYTE CheckWorldLayer(const WORD* pwWorldLayer);                         // 47
};

C_ASSERT(sizeof(CGameWorld_Chins_Floor6) == 0x4C);
