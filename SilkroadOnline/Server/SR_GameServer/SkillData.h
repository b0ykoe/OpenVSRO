#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSLib/ChunkAllocator.h"
#include "EngineCommon/EngineMath.h"             // Vector3
#include "NavMesh_new/RegionID.h"                // NavPlace
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"        // CInstanceSkillMastery
#include "ServerCommon/ReferenceData.h"         // RefSkillMasteryRow
#include "SR_GameServer/GSkillObject.h"    // SKILLOBJ_TARGET
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/sTargetHitResult.h"

class CGObjChar;

class CMsg;

struct RefSkill;

namespace ServerFramework
{
class CTrigger;
}

namespace Skill
{

// SkillData.cpp: the data blocks of the skill system (namespace Skill). Every block has one
// virtual function (slot 0: back to its pool, +4 cleared) and the in-use byte +4; each kind has
// its own CChunkAllocatorST pool (the pools sit 0x60 bytes apart from 0xCE2698 on) and its own
// free list type CQue<Skill::sX> (the CQue_sX_Skill vftables). The New helpers take a block
// from the pool, clear what the kind needs and set the in-use byte; the Delete helpers give it
// back when the byte is set and clear the pointer.
//
// The pools, their dynamic initializers / atexit and the slot 0 bodies are of later chunks
// (24 / 25: the pool constructors and destructors; 45 / 86 / 121 / 123: the slot 0 bodies). The
// element types of the lists, maps and the second vector are not known yet (DWORD stand-ins).


// Skill::sSkillMastery (vftable 0xAFE160; slot 0 0x599E80, chunk 86; 0x14 bytes): a mastery of
// the skill block (the entries of CGCharSkillBlock::m_mapMastery; layout from sub_59A680).
struct sSkillMastery
{
    // The pool's array ctor (0x5A5F30, CChunkAllocatorST::AllocItemBlock) stores the vftable
    // only.
    sSkillMastery()
    {
    }
    virtual void Release();                     // 0 (0x599E80)

    // The mastery is held but not usable (byState).
    static const BYTE STATE_UNUSABLE = 3;

    // The level of the mastery (its record's).
    BYTE GetLevel() const
    {
        return pRecord->Level;
    }

    BYTE                        byInUse;    // +04
    BYTE                        ab05[3];    // +05
    CInstanceSkillMastery*      pRecord;    // +08
    BYTE                        byState;    // +0C STATE_UNUSABLE or 0
    BYTE                        ab0D[3];    // +0D
    const RefSkillMasteryRow*   pRef;       // +10 the _RefSkillMastery row
    // The pool getter (one template body with 0x5E3400; in-use byte set) and release (the
    // pointer NULL).
    static sSkillMastery* New();                            // 0x599E50
    static void Delete(sSkillMastery** ppMastery);          // 0x599E60
};

C_ASSERT(sizeof(sSkillMastery) == 0x14);

// Skill::sSkill (vftable 0xAFE158; slot 0 0x599EE0, chunk 86; 0x14 bytes): a learned skill.
struct sSkill
{
    // The pool's array ctor (0x5A61E0) stores the vftable only.
    sSkill()
    {
    }
    virtual void Release();                     // 0 (0x599EE0)

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD_PTR       dw08;           // +08
    BYTE            byState;        // +0C 2: not usable
    BYTE            ab0D[3];        // +0D
    const RefSkill* pSkill;       // +10 the reference skill
    // The pool getter and release (the pointer NULL).
    static sSkill* New();                                   // 0x599EB0
    static void Delete(sSkill** ppSkill);                   // 0x599EC0
};

C_ASSERT(sizeof(sSkill) == 0x14);

struct sHitResult;

struct sMoveResult;

struct sBowShotResult;

struct sHealData;

// The blocks +0x5C / +0x60 / +0x64 / +0x74 of the parameter block (sSkillActorData): only the
// slot 0 and the in-use byte are declared here; their layouts (and the pool constructors) come
// with chunks 24 / 25 / 81. Slots 0: 0x5AA360 / 0x5AA3C0 / 0x5AA420 / 0x5AA080. Chunk 106b
// added the members the kind 3 handler reads (the sizes are still not known).
struct sProtectionWallData
{
    virtual void Release();                     // 0 (0x5AA360)
    // sub_5AA330 (one template body with 0x5E3400): a block from its pool, the in-use byte set.
    static sProtectionWallData* New();
    // sub_5AA340 (pointer in esi): back to the pool while in use, the pointer NULL.
    static void Delete(sProtectionWallData** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwHitsLeft;     // +08 0: the shield is used up (sub_5830B0 ends the buff)
};

struct sBuffOnOffData
{
    virtual void Release();                     // 0 (0x5AA3C0)
    // sub_5AA390 / sub_5AA3A0: the pool getter (in-use byte set) and release (pointer NULL).
    static sBuffOnOffData* New();
    static void Delete(sBuffOnOffData** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwLastTick;     // +08 the last MP payment of an 'onff' buff (sub_5830B0)
};

// The summoned hawk of a 'summ' skill (sSkillActor::SummonTick reads +08 .. +10).
struct sHawkAttackData
{
    virtual void Release();                     // 0 (0x5AA420)
    // sub_5AA3F0 / sub_5AA400: the pool getter (in-use byte set) and release (pointer NULL).
    static sHawkAttackData* New();
    static void Delete(sHawkAttackData** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwStartTick;    // +08 the summon
    DWORD           dwLastTick;     // +0C the last hit
    DWORD           dwTargetID;     // +10 the game ID of the target, 0 without one
};

struct sStoneData
{
    // Skill::sStoneData::vf00 (0x5AA080): a block in use goes back to g_SkillStoneDataPool;
    // else "why do you about to delete already deleted !!! [sStoneData]" and an assert.
    virtual void Release();                     // 0
    // sub_5AA050 / sub_5AA060: the pool getter (in-use byte set) and release (pointer NULL).
    static sStoneData* New();
    static void Delete(sStoneData** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    // The tick of sub_5830B0: the first damage after 'stns'[0] from +08 (then 0), the next
    // ones every 'stns'[2] from +0C; +10 the damage passed on.
    DWORD           dwStartTime;    // +08
    DWORD           dwLastTick;     // +0C
    DWORD           dwDamage;       // +10
};

// Skill::sSkillActorData (vftable 0xAFE338; pool 0xCE2758, 0x7C bytes; the pool's array ctor in
// sub_5AFEC0): the parameter block of a skill action (sSkillActor +0x18 / +0x20).
// Who holds the action (byHolder): the caster (its own buff, a link) or the target.
enum
{
    SKILL_HOLDER_CASTER     = 1,
    SKILL_HOLDER_TARGET     = 2,
};

struct sSkillActorData
{
    // Skill::sSkillActorData::vf00 (0x5A9B80): a block in use is released (ReleaseBlocks) and
    // goes back to g_SkillActorDataPool; else "why do you about to delete already deleted !!!
    // [sSkillActorData]" and an assert.
    virtual void Release();                     // 0
    // sub_5A9A20 (block in eax): the result blocks +0x50 .. +0x64 back to their pools, the link
    // and parasite blocks +0x68 / +0x6C only with +0x20 1, the heal and stone blocks +0x70 /
    // +0x74; the action ID +0x0C (when set) goes back to g_SkillActionIDPool. The pointers are
    // cleared, +0x0C is kept.
    void ReleaseBlocks();

