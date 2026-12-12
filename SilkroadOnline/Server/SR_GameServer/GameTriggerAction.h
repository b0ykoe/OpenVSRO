#pragma once
#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>
#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GameTriggerCommon.h"
#include "SR_GameServer/GameTriggerCondition_2.h"
#include "SR_GameServer/GameTriggerEvent_WORLD_ENTRANCE.h"

class CGameEventArg;

class CGameTrigger;

struct RefTrigger;

struct RefTriggerAction;

struct RefTriggerVariable;

// CGameTriggerAction (vftable 0xB07EB0, 6 slots; 0x70 bytes: the leaf actions keep their pool's
// in-use byte at +0x70).
class CGameTriggerAction : public CGameTriggerCommon
{
public:
    // CGameTriggerAction::ctor (0x67D800, __stdcall): the base, the string and the map, then
    // Clear (called directly).
    CGameTriggerAction();
    // CGameTriggerAction::dtor (0x67D880): Clear (directly), the map, the string, the base.
    virtual ~CGameTriggerAction();
    // CGameTriggerAction::vf01 (0x67D920): the base's Clear, the delay, the group name, the
    // trigger and the parameters (deleted) with the map nodes.
    virtual void Clear();                                                   // 1
    // Slot 3: the action runs for the event of the type (every leaf takes the two arguments;
    // CREATEOBJECT_TELEPORT 0x6838A0 reads the world / layer from the argument).
    virtual INT_PTR Execute(const DWORD* pdwType, CGameEventArg* pArg) = 0;     // 3
    // Slot 4: the release to the pool of the leaf class.
    virtual void Release() = 0;                                             // 4
    // CGameTriggerAction::vf05 (0x685A60): the common row (SetFromRef), the delay, the group
    // name, LoadParams, then the trigger. 1 on success; 0 for a NULL row or trigger.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // sub_685AE0 (group name in ecx, action pushed; slot 5): a copy (CGameTriggerParam) of every
    // _RefTriggerActionParam row of the group goes into the map by its ValueCodeName128. A NULL
    // row clears the map (asserted, FALSE). TRUE.
    BOOL LoadParams(const std::string& strGroup);

    // sub_6857D0 (trigger in edi, row in esi; CGameTrigger::LoadActions): the leaf action of
    // the row's _RefTriggerCommon (TID1 3; TID2 / TID3 pick the class) from its pool, set up by
    // slot 5. NULL for a NULL row and when slot 5 fails; NULL (asserted) for an unknown type. A
    // missing common row is not checked.
    static CGameTriggerAction* Create(const RefTriggerAction* pRef, CGameTrigger* pTrigger);

public:
    DWORD               m_dwDelay;          // +40 the row's Delay
    std::string         m_strParamGroup;    // +44 ParamGroupCodeName128
    CGameTrigger*       m_pTrigger;         // +60
    GameTriggerParamMap m_mapParam;         // +64
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction, m_strParamGroup) == 0x44);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction, m_mapParam) == 0x64);

C_ASSERT(sizeof(CGameTriggerAction) == 0x70);

// CGameTriggerActionComposite (vftable 0xB07ECC, 0x80 bytes; CGameTrigger +0xE0).
class CGameTriggerActionComposite : public CGameTriggerAction
{
public:
    // CGameTriggerActionComposite::ctor (0x67D9E0, __stdcall): the base, the vector empty,
    // then ClearActions.
    CGameTriggerActionComposite();
    // CGameTriggerActionComposite::dtor (0x67DA50): ReleaseActions, the vector, the base.
    virtual ~CGameTriggerActionComposite();                                 // 0
    // CGameTriggerActionComposite::vf03 (0x6859C0): every action runs (slot 3) with the
    // argument rewound (its read position 0). eax: the count of the actions (the loop's last
    // size test; 0 for an empty vector here, the binary leaves eax as it is).
    virtual INT_PTR Execute(const DWORD* pdwType, CGameEventArg* pArg);         // 3
    // CGameTriggerActionComposite::vf04 (0x685A20): ReleaseActions (the composite itself is
    // not pooled).
    virtual void Release();                                                 // 4

    // sub_685960 (composite in eax): every action goes back to its pool (slot 4), then the
    // vector is emptied (sub_685F20).
    void ReleaseActions();                                                  // 0x685960
    // sub_685940 (composite in eax; the ctor): ReleaseActions when the vector is not empty. 1.
    int ClearActions();                                                     // 0x685940

    // sub_685A30 (__stdcall composite, action; CGameTrigger::LoadActions): the action goes to
    // the vector. 1; 0 for a NULL action.
    int AddAction(CGameTriggerAction* pAction);                             // 0x685A30

public:
    std::vector<CGameTriggerAction*> m_vecAction;   // +70
};

C_ASSERT(sizeof(CGameTriggerActionComposite) == 0x80);

