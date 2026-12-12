#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/StringCheck.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GObjIDAllocator.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/WorldLayerObjContainer.h"   // CMap (CGame +0x4C)
#include <string.h>
#include <set>
#include "BSLib/SingletonT.h"
#include "BSNet/ScheduledCallbacker.h"

// ---------------------------------------------------------------------------------------------
// The overlapped job manager of the game (CGame + 0xE4, 0x30 bytes): OverlappedJobMgr.h.

// ---------------------------------------------------------------------------------------------
// The timer jobs of the game: CScheduledCallbacker<CGame, DWORD> (CGame + 0x2200, 0x14 bytes,
// 24-byte entries), BSNet/ScheduledCallbacker.h.

// A gate of an instance world (0x68 bytes): its place and the description of the teleport.
struct GAME_GATE
{
    // sub_41A900: world / instance 1 / 1, the rest 0.
    GAME_GATE()
    {
        point.dw00 = MAKELONG(1, 1);
        point.z = 0.0f;
        point.y = 0.0f;
        point.dw04 = 0;
        point.x = 0.0f;
        point.dw08 = 0;
        point.wRegionID = 0;
    }
    // sub_41A970: the description (sub_418EC0).
    ~GAME_GATE() {}

    GAME_POINT          point;      // +00
    GOBJ_SPAWN_INFO     info;       // +1C
};

C_ASSERT(sizeof(GAME_GATE) == 0x68);

class CMsg;

class CGObj;

class CGObjPC;

class CGObjChar;

class CGItem;

struct LobbyEntry;

typedef std::map<DWORD, CGItem*>                        GameItemMap;

typedef stdext::hash_map<std::string, CGObjPC*>         GamePCNameMap;

typedef std::map<DWORD, CGObjPC*>                       GamePCMap;

typedef stdext::hash_map<DWORD, CGObj*>                 GameObjectMap;

// CGame: the game world of the server (CMainProcess + 0x400D0, 0x22E0 bytes, g_pGame 0xD6A8E8).
// It owns the map, the command dispatcher, the object factory, the overlapped jobs, the name
// filter and the timer jobs, and keeps the objects by ID, the players by JID and by name, and
// the items on the ground.
//
// The functions 0x416xxx .. 0x41cxxx of the class (the world entry and exit, the server up /
// down and cord handlers ...) are in GameCord.cpp, GameWorld.cpp and GameGM.cpp.
// The original has the CSingletonT base at +8 (RTTI mdisp 8; +4 is never touched); VC2005 places
// it at +4 here, m_dw08 keeps the members at their offsets (open point of work\RTTI_audit.txt).
class CGame : public CSingletonT<CGame>
{
public:
    CGame();                                    // CGame::ctor 0x412610
    virtual ~CGame();                           // 0 CGame::dtor 0x412860 (vf00 0x4127a0)

    // InitializeGame (0x412c20): the locale, the name filter, the managers, the timer jobs and
    // the town guard. FALSE on the first failure (logged).
    BOOL Initialize();
    // sub_413840: one pass of the main loop (fElapsed seconds since the last one, 0 .. 1).
    void Update(float fElapsed);
    // sub_414260: the packets the main process has no handler for.
    void OnUnhandledMsg(CMsg* pMsg);

    // sub_4129F0 (from the destructor): removes every object, saves the players' data and
    // clears the map.
    void Shutdown();
    // sub_4117E0: adds the object with the ID (players also to m_vecPC); FALSE when the ID is
    // taken.
    BOOL AddObject(CGObj* pObj, DWORD dwID);
    // sub_41CCF0 (GS4, inline here): the object with the ID, NULL when there is none.
    CGObj* FindObject(DWORD dwID)
    {
        GameObjectMap::iterator it = m_mapObject.find(dwID);
        if (it == m_mapObject.end())
            return NULL;
        return it->second;
    }
    // sub_411780: TRUE while the game server with the body ID is up.
    BOOL IsGameServerOnline(DWORD dwBodyID);
    // sub_411870 (name in edx, game in esi): the player with the name, NULL when there is none.
    CGObjPC* FindPCByName(const char* pszName);
    // sub_51DD90 (name in edx, game in esi; sub_521050): the same in the second name map
    // (+0x2268).
    CGObjPC* FindPCByName2(const char* pszName);
    // sub_412BE0 (hour in al): the hour of the game time (at most 23).
    void SetHour(BYTE byHour);
    // sub_4116C0: the number of active regions of game world 1.
    static int CountActiveRegions();

