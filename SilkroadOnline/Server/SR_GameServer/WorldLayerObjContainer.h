#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE
#include "SR_GameServer/AINavDataManager.h"
#include "BSLib/SingletonT.h"

class CGObj;

class CGObjPC;

// WorldLayerObjContainer.cpp: the objects of a message block (CMsgBlock +0x28) by game world
// layer. Layer 0 is a member, the layers from 1 are a vector (layer n at index n - 1, sized by
// the layer count the block is initialized with).

// ---------------------------------------------------------------------------------------------
// The objects of one layer (0x1C bytes): the players, by game ID, and every other object.

typedef std::map<DWORD, CGObjPC*>   LayerPCMap;

typedef std::map<DWORD, CGObj*>     LayerObjMap;

struct WORLD_LAYER_OBJS
{
    // sub_533190 (__stdcall): the maps, then the count.
    WORLD_LAYER_OBJS()
    {
        wPCCount = 0;
    }
    // sub_533200 (__stdcall) is the implicit destructor, sub_535AA0 the implicit copy.

    WORD            wPCCount;       // +00 the players the blocks count (CMsgBlock::AddObject)
    LayerPCMap      mapPC;          // +04 the players in the block
    LayerObjMap     mapObj;         // +10 the other objects in the block
};

C_ASSERT(FIELD_OFFSET(WORLD_LAYER_OBJS, mapPC) == 0x04);

C_ASSERT(FIELD_OFFSET(WORLD_LAYER_OBJS, mapObj) == 0x10);

C_ASSERT(sizeof(WORLD_LAYER_OBJS) == 0x1C);

// ---------------------------------------------------------------------------------------------
// CWorldLayerObjContainer (vftable 0xAF7FB0, 0x30 bytes)

class CWorldLayerObjContainer
{
public:
    // sub_533260 (__stdcall)
    CWorldLayerObjContainer() {}
    // sub_5332D0 (deleting CWorldLayerObjContainer::vf00 0x533500): the layers are erased, then
    // the members. sub_539A50 is the implicit copy.
    virtual ~CWorldLayerObjContainer();

    // sub_533340 (layer ID in ax, container in ebx): layer 0 or the layer of the vector; an ID
    // above the layer count is asserted (the vector's checked index then throws).
    WORLD_LAYER_OBJS* GetLayer(WORD wLayerID);
    // sub_5333C0 (layer ID in ax, container in ebx): the first player of the layer and the
    // player count.
    void GetPCs(WORD wLayerID, LayerPCMap::iterator* pItFirst, DWORD* pdwCount);
    // sub_533460 (layer ID in ax, container in esi): the first other object of the layer and
    // their count.
    void GetObjs(WORD wLayerID, LayerObjMap::iterator* pItFirst, DWORD* pdwCount);

public:
    std::vector<WORLD_LAYER_OBJS>   m_vecLayer;     // +04 the layers from 1 (sub_534980 resize)
    WORLD_LAYER_OBJS                m_Layer0;       // +14
};

C_ASSERT(sizeof(std::vector<WORLD_LAYER_OBJS>) == 0x10);

C_ASSERT(FIELD_OFFSET(CWorldLayerObjContainer, m_Layer0) == 0x14);

C_ASSERT(sizeof(CWorldLayerObjContainer) == 0x30);

class CMsg;

class CRegion;

class CWorldMap;

struct GOBJ_PLACE;

// Map.cpp: CMap, the map of the game world (CGame + 0x4C, g_pMap 0xD6A968): the world maps of
// the game worlds (CWorldMap, one per world, also set into the world by its slot 9), the load
// of the navigation data through the object 0xCC387C and the round of the region times. The
// free functions of the part: the region of a place, the place fitting, the cells around a
// place, the online state of the regions of a game server.

// ---------------------------------------------------------------------------------------------
// CMap (vftable 0xAF7F88, 0x28 bytes)

typedef std::map<DWORD, CWorldMap*>     WorldMapMap;

typedef std::map<DWORD, CRegion*>       RegionMap;

