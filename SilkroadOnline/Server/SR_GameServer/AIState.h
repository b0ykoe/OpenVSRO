#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE

namespace AI
{

class CTactics;

}  // namespace AI

// AIState.h: the states of the AI of a monster (CAIState and its 16 kinds). AI::CTactics owns
// one state of every kind (m_vecState, index = state ID) and runs the current one: Enter when it
// becomes current, Update every pass, Leave when another one takes over, the events in between.
// The custom states (IDs from 16 on, e.g. CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN) come from the
// allocators of CAIStateManager (AIStateManager.h) and replace a state of the tactics while it
// runs.
//
// Two event channels reach a state:
// - OnEvent (slot 5): the command source events (CSNM) the game objects send through
//   AI::CTactics::OnEvent; each one goes to one handler slot (OnCSNM<event>).
// - OnAIEvent (slot 36): the AI events 33 .. 43 the states raise themselves, mostly from
//   Update; each one goes to slot 37 .. 47 (OnAIEvent<event>). 2 means the state changed.
//
// The slots of CAIState are in AIState.cpp, the constructors and the slots of the kinds in
// AIStates.cpp.

enum AI_STATE_ID
{
    AI_STATE_SPAWN          = 0,
    AI_STATE_IDLE           = 1,
    AI_STATE_WANDER         = 2,
    AI_STATE_BATTLE         = 3,
    AI_STATE_FLEE           = 4,
    AI_STATE_HOMING         = 5,
    AI_STATE_MOVING         = 6,
    AI_STATE_EMOTION        = 7,
    AI_STATE_HOLDON         = 8,
    AI_STATE_FOLLOW         = 9,
    AI_STATE_WATCHOUT       = 10,
    AI_STATE_PATROL         = 11,
    AI_STATE_AUTOCOMMAND    = 12,
    AI_STATE_PICKITEM       = 13,
    AI_STATE_PENDING        = 14,
    AI_STATE_DEAD           = 15,
    AI_STATE_COUNT          = 16,       // the size of the state tables of AI::CTactics

    // The custom states (CAIStateManager, allocator index ID - 16).
    AI_STATE_CUSTOM_FIRST               = 16,
    AI_STATE_CUSTOM_SPAWN_SUMMON_SHYTAN = 17,
};

// ---------------------------------------------------------------------------------------------
// CAIState (vftable 0xAF86D4, 48 slots, 0x1C bytes)

class CAIState
{
public:
    // sub_558B30 (in eax; the element constructor of the custom states): no tactics, +0C / +10
    // 0, the next state IDLE.
    CAIState();
    // sub_558B50 (state in eax, tactics in ecx): the same with the tactics. The state ID (+08)
    // and the duration (+14) are left to the kinds.
    explicit CAIState(AI::CTactics* pTactics);
    // CAIState::scalar_deleting_dtor (0x53DB70, the code of CTrigger's): only the vtable.
    virtual ~CAIState() {}                                                      // 0

    // The state ID (AI_STATE_*; CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN answers SPAWN's 0).
    virtual WORD GetStateID() = 0;                                              // 1

    // vf02 (0x558B70): the start time is now, no duration; 0. Below 0 the tactics falls back to
    // IDLE.
    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                          // 2
    // vf03 (0x558B90): -1 when the duration is over, 0 otherwise.
    virtual int Update();                                                       // 3
    // ReturnConst_0_6 (0x559C70)
    virtual int Leave()                                                         // 4
    {
        return 0;
    }
    // vf05 (0x558BB0): the command source events 0, 2, 4 .. 6, 8 .. 31 to their handlers (the
    // others are asserted; 0).
    virtual int OnEvent(int nEvent, DWORD_PTR dwParam1, DWORD dwParam2);            // 5

