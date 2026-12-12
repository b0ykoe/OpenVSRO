#pragma once
#include <winsock2.h>
#include <windows.h>
#include <vector>
#include "SR_GameServer/AIState.h"

namespace AI
{

class CTactics;

}  // namespace AI

// vftable 0xAF899C, 0x1C bytes
class CAIState_IDLE : public CAIState
{
    AI_STATE_PARTS(AI_STATE_IDLE)
public:
    // CAIState_IDLE::ctor (0x53DD20)
    explicit CAIState_IDLE(AI::CTactics* pTactics);

    // vf02 (0x559C80): a random duration, no target; a monster out of its home radius goes home
    // (AI event 38).
    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                          // 2
    // sub_55A8B0 (also EMOTION's): the scan (action 4) and action 8; AI event 33 when over.
    virtual int Update();                                                       // 3
    // vf41 (0x559CF0): WANDER at random (never for mercenaries, some pets, a COS whose owner
    // rides, siege objects), else IDLE again; 2.
    virtual int OnAIEvent37(DWORD dwParam1, DWORD dwParam2);                    // 41
};

// vftable 0xAF8A64, 0x1C bytes
class CAIState_WANDER : public CAIState
{
    AI_STATE_PARTS(AI_STATE_WANDER)
public:
    // CAIState_WANDER::ctor (0x53DDF0)
    explicit CAIState_WANDER(AI::CTactics* pTactics);

    // vf02 (0x559DF0): -1 for an owner that cannot move or a COS that is no mercenary; a
    // random step.
    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                          // 2
    // vf03 (0x559EB0)
    virtual int Update();                                                       // 3
    // vf11 (0x559F70): CAIState's; IDLE when it did not take the event.
    virtual int OnCSNM08(DWORD_PTR dwParam1, DWORD dwParam2);                       // 11
};

// vftable 0xAF8B2C, 0x1C bytes
class CAIState_BATTLE : public CAIState
{
    AI_STATE_PARTS(AI_STATE_BATTLE)
public:
    // CAIState_BATTLE::ctor (0x53DED0)
    explicit CAIState_BATTLE(AI::CTactics* pTactics);

    // vf02 (0x559FB0): the battle timers 3 / 4 / 5, the turn sign, the nearest monsters.
    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);                          // 2
    // vf03 (0x55A090)
    virtual int Update();                                                       // 3
    // vf04 (0x55A240): out of the squad; 0.
    virtual int Leave();                                                        // 4
    // vf06 (0x55A2E0)
    virtual int OnCSNM02(DWORD_PTR dwParam1, DWORD dwParam2);                       // 6
    // ReturnConst_0_5 (0x559000)
    virtual int OnCSNM18(DWORD_PTR dwParam1, DWORD dwParam2)                        // 19
    {
        return 0;
    }
    // vf23 (0x55A360)
    virtual int OnCSNM25(DWORD_PTR dwParam1, DWORD dwParam2);                       // 23
    // ReturnConst_0_5 (0x559000)
    virtual int OnCSNM29(DWORD_PTR dwParam1, DWORD dwParam2)                        // 27
    {
        return 0;
    }
    // vf29 (0x55A320)
    virtual int OnCSNM14(DWORD_PTR dwParam1, DWORD dwParam2);                       // 29
    // vf32 (0x55A390)
    virtual int OnCSNM20(DWORD_PTR dwParam1, DWORD dwParam2);                       // 32
    // vf44 (0x55A250): the reference tactics kind 2 warps to the target; 2.
    virtual int OnAIEvent40(DWORD dwParam1, DWORD dwParam2);                    // 44
};