// The regions by climate ID (CWorldMap +0x20; CMap +0x10 is the same type, sub_531460 /
// sub_530350, not used by CMap).
typedef std::map<DWORD, std::vector<CRegion*> >  ClimateRegionMap;

class CMap;

#define g_pMap (CSingletonT<CMap>::ms_pInstance)

// The singleton base sits at +4 (the constructor stores this + 4 - 4); its destructor clears
// g_pMap after the members are destroyed.
class CMap : public CSingletonT<CMap>
{
public:
    // CMap::ctor (0x530240): g_pMap (asserted when already set), then the members.
    CMap();
    // sub_5303A0 (deleting CMap::vf00 0x5302E0): Clear, the members, then g_pMap NULL.
    virtual ~CMap();

    // sub_5304E0 (path in eax): the navigation data of the path, the world maps, the region
    // round from world 1 and the objects of the event zones ("GATE", "OBJECT").
    BOOL Initialize(const char* pszPath);
    // sub_530890 (in eax): slot ... of each world map (sub_53B670); FALSE at the first failure.
    BOOL InitializeStructures();
    // sub_530420 (in eax): the world maps leave their worlds and are released, the data
    // 0xCD7DF0 is cleared, then the navigation data (0xCC387C slot 2).
    void Clear();
    // sub_530D60: the time of the regions of world 1 to their users (0x3027); bForced: all
    // regions (after a time command), else the next region of the round.
    void OnTimeChanged(BOOL bForced);
    // sub_530CC0 (in eax, message in edi; 0x3809 packets of the shard manager): each world map
    // reads the message from the same position.
    void OnShardMsg(CMsg* pMsg);
    // sub_530C10 (world ID in ax, in ecx): the world map, NULL without one.
    CWorldMap* FindWorldMap(WORD wWorldID);

protected:
    // sub_530720 (__stdcall): a world map for each game world (at least two worlds).
    BOOL CreateWorldMaps();

public:
    WorldMapMap                     m_mapWorld;     // +04 by world ID
    ClimateRegionMap                m_map10;        // +10
    RegionMap::iterator             m_itRegion;     // +1C the round of OnTimeChanged (world 1)
    DWORD                           m_dw24;         // +24

public:
    // Former free functions (R4b, CMap placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CMap.
    // sub_5301B0 (__cdecl; the callback of 0xCC387C slot 7): an object entered the event zone
    // pZone (its +4 the reference ID); CGame::ApplyRef0D0.
    static int __cdecl OnEventZoneObject(void* pZone, DWORD dwArg, void* pObj); // 0x5301B0
    // CGameWorld slots 20 (+0x50) and 50 (+0xC8): CGameWorld::CheckEnter / GetEntryPoint
    // (GameWorld.h).
    // sub_62EB50 / sub_62EB80 / sub_62EBB0 (SiegeFortress.cpp; the manager is only asserted by the
    // callers): the shard information's siege flags (+0x25 the siege runs, +0x24 the request
    // period, +0x26 the tax period) are 1.
    // CSiegeFortressMgr::IsSiegeRunning (SiegeFortress.h).
    // CSiegeFortressMgr::IsRequestPeriod (SiegeFortress.h).
    // CSiegeFortressMgr::IsTaxPeriod (SiegeFortress.h).
    // SendServerEventDataForEnterGame / SendServerEventRemainRewardTimeForEnterGame: members of
    // CServerEvent_Middleman (ServerEvent.h).
    // sub_530910 (Map.cpp): a game server of the shard is up (1) or down (0); the regions of world
    // 1 it serves get the state; their count.
    static int SetGameServerOnline(WORD wBodyID, BOOL bOnline); // 0x530910
    // sub_530A00 (place2 in ebx; world / region, 1 and the place pushed): fits the place the item
    // enters at to the map (g_pMap asserted by the caller).
    // 0x530A00
    static void FitPlace(GOBJ_PLACE* pPlace2, DWORD* pdwWorldRegion, int nOne, GOBJ_PLACE place);
    // sub_5F6E20 (record in eax): the world and the layer of the record are open (the layer's
    // create time matches the record's OpenedTime).
    // CGameWorldMgr::IsInstanceDataOpen: GameWorldMgr.h.
    // sub_5F7330 (manager in ecx): the object enters the instance world; 1 on success.
    // CGameWorldMgr::EnterInstanceWorld: GameWorldMgr.h.
    // sub_5F7580 (object in eax, manager in ebx): slot 183.
    // CGameWorldMgr::LeaveWorld: GameWorldMgr.h.
    // j_STL_vector_Xran_128 (world in eax, layer in ecx): CGameWorld::GetLayer; slot 23 (+0x5C):
    // CGameWorld::GetWorldContextController; CGameWorldLayer slots 2 / 3 (GetData / SetData), +8 the
    // objects (GetUsers), +0x34 the event handlers (GetEventHandlers): GameWorld.h.
    // sub_530C70 (__stdcall; g_pMap asserted by the caller): the region of the world / layer, NULL
    // without one. +0x10 points to the region ID.
    static CRegion* FindRegion(DWORD* pdwWorldLayer, WORD wRegionID); // 0x530C70
    // sub_530F40 (__cdecl): the regions of the server (g_wGameServerIndex) in *pVec, then only those
    // of the instance world wWorldID are kept; the count.
    static int GetServerRegionsOfWorld(WORD wWorldID, std::vector<DWORD>* pVec); // 0x530F40
    // sub_531180 (vector in eax, place in edi; __cdecl): the cells of the world / layer around the
    // place within fRadius.
    // 0x531180
    static void CollectCells(std::vector<void*>* pVec, const GOBJ_PLACE* pPlace,
                             const DWORD* pdwWorldLayer, float fRadius);
    // sub_531240 (position in esi; __stdcall): the position moved by a random distance up to
    // fRadius (at least fMin) in a random direction, the region normalized.
    // 0x531240
    static void RandomOffset(Vector3* pPos, float fRadius, WORD* pwRegionID, float fMin);
};

