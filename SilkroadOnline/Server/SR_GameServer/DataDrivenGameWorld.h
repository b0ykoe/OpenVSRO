#pragma once

#include <winsock2.h>
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "SR_GameServer/GameServerExtern.h"     // GOBJ_ENTRY_POINT
#include "SR_GameServer/GameWorld.h"

class CGObj;

// DataDrivenGameWorld.h: the game worlds configured by their _RefGame_World parameter group
// (CDataDrivenGameWorld, vftable 0xB01CDC, 58 slots; CGameWorld_Normalize_A 0xB01DCC derives
// from it). Slot 55 (LoadParams) reads the parameters; the entry checks (slots 20, 21, 27, 54),
// the spawn rules (slots 6, 53) and the return points (slot 50) follow them. The constructor
// 0x608370 sets the parameter defaults.

class CDataDrivenGameWorld : public CGameWorld
{
public:
    // The objects a layer spawned (by layer ID). The vectors come from operator new in
    // AddLayerObject; ReleaseLayerObjects empties and deletes them with their map entries, the
    // destructor only frees the map.
    typedef std::map<WORD, std::vector<CGObj*>*> LayerObjectMap;

    // CDataDrivenGameWorld::ctor (0x608370): the base, the map (cleared once more), the
    // defaults of the parameters (6.0 s untouchable, 6 squad members, "UNLIMITED", the level
    // maxima 0xFF), everything else 0.
    CDataDrivenGameWorld();
    // CDataDrivenGameWorld::dtor (0x6085A0; slot 0 the scalar deleting 0x608530): the string,
    // the map, then the base.
    virtual ~CDataDrivenGameWorld();                                                // 0

