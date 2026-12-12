#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "SR_GameServer/EventHandlers.h"           // CEVENTHandler (COnDead)
#include "SR_GameServer/Quest/IQuest.h"

class CGObjPC;

// The quest / event IDs registered at a reference object (key: the reference object ID; the
// vectors are allocated by CQuestBase::RegisterAtRefObj). The global 0xD25CF4 (C63 fix: not
// 0xD26274, a map CGetHaveQuestID::vf03 reads; 0xD25CF4 is read by CGetHaveQuestID::vf02, chunk
// 71; its static constructor / destructor are not identified yet).
typedef std::map<DWORD, std::vector<DWORD>*> RefObjQuestIDMap;
extern RefObjQuestIDMap g_mapRefObjQuestIDs;
// The events registered at a monster reference object (CSummonScrollEvent::RegisterAtMob; read
// by CGetHaveQuestID::vf00, chunk 71, and CMissionBase::vf20, chunk 68). The global 0xD24E84
// (its static constructor / destructor are not identified yet).
extern RefObjQuestIDMap g_mapRefObjEventIDs;

// QuestBase.h: CQuestBase (vftable 0xB2A7FC, 20 slots, 0x30 bytes), the base of the quest and
// event objects of the quest scripts (CBasicQuest / CQuestAType, CNormalEvent / CEventAType and
// the CQEV_* objects). The quest manager keeps them by ID (QuestManager.h). Slots 2, 3, 4 and 17
// are pure. The class has no virtual destructor; CNormalEvent adds one at slot 20.
//
// The slots with an "already" body are the folded one-line functions of the binary (slot 0
// 0x9856E0, 1 0x559000, 13 / 14 / 16 0x9371F0, 15 0x66B100, 18 0x677A00, 19 0x5ECFD0) and the
// getters 0x871B80 .. 0x871BE0.

class CQuestBase : public IQuest
{
public:
    // sub_871AE0 (chunk 88; the name in edx, the object pushed): the code name, +0x20 / +0x24
    // zero, +0x28 1, the four BYTEs zero.
    explicit CQuestBase(const char* pszCodeName);
    // The destructor (sub_88B0C0, the string only) is the compiler's; not virtual.

    // CBasicQuest::vf79 (0x926B20; BasicQuest.cpp). The same code is a slot of several
    // classes (CNormalEvent 27 0x92E9A0, CQNO_WC_SOLDIER_SO_1 24 0x89A3F0, CSummonScrollEvent
    // 25 0x934B20, CQSP_ALL_POTION_1 / 2 / 3 21 0x88B490 / 0x88CF70 / 0x88EAF0); those slots
    // call this. m_dwID is added to the IDs of the reference object of the code name in
    // g_mapRefObjQuestIDs (a new vector for its first ID); TRUE. Without such an object
    // BSAssertFail, FALSE.
    int RegisterAtRefObj(const char* pszCodeName);