    BYTE                    byInUse;            // +04
    BYTE                    ab05[3];            // +05
    const RefSkill*         pSkill;             // +08
    DWORD                   dwActionID;         // +0C
    DWORD                   dwHPCost;           // +10 Consume_HP (after the reductions)
    DWORD                   dwMPCost;           // +14 Consume_MP (after the reductions)
    BYTE                    byHwanCost;         // +18 Consume_WHAN
    BYTE                    ab19[7];            // +19
    BYTE                    byHolder;           // +20 SKILL_HOLDER_*; 1 after New
    BYTE                    ab21[3];            // +21
    DWORD                   dwExtraDuration;    // +24 added to 'dura' (a buff gets the caster's)
    DWORD                   dwCasterID;         // +28 the game ID of the caster of a buff
    DWORD                   dwStrBonus;         // +2C 'stri': the 'HLAT' parameter of the caster
    DWORD                   dwIntBonus;         // +30 'inti': the 'HLFS' parameter
    DWORD                   dwDefBonus1;        // +34 'defp' 5: the 'HLBP' parameter
    DWORD                   dwDefBonus2;        // +38 'defp' 6: the 'HLSM' parameter
    DWORD                   dwBlockFlags;       // +3C the flags of CGCharSkillBlock::UpdateFlags
    DWORD                   dwTargetDied;       // +40 1: a target died
    DWORD                   dwMomTick;          // +44 'mom': the start of the interval
    DWORD                   dwMomCount;         // +48 'mom': the intervals so far
    BYTE                    byResultFlags;      // +4C sent with the result (1 the hit result,
                                                //     2 / 8 a move of the caster)
    BYTE                    ab4D[3];            // +4D
    sHitResult*             pHitResult;         // +50
    sMoveResult*            pMoveResult;        // +54 Skill::sMoveResult::New
    sBowShotResult*         pBowShotResult;     // +58 Skill::sBowShotResult::New
    sProtectionWallData*    pProtectionWall;    // +5C
    sBuffOnOffData*         pBuffOnOff;         // +60
    sHawkAttackData*        pHawkAttack;        // +64
    sLinkSkillData*         pLinkSkill;         // +68
    sParasiteData*          pParasite;          // +6C
    sHealData*              pHeal;              // +70
    sStoneData*             pStone;             // +74
    const RefSkill*         pSecondSkill;       // +78 the second skill of 'att' +0x10
    // sub_5A9AE0: a block from the pool with a new action ID (SkillActionIDPool_Pop), +20 and
    // the in-use byte 1, the costs, +24 .. +40, the block pointers and +78 cleared (the stores
    // follow the order of the binary).
    static sSkillActorData* New();
    // The blocks of a parameter block in use are released (ReleaseBlocks) first; then back to
    // the pool, the pointer NULL.
    static void Delete(sSkillActorData** ppData);           // 0x5A9B50
    // sub_58E5F0 (__cdecl; ZoeZoeRnd.cpp): the attack of the block's skill on the targets of
    // pTargetBlock: pHitResult gets one target hit result per character target (and one for its
    // shield), each with 'mc' hits (sSingleHitResult): the flags (critical), the shield, the
    // block, 'ck', the damage by the target's damage kind, the abnormal states, 'ko' / 'kb', the
    // target's answering buffs (CGCharSkillBlock::ApplyDefenderBuffs), the threat and the death
    // (dwTargetDied). A skill without 'att' / 'ck' hits only with one of the parameters of its
    // state effects (no damage formulae then).
    void HitTargets(CGObjChar* pCaster, sSkillPreEngageData* pTargetBlock);
    // sub_593800 (parameter block in ecx; caster, target block pushed; EngageSkill and
    // CGSkillObject): pHitResult takes effect on each character target: the damage return blocks
    // go to the skill blocks of their characters, the party split to each living party member (a
    // copy each); for a hurting skill 'dmgt' drains HP / MP to the caster, a shield hit wears the
    // target's 'pw' block, else the Hwan points of a kill, the damage (slot 319), the link heal
    // and the sleep / 'e' states end; then the hit's states, the berserk rolls, the knock (move,
    // motion) and the threat event of a monster-like target (event 2 of its command source).
    void ApplyHitResult(CGObjChar* pCaster, sSkillPreEngageData* pTargetBlock);
};

C_ASSERT(FIELD_OFFSET(sSkillActorData, byHolder) == 0x20);
C_ASSERT(FIELD_OFFSET(sSkillActorData, dwExtraDuration) == 0x24);
C_ASSERT(FIELD_OFFSET(sSkillActorData, dwMomCount) == 0x48);
C_ASSERT(FIELD_OFFSET(sSkillActorData, byResultFlags) == 0x4C);

C_ASSERT(FIELD_OFFSET(sSkillActorData, pHitResult) == 0x50);

C_ASSERT(FIELD_OFFSET(sSkillActorData, pStone) == 0x74);

C_ASSERT(sizeof(sSkillActorData) == 0x7C);

// Skill::sSkillActor (slot 0 0x5A9EB0, chunk 123; 0x24 bytes): the skill action of the handlers
// (no other class: the handlers of the binary take this block).
struct sSkillPreEngageData;

struct sSkillActor
{
    // The pool's array ctor (CChunkAllocatorST<sSkillActor>::AllocItemBlock): the in-use byte
    // and +0x10 .. +0x20 cleared; +08 / +0C stay as they are.
    sSkillActor()
    {
        byInUse = 0;
        dwActive = 0;
        pTargetBlock = NULL;
        pData = NULL;
        pTargetBlock2 = NULL;
        pData2 = NULL;
    }
    virtual void Release();                     // 0 (sTargetHitResult.cpp)
    // sub_5A9AA0 (actor in edi): the target block +0x14 and the parameter block +0x18 back to
    // their pools, the second pair +0x1C / +0x20 only when set; +0x10 cleared.
    void ReleaseData();
    // sub_5A9E60: an action from the pool, +10 and the in-use byte 1.
    static sSkillActor* New();
    // sub_5A9E80 (pointer in esi): an action in use gives its blocks back (ReleaseData) and goes
    // back to the pool; the pointer NULL.
    static void Delete(sSkillActor** ppAction);
    // sub_59EFF0 (__thiscall; ZoeZoeRnd.cpp): the action stops (dwActive cleared) when a reason
    // is given, without a skill, for a skill without 'nbuf' and when the caster holds it.
    void End(int nReason);