    // CDataDrivenGameWorld::vf04 (0x6098E0): CGameWorld::Release, then ReleaseLayerObjects.
    virtual void Release();                                                         // 4
    // CDataDrivenGameWorld::vf06 (0x609900): without PARTYMONSTER_SPAWN a party monster kind
    // (high nibble 1 of the spawn kind byte) becomes kind 0; then CGameWorld::SpawnObject.
    virtual void* SpawnObject(DWORD dwWorldRegion, INT_PTR nOwner, const BYTE* pRefObj,
                              INT_PTR nArg6,
                              INT_PTR nAI, GOBJ_PLACE* pPlace, float fAngle, DWORD dwFlags,
                              INT_PTR nArg11, float f3);                                // 6
    // CDataDrivenGameWorld::vf10 (0x609810): the world ID asserted, then CGameWorld::Slot10.
    virtual INT_PTR Slot10(const WORD* pwWorldID, WORD wKind, DWORD_PTR dwArg1, DWORD dwArg2); // 10
    // CDataDrivenGameWorld::vf14 (0x60A070, chunk 107).
    virtual BYTE OnObjectEnter(WORD wLayerID, CGObj* pObj);                         // 14
    // CDataDrivenGameWorld::vf15 (0x60A190): CGameWorld::OnPCLeave; a player leaving (result 1)
    // leaves the temple user list (USER_COUNTING_ON_TEMPLE_ASSOCIATION) and, in a siege
    // dungeon, the fortress of the layer (m_Param.m_dw8; asserted, 2, without it) tells the
    // shard manager (CSiegeFortress::SendKind25ToShardManager).
    virtual BYTE OnPCLeave(CGObjPC* pPC, WORD wLayerID);                            // 15
    // CDataDrivenGameWorld::vf16 (0x609850, chunk 107).
    virtual void Update();                                                          // 16
    // CDataDrivenGameWorld::vf17 (0x6098C0): ReleaseLayerObjects of the layer, then
    // CGameWorld::CloseLayer.
    virtual BYTE CloseLayer(WORD wLayerID);                                         // 17
    // CDataDrivenGameWorld::vf19 (0x608320): INS_SIEGE_DUNGEON (the world's code name).
    virtual int IsSiegeDungeon();                                                   // 19
    // CDataDrivenGameWorld::vf20 (0x609C30): CGameWorld::CheckEnter, then the entry limits of
    // the parameters (16 LIMIT, 19 party, 23 / 22 job suit, 20 level, 27 / 26 riding, 25 / 24
    // cart, 29 / 28 free battle team, 21 temple association rates, 31 group cool time, 32 / 33
    // stall / trade state); 1 when all pass. Without a suit the temple rate checks are skipped.
    virtual DWORD CheckEnter(CGObjPC* pPC, WORD wLayerID);                          // 20
    // CDataDrivenGameWorld::vf21 (0x60A230): slot 20 with layer 0 is 1; else FALSE with 0x18F5
    // in the low WORD of *pdwResult.
    virtual BOOL CanEnter(CGObjPC* pPC, DWORD* pdwResult);                          // 21
    // CDataDrivenGameWorld::vf26 (0x60A650): with ENTER_LIMIT_CONDITION_ENTRY_MAXIMUM_NUM the
    // entry count of the player's record of the world (reset on a new day) must be below it
    // (17 otherwise); then CreatePartyEntry with ENTER_LIMIT_CONDITION_PARTY, else
    // SetDefaultLayer (1).
    virtual WORD CreateEntry(CGObjPC* pPC, DWORD* pdwInstance);                     // 26
    // CDataDrivenGameWorld::vf27 (0x60A5B0): the instance record the player entered last: 3
    // without one or when its layer is gone / not that instance; 1 with the layer in the low
    // WORD of *pdwInstance for this world; else 30 with ENTER_LIMIT_CONDITION_GAME_WORLD_
    // ASSIGNED, 3 without. 2 (asserted) when the record's world is unknown.
    virtual BYTE GetEntryKind(CGObjPC* pPC, DWORD* pdwInstance);                    // 27
    // CDataDrivenGameWorld::vf28 (0x608330): GAMEWORLD_ENTRY_UNTOUCHABLE_TIME.
    virtual float GetEntryUntouchableTime();                                        // 28
    // CDataDrivenGameWorld::vf29 (0x608340): MAX_SQUAD_MEMBER_COUNT.
    virtual DWORD GetSquadMax();                                                    // 29
    // CDataDrivenGameWorld::vf47 (0x609760): 1 when the layer of the pair exists; 0 (logged and
    // asserted) without the world, its reference or the layer.
    virtual BYTE CheckWorldLayer(const WORD* pwWorldLayer);                         // 47
    // CDataDrivenGameWorld::vf48 (0x60A360): ENTER_LIMIT_CONDITION_RIDE_COS_NOT_RIDING is not
    // 1.
    virtual int IsCosRidingAllowed();                                               // 48
    // Slot 49 (0x60AAF0, IDA "UMSSchedulerProxy::GetTransferListEvent"): the DWORD +0xE0
    // (USER_COUNTING_ON_TEMPLE_ASSOCIATION).
    virtual int IsUserCountingOnTemple();                                           // 49
    // CDataDrivenGameWorld::vf50 (0x60AB00): with FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_SWITCH
    // the special target of the player's job (none / thief: the thief target; trader /
    // hunter: the merchant hunter target); 1, else 0.
    virtual int GetEntryPoint(CGObjPC* pPC, WORD* pwWorldID, GOBJ_ENTRY_POINT* pPoint); // 50
    // CDataDrivenGameWorld::vf52 (0x608350): CONTROL_NOTIFY_SPAWN_UNIQUE_MONSTER_MSG.
    virtual int IsUniqueSpawnMsgControlled();                                       // 52
    // CDataDrivenGameWorld::vf53 (0x608360): DO_NOT_SPAWN_MONSTER_OVER_MAX_SERVICE_LEVEL (the
    // BYTE, zero-extended).
    virtual int IsNoSpawnOverMaxLevel();                                            // 53
    // CDataDrivenGameWorld::vf54 (0x60A740): *pdwInstance (low WORD) 1; with ENTER_LIMIT_
    // CONDITION_PARTY the master enters (0), another member follows the master into its layer
    // (18 when the master is in another world or in none this server has); 2 without the party
    // or a member.
    virtual WORD CreateRelayEntry(CGObjPC* pPC, DWORD* pdwInstance);                // 54
    // CDataDrivenGameWorld::vf55 (0x608630): the parameters of the world's reference (its
    // ConfigGroupCodeName128 group): the flags above, the level limits, the special targets,
    // the group cool time (in seconds) and the siege dungeon flag. A NULL reference is
    // asserted.
    virtual void LoadParams(const RefGameWorld* pRef);                              // 55
    // CDataDrivenGameWorld::vf56 (0x60A020): may the item be worn here: a job suit
    // (CAN_WEARING_CONDITION_TRIJOB_EQUIP), a free battle item (..._FREEBATTLE_EQUIP), else 1.
    virtual int CanWearItem(CGObj* pItem);                                          // 56
    // CDataDrivenGameWorld::vf57 (0x609970; this unused): the NPCs of the instance world's
    // _RefGameWorldNPC rows are spawned in the world / layer (CGameWorldMgr::SpawnMonster with
    // the reference tactics, the kind of the Rarity). 1; 0 (asserted, logged) without rows.
    virtual int SpawnWorldNPCs(const DWORD* pdwWorldLayer, const std::string* pstrCodeName); // 57