// One pooled leaf action: Create (pool object, in-use byte 1), Release (slot 4, the function
// right after Create: CGameTriggerAction_*::vf04, the pool release with the class name).
#define GAME_TRIGGER_ACTION_LEAF_BODY(Class)                                                \
    public:                                                                                 \
        static Class* Create();                                                             \
        virtual INT_PTR Execute(const DWORD* pdwType, CGameEventArg* pArg);                     \
        virtual void Release();                                                             \
        void ResetForPool() { Clear(); }                                                    \
                                                                                            \
    public:                                                                                 \
        BYTE m_bInUse;                                  /* +70 */                           \
        static CChunkAllocatorST<Class> s_Pool;

#define GAME_TRIGGER_ACTION_LEAF(Class)                                                     \
    class Class : public CGameTriggerAction                                                 \
    {                                                                                       \
        GAME_TRIGGER_ACTION_LEAF_BODY(Class)                                                \
    };                                                                                      \
    C_ASSERT(FIELD_OFFSET(Class, m_bInUse) == 0x70);

// 3-1-1 (Create 0x685410, vftable 0xB08208): spawns monsters around the players of the trigger's
// world / layer (CGameWorldMgr::SpawnMonstersAroundUsers).
class CGameTriggerAction_MONSTER_LOAD_MONSTER : public CGameTriggerAction
{
public:
    // CGameTriggerAction_MONSTER_LOAD_MONSTER::ctor (0x6827B0): the base, the strings, then
    // slot 1 (called directly).
    CGameTriggerAction_MONSTER_LOAD_MONSTER();
    // CGameTriggerAction_MONSTER_LOAD_MONSTER::dtor (0x682840; vector deleting 0x68BF20): slot 1
    // (directly), the strings, the base.
    virtual ~CGameTriggerAction_MONSTER_LOAD_MONSTER();
    // CGameTriggerAction_MONSTER_LOAD_MONSTER::vf01 (0x682DA0): the base's Clear, then the
    // members.
    virtual void Clear();                                                   // 1
    // Slot 5 (CGameTriggerAction_MONSTER_LOAD_MONSTER::vf05 0x682900, chunk 111): the base's
    // set-up, then NUM_INPUT_1, MONSTER_SELECT, FLOAT_INPUT (times 1000000, at most 1000000),
    // TARGET_PLAYER_INS_SELECT and NUM_INPUT_2.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3 (CGameTriggerAction_MONSTER_LOAD_MONSTER::vf03 0x682CB0, chunk 111): the world /
    // layer (1 / 1 before) and an ID from the argument; with a target mode of m_strTarget
    // (CGameWorldMgr::ToTargetMode, the manager asserted) and a draw (g_nRandHigh << 15 |
    // g_nRandLow) % 1000000 + 1 of at most m_dwChance: m_nCount monsters m_strMonster with the
    // flags m_byFlags around the targets in radius 300 (SpawnMonstersAroundUsers; 0 asserted).
    // eax: the mode (0), the draw's quotient when it fails, else the spawn's result. Slot 4:
    // CGameTriggerAction_MONSTER_LOAD_MONSTER::vf04 (0x685420), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_MONSTER_LOAD_MONSTER)

public:
    BYTE            m_byFlags;          // +71 NUM_INPUT_1 (the spawn flags)
    std::string     m_strMonster;       // +74 MONSTER_SELECT (the code name)
    DWORD           m_dwChance;         // +90 FLOAT_INPUT * 1000000 (of 1000000)
    std::string     m_strTarget;        // +94 TARGET_PLAYER_INS_SELECT
    int             m_nCount;           // +B0 NUM_INPUT_2 (the monster count)
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_MONSTER_LOAD_MONSTER, m_byFlags) == 0x71);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_MONSTER_LOAD_MONSTER, m_strMonster) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_MONSTER_LOAD_MONSTER, m_strTarget) == 0x94);

C_ASSERT(sizeof(CGameTriggerAction_MONSTER_LOAD_MONSTER) == 0xB4);

// 3-1-2 (Create 0x685460, vftable 0xB08224, 0x78 bytes): a nest of the trigger's world / layer
// becomes active: its spawn state in the layer's hive slot gets bNoRespawnType 1.
class CGameTriggerAction_MONSTER_ACTIVE_NEST : public CGameTriggerAction
{
public:
    // CGameTriggerAction_MONSTER_ACTIVE_NEST::ctor (0x682DE0): the base, the base's Clear
    // (called directly), m_dwNestID 0.
    CGameTriggerAction_MONSTER_ACTIVE_NEST();
    // sub_682E50 (vector deleting slot 0 0x68BF80): the same reset, then the base.
    virtual ~CGameTriggerAction_MONSTER_ACTIVE_NEST();
    // CGameTriggerAction_MONSTER_ACTIVE_NEST::vf01 (0x683090): the base's Clear, m_dwNestID 0.
    virtual void Clear();                                                   // 1
    // CGameTriggerAction_MONSTER_ACTIVE_NEST::vf05 (0x682EC0, chunk 111): the base's set-up,
    // then NEST_MONSTER_SELECT (missing: asserted, 0) as the nest ID.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_MONSTER_ACTIVE_NEST::vf03 (0x682FB0): the argument's world /
    // layer DWORD (and a DWORD not used); the nest m_dwNestID of the world (CGameAI::
    // FindNestInWorld), its hive (FindHive with the nest row's HiveID), the world's layer: the
    // nest's spawn state (AI_HIVE_SLOT of the hive's index, AI_NEST_SLOT of the nest's index)
    // gets bNoRespawnType 1. Nothing when one of them is missing. Slot 4:
    // CGameTriggerAction_MONSTER_ACTIVE_NEST::vf04 (0x685470), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_MONSTER_ACTIVE_NEST)

public:
    DWORD           m_dwNestID;         // +74 (set by slot 5)
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_MONSTER_ACTIVE_NEST, m_dwNestID) == 0x74);