    BYTE                    byInUse;        // +04
    BYTE                    by05;           // +05
    WORD                    wCastState;     // +06 0x3000 the cast starts, 0x3002 it is cast
    DWORD                   dwStartTick;    // +08 GetTickCount() of the cast / the buff
    DWORD                   dwStage;        // +0C the stage of the handler (0 / 1 / 2 ...)
    DWORD                   dwActive;       // +10 1 when new, 0: the action ends
    sSkillPreEngageData*    pTargetBlock;   // +14 the targets
    sSkillActorData*        pData;          // +18 the parameter block
    sSkillPreEngageData*    pTargetBlock2;  // +1C the second pair: the attack of a link or a
    sSkillActorData*        pData2;         // +20     parasite

    // The handlers' parts (skill\SkillGlobal.cpp, SkillEngage.cpp: ZoeZoeRnd.cpp).
    // sub_582750 (character in eax, action pushed; sub_5830B0): the summoned hawk hits its target
    // with the fixed damage of 'summ' every interval (0x30D1 to the region).
    void SummonTick(CGObjChar* pChar);
    // sub_5829D0 (__cdecl; sub_5830B0): the end of the action (held by the caster or a target):
    // its link or area buff, the marks on the skill block, HP / MP caps. Always 3 (the
    // handler's result).
    int Finish(CGObjChar* pChar);
    // sub_5862E0 (first in eax, action in ebx, character in edi; 'tel2', 'tel3' pushed): the
    // destination of a moving attack ('tele' / 'tel2' / 'tel3'); 1 and the place in the
    // parameter block, 0 when there is no target or the move is refused.
    int CalcMoveDest(const DWORD* pTel, CGObjChar* pChar, const DWORD* pTel2, const DWORD* pTel3);
    // sub_596960 (action in eax, character pushed): an action whose skill has one of the
    // parameters 'pmhp' .. 'pmdp' (each only when its [3] is not 2), 'php1' / 'pmp1' / 'pao' or
    // 'pcdu' gives the character's block an sAfterEngageSkillActor (the skill, the eight
    // parameter pointers, the tick).
    void AddParamStatus(CGObjChar* pChar);
    // 0x58D8D0 (action in eax): CheckSkillPreEngageCondition_2 of the target block and the skill
    // of the action; the kind is a BYTE.
    WORD CheckPreEngageCondition(CGObjChar* pChar, int nKind);
    // sub_593F50 (__cdecl character, action): the effects of the skill on the targets:
    // 'mcap' (a dead monster gives the caster an item), 'msch' (the transformation; the action
    // becomes the transform buff), 'tran' (HP / MP), 'heal' (by efr1 [1]: 6 the target shares,
    // 7 the lowest HP percentage or every target, else the living targets; the caster without
    // targets), the buff data (0xB0BD), 'resu' (the resurrection request to dead players) and
    // the cure ('curt' / 'curl' / 'rcur').
    void ApplyEffects(CGObjChar* pChar);
    // sub_594AC0 (__cdecl character, action, bNoStatsSend; EngageSkill passes 0, on the COS
    // owner for a COS with Target_Required): the parameters of the skill on the character,
    // keyed by the action. Held by the caster: a player's 'reqi' must match (else dwActive is
    // cleared and nothing else happens), 'skc' / 'onff' / 'rpkt' / 'dgmp' / 'expi' / 'expu' /
    // 'tant'; held by a target: the links and 'stns'. Then 'stri' / 'inti', 'spda' (the shield),
    // 'dmgr', the stat parameters 'defp' .. 'dcmp', the speed ('hste' / 'hst2' / 'hst3'), 'hide',
    // 'dtt' / 'dttp' / 'msid', CParamKeeper::Update, the speed and stats updates, 'spi' / 'hwit' /
    // 'msr' / 'bldr' and CGCharSkillBlock::AddSkillParams.
    void ApplyCharParams(CGObjChar* pChar, BOOL bNoStatsSend);
    // sub_596E50 (character in ebx, action pushed; a monster's 'ssou'): each of the nine entries
    // (reference object 1-2-3-1 only, else an assert) spawns min .. max monsters (at most 50) at a
    // random angle within the radius of the caster plus the reference's +0xEE plus 30; the
    // bosses MOB_SD_HAROERIS / MOB_SD_SETH use their INS_DEFAULT points (the drop monsters are
    // linked to them). Each summon gets event 11 (2, the summoner).
    void SummonMonsters(CGObjChar* pChar);
    // sub_587210 (action in ecx, character in edx): the end (event 6) of a kind 4 action: 'dmgr'
    // clears the damage return buff of the block, 'real' takes the resistance back.
    void FinishKind4(CGObjChar* pChar);
};

C_ASSERT(FIELD_OFFSET(sSkillActor, wCastState) == 0x06);
C_ASSERT(FIELD_OFFSET(sSkillActor, pData2) == 0x20);
C_ASSERT(sizeof(sSkillActor) == 0x24);

// A target position of a cast (0x0E bytes, packed): the region and the integer position (the
// teleport of sSkillActor::CalcMoveDest loads them with fild); the vector +0x4C of the target
// block holds them (sub_5AA6F0 appends, sub_5AA630 writes the first).
#pragma pack(push, 2)
struct SKILL_TARGET_POS
{
    WORD            wRegionID;      // +00
    int             nX;             // +02
    int             nY;             // +06
    int             nZ;             // +0A
};
#pragma pack(pop)

C_ASSERT(sizeof(SKILL_TARGET_POS) == 0x0E);

// Skill::sSkillPreEngageData (vftable 0xAFE2C8; slot 0 0x5AA0F0, chunk 45; 0x5C bytes): the
// target block of a cast (BYTE* in the callers).
struct sSkillPreEngageData
{
    // sub_5A9610: the fields below; +08, +10 and +14 stay as they are.
    sSkillPreEngageData()
    {
        dw38 = 0;
        dw34 = 0;
        dw24 = 0;
        dw30 = 0;
        dw28 = 0;
        w2C = 0;
        byInUse = 0;
        byFlag = 0;
        fX = 0.0f;
        fY = 0.0f;
        fZ = 0.0f;
    }
    virtual void Release();                     // 0 (sTargetHitResult.cpp)
    // sub_5AA0B0: a block from the pool, the in-use byte set.
    static sSkillPreEngageData* New();
    // sub_5AA0C0 (pointer in esi): a block in use is emptied (Clear) and goes back to its pool;
    // the pointer becomes NULL.
    static void Delete(sSkillPreEngageData** ppBlock);
    // sub_5AA600 (target ID in eax, flag in bl, skill ID in edi, block in esi): with flag 1 and
    // a target the target (by04 0, by05 100) is appended to vecTargets; then the skill ID and
    // the flag.
    void Init(DWORD_PTR dwSkillID, DWORD dwTargetID, BYTE bTarget);

