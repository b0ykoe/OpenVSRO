#pragma once

#include <winsock2.h>
#include <windows.h>

class IGObj;
struct sQuestMissionHead;
struct sQuestMission12;

// MissionBase.h: CMissionBase (vftable 0xB3FBAC, 23 slots, 4 bytes: the vftable only) and its
// eleven mission kinds, the mission handlers of the quest missions. One static handler object
// per kind exists (0xD6751C ..); CBasicQuest::SetupMissionHandlers puts their addresses into
// CBasicQuest::m_vecMissionHandler, one per mission of m_vecMission (the same index). The
// handler has no state: every slot gets the mission object (sQuestMissionHead and the mission
// struct of its kind, BasicQuest.h) and the objects of the event.
//
// Slot 1 dispatches the quest events to the event slots (the event pushed again as the third
// argument). The event slots take (mission, object, event, kind, other object) like
// CBasicQuest's; which object is the player depends on the event (event 1: the NPC first, the
// player last; event 6: the monster first, the player last; the others: the player first).
// Their base body (0x91BB70) returns 1.
//
// C124m: declared from the vftables (0xB3EDA4 .. 0xB3F164 / 0xB3FBAC) and the slot bodies. The
// former slot 2 declaration (Slot02(), no arguments) did not match the calls of slot 3 (four
// arguments, retn 10h); it is CheckMission now. The derived classes are declared here (the
// task of C124m) although the plan names BasicQuest.h; their bodies are in BasicQuest.cpp (the
// .obj range 0x915420 .. 0x92CAC0), the CMissionBase bodies in MissionBase.cpp.

// The arguments of the event slots.
#define MISSION_EVENT_ARGS \
    sQuestMissionHead* pMission, IGObj* pObj, int nEvent, int nKind, IGObj* pOther

class CMissionBase
{
public:
    // sub_934DD0 (object in eax; inlined in the dynamic initializers): the vftable only.
    CMissionBase()
    {
    }
    // sub_934E00 (the vftable only; the scalar deleting destructor 0x934DE0 is the compiler's).
    virtual ~CMissionBase()                                                 // 0
    {
    }
    // 1 (vf01 0x934E10): the event to its slot (see the table in MissionBase.cpp); an unknown
    // event is asserted and logged ("UNHANDLED QUEST EVENT!!"), 0.
    virtual int OnEvent(MISSION_EVENT_ARGS);                                // 1
    // 2 (vf02 0x934DB0: 0): the mission state for the player. 1: not done (or no quest data),
    // 2: done now (its bit set in sBasicQuestData::m_byRewardKey, the data saved), 0: done
    // before / the kind does not count it. nArg and dwCode are slot 3's.
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode)                                 // 2
    {
        return 0;
    }
    // 3 (nullsub_8 0x934DC0 in the base): the contents string of the mission sent to the player
    // (the mission, the player, the argument, the code name or -1, 0; CBasicQuest::CheckComplete
    // and the event slots with 0, 0, 0). The kinds return IGObj::UpdateQuestContentsString's
    // result, or the quest data / the flag when they send nothing.
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero)                 // 3
    {
        // nullsub_8 (retn 14h): eax is the caller's; nobody reads it.
        return 0;
    }
    // 4 (vf04 0x91BB70, not dispatched): 1. The same body is the base of slots 5 .. 19 and 22.
    virtual int Slot04(MISSION_EVENT_ARGS) { return 1; }                    // 4
    virtual int OnEvent01(MISSION_EVENT_ARGS) { return 1; }                 // 5 talk to an NPC
    virtual int OnEvent05(MISSION_EVENT_ARGS) { return 1; }                 // 6
    virtual int OnEvent04(MISSION_EVENT_ARGS) { return 1; }                 // 7 a monster killed
    virtual int OnEvent53(MISSION_EVENT_ARGS) { return 1; }                 // 8 a player killed
    virtual int OnEvent06(MISSION_EVENT_ARGS) { return 1; }                 // 9 a monster drops
    virtual int OnEvent09(MISSION_EVENT_ARGS) { return 1; }                 // 10 an item picked up
    virtual int OnEvent07(MISSION_EVENT_ARGS) { return 1; }                 // 11
    virtual int OnEvent08(MISSION_EVENT_ARGS) { return 1; }                 // 12
    virtual int OnEvent10(MISSION_EVENT_ARGS) { return 1; }                 // 13
    virtual int OnEvent11(MISSION_EVENT_ARGS) { return 1; }                 // 14
    virtual int OnEvent14(MISSION_EVENT_ARGS) { return 1; }                 // 15
    virtual int OnEvent15(MISSION_EVENT_ARGS) { return 1; }                 // 16 an item used
    virtual int OnEvent21(MISSION_EVENT_ARGS) { return 1; }                 // 17
    virtual int OnEvent17(MISSION_EVENT_ARGS) { return 1; }                 // 18
    virtual int OnEvent20(MISSION_EVENT_ARGS) { return 1; }                 // 19
    // 20 (vf20 0x935130, retn 0Ch; no caller in the ported code yet): the event quests
    // registered at the monster's reference object (g_mapRefObjEventIDs). A paid one (status 8)
    // gets its m_by08 2 -> 3 (else 0) and is saved; another one running (status 7) gives 0,
    // the mission's own one running 1. 1 at the end; 0 (asserted) without registered events.
    virtual int CheckMobEvents(sQuestMissionHead* pMission, IGObj* pPlayer,
                               IGObj* pMonster);                            // 20
    // 21 (vf21 0x935340, retn 0Ch): 0 when one of those event quests is paid (status 8) with
    // m_by08 3, else 1 (0, asserted, without registered events).
    virtual int CheckMobEventsPaid(sQuestMissionHead* pMission, IGObj* pPlayer,
                                   IGObj* pMonster);                        // 21
    virtual int OnEvent61(MISSION_EVENT_ARGS) { return 1; }                 // 22
};