C_ASSERT(sizeof(CGameTriggerAction_MONSTER_ACTIVE_NEST) == 0x78);

// The actions whose destructors are in chunk 4: the vftable, CGameTriggerAction::Clear (not
// the class's own slot 1), then the base destructor.
class CGameTriggerAction_CREATEOBJECT_STRUCT : public CGameTriggerAction   // 3-2-1 0x6854B0
{
public:
    // CGameTriggerAction_CREATEOBJECT_STRUCT::ctor (0x6830B0): the base, then
    // CGameTriggerAction::Clear (called directly).
    CGameTriggerAction_CREATEOBJECT_STRUCT();
    // sub_683110 (from its vector deleting destructor and sub_689F60)
    virtual ~CGameTriggerAction_CREATEOBJECT_STRUCT();
    // Slot 1: CGameTriggerAction::vf01_wrap (0x683170), only CGameTriggerAction::Clear.
    virtual void Clear();                                                   // 1

    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_CREATEOBJECT_STRUCT)
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_CREATEOBJECT_STRUCT, m_bInUse) == 0x70);

// 3-2-2 (Create 0x685500, vftable 0xB0825C, 0xB0 bytes): a teleport object of the code name at
// the place +0x90, leading to the place +0xA0 of the world / layer the event argument carries.
class CGameTriggerAction_CREATEOBJECT_TELEPORT : public CGameTriggerAction
{
public:
    // CGameTriggerAction_CREATEOBJECT_TELEPORT::ctor (0x683180): the base, the string, then
    // slot 1 (called directly).
    CGameTriggerAction_CREATEOBJECT_TELEPORT();
    // CGameTriggerAction_CREATEOBJECT_TELEPORT::dtor (0x683200; vector deleting 0x68C040):
    // slot 1 (directly), the string, the base.
    virtual ~CGameTriggerAction_CREATEOBJECT_TELEPORT();
    // CGameTriggerAction_CREATEOBJECT_TELEPORT::vf01 (0x683A40): the base's Clear, then the
    // members (the string cleared). eax 0.
    virtual void Clear();                                                   // 1
    // Slot 5 (CGameTriggerAction_CREATEOBJECT_TELEPORT::vf05 0x683290, chunk 111): the
    // base's set-up, then the code name, the place and the destination.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_CREATEOBJECT_TELEPORT::vf03 (0x6838A0). Slot 4:
    // CGameTriggerAction_CREATEOBJECT_TELEPORT::vf04 (0x685510), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_CREATEOBJECT_TELEPORT)

public:
    std::string     m_strCodeName;      // +74 the teleport object
    WORD            m_wRegionID;        // +90 the place of the object
    float           m_fX;               // +94
    float           m_fY;               // +98
    float           m_fZ;               // +9C
    WORD            m_wDestRegionID;    // +A0 the destination
    float           m_fDestX;           // +A4
    float           m_fDestY;           // +A8
    float           m_fDestZ;           // +AC
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_CREATEOBJECT_TELEPORT, m_strCodeName) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_CREATEOBJECT_TELEPORT, m_wRegionID) == 0x90);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_CREATEOBJECT_TELEPORT, m_wDestRegionID) == 0xA0);