    // sub_5A95A0 (block in edi): the block is emptied before it goes back to
    // its pool.
    void Clear();
    // sub_5AA480 (message in edi; block, bFromRequest pushed): without bFromRequest the skill ID,
    // then the flags; +10 / +14 cleared; flag 1: the targets become the one read (by04 0, by05
    // 100), which is also the target ID / +14 when they are 0; flag 2: the positions become the
    // one read (region, 12 bytes). Each read follows the message's read direction.
    void Read(CMsg* pMsg, BOOL bFromRequest);
    // sub_5AA630 (block in eax, message in ebx): the skill ID, the flags, with flag 1 the first
    // target's game ID, with flag 2 the first position (region, 12 bytes).
    void Write(CMsg* pMsg);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwSkillID;      // +08
    BYTE            byFlag;         // +0C
    BYTE            ab0D[3];        // +0D
    DWORD           dwTargetID;     // +10
    DWORD           dwMainTargetID; // +14 the first target that is a character (Read: the one
                                    //     read; the damage source of 'dtnt')
    union
    {
        struct
        {
            float   fX;             // +18 (cleared by Clear)
            float   fY;             // +1C
            float   fZ;             // +20
        };
        struct
        {
            DWORD   dwDuration;     // +18 the time of a buff (ms; the skill keeper's)
            ServerFramework::CTrigger* pTrigger;    // +1C told the end of the action (slot 1,
                                                    //     OnTrigger(1, action))
            DWORD   dwMschValue;    // +20 'msch' 1: the reference object to turn into;
                                    //     2: the game ID of the target
        };
    };
    union
    {
        struct
        {
            DWORD   dw24;           // +24
            DWORD   dw28;           // +28
            WORD    w2C;            // +2C
            WORD    w2E;            // +2E
            DWORD   dw30;           // +30
            DWORD   dw34;           // +34
            DWORD   dw38;           // +38
        };
        // The place of the first target (CGObj +0x7C) when the skill has 'fitp' (PreEngage).
        NavPlace    place;          // +24
    };
    std::vector<SKILLOBJ_TARGET> vecTargets;    // +3C (sub_48DBB0 appends)
    std::vector<SKILL_TARGET_POS> vecPos;       // +4C
};

C_ASSERT(FIELD_OFFSET(sSkillPreEngageData, dwDuration) == 0x18);
C_ASSERT(FIELD_OFFSET(sSkillPreEngageData, dwMschValue) == 0x20);
C_ASSERT(FIELD_OFFSET(sSkillPreEngageData, vecTargets) == 0x3C);

C_ASSERT(sizeof(sSkillPreEngageData) == 0x5C);

// Skill::sSingleHitResult (slot 0 0x5AA160, chunk 45; pool 0xCE2B78): one hit on one target
// (the list +0x58 of the target hit result; sub_5855F0 writes it). The position is packed at
// +0x0E. The size is not checked here.
#pragma pack(push, 2)
struct sSingleHitResult
{
    // The pool's array ctor (CChunkAllocatorST<sSingleHitResult>::AllocItemBlock, 0x2C bytes
    // each): the position and the in-use byte cleared; the rest stays as it is.
    sSingleHitResult()
    {
        nZ = 0;
        nY = 0;
        nX = 0;
        byInUse = 0;
    }
    virtual void Release();                     // 0 (sTargetHitResult.cpp)
    // sub_5AA130 / sub_5AA140 (pointer in esi): the pool getter (in-use byte set) and release
    // (the pointer NULL).
    static sSingleHitResult* New();
    static void Delete(sSingleHitResult** ppResult);
    // sub_5855F0 (hit in eax, message in esi; SkillGlobal.cpp): the kind; kinds 0 / 4 / 5 / 7
    // the flags with the damage (<< 8); 0 / 4 / 5 the states; 4 / 5 the new place; 7 the
    // shield values.
    void Write(CMsg* pMsg) const;

