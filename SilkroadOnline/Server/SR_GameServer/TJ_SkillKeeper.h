#pragma once

#include "BSLib/ChunkAllocator.h"
#include "ServerFramework/Trigger.h"            // ServerFramework::CClassTrigger
#include "SR_GameServer/TimedJob.h"

// ---------------------------------------------------------------------------------------------
// CTJ_SkillKeeper (vftable 0xB04F2C, 15 slots, 0x30 bytes; ctor 0x6500C0; pool 0xD15A58): a
// timed skill of a player (a mall buff): Start casts the skill on the owner for the time left,
// Update counts it down (a record with Data2 1 keeps an end time, else the seconds left) and
// saves the record every 300 seconds; the job ends the buff when the time is over.
// CTJ_SkillKeeperForPet inherits slots 1, 8, 9 and 12.

class CTJ_SkillKeeper : public CTimedJob
{
public:
    // 0x6500C0 (__thiscall); the trigger's constructor (CClassTrigger_CTJ_SkillKeeper::ctor
    // 0x656960, chunk 59) sets its slot 1 target to OnTrigger.
    CTJ_SkillKeeper();

    // CTJ_SkillKeeper::vf01 (0x6514A0): nothing without a record ID; an active job saves its
    // record (CTimedJob's slot 1), an ended one deletes it ("DELETE _TIMEDJOB WHERE ID = %d").
    // eax: the record ID 0, the base result or the string.
    virtual INT_PTR BuildSaveQuery(std::string* pstrQuery);                 // 1
    // CTJ_SkillKeeper::vf08 (0x6511D0): m_bActive.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_SkillKeeper::vf09 (0x650D20): CTimedJob's slot 9, then the tick and the stop request
    // are cleared.
    virtual void Clear();                                                   // 9
    // CTJ_SkillKeeper::vf10 (0x650CE0): slot 9, then back to g_TJSkillKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_SkillKeeper::vf12 (0x650E70): see the class comment. Always 1.
    virtual INT_PTR Start();                                                   // 12

    // sub_651480 (the trigger's slot 1): kind 1 stops the job at the next Update (no buff end
    // there: m_bStopRequested). Always 0.
    int OnTrigger(DWORD_PTR dwKind, DWORD_PTR dwArg);
    // sub_650D40 (skill ID in eax, ecx unused, character in ebx): a target block of the skill
    // (its duration capped at 'dura' with an assert) passes CheckSkillPreEngageCondition_2 (kind
    // 255); else the error goes to the player's COS owner (0xB070 {2, error}) or the character's
    // skill block (SendError). TRUE without an error.
    static BOOL CanEngage(DWORD dwSkillID, CGObjChar* pChar);

public:
    DWORD                                           m_bActive;          // +14 1 after the ctor
    DWORD                                           m_bStopRequested;   // +18
    float                                           m_fTick;            // +1C
    ServerFramework::CClassTrigger<CTJ_SkillKeeper> m_Trigger;          // +20
};

C_ASSERT(FIELD_OFFSET(CTJ_SkillKeeper, m_bActive) == 0x14);

C_ASSERT(FIELD_OFFSET(CTJ_SkillKeeper, m_Trigger) == 0x20);

C_ASSERT(sizeof(CTJ_SkillKeeper) == 0x30);

// The pool of the skill keepers (0xD15A58; defined in TJ_CharParamKeeper.cpp with its initializer
// 0x657000; the AllocItemBlock body 0x65A210 is the template's).
extern CChunkAllocatorST<CTJ_SkillKeeper> g_TJSkillKeeperPool;