    // --- timer jobs ---------------------------------------------------------------------
    void OnTimer_1s();                          // sub_414140, every 1000 ms
    void OnTimer_AI();                          // 0x414100, every 300 ms
    void OnTimer_10min();                       // sub_413FB0, every 600000 ms
    void OnTimer_GameWorld();                   // 0x414120, every 300 ms
    void OnTimer_GuildWar();                    // MainTimer_BroadcastGuildWarState 0x41af40
    void OnTimer_Weather();                     // sub_414250, 600000 ms / regions

    // --- GS4 (0x416xxx .. 0x41cxxx) -----------------------------------------------------
    // CGame::EnterWorld (0x417240): the player of the lobby entry enters the game world and the
    // maps of the game; FALSE when the object could not be activated.
    BOOL EnterWorld(LobbyEntry* pEntry);
    // sub_417090 (object in esi): removes the object from the world.
    void RemoveObject(CGObj* pObj);
    // sub_4177D0: the player whose connection ended leaves the world and the maps; the result
    // of the lobby (0 for a NULL player).
    int OnPCDisconnected(CGObjPC* pPC);
    // sub_417A80 (game in eax) / sub_417B30: the cord to the shard manager or to an agent
    // server closed (GameCord.cpp).
    void OnShardManagerClosed();
    void OnAgentServerClosed(WORD wAgentServerID);
    // sub_417D30 (item in edi) / sub_417DB0 (item in eax): the items on the ground.
    void AddItem(CGItem* pItem);
    void RemoveItem(CGItem* pItem);
    // sub_417E10 (list in edi) / sub_417E80 (list in ebx): the save queries of the players and
    // their execution at shutdown.
    void CollectCharDataQueries(std::list<std::string>* pList);
    void RunCharDataQueries(std::list<std::string>* pList);
    void OnGameServerUp(WORD wBodyID);          // sub_418060 (game in esi)
    void OnGameServerDown(WORD wBodyID);        // sub_418090
    // sub_4181D0 (the world / region DWORD in ebx): the objects of a game world that closes
    // are told to leave.
    void ExpelObjectsOfWorld(const DWORD* pdwWorldRegion);
    // sub_4184A0 (name in ecx, game in edi): no blank, not taken, allowed by the name filter.
    BYTE IsValidCharName(const std::string& strName);
    // sub_41B330 (code name in eax): the first object with the code name, NULL when none.
    CGObj* FindObjectByCodeName(const std::string& strCodeName);

private:
    // InitializeGame steps
    BOOL LoadInitialResources();                // sub_413670
    static void InitializeMonitors();           // sub_413590
    // sub_413B30: the network messages and the update of every object.
    void UpdateObjects();
    // sub_4139B0: the update of the items on the ground.
    void UpdateItems(float fElapsed);
    // sub_4140B0 (game in ebx): the slow pass (items, quests).
    void UpdateSlow();