    BYTE            byInUse;        // +04
    BYTE            byKind;         // +05 0 hit, 2 blocked, 4 knocked down, 5 knocked back,
                                    //     7 the shield, 8 none; 0x80 the target died
    BYTE            byFlags;        // +06 1 / 2 normal / critical, 4, 8, 0x10, 0x20
    BYTE            by07;           // +07
    DWORD           dwStates;       // +08 the abnormal states of the hit (sub_590680)
    WORD            wRegionID;      // +0C the new place of a knocked target
    union
    {
        Vector3i    vPos;           // +0E (nX, nY, nZ name the same memory)
        struct
        {
            int     nX;             // +0E
            int     nY;             // +12
            int     nZ;             // +16
        };
    };
    WORD            wShieldLeft;    // +1A what the shield has left
    WORD            wShield1C;      // +1C
    WORD            w1E;            // +1E
    DWORD           dwDamage;       // +20
    DWORD           dwMagDamage;    // +24
    DWORD           dwPhyDamage;    // +28
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(sSingleHitResult, nX) == 0x0E);

C_ASSERT(FIELD_OFFSET(sSingleHitResult, dwDamage) == 0x20);

// Skill::sMoveResult (vftable 0xAFE310; slot 0 0x5AA2A0, chunk 45; 0x14 bytes): the place block
// (+6 region, +8 .. +10 the integer position).
struct sMoveResult
{
    // The pool's array ctor (CChunkAllocatorST<sMoveResult>::AllocItemBlock): the position and
    // the in-use byte cleared.
    sMoveResult()
    {
        nZ = 0;
        nY = 0;
        nX = 0;
        byInUse = 0;
    }
    virtual void Release();                     // 0 (sTargetHitResult.cpp)
    // sub_5AA270 / sub_5AA280 (pointer in esi): the pool getter (in-use byte set) and release
    // (the pointer NULL).
    static sMoveResult* New();
    static void Delete(sMoveResult** ppPlace);
    // sub_5862B0 (place in eax, message in esi; SkillGlobal.cpp): the region and the position.
    void Write(CMsg* pMsg) const;