C_ASSERT(sizeof(WorldMapMap) == 0xC);

// VC++ 2005 layout: C_ASSERT(sizeof(RegionMap::iterator) == 8);

// VC++ 2005 layout: C_ASSERT(sizeof(CMap) == 0x28);

// ---------------------------------------------------------------------------------------------
// The data 0xCD7DF0 (dynamic initializer sub_5301F0, exit sub_530020): entries by region ID,
// each a vector of items with a buffer. Cleared with the map (sub_530070, also by sub_556610).
// Filled from the SimpleDungeonData files by CAINavDataManager::LoadSimpleDungeonData.

struct MAP_DATA_ITEM
{
    DWORD   dw00;           // +00 the count of 12-byte items
    BYTE*   pBuffer;        // +04 delete[]
};

// The key is a WORD (the region ID; the lookup sub_53C210 compares WORDs).
typedef std::map<WORD, MAP_DATA_ENTRY*> MapDataMap;

// sub_530070: every entry (its items first) deleted, the map emptied.
void MapData_Clear();

// sub_53B220 (__stdcall; also inlined in CWorldMap::LoadRegions): the entry of the region ID,
// NULL without one.
MAP_DATA_ENTRY* MapData_Find(WORD wRegionID);

extern MapDataMap g_mapMapData;     // 0xCD7DF0

// ---------------------------------------------------------------------------------------------
// The free functions

// sub_530C70 (__stdcall; g_pMap asserted by the caller): the region of the world / layer, NULL
// without one (GObj.h). sub_530A00: CMap::FitPlace (GItem.h). sub_531180: CMap::CollectCells
// (GSkillObject.h). sub_530910: CMap::SetGameServerOnline (GameServerExtern.h).

// ---------------------------------------------------------------------------------------------
// CWorldMap (WorldMap.h): these calls of CMap are defined in WorldMap.cpp. The region wrappers
// below are defined in Region.cpp.

CWorldMap* WorldMap_New();                                              // new + sub_53B280

class CMsg;

class CGObj;

class CRegion;

