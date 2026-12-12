#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/BSDebug.h"

class CGObjChar;
struct RefSkill;
struct RefAISkill;

// AISkill.h: AI::CAISkill and its kinds, the skills a tactics uses (the basic one and the three
// summoning uniques), and AI::CAIExecConditioner, a skill with a _RefAISkill condition.
// AISkill.cpp (0x5610B0 .. 0x562DE0).

namespace AI
{

class CTactics;

// ---------------------------------------------------------------------------------------------
// AI::CAIExecConditioner (vftable 0xAF9CE8, 24 bytes): a skill used when its _RefAISkill
// condition holds (b20 0: the owner's HP percent at most dw24; 1: every dw24 ms, bit 0 of dw28
// also at once).

class CAIExecConditioner
{
public:
    // sub_561110 (in eax): enabled, no skill; +14 is left as it is.
    CAIExecConditioner()
    {
        m_pAISkill = NULL;
        m_pSkill = NULL;
        m_dwTime = 0;
        m_bEnabled = 1;
    }
    // sub_561140 (deleting AI::CAIExecConditioner::scalar_deleting_dtor 0x561120)
    virtual ~CAIExecConditioner() {}                                           // 0

    // sub_561150 (in eax; the row in edx, the skill in ecx): the skill and its row; synced.
    void Set(const RefSkill* pSkill, const RefAISkill* pAISkill)
    {
        m_pSkill = pSkill;
        m_pAISkill = pAISkill;
        m_bSynced = 1;
    }
    // sub_561170 (in eax): the period is synced again at the next check.
    void Unsync()
    {
        m_bSynced = 0;
    }
    // sub_561180 (in eax, tactics in esi): 1 when the condition holds now.
    BYTE Check(CTactics* pTactics);
    // sub_5611D0 (in edi, tactics in esi): the owner's HP percent is at most dw24: disabled
    // (once only), 1.
    BYTE CheckHP(CTactics* pTactics);

public:
    const RefSkill*   m_pSkill;           // +04
    const RefAISkill*   m_pAISkill;         // +08
    BYTE                m_bEnabled;         // +0C cleared after an HP condition held
    BYTE                m_ab0D[3];          // +0D
    DWORD               m_dwTime;           // +10 the AI tick of the period's last use
    BYTE                m_bSynced;          // +14 0: the period restarts in phase
    BYTE                m_ab15[3];          // +15
};

C_ASSERT(sizeof(CAIExecConditioner) == 0x18);

// sub_5610B0 (tactics in esi): the HP percent of the owner as a float (0 without an owner).
float AI_GetOwnerHPPercent(CTactics* pTactics);

// ---------------------------------------------------------------------------------------------
// AI::CAISkill (vftable 0xAF9CF0, 0x50 bytes)

class CAISkill
{
public:
    typedef std::vector<CAIExecConditioner> CondVector;
    typedef std::vector<const RefSkill*>  SkillVector;

    // sub_561270 (__stdcall): the vectors empty; +44 .. +4C are left as they are.
    CAISkill() {}
    // AI::CAISkill::dtor (0x561340, deleting vf00 0x561320): Reset, then the vectors.
    virtual ~CAISkill();                                                        // 0
    // vf01 (0x561400; Basic's 0x5619C0 is a jump to it): slot 2, then the skills forgotten.
    virtual void Reset();                                                       // 1
    // vf02 (0x5614C0): no current skill, no delay, no wait. Returns 0.
    virtual int Clear();                                                        // 2
    // vf03 (0x5614D0): a skill of the owner with its _RefAISkill row (a conditioned skill), or
    // without one by its type (+166: 'D' dead, 'S' self / buff, else attack).
    virtual void AddSkill(const RefSkill* pSkill, const RefAISkill* pAISkill); // 3
    // Obj::GetField_0x11 (0x561060): the current skill (+44, a RefSkill*).
    virtual DWORD_PTR GetCurrentSkill()                                             // 4
    {
        return m_dwTarget;
    }
    // nullsub_4 (0x9BF500); Basic: the current skill and its delay.
    virtual void SetSkill(DWORD_PTR dwSkill) {}                                     // 5
    // nullsub_4 (0x9BF500); Basic: no current skill (sub_540CF0).
    virtual int Slot06(CTactics* pTactics)                                      // 6
    {
        return 0;
    }
    // vf07 (0x561070, slots 7 and 8: 0): the skill to use against the target (*pdwSkill, a
    // RefSkill*), and whether the skill may be used now.
    virtual BYTE ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill) // 7
    {
        return 0;
    }
    virtual BYTE CanUseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill)   // 8
    {
        return 0;
    }
    // nullsub_4 (0x9BF500); Basic: the path mode (+58; 1 after a move of the dungeon path,
    // sub_542030; 0 by Clear): the skill check is then the ahead check.
    virtual int Slot09(int nParam)                                              // 9
    {
        return 0;
    }
    // vf10 (0x561080): 0xFF; Basic: the path mode.
    virtual BYTE Slot10()                                                       // 10
    {
        return 0xFF;
    }
    // vf11 (0x5615A0; sub_541810): every conditioned skill syncs its period again. Returns
    // the end of the vector.
    virtual int Slot11();                                                       // 11

    // sub_5615F0 (skill in ecx, tactics in edi): a 0x7070 command of every skill of the vector
    // +24 to the tactics.
    void SendSkillCmds(CTactics* pTactics);
    // sub_5616A0 (skill in eax, owner pushed): a dead skill against the last attacker (by the
    // weights +164; a weight of 0 is taken at once).
    void UseDeadSkill(CGObjChar* pOwner);
    // sub_561890 (AI skill in ecx, skill in edx; Act_5472A0): bit 0 of +4C is set when the
    // skill's +578 is nonzero (it waits for timer 5); returns that.
    bool SetCurrentSkill(const RefSkill* pSkill);
    // Obj::SetField_0x4C (0x5618B0, in eax; the BYTE in cl; CTactics::CheckSkillWait).
    void SetWaitFlag(BYTE byFlag)
    {
        m_b4C = byFlag;
    }

