#pragma once
#include <winsock2.h>
#include <windows.h>
#include <vector>
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE
#include "SR_GameServer/AIState.h"

namespace AI
{

class CTactics;

}  // namespace AI

// vftable 0xAF8BF4, 0x1C bytes
class CAIState_FLEE : public CAIState
{
    AI_STATE_PARTS(AI_STATE_FLEE)
public:
    // CAIState_FLEE::ctor (0x53DFB0)
    explicit CAIState_FLEE(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55A450
    virtual int Update();                                                       // 3 0x55A4A0
    // vf04 (0x55A520): no target; 0.
    virtual int Leave();                                                        // 4
};

// vftable 0xAF8CBC (49 slots), 0x20 bytes
class CAIState_HOMING : public CAIState
{
    AI_STATE_PARTS(AI_STATE_HOMING)
public:
    // CAIState_HOMING::ctor (0x53E090)
    explicit CAIState_HOMING(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55A540
    virtual int Update();                                                       // 3 0x55A690
    // vf48 (0x55A720): the time to walk home is over.
    virtual bool IsHomingTimeOver();                                            // 48

public:
    DWORD           m_dwHomingTime;         // +1C not initialised; the ms to walk home
};

C_ASSERT(sizeof(CAIState_HOMING) == 0x20);

// vftable 0xAF8D84, 0x1C bytes
class CAIState_MOVING : public CAIState
{
    AI_STATE_PARTS(AI_STATE_MOVING)
public:
    // CAIState_MOVING::ctor (0x53E170)
    explicit CAIState_MOVING(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55A730
    virtual int Update();                                                       // 3 0x55A810
};

// vftable 0xAF8FDC, 0x1C bytes
class CAIState_FOLLOW : public CAIState
{
    AI_STATE_PARTS(AI_STATE_FOLLOW)
public:
    // CAIState_FOLLOW::ctor (0x53E410)
    explicit CAIState_FOLLOW(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55A930
    virtual int Update();                                                       // 3 0x55A960
    // vf26 (0x55A9D0): not while the owner moves.
    virtual int OnCSNM28(DWORD_PTR dwParam1, DWORD dwParam2);                       // 26
};

// vftable 0xAF90A4, 0x34 bytes
class CAIState_WATCHOUT : public CAIState
{
    AI_STATE_PARTS(AI_STATE_WATCHOUT)
public:
    // CAIState_WATCHOUT::ctor (0x53E4F0)
    explicit CAIState_WATCHOUT(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AA10
    virtual int Update();                                                       // 3 0x55AA60

public:
    GOBJ_PLACE      m_Place;                // +1C the owner's place at Enter
};

C_ASSERT(sizeof(CAIState_WATCHOUT) == 0x34);

// vftable 0xAF916C, 0x50 bytes
class CAIState_PATROL : public CAIState
{
    AI_STATE_PARTS(AI_STATE_PATROL)
public:
    // CAIState_PATROL::ctor (0x53E5E0)
    explicit CAIState_PATROL(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AA90
    virtual int Update();                                                       // 3 0x55AB30

public:
    BYTE            m_byPlace;              // +1C not initialised; the place walked to (0 / 1)
    BYTE            m_ab1D[3];              // +1D
    GOBJ_PLACE      m_aPlace[2];            // +20 the owner's place and the tactics +16C
};

C_ASSERT(FIELD_OFFSET(CAIState_PATROL, m_aPlace) == 0x20);

C_ASSERT(sizeof(CAIState_PATROL) == 0x50);

// vftable 0xAF92FC, 0x20 bytes
class CAIState_PICKITEM : public CAIState
{
    AI_STATE_PARTS(AI_STATE_PICKITEM)
public:
    // CAIState_PICKITEM::ctor (0x53E7C0)
    explicit CAIState_PICKITEM(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AB70
    virtual int Update();                                                       // 3 0x55AC20
    virtual int Leave();                                                        // 4 0x55AD60
    virtual int OnCSNM28(DWORD_PTR dwParam1, DWORD dwParam2);                       // 26 0x55AEA0

    // sub_55ADB0 (ID in eax, error in edi): the item of the game ID when nobody owns it; NULL
    // with the error 3 (no item) or 0x1812 (owned).
    static CGObj* FindItem(DWORD dwItemID, WORD* pwError);
    // sub_55ADF0 (state in ebx; item ID, error pushed): the 0xB0C5 pick result (2, 8, the
    // error, the pet, the item) to the pet's owner; nothing for item 0.
    void SendPickResult(DWORD dwItemID, int nError);

public:
    DWORD           m_dwItemID;             // +1C not initialised; the item to pick
};

C_ASSERT(sizeof(CAIState_PICKITEM) == 0x20);