    // OnUnhandledMsg handlers of this part (GameMsg.cpp)
    void OnShardMsg(CMsg* pMsg);                // sub_414890 (0xB808, game in edi)
    void OnShardMsg_AA00(CMsg* pMsg);           // sub_414930
    void OnShardMsg_300C_Notice(CMsg* pMsg);    // sub_414970 (unique monsters)
    void OnShardMsg_7025_Chat(CMsg* pMsg, WORD wOpcode); // sub_414E40 (0x7025 / 0xB025)
    void OnShardMsg_B010_GMCommandAck(CMsg* pMsg); // sub_4152E0
    // sub_4154D0 (packet in ecx, game pushed): the GM commands 0x780B (GameGM.cpp).
    void OnGMCommand(CMsg* pMsg);

public:
    DWORD                   m_dw08;             // +0008 the place of the original's singleton base
    DWORD                   m_bClosing;         // +000C set by Shutdown
    CGameTime               m_Time;             // +0010
    SYSTEMTIME              m_LocalTime;        // +0030
    float                   m_fFrameElapsed;    // +0040
    float                   m_fFrameTime;       // +0044 1 / 30 s
    int                     m_nFPS;             // +0048 30
    CMap                    m_Map;              // +004C
    CCmdDispatcher          m_CmdDispatcher;    // +0074
    CGObjFactory            m_GObjFactory;      // +00A0
    COverlappedJobMgr       m_OverlappedJobMgr; // +00E4
    CGObjChar*              m_pTownGuard;       // +0114
    CStringCheck            m_NameFilter;       // +0118
    CScheduledCallbacker<CGame, DWORD> m_Timer;            // +2200
    std::vector<DWORD>      m_vecGameServer;    // +2214 the game servers that are up
    std::vector<CGObjPC*>   m_vecPC;            // +2224
    GameItemMap             m_mapItem;          // +2234
    GamePCNameMap           m_mapPCByName;      // +2240
    GamePCNameMap           m_mapPCByName2;     // +2268
    GamePCMap               m_mapPCByJID;       // +2290
    GamePCMap               m_mapPCByCharID;    // +229C the players by CharID
    GamePCMap               m_map22A8;          // +22A8 by object ID, players of slot 335
    GameObjectMap           m_mapObject;        // +22B4
    DWORD                   m_dw22DC;           // +22DC

public:
    // Former free functions (R4b, CGame placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGame.
    // sub_412360
    static void CollectGameServerIDs();                     // 0x412360
    // sub_412530 (ID in ax), 0xFF if none
    static BYTE GetGameServerIndex(WORD wBodyID);           // 0x412530
    // sub_412590, 0 if none
    static WORD GetGameServerIDByIndex(BYTE byIndex);       // 0x412590
    // sub_416F80 (GameCord.cpp): a cord to a peer closed.
    void OnCordClosed(SERVER_BODY* pPeer);                  // 0x416F80
    // 0x418100 (game ID in eax; the callers take the CGame singleton first): Caravan::Add of
    // the game ID (sub_60C5A0).
    static void AddCaravan(DWORD dwGameID);                 // 0x418100
    // sub_418110
    static int ApplyRef0D0(CGObjChar* pChar, DWORD dwRefID, DWORD dwArg); // 0x418110
    // sub_418170
    static BOOL IsRef0D0FortressFree(DWORD dwRefID);        // 0x418170
    // The free helpers of the world part (GameWorld.cpp), called by the object, map, quest and
    // siege parts.
    // sub_418380
    static CGObj* FindListBObject(const DWORD* pdwWorldRegion, int nValue); // 0x418380
    // sub_418410
    static int SendNoticeToShard(const std::string& strText, BYTE byValue); // 0x418410
    // sub_41D370 (Game.cpp): every 10 s of the 1 s job.
    static void StoreQueryCounts();                         // 0x41D370
    // sub_485D90 (GObj.cpp): the object with the ID (CGame::FindObject after asserting g_pGame), NULL
    // when there is none.
    static CGObjChar* FindObjectByID(DWORD dwID);           // 0x485D90
    // GameServerExtern.h / GameWorldExtern.h
    // sub_485DC0 (GObj.cpp): the player with the JID (the map of CGame + 0x2290), NULL when there is
    // none.
    static CGObjPC* FindPCByJID(DWORD dwJID);               // 0x485DC0
    // sub_485DF0 (GObj.cpp): the player with the CharID (the map of CGame + 0x229C), NULL when there is
    // none.
    static CGObjPC* FindPCByCharID(DWORD dwCharID);         // 0x485DF0
    // sub_4DDE40 (name in esi; game and player pushed; sub_4E73D0): the player under the name in the
    // second name map of the game unless the name is there already.
    void AddPCName2(const char* pszName, CGObjPC* pPC);     // 0x4DDE40
    // sub_4DDFC0 (name in edx, game in edi; sub_4E73D0): the name out of the second name map.
    void RemovePCName2(const char* pszName);                // 0x4DDFC0
};

C_ASSERT(FIELD_OFFSET(CGame, m_bClosing) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGame, m_Map) == 0x4C);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_pTownGuard) == 0x114);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_NameFilter) == 0x118);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_Timer) == 0x2200);

// The 8-byte member pointer of CGame makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CGame, DWORD> CGameScheduler;
C_ASSERT(sizeof(CGameScheduler::SCHEDULE) == 0x18);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_mapItem) == 0x2234);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_mapPCByJID) == 0x2290);

// VC++ 2005 layout: C_ASSERT(FIELD_OFFSET(CGame, m_mapObject) == 0x22B4);

// VC++ 2005 layout: C_ASSERT(sizeof(CGame) == 0x22E0);

// The game server IDs of the shard by their 1-based position (0xCC3FD4, filled by
// sub_412360 at the start). The shard manager has the same table (SR_ShardManager\MainProcess);
// the game server's lookup of a missing position gives 0 instead of -1.
extern std::map<WORD, int> g_mapShardGameServerIndex;

// sub_4168F0 (message in edi, GameMsg4.cpp): 0xBC00 {the first two DWORDs of the message, the
// opcode, the rest} to the shard manager.
void GameMsg_SendBC00(CMsg* pMsg, WORD wOpcode);

// CEventArg (the base of the event arguments, sub_411260): EventHandlers.h.