C_ASSERT(sizeof(CMissionBase) == 4);

// Kind 2 (vftable 0xB3EDA4; sQuestMission2): kill monsters.
class CMissionKillMonster : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91BDB0
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91BE70
    virtual int OnEvent04(MISSION_EVENT_ARGS);                              // 7 0x91BBE0
};

// Kind 12 (vftable 0xB3EE04; sQuestMission12): kill players.
class CMissionKillPlayer : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91C2A0
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91C350
    virtual int OnEvent53(MISSION_EVENT_ARGS);                              // 8 0x91BFF0

    // sub_91C130 (victim in eax, mission in ecx): the victim is one the mission counts (level,
    // country, gender, job, region).
    static BOOL IsTarget(const sQuestMission12* pMission, IGObj* pVictim);
};

// Kind 1 (vftable 0xB3EE64; sQuestMission1): gather an item from monsters.
class CMissionGatherItemFromMonster : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91C7F0
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91C890
    virtual int OnEvent04(MISSION_EVENT_ARGS);                              // 7 0x91C4D0
    virtual int OnEvent06(MISSION_EVENT_ARGS);                              // 9 0x91C660
    virtual int OnEvent09(MISSION_EVENT_ARGS);                              // 10 0x91E030
    virtual int OnEvent15(MISSION_EVENT_ARGS);                              // 16 0x91C750
};

// Kind 3 (vftable 0xB3EEC4; sQuestMission3): deliver items to an NPC (and get items).
class CMissionDeliverItem : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91CEB0
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91CFF0
    virtual int OnEvent01(MISSION_EVENT_ARGS);                              // 5 0x91CA00
};

// Kind 4 (vftable 0xB3EF24; sQuestMission4): gather items given by an NPC.
class CMissionGatherItemFromNpc : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91D140
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91D220
};

// Kind 9 (vftable 0xB3EF84; sQuestMission9): another quest cleared often enough.
class CMissionDifferentQuestClear : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91D370
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91D400
};

// Kind 10 (vftable 0xB3EFE4; sQuestMission10): have an item (changed into).
class CMissionChangeItem : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91D540
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91D5E0
};

