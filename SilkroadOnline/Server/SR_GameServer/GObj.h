#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "BSLib/thread/ServiceObject.h"
#include "ServerCommon/GameWorldCommon.h"
#include "BSLib/StdextHash.h"
#include "EngineCommon/EngineMath.h"             // Vector3, ObjAngle
#include "NavMesh_new/RegionID.h"                // NavPlace (GOBJ_PLACE)
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/GameWorldContextEX.h"
#include "SR_GameServer/EventHandlers.h"         // CEventHandlers (CGObj +0x40)
#include "SR_GameServer/GObjEventHandler.h"      // CGObjEventHandler (inline owner setter)
#include "BSLib/SingletonT.h"

class CReferenceData;

class CRegion;

class CGObj;

class CMsg;

// The gates and teleports the game builds for its instance worlds (Chin's tomb, the temple):
// the description of a spawned structure and the reference parameters of its gates.

class CGObj;

// A point of a spawn description (0x1C bytes). In a gate (GAME_GATE) dw00 is the world /
// instance DWORD of the gate; in the point list of a description dw00 is the kind (2: a
// teleport target) and dw08 the world / instance of the target.
struct GAME_POINT
{
    DWORD   dw00;           // +00
    DWORD_PTR   dw04;           // +04
    DWORD_PTR   dw08;       // +08
    WORD    wRegionID;      // +0C
    WORD    w0E;            // +0E
    float   x;              // +10
    float   y;              // +14
    float   z;              // +18

    // sub_4864B0: valid by its kind: kind 0 (the return point of the object), 1 with a record
    // (+4), 2 with a region; any other kind is not.
    BOOL IsValid() const;                                                   // 0x4864B0
    // sub_4864E0: the target of the point: kind 0 the teleport point of the object
    // (CGObjChar::GetReturnPointA, its result not tested), 1 the point record (+4,
    // AJ_POINT_RECORD::Get48), 2 the point itself. For the kinds 0 and 1 pwWorld gets the world
    // and the instance 1; any other kind asserts (0).
    BOOL GetTarget(Vector3* pPos, WORD* pwRegionID, WORD* pwWorld, CGObj* pObj) const; // 0x4864E0
    // sub_411290 (CWicket::vf10 and, inlined, the point arrays on the stack of the handlers):
    // kind -1, the rest 0 (the WORDs 1, 1 written at +8 are overwritten by the DWORD 0; w0E is
    // left as it is).
    void InitTarget();                                                      // 0x411290
    // sub_41AF60 / sub_41B0C0 (target in eax, world reference in edx, gate in ecx; Game.cpp):
    // the ENTER_ / LEAVE_ gate parameters of the world reference (+0x34): the region and the
    // position of this gate and of its target. FALSE without the reference or at the first
    // missing parameter.
    BOOL ReadEnterGate(GAME_POINT* pTarget, const BYTE* pWorldRef);
    BOOL ReadLeaveGate(GAME_POINT* pTarget, const BYTE* pWorldRef);
};

C_ASSERT(sizeof(GAME_POINT) == 0x1C);

// sub_411290
inline void GAME_POINT::InitTarget()
{
    dw00 = 0xFFFFFFFF;
    dw04 = 0;
    dw08 = 0;
    wRegionID = 0;
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
}

class CMsg;

struct GOBJ_SPAWN_INFO;

// The callback of a spawn condition (+0x18): the name of the description and the object.
typedef bool (__cdecl *GOBJ_SPAWN_CHECK_FN)(const char* pszName, CGObj* pObj);

// The kinds of a spawn condition (+4): who may use the spawned structure.
enum
{
    GOBJ_SPAWN_IN_SET       = 0,    // the ID (slot 224) of the object is in the set
    GOBJ_SPAWN_NOT_IN_SET   = 1,    // it is not in the set (an empty set: everybody)
    GOBJ_SPAWN_TRADER       = 2,    // the trijob type (+0x1FB4) of a player is 1
    GOBJ_SPAWN_HUNTER       = 3,    // 2
    GOBJ_SPAWN_THIEF        = 4,    // 3
    GOBJ_SPAWN_TRADER_THIEF = 5,    // 1 or 3
    GOBJ_SPAWN_ID           = 6,    // the ID (slot 224) is dwValue
    GOBJ_SPAWN_PARTY        = 7,    // the party ID (sub_4EA280) is dwValue
    GOBJ_SPAWN_GUILD        = 8     // the guild ID (sub_4EA580) is dwValue
};

// The condition of a spawn description (+0x2C, 0x1C bytes; copied by sub_419000, assigned by
// sub_486950, the implicit operators; the set by sub_419070 / sub_41B830).
struct GOBJ_SPAWN_X
{
    // sub_4112E0 (__stdcall): the owner, kind -1, no callback, the set cleared, value 0.
    explicit GOBJ_SPAWN_X(GOBJ_SPAWN_INFO* pOwnerInfo);
    // sub_4113F0 (__stdcall): the set.
    ~GOBJ_SPAWN_X() {}

    // sub_486580 (condition in eax): a callback or a kind up to 8; otherwise asserted, FALSE.
    BOOL IsValid() const;
    // sub_4865A0 (object in eax, condition in ecx): the object may use the structure.
    BOOL Check(CGObj* pObj) const;
    // sub_486770 (object in eax, condition in esi; CWicket::vf10): the value of the kinds 2 .. 8
    // taken from the object (-1 for the trijob kinds); TRUE when it is not 0. Without an object
    // it is asserted (FALSE). The other kinds keep the value.
    BOOL SetValueFrom(CGObj* pObj);
    // sub_486800 (condition in eax; sub_5F8AA0): the kinds 2 .. 8 as they are, 1 for the others.
    int GetKind() const;

    GOBJ_SPAWN_INFO*    pOwner;     // +00 the description (its name goes to the callback)
    int                 nKind;      // +04 GOBJ_SPAWN_*; -1 after Reset
    std::set<DWORD>     setID;      // +08 the kinds 0 / 1
    DWORD               dwValue;    // +14 the kinds 6 .. 8
    GOBJ_SPAWN_CHECK_FN pfnCheck;   // +18 replaces the kind when set
};

C_ASSERT(sizeof(GOBJ_SPAWN_X) == 0x1C);

// The description of a structure to spawn (0x4C bytes): CGObj +0xDC, the teleport of a custom
// teleport capability (CGObj slot 77).
struct GOBJ_SPAWN_INFO
{
    // sub_411370 (__stdcall): the members, then Reset.
    GOBJ_SPAWN_INFO();
    // sub_418F60 (__stdcall): the string, the points (sub_41B8C0), the block (sub_419000) and
    // +0x48.
    GOBJ_SPAWN_INFO(const GOBJ_SPAWN_INFO& other)
        : strName(other.strName), vecPoint(other.vecPoint), x(other.x), bSet(other.bSet)
    {
    }
    // sub_418EC0 (__stdcall)
    ~GOBJ_SPAWN_INFO() {}