C_ASSERT(sizeof(CGameTriggerAction_CREATEOBJECT_TELEPORT) == 0xB0);
// 3-3-1 (Create 0x685550, 0x94 bytes): switches the event zone of the parameter
// EVENT_ZONE_SELECT in the event's world / layer on or off (ON_OFF_SWITCH "ON" / "OFF").
class CGameTriggerAction_SWITCH_EVENTZONE : public CGameTriggerAction
{
public:
    // CGameTriggerAction_SWITCH_EVENTZONE::ctor (0x683A90): the base, the string, then slot 1
    // (called directly).
    CGameTriggerAction_SWITCH_EVENTZONE();
    // CGameTriggerAction_SWITCH_EVENTZONE::dtor (0x683B20): slot 1 (directly), the string, the
    // base.
    virtual ~CGameTriggerAction_SWITCH_EVENTZONE();
    // sub_683EA0 (also slot 1 of CGameTriggerAction_SWITCH_TRIGGER, folded): the base's Clear,
    // no zone, the switch text cleared.
    virtual void Clear();                                                   // 1
    // CGameTriggerAction_SWITCH_EVENTZONE::vf05 (0x683BC0): the base's set-up, then the
    // parameters EVENT_ZONE_SELECT (the zone by its name, CReferenceData::FindEventZoneByName)
    // and ON_OFF_SWITCH (the text); both looked up with the map's operator[]. 0 when one is
    // missing or not found.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_SWITCH_EVENTZONE::vf03 (0x683D90). Slot 4:
    // CGameTriggerAction_SWITCH_EVENTZONE::vf04 (0x685560), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_SWITCH_EVENTZONE)

public:
    const BYTE*     m_pZoneRef;         // +74 the event zone reference (+0 the zone ID)
    std::string     m_strSwitch;        // +78 "ON" / "OFF"
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_SWITCH_EVENTZONE, m_pZoneRef) == 0x74);

C_ASSERT(sizeof(CGameTriggerAction_SWITCH_EVENTZONE) == 0x94);

// 3-3-2 (Create 0x6855A0, 0x94 bytes): switches a trigger of the event's world / layer on or
// off (m_dwIsActive of the trigger m_dwTriggerID; "ON" / "OFF").
class CGameTriggerAction_SWITCH_TRIGGER : public CGameTriggerAction
{
public:
    // CGameTriggerAction_SWITCH_TRIGGER::ctor (0x683EC0): the base, the string, then slot 1
    // (inlined).
    CGameTriggerAction_SWITCH_TRIGGER();
    // CGameTriggerAction_SWITCH_TRIGGER::dtor (0x683F50): slot 1 (inlined), the string, the
    // base.
    virtual ~CGameTriggerAction_SWITCH_TRIGGER();
    // Slot 1: sub_683EA0 (folded with CGameTriggerAction_SWITCH_EVENTZONE::Clear): the base's
    // Clear, no trigger, the switch text cleared.
    virtual void Clear();                                                   // 1
    // CGameTriggerAction_SWITCH_TRIGGER::vf05 (0x683FF0, chunk 111): the base's set-up, then
    // TRIGGER_SELECT (the ID) and ON_OFF_SWITCH (the text); 0 when one is missing or wrong.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_SWITCH_TRIGGER::vf03 (0x684160): the world / layer and one
    // more DWORD (not used) from the argument; the trigger m_dwTriggerID of that layer
    // (CGameWorldMgr::FindTrigger; asserted without one) gets m_dwIsActive 1 for "ON", 0 for
    // "OFF" (CompareStringA locale 0x400, flags 0); another text asserts. eax: 0, or the
    // assert's result. Slot 4: CGameTriggerAction_SWITCH_TRIGGER::vf04 (0x6855B0), the pool
    // release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_SWITCH_TRIGGER)

public:
    DWORD           m_dwTriggerID;      // +74 (set by slot 5)
    std::string     m_strSwitch;        // +78 "ON" / "OFF"
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_SWITCH_TRIGGER, m_dwTriggerID) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_SWITCH_TRIGGER, m_strSwitch) == 0x78);

C_ASSERT(sizeof(CGameTriggerAction_SWITCH_TRIGGER) == 0x94);

class CGameTriggerAction_SWITCH_TELEPORT : public CGameTriggerAction       // 3-3-3 0x6855F0
{
public:
    // CGameTriggerAction_SWITCH_TELEPORT::ctor (0x684270): the base, then
    // CGameTriggerAction::Clear (called directly).
    CGameTriggerAction_SWITCH_TELEPORT();
    // sub_6842D0 (vector deleting 0x68C160; sub_68AC10)
    virtual ~CGameTriggerAction_SWITCH_TELEPORT();
    // Slot 1: CGameTriggerAction::vf01_wrap (0x683170, folded with CREATEOBJECT_STRUCT's), only
    // CGameTriggerAction::Clear. Slot 4: 0x685600 (the pool release, chunk 87).
    virtual void Clear();                                                   // 1

    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_SWITCH_TELEPORT)
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_SWITCH_TELEPORT, m_bInUse) == 0x70);