    // 0 (mov eax, 1 / ret 8).
    virtual int Slot00(DWORD dwArg1, DWORD dwArg2)
    {
        return 1;
    }
    // 1 (xor eax, eax / ret 8): TRUE when the object takes the raise (item use: player, item).
    virtual int CheckRaise(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
    {
        return 0;
    }
    // 2: the event raise: the first object of the event, the event ID, the kind and the player
    // (the quest manager pushes them; CNormalEvent::RaiseEvent dispatches on the event ID).
    virtual INT_PTR RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind, DWORD_PTR dwPlayer) =
        0;  // 2
    // 3: the object was accepted by the player.
    virtual INT_PTR OnAccepted(CGObjPC* pPC) = 0;                               // 3
    // 4: the object is taken down (CNormalEvent::Uninitialize).
    virtual int Slot04() = 0;                                               // 4
    // 5 (0x871B80): the code name.
    virtual const char* GetName()
    {
        return m_strCodeName.c_str();
    }
    // 6 (0x871B90): +0x20.
    virtual DWORD GetID()
    {
        return m_dwID;
    }
    // 7 (Obj::GetField_0x9 0x871BA0): +0x24.
    virtual int IsAutoQuest()
    {
        return m_nAutoQuest;
    }
    // 8 (Obj::GetField_0xA 0x823DB0): +0x28.
    virtual int GetMinLevel()
    {
        return m_nMinLevel;
    }
    // 9 .. 12 (0x871BB0 .. 0x871BE0): the BYTEs +0x2C .. +0x2F.
    virtual BYTE IsEvent()
    {
        return m_byEvent;
    }
    virtual BYTE Slot10()
    {
        return m_by2D;
    }
    virtual BYTE Slot11()
    {
        return m_by2E;
    }
    // 12: 1 for an event every kill / pick is shared for (g_vecGlobalEventID).
    virtual BYTE IsGlobalEvent()
    {
        return m_byGlobalEvent;
    }
    // 13 / 14: the script data of the quest was reloaded (ID, code name).
    virtual void OnScriptReset13(DWORD dwID, const char* pszCodeName)
    {
    }
    virtual void OnScriptReset14(DWORD dwID, const char* pszCodeName)
    {
    }
    virtual void Slot15()
    {
    }
    // 16: a value for the slot of an object (CNormalEvent: the first NPC handler). The base
    // (0x9371F0, ret 8) does not set eax; 0 here.
    virtual int Slot16(DWORD dwValue, DWORD dwObj)
    {
        return 0;
    }
    // 17: the set-up of the object after its script ran (CNormalEvent::Initialize).
    virtual int Slot17() = 0;                                               // 17
    // 18 (mov eax, 1 / ret 4): the set-up from a script (CNormalEvent: chunk 74).
    virtual int Slot18(const char* pszArg)
    {
        return 1;
    }
    // 19 (mov eax, 1 / ret).
    virtual int Slot19()
    {
        return 1;
    }

    std::string m_strCodeName;      // +04
    DWORD       m_dwID;             // +20
    int         m_nAutoQuest;       // +24
    int         m_nMinLevel;        // +28 1
    BYTE        m_byEvent;          // +2C
    BYTE        m_by2D;             // +2D
    BYTE        m_by2E;             // +2E
    BYTE        m_byGlobalEvent;    // +2F
};

C_ASSERT(FIELD_OFFSET(CQuestBase, m_strCodeName) == 0x04);
C_ASSERT(FIELD_OFFSET(CQuestBase, m_dwID) == 0x20);
C_ASSERT(FIELD_OFFSET(CQuestBase, m_byGlobalEvent) == 0x2F);
C_ASSERT(sizeof(CQuestBase) == 0x30);

// ---------------------------------------------------------------------------------------------
// C124: the quest script functions of 0x869D70 .. 0x86D7C0 (QuestBase.cpp; sub_8706B0, chunk
// 126, registers them into the quest script state under the names below). They fill the script
// block of g_pQuestScriptData (NormalEvent.h) or act on its player. LuaSetRealTime and
// LuaTerminateQuestMenu are declared in QuestScriptLua.h.
struct lua_State;