    BYTE            byInUse;        // +04
    BYTE            by05;           // +05
    WORD            wRegionID;      // +06
    int             nX;             // +08
    int             nY;             // +0C
    int             nZ;             // +10
};

C_ASSERT(sizeof(sMoveResult) == 0x14);

// Skill::sBowShotResult (vftable 0xAFE318; slot 0 0x5AA300, chunk 86; 0x10 bytes): the flight
// block.
struct sBowShotResult
{
    // The pool's array ctor (0x5B2AC0): the in-use byte cleared.
    sBowShotResult()
    {
        byInUse = 0;
    }
    virtual void Release();                     // 0 (0x5AA300)
    // sub_5AA2D0 / sub_5AA2E0 (pointer in esi): the pool getter (in-use byte set) and release
    // (the pointer NULL).
    static sBowShotResult* New();
    static void Delete(sBowShotResult** ppFlight);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwStartTick;    // +08
    DWORD           dwFlightTime;   // +0C
};

C_ASSERT(sizeof(sBowShotResult) == 0x10);

// The definition is in Object/GObjPC_MsgHandler.h. __single_inheritance fixes the member
// pointer of the incomplete type at 4 bytes: CChunkAllocatorST<sAbnormalStatus>::m_pfnInit is one
// DWORD (the pool 0xCE2BD8: +4 m_dw4, +8 the block size), also in the units that instantiate the
// pool before the definition (sTargetHitResult.cpp had the 16-byte general form, C4742).
struct __single_inheritance sAbnormalStatus;

// Skill::sHealData (slot 0 0x5A9E30; pool 0xCE2938): the heal of the parameter block +0x70
// (CGCharSkillBlock::ApplyHeal writes the amounts). The size is not checked here.
struct sHealData
{
    // The pool's array ctor (0x5B0D80, 0x14 bytes each): the in-use byte cleared.
    sHealData()
    {
        byInUse = 0;
    }
    virtual void Release();                     // 0 (0x5A9E30)
    // sub_5A9DF0 / sub_5A9E10 (pointer in esi): the pool getter (+08 .. +10 cleared, in-use byte
    // set) and release (the pointer NULL).
    static sHealData* New();
    static void Delete(sHealData** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD_PTR       dw08;           // +08
    int             nHP;            // +0C
    int             nMP;            // +10
};

// Skill::sTargetHitResult (slot 0 0x5A9F90; pool 0xCE29F8): the hit of one target (the list +8
// of the hit result of the parameter block +0x50). The fields its New clears keep their
// neutral names; the size is not checked here.
struct sTargetHitResult
{
    sTargetHitResult();                         // sub_5A97D0
    // Skill::sTargetHitResult::vf00 (0x5A9F90): taken: the mark cleared, ClearHits,
    // ClearStatus and back to g_SkillTargetHitResultPool; else "why do you about to delete
    // already deleted !!! [sTargetHitResult]" and an assert.
    virtual void Release();                     // 0
    // sub_5A9F20: a block from the pool, the fields it names cleared, the in-use byte set.
    static sTargetHitResult* New();
    // sub_5A9F50 (pointer in ebx): back to the pool (ClearHits / ClearStatus first) while in
    // use, the pointer NULL.
    static void Delete(sTargetHitResult** ppResult);
    // sub_5856D0 (target in eax, message in ecx; SkillGlobal.cpp): the target ID and every hit.
    void Write(CMsg* pMsg) const;