protected:
    // The 16-bit count of the conditioned skills, the slot of a new one (AddSkill).
    static void AddCondSkill(CondVector* pVec, const RefSkill* pSkill,
                             const RefAISkill* pAISkill);

public:
    CondVector      m_vecCond;              // +04 the conditioned skills
    SkillVector     m_vecSkill;             // +14 the attack skills
    SkillVector     m_vecSelfSkill;         // +24 'S': sent as 0x7070 commands (SendSkillCmds)
    SkillVector     m_vecDeadSkill;         // +34 'D': used when the owner dies
    DWORD_PTR       m_dwTarget;             // +44 the current skill (RefSkill*, slot 4);
                                            //     cleared by the tactics; its +78 is a range
                                            //     (sub_540D80)
    DWORD           m_dw48;                 // +48 the delay of the current skill (timer 5);
                                            //     the range without a target (sub_540D80)
    BYTE            m_b4C;                  // +4C bit 0: waits for timer 5 (sub_542670)
    BYTE            m_ab4D[3];              // +4D
};

C_ASSERT(sizeof(std::vector<DWORD>) == 0x10);
C_ASSERT(FIELD_OFFSET(CAISkill, m_vecDeadSkill) == 0x34);
C_ASSERT(FIELD_OFFSET(CAISkill, m_dw48) == 0x48);
C_ASSERT(sizeof(CAISkill) == 0x50);

// ---------------------------------------------------------------------------------------------
// AI::CAISkill_Basic (vftable 0xAF9D24, 0x5C bytes): the skill of every tactics.

class __single_inheritance CAISkill_Basic;

class CAISkill_Basic : public CAISkill
{
public:
    // The two checks of CanUseSkill (+50 the range, +54 the ahead check of the path mode).
    typedef BYTE (CAISkill_Basic::*PFN_CHECK)(CTactics* pTactics, CGObjChar* pTarget,
                                              DWORD_PTR dwSkill);

    // AI::CAISkill_Basic::ctor (0x5618C0, __stdcall): the checks; +58 is left as it is.
    CAISkill_Basic();
    // sub_561960 (deleting vf00 0x561940): the checks cleared.
    virtual ~CAISkill_Basic();                                                  // 0
    // vf02 (0x5619D0): CAISkill::Clear, then slot 9 with 0; its result.
    virtual int Clear();                                                        // 2
    // vf05 (0x5619E0): the skill and its delay: the skill's +7C plus a random part of 0 ..
    // 20 % of the last delay (500 .. 2000 ms).
    virtual void SetSkill(DWORD_PTR dwSkill);                                       // 5
    // vf06 (0x561A40)
    virtual int Slot06(CTactics* pTactics);                                     // 6
    // vf07 (0x561B00): a conditioned skill, else an attack skill by the weights (+164, more
    // when the target is within range); TRUE when there is a current skill.
    virtual BYTE ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 7
    // vf08 (0x561DD0): 1 for a skill with +354 or +4A4; else the range check, or the ahead
    // check in the path mode while the owner or the target moves.
    virtual BYTE CanUseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill);   // 8
    // vf09 (0x561090) / vf10 (0x5610A0): the path mode.
    virtual int Slot09(int nParam);                                             // 9
    virtual BYTE Slot10();                                                      // 10
    // vf12 (0x561A50): the first conditioned skill whose condition holds becomes the current
    // one; 1, else 0.
    virtual BYTE ChooseCondSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 12

    // sub_561E60 (__thiscall): the distance to the target (truncated) is within the battle
    // range (+160, truncated).
    BYTE CheckRange(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill);
    // sub_561E90 (__thiscall): the owner moves and its move target lies ahead of it.
    BYTE CheckAhead(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill);

