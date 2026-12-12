#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Msg.h"
#include "SR_GameServer/AIHive.h"
#include "SR_GameServer/AITactics.h"
#include "SR_GameServer/InstancePool.h"
#include "SR_GameServer/RefClassFactory.h"
#include "BSNet/ScheduledCallbacker.h"
#include "BSLib/SingletonT.h"

class CGObj;

class CGameWorldLayer;

struct RefTacticsRow;

namespace AI
{

// GameAI.h: the AI system: CGameAI (0xD6A96C) with its tactics, AI messages, hives and tactics
// groups, the squads of AI::CSquadManager and the direction helpers. The members of AI::CSquad
// but AddTactics / ReleasePlace / ChangePlace are in AISquad.cpp.


class CSquadManager;
struct RefObjCommon;

}  // namespace AI

// ---------------------------------------------------------------------------------------------
// CGameAI (vftable 0xAF968C, 0x16C bytes; the object 0xCE1EC0, 0xD6A96C points to it): the
// tactics, their squads, the AI messages and the hives of every game world.

// The reference tactics of one monster kind (stdext::hash_map +140 of CGameAI, keyed by the
// row's dw04, a RefObjID; 0x20 bytes, sub_54BFA0). vecWithFlag holds the rows with dw8C set.
struct AI_TACTICS_GROUP
{
    std::vector<RefTacticsRow*>     vecWithFlag;            // +00
    std::vector<RefTacticsRow*>     vecWithoutFlag;         // +10
    // sub_54C1C0: a random row of one vector of the group
    // (the only one without rand); NULL when it is empty.
    RefTacticsRow* Pick(BYTE bWithoutFlag) const;
};

C_ASSERT(sizeof(AI_TACTICS_GROUP) == 0x20);

class CGameAI : public CSingletonT<CGameAI>
{
public:
    typedef std::map<DWORD, AI::CAIHive*>                       HiveMap;
    typedef std::map<WORD, HiveMap*>                            WorldHiveMap;
    typedef stdext::hash_map<DWORD, AI_TACTICS_GROUP*>          TacticsGroupMap;

    // sub_54AC20 (the static constructor of the object 0xCE1EC0): the registration, the members,
    // no squad manager. Returns the object.
    CGameAI();
    // CGameAI::dtor (0x54AE40, deleting CGameAI::vf00 0x54AD30): Release, then the members;
    // 0xD6A96C becomes NULL last.
    virtual ~CGameAI();                                                         // 0

    // sub_54B1D0 (in esi; GameAI_Initialize): the AI tick, the tactics groups, the hives of the
    // game worlds, 10000 AI messages, the squad manager and its place directions, the tactics
    // blocks, the dungeon data and the custom states, the 30 s callback, the obstacle
    // directions and the start of every hive. FALSE on a failure.
    BOOL Initialize();
    // DB_Update_tactics (0x54B300, __stdcall; CGameAI::Update): the AI pass. The hives of every
    // world instance, the reserved tactics deleted, every tactics updated, the callbacks
    // ticked. Returns the new AI tick.
    DWORD Update();
    // sub_54AF40 (__stdcall): the hives and their maps deleted, the AI messages, the tactics
    // and the squad manager given back, the tactics groups deleted; 1.
    int Release();

    // sub_53DA50 (in eax): the tactics is deleted after the pass (its ID goes to the delete
    // list); FALSE (asserted and logged) when CGameAI has no tactics of the ID.
    BYTE ReserveDeleteTactics(DWORD dwTacticsID);
    // sub_53DAD0 (vector in eax; the callers take the singleton first): the angle between +X
    // and the reversed X / Z vector in steps of 10 degrees (0 .. 35; asserted outside 0 .. 35,
    // then clamped).
    int GetDirectionIndex(const Vector3* pvDir);