    // sub_597950 (the list +0x64 in ebx): a new abnormal status (Skill::sAbnormalStatus::New) at
    // the end of listStatus; eax the status.
    sAbnormalStatus* NewStatus();
    // sub_593ED0 (target hit in eax, target pushed; sub_593800, CGCharSkillBlock::Update): every
    // status of listStatus joins the target's abnormal states (sub_4A4270); when one did, the
    // states are sent (sub_4A5C60).
    void ApplyStatus(CGObjChar* pTarget);
    // sub_5AA7A0 / sub_5AA800 (the list in edi): every block of listHit / listStatus back to its
    // pool (Skill::sSingleHitResult::Delete / Skill::sAbnormalStatus::Delete), then the list is
    // emptied.
    void ClearHits();
    void ClearStatus();

    BYTE            byInUse;        // +04
    BYTE            by05;           // +05 the damage kind (sub_58E5F0: 0 .. 4)
    BYTE            ab06[2];        // +06
    DWORD           dwTargetID;     // +08
    BYTE            byAttackRate;   // +0C
    BYTE            byKnockdown;    // +0D 'ko' +4
    BYTE            byBlockRate;    // +0E
    BYTE            byCritical;     // +0F 'ck' +0
    DWORD           dw10;           // +10
    BYTE            byBlocked;      // +14 blocked hits
    BYTE            byHits;         // +15
    WORD            w16;            // +16
    DWORD           dwDamage;       // +18 the damage of all hits
    DWORD           dw1C;           // +1C the threat
    DWORD           dwStates;       // +20 the abnormal states of the 'cbuf' part
    DWORD           dw24;           // +24 1: the target moves (knocked down / back)
    WORD            wRegionID;      // +28 its new place
    WORD            w2A;            // +2A
    union
    {
        Vector3     vPos;           // +2C (fX, fY, fZ name the same memory)
        struct
        {
            float   fX;             // +2C
            float   fY;             // +30
            float   fZ;             // +34
        };
    };
    DWORD           dw38;           // +38
    DWORD           dw3C;           // +3C
    DWORD           dw40;           // +40 1: the target dies
    BYTE            byMoveKind;     // +44 8 knocked down, 16 knocked back
    BYTE            by45;           // +45
    WORD            w46;            // +46
    float           fMoveTime;      // +48
    DWORD           dw4C;           // +4C
    DWORD           dw50;           // +50
    DWORD           dw54;           // +54 1: a player's attack killed a living target
    std::list<sSingleHitResult*> listHit;       // +58
    std::list<sAbnormalStatus*> listStatus;     // +64
    sDamageReturnData* pDamageReturn;           // +70 'dmgr' / 'bldr': back to the attacker
    sDamageReturnData* pLinkShare;              // +74 'lkdr': to the partners of the links
    sDamageReturnData* pPartySplit;             // +78 'lkdd': to the party members nearby
    // sub_590680 (target hit result in edx, target in ecx, attacker in esi; skill, shield pushed;
    // ZoeZoeRnd.cpp): the abnormal states of the skill that the target gets: the "resist" states
    // 'fz', 'fb', 'es', 'bu', 'ps', 'zb' (the target's resistance parameters 27 .. 32 and
    // 145 .. 150), the "level" states 'se' .. 'csmp' (the level difference, the target's
    // resistances of CGCharSkillBlock::GetStatusResist) and 'tb'. Every state that the
    // attacker's roll grants is added to listStatus. pdwShield is the 'pw' value of the target's
    // shield (bit 8: the resist states and most level states are blocked unless the skill has
    // 'st'; any shield keeps 'st' away). The mask of the states (0x1000000 for 'tb'); 0 for a
    // vehicle, a fixed damage target (by05 2) or a siege structure.
    DWORD ApplyAbnormalStates(CGObjChar* pTarget, CGObjChar* pAttacker, const RefSkill* pSkill,
                              const DWORD* pdwShield);
};

C_ASSERT(FIELD_OFFSET(sTargetHitResult, dwTargetID) == 0x08);

C_ASSERT(FIELD_OFFSET(sTargetHitResult, fMoveTime) == 0x48);

C_ASSERT(FIELD_OFFSET(sTargetHitResult, listHit) == 0x58);

C_ASSERT(FIELD_OFFSET(sTargetHitResult, listStatus) == 0x64);

C_ASSERT(FIELD_OFFSET(sTargetHitResult, pPartySplit) == 0x78);

// Skill::sHitResult (vftable 0xAFE308; slot 0 0x5AA230, pool 0xCE2C38): the attack result of
// the parameter block +0x50 (sub_585730 writes it). The size is not checked here.
struct sHitResult
{
    sHitResult();                               // sub_5A99C0
    virtual void Release();                     // 0 (sTargetHitResult.cpp)
    // sub_5AA1F0: a block from the pool, the in-use byte set.
    static sHitResult* New();
    // sub_5AA200 (pointer in edi): the targets go back first (ClearTargets), then the result;
    // the pointer NULL.
    static void Delete(sHitResult** ppResult);
    // sub_585730 (result in eax, message in ebx; SkillGlobal.cpp): the hit count, the target
    // count and every target.
    void Write(CMsg* pMsg) const;