public:
    PFN_CHECK       m_apfnCheck[2];         // +50 CheckRange, CheckAhead
    BYTE            m_bPathMode;            // +58
    BYTE            m_ab59[3];              // +59
};

C_ASSERT(sizeof(CAISkill_Basic::PFN_CHECK) == 4);
C_ASSERT(sizeof(CAISkill_Basic) == 0x5C);

// ---------------------------------------------------------------------------------------------
// The summoning uniques (AI::CTactics slot 12, tactics +8C .. ): A (vftable 0xAF9D5C) and B
// (0xAF9D94) use their summon skills (+354) by the owner's HP grade; C (0xAF9DCC) has its own
// skills for the summoned values 5 ('X') and 6 ('Y') of the owner.

class CAISkill_Unique_Summon_A : public CAISkill_Basic
{
public:
    // AI::CAISkill_Unique_Summon_A::ctor (0x561F20): four empty HP grade slots.
    CAISkill_Unique_Summon_A();
    // AI::CAISkill_Unique_Summon_A::dtor (0x561FD0, deleting vf00 0x561FB0)
    virtual ~CAISkill_Unique_Summon_A() {}                                      // 0
    // AI::CAISkill_Basic::vf02_wrap (0x562520, shared with B): Basic's, the summon time 0.
    virtual int Clear();                                                        // 2
    // vf03 (0x562060): a summon skill (+354) takes the free HP grade slot of its weight
    // (+164 / 100: below 0.4: 3, 0.6: 2, 0.8: 1, else 0).
    virtual void AddSkill(const RefSkill* pSkill, const RefAISkill* pAISkill); // 3
    // sub_562540 (shared with B): the summon time of a summon skill, the damage +B0 0.
    virtual int Slot06(CTactics* pTactics);                                     // 6
    // vf07 (0x5621B0): Basic's below 10 % of the damage +B0, else the HP grade's summon.
    virtual BYTE ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 7

public:
    SkillVector     m_vecSummonSkill;       // +5C by HP grade (4)
    DWORD           m_dwSummonTime;         // +6C
};

C_ASSERT(sizeof(CAISkill_Unique_Summon_A) == 0x70);

class CAISkill_Unique_Summon_B : public CAISkill_Basic
{
public:
    // AI::CAISkill_Unique_Summon_B::ctor (0x562330)
    CAISkill_Unique_Summon_B();
    // AI::CAISkill_Unique_Summon_B::dtor (0x5623E0, deleting vf00 0x5623C0)
    virtual ~CAISkill_Unique_Summon_B() {}                                      // 0
    // 0x562520 (A's)
    virtual int Clear();                                                        // 2
    // vf03 (0x562470): the summon skills (+354) in their order.
    virtual void AddSkill(const RefSkill* pSkill, const RefAISkill* pAISkill); // 3
    // 0x562540 (A's)
    virtual int Slot06(CTactics* pTactics);                                     // 6
    // vf07 (0x562570): Basic's below 10 % of the damage +B0, else a summon of the HP grade
    // (half of the time four slots later).
    virtual BYTE ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 7

public:
    SkillVector     m_vecSummonSkill;       // +5C
    DWORD           m_dwSummonTime;         // +6C
};

C_ASSERT(sizeof(CAISkill_Unique_Summon_B) == 0x70);

class CAISkill_Unique_Summon_C : public CAISkill_Basic
{
public:
    // AI::CAISkill_Unique_Summon_C::ctor (0x5626D0)
    CAISkill_Unique_Summon_C();
    // AI::CAISkill_Unique_Summon_C::dtor (0x5627E0, deleting vf00 0x5627C0)
    virtual ~CAISkill_Unique_Summon_C() {}                                      // 0
    // vf03 (0x5628B0): the 'X' / 'Y' skills to their own vectors.
    virtual void AddSkill(const RefSkill* pSkill, const RefAISkill* pAISkill); // 3
    // vf07 (0x562AC0): a conditioned skill, else a random attack skill (of the summoned
    // value's vector) whose range reaches the target.
    virtual BYTE ChooseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 7
    // vf08 (0x562D00): 1 while the current skill has +354 or +4A4, else Basic's.
    virtual BYTE CanUseSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR dwSkill);   // 8
    // vf12 (0x562A00): the conditioned skills of the summoned value.
    virtual BYTE ChooseCondSkill(CTactics* pTactics, CGObjChar* pTarget, DWORD_PTR* pdwSkill); // 12

public:
    CondVector      m_vecCondX;             // +5C
    CondVector      m_vecCondY;             // +6C
    SkillVector     m_vecSkillX;            // +7C
    SkillVector     m_vecSkillY;            // +8C
};

C_ASSERT(sizeof(CAISkill_Unique_Summon_C) == 0x9C);

} // namespace AI