    // The handlers of OnEvent (the CSNM event in the name). 1 when the event was taken (some
    // senders test for it).
    // vf06 (0x558EA0): attacked (param 1: the attack, game ID first, the aggro +08).
    virtual int OnCSNM02(DWORD_PTR dwParam1, DWORD dwParam2);                       // 6
    // vf07 (0x558F20): the owner died (param 2: the kind; from 2 on the nest is told).
    virtual int OnCSNM00(DWORD_PTR dwParam1, DWORD dwParam2);                       // 7
    // vf08 (0x558F70): the summon skill timer (param 1: the interval, -1: due now).
    virtual int OnCSNM04(DWORD_PTR dwParam1, DWORD dwParam2);                       // 8
    // ReturnConst_0_5 (0x559000)
    virtual int OnCSNM05(DWORD_PTR dwParam1, DWORD dwParam2)                        // 9
    {
        return 0;
    }
    // ReturnConst_0_5 (0x559000): the owner started to move.
    virtual int OnCSNM06(DWORD_PTR dwParam1, DWORD dwParam2)                        // 10
    {
        return 0;
    }
    // vf11 (0x559010): the owner stopped; 1 when it is stuck (AI event 40 changed the state).
    virtual int OnCSNM08(DWORD_PTR dwParam1, DWORD dwParam2);                       // 11
    // vf12 (0x559140) / vf13 (0x559190): a COS lost / got its owner.
    virtual int OnCSNM09(DWORD_PTR dwParam1, DWORD dwParam2);                       // 12
    virtual int OnCSNM10(DWORD_PTR dwParam1, DWORD dwParam2);                       // 13
    // vf14 (0x5591B0): a leader (param 1: kind BYTE, game ID +04).
    virtual int OnCSNM11(DWORD_PTR dwParam1, DWORD dwParam2);                       // 14
    // vf15 (0x559260): the leader (param 1: its game ID) left.
    virtual int OnCSNM12(DWORD_PTR dwParam1, DWORD dwParam2);                       // 15
    // vf16 (0x5592B0): the owner changed its block (param 1).
    virtual int OnCSNM13(DWORD_PTR dwParam1, DWORD dwParam2);                       // 16
    // vf17 (0x559310): an auto command failed (param 1: sAutoCommand*, param 2: the error).
    virtual int OnCSNM16(DWORD_PTR dwParam1, DWORD dwParam2);                       // 17
    // vf18 (0x559450): an auto command was queued.
    virtual int OnCSNM17(DWORD_PTR dwParam1, DWORD dwParam2);                       // 18
    // vf19 (0x559470): a gold pet attacks (param 1: the target ID).
    virtual int OnCSNM18(DWORD_PTR dwParam1, DWORD dwParam2);                       // 19
    // vf20 (0x5594F0): move to a place (param 1: GOBJ_PLACE*).
    virtual int OnCSNM22(DWORD_PTR dwParam1, DWORD dwParam2);                       // 20
    // vf21 (0x559580) / vf22 (0x5595A0): follow / watch out.
    virtual int OnCSNM23(DWORD_PTR dwParam1, DWORD dwParam2);                       // 21
    virtual int OnCSNM24(DWORD_PTR dwParam1, DWORD dwParam2);                       // 22
    // vf23 (0x5595C0): attack (param 1: the target ID).
    virtual int OnCSNM25(DWORD_PTR dwParam1, DWORD dwParam2);                       // 23
    // vf24 (0x559600): hold on.
    virtual int OnCSNM26(DWORD_PTR dwParam1, DWORD dwParam2);                       // 24
    // vf25 (0x559620): patrol to a place (param 1: GOBJ_PLACE*).
    virtual int OnCSNM27(DWORD_PTR dwParam1, DWORD dwParam2);                       // 25
    // vf26 (0x559670): pick an item (param 1: its game ID).
    virtual int OnCSNM28(DWORD_PTR dwParam1, DWORD dwParam2);                       // 26
    // vf27 (0x5596A0): the 0x3091 command.
    virtual int OnCSNM29(DWORD_PTR dwParam1, DWORD dwParam2);                       // 27
    // vf28 (0x5594C0): an attack was refused.
    virtual int OnCSNM19(DWORD_PTR dwParam1, DWORD dwParam2);                       // 28
    // vf29 (0x559BB0): attacked, seen by the AI (param 1: the attack, game ID first).
    virtual int OnCSNM14(DWORD_PTR dwParam1, DWORD dwParam2);                       // 29
    // vf30 (0x5592D0): "CAIState::OnCSNM_Activate_AI" in its log.
    virtual int OnCSNM15(DWORD_PTR dwParam1, DWORD dwParam2);                       // 30
    // vf31 (0x5596F0): the target (param 1); not reached through OnEvent.
    virtual int SetTarget(DWORD_PTR dwParam1, DWORD dwParam2);                      // 31
    // vf32 (0x559710) / vf33 (0x559760): an abnormal state started (param 1: its kind, param
    // 2: the caster for kind 9) / ended.
    virtual int OnCSNM20(DWORD_PTR dwParam1, DWORD dwParam2);                       // 32
    virtual int OnCSNM21(DWORD_PTR dwParam1, DWORD dwParam2);                       // 33
    // vf34 (0x559770) / vf35 (0x559790): the AI was switched on / off.
    virtual int OnCSNM30(DWORD_PTR dwParam1, DWORD dwParam2);                       // 34
    virtual int OnCSNM31(DWORD_PTR dwParam1, DWORD dwParam2);                       // 35