// MsgBlock.cpp: the message blocks of the regions. A region (CRgnObject: one block per cell of
// its navigation data, CRgnTerrain: one terrain block) keeps its objects in blocks; a block
// knows the blocks that see it (m_vecLinked) and, for each of them, the blocks it sees that the
// other one does not (m_mapDiff). Objects entering or leaving a block are announced to the
// players of the linked blocks of the same layer (0x3015 / 0x3016), and a player gets the
// objects around it (0x3017 .. 0x3019).

class CMsgBlock;

typedef std::vector<CMsgBlock*>                     MsgBlockVector;

typedef std::map<CMsgBlock*, MsgBlockVector>        MsgBlockDiffMap;

// ---------------------------------------------------------------------------------------------
// CMsgBlock (vftable 0xAF7F90, 0x58 bytes)

class CMsgBlock
{
public:
    // sub_533520 (__stdcall); sub_539970 is the implicit copy.
    CMsgBlock();
    // CMsgBlock::dtor (0x533610, deleting CMsgBlock::vf00 0x5335A0): the members.
    virtual ~CMsgBlock() {}                                                     // 0

    // CMsgBlock::vf01 (0x5336A0): the region (asserted when NULL), the ID and the layers from 1;
    // TRUE.
    virtual BOOL Initialize(CRegion* pRegion, DWORD dwID, WORD wLayerCount);    // 1
    // CMsgBlock::vf02 (0x534340): the object enters the block, coming from pFrom (NULL: from
    // nowhere). The blocks it sees new (all linked blocks and this one without pFrom or when
    // pFrom is no linked block) send their objects to it and tell their players about it;
    // then it joins the block. The result of the insert.
    virtual BOOL AddObject(CGObj* pObj, CMsgBlock* pFrom, BYTE byReason);       // 2
    // CMsgBlock::vf03 (0x5344B0): the object leaves the block towards pTo (NULL: leaves the
    // world); the blocks it no longer sees remove their objects at its client and tell their
    // players that it left.
    virtual int RemoveObject(CGObj* pObj, CMsgBlock* pTo);                      // 3
    // TRUE when the place is in the block.
    virtual BOOL Contains(GOBJ_PLACE place) = 0;                                // 4
    // CMsgBlock::vf05 (0x5336E0): pBlock sees this block (no duplicates; an empty difference
    // list for it). NULL or this block is asserted (0).
    virtual int Link(CMsgBlock* pBlock);                                        // 5
    // CMsgBlock::vf06 (0x534150): the message to the players of the layer (0xFFFF: the layers
    // from 1) in this block and in the linked blocks of enabled regions; the message is marked
    // read.
    virtual WORD SendToLayer(WORD wLayerID, CMsg* pMsg);                        // 6

    // sub_534610 (block in edi; CRgnObject::vf17): the difference lists of the linked blocks.
    void BuildDiffs();
    // sub_534740 (object in eax, block in ecx, iterator in esi): the first player and the player
    // count of the object's layer.
    void GetObjLayerPCs(CGObj* pObj, LayerPCMap::iterator* pItFirst, DWORD* pdwCount);
    // sub_534770 (object in eax, block in ecx, iterator in esi): the same for the other objects.
    void GetObjLayerObjs(CGObj* pObj, LayerObjMap::iterator* pItFirst, DWORD* pdwCount);
    // 0x5347A0 (IDA's NoOp_5; object in eax, block in ecx): the player count of the object's
    // layer.
    WORD GetObjLayerPCCount(CGObj* pObj);
    // 0x5347C0 (IDA's NoOp_6; world / layer in eax, block in ecx): the player count of the
    // layer (the WORD +2).
    WORD GetLayerPCCount(const WORD* pwWorldLayer);
    // sub_533900 (block in eax): the DWORD +0xC of the block's region (0 without a region).
    DWORD IsRegionEnabled();
    // sub_537700 (block in eax): the linked blocks beyond the first eight (-8 without any).
    int GetExtraLinkCount();

