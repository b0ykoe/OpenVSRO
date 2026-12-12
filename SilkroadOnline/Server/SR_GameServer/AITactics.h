#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/AINest.h"                // AI::CNest
#include "SR_GameServer/AISkill.h"               // AI::CAISkill
#include "SR_GameServer/AIState.h"
#include "SR_GameServer/AITimeManager.h"
#include "SR_GameServer/CmdSrcNet.h"
#include "SR_GameServer/GObj.h"                    // GOBJ_PLACE
#include "SR_GameServer/AIMsg.h"

// vftable 0xAF8E4C, 0x1C bytes
class CAIState_EMOTION : public CAIState
{
    AI_STATE_PARTS(AI_STATE_EMOTION)
public:
    // CAIState_EMOTION::ctor (0x53E250)
    explicit CAIState_EMOTION(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55A880
    virtual int Update();                                                       // 3 0x55A8B0 (IDLE's)
};

// vftable 0xAF8F14, 0x1C bytes
class CAIState_HOLDON : public CAIState
{
    AI_STATE_PARTS(AI_STATE_HOLDON)
public:
    // CAIState_HOLDON::ctor (0x53E330)
    explicit CAIState_HOLDON(AI::CTactics* pTactics);

    virtual int Enter(DWORD_PTR dwParam1, DWORD_PTR dwParam2);  // 2 0x55AF20
    // ReturnConst_0_6 (0x559C70)
    virtual int Update()                                                        // 3
    {
        return 0;
    }
};

class CGObj;

class CGObjChar;

class CGameWorld;

class CMsgBlock;

struct RefSkill;

struct RefAISkill;

struct RefNestRow;

struct RefTacticsRow;

// AITactics.h: AI::CTactics, the command source of a monster (one per NPC with an AI, made in
// blocks by CGameAI). Init binds it to its owner, its reference tactics (RefTacticsRow) and its
// nest; Start sets up the skills, the actions, the timers and the custom states and enters the
// SPAWN state; Update runs the AI message of the pass or the current state; Reset gives
// everything back.

// 0xC82620: the AI tick (GetTickCount of the AI pass, set by CGameAI::Update and
// CGameAI::Initialize; GameAI.cpp).
extern DWORD g_dwAITick;

// 0xCE1EB0: the region cells the AI scans around a monster (cleared and filled by
// CMap::CollectCells for every scan).
extern std::vector<void*> g_vecAICells;

// 0xCE2030: the 36 unit directions in steps of 10 degrees (X, 0, Z) the AI walks around an
// obstacle (GameAI.cpp, filled by AI_InitDirections).
extern Vector3 g_avAIDirection[36];

namespace AI
{

// CGameWorld::vf29 (0x5EB2E0), the squad size of the monsters of a world:
// CGameWorld::GetSquadMax (GameWorld.h).


class __single_inheritance CTactics;

class __single_inheritance CSquad;

// ---------------------------------------------------------------------------------------------
// A target of a tactics (20 bytes; +BC the current one, +D0 the one in reserve). sub_545550 is
// its copy, sub_545580 the swap of two (std::swap).

struct AI_TARGET
{
    DWORD           dwID;                   // +00 the game ID
    DWORD           dw04;                   // +04
    DWORD           dwAggro;                // +08 compared when the reserve may take over
    BYTE            b0C;                    // +0C
    BYTE            bSet;                   // +0D 1 when set by a new target
    WORD            w0E;                    // +0E
    DWORD           dwTime;                 // +10 the AI tick it was set
    AI::AI_TARGET* CopyFrom(const AI::AI_TARGET* pSrc);  // 0x545550
    AI::AI_TARGET* Swap(AI::AI_TARGET* pB);  // 0x545580
};

C_ASSERT(sizeof(AI_TARGET) == 0x14);

// ---------------------------------------------------------------------------------------------
// AI::CTactics (vftable 0xAF879C, 26 slots, 0x1D0 bytes; CGameAI makes 50000 of them,
// sub_54D5E0)

class CTactics : public CCmdSource
{
public:
    // The actions (+E8, 16 per tactics, chosen by SetupActions and slots 18 .. 21;
    // AITacticsExtRoutine.cpp) and the scan handlers (+128, 8, set by the constructor;
    // AITacticsHandler.cpp), with two / five DWORD parameters.
    typedef int (CTactics::*PFN_ACTION)(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    typedef int (CTactics::*PFN_HANDLER)(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3,
                                         DWORD_PTR dwParam4, DWORD_PTR dwParam5);

    // AI::CTactics::ctor (0x53EA60): the timers, the basic skill, the 16 states and the
    // handlers.
    CTactics();
    // AI::CTactics::dtor (0x53F130, deleting 0x54E640): Reset, then the states and the skills.
    virtual ~CTactics();                                                        // 0

    // nullsub_4 (0x9BF500, retn 4: one argument)
    virtual void Slot03(DWORD /*dwArg*/) {}                                     // 3
    // vf05 (0x53FD70): a command message of CGameAI's pool with the opcode.
    virtual CMsg* AllocCmdMsg(WORD wOpcode);                                    // 5
    // vf06 (0x53FDA0): the message back to CGameAI's pool (what the pool leaves in eax).
    virtual LONG ReleaseCmdMsg(CMsg* pMsg);                                     // 6
    // vf07 (0x53FDD0): to the current state (asserts and answers 1 without one).
    virtual int OnEvent(int nEvent, DWORD_PTR dwParam1, DWORD dwParam2);            // 7
    // vf08 (0x53F3B0): Reset (slot 13), then CGameAI deletes the tactics after the pass.
    virtual void Destroy();                                                     // 8
    // vf09 (0x53D840): the tactics ID (slot 23).
    virtual DWORD Slot09();                                                     // 9
    // ReturnConst_1_3 (0x5ECFD0)
    virtual BOOL Register()                                                     // 10
    {
        return TRUE;
    }

    // vf12 (0x53F2A0): binds the owner (not a player), the reference tactics, the nest (its
    // place, else pPlace, is the home) and the home radius; 0 (and the tactics is deleted)
    // for a player or without a reference.
    virtual BYTE Init(CGObjChar* pOwner, RefTacticsRow* pRef, CNest* pNest,
                      const GOBJ_PLACE* pPlace, float fRadius);                 // 12
    // vf13 (0x53F3E0): the queued commands, the message and the summon skill go; with an owner
    // the nest, the custom states, the squad and the timers are released. Returns what the
    // original leaves in eax: 0 with an owner, else the restored basic skill, else the result
    // of the message's release, else 0 (the command queue's).
    virtual INT_PTR Reset();                                                    // 13
    // vf14 (0x53FEA0): the pass of the tactics; always 1.
    virtual BYTE Update();                                                      // 14
    // vf15 (0x53F4D0): the skills, the custom states, the actions and the timers are set up
    // and the SPAWN state is entered. Returns the current state (as eax), the result of the
    // assert without a reference.
    virtual INT_PTR Start();                                                        // 15
    // vf16 (0x53FB90): SetupSkills.
    virtual RefTacticsRow* InitSkills();                                        // 16
    // vf17 (0x53FC00): the actions of the reference tactics and of the owner's region; returns
    // the owner (left in eax by the region test).
    virtual CGObjChar* SetupActions();                                          // 17
    // vf18 (0x5471B0; AITacticsExtRoutine.cpp): the actions of a pet (8, 10, 11, 13), else
    // action 8 of a monster; returns IsPet.
    virtual int Slot18();                                                       // 18
    // vf19 (0x547200): the actions 4 and 8 of a COS, with 10 and 13 for a mercenary; returns
    // IsMercenary.
    virtual int Slot19();                                                       // 19
    // vf20 (0x547240): no actions 1, 2, 4, 6, 7, 9, 11; action 8 follows the leader. Returns
    // the empty action.
    virtual PFN_ACTION Slot20();                                                // 20
    // vf21 (0x547280): kind 16 scans the monsters (action 4); other kinds assert (the assert's
    // result). Kind 16 returns 0 (the original leaves the caller's eax).
    virtual BOOL Slot21(DWORD dwParam1, DWORD dwParam2);                        // 21
    // vf22 (0x53D850): the tactics ID; returns it.
    virtual DWORD SetID(DWORD dwID);                                            // 22
    // Obj::GetField_0xA (0x823DB0, identical code folded)
    virtual DWORD GetID()                                                       // 23
    {
        return m_dwID;
    }
    // vf24 (0x53FE00): the AI message of the next pass (one reference more; the previous one
    // released). NULL changes nothing. No result: the original leaves the previous message's
    // release result in eax when there was one, otherwise the caller's eax.
    virtual void SetMsg(CAIMsg* pMsg);                                          // 24
    // vf25 (0x5400C0): the battle range (+160) in BATTLE, three times the BC radius (+158)
    // otherwise.
    virtual float Slot25();                                                     // 25

    // sub_53D860 (in eax): every m_wPosCheckInterval ms the position check
    // (sub_540E60); -1 between two checks, else 1 when the check gives 1, 0 otherwise.
    int CheckPositionTimer();
    // sub_53F780 (__stdcall): the summon skill of the summoning tactics, the skills of the
    // owner's reference object and of _RefObjCharExtraSkill, the ranges. Returns m_pRef.
    RefTacticsRow* SetupSkills();
    // sub_53FA70 (skill in edi, tactics in esi): a skill the owner's type / class may use goes
    // to the AI skill (the ranges grow with it).
    void AddSkill(const RefSkill* pSkill);
    // sub_53FB20 (in eax): out of the squad, the squad data cleared; 0.
    int ResetSquad();
    // sub_53FBA0 (in eax): the target of the AI skill cleared; returns the AI skill.
    CAISkill* ClearSkillTarget();
    // sub_53FBC0 (in eax; CAIState_SPAWN::Enter): the skill commands of the AI skill.
    void SendSkillCmds();
    // sub_53FBE0 (CAIState_DEAD::Update): the dead skill of the AI skill.
    void UseDeadSkill();
    // sub_53FD40 (in esi): the nest is told that the monster left (the ID by slot 9); no nest
    // any more. Returns the nest's answer, 0 without a nest.
    BYTE ReleaseNest();
    // sub_53FE30 (in esi): the handler of the AI message's type, then the message is
    // released; 1, 0 without a message.
    int ProcessMsg();
    // sub_53FF30 (state in edi, dwParam2 in ebx, tactics in esi, dwParam1 pushed): Leave of the
    // current state, Enter of the new one (IDLE when that fails). Nothing changes while DEAD
    // (NULL). Returns the current state.
    CAIState* ChangeState(int nState, DWORD_PTR dwParam1, DWORD dwParam2);

    // AITacticsTarget.cpp: the targets, the squad and the AI messages.
    // sub_53FFE0 (tactics in eax, target ID in ecx, bForce pushed): the target and its squad
    // (bForce for the tactics flags 4 / 0x80); FALSE when the squad refused it (the targets are
    // cleared). ID 0: out of the squad, the targets cleared, TRUE.
    bool SetTarget(DWORD_PTR dwTargetID, BYTE bForce);
    // sub_540C50 (in eax, bForce pushed): out of the old squad, into the squad of the current
    // target; TRUE when there is no target or no squad took the tactics.
    BOOL JoinTargetSquad(BYTE bForce);
    // sub_540C40 (in eax): the squad size of the owner's game world (CGameWorld slot 29).
    DWORD GetSquadMax();
    // sub_540CB0 (in edi): out of the squad (+A4 / +A8 cleared); 0.
    int LeaveSquad();
    // sub_540DA0 (ID in eax, tactics in edi): the character of the game ID when it is a valid
    // target, else 0.
    CGObjChar* FindValidTarget(DWORD dwID);
    // sub_540DC0 (character in eax, tactics in edi): the character when it is a valid target,
    // else 0.
    CGObjChar* CheckValidTarget(CGObjChar* pChar);
    // sub_540DE0 (tactics in edi, character in esi): the character when it is alive (life
    // state 1) and the tactics has an owner that is a COS or a cart, or the body mode is not
    // 2 .. 4 and (not 6 / 7 or the tactics flag 0x200); else 0.
    CGObjChar* IsValidTarget(CGObjChar* pChar);
    // sub_545680 (bMode in al, tactics in ecx, ID pushed): the target to attack. Mode 0: the
    // current one. Mode 1: the reserve takes over when the current one is not valid; a valid
    // reserve swaps with the current one when it has more aggro or the current one was set
    // twice the skill value +48 ms ago. Other modes: the ID becomes the target (the current
    // one goes into reserve) when the current one is not valid or is farther away.
    CGObjChar* SelectTarget(BYTE bMode, DWORD dwID);
    // sub_541E00 (tactics in eax, out in ebx, target in edi): the scan range: the home range,
    // grown or shrunk by the level difference to the target; 1.
    BYTE GetScanRange(DWORD* pdwRange, CGObjChar* pTarget);
    // sub_540580 (tactics in esi, target in edi): the up to 10 nearest monsters within the
    // scan range go to m_vec80; TRUE when there are none.
    bool CollectNearMonsters(CGObjChar* pTarget);
    // sub_540860 (range in ecx; tactics, vector pushed): the game IDs of the up to 10 nearest
    // monsters (not "MOB_AUTOMOB") within the range; TRUE when there are none.
    bool CollectNearestMonsters(const DWORD* pdwRange, std::vector<DWORD>* pvecID);
    // sub_5405B0 (__thiscall, ecx unused; tactics, flags, handler, vector, range pushed): the
    // vector holds one 0; the players (flag 1) and the other objects (flags 0x1E) of the
    // cells within the range go to the handler; TRUE when the handler set the first entry.
    bool ScanCells(DWORD dwFlags, BYTE byHandler, std::vector<DWORD_PTR>* pvecResult,
                   DWORD* pdwRange);
    // sub_541200 (__stdcall): the monsters within the nest radius (500 without a nest) get
    // the AI message 1 (help against the target), the owner the emotion 12, and timer 11 is
    // due in 3 s. What eax holds: the reference tactics when it does not call (+21 == 2), 0
    // without a message, else the timer's result.
    DWORD_PTR CallForHelp();
    // sub_5415A0 (tactics in eax, block pushed): the monsters of the owner's block (not the
    // owner) and of the block get the AI message 4; the release result of the message, 0
    // without one.
    LONG CallMonstersAround(CMsgBlock* pBlock);
    // sub_540120 / sub_540340 / sub_540430 / sub_540500 (message in eax, tactics pushed): the
    // AI message types 1 (help), 2 (attack for a time), 3 (flee for a time), 4 (gather around).
    int OnMsg1(CAIMsg* pMsg);
    int OnMsg2(CAIMsg* pMsg);
    int OnMsg3(CAIMsg* pMsg);
    int OnMsg4(CAIMsg* pMsg);

    // AITacticsState.cpp: the state, timer and skill helpers.
    // sub_540CF0 (in eax): slot 6 of the AI skill with the tactics.
    int SkillSlot06();
    // sub_541810 (in eax): slot 11 of the AI skill.
    int SkillSlot11();
    // sub_540D00 (bCurrent in al, dwRandom in edx, dwNow in ecx; tactics, ID, interval
    // pushed): CAITimeManager::SetTimer.
    int SetTimer(int nID, UINT nInterval, UINT dwRandom, DWORD dwNow, BYTE bCurrent);
    // sub_540D80 (tactics in eax, out in edx / esi): the skill range +48 twice, the first one
    // the target's +78 when the skill has a target; 1.
    BYTE GetSkillRanges(DWORD* pdwRange, DWORD* pdwDefault);
    // sub_542670 (in esi): while bit 0 of the skill flags is set, 0 until timer 5 is due (then
    // it is reset and the bit flipped); 1 otherwise.
    BYTE CheckSkillWait();
    // sub_540D20 (in eax): 1 when the tactics went to PENDING.
    BYTE CheckPending();
    // sub_540E60 (in esi): the owner's place check of its region (TRUE without a region).
    bool CheckPosition();
    // sub_541DC0 (target in ecx, tactics in edi, skill in esi): the battle range becomes the
    // target's BC radius + the owner's + the skill range; 0 without one of them.
    BYTE SetSkillBattleRange(CGObjChar* pTarget, const RefSkill* pSkill);
    // sub_541D70 (in esi): the HP grade of the owner (0 .. 4).
    int GetHPGrade();

    // AITacticsMove.cpp: the moves.
    // sub_540EE0 (direction in ebx, tactics in esi): the 0x7023 turn command (the angle of the
    // direction as 0 .. 65535).
    BOOL SendTurnCmd(const Vector3* pvDir);
    // sub_540F70 (direction in eax, tactics in esi, distance pushed): the 0x7021 move command
    // to the place fDist along the direction.
    BOOL SendMoveCmd(const Vector3* pvDir, float fDist);
    // sub_541110 (tactics in eax; the place by value): the 0x7022 warp command; refused (and
    // logged) from the field into a dungeon.
    BYTE SendWarpCmd(GOBJ_PLACE place);
    // sub_5411A0 (tactics in edi): the 0x7070 skill command (skill, 1, target game ID).
    BOOL SendSkillCmd(DWORD dwSkillID, DWORD dwTarget);
    // sub_541820 (tactics in esi, ecx unused): action 10 with the address of the parameter (a
    // float distance; the pet / mercenary action reads it); the 0x704F command (2 or 3) when
    // the owner's run mode (+155) differs from its result; 0.
    int UpdateRunMode(float fParam);
    // sub_541730 (tactics in eax): a move of a monster that can run, by more than 0.01: the
    // place is kept (+19C, and +184 when it stands) and the move command goes out; 0.
    int MoveTo(Vector3* pvDir, float fDist);
    // sub_541890 (direction in edi, place in esi; tactics, tries pushed): the first free step
    // from the place, turning by 30 degrees (m_nTurnSign) after each blocked one; the
    // direction is the last one tried. 1 after more than *pbTries blocked steps, else 0.
    int FindFreeStep(Vector3* pvDir, const GOBJ_PLACE* pPlace, const BYTE* pbTries);
    // sub_541AA0 (tactics in eax, direction in ebx; place, distance pushed): 2 while the owner
    // moves, else FindDetour.
    int CheckDetour(Vector3* pvDir, const GOBJ_PLACE* pPlace, float* pfDist);
    // sub_541AE0 (direction in ebx, place in esi; tactics, distance pushed): when the step is
    // blocked, the first free one of the 36 directions after the direction's (distance 15 ..
    // 20; it becomes 20); 1 when all are blocked.
    int FindDetour(Vector3* pvDir, const GOBJ_PLACE* pPlace, float* pfDist);
    // sub_541ED0 (tactics in eax, place in edx): TRUE when the place lies ahead of the owner
    // (the X / Z dot product of the offsets to it and to the place +19C is above 0).
    bool IsAhead(const GOBJ_PLACE* pPlace);
    // sub_541F60 (tactics in eax, place in edx): TRUE when the place is less than 5 away.
    bool IsNear(const GOBJ_PLACE* pPlace);
    // sub_545860 (direction in ebx; tactics, distance pushed): a random wander direction (45 ..
    // 135 degrees off the owner's, towards the leader +14C) and distance (45 .. 125); reversed
    // when blocked. FALSE when the owner cannot move.
    BYTE GetWanderDirection(Vector3* pvDir, float* pfDist);
    // sub_545C50 (tactics in eax, place in ecx): +16C becomes a random place between the home
    // and the place; the navigation result of the move there.
    DWORD SetHomingPlace(const GOBJ_PLACE* pPlace);
    // sub_545E50 (tactics in ebx, distance pushed): TRUE when the distance is within the
    // pursuit range of the reference tactics (+7C), less what the home is out of reach.
    bool IsInPursuitRange(float fDist);
    // sub_545F70 (place in eax, tactics in ecx): TRUE when the place is within the home radius
    // (x 1.5 for the tactics kind +80 == 1).
    bool IsInHomeRadius(const GOBJ_PLACE* pPlace);
    // sub_542030 (dest in ecx, place in ebx; tactics pushed): a move towards the destination
    // through the portals of the dungeon blocks (pDest becomes the portal point); 0 when the
    // move went out, 1 on a failure (asserted, mostly logged).
    int MoveInDungeon(GOBJ_PLACE* pDest, GOBJ_PLACE* pPlace);

    // AITacticsExtRoutine.cpp: the actions (+E8).
    int Act_5472A0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5473C0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_547570(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_547860(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5478F0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_547AD0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_547C70(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_547F40(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548090(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548120(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5481A0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548270(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548340(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5483C0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5484B0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5485B0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5487B0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5488B0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548950(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5489B0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548A30(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_548BE0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_549040(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_549460(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_5496C0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_549970(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_549AC0(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_549F80(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_54A440(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    int Act_54A570(DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    // AITacticsHandler.cpp: the scan handlers (+128; flags, result vector, object, range,
    // best distance).
    int Handler_546330(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_546460(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_5464E0(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_546790(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_546A30(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_546CA0(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_546E60(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    int Handler_547070(DWORD dwParam1, DWORD_PTR dwParam2, DWORD_PTR dwParam3, DWORD_PTR dwParam4,
                       DWORD_PTR dwParam5);
    // ReturnConst_0_5 (0x559000, the code of CAIState slots 9 / 10): no action.
    int Act_None(DWORD_PTR dwParam1, DWORD_PTR dwParam2)
    {
        return 0;
    }

public:
    WORD            m_wMaxSkillRange;       // +24 the largest range of the skills
    WORD            m_w26;                  // +26
    DWORD           m_dwID;                 // +28 the tactics ID (CGameAI's key)
    RefTacticsRow*  m_pRef;                 // +2C
    CNest*          m_pNest;                // +30
    CAITimeManager  m_TimeManager;          // +34
    AIStateVector   m_vecState;             // +60 by state ID
    AIStateVector   m_vecSavedState;        // +70 the states the custom states replaced
    std::vector<DWORD> m_vec80;             // +80 the game IDs of the nearest monsters
    CAIState*       m_pCurState;            // +90
    DWORD           m_bStarted;             // +94 Start .. Reset
    CAIMsg*         m_pMsg;                 // +98
    CAISkill*       m_pSkill;               // +9C
    CAISkill*       m_pSavedSkill;          // +A0 the basic skill while a summon skill runs
    CSquad*         m_pSquad;               // +A4
    DWORD           m_dwSquadSlot;          // +A8
    BYTE            m_bAC;                  // +AC
    BYTE            m_abAD[3];              // +AD
    DWORD           m_dwB0;                 // +B0
    DWORD           m_dwB4;                 // +B4
    DWORD           m_dwB8;                 // +B8
    union
    {
        DWORD       m_adwSquadData[10];     // +BC cleared as DWORDs
        AI_TARGET   m_aTarget[2];           // +BC the current target, +D0 the reserve
    };
    DWORD           m_dwE4;                 // +E4 -1 after Start
    PFN_ACTION      m_apfnAction[16];       // +E8
    PFN_HANDLER     m_apfnHandler[8];       // +128
    BYTE            m_b148;                 // +148
    BYTE            m_ab149[3];             // +149
    DWORD           m_dw14C;                // +14C the game ID of a leader (wander, pending)
    WORD            m_wPosCheckInterval;    // +150 1000 .. 1999 ms
    WORD            m_w152;                 // +152
    DWORD           m_dwPosCheckTime;       // +154
    float           m_fBCRadius;            // +158 the owner's BC radius
    float           m_fHomeRange;           // +15C BC radius + reference +14
    float           m_fBattleRange;         // +160 BC radius + parameter 33, the skill ranges
    int             m_nTurnSign;            // +164 1 or -1
    BYTE            m_b168;                 // +168
    BYTE            m_ab169[3];             // +169
    GOBJ_PLACE      m_Place16C;             // +16C
    GOBJ_PLACE      m_SpawnPlace;           // +184 the owner's place at Start
    GOBJ_PLACE      m_Place19C;             // +19C the same
    GOBJ_PLACE      m_HomePlace;            // +1B4 the nest's place or the place of Init
    float           m_fHomeRadius;          // +1CC
    // sub_55E090 (slot in eax, tactics in ecx, place in ebx; target pushed; AISquad.cpp): the place
    // of the squad slot around the target (the target's place for a slot below 0). The caller
    // ignores the 1 it returns.
    void GetSquadPlace(int nSlot, GOBJ_PLACE* pPlace, CGObjChar* pTarget);
};

C_ASSERT(sizeof(CTactics::PFN_ACTION) == 4);

C_ASSERT(FIELD_OFFSET(CTactics, m_TimeManager) == 0x34);

C_ASSERT(FIELD_OFFSET(CTactics, m_vecState) == 0x60);

C_ASSERT(FIELD_OFFSET(CTactics, m_pCurState) == 0x90);

C_ASSERT(FIELD_OFFSET(CTactics, m_adwSquadData) == 0xBC);

C_ASSERT(FIELD_OFFSET(CTactics, m_aTarget) + sizeof(AI_TARGET) == 0xD0);  // m_aTarget[1]

C_ASSERT(FIELD_OFFSET(CTactics, m_dwE4) == 0xE4);

C_ASSERT(FIELD_OFFSET(CTactics, m_apfnAction) == 0xE8);

C_ASSERT(FIELD_OFFSET(CTactics, m_apfnHandler) == 0x128);

C_ASSERT(FIELD_OFFSET(CTactics, m_wPosCheckInterval) == 0x150);

C_ASSERT(FIELD_OFFSET(CTactics, m_Place16C) == 0x16C);

C_ASSERT(FIELD_OFFSET(CTactics, m_fHomeRadius) == 0x1CC);

C_ASSERT(sizeof(CTactics) == 0x1D0);

class CTactics;

}  // namespace AI