// 3-4-1 / 3-4-2 (Create 0x685640 / 0x685690; vftables 0xB082CC / 0xB082E8, 0xAC bytes): the text
// STRING_INPUT goes to the players of the event's world / layer picked by
// TARGET_PLAYER_INS_SELECT (CGameWorldMgr::SendNoticeToUsers type 1 notify window / 2 system
// window). Chunk 76.
#define GAME_TRIGGER_ACTION_MESSAGE_WINDOW(Class)                                           \
    class Class : public CGameTriggerAction                                                 \
    {                                                                                       \
    public:                                                                                 \
        /* ctor (0x684330 / 0x6846B0): the base, the strings, then slot 1 (directly). */    \
        Class();                                                                            \
        /* dtor (0x6843C0 / 0x684740): slot 1 (directly), the strings, the base. */         \
        virtual ~Class();                                                                   \
        /* Slot 1: sub_684680 (folded for both classes): the base's Clear, the texts */     \
        /* cleared. */                                                                      \
        virtual void Clear();                                                   /* 1 */     \
        /* Slot 5 (vf05 0x684480 / 0x684800): the base's set-up, then the parameters */     \
        /* STRING_INPUT and TARGET_PLAYER_INS_SELECT (map operator[]); 0 when one is */     \
        /* missing or no STRING. */                                                         \
        virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); /* 5 */     \
                                                                                            \
        /* Slot 3 (vf03 0x6845F0 / 0x684970): the world / layer (1, 1 before) and a */      \
        /* DWORD of the argument; the target mode of m_strTarget (ToTargetMode, the */      \
        /* manager asserted), then SendNoticeToUsers with the DWORD and the text. eax: */   \
        /* 0 for mode 0, else the send's. Slot 4 (vf04 0x685650 / 0x6856A0): the pool */    \
        /* release. */                                                                      \
        GAME_TRIGGER_ACTION_LEAF_BODY(Class)                                                \
                                                                                            \
    public:                                                                                 \
        std::string     m_strText;          /* +74 STRING_INPUT */                          \
        std::string     m_strTarget;        /* +90 TARGET_PLAYER_INS_SELECT */              \
    };                                                                                      \
    C_ASSERT(FIELD_OFFSET(Class, m_bInUse) == 0x70);                                        \
    C_ASSERT(FIELD_OFFSET(Class, m_strText) == 0x74);                                       \
    C_ASSERT(FIELD_OFFSET(Class, m_strTarget) == 0x90);                                     \
    C_ASSERT(sizeof(Class) == 0xAC);

GAME_TRIGGER_ACTION_MESSAGE_WINDOW(CGameTriggerAction_MESSAGE_NOTIFY_WINDOW)
GAME_TRIGGER_ACTION_MESSAGE_WINDOW(CGameTriggerAction_MESSAGE_SYSTEM_WINDOW)

// 3-5-1 (Create 0x6856E0, 0x94 bytes): the trigger variable of VARIABLE_SELECT takes the value
// NUM_INPUT.
class CGameTriggerAction_VARIABLE_VALUE : public CGameTriggerAction
{
public:
    // CGameTriggerAction_VARIABLE_VALUE::ctor (0x684A00) / dtor (0x684A90): the members are
    // cleared the way slot 1 does, the dtor then destroys the name and the base.
    CGameTriggerAction_VARIABLE_VALUE();
    virtual ~CGameTriggerAction_VARIABLE_VALUE();
    // Slot 1 (sub_6853F0, shared with VARIABLE_ADDITION / VARIABLE_SUBTRACTION).
    virtual void Clear();                                                   // 1
    // CGameTriggerAction_VARIABLE_VALUE::vf05 (0x684B30, chunk 111): the base's set-up, then
    // VARIABLE_SELECT and NUM_INPUT (a missing one or a non-STRING name asserted, 0).
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_VARIABLE_VALUE::vf03 (0x684CA0): two DWORDs from the argument
    // (not used); the _RefTriggerVariable row of the trigger's reference ID and m_strVariable
    // (the reference data asserted); the variable of its CodeName128 and Type in the trigger's
    // world / layer (CGameWorldMgr::FindTriggerVariable; the manager asserted) gets m_nValue.
    // eax: the variable, or NULL. Slot 4: CGameTriggerAction_VARIABLE_VALUE::vf04 (0x6856F0),
    // the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_VARIABLE_VALUE)

public:
    std::string     m_strVariable;      // +74 the variable's code name
    int             m_nValue;           // +90
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_VALUE, m_strVariable) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_VALUE, m_nValue) == 0x90);

C_ASSERT(sizeof(CGameTriggerAction_VARIABLE_VALUE) == 0x94);