    // vf36 (0x5597B0): the AI events 33 .. 43 to slots 37 .. 47 (others asserted; 0).
    virtual int OnAIEvent(WORD wEvent, DWORD dwParam1, DWORD dwParam2);         // 36
    // 0x5599A0 (slots 37 / 39 / 40 / 41 / 43): back to IDLE; 2.
    virtual int OnAIEvent33(DWORD dwParam1, DWORD dwParam2);                    // 37
    // vf38 (0x559900): a valid target within the pursuit range: BATTLE (2).
    virtual int OnAIEvent34(DWORD dwParam1, DWORD dwParam2);                    // 38
    virtual int OnAIEvent35(DWORD dwParam1, DWORD dwParam2);                    // 39
    virtual int OnAIEvent36(DWORD dwParam1, DWORD dwParam2);                    // 40
    virtual int OnAIEvent37(DWORD dwParam1, DWORD dwParam2);                    // 41
    // vf42 (0x559980): HOMING; 2.
    virtual int OnAIEvent38(DWORD dwParam1, DWORD dwParam2);                    // 42
    virtual int OnAIEvent39(DWORD dwParam1, DWORD dwParam2);                    // 43
    // vf44 (0x5599C0): a pet or mercenary warps to its leader, others leave the nest; IDLE.
    virtual int OnAIEvent40(DWORD dwParam1, DWORD dwParam2);                    // 44
    // vf45 (0x559A80): a monster that cannot move forgets its skill target.
    virtual int OnAIEvent41(DWORD dwParam1, DWORD dwParam2);                    // 45
    // vf46 (0x559AD0): param 1 (BYTE) 1: IDLE; 2 / 3: the run mode command.
    virtual int OnAIEvent42(DWORD dwParam1, DWORD dwParam2);                    // 46
    // vf47 (0x559B80): param 1 (BYTE) 0: FOLLOW.
    virtual int OnAIEvent43(DWORD dwParam1, DWORD dwParam2);                    // 47

public:
    AI::CTactics*   m_pTactics;             // +04
    WORD            m_wStateID;             // +08 set by the kinds
    WORD            m_w0A;                  // +0A
    DWORD           m_dw0C;                 // +0C
    DWORD           m_dwStartTime;          // +10 the AI tick of Enter
    DWORD           m_dwDuration;           // +14 0: no limit
    DWORD           m_dwNextState;          // +18 the state to go back to (IDLE)

public:
    // Former free functions (R4b, CAIState placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    int UpdateIdle();                                       // 0x55A8B0
};

C_ASSERT(FIELD_OFFSET(CAIState, m_wStateID) == 0x08);

C_ASSERT(FIELD_OFFSET(CAIState, m_dwNextState) == 0x18);

C_ASSERT(sizeof(CAIState) == 0x1C);

// The step every kind shares: the constructor stores the state ID after the base, slot 1
// returns it (CAIState_SPAWN::vf01 0x53DC40, ReturnConst_1_2 0x506380 for IDLE, the other
// vf01 functions 0x53DE50 .. 0x53E9E0).
// The state ID of a kind (the RTTI has no class between a kind and CAIState): each constructor
// stores it in m_wStateID, slot 1 returns it.
#define AI_STATE_PARTS(STATE_ID)                                                            \
public:                                                                                     \
    virtual WORD GetStateID()  /* 1 */                                                      \
    {                                                                                       \
        return STATE_ID;                                                                    \
    }

// ---------------------------------------------------------------------------------------------
// The kinds (vftables 0xAF880C .. 0xAF948C): the slots listed below, the others are CAIState's.

// vftable 0xAF880C, 0x1C bytes
class CAIState_SPAWN : public CAIState
{
    AI_STATE_PARTS(AI_STATE_SPAWN)
public:
    // CAIState_SPAWN::ctor_2 (0x55B030): CAIState's sub_558B30, then the ID.
    CAIState_SPAWN()
    {
        m_wStateID = AI_STATE_SPAWN;
    }
    // CAIState_SPAWN::ctor (0x53DB90)
    explicit CAIState_SPAWN(AI::CTactics* pTactics);

    // vf02 (0x559C00): -1 without a reference tactics or with its flag 8; the skill commands.
    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                          // 2
    // vf03 (0x559C40): after 3 s the AI event 33.
    virtual int Update();                                                       // 3
};

typedef std::vector<CAIState*> AIStateVector;