int LuaSetAchievedPoint(lua_State* L);                  // 0x869D70
int LuaSetAchievedSkillPont(lua_State* L);              // 0x869DC0
int LuaSetHwanLevel(lua_State* L);                      // 0x869E00
int LuaSetJobTypeStartCondition(lua_State* L);          // 0x869E40
int LuaSetRaceStartCodition(lua_State* L);              // 0x869EF0
int LuaSetStartCodition(lua_State* L);                  // 0x869F90
int LuaSetOtherStartCondition(lua_State* L);            // 0x86A100
int LuaSetAchievementLimit(lua_State* L);               // 0x86A180
int LuaSetStartMethod(lua_State* L);                    // 0x86A1C0
int LuaInsertMissionOrCompleteNpc(lua_State* L);        // 0x86A280
int LuaInsertQuestNeedItem(lua_State* L);               // 0x86A340
int LuaInsertDependancyQuestsOneClear(lua_State* L);    // 0x86A400
int LuaInsertDependancyQuests(lua_State* L);            // 0x86A500
int LuaSetMissionDataSize(lua_State* L);                // 0x86A600
int LuaGetQuestID(lua_State* L);                        // 0x86A6D0
int LuaSetWorldConfig(lua_State* L);                    // 0x86A710
int LuaGetNameQuestID(lua_State* L);                    // 0x86A960
int LuaSetMissionDifferentQuestData(lua_State* L);      // 0x86AA20
int LuaSetDeliverMissionData(lua_State* L);             // 0x86AB00
int LuaSetDeliverMissionData_EX(lua_State* L);          // 0x86ACB0
int LuaInsertMissionNPC(lua_State* L);                  // 0x86B090
int LuaGetQuestAchievementCount(lua_State* L);          // 0x86B150
int LuaSetLimitTimeStartCondition(lua_State* L);        // 0x86B1B0
int LuaSetDifferentString(lua_State* L);                // 0x86B200
int LuaSetCollectionItemMissionData_EX(lua_State* L);   // 0x86B260
int LuaSetDependencyQuestCount(lua_State* L);           // 0x86B590
int LuaSetDayOrNight(lua_State* L);                     // 0x86B620
int LuaStartDayLimit(lua_State* L);                     // 0x86B670
int LuaGetStep(lua_State* L);                           // 0x86B6C0
int LuaSetMissionData_EX(lua_State* L);                 // 0x86B710
int LuaQuestGiveEventPoint_EXP_Gold(lua_State* L);      // 0x86B910
int LuaSetTalismanMissionData(lua_State* L);            // 0x86BA20
int LuaSetDivideType(lua_State* L);                     // 0x86BB20
int LuaSetDialLogMissionData(lua_State* L);             // 0x86BB80
int LuaSetKillPlayerMissionData(lua_State* L);          // 0x86BC80
int LuaSetCollectionItemMissionData(lua_State* L);      // 0x86BF20
int LuaSetMissionData(lua_State* L);                    // 0x86C0F0
int LuaSetMissionCompleteNum(lua_State* L);             // 0x86C2A0
int LuaSetAchievedItem(lua_State* L);                   // 0x86C2E0
int LuaQuestInsertNpc(lua_State* L);                    // 0x86C430
int InsertQuestMenuStringList(lua_State* L);            // 0x86C4B0
int LuaInsertQuest(lua_State* L);                       // 0x86C9B0
int LuaGetQuestCurPage(lua_State* L);                   // 0x86CB50
int LuaSaveLocalQuestNow(lua_State* L);                 // 0x86CB90
int LuaSaveQuestNow(lua_State* L);                      // 0x86CBE0
int LuaSendQuestEventMessage(lua_State* L);             // 0x86CCD0
int LuaQuestShowMenu(lua_State* L);                     // 0x86CD10
int LuaQuestShowMenuCommon(lua_State* L);               // 0x86CE00
int LuaQuestShowRewardWindow(lua_State* L);             // 0x86CFB0
int LuaInsertQuestFunctionStringList(lua_State* L);     // 0x86D090
int LuaGetJobState(lua_State* L);                       // 0x86D290
int LuaCheckEntranceCondition(lua_State* L);            // 0x86D2E0
int LuaSetInstanceWorldConfig(lua_State* L);            // 0x86D3A0
int LuaGetMenuResponse(lua_State* L);                   // 0x86D6C0 (also LuaGetQuestMenuResponse)
int LuaQuestSetDeleteHandler(lua_State* L);             // 0x86D700
int LuaQuestSetStartHandler(lua_State* L);              // 0x86D7C0