// CGameTriggerAction_VARIABLE_ADDITION (3-5-2, Create 0x685730; vftable 0xB08320, 0x94 bytes):
// the trigger variable of VARIABLE_SELECT gains NUM_INPUT. Chunk 76 (was a leaf macro).
class CGameTriggerAction_VARIABLE_ADDITION : public CGameTriggerAction
{
public:
    // CGameTriggerAction_VARIABLE_ADDITION::ctor (0x684D50): the members are cleared the way
    // slot 1 does (CGameTriggerAction::Clear, the name, the value).
    CGameTriggerAction_VARIABLE_ADDITION();
    // CGameTriggerAction_VARIABLE_ADDITION::dtor (0x684DE0): the same clearing, then the name
    // and the base.
    virtual ~CGameTriggerAction_VARIABLE_ADDITION();
    // Slot 1 (sub_6853F0, shared with VARIABLE_VALUE / VARIABLE_SUBTRACTION).
    virtual void Clear();                                                   // 1
    // CGameTriggerAction_VARIABLE_ADDITION::vf05 (0x684E80, chunk 111): as VARIABLE_VALUE.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_VARIABLE_ADDITION::vf03 (0x684FF0): as VARIABLE_VALUE, but the
    // variable's m_nValue gains m_nValue. eax: the variable, or NULL. Slot 4:
    // CGameTriggerAction_VARIABLE_ADDITION::vf04 (0x685740), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_VARIABLE_ADDITION)

public:
    std::string     m_strVariable;      // +74 the variable's code name
    int             m_nValue;           // +90
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_ADDITION, m_bInUse) == 0x70);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_ADDITION, m_strVariable) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_ADDITION, m_nValue) == 0x90);

C_ASSERT(sizeof(CGameTriggerAction_VARIABLE_ADDITION) == 0x94);

// CGameTriggerAction_VARIABLE_SUBTRACTION (3-5-3, Create 0x685780; vftable 0xB0833C, 0x94
// bytes): the trigger variable of VARIABLE_SELECT loses NUM_INPUT.
class CGameTriggerAction_VARIABLE_SUBTRACTION : public CGameTriggerAction
{
public:
    // CGameTriggerAction_VARIABLE_SUBTRACTION::ctor (0x6850A0): the members are cleared the way
    // slot 1 does (CGameTriggerAction::Clear, the name, the value).
    CGameTriggerAction_VARIABLE_SUBTRACTION();
    // CGameTriggerAction_VARIABLE_SUBTRACTION::dtor (0x685130; vector deleting 0x68C340): the
    // same clearing, then the name and the base.
    virtual ~CGameTriggerAction_VARIABLE_SUBTRACTION();
    // Slot 1 (sub_6853F0, shared with VARIABLE_VALUE / VARIABLE_ADDITION; chunk 75).
    virtual void Clear();                                                   // 1
    // Slot 5 (CGameTriggerAction_VARIABLE_SUBTRACTION::vf05 0x6851D0, chunk 111): the base's
    // set-up, then the parameters VARIABLE_SELECT and NUM_INPUT.
    virtual int Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger); // 5

    // Slot 3: CGameTriggerAction_VARIABLE_SUBTRACTION::vf03 (0x685340, chunk 111). Slot 4:
    // CGameTriggerAction_VARIABLE_SUBTRACTION::vf04 (0x685790), the pool release.
    GAME_TRIGGER_ACTION_LEAF_BODY(CGameTriggerAction_VARIABLE_SUBTRACTION)

public:
    std::string     m_strVariable;      // +74 the variable's code name
    int             m_nValue;           // +90
};

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_SUBTRACTION, m_bInUse) == 0x70);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_SUBTRACTION, m_strVariable) == 0x74);

C_ASSERT(FIELD_OFFSET(CGameTriggerAction_VARIABLE_SUBTRACTION, m_nValue) == 0x90);

C_ASSERT(sizeof(CGameTriggerAction_VARIABLE_SUBTRACTION) == 0x94);

// ---------------------------------------------------------------------------------------------
// CGameTriggerVariable (vftable 0xB07E40, 2 slots, 0x64 bytes; pooled: sub_67DE30 is the pool
// helper PoolObject_Alloc): one _RefTriggerVariable row of a trigger, a layer or a game world.

class CGameTriggerVariable
{
public:
    // sub_67DAF0 (__thiscall; the pool's object constructor, chunk 111): the vftable, the
    // three strings, then Reset. The in-use byte is not set.
    CGameTriggerVariable();
    // CGameTriggerVariable::dtor (0x67DB70; vector deleting 0x6806D0): Reset, then the
    // strings.
    virtual ~CGameTriggerVariable();                                        // 0
    // CGameTriggerVariable::vf01 (0x67DE40): the release to the pool (in-use byte 0, Reset,
    // sub_67F5D0 the pool's Free); "why do you about to delete already deleted !!!
    // [CGameTriggerVariable]" and an assert when it was not in use.
    virtual void Release();                                                 // 1

    // sub_67DC30 (variable in esi): the bound trigger, the code name, the type, the value and
    // the comment are cleared.
    void Reset();                                                           // 0x67DC30
    void ResetForPool() { Reset(); }