    // sub_597A00 (the list +8 in ebx): a new target hit result (Skill::sTargetHitResult::New) at
    // the end of listTarget; eax the target.
    sTargetHitResult* NewTarget();
    // sub_597990 (the list +8 in esi): every target goes back to its pool
    // (Skill::sTargetHitResult::Delete), then the list is emptied.
    void ClearTargets();

    BYTE            byInUse;        // +04
    BYTE            byHitCount;     // +05 hits per target ('mc' kind 2: its +4)
    BYTE            byHit;          // +06 the hit being computed
    BYTE            by07;           // +07
    std::list<sTargetHitResult*> listTarget;    // +08
};

C_ASSERT(FIELD_OFFSET(sHitResult, listTarget) == 0x08);

}  // namespace Skill

// ---------------------------------------------------------------------------------------------
// The pools, defined with the arguments of their dynamic initializers (no init function, 500
// per block, the name; LINKGAP pass): g_SkillMasteryPool / g_SkillPool in ZoeZoeRnd.cpp
// (0x5A2C40 / 0x5A2EC0), the others in sTargetHitResult.cpp (0x5AA860 .. 0x5AD560).

extern CChunkAllocatorST<Skill::sSkillMastery>        g_SkillMasteryPool;         // 0xCE2698

extern CChunkAllocatorST<Skill::sSkill>               g_SkillPool;                // 0xCE26F8

extern CChunkAllocatorST<Skill::sDamageReturnData>    g_SkillDamageReturnDataPool; // 0xCE2818

extern CChunkAllocatorST<Skill::sParasiteData>        g_SkillParasiteDataPool;    // 0xCE2878

extern CChunkAllocatorST<Skill::sLinkSkillData>       g_SkillLinkSkillDataPool;   // 0xCE28D8

extern CChunkAllocatorST<Skill::sHealData>            g_SkillHealDataPool;        // 0xCE2938

extern CChunkAllocatorST<Skill::sSkillActor>          g_SkillActorPool;           // 0xCE2998

extern CChunkAllocatorST<Skill::sTargetHitResult>     g_SkillTargetHitResultPool; // 0xCE29F8

extern CChunkAllocatorST<Skill::sSkillPreEngageData>  g_SkillPreEngageDataPool;   // 0xCE2B18

extern CChunkAllocatorST<Skill::sSingleHitResult>     g_SkillSingleHitResultPool; // 0xCE2B78

extern CChunkAllocatorST<Skill::sAbnormalStatus>      g_SkillAbnormalStatusPool;  // 0xCE2BD8

extern CChunkAllocatorST<Skill::sHitResult>           g_SkillHitResultPool;       // 0xCE2C38

extern CChunkAllocatorST<Skill::sMoveResult>         g_SkillMoveResultPool;      // 0xCE2C98

extern CChunkAllocatorST<Skill::sBowShotResult>       g_SkillBowShotResultPool;   // 0xCE2CF8

extern CChunkAllocatorST<Skill::sAfterEngageSkillActor> g_SkillParamStatusPool;    // 0xCE27B8

// Chunk 59: the pools of the parameter block and of its blocks (the Free addresses read with
// rizin). Defined in chunk 60 with the arguments of their dynamic initializers
// (sTargetHitResult.cpp).
extern CChunkAllocatorST<Skill::sSkillActorData>      g_SkillActorDataPool;       // 0xCE2758

extern CChunkAllocatorST<Skill::sStoneData>           g_SkillStoneDataPool;       // 0xCE2AB8

extern CChunkAllocatorST<Skill::sProtectionWallData>  g_SkillProtectionWallDataPool; // 0xCE2D58

extern CChunkAllocatorST<Skill::sBuffOnOffData>       g_SkillBuffOnOffDataPool;   // 0xCE2DB8

extern CChunkAllocatorST<Skill::sHawkAttackData>      g_SkillHawkAttackDataPool;  // 0xCE2E18

// The Delete helpers: the block goes back only while its in-use byte is set; the pointer is
// cleared either way.
template <class T>
inline void SkillData_Delete(CChunkAllocatorST<T>& pool, T** ppData)
{
    T* pData = *ppData;
    if (!pData)
        return;
    if (pData->byInUse)
    {
        pData->byInUse = 0;
        pool.Free(*ppData);
    }
    *ppData = NULL;
}

// The slot 0 (Release) of a block: a block in use goes back to its pool (the Free is a tail
// jump); else "why do you about to delete already deleted !!! [<name>]" and an assert. eax (the
// Free's or the assert's) is not read by the callers.
template <class T>
inline void SkillData_Release(CChunkAllocatorST<T>& pool, T* pData, const char* pszName)
{
    if (pData->byInUse)
    {
        pData->byInUse = 0;
        pool.Free(pData);
    }
    else
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]", pszName);
        BSAssertFail();
    }
}