// ---------------------------------------------------------------------------------------------
// C126: the quest script functions of 0x86F450 .. 0x870530 (QuestBase.cpp), the reset of the
// script data and the registration sub_8706B0.
int LuaSetOrgUpdateTimeLimit(lua_State* L);             // 0x86F450
int LuaForceComplete(lua_State* L);                     // 0x86F500
int LuaQuestChk(lua_State* L);                          // 0x86F6C0
int LuaSetUpdateQuestTimeLimit(lua_State* L);           // 0x86F9B0
int LuaLocalTimer(lua_State* L);                        // 0x86FAB0
int LuaSetPayStep(lua_State* L);                        // 0x86FBA0
int LuaEnablePayQuestItem(lua_State* L);                // 0x86FC10
int LuaDelItemEXT(lua_State* L);                        // 0x86FCD0
int LuaPayQuest(lua_State* L);                          // 0x86FDF0
int LuaSendAchieveMessage(lua_State* L);                // 0x86FEB0
int LuaFindCharName(lua_State* L);                      // 0x86FF60
int LuaIndeonAllUserRelease(lua_State* L);              // 0x870020
int LuaIndeonRelease(lua_State* L);                     // 0x870180 (IDA NoOp_14)
int LuaIndeonInitializeData(lua_State* L);              // 0x8701A0
int LuaSetStep(lua_State* L);                           // 0x870330
int LuaSetupCompleteProviso(lua_State* L);              // 0x8703A0
int LuaSetQuestCurPage(lua_State* L);                   // 0x8704E0
int LuaSetDisableQuest(lua_State* L);                   // 0x870530

// The quest script functions of 0x86D8F0 .. 0x86F680 (C129: QuestBase.cpp; still Provided by
// chunk 136: LuaFixEventRegister; LuaCloseInstanceDungeonInQuest ported in the build phase;
// registered by sub_8706B0 under these names). One body
// serves several names: 0x86EDA0 (LuaGetQuestStep, LuaGetElapsedTime, LuaGetNextSpawnObjTime,
// LuaGetNextEventTime, LuaGetLastTime) and 0x86EE50 (LuaSetEventNextTime,
// LuaSetNextSpawnObjTime, LuaSetLastTime, LuaSetElapsedTime).
int LuaGetCurRegionID(lua_State* L);                    // 0x86D8F0
int LuaCmpCodeName(lua_State* L);                       // 0x86D990
int LuaQuestAddItem_EXT(lua_State* L);                  // 0x86DA50
int LuaGoInstanceDungeonInQuest(lua_State* L);          // 0x86DC30
int LuaPrepareQuestData(lua_State* L);                  // 0x86DCD0
int LuaSaveCurPosAsLastTelPosition(lua_State* L);       // 0x86DD70
int LuabSetPayQuest(lua_State* L);                      // 0x86DD90
int LuaGObjAppearedInSight(lua_State* L);               // 0x86DEB0
int LuaGetWorldID(lua_State* L);                        // 0x86DF70
int LuaGetInsDungeon(lua_State* L);                     // 0x86DFC0
int LuaGetTeleportState(lua_State* L);                  // 0x86E010
int LuaCheckQuestAchieveCondition(lua_State* L);        // 0x86E060
int LuaSetAbortQuest(lua_State* L);                     // 0x86E120
int LuaGetQuestStatus(lua_State* L);                    // 0x86E2A0
int LuaQuestStart(lua_State* L);                        // 0x86E310
int LuaInQuireSameItem(lua_State* L);                   // 0x86E3E0
int LuaEventRegister(lua_State* L);                     // 0x86E4A0
int LuaFixEventRegister(lua_State* L);                  // 0x86E5F0
int LuaQuestTimeSet(lua_State* L);                      // 0x86EC70
int LuaIndeonUpdateInitializeData(lua_State* L);        // 0x86ED20
int LuaGetQuestStep(lua_State* L);                      // 0x86EDA0
int LuaGetTickCount(lua_State* L);                      // 0x86EE00
int LuaSetEventNextTime(lua_State* L);                  // 0x86EE50
int LuaSetQuestStep(lua_State* L);                      // 0x86EEE0
int LuaMobSpawn(lua_State* L);                          // 0x86EF50
int LuaCloseInstanceDungeonInQuest(lua_State* L);       // 0x86F680

// sub_870590 (__cdecl; the quest manager before a quest script, SkillGlobal.cpp declares it):
// the members of the quest script block a script sets back to 0 (the flags, the start
// conditions, the per-mission counts, the dependency list, the quest list count). 0.
int QuestScriptData_Reset();
// sub_8706B0 (__cdecl): every quest script function registered into the quest scripts' state
// (CScriptState::Register, 111 names in the binary's order). The last Register result.
bool QuestScript_RegisterFunctions();