    // sub_67DEB0 (row in eax, variable in edi): the row's BindTriggerID, CodeName128, Type,
    // Value and Comment129. 1; 0 (the NULL row) without a row.
    int Init(const RefTriggerVariable* pRef);                               // 0x67DEB0
    // NoOp_12 (0x67DF00, map in eax; CGameWorldLayer::vf04, sub_5EB1B0, sub_67E600):
    // ReleaseAll when the map is not empty. 1.
    static int ClearMap(GameTriggerVariableMap* pMap);                      // 0x67DF00
    // sub_67DF20 (map in eax; CGameWorldLayer::vf05, sub_5EB210, sub_67E670): every variable
    // (a NULL entry is skipped) goes back to the pool (slot 1), then the map is emptied. eax:
    // the map head.
    static void ReleaseAll(GameTriggerVariableMap* pMap);                   // 0x67DF20
    // sub_67DFB0 (__thiscall: the owner ID in ecx; CGameWorld::vf01, CGameWorldLayer::vf04,
    // CGameTrigger::Load): the variables of the scope "Gameworld" / "Layer" (the triggers of
    // the categories bound to the world ID) or "Trigger" (the trigger ID itself) whose Type is
    // the scope (CompareStringA, system locale, case-sensitive) go into the map by CodeName128.
    // 1; another scope is asserted and 0.
    static int LoadVariables(DWORD dwOwnerID, GameTriggerVariableMap* pMap, LPCSTR pszScope);
    // sub_67E4C0 (map in eax, name in edi; CGameWorld::FindTriggerVariable,
    // CGameWorldLayer::FindTriggerVariable, CGameTrigger::FindVariable): the variable of the
    // name, NULL without one.
    static CGameTriggerVariable* Find(GameTriggerVariableMap* pMap, const std::string& strName);

private:
    // The variables of one trigger whose Type is the scope go into the map (LoadVariables'
    // inner loop; a variable whose Init fails is skipped).
    static void LoadOfTrigger(int nTriggerID, GameTriggerVariableMap* pMap, LPCSTR pszScope);

public:
    BYTE            m_bInUse;       // +04
    int             m_nBindTriggerID; // +08
    std::string     m_strCodeName;  // +0C
    std::string     m_strType;      // +28
    int             m_nValue;       // +44
    std::string     m_strComment;   // +48

    static CChunkAllocatorST<CGameTriggerVariable> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CGameTriggerVariable, m_strCodeName) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGameTriggerVariable, m_nValue) == 0x44);

C_ASSERT(sizeof(CGameTriggerVariable) == 0x64);

// ---------------------------------------------------------------------------------------------
// CGameTrigger (vftable 0xB07E1C, 1 slot; 0x198 bytes, operator new in sub_67EBD0; ctor
// sub_67DC60 with the _RefTrigger row and the world ID): one trigger of a game world layer with
// its events, conditions, actions and variables.

class CGameTrigger
{
public:
    // sub_67DC60 (__stdcall this, row, world / layer; chunk 96): the members (the variable map
    // by sub_5EB1B0: the map, then CGameTriggerVariable::ClearMap; the world / layer WORDs 1 /
    // 1), Reset, then Init with the row.
    CGameTrigger(const RefTrigger* pRef, DWORD dwWorldLayer);
    // CGameTrigger::dtor (0x67DD40, chunk 111; scalar deleting 0x67DE10): Clear, then the
    // members (the variable map by sub_5EB210: ReleaseAll, then the map).
    virtual ~CGameTrigger();                                                // 0

    // sub_67E670 (trigger in esi; the destructor, ReleaseTriggers, chunk 111): no event map;
    // the events, conditions and actions released (ReleaseEvents / ReleaseConditions /
    // ReleaseActions), the variables back to their pool (ReleaseAll); ID 0, IsActive 1,
    // IsRepeat 0. Unlike Reset nothing is checked.
    void Clear();                                                           // 0x67E670
    // sub_67EB20 (map in eax; CGameWorldLayer::vf05, NoOp_13, the trigger map's destructor
    // sub_5F2590, chunk 111): every trigger of the map is cleared and deleted (the binary only
    // runs Clear and leaks the trigger), then the map is emptied.
    static void ReleaseTriggers(std::map<DWORD, CGameTrigger*>* pMap);      // 0x67EB20
    // NoOp_13 (0x67EB00, map in eax; CGameWorldLayer::vf04, sub_5F2530, chunk 111):
    // ReleaseTriggers when the map is not empty. 1.
    static int ClearTriggerMap(std::map<DWORD, CGameTrigger*>* pMap);       // 0x67EB00


    // sub_67E600 (trigger in esi; the ctor): no event map; the events, conditions, actions and
    // variables emptied; then ID 0, IsActive 1, IsRepeat 0. 1; 0 (asserted, the three DWORDs
    // kept) when one of the clears does not return 1.
    int Reset();                                                            // 0x67E600
    // sub_67EBD0 (__stdcall map, world / layer, event map; CGameWorldLayer::vf04): the triggers
    // of the categories bound to the world (the WORD of dwWorldLayer; _RefGameWorldBindTrigger
    // Category, then _RefTriggerCategoryBindTrigger): each a new CGameTrigger of its _RefTrigger
    // row that is loaded (Load with the event map) and joins the map by its ID (a duplicate ID
    // is not inserted and stays allocated). 1; 0 without an event map, for a missing / NULL
    // row (asserted), when new fails or when Load fails (that trigger deleted).
    static int LoadTriggers(std::map<DWORD, CGameTrigger*>* pMap, DWORD dwWorldLayer,
                            GameTriggerEventMap* pEventMap);                // 0x67EBD0