// Kind 6 (vftable 0xB3F044; sQuestMission6): talk to an NPC.
class CMissionDialog : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91DA60
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91DAF0
    virtual int OnEvent01(MISSION_EVENT_ARGS);                              // 5 0x91D770
};

// Kind 8 (vftable 0xB3F0A4; sQuestMission8): catch a monster.
class CMissionCatchMonster : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91DC40
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91DD10
};

// Kind 11 (vftable 0xB3F104; sQuestMission11): the time limit.
class CMissionTimeCheck : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91DE60
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91DEE0
};

// Kind 13 (vftable 0xB3F164; sQuestMission13): a talisman (collection book theme) collected.
class CMissionTalismanCollection : public CMissionBase
{
public:
    virtual BYTE CheckMission(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                              DWORD_PTR dwCode);                                // 2 0x91E050
    virtual INT_PTR UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,
                               DWORD_PTR dwCodeName, INT_PTR nZero);                // 3 0x91E110
    // 22 (0x91E030, the body of CMissionGatherItemFromMonster's slot 10: identical code
    // folding).
    virtual int OnEvent61(MISSION_EVENT_ARGS);                              // 22
};

// Template Q013 (QT.tsv): slot 3 of the kinds whose contents carry no count. With the quest data
// and the mission's flag set, the contents string is sent: the quest, the mission number (the
// index + 1), the contents, 1, the count 0, 0, 0, slot 2's result, the argument. The result
// BYTE replaces the low byte of the mission pointer the binary pushes (the stack slot of the
// argument is reused: "mov byte ptr [arg_0], al"). eax: the quest data when it is NULL or the
// flag is 0, else the send's result.
#define MISSION_UPDATE_CONTENTS_FLAG(Class, MissionType, FlagMember)                        \
    INT_PTR Class::UpdateContents(sQuestMissionHead* pMission, IGObj* pPlayer, int nArg,        \
                              DWORD_PTR dwCodeName, INT_PTR nZero)                              \
    {                                                                                       \
        INT_PTR nResult = pPlayer->GetQuestData(pMission->m_dw04);                             \
        if (!nResult)                                                                       \
            return nResult;                                                                 \
        if (!((MissionType*)pMission)->FlagMember)                                          \
            return nResult;                                                                 \
        return SendMissionContents(this, pMission, pPlayer, nArg, dwCodeName, 0);           \
    }

// The send of the slots 3 (rewrite helper, inlined in each): slot 2's state, then the contents
// string with the count (see MISSION_UPDATE_CONTENTS_FLAG). Defined in BasicQuest.cpp.
int SendMissionContents(CMissionBase* pHandler, sQuestMissionHead* pMission, IGObj* pPlayer,
                        int nArg, DWORD_PTR dwCodeName, int nCount);

// The static mission handlers (0xD6751C .. 0xD67544, 4 bytes each; template Q004: the dynamic
// initializers 0x91BB80 .. 0x91DFD0 construct them, the atexit destructors 0xAD7760 ..
// 0xAD7A80 are the compiler's). Defined in BasicQuest.cpp.
extern CMissionKillMonster          g_MissionKillMonster;           // 0xD6751C kind 2
extern CMissionKillPlayer           g_MissionKillPlayer;            // 0xD67520 kind 12
extern CMissionGatherItemFromMonster g_MissionGatherItemFromMonster; // 0xD67524 kind 1
extern CMissionDeliverItem          g_MissionDeliverItem;           // 0xD67528 kind 3
extern CMissionGatherItemFromNpc    g_MissionGatherItemFromNpc;     // 0xD6752C kind 4
extern CMissionDifferentQuestClear  g_MissionDifferentQuestClear;   // 0xD67530 kind 9
extern CMissionChangeItem           g_MissionChangeItem;            // 0xD67534 kind 10
extern CMissionDialog               g_MissionDialog;                // 0xD67538 kind 6
extern CMissionCatchMonster         g_MissionCatchMonster;          // 0xD6753C kind 8
extern CMissionTimeCheck            g_MissionTimeCheck;             // 0xD67540 kind 11
extern CMissionTalismanCollection   g_MissionTalismanCollection;    // 0xD67544 kind 13