// COnDead (vftable 0xB1395C, 2 slots; QuestBase.cpp): the quest script handler of the event
// "dead" of the quest 346 (its constructor / registration are not ported yet).
class CGameEventArg;

class COnDead : public CEVENTHandler
{
public:
    // 1 (vf01 0x869640): the object and the player of the event (two DWORDs) into the quest
    // script block, then "HandlerOnDead_<quest 346's name>()" run in the quest scripts' state (a
    // failure asserts). 0. The search of g_vecBasicQuest for the quest 346 has no use.
    virtual int Handle(CGameEventArg* pArg);
};

// COnSetupQuest (vftable 0xB1398C, 2 slots; QuestBase.cpp): the quest script handler of the
// global event 17 (setup quest) that LuaEventRegister adds (new'd with 0x24 bytes).
class COnSetupQuest : public CEVENTHandler
{
public:
    // 1 (vf01 0x8699A0): {object, quest ID}: 2 for another quest than 346; else
    // "HandlerSetupQuest_<quest 346's name>(<the object's game world ID>)" run in the quest
    // scripts' state with the block's quest ID 346 and player = the object (a failure
    // asserts). 0. The search of g_vecBasicQuest for the quest 346 has no use.
    virtual int Handle(CGameEventArg* pArg);
};

// The quest script handlers LuaFixEventRegister (sub_86E5F0) adds to the player (C136; new'd
// with 0x24 bytes, constructors inlined: CEVENTHandler + the vftable; QuestBase.cpp).

// COnEnterWorld (vftable 0xB13980): kind 0, event 3 of the player's handlers.
class COnEnterWorld : public CEVENTHandler
{
public:
    // 1 (vf01 0x8698C0): {player}: "HandlerOnEnterWorld_<quest 346's name>(<the player's game
    // world ID>)" run in the quest scripts' state (the result not tested) with the block's
    // player and m_dwHandlers = this handler's table; the handler unlinks itself. 0.
    virtual int Handle(CGameEventArg* pArg);
};

// COnInstanceInvitaionAnswered (vftable 0xB13944): kind 1, event 24 of the player's handlers.
class COnInstanceInvitaionAnswered : public CEVENTHandler
{
public:
    // 1 (ReturnConst_0_4 0x537ED0, folded; defined in QuestBase.cpp): 0, the argument is not
    // read.
    virtual int Handle(CGameEventArg* pArg);
};

// COnUpdate (vftable 0xB13968): kind 0, event 19 of the player's world layer handlers.
class COnUpdate : public CEVENTHandler
{
public:
    // 1 (vf01 0x869740): {player}: 2 without one; else "HandlerOnUpdate_<quest 346's name>()"
    // run in the quest scripts' state with the block's player (a failure asserts). 0. The
    // search of g_vecBasicQuest for the quest 346 has no use.
    virtual int Handle(CGameEventArg* pArg);
};

// COnLeaveWorld (vftable 0xB13974): kind 0, event 4 of the player's handlers.
class COnLeaveWorld : public CEVENTHandler
{
public:
    // 1 (vf01 0x869840): {player}: with the world layer value "QNO_CH_HWAN_1_1_Step" at most 4
    // the quest 346's m_bStarted cleared (with quest data; saved); the handler unlinks itself. 0.
    virtual int Handle(CGameEventArg* pArg);
};

// COnEventZoneEntered (vftable 0xB13950, 2 slots; C127): a quest script handler of the event
// "zone entered" (its constructor / registration are not ported yet).
class COnEventZoneEntered : public CEVENTHandler
{
public:
    // 1 (ReturnConst_3 0x8DBAA0, QNO_TQ_STONEBOARD_4.cpp by address; identical code folding with
    // slot 1 of QNO_CH_HWAN_1_1 / 1_5 / 2_1 / 2_5::OnEventZoneEntered and
    // QNO_EU_HWAN_1_1::OnEventZoneEntered): 3, the argument is not read.
    virtual int Handle(CGameEventArg* pArg);
};