    // sub_67EAA0 (row in eax, trigger in ecx; the ctor): ID, IsActive, IsRepeat, the world /
    // layer DWORD and CodeName128 of the row. 1; 0 (asserted) without a row.
    int Init(const RefTrigger* pRef, DWORD_PTR dwWorldLayer);                   // 0x67EAA0
    // sub_67E6D0 (trigger in eax, event map pushed; sub_67EBD0): LoadEvents, LoadConditions,
    // LoadActions and the variables of scope "Trigger". 1; 0 (asserted) on any failure or
    // without a trigger ID.
    int Load(GameTriggerEventMap* pEventMap);                               // 0x67E6D0
    // sub_67E740 (trigger in eax, map pushed): the events bound to the trigger
    // (_RefTriggerBindEvent) into the composite and the layer's event map; then m_pEventMap.
    // 1; 0 (asserted for a NULL map or a failed add) on failure.
    int LoadEvents(GameTriggerEventMap* pEventMap);                         // 0x67E740
    // sub_67E860 / sub_67E940 (trigger in eax / ebx): the bound conditions / actions into their
    // composites. 1; 0 on a NULL bind row or a failed create / add.
    int LoadConditions();                                                   // 0x67E860
    int LoadActions();                                                      // 0x67E940
    // sub_67E510 (map in eax; CGameWorldLayer::vf04, sub_5F2420): empties the map when it is
    // not empty (the events belong to their triggers). 1.
    static int ClearEventMap(GameTriggerEventMap* pMap);                    // 0x67E510
    // sub_67E570 (map in edx, type in ebx, argument in esi; sub_5F3210): every event of the
    // type gets slot 3 with the type and the argument (rewound: m_dwPos 0); a NULL entry is
    // asserted.
    static void FireEvents(GameTriggerEventMap* pMap, const DWORD* pdwType, CGameEventArg* pArg);
    // sub_67EA20 (type in ebx, trigger in esi, argument in edi; the leaf events' slot 3
    // 0x6999F0): an active trigger whose conditions pass runs its actions; a trigger that does
    // not repeat becomes inactive then.
    void OnEvent(const DWORD* pdwType, CGameEventArg* pArg);                // 0x67EA20
    // sub_67EA60 (__fastcall trigger, argument; type pushed): the condition composite (slot 3)
    // returns 2.
    BOOL TestConditions(CGameEventArg* pArg, const DWORD* pdwType);         // 0x67EA60
    // sub_67EA80 (__fastcall trigger, argument; type pushed): the action composite (slot 3);
    // its result.
    INT_PTR RunActions(CGameEventArg* pArg, const DWORD* pdwType);              // 0x67EA80
    // sub_67EAF0 (trigger in eax, name in edi; CGameWorldLayer::FindTriggerVariable): the
    // variable of scope "Trigger" of the name, NULL without one.
    CGameTriggerVariable* FindVariable(const std::string& strName);         // 0x67EAF0
    // sub_67EED0 (__stdcall map, name; sub_5F34D0 with the layer's m_mapTrigger): the first
    // trigger (skipping NULL entries) whose m_strCodeName equals the name (CompareStringA
    // 0x400, flags 0), NULL without one.
    static CGameTrigger* FindByCodeName(std::map<DWORD, CGameTrigger*>* pMap,
                                        const std::string* pName);          // 0x67EED0

public:
    GameTriggerEventMap*            m_pEventMap;        // +004 the layer's event map
    CGameTriggerEventComposite      m_Events;           // +008
    CGameTriggerConditionComposite  m_Conditions;       // +05C
    CGameTriggerActionComposite     m_Actions;          // +0E0
    GameTriggerVariableMap          m_mapVariable;      // +160 scope "Trigger"
    DWORD                           m_dwWorldLayer;     // +16C WORDs 1 / 1 from the ctor
    int                             m_nRefTriggerID;    // +170 the _RefTrigger ID
    DWORD                           m_dwIsActive;       // +174
    DWORD                           m_dwIsRepeat;       // +178
    std::string                     m_strCodeName;      // +17C
};

C_ASSERT(FIELD_OFFSET(CGameTrigger, m_Events) == 0x08);

C_ASSERT(FIELD_OFFSET(CGameTrigger, m_Conditions) == 0x5C);

C_ASSERT(FIELD_OFFSET(CGameTrigger, m_Actions) == 0xE0);

C_ASSERT(FIELD_OFFSET(CGameTrigger, m_mapVariable) == 0x160);

C_ASSERT(FIELD_OFFSET(CGameTrigger, m_nRefTriggerID) == 0x170);

C_ASSERT(sizeof(CGameTrigger) == 0x198);

// CGameTriggerParam: GameTriggerCommon.h.