    // sub_60A260 (__thiscall; layer, object pushed; CWicket::vf10 kind 9): the object goes to
    // the vector of the layer; a layer without one gets a new vector (operator new).
    void AddLayerObject(WORD wLayerID, CGObj* pObj);
    // sub_60A470 (world in eax; slot 4): every object of every layer gets SetLifeState(3, 255,
    // 0), its vector is emptied and deleted and the map cleared.
    void ReleaseLayerObjects();
    // sub_60A370 (world in eax, layer pushed; slot 17): the same for one layer (its vector
    // deleted, its map entry erased).
    void ReleaseLayerObjects(WORD wLayerID);
    // sub_60A7F0 (player in esi; world, result pushed; slot 26): the party entry; see the
    // definition. 1, 15 (a new layer requested), 18, 2 or CreateInstanceWorld's result.
    WORD CreatePartyEntry(CGObjPC* pPC, DWORD* pdwInstance);
    // sub_60AAE0 (result in eax; slot 26; this unused): layer 0 becomes 1; al 1.
    static BYTE SetDefaultLayer(WORD* pwLayer);

public:
    LayerObjectMap  m_mapLayerObject;               // +4C sub_60ABE0 (ctor), sub_608550 (dtor)
    DWORD           m_bPartyMonsterSpawn;           // +58 PARTYMONSTER_SPAWN
    float           m_fEntryUntouchableTime;        // +5C GAMEWORLD_ENTRY_UNTOUCHABLE_TIME 6.0
    DWORD           m_dwMaxSquadMember;             // +60 MAX_SQUAD_MEMBER_COUNT 6
    std::string     m_strEnterLimit;                // +64 ENTER_LIMIT_CONDITION_ENTRY "UNLIMITED"
    DWORD           m_bLimitParty;                  // +80 ENTER_LIMIT_CONDITION_PARTY
    DWORD           m_bLimitWorldAssigned;          // +84 ..._GAME_WORLD_ASSIGNED
    DWORD           m_bLimitJobSuitOn;              // +88 ..._JOB_CLOTHES_PUT_ON
    DWORD           m_bLimitJobSuitOff;             // +8C ..._JOB_CLOTHES_TAKE_OFF
    BYTE            m_byLevelMin;                   // +90 ..._LEVEL_MINIMUM_NUM 0
    BYTE            m_byLevelMax;                   // +91 ..._LEVEL_MAXIMUM_NUM 0xFF
    BYTE            m_byMaxLevelMin;                // +92 ..._MAX_LEVEL_MINIMUM_NUM 0
    BYTE            m_byMaxLevelMax;                // +93 ..._MAX_LEVEL_MAXIMUM_NUM 0xFF
    DWORD           m_dwEntryMax;                   // +94 ..._ENTRY_MAXIMUM_NUM
    DWORD           m_bLimitRiding;                 // +98 ..._RIDE_COS_RIDING
    DWORD           m_bLimitNotRiding;              // +9C ..._RIDE_COS_NOT_RIDING
    DWORD           m_bLimitCart;                   // +A0 ..._TRADE_COS_RIDING
    DWORD           m_bLimitNoCart;                 // +A4 ..._TRADE_COS_NOT_RIDING
    DWORD           m_bLimitFreeBattleOn;           // +A8 ..._FRPVP_VOUCHER_PUT_ON
    DWORD           m_bLimitFreeBattleOff;          // +AC ..._FRPVP_VOUCHER_TAKE_OFF
    DWORD           m_bLimitTemple;                 // +B0 ..._TEMPLE_ASSOCIATION
    DWORD           m_dwTempleMinimum;              // +B4 ..._TEMPLE_ASSOCIATION_MINIMUM_NUM
    int             m_nTempleRateMerchantHunter;    // +B8 ..._RATE_MERCHANT_HUNTER
    int             m_nTempleRateThief;             // +BC ..._RATE_THIEF
    DWORD           m_bLimitStall;                  // +C0 ENTERWORLD_LIMIT_CONDITION_FLEAMARKET
    DWORD           m_bLimitTrade;                  // +C4 ENTERWORLD_LIMIT_CONDITION_TRADE
    DWORD           m_bWearTrijobEquip;             // +C8 CAN_WEARING_CONDITION_TRIJOB_EQUIP
    DWORD           m_bWearFreeBattleEquip;         // +CC CAN_WEARING_CONDITION_FREEBATTLE_EQUIP
    DWORD           m_bSiegeDungeon;                // +D0 INS_SIEGE_DUNGEON (slot 19)
    DWORD           m_dwCoolTimeGroupID;            // +D4 the world group (its ID)
    DWORD           m_bCoolTime;                    // +D8 ENTER_WORLD_GROUP_COOL_TIME found
    DWORD           m_dwCoolTimeSeconds;            // +DC 60 * the minutes of the group
    DWORD           m_bUserCountingTemple;          // +E0 USER_COUNTING_ON_TEMPLE_ASSOCIATION
    DWORD           m_bSpecialTarget;               // +E4 FAILED_ENTER_WORLD_TO_SPECIAL_TARGET_SWITCH
    WORD            m_wThiefWorldID;                // +E8 ..._GAMEWORLD_THIEF (its world ID)
    GOBJ_ENTRY_POINT m_ThiefPoint;                  // +EA ..._REGION / POSX / POSY / POSZ_THIEF
    WORD            m_wHunterWorldID;               // +F8 ..._GAMEWORLD_MERCHANT_HUNTER
    GOBJ_ENTRY_POINT m_HunterPoint;                 // +FA ..._MERCHANT_HUNTER
    DWORD           m_bNotifyUniqueSpawn;           // +108 CONTROL_NOTIFY_SPAWN_UNIQUE_MONSTER_MSG
    BYTE            m_bNoSpawnOverMaxLevel;         // +10C DO_NOT_SPAWN_MONSTER_OVER_MAX_SERVICE_LEVEL
};

C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_mapLayerObject) == 0x4C);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_strEnterLimit) == 0x64);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_bLimitParty) == 0x80);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_byLevelMin) == 0x90);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_bSiegeDungeon) == 0xD0);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_bUserCountingTemple) == 0xE0);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_ThiefPoint) == 0xEA);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_HunterPoint) == 0xFA);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_bNotifyUniqueSpawn) == 0x108);
C_ASSERT(FIELD_OFFSET(CDataDrivenGameWorld, m_bNoSpawnOverMaxLevel) == 0x10C);
C_ASSERT(sizeof(CDataDrivenGameWorld) == 0x110);