    // sub_54B710 (__stdcall): the hives of every game world (+118); 1.
    int BuildWorldHives();
    // sub_54B8D0 (__stdcall; world ID, map of the first instance, map of all pushed): every
    // _RefHive row of the world with HatchObjType 2 goes to both maps, with HatchObjType 1 to
    // the second one; hives without nests are deleted. 1.
    int CreateHives(WORD wWorldID, HiveMap* pFirstMap, HiveMap* pAllMap);
    // sub_54BB60 (__stdcall; world ID, map of the first instance, map of all pushed): the
    // spawn slots of the first instance of the world and of every instance of its list; 0
    // without the world or its first instance, else 1.
    int CreateHiveSlots(WORD wWorldID, HiveMap* pFirstMap, HiveMap* pAllMap);
    // sub_54BDE0 (__stdcall): the reference tactics with a dw04 (or the ID 3000) go to the
    // tactics group of their dw04. Returns 1.
    BYTE BuildTacticsGroups();
    // sub_54C000 (__stdcall): Start of every hive; 0 when one fails, else 1.
    BYTE StartHives();
    // sub_54C300 (__stdcall): the tactics groups deleted, the hash map emptied; 1.
    int ReleaseTacticsGroups();
    // sub_54C2A0 (in edi; key pushed): the tactics group of the key, NULL without one.
    AI_TACTICS_GROUP* FindTacticsGroup(DWORD dwKey);
    // sub_54C450 (in eax; world ID, hive ID, nest ID pushed): the nest of the hive of the
    // world, NULL without one.
    AI::CNest* FindNest(WORD wWorldID, DWORD dwHiveID, DWORD dwNestID);
    // sub_54C4F0 (in eax; world ID, nest ID pushed): the first hive of the world that knows the
    // nest answers; NULL without one (a NULL hive or map is asserted).
    AI::CNest* FindNestInWorld(WORD wWorldID, DWORD dwNestID);
    // sub_54C5B0 (in eax; world ID, hive ID pushed): the hive of the world, NULL without one.
    AI::CAIHive* FindHive(WORD wWorldID, DWORD dwHiveID);
    // sub_54C6E0 (__thiscall): the 30 s callback of the scheduler: every hive but those of
    // HatchObjType 2 runs its pass (AI::CAIHive::OnSchedule) in every instance but the first
    // one of its world (a world that does not exist is asserted).
    void OnSchedule();
    // sub_54C8C0 (in eax; instance, world ID pushed; CGameWorldLayer::vf04): the spawn slots of
    // the hives of the world in the new instance. 0 when CGameAI has no hives of the world,
    // else the answer of the slot builder (sub_54BBF0) when it is 1, else 0.
    int CreateInstanceHiveSlots(CGameWorldLayer* pInstance, WORD wWorldID);
    // sub_5EB310 (in edi; CGameWorld::SpawnObject; inline, its body sits in the GameWorld.obj
    // range): a tactics of the pool (+04), registered in m_mapTactics by its ID; NULL when the
    // pool is empty.
    AI::CTactics* AllocTactics()
    {
        AI::CTactics* pTactics = m_TacticsPool.Alloc();
        if (pTactics)
            m_mapTactics.insert(std::map<DWORD, AI::CTactics*>::value_type(pTactics->GetID(),
                                                                          pTactics));
        return pTactics;
    }

public:
    AI::CInstancePool<AI::CTactics>     m_TacticsPool;          // +04
    CScheduledCallbacker<CGameAI, float>      m_Scheduler;            // +28
    AI::CSquadManager*                  m_pSquadManager;        // +3C
    CChunkAllocatorST<CMsg>             m_MsgPool;              // +40 "AI::CMsg"
    AI::CRefClassFactory<AI::CAIMsg>    m_AIMsgFactory;         // +9C
    WorldHiveMap                        m_mapWorldHive;         // +118 by world ID
    std::map<DWORD, AI::CTactics*>      m_mapTactics;           // +124 by tactics ID
    std::vector<DWORD>                  m_vecDeleteTactics;     // +130
    TacticsGroupMap                     m_mapTacticsGroup;      // +140 by RefObjID
    DWORD                               m_dwLastUpdate;         // +168 the AI tick of the last pass

public:
    // Former free functions (R4b, CGameAI placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_54C0E0 (reference in eax, AI in ecx, 0 pushed; GameAI.cpp): the reference tactics of
    // the reference, NULL without one.
    void* FindForRef(const RefObjCommon* pRef, int nZero);  // 0x54C0E0
    // sub_54C640 (in eax): a message of the pool, reset.
    CMsg* AllocCmdMsg();                                    // 0x54C640
    // sub_54C660 (message in edi, CGameAI in esi): the message is reset and goes back to the pool
    // (a NULL message is reset, then asserted). Returns 0 (the original leaves the free queue's
    // eax); AI::CTactics::ReleaseCmdMsg (ICmdSrc slot 6) returns it further.
    LONG ReleaseCmdMsg(CMsg* pMsg);                         // 0x54C660
    DWORD GetWorld1Hives(CGameAI::HiveMap::iterator* pIt);  // 0x5640D0

public:
    // Former free functions (R4b2, CGameAI placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_54C6A0 (CGameAI in eax, type pushed): a message of the AI message factory (+9C) with the
    // type, reset (slot 3); NULL (asserted) when the factory is empty.
    AI::CAIMsg* AllocAIMsg(WORD wType);                     // rewrite helper
};

C_ASSERT(FIELD_OFFSET(CGameAI, m_TacticsPool) == 0x04);

C_ASSERT(FIELD_OFFSET(CGameAI, m_Scheduler) == 0x28);

C_ASSERT(FIELD_OFFSET(CGameAI, m_pSquadManager) == 0x3C);

C_ASSERT(FIELD_OFFSET(CGameAI, m_MsgPool) == 0x40);

C_ASSERT(FIELD_OFFSET(CGameAI, m_AIMsgFactory) == 0x9C);

C_ASSERT(FIELD_OFFSET(CGameAI, m_mapWorldHive) == 0x118);

C_ASSERT(FIELD_OFFSET(CGameAI, m_mapTactics) == 0x124);

C_ASSERT(FIELD_OFFSET(CGameAI, m_vecDeleteTactics) == 0x130);

C_ASSERT(FIELD_OFFSET(CGameAI, m_mapTacticsGroup) == 0x140);

C_ASSERT(sizeof(CGameAI) == 0x16C);

C_ASSERT(sizeof(AI::CInstancePool<AI::CTactics>) == 0x24);

C_ASSERT(sizeof(AI::CRefClassFactory<AI::CAIMsg>) == 0x7C);

// 0xCE1EC0: the CGameAI object (constructed by sub_54AC20, a static initializer).
extern CGameAI g_GameAI;

// sub_54AB10: the 36 obstacle directions g_avAIDirection (5 + 10 * n degrees). Returns the X
// of the last one (left in eax).
DWORD AI_InitDirections();

// Vector3::Angle (sub_545450) is shared math: EngineCommon/EngineMath.h.

// sub_55E3B0 (vector in eax; AISquad.cpp): the place slot 0 .. 7 of an X / Z offset (see
// GS-1050: 0, 1 only for the exactly reversed +X).
int AI_GetDirectionSlot(const Vector3* pvOffset);

// The 8-byte member pointer of CGameAI makes the entries 24 bytes, as in the original.
typedef CScheduledCallbacker<CGameAI, float> CGameAIScheduler;
C_ASSERT(sizeof(CGameAIScheduler::SCHEDULE) == 0x18);