    // sub_4869B0 (description in esi): "Nonamed", no points, the condition reset (the owner
    // stays), not set.
    void Reset();
    // sub_486860 (__stdcall): a valid condition and at least one point, every point valid.
    BOOL IsValid() const;
    // sub_486910 (source in eax, description in esi): a valid source copied (name, points,
    // condition), then set; FALSE for an invalid one.
    BOOL Assign(const GOBJ_SPAWN_INFO* pSource);
    // sub_486A10 (description in eax): the condition for the object; an unset description is
    // asserted (FALSE).
    BOOL Check(CGObj* pObj) const;
    // sub_486A40 (index in eax, description in ebx): the target of the point nIndex for the
    // object (GAME_POINT::GetTarget); FALSE when unset (asserted), out of range or refused.
    BOOL GetTarget(int nIndex, CGObj* pObj, WORD* pwWorld, WORD* pwRegionID, Vector3* pPos) const;
    // sub_486AC0 (__stdcall): the description into the message (slot 227): the point count,
    // then per point its kind and the record code name (kind 1) or the region and the position
    // as integers (kind 2); another kind (or kind 1 without a record) asserts.
    void Write(CMsg* pMsg) const;

    std::string                 strName;    // +00
    std::vector<GAME_POINT>     vecPoint;   // +1C (sub_41B9F0: push_back)
    GOBJ_SPAWN_X                x;          // +2C
    BOOL                        bSet;       // +48 1 after Assign

private:
    GOBJ_SPAWN_INFO& operator=(const GOBJ_SPAWN_INFO&);
};

C_ASSERT(FIELD_OFFSET(GOBJ_SPAWN_INFO, vecPoint) == 0x1C);

C_ASSERT(FIELD_OFFSET(GOBJ_SPAWN_INFO, x) == 0x2C);

C_ASSERT(sizeof(GOBJ_SPAWN_INFO) == 0x4C);

// ---------------------------------------------------------------------------------------------
// Provided by GS121 (the reference data) and the instance part (0xD6A9A8)

// CRefGameWorldMgr::FindByCodeName (code name, reference data): the world reference (WORD +0
// the world ID, DWORD +0x34).
// GameReferenceData_FindWorldByCodeName: CReferenceData::FindGameWorldByCodeName (CRefGameWorldMgr::FindByCodeName; the game reference data starts with CReferenceData).

// sub_426DC0 (GS6; world in edi, buffer in esi, instance pushed): the world / instance DWORD;
// a world ID of 0xFFFF or more asserts.
inline DWORD GameWorld_MakeKey(DWORD dwWorldID, WORD wInstanceID)
{
    if (dwWorldID >= 0xFFFF)
        BSAssertFail();
    return MAKELONG((WORD)dwWorldID, wInstanceID);
}

// The public instances of the game worlds (0xD6A9A8, getter sub_41D070): CPublicInstance /
// CPublicInstanceWorldMgr, PublicInstance.h (chunk 60). The structure helpers of the gate of
// Chin's tomb (sub_605B10 / sub_605C60) are CGObjStruct::AttachTeleportByCodeName /
// DetachTeleportByCodeNameAlways (GObjStruct.h).

// The world +0x2C of a public instance (CPublicInstance::m_pWorld): its slot 47
// (CGameWorld::CheckWorldLayer) takes the key of the instance.
// sub_5F8D40 (code name in ecx, gate pushed; world manager asserted by the caller): the teleport
// of the gate.
// CGameWorldMgr::CreateTeleport: GameWorldMgr.h.

class CByteStream;

class CCharInstanceGameWorldData;

class CEventArg;

class CEVENTHandler;                        // GObjMob.h

class CGameWorld;

class CGameWorldLayer;

class CGObjChar;

class CGObjEventHandler;                    // GObjEventHandler.h

class CGuild;

class CInstanceObj;

class CSiegeFortress;

struct RefTeleLink;

struct RefTeleportRow;

// GObj.cpp: the game object interface (IGObj), the game object (CGObj) and the non-virtual
// helpers. CGame::FindObjectByID / CGame::FindPCByJID / CGame::FindPCByCharID (GameServerExtern.h),
// CGame::FindPCByName (GameWorldExtern.h), CGame::RemoveObject (OpenMarket.h),
// CGObjFactory::CreateNPC (GameExtern.h) and CGObj::SendToRegion (FleaMarket.h) are defined in
// GObj.cpp as well.

// slot 5 (GetWorldID): the game world and the layer of the object (the DWORD +0x78), written to
// the 4-byte buffer (the first WORD is looked up as a game world ID).
struct GOBJ_POSITION
{
    WORD    wGameWorldID;   // +0
    WORD    wRegionID;      // +2
};

// The place of an object (+0x7C, 0x18 bytes; sub_4115D0 copies it): the navigation place of
// NavMesh_new (cell, mesh object, region, position), under the server's name.
struct GOBJ_PLACE : public NavPlace
{
    // The places the AI states and AI::CTactics keep are cleared field by field in the
    // constructors (all but w0A, which keeps what the memory held).
    void Clear()
    {
        z = 0.0f;
        y = 0.0f;
        dw00 = 0;
        x = 0.0f;
        dw04 = 0;
        wRegionID = 0;
    }
};

C_ASSERT(sizeof(GOBJ_PLACE) == 0x18);

// ---------------------------------------------------------------------------------------------
// The links of event handlers to their handler tables (0xC bytes, a std::multimap keyed by the
// table): CEventHandlers::m_mapLink, the list of a handler (CEVENTHandler::m_pList) and the
// lists of the quests. Its destructor first takes every handler out of its table.

class CEventHandlers;

// The objects of a game world layer (+8, CGObj slot 152): game ID -> object.
typedef std::map<DWORD, CGObj*> GObjUserMap;

// ---------------------------------------------------------------------------------------------
// IGObj (vftable 0xAE78F4, 211 slots): the interface of every game object. The names are the
// ones of the log strings of its stubs; slots without a log string have neutral names. Every
// stub logs "## Illegal ##  IGObj::<name> Entered! TypeID: %u" with slot 4 and asserts (IGObj.cpp,
// 0x57D480 ..). Slot 0 is pure, slot 48 (0x559C70) returns 0.

