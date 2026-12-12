#pragma once
#include <winsock2.h>
#include <windows.h>
#include <vector>
#include "SR_GameServer/AIState.h"

namespace AI
{

class CTactics;

}  // namespace AI

// vftable 0xAF88D4, 0x1C bytes (made by the allocator of CAIStateManager, ID 17).
class CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN : public CAIState_SPAWN
{
public:
    // CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN::ctor (0x55B090): SPAWN's, then the ID 17.
    CAISTATE_CUSTOM_SPAWN_SUMMON_SHYTAN();

    // ReturnConst_0_6 (0x559C70)
    virtual int Update()                                                        // 3
    {
        return 0;
    }
    // vf30 (0x55B010): IDLE; 1.
    virtual int OnCSNM15(DWORD_PTR dwParam1, DWORD dwParam2);                       // 30
};

// vftable 0xAF9234, 0x1C bytes
class CAIState_PENDING : public CAIState
{
    AI_STATE_PARTS(AI_STATE_PENDING)
public:
    // CAIState_PENDING::ctor (0x53E6E0)
    explicit CAIState_PENDING(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AF40
    virtual int Update();                                                       // 3 0x55AF60
};

// vftable 0xAF93C4, 0x24 bytes
class CAIState_AUTOCOMMAND : public CAIState
{
    AI_STATE_PARTS(AI_STATE_AUTOCOMMAND)
public:
    // CAIState_AUTOCOMMAND::ctor (0x53E8A0)
    explicit CAIState_AUTOCOMMAND(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AEE0
    virtual int Update();                                                       // 3 0x55AF00

public:
    DWORD           m_dw1C;                 // +1C not initialised
    DWORD           m_dw20;                 // +20 not initialised
};

C_ASSERT(sizeof(CAIState_AUTOCOMMAND) == 0x24);

// vftable 0xAF948C, 0x20 bytes
class CAIState_DEAD : public CAIState
{
    AI_STATE_PARTS(AI_STATE_DEAD)
public:
    // CAIState_DEAD::ctor (0x53E980)
    explicit CAIState_DEAD(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AFC0
    virtual int Update();                                                       // 3 0x55AFF0

public:
    DWORD           m_bDeadSkillUsed;       // +1C 0 by Enter, 1 after the dead skill
};

C_ASSERT(sizeof(CAIState_DEAD) == 0x20);