    // sub_5341E0 (layer ID in ax, block in ecx, message in edi): the message to the players of
    // the layer in this block (0xFFFF: the layers from 1, up to the first layer without
    // players).
    void SendToLayerPCs(WORD wLayerID, CMsg* pMsg);

protected:
    // sub_533E70 (block in eax, object in esi): the objects of the blocks around the player in
    // packets 0x3017 (mode, count), the data (0x3019, in pieces) and 0x3018. Mode 1: spawn data
    // of the objects (sub_533910), 2: their game IDs (sub_533B90, only for a player in the
    // state of byte 11 with a command source).
    int SendObjectsTo(CGObj* pObj, BYTE byMode);
    // sub_533F70 (__stdcall): the object entered (0x3015: its data, the reason, for 5 / 6 the
    // DWORD +0x154 of the item) to the players of its layer.
    LONG NotifyEnter(CGObj* pObj, BYTE byReason);
    // sub_534050 (object in esi): the object left (0x3016: its game ID) to the players of its
    // layer.
    LONG NotifyLeave(CGObj* pObj);
    // sub_5340E0 (block in eax, object in edi): the object into the map of its layer (a game ID
    // that is there already is asserted).
    BOOL InsertObject(CGObj* pObj);
    // sub_533910 (block in eax): the players and objects of the object's layer and the objects
    // of layer 0 into the buffer 0xC66A00 (slot 294, mode 2); NPCs get event 10 for a player.
    // The count, 0 when there is nothing.
    int WriteSpawnData(CGObj* pObj);
    // sub_533B90 (object in eax): the game IDs of the same objects.
    int WriteGameIDs(CGObj* pObj);
    // sub_534680 (__stdcall): the linked blocks of this block that pKey does not see (and that
    // are not pKey) into *pOut (asserted when not empty).
    void CollectDiff(CMsgBlock* pKey, MsgBlockVector* pOut);
    // sub_5342A0 (layer in eax): every player of the layer as a target of the agent message
    // 0xCD7E18, then the message is sent.
    static void SendToPCs(WORLD_LAYER_OBJS* pLayer, CMsg* pMsg);

public:
    CRegion*                    m_pRegion;      // +04
    DWORD                       m_dwID;         // +08 the cell index (terrain: the region)
    MsgBlockVector              m_vecLinked;    // +0C the blocks that see this one
    MsgBlockDiffMap             m_mapDiff;      // +1C linked block -> blocks only this one sees
    CWorldLayerObjContainer     m_Layers;       // +28
};

C_ASSERT(FIELD_OFFSET(CMsgBlock, m_vecLinked) == 0x0C);

C_ASSERT(FIELD_OFFSET(CMsgBlock, m_mapDiff) == 0x1C);

C_ASSERT(FIELD_OFFSET(CMsgBlock, m_Layers) == 0x28);

C_ASSERT(sizeof(CMsgBlock) == 0x58);

// ---------------------------------------------------------------------------------------------
// CMsgBlockObject (vftable 0xAF7FB8, 0x58 bytes): a cell of the navigation data of an object
// region.

class CMsgBlockObject : public CMsgBlock
{
public:
    // CMsgBlockObject::ctor (0x5374E0); CMsgBlockObject::ctor_2 (0x539910) is the implicit
    // copy.
    CMsgBlockObject() {}
    // sub_537560 (deleting CMsgBlockObject::vf00 0x537540)
    virtual ~CMsgBlockObject() {}                                               // 0

    // CMsgBlockObject::vf01 (0x5375B0)
    virtual BOOL Initialize(CRegion* pRegion, DWORD dwID, WORD wLayerCount);    // 1
    // CMsgBlockObject::vf04 (0x5374A0): a dungeon region and the cell of the place (slot 6 of
    // the place's navigation cell) is this block.
    virtual BOOL Contains(GOBJ_PLACE place);                                    // 4

    // sub_5375D0 (block in ebx; CRgnObject::vf08): the linked blocks of regions of type 2 or
    // more into *pOut (after the navigation data's slot 7 for the block).
    DWORD CollectObjectRegionBlocks(MsgBlockVector* pOut);
};

C_ASSERT(sizeof(CMsgBlockObject) == 0x58);