class IGObj
{
public:
    virtual void Reset() = 0;                               // 0
    virtual DWORD GetRefObjID();                            // 1
    virtual DWORD GetJID();                                 // 2
    virtual DWORD GetGameID();                              // 3
    virtual WORD GetTypeID();                               // 4
    virtual GOBJ_POSITION* GetWorldID(GOBJ_POSITION* pOut); // 5
    virtual BOOL IsChar();                                  // 6
    virtual BOOL IsPC();                                    // 7
    virtual BOOL IsNPC();                                   // 8
    virtual BOOL IsNPCNPC();                                // 9
    virtual BOOL IsMonster();                               // 10
    virtual BOOL IsCOS();                                   // 11
    virtual BOOL IsCart();                                  // 12
    virtual BOOL IsVehicle();                               // 13
    virtual BOOL IsPet();                                   // 14
    virtual BOOL IsMercenary();                             // 15
    virtual BOOL IsAttackableCOS();                         // 16
    virtual BOOL IsStruct();                                // 17
    virtual BOOL IsItem();                                  // 18
    virtual BOOL IsExpendables();                           // 19
    virtual BOOL IsContainerItem();                         // 20
    virtual BOOL IsContainerSummonerItem();                 // 21
    virtual BOOL IsSpecialty();                             // 22
    virtual BOOL IsPotion();                                // 23
    virtual BOOL IsScroll();                                // 24
    virtual BOOL IsBullet();                                // 25
    virtual BOOL IsArrow();                                 // 26
    virtual BOOL IsBolt();                                  // 27
    virtual BOOL IsHPPotion();                              // 28
    virtual BOOL IsMPPotion();                              // 29
    virtual BOOL IsElixir();                                // 30
    virtual BOOL IsGold();                                  // 31
    virtual BOOL IsTownPortal();                            // 32
    virtual BOOL IsEquip();                                 // 33
    virtual BOOL IsWeapon();                                // 34
    virtual BOOL IsShield();                                // 35
    virtual BOOL IsAccessory();                             // 36
    virtual BOOL IsTeleportGate();                          // 37
    virtual BOOL IsRobe();                                  // 38
    virtual BOOL IsArmor();                                 // 39
    virtual BOOL IsBow();                                   // 40
    virtual BOOL IsCrossBow();                              // 41
    virtual BOOL IsSummonScroll();                          // 42
    virtual BOOL IsReinforceRecipe();                       // 43
    virtual BOOL IsReinforceProbUP();                       // 44
    virtual BOOL IsFreeBattleEquip();                       // 45
    virtual BOOL IsQuest_n_EventItem();                     // 46
    virtual BOOL IsCashItem();                              // 47
    virtual int IsSkillObject() { return 0; }               // 48 0x559c70 in both tables
    virtual int CanTrade();                                 // 49
    virtual int CanSell();                                  // 50
    virtual int CanBorrow();                                // 51
    virtual int CanDrop();                                  // 52
    virtual int CanPick();                                  // 53
    virtual int CanRepair();                                // 54
    virtual int CanRevive();                                // 55
    virtual int CanUse();                                   // 56
    virtual int CanThrow();                                 // 57
    virtual const char* GetCodeName();                      // 58
    virtual const char* GetCharName();                      // 59
    virtual const char* GetNickName();                      // 60
    virtual INT_PTR GetPosInfo(void* pOut);                     // 61
    virtual BYTE GetLifeState();                            // 62
    virtual BYTE GetMotionState();                          // 63
    virtual BYTE GetBodyMode();                             // 64
    virtual float GetParam(WORD wParam);                    // 65
    virtual int GetCurHP();                                 // 66
    virtual int GetCurMP();                                 // 67
    virtual int GetMaxHP();                                 // 68 IGObj log string: GetCurHP
    virtual int GetMaxMP();                                 // 69 IGObj log string: GetCurMP
    virtual BYTE IsTargeting();                             // 70
    virtual BYTE GetJobState();                             // 71
    virtual BYTE GetTeleportState();                        // 72
    virtual BYTE GetLevel();                                // 73
    virtual BYTE GetMaxLevel();                             // 74
    virtual BYTE GetMonsterClass();                         // 75
    virtual int GetPartyInfo(DWORD_PTR dwArg1);                 // 76
    virtual int AttachCustomTeleportCapability(DWORD_PTR dwArg1); // 77
    virtual void* RegisterEventHandler(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 78
    virtual int UnregisterEventHandler(DWORD_PTR dwArg1);       // 79
    // 80
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4);
    // 81 second RaiseEvent of the log strings
    virtual int RaiseEvent2(int nEvent, int nArg2, void* pParam);
    virtual int SetEventResult(DWORD dwArg1);               // 82
    virtual void* RaiseEventSingle(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3); // 83
    // 84
    virtual int ShowMenu(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4,
                         DWORD dwArg5,
                         DWORD_PTR dwArg6, DWORD_PTR dwArg7, DWORD dwArg8);
    virtual void TerminateMenu();                           // 85
    virtual INT_PTR GetMenuContext();                           // 86
    virtual void OutputChatMsg(const char* pszFormat, ...); // 87
    virtual BOOL SetCharName(const char* pszName);          // 88
    virtual int AddAvailableInteraction(DWORD dwArg1);      // 89
    virtual int CompareGold(DWORD dwArg1);                  // 90
    virtual BOOL OffsetGold(__int64 nAmount, int nReason, int nArg3, int nArg4); // 91
    // 92
    virtual BOOL OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                                INT_PTR nArg6);
    virtual BOOL OffsetSkillPoint(DWORD dwArg1, DWORD dwArg2); // 93
    virtual BOOL GetGuildName(std::string* pstrName);       // 94
    virtual int GetPCGuildMemberAverageLevel();             // 95
    virtual int GetPCGuildMemberHighestLevel();             // 96
    virtual INT_PTR GetQuestData(DWORD dwArg1);                 // 97
    virtual int PrepareQuestData(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 98
    virtual int PrepareClosedQuestData(DWORD dwArg1);       // 99
    virtual int SaveClearQuestNow(DWORD dwArg1);            // 100
    virtual BYTE GetQuestStatus(DWORD dwArg1);              // 101
    virtual BYTE GetQuestStatusByName(DWORD_PTR dwArg1);        // 102
    virtual BOOL UpdateQuestStatus(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4); // 103
    virtual BOOL SaveQuestNow(DWORD dwArg1);                // 104
    virtual WORD GetQuestAchievementCount(DWORD dwArg1);    // 105
    virtual INT_PTR GetQuestEndDate(DWORD_PTR dwArg1, DWORD dwArg2); // 106
    virtual WORD GetQuestAchievementCountByName(DWORD_PTR dwArg1); // 107
    virtual BOOL AddQuestAchievementCount(DWORD dwArg1);    // 108
    virtual BOOL SetQuestAchievementCount(DWORD dwArg1, DWORD dwArg2); // 109
    virtual BYTE GetRecvQuestCount();                       // 110
    // 111
    virtual BOOL UpdateQuestContentsString(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3,
                                           DWORD dwArg4,
                                           DWORD dwArg5, DWORD dwArg6, DWORD dwArg7, DWORD dwArg8,
                                           DWORD dwArg9);
    virtual BOOL UpdateQuestStartDataAll(DWORD dwArg1);     // 112
    // 113
    virtual BOOL UpdateQuestTimeLimit(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4);
    virtual BOOL UpdateQuestNpcID(DWORD dwArg1, DWORD dwArg2); // 114
    virtual BOOL SendQuestEventMessage(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3); // 115
    virtual BOOL SendQuestNpcChat(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 116
    virtual BOOL SendQuestStartTimeBar(DWORD dwArg1, DWORD dwArg2); // 117
    virtual BOOL SendQuestCatchMobResult(DWORD dwArg1, DWORD dwArg2); // 118
    virtual int IsCatchMob(DWORD_PTR dwArg1);                   // 119
    virtual int DeleteMobForCatchQuest(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 120
    virtual int SpawnCatchCOSForCatchQuest(DWORD_PTR dwArg1, DWORD dwArg2); // 121
    virtual int SearchHaveCatchMob(DWORD dwArg1);           // 122
    virtual BOOL DeleteCatchCOS(DWORD dwArg1);              // 123
    virtual BYTE SetLifeState(BYTE byState, BYTE byArg2, float fTime); // 124
    virtual void SetChangeObjActiveState();                 // 125
    virtual BOOL SetInsDungeonInfo(DWORD dwArg1, DWORD dwArg2); // 126
    virtual int GetInsDungeonInfo(DWORD dwArg1);            // 127
    virtual BOOL SetEventResultInfo(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 128
    virtual BYTE GetEventResultInfo(DWORD dwArg1, DWORD dwArg2); // 129
    virtual int Zoe(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4); // 130
    virtual INT_PTR GetVolatileQuestData(DWORD dwArg1);         // 131
    virtual INT_PTR GetVolatileEventData(DWORD dwArg1);         // 132
    // 133
    virtual INT_PTR RegisterSpot_Object(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                    DWORD dwArg5);
    // 134
    virtual INT_PTR RegisterSpot_Position(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                      DWORD dwArg5, DWORD dwArg6, DWORD dwArg7);
    virtual BOOL UnregisterSpot(DWORD dwArg1);              // 135
    virtual BOOL UnregisterSpotByQuest(DWORD dwArg1);       // 136
    // 137
    virtual int InquireSameItem(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4,
                                DWORD dwArg5);
    virtual BYTE FindEmptySlotNum(DWORD dwArg1, DWORD_PTR dwArg2); // 138
    // 139
    virtual INT_PTR AddItem_EXT(int nArg1, const char* pszCodeName, int nCount, DWORD* pdwResult,
                            int nArg5, int nArg6, int nArg7, int nArg8, INT_PTR nArg9, int nArg10,
                            int nArg11, INT_PTR nArg12);
    // 140
    virtual INT_PTR DelItem_EXT(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                                DWORD dwArg5,
                            DWORD dwArg6);
    virtual int MutateItemAt(DWORD dwArg1, DWORD_PTR dwArg2);   // 141
    virtual int CompareMyAndGuildMaster();                  // 142
    virtual BOOL QB_ForceBlockOperation(DWORD dwArg1);      // 143
    virtual BOOL QB_ReleaseBlockedJob(DWORD dwArg1);        // 144
    virtual int QB_IsBlocked(DWORD dwFlag);                 // 145
    virtual BYTE GetCurArmorType(DWORD_PTR dwArg1);             // 146
    virtual BYTE GetGender();                               // 147
    virtual void AddDisplayEffect(const char* pszFormat, ...); // 148
    // 149
    virtual int ForceDropItem(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                              DWORD dwArg5,
                              DWORD dwArg6, DWORD dwArg7, DWORD_PTR dwArg8);
    virtual __int64* GetWorldLayerData(const char* pszName); // 150
    virtual void SetWorldLayerData(const char* pszName, const __int64* pValue); // 151
    virtual GObjUserMap* GetInstanceWorldUsers();           // 152
    virtual void SaveCurPosAsLastTelPosition();             // 153
    virtual BOOL GetEquipedWeaponType(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 154
    virtual void RefreshEventGuideData();                   // 155
    virtual BOOL SetAvailableInteractionPerGObj(DWORD dwArg1); // 156
    virtual BOOL BackupData(int nArg1, int nArg2);          // 157
    virtual CMsg* AllocMsgForPeer(WORD wOpcode);            // 158
    virtual BOOL SendMsgToPeer(CMsg* pMsg);                 // 159
    virtual INT_PTR SetTalkMenuTitle(DWORD_PTR dwArg1);            // 160
    virtual BOOL RegisterTalkMenuItem(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3); // 161
    virtual int IsFirstTalkMenuEnable();                    // 162
    virtual void ShowFirstTalkMenu();                       // 163
    virtual BOOL EnableTalkMenuItem(DWORD_PTR dwArg1, DWORD dwArg2); // 164
    virtual void ResetQuestBlock();                         // 165
    virtual int RegisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2); // 166
    virtual int UnregisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2); // 167
    virtual int IsInteractionAble(DWORD_PTR dwArg1);            // 168
    virtual BOOL ChattingByProxy(DWORD_PTR dwArg1);             // 169
    virtual BOOL ChattingByProxyArg(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 170
    virtual BOOL SetCharacterState(DWORD dwArg1, DWORD dwArg2); // 171
    // 172
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);
    virtual WORD ExpandInventory(DWORD dwArg1, DWORD dwArg2); // 173
    virtual WORD ExpandInventory2(DWORD dwArg1);            // 174 second ExpandInventory
    virtual int IsUsingBunusTimeOfGoldTimeItem();           // 175
    virtual int IsPremiumItemPlayState();                   // 176
    virtual int IsQuestByCompositeItem(DWORD dwArg1);       // 177
    virtual int UseQuestByCompositeItem(DWORD dwArg1);      // 178
    virtual BYTE GetRemainCountOfQuestByCompositeItem(DWORD dwArg1); // 179
    virtual BYTE GetMaxCountOfQuestByCompositeItem(DWORD dwArg1); // 180
    virtual CEventHandlers* GetEventHandlers();             // 181
    virtual CEventHandlers* GetWorldLayerEventHandlers();   // 182
    virtual WORD LeaveWorldReq();                           // 183
    virtual int REH_OnTrapped(DWORD dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3); // 184
    virtual INT_PTR GetCurSelectedObj();                        // 185
    virtual int IHaveTradeItem();                           // 186
    virtual int IHaveCart();                                // 187
    // 188 IGObj stub, log string GetWorldLayerEventHandlers
    virtual int GetWorldLayerEventHandlers2();
    virtual int IHaveMercenary();                           // 189
    virtual BOOL BanToDefaultWorld(DWORD dwArg1);           // 190
    virtual BOOL ActivateAI(DWORD dwArg1);                  // 191
    virtual BYTE GetMonsterType();                          // 192
    virtual int IsPartySupportMonster();                    // 193
    virtual BOOL ConsumeHpMp(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 194
    virtual int IsChinsTombMonster();                       // 195
    virtual int EnterScriptMode(DWORD_PTR dwArg1, DWORD dwArg2); // 196
    virtual BOOL UpdateHwanLevel(DWORD dwArg1);             // 197
    virtual BOOL SetBodyMode(BYTE byArg1, BYTE byArg2, float fArg3, DWORD dwArg4); // 198
    // 199
    virtual int CountEmptyInventory(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4);
    virtual BOOL EngageBuffSkill(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 200
    virtual int PostTempleReputationSetReq(std::string strArg1, DWORD dwArg2); // 201
    virtual int PostTempleReputationCheckReq(std::string strArg1); // 202
    virtual void NotifyClientAPIconStatus();                // 203
    virtual int IsActiveBuff(DWORD_PTR dwArg1);                 // 204
    virtual int GetRemainSkillPoint();                      // 205
    // 206
    virtual int ShowRewardWindow(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4);
    virtual int IsAccomplishedCollectionBook_Theme(DWORD dwArg1); // 207
    virtual int IsAccomplishedCollectionBook_Theme2(DWORD_PTR dwArg1); // 208 second of the log name
    virtual int IsRegisteredCollectionBook_Item(DWORD dwArg1, DWORD dwArg2); // 209
    virtual int IsRegisteredCollectionBook_Item2(DWORD_PTR dwArg1); // 210 second of the log name
};

C_ASSERT(sizeof(IGObj) == 4);

// ---------------------------------------------------------------------------------------------
// CGObj (vftable 0xAE7C44, 300 slots; CBase at +4 with vftable 0xAE80F8): the base of the
// characters (CGObjMobile) and the items (CGItem). Runtime class 0xADEBB8 ("CGObj", size 0x14C,
// no factory, base CBase). The type predicates test the TypeID of the reference object
// (GetTID). The body of slot 219 (0x490210) is in GItem.cpp.

class CGObj : public IGObj, public CBase
{
    BS_DECLARE_RUNTIME_CLASS(CGObj)                     // CBase slot 0 (0x4847F0)

public:
    // CGObj::ctor (0x484800)
    CGObj();
    // sub_484980 (CBase slot 1, the deleting destructor 0x487E40)
    virtual ~CGObj();

    virtual void Reset();                                   // 0
    virtual DWORD GetRefObjID();                            // 1
    virtual DWORD GetGameID() { return m_dwGameID; }        // 3
    virtual WORD GetTypeID();                               // 4
    virtual GOBJ_POSITION* GetWorldID(GOBJ_POSITION* pOut); // 5
    virtual BOOL IsChar();                                  // 6
    virtual BOOL IsPC();                                    // 7
    virtual BOOL IsNPC();                                   // 8
    virtual BOOL IsNPCNPC();                                // 9
    virtual BOOL IsMonster();                               // 10
    virtual BOOL IsCOS();                                   // 11
    virtual BOOL IsCart();                                  // 12
    virtual BOOL IsVehicle();                               // 13
    virtual BOOL IsPet();                                   // 14
    virtual BOOL IsMercenary();                             // 15
    virtual BOOL IsAttackableCOS();                         // 16
    virtual BOOL IsStruct();                                // 17
    virtual BOOL IsItem();                                  // 18
    virtual BOOL IsExpendables();                           // 19
    virtual BOOL IsContainerItem();                         // 20
    virtual BOOL IsContainerSummonerItem();                 // 21
    virtual BOOL IsSpecialty();                             // 22
    virtual BOOL IsPotion();                                // 23
    virtual BOOL IsScroll();                                // 24
    virtual BOOL IsBullet();                                // 25
    virtual BOOL IsArrow();                                 // 26
    virtual BOOL IsBolt();                                  // 27
    virtual BOOL IsHPPotion();                              // 28
    virtual BOOL IsMPPotion();                              // 29
    virtual BOOL IsElixir();                                // 30
    virtual BOOL IsGold();                                  // 31
    virtual BOOL IsTownPortal();                            // 32
    virtual BOOL IsEquip();                                 // 33
    virtual BOOL IsWeapon();                                // 34
    virtual BOOL IsShield();                                // 35
    virtual BOOL IsAccessory();                             // 36
    virtual BOOL IsTeleportGate();                          // 37
    virtual BOOL IsRobe();                                  // 38
    virtual BOOL IsArmor();                                 // 39
    virtual BOOL IsBow();                                   // 40
    virtual BOOL IsCrossBow();                              // 41
    virtual BOOL IsSummonScroll();                          // 42
    virtual BOOL IsReinforceRecipe();                       // 43
    virtual BOOL IsReinforceProbUP();                       // 44
    virtual BOOL IsFreeBattleEquip();                       // 45
    virtual BOOL IsQuest_n_EventItem();                     // 46
    virtual BOOL IsCashItem();                              // 47
    virtual int CanTrade();                                 // 49
    virtual int CanSell();                                  // 50
    virtual int CanBorrow();                                // 51
    virtual int CanDrop();                                  // 52
    virtual int CanPick();                                  // 53
    virtual int CanRepair();                                // 54
    virtual int CanRevive();                                // 55
    virtual int CanUse();                                   // 56
    virtual int CanThrow();                                 // 57
    virtual const char* GetCodeName();                      // 58
    virtual INT_PTR GetPosInfo(void* pOut);                     // 61
    virtual BYTE GetLifeState();                            // 62
    virtual int GetPartyInfo(DWORD_PTR dwArg1) { return 0; }    // 76
    virtual int AttachCustomTeleportCapability(DWORD_PTR dwArg1); // 77 (GOBJ_SPAWN_INFO*)
    virtual void* RegisterEventHandler(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 78
    virtual int UnregisterEventHandler(DWORD_PTR dwArg1);       // 79
    // 80
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4);
    virtual int RaiseEvent2(int nEvent, int nArg2, void* pParam); // 81
    virtual int SetEventResult(DWORD dwArg1);               // 82
    virtual void* RaiseEventSingle(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3); // 83
    virtual int AddAvailableInteraction(DWORD dwArg1);      // 89
    virtual BYTE SetLifeState(BYTE byState, BYTE byArg2, float fTime); // 124
    virtual void AddDisplayEffect(const char* pszFormat, ...); // 148
    virtual __int64* GetWorldLayerData(const char* pszName); // 150
    virtual void SetWorldLayerData(const char* pszName, const __int64* pValue); // 151
    virtual GObjUserMap* GetInstanceWorldUsers();           // 152
    virtual void SaveCurPosAsLastTelPosition() {}           // 153
    // 172
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);
    virtual CEventHandlers* GetEventHandlers();             // 181
    virtual CEventHandlers* GetWorldLayerEventHandlers();   // 182
    virtual WORD LeaveWorldReq();                           // 183
    virtual int IsChinsTombMonster();                       // 195
    virtual void Update(float fElapsed);                    // 211
    // 212
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);
    // 213: back to the pool of the class; the factory passes the address of its pointer.
    virtual void FreeToPool(CGObj** ppObj) = 0;
    virtual void Release();                                 // 214
    virtual void PostInitialize() {}                        // 215
    virtual CGObj* CloneItem(const DWORD* pdwPlace);        // 216
    virtual void LeaveWorld();                              // 217
    virtual BYTE OnDecayed();                               // 218
    virtual void Despawn();                                 // 219 0x490210 (GItem.cpp)
    virtual int CanChangeRegion(DWORD_PTR dwArg1, DWORD_PTR dwArg2) { return 0; } // 220
    virtual int CanEnterProxyTerrain() { return 0; }        // 221
    // 222
    virtual int MoveTo(DWORD* pdwWorldRegion, WORD wRegionID, float x, float y, float z, int nMode);
    virtual void SetID64(__int64 nID64) = 0;                // 223
    virtual __int64 GetID64() = 0;                          // 224
    virtual void ClearDirty(unsigned int nGroup);           // 225
    virtual BYTE SetSpawnLifeState();                       // 226
    virtual void WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg); // 227
    virtual BOOL HasAvailableInteraction(BYTE byKind);      // 228
    virtual void RemoveAvailableInteraction(BYTE byKind);   // 229
    virtual void SetDirection(float fAngle);                // 230
    virtual int MoveToPlace(GOBJ_PLACE place, BYTE byReason); // 231
    virtual BYTE vf232();                                   // 232
    virtual int GetEventZoneID() { return 0; }              // 233
    virtual int GetRefPrice();                              // 234
    virtual void SetRegion(void* pRegion);                  // 235
    virtual BOOL ChangeRegionLink(void* pLink, DWORD dwArg2, BYTE byReason); // 236
    virtual BOOL IsThiefMonster();                          // 237
    virtual BOOL IsMonsterType1();                          // 238
    virtual BOOL IsHunterMonster();                         // 239
    virtual BOOL IsMonsterType5();                          // 240
    virtual BOOL IsSiegeObject();                           // 241
    virtual BOOL IsSiegeObjectType1();                      // 242
    virtual BOOL IsSiegeObjectType4();                      // 243
    virtual BOOL IsSiegeObjectType2();                      // 244
    virtual BOOL IsSiegeObjectType3();                      // 245
    virtual BOOL IsTypeID_3_3_6_2();                        // 246
    virtual BOOL IsPotionType10();                          // 247
    virtual BOOL IsSiegeStruct();                           // 248
    virtual BOOL IsSiegeStructType1();                      // 249
    virtual BOOL IsSiegeStructType2();                      // 250
    virtual BOOL IsSiegeStructType3();                      // 251
    virtual BOOL IsSiegeStructType4();                      // 252
    virtual BOOL IsSiegeStructType5();                      // 253
    virtual BOOL IsSiegeStructType6();                      // 254
    virtual BOOL IsWeaponType16();                          // 255
    virtual BOOL IsEventZone();                             // 256
    virtual BOOL IsSpecialtyType2();                        // 257
    virtual BOOL IsSpecialtyType1();                        // 258
    virtual BOOL IsGoldType1();                             // 259
    virtual BOOL IsJobEquip();                              // 260
    virtual BOOL IsJobSuit();                               // 261
    virtual BOOL IsTraderSuit();                            // 262
    virtual BOOL IsJobSuitType2();                          // 263
    virtual BOOL IsJobSuitType3();                          // 264
    virtual BOOL IsAvatarType4();                           // 265
    virtual BOOL IsLightArmor();                            // 266
    virtual BOOL IsHeavyArmor();                            // 267
    virtual BOOL IsReinforceType4();                        // 268
    virtual BOOL IsAlchemyItem();                           // 269
    virtual BOOL IsGoldPet();                               // 270
    virtual BOOL IsSilkPet();                               // 271
    virtual BOOL IsTypeID_3_3_14();                         // 272
    virtual BOOL IsTypeID_3_3_14_1();                       // 273
    virtual BOOL IsTypeID_3_3_14_2();                       // 274
    virtual BOOL IsTypeID_3_3_15();                         // 275
    virtual BOOL HasFortressID();                           // 276
    virtual BOOL IsAvatarItem();                            // 277
    virtual BOOL vf278();                                   // 278
    virtual BOOL IsAvatarType3();                           // 279
    virtual BOOL IsAvatarType1();                           // 280
    virtual BOOL IsAvatarType2();                           // 281
    virtual BOOL IsAvatarType3_2();                         // 282
    virtual BOOL IsAvatarType4_2();                         // 283
    virtual BOOL IsDevilSpirit();                           // 284
    virtual BOOL IsScrollType10();                          // 285
    virtual int CanDropFlag2();                             // 286
    virtual int CanBeVehicle();                             // 287
    virtual int CanControl();                               // 288
    virtual int CanBorrowFlag80();                          // 289
    virtual int CanBorrowFlag40();                          // 290
    virtual BYTE ReadMoveState(CMsg* pMsg);                 // 291
    virtual void WriteMoveState(CMsg* pMsg, BYTE byValue);  // 292
    virtual void WriteStateToStream(CByteStream* pStream, int nMode); // 293
    virtual void WriteToStream(CByteStream* pStream, int nMode) = 0; // 294
    virtual void OnCustomTeleportChanged() {}               // 295
    virtual void DetachCustomTeleportCapability();          // 296 drops slot 77
    virtual void RaiseEventToWorldUsers(int nEvent, int nArg2, void* pParam); // 297
    // 298: returns the life state pointer (what the original leaves in eax).
    virtual INT_PTR vf298(BYTE byValue);
    virtual void SetRegionLink(void* pLink, DWORD dwArg2);  // 299

    // 0x485C90 (object in eax, buffer in edi): the TypeID of the reference object (record +0x34 ->
    // reference data +0x18 -> WORD +0x80) into *pwTypeID. Without a record it is asserted,
    // logged and *pwTypeID is 0.
    const WORD* GetTID(WORD* pwTypeID);
    // sub_485C10 (buffer in eax): the region of the place.
    WORD* GetRegionID(WORD* pwRegionID);
    // sub_485C20 (position in esi): the angle of the direction to the position in the region.
    float GetAngleTo(const Vector3* pPos, WORD wRegionID);
    // sub_484D60 (message in eax, object in esi; CGObjChar slots 316 / 361): the position
    // (sub_487C80), then the game ID.
    void WritePositionAndID(CMsg* pMsg);
    // sub_485D00 (object in esi): one of the available interactions 8, 28, 9, 30.
    BOOL HasAnyInteraction_8_28_9_30();
    // sub_485D60 (object in eax, ID in edi): the link of the teleport of the reference object to
    // the teleport dwTargetID, NULL when the object has no teleport.
    RefTeleLink* FindTeleportLink(DWORD dwTargetID);
    // sub_4862A0 (object in eax, guild in ebx): the tax rate of the fortress of the object, 0
    // for the owner guild and its allies.
    WORD GetFortressTaxRate(DWORD dwGuildID);

protected:
    // sub_4858E0 (__stdcall): the place, the region and its link of slot 231.
    BOOL UpdatePlace(GOBJ_PLACE place, BYTE byReason);
    // sub_486140 (object in edi): the fortress of an NPC or a structure (AssocFile1 of the
    // reference object, "xxx": none) into +0x148.
    BOOL InitFortressID();

public:
    DWORD               m_dwGameID;         // +008 slot 3
    DWORD               m_dw0C;             // +00C
    DWORD               m_dw10;             // +010
    WORD                m_w14;              // +014
    WORD                m_w16;              // +016
    float               m_f18;              // +018
    float               m_f1C;              // +01C
    float               m_f20;              // +020
    Vector3             m_vDir;             // +024 slot 230: cos, 0, sin
    BYTE*               m_pLifeState;       // +030 written by slot 124
    CInstanceObj*       m_pRecord;          // +034 the instance record (+0x18 the reference)
    DWORD               m_dw38;             // +038 1 after slot 0
    float               m_fLifeStateTime;   // +03C slot 124
    CEventHandlers      m_EventHandlers;    // +040 slot 181
    // +074: +0x78 the world and the layer (slot 5), +0x7C the place (GOBJ_PLACE: +0x84 the
    // region, +0x88 the position), +0x98 the world, +0x9C the layer.
    GameWorldContextEX  m_WorldContext;
    GOBJ_SPAWN_INFO     m_SpawnInfo;        // +0DC slot 227
    CRegion*            m_pRegion;          // +128 slot 235
    void*               m_pRegionLink;      // +12C slot 299 (GObjRegionLink_Slot6)
    // +130 the available interactions (slots 89, 227 .. 229; sub_488AD0 / sub_488970).
    std::set<BYTE>      m_setInteraction;
    DWORD               m_dwEventResult;    // +13C slot 82, 1 after slot 0 / 80 / 81
    BYTE                m_byInUse;          // +140
    BYTE                m_pad141[3];        // +141
    CGObjEventHandler*  m_pEventHandlerList; // +144 slots 78 .. 83
    DWORD               m_dwFortressID;     // +148 sub_486140

public:
    // Former free functions (R4b, CGObj placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObj.
    // sub_484D90 (object in esi, packet in edi; GObj.cpp): the packet to the region of the object
    // (slot 6 of the object at +0x12C, when there is one), then the packet is marked read and
    // released.
    static void SendToRegion(CGObjChar* pObj, CMsg* pMsg);  // 0x484D90
    // sub_486330 (object in eax): a positive amount goes to the tax income of the fortress of the
    // object (+0x148), which is then saved (sub_6201A0).
    void AddFortressTax(__int64 nAmount);                   // 0x486330
    // sub_486390 (object in eax, guild in ebx): the fortress tax of the amount for the guild
    // (GetFortressTaxRate percent).
    __int64 GetFortressTax(DWORD dwGuildID, __int64 nAmount); // 0x486390
    // sub_486DB0 (pObj in eax, pOther in ecx; CGObjPC::vf415 and the skill parts): both in the
    // same world (slot 5) and pOther within fRange of pObj (X / Z offset, Y 0).
    BOOL IsInRange(CGObj* pOther, float fRange);            // 0x486DB0
    // sub_487C80 (object in eax, message in edi): region, position and angle of the object.
    void WritePosition(CMsg* pMsg);                         // 0x487C80
    // sub_487CE0 (object in eax, stream pushed): the same into a byte stream (slot 293); the
    // position goes through sub_487D90, CByteStream::Write<GOBJ_POS_ANGLE>.
    void WritePositionToStream(CByteStream* pStream);       // 0x487CE0
    // sub_4DDBC0 (__thiscall on the text; the object pushed; sub_4E73D0, sub_5122B0): the text as a
    // std::string to sub_4F9980 with the record of the object.
    void PassTextToRecord(const char* pszText);             // 0x4DDBC0
    float GetDistance(CGObj* pTarget);                      // rewrite helper
    BOOL IsRegionNear(CGObj* pTarget);                      // rewrite helper
    WORD ReadTID();                                         // rewrite helper

public:
    // Former free functions (R4b2, CGObj placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    const BYTE* Field34_18();                               // rewrite helper
    CEventHandlers* GetEventHandler();                      // rewrite helper
    const char* GetName();                                  // rewrite helper
    const Vector3* GetPos();                                // rewrite helper

public:
    // Former free functions (R4b2, CGObj placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    GOBJ_PLACE& GetPlace();                                 // rewrite helper
    // sub_53D7A0 (this in eax, pTo in ecx; AITactics.cpp): the distance of two objects across
    // their regions (their places through the virtual getters).
    float GetPlaceDistance(CGObj* pTo);
    // sub_540B90 (this in esi, mask pushed; AITactics.cpp): TRUE when the object is of a kind of
    // the mask (1 a player, 2 a monster, 4 a COS, 8 an item, 0x10 a siege object of type 1, 4
    // or 3).
    bool IsObjKind(BYTE byMask);
};

C_ASSERT(FIELD_OFFSET(CGObj, m_dwGameID) == 0x08);

C_ASSERT(FIELD_OFFSET(CGObj, m_pRecord) == 0x34);

C_ASSERT(FIELD_OFFSET(CGObj, m_EventHandlers) == 0x40);

C_ASSERT(FIELD_OFFSET(CGObj, m_WorldContext) == 0x74);

C_ASSERT(FIELD_OFFSET(CGObj, m_SpawnInfo) == 0xDC);

C_ASSERT(FIELD_OFFSET(CGObj, m_pRegion) == 0x128);

C_ASSERT(FIELD_OFFSET(CGObj, m_setInteraction) == 0x130);

C_ASSERT(FIELD_OFFSET(CGObj, m_pEventHandlerList) == 0x144);

C_ASSERT(sizeof(CGObj) == 0x14C);

// The game objects of later parts are CGObj at offset 0 (single primary base), so the calls of
// the earlier parts dispatch through this cast until their classes are declared.
template <class T>
inline CGObj* GObj_Cast(T* pObj)
{
    return (CGObj*)pObj;
}

// ---------------------------------------------------------------------------------------------
// The TypeID tests of GObj.cpp (0x488DB0 .. 0x489440; TypeID in eax). Names by TypeID1-2-3(-4).

BOOL TypeID_Is3_3_3_10(const WORD* pwTypeID);       // sub_488DB0

// sub_488DF0: TypeID 3-1-13 with TypeID4 1, 2 or 4 (slot 278).
BOOL TypeID_Is3_1_13_124(const WORD* pwTypeID);

BOOL TypeID_Is3_3_14_1(const WORD* pwTypeID);       // sub_488E70

// sub_488EB0: TypeID 3-1 with TypeID3 2, 3, 1, 10, 11 or 9 (armors, slot 39).
BOOL TypeID_IsArmor(const WORD* pwTypeID);

BOOL TypeID_Is4_1(const WORD* pwTypeID);            // sub_488F00

// sub_488F60: TypeID 3-1-4 with TypeID4 1 or 2 (shields, slot 35).
BOOL TypeID_IsShield(const WORD* pwTypeID);

BOOL TypeID_Is3_1_6(const WORD* pwTypeID);          // sub_488FB0

// sub_489020: TypeID 3-1-7 with TypeID4 1, 2 or 3 (slot 261).
BOOL TypeID_Is3_1_7_123(const WORD* pwTypeID);

BOOL TypeID_Is3_3_1_2(const WORD* pwTypeID);        // sub_489070

BOOL TypeID_Is3_3_1_1(const WORD* pwTypeID);        // sub_4890B0

BOOL TypeID_Is3_3_4(const WORD* pwTypeID);          // sub_4890F0

BOOL TypeID_Is3_3_3(const WORD* pwTypeID);          // sub_489120

BOOL TypeID_Is4_2(const WORD* pwTypeID);            // sub_489150

BOOL TypeID_Is1_2_5_6(const WORD* pwTypeID);        // sub_489170 (bit 1 set)

BOOL TypeID_Is1_2_5_5(const WORD* pwTypeID);        // sub_4891B0 (bit 1 set)

BOOL TypeID_Is1_2_3_1(const WORD* pwTypeID);        // sub_489310 (bit 1 set)

BOOL TypeID_Is1_2_3_2(const WORD* pwTypeID);        // sub_489350 (bit 1 set)

BOOL TypeID_Is1_2_1_3(const WORD* pwTypeID);        // sub_489390 (bit 1 set)

BOOL TypeID_Is1_2_1_2(const WORD* pwTypeID);        // sub_4893D0 (bit 1 set)

BOOL TypeID_Is1_2_1(const WORD* pwTypeID);          // sub_489410 (bit 1 set)

BOOL TypeID_Is1_2_2(const WORD* pwTypeID);          // sub_489440 (bit 1 set)

BOOL TypeID_Is3_3_1_8(const WORD* pwTypeID);        // sub_51DC30

// sub_51DC70: TypeID 3-3-12 with TypeID4 1, 2 or 3.
BOOL TypeID_Is3_3_12_1to3(const WORD* pwTypeID);

// ---------------------------------------------------------------------------------------------
// The position helpers of GObj.cpp

// The position and the direction of an object in a message or a stream (0x0E bytes, packed):
// the position, the angle 0 .. 2 pi as 0 .. 65535.
#pragma pack(push, 1)
struct GOBJ_POS_ANGLE
{
    // sub_488050 (__fastcall: this, position; angle pushed)
    GOBJ_POS_ANGLE(const Vector3* pPos, float fAngle);

    Vector3     pos;        // +00
    ObjAngle    wAngle;     // +0C
};
#pragma pack(pop)

C_ASSERT(sizeof(GOBJ_POS_ANGLE) == 0x0E);

// sub_4885A0 (__cdecl; CGObjCOS_Pet::vf386, sub_526090): atan2(fY, fX) as a float.
float GameMath_Atan2(float fY, float fX);

// ---------------------------------------------------------------------------------------------
// GObjFactory.cpp

// sub_484050 (factory +4 in edi, ID pushed; it lies in GObj.cpp's code but works on the game ID
// map of the factory: find, then erase when found): CGObj slot 214.
class CGObjFactory;

// ---------------------------------------------------------------------------------------------
// Provided by the owner of the object at +0x12C of a game object (set by CGObj slot 299,
// 0x484040; its class is not identified yet)

// slot 6 (+0x18): the packet for the region of the object.
// GObjRegionLink_Slot6: CMsgBlock::SendToLayer (slot 6, 0x534150; LINKGAP pass 3).

class CDisplayWindow;

// ---------------------------------------------------------------------------------------------
// Provided by GS76 / GS77 (CGameWorldMgr, CGameWorld, CGameWorldLayer) and GS46 (CMap)

class CGameWorldMgr;


// ---------------------------------------------------------------------------------------------
// Provided by the owner of the region link (the object at +0x12C): slots 2 (+8, enter: object,
// old link, reason), 3 (+0xC, leave: object, new link), 4 (+0x10, 0 when the place is not in it)

// GObjRegionLink_Enter: CMsgBlock::AddObject (slot 2, 0x534340; the region link +0x12C is the message block; LINKGAP pass 3).

// GObjRegionLink_Leave: CMsgBlock::RemoveObject (slot 3, 0x5344B0; LINKGAP pass 3).

// GObjRegionLink_Slot4: CMsgBlock::Contains (slot 4; LINKGAP pass 3).

// ---------------------------------------------------------------------------------------------
// Provided by GS83 / GS74 (the siege fortresses, the guilds)

// sub_61D300 (fortress in eax; SiegeFortress.cpp): TRUE when the guild is in the alliance of the
// owner guild.
// CSiegeFortress::IsAllianceGuild (SiegeFortress.h).
// sub_62A550 (fortress in esi): adds the amount to the tax income of the fortress.
// CSiegeFortressCommon::AddTaxIncome (SiegeFortress.h).
// sub_6201A0 (flag in al, fortress in esi): saves the fortress (called with 0).
// CSiegeFortress::Save (SiegeFortress.h).

// ---------------------------------------------------------------------------------------------
// Provided by GS80 / GS35 (the player parts read by the spawn conditions)


// ---------------------------------------------------------------------------------------------
// The game time of the server (CGame + 0x10): CGameTime of GameTime.h.

// ---------------------------------------------------------------------------------------------
// The map of the game world (CGame + 0x4C, 0x28 bytes): CMap of Map.h.

// ---------------------------------------------------------------------------------------------
// The object factory (CGame + 0xA0, 0x44 bytes; GObjFactory.cpp): the game IDs of the objects
// and, with g_bGObjCountEnabled set, the object counts of the dump.

// The game ID allocator of the factory (+4, 0x2C bytes; ctor sub_489500, dtor sub_489670).
class CGObjIDAllocator
{
public:
    // sub_489500 (__stdcall): the set, then the last ID 0.
    CGObjIDAllocator()
    {
        m_dwLastID = 0;
    }
    // sub_489670 (__stdcall): the set (sub_48AE70).
    ~CGObjIDAllocator() {}

    // sub_489560 (allocator in edi): the next ID after the last one that is not in use (0
    // skipped after 0xFFFFFFFF), taken.
    DWORD Alloc();

public:
    DWORD                       m_dwLastID;     // +00
    stdext::hash_set<DWORD>     m_setID;        // +04 the IDs in use
};

C_ASSERT(sizeof(CGObjIDAllocator) == 0x2C);

class CGObjFactory;
class CDBRecord;
class CGItem;

#define g_pGObjFactory (CSingletonT<CGObjFactory>::ms_pInstance)

// The counters of the dump (+0x30): items, NPCs (NPC, monster, COS), players, structures and
// skill objects.
enum
{
    GOBJ_COUNT_ITEM = 0,
    GOBJ_COUNT_NPC,
    GOBJ_COUNT_PC,
    GOBJ_COUNT_STRUCT,
    GOBJ_COUNT_SKILLOBJ,
    GOBJ_COUNT_KINDS
};

// vftable 0xAE8228 (slot 0: the scalar deleting destructor 0x489650).
class CGObjFactory : public CSingletonT<CGObjFactory>
{
public:
    // CGObjFactory::ctor (0x4895C0, __stdcall): the singleton, the allocator, the counters 0.
    CGObjFactory();
    // sub_4896C0: the allocator, then the singleton is cleared.
    virtual ~CGObjFactory();

    // sub_489720 (factory in eax): the last game ID back to 0; always TRUE.
    BOOL Create();

public:
    CGObjIDAllocator    m_IDAllocator;                  // +04
    int                 m_anCount[GOBJ_COUNT_KINDS];    // +30

public:
    // Former free functions (R4b, CGObjFactory placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObjFactory.
    void ReleaseGameID(DWORD dwGameID);                     // 0x484050
    // sub_485E70 (GObj.cpp, __cdecl): CGObjFactory sub_489730 of g_pGObjFactory (asserted): the
    // object of the record at the place (a player for CLobby: place 0x00010001, its 0x7802
    // packet, nOne 0; the town guard: NULL packet; an open market goods item: its binding option
    // list as pInitData).
    // 0x485E70
    static CGObjChar* CreateNPC(DWORD dwPlace, CDBRecord* pRecord, CMsg* pMsg, void* pInitData,
                                int nOne);
    // 0x489730
    CGItem* CreateItem(void* pSource, DWORD dwPosition, INT_PTR nZero, INT_PTR nZero2, int nOne);
    void CountCreate(CGObj* pObj);                          // 0x4898D0
    void CountRelease(CGObj* pObj);                         // 0x489960
    // sub_489A10 / sub_580AD0: the custom dump and the quest script reset of the server window.
    void Dump();                                            // 0x489A10
    // sub_489DE0 (__stdcall): a new object of the class of the TypeID (from its pool), NULL for a
    // TypeID without a class (asserted).
    static CGObj* __stdcall NewObject(WORD wTypeID);        // 0x489DE0
    // sub_5F7360 (player in eax): the player leaves the game worlds.
    // CGameWorldMgr::OnPCLeave: GameWorldMgr.h.
    // sub_489FC0 (factory, object): the object goes back to the factory; returns its ID, 0 when
    // it was not an object of the factory.
    DWORD Release(CGObj* pObj);                             // 0x489FC0
    int* FindCounter(CGObj* pObj);                          // rewrite helper
};

C_ASSERT(sizeof(CGObjFactory) == 0x44);
