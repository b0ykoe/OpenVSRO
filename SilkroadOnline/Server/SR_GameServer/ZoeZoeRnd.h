#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include "BSLib/StdextHash.h"
#include <list>
#include <vector>
#include "BSLib/DB/Database.h"             // CDBRecordList
#include <string>
#include "BSLib/ChunkAllocator.h"

// ZoeZoeRnd.cpp: CZoeZoeRnd (vftable 0xAFE168, 0x10 bytes), a chance roll that evens out its
// results: every key keeps a bias that the next roll of the key is measured against (the skill
// block's +0x04 with the keys of the roll kinds, CBattleArenaInfo +0x44 with the key 1111).

class CZoeZoeRnd
{
public:
    // sub_599BE0: the vftable and the empty map.
    CZoeZoeRnd();
    // sub_599C40 (CZoeZoeRnd::vf00 0x599DE0 is the deleting destructor): the map is cleared,
    // then destroyed (sub_599E00). eax: the map destructor's result (the callers are
    // destructors).
    virtual ~CZoeZoeRnd();                                  // 0

    // sub_599CC0 (chance in eax, this pushed, key pushed): 1 at a chance
    // of 100 or more, 0 at 0; else a roll of rand() % 101 against the key's bias.
    BOOL Roll(int nChance, DWORD dwKey);

public:
    std::map<DWORD, int>    m_mapBias;      // +04 key -> bias (sub_5A2180 inserts)
};

C_ASSERT(FIELD_OFFSET(CZoeZoeRnd, m_mapBias) == 0x04);

C_ASSERT(sizeof(CZoeZoeRnd) == 0x10);

class CByteStream;

class CMsg;

class CGItem;

class CGObjChar;

namespace Skill
{
struct sSkillActor;
struct sSkillActorData;
struct sSkillPreEngageData;
struct sHitResult;
struct sHealData;
}

struct RefSkill;

namespace Skill
{

struct sDamageReturnData;

struct sLinkSkillData;

struct sSkill;

struct sSkillMastery;

struct sSingleHitResult;

struct sTargetHitResult;

}  // namespace Skill

namespace Skill
{
struct sAfterEngageSkillActor;     // the recovery parameters of an active skill
}  // namespace Skill

struct sGCharAbnormalStatus;

// GCharSkillBlock.cpp: the skill block of a character (CGCharSkillBlock, CGObjChar +0xA30, 0x300
// bytes; layout from its constructor sub_599F10 / sub_59A5E0 and destructor sub_59A420).

// The resistance of the block against one abnormal state kind at one level (sub_5A9FF0 takes it
// from the pool 0xCE2A58 whose slot 0 is Skill::sSkillRecoveryStatus's, 0x5AA020; sub_5AA000
// gives it back): the values of the actions that raise it.
namespace Skill
{
struct sSkillRecoveryStatus
{
    // sub_5A9510 (the class is Skill::sSkillRecoveryStatus; sTargetHitResult.cpp): the vftable,
    // mapValue built, then emptied in the body. byInUse is not touched (the pool's New sets it).
    sSkillRecoveryStatus();
    // 0x5AA020 (sTargetHitResult.cpp): back to the pool, logged "sSkillRecoveryStatus" when it
    // is not in use.
    virtual void Release();                 // 0

    BYTE                        byInUse;    // +04
    BYTE                        ab05[3];    // +05
    std::multimap<DWORD, DWORD> mapValue;   // +08 value -> action ID (sub_5A8DC0 inserts
                                            //     without a duplicate check)

    // sub_599740 (entry in eax): the highest key of mapValue, 0 when it is empty.
    DWORD GetTopValue();
    // The pool getter (one template body with 0x5E3400; in-use byte set) and release (while in
    // use; the pointer NULL).
    static sSkillRecoveryStatus* New();                     // 0x5A9FF0
    static void Delete(sSkillRecoveryStatus** ppEntry);     // 0x5AA000
};
}

C_ASSERT(FIELD_OFFSET(Skill::sSkillRecoveryStatus, mapValue) == 0x08);

// The pool of the entries (0xCE2A58, "sSkillRecoveryStatus"; defined in sTargetHitResult.cpp with
// the other skill pools).
template <class T> class CChunkAllocatorST;

extern CChunkAllocatorST<Skill::sSkillRecoveryStatus> g_SkillRecoveryStatusPool;

// The resistance of the block against one abnormal state kind (17 of them at +0x14, 0x18 bytes
// apart; CGCharSkillBlock::GetStatusResist).
struct SKILL_STATUS_RESIST
{
    // sub_599790 (the eh vector constructor of the block's 17 resistances; sub_59A090 is the
    // destructor): both maps are built, then cleared in the constructor body.
    SKILL_STATUS_RESIST();

    std::map<DWORD, Skill::sSkillRecoveryStatus*> mapByLevel;    // +00
    std::map<CGItem*, DWORD>                    mapByItem;     // +0C (sub_59DEB0)

    // sub_5999E0 (resist in eax; out pointers pushed): the highest level of mapByLevel and the
    // top value of its entry (0 / 0 when empty), and the sum of the item values.
    void Query(int* pnItemSum, int* pnLevel, int* pnValue);
    // sub_599840 (__stdcall resist; action ID, level, value, bRemove): the value of the action
    // joins (bRemove 0) or leaves the entry of the level; an entry without values leaves the
    // map and goes back to its pool.
    void Update(DWORD dwActionID, DWORD dwLevel, DWORD dwValue, BOOL bRemove);
};

C_ASSERT(sizeof(SKILL_STATUS_RESIST) == 0x18);

// The argument of event 2 of a character's command source (a damage taken; sub_593800 and the
// link shares): the source, the damage, the threat (+08) and +0C as the threat's second part.
struct SKILL_DAMAGE_EVENT
{
    DWORD   dwSourceID;     // +00
    DWORD   dwDamage;       // +04
    DWORD   dwDamage2;      // +08
    DWORD   dw0C;           // +0C
    DWORD   dw10;           // +10
    BYTE    by14;           // +14
};

// The NPC data of an 'efr3' skill (sub_485E70's init data: the stack slots of sub_59B8D0's
// second and third arguments; sub_5830B0 builds it the same way).
struct SKILL_SUMMON_INIT
{
    DWORD       dwSkillID;  // +00
    CGObjChar*  pOwner;     // +04
};

// ---------------------------------------------------------------------------------------------
// CGCharSkillBlock (CGObjChar +0xA30)

class CGCharSkillBlock
{
public:
    typedef std::list<Skill::sSkillActor*> ActionList;

    // sub_599F10: the members are built (the 17 resistances by the eh vector constructor), the
    // owner is cleared and the action slots are reset (sub_59A5E0).
    CGCharSkillBlock();
    // sub_59A420: the members are destroyed in reverse order (nothing in the body). eax: the
    // CZoeZoeRnd destructor's result (the callers are destructors).
    ~CGCharSkillBlock();

    // sub_59E840 (block in edi; CGObjChar::vf211, sub_593800): the owner stops moving at its
    // move angle (slot 300 with 1).
    void UpdateCast();
    // sub_59BB80 (__stdcall; CGObjChar::UpdateStates): the recovery parameters (+0x274) run out
    // or apply (sAfterEngageSkillActor::Update), the damage return blocks (+0x280) hit the owner (a
    // riding player's cart / vehicle / pet takes them), the returned hits (+0x28C) give their
    // abnormal states, the buffs (+0x268) run event 2 (a 'skc' bit 0 buff of a moving owner
    // ends first); last the ended actions are sent.
    void Update();
    // sub_59C820 (__stdcall; CGObjChar::vf214): every list, map and vector of the block is
    // emptied, the skill / mastery records go back to their tables (5 / 6), the owner is
    // cleared and the action slots are reset.
    void Release();
    // sub_59CDC0 (block in eax, stream in esi, mode pushed; CGObjChar::vf293): the count of the
    // active timed buffs (Param1 3, state 2, not the target side of a 'lnks' buff), then per
    // buff the skill ID, the action ID, with mode 1 the remaining time, with 'efta' the actor
    // BYTE +0x20.
    void WriteToStream(CByteStream* pStream, int nMode);
    // sub_5A0100 (__stdcall; CGObjChar::vf348): the active buffs that are not timed (Param1 3)
    // nor 'cbuf' / 'nbuf' / 'bbuf' end (event 6), the casting slot is cleared, the ended actions
    // are sent.
    void StopAll();
    // sub_59FF80 (__stdcall; CGObjChar::StopActions with 0, CGObjPC::DieDefault / DieInSiege
    // with 1): the buffs end (event 6) that have no 'cbuf' and either bAll is set or they are
    // active and the casting action or a timed buff with 'ao' / 'pw'; with bAll the casting slot
    // is cleared.
    void Stop(int bAll);
    // sub_59E130 (block in eax, character in ebx): TRUE when pChar sees the block's owner: no
    // hide buff, the owner's own 'dttp' buff beats the hide, or pChar's 'dtt' buff beats it
    // (the masks share a bit and the level is at least the hide's). FALSE without pChar.
    BOOL IsIncompatibleWith(CGObjChar* pChar);

    // Chunk 10 (GCharSkillBlock.cpp).
    // sub_59B070 (damage return block in eax, block pushed; Update): the damage of the block
    // (capped at 0xFFFFFF) hits the owner (slot 319 kind 1); a lethal one is dealt as the
    // owner's whole HP by the source (no source for a player hit by a player it may not damage,
    // or for a COS). 0xB0BC kind 1 {skill ID, 0x80 when lethal, the owner's game ID, the count
    // and three bytes of every amount} to the region.
    void ApplyDamageReturn(Skill::sDamageReturnData* pData);

    // sub_59EDC0 (operation in eax, block in edx, success in cl; skill and value pushed;
    // AQ_SkillManager::OnComplete / OnFail): the answer of a _skill_manage to the owner (taken
    // as a player). A failure disconnects the owner (reason 4); a success sends {1, value}
    // (0xB0A1, operation 0), {1, skill, (BYTE)value} (0xB0A2 / 0xB203, operations 1 / 3) or
    // {1, value or, when it is 0, skill} (0xB202, operation 2), then slot 334 of the owner. An
    // unknown operation asserts.
    void OnSkillManage(int nOp, BOOL bSuccess, DWORD dwSkillID, DWORD dwValue);
    // sub_59B7C0 (block in ebx, message in edi; CGObjChar::vf383): nothing for a dead (2 / 3)
    // owner, motion 18 or a cast with 'ao'; else the request's target block is read and
    // engaged. eax: 0 or PreEngage's result.
    int OnRequest(CMsg* pMsg);
    // sub_59B840 (skill ID in edi, block and target ID pushed; CGItemExpendable's siege skill
    // items, was GObjChar_UseSiegeSkill): the checks of OnRequest, then a target block of the
    // skill and the target is engaged. 0 or PreEngage's result.
    int UseSkillOnTarget(DWORD dwSkillID, DWORD dwTargetID);
    // sub_59B480 (__stdcall block, target block; chunk 107): the skill of the target block is
    // engaged: an unknown skill sends 0x3003 (the block freed, 0). A parameter block and an
    // action take the block; 'fitp' turns the owner to the place of the first target; without
    // the abnormal mask +0xA08 a skill with 'nmf' and 'curl' sends 0x3049 (0). A riding player
    // target hands the cast to his cart / vehicle / pet; Activity 2 stops the owner; the chain
    // skill goes to the parameter block +0x78 (m_pChainSkill). The buffs of flag 2 end, the action
    // runs event 0, a non-player's command source gets event 4 with the cast delay, and a
    // handled action that is no buff is deleted. 1.
    int PreEngage(Skill::sSkillPreEngageData* pTargets);
    // sub_59ACD0 (__stdcall; CGObjPC::vf391 and the revival, was SkillBlock_Sub59ACD0): every
    // learned passive skill (Activity 0) is engaged again (event 3).
    void EngagePassiveSkills();
    // sub_5A1C10 (skill ID in eax, block pushed; CSocketOptionOP::PutonTheBindingItem): the skill
    // of a binding option joins m_mapSkill in state 3, a passive one is engaged, the lists are
    // rebuilt. 0 for an unknown ID, else 1.
    int GrantSkill(DWORD dwSkillID);
    // sub_59BFE0 (__thiscall; skill ID; the learn request of a player, no caller ported yet):
    // CanLearnSkill (0x340C: the abuser is logged and disconnected); the lower level of the
    // group ends and leaves (record, map), the new level gets a record, the lists are rebuilt,
    // a passive skill is engaged, the _skill_manage job (op 0) is posted, the skill points are
    // paid and logged (27). An error goes to the peer as 0xB0A1 {2, error}.
    void LearnSkill(DWORD dwSkillID);
    // sub_59C4E0 (__thiscall; mastery ID, levels; CGObjPC::OnMasteryReq): the mastery rises by
    // byAmount: the race limits (0: a sum of 330, 1: 240 and twice the level), the level, the
    // skill points of the levels (record), the _skill_manage job (op 1); the points are paid and
    // logged (26). 1; an error goes to the peer as 0xB0A2 {2, error} and returns 0.
    int RaiseMastery(DWORD dwMasteryID, BYTE byAmount);
    // sub_59ECD0 (__stdcall; Update, Stop, StopAll): 0xB072 {count, the action IDs} of the
    // ended actions (+0x298) to the region, then the vector is emptied.
    void SendEndedActions();

    // Chunk 6 (GCharSkillBlock.cpp).
    // sub_59D760 (__thiscall): the learned skill (+0x2A8) of the group with the highest level.
    const RefSkill* FindTopSkillOfGroup(DWORD dwGroupID);
    // sub_59E430 (block in eax, action pushed): the action leaves the links +0x2E0.
    void RemovePartyLink(Skill::sSkillActor* pAction);
    // sub_59E270 (block in eax, action pushed; PreEngage, CGItemExpendable::sub_59F020): the
    // buff pAction leaves m_listBuff: its skill's parameters (RemoveSkillParams), its entries of
    // the owner's parameter keeper, the action itself (Skill::sSkillActor::Delete). FALSE when it is not
    // in the list.
    BOOL RemoveBuff(Skill::sSkillActor* pAction);
    // sub_59F020 (__thiscall, ecx unused; block, buff pushed; CGItemExpendable's transform
    // scroll with m_pTransformBuff, was GObjPC_Sub59F020): an active buff (+0x10 1) ends
    // (event 6; 3 sends 0xB072 {1, its action ID} to the region) and leaves the block
    // (RemoveBuff): 1. A buff that is not in m_listBuff is deleted (Skill::sSkillActor::Delete); 0, also
    // for NULL or an inactive buff.
    BOOL EndBuff(Skill::sSkillActor* pAction);
    // sub_5A1A40 (skill in eax, block pushed; PreEngage): the delay of the cast: the reuse delay
    // (+0x7C), or for an Activity 2 skill with an action duration (casting time + duration) *
    // the owner's parameter 140 / 100.
    int GetCastDelay(const RefSkill* pSkill);
    // sub_59E450 (__stdcall): 0x3400 when the character may learn the skill, else the error.
    WORD CanLearnSkill(DWORD dwSkillID);
    // sub_59E710 (block in esi): the basic attack skill of the weapon, 0 for a non-player.
    DWORD GetBasicAttackSkillID();
    // sub_59E750 (mastery in eax, block pushed): the level of the mastery, 0 without it.
    BYTE GetMasteryLevel(DWORD dwMasteryID);
    // sub_59E770 (skill in eax, block in edi): the higher level of the skill's masteries.
    BYTE GetSkillMasteryLevel(const RefSkill* pSkill);
    // sub_5A02A0 (skill in eax, block in ebx): the skill's parameters leave the map +0x240.
    INT_PTR RemoveSkillParams(const RefSkill* pSkill);
    // sub_5A16C0 (__stdcall): ends the buffs that end on the flags or overlap pOther.
    void EndBuffsByFlags(BYTE byFlags, const RefSkill* pOther);
    // sub_5A1890 (block in edx): the masteries of the two highest levels.
    void GetTopMasteries(DWORD* pdwFirst, DWORD* pdwSecond);
    // sub_5A1A20 (chance in eax, block in edx, flags in ecx): TRUE when the roll succeeds.
    BOOL Roll(int nChance, DWORD dwFlags);
    // sub_59D6F0 (block in eax, ID pushed): the mastery entry of the map +0x234 whose state
    // +0x0C is not 3, else NULL.
    Skill::sSkillMastery* FindMastery(DWORD dwMasteryID);
    // sub_59E650 (block in eax, TypeID pushed): the basic attack skill of the weapon kind
    // (TypeID bits 11 .. 15; a TypeID without them counts as kind 1, kind 16 is the fortress
    // weapon of the owner's country) when it is learned, else 0. A player with a transform buff
    // whose skill has 'msch' 1 gets the first default skill of the look he took (0 without
    // one).
    DWORD GetWeaponSkillID(WORD wTypeID);
    // sub_59D040 (stream in esi, block pushed; CGObjPC::WriteToStream): a 0, then 1 / mastery
    // ID / level per ID of m_vec2B8, 2; a 0, then 1 / skill ID / 1 per ID of m_vecSkillID, 2.
    void WriteSkillListToStream(CByteStream* pStream);
    // sub_59EA40 (ID in edi, block pushed; CGItemEquip::AttachMagicOptByItemOptLevel,
    // LoadPCSkills): a skill entry without record in state 3 for the reference skill of the ID
    // (the map keeps an existing entry of the ID). 0 for an unknown ID, else 1.
    int AddGrantedSkill(DWORD dwSkillID);
    // sub_5A1CE0 (__stdcall block, ID; CSocketOptionOP::PutoutTheBindingItem): the skill leaves
    // the learned skills and its buffs end; then RebuildSkillLists.
    void RemoveGrantedSkill(DWORD dwSkillID);
    // sub_59A680 (skill list in eax; block, player, mastery list pushed; CGObjPC::vf212): the
    // skill records (unknown reference skills are logged and dropped) and the mastery records
    // (an unknown reference mastery asserts and fails: FALSE) leave the lists for the maps, the
    // fortress weapon skill of the country is added (logged when it fails), the owner set, the
    // overlap bits / flags and the last skill cleared, the ID lists rebuilt and the delays of
    // the owner's cool time block cleared. TRUE.
    BOOL LoadPCSkills(CDBRecordList* pSkillList, CGObjChar* pOwner, CDBRecordList* pMasteryList);

    // Chunk 7 (GCharSkillBlock.cpp).
    // sub_59B220 (block in eax; result, skill pushed): 0xB0BC kind 2 (the character's game ID,
    // the skill ID, the attack result) to the region of the character.
    void SendSkillResult(const Skill::sHitResult* pResult, const RefSkill* pSkill);
    // sub_59B2A0 (__stdcall): 0xB0BC kind 3 (the game ID of the skill object, the attack result)
    // to the region of the character (eax as above).
    void SendObjectResult(DWORD dwObjectID, const Skill::sHitResult* pResult);
    // sub_5A09F0 (block in ebx, skill in esi; character, heal block pushed): the HP / MP of
    // 'heal' (+0x324: HP, HP percent of the maximum, MP, MP percent), raised by the parameters
    // 170 / 171 of the block's character and the weapon values of 'mwhh' / 'mwmh' of pChar.
    // With a heal block the amounts go into it; else the character recovers them (flag 0x40)
    // and a player pChar triggers OnHeal.
    void ApplyHeal(const RefSkill* pSkill, CGObjChar* pChar, Skill::sHealData* pHeal);
    // sub_5A1AD0 (block in eax, character in edi): the character is an enemy (slot 355) and may
    // be attacked (slot 393: a player with mode 3, else 1 after slot 10); a riding player target
    // (slot 336) is not. eax: the slot 393 result or 0.
    int IsAttackableTarget(CGObjChar* pChar);
    // sub_5A1B70 (character in edi, block in esi): both are players of the same party.
    BOOL IsPartyMember(CGObjChar* pChar);
    // sub_5A1BB0 (block in esi; character pushed): the block's character is a siege object (slot
    // 244: its slot 402) or a type-4 siege structure (slot 252: its slot 401) of the guild of
    // the player pChar (a guild ID 0 never matches).
    BOOL IsOwnGuildSiegeObject(CGObjChar* pChar);

    // Chunk 7b / 7c (GCharSkillBlock.cpp).
    // sub_59DE50 (index in eax, level out in edx, value out in ecx; block, item sum out
    // pushed): SKILL_STATUS_RESIST::Query of the resistance nIndex (+0x14 + 0x18 * nIndex).
    void GetStatusResist(int nIndex, int* pnLevel, int* pnValue, int* pnItemSum);
    // sub_5A0B80 (__stdcall block; attacker, skill, target hit, single hit, bBlocked): the buffs
    // of the block's character answer one hit of pAttacker's skill: 'dmgr' (+0x204, else +0x208)
    // and, for a blocked hit only, 'bldr' (+0x2FC) return a share of the damage to the attacker
    // (pHit->pDamageReturn), the links +0x2C8 ('lkdr') give a share to their partners
    // (pLinkShare), 'lkdd' (+0x20C) splits a share over the party members within 1000
    // (pPartySplit), 'dgmp' (+0x1FC) moves a share to the MP, 'abnb' (+0x200) gives the
    // attacker within range the buff's abnormal states (a new target hit result of the
    // attacker's block, list +0x28C). Last the buffs +0x2D4 whose 'skc' matches the skill's
    // 'att' may end (roll kind 75).
    void ApplyDefenderBuffs(CGObjChar* pAttacker, const RefSkill* pSkill,
                            Skill::sTargetHitResult* pHit, Skill::sSingleHitResult* pSingle,
                            BOOL bBlocked);
    // sub_59EC90 (block in eax, hit pushed): pHit at the end of the list +0x28C (the hits the
    // character's buffs gave back).
    void AddReturnedHit(Skill::sTargetHitResult* pHit);

    // Chunk 8 (GCharSkillBlock.cpp).
    // sub_59AD90 (block in eax, error pushed): 0xB070 {2, error} to a player's peer, else event
    // 4 (-1, 0) of the command source. eax: the result of that call.
    int SendError(WORD wError);
    // sub_49A1B0 (block in eax; GItemExpendable.cpp, CGItemExpendable::vf307 with player
    // +0xA30, sub_4AE590): the DWORD at the reference of the transform buff m_pTransformBuff
    // (+0x1F0; its +0x18, then +8 and the pointer at +0x4A4), 0 without one.
    DWORD Sub49A1B0() const;
    // sub_59AE10 (block in eax; kind, error, action ID, bForce pushed): a non-player's command
    // source gets event 5 (kind, 0); a gold pet (slot 270) or a monster sends only with bForce.
    // 0xB071 {kind; 1: action ID, DWORD 0, BYTE 0; else: error, action ID} to the region.
    void SendResult(BYTE byKind, WORD wError, DWORD dwActionID, int bForce);
    // sub_59AF00 (parameter block in eax, skill in ecx; block pushed): 0xB0BD {the owner's game
    // ID, the skill ID, the action ID (+0x0C; 0 without a parameter block); the parameter
    // block's BYTE +0x20 with skill +0x4B0, DWORD +0x24 with one of +0x508 / +0x518 / +0x52C,
    // DWORD +0x28 with +0x2C8} to the region (eax: its result). Asserts the skill and the owner.
    void SendBuffData(Skill::sSkillActorData* pParams, const RefSkill* pSkill);
    // sub_59D600 (skill ID in edi, block in esi; PC_BLOCK_1F40::IsSkillReady): the skill data
    // when the character may use the skill (a riding player, a transform buff with first value 1
    // or a learned skill not in state 2), else 0.
    const RefSkill* FindUsableSkill(DWORD dwSkillID);
    // sub_59D680 (block in eax, ID pushed): the learned skill (+0x228) not in state 2, else NULL.
    Skill::sSkill* FindLearnedSkill(DWORD dwSkillID);
    // sub_59D870 (__stdcall block; skill, caster): FALSE when a buff of the list +0x268 keeps
    // the skill out; a buff the new one replaces is switched off (+0x10). Then the overlaps of
    // +0x37C and Action_Overlap (HasOverlap) must be free.
    BOOL CanApplyBuff(const RefSkill* pSkill, CGObjChar* pCaster);
    // sub_59DC00 (block in edi; overlap, bClear pushed): the bits of the bytes 0 .. 2 of the
    // overlap in +0x1B0 set or cleared.
    void SetOverlapBits(DWORD dwOverlap, BOOL bClear);
    // sub_59DC80 (block in eax, skill in ebx; target pushed): 0x300C when a link buff (list
    // +0x268) of the same 'lnks' kind already holds the target, 0x3037 ('qest' and 'trap') /
    // 0x3029 when the links of the kind are full; else 0.
    WORD CheckPartyLink(const RefSkill* pSkill, CGObjChar* pTarget);
    // sub_59DDF0 (block in eax): bit 0 of the flags +0x1D0.
    int IsFlag0Set();
    // sub_59DF20 (__stdcall block, mask, action ID; level in ebx, value in edi, bRemove in esi):
    // SKILL_STATUS_RESIST::Update of each resistance whose bit (0x40 .. 0x1000000) the mask has.
    void UpdateStatusResist(DWORD dwMask, DWORD dwActionID, DWORD dwLevel, DWORD dwValue,
                               BOOL bRemove);
    // sub_59E220 / sub_59E300 / sub_59E370 / sub_59E3E0 (__thiscall; action pushed): an action
    // with a target block and a parameter block at the end of the list +0x268 (buffs), +0x2C8
    // (links), +0x2D4 (breakable buffs) or +0x2E0 (party links).
    void AddAction(Skill::sSkillActor* pAction);
    void AddLink(Skill::sSkillActor* pAction);
    void AddBreakable(Skill::sSkillActor* pAction);
    void AddPartyLink(Skill::sSkillActor* pAction);
    // sub_59E350 / sub_59E3C0 (block in eax, action pushed): std::list::remove of the action
    // from +0x2C8 / +0x2D4.
    void RemoveLink(Skill::sSkillActor* pAction);
    void RemoveBreakable(Skill::sSkillActor* pAction);
    // sub_59E8F0 (parameter block in eax; block, state, target block pushed): 0xB070 {1, state,
    // the skill ID, the owner's game ID, the action ID, the target ID, the result flags (+0x4C)
    // and the results they name} to the region.
    void SendCastStart(Skill::sSkillActorData* pParams, WORD wState, Skill::sSkillPreEngageData* pTargets);
    // sub_59EAC0 (block in eax, ID pushed): the learned skill leaves the map +0x228 and its pool.
    void RemoveSkill(DWORD dwSkillID);
    // sub_59EB30 (block in eax, character pushed): the map +0x228 holds the ten default skills of
    // the character's reference object (+0x34 -> +0x18 -> +0x260); unknown IDs are dropped.
    // (sub_59A9D0, LearnDefaultSkills, is another function.)
    void ResetDefaultSkills(CGObjChar* pChar);
    // sub_59A9D0 (__stdcall block, character; CGObjNPC::Initialize and both siege Initialize
    // slots): the ten default skills of the character's reference object and the 20 skills of
    // its RefObjCharExtraSkill row (when there is one) join the map +0x228 (unknown IDs are
    // dropped); then the owner is pChar and the overlap bits are cleared. TRUE.
    BOOL LearnDefaultSkills(CGObjChar* pChar);
    // sub_59EC10 / sub_59EC50 (block in eax, value pushed): push_back to +0x274 / +0x280.
    void AddParamStatus(Skill::sAfterEngageSkillActor* pStatus);
    void AddDamageReturn(Skill::sDamageReturnData* pData);
    // sub_5A02E0 (skill in eax, block pushed): the five parameters at +0x388 of the skill (up to
    // the first NULL) go into the map +0x240 by their first DWORD.
    void AddSkillParams(const RefSkill* pSkill);
    // sub_5A0330 (block in eax, ID pushed): the parameter of the ID in the map +0x240 (the
    // pointer to its DWORDs), NULL without one.
    const DWORD* FindParam(DWORD dwParamID);
    // sub_5A0650 (__stdcall block, character, skill, amount): a heal ('H' skill, BYTE +0x166) by
    // the block's character: the members of the AI squad of the owner's game ID that are
    // mercenaries / siege objects / monsters (CGObjChar::IsAliveSiegeOrMonster) get event 2 from pChar with half
    // the amount (for a player pChar the block's link takes its share first).
    void OnHeal(CGObjChar* pChar, const RefSkill* pSkill, int nAmount);
    // sub_5A0850 (HP percent in eax, HP in ecx, block in esi; character, MP, MP percent, skill
    // pushed): the heal of an action: the percent of the maximum HP (+0x598), or HP raised by
    // the percent, MP raised by its percent, then the parameters 170 / 171 and 'mwhh' / 'mwmh'
    // of pChar; the block's character recovers them (flag 0x40) and a player pChar triggers
    // OnHeal.
    void ApplyActionHeal(DWORD dwHPPercent, int nHP, CGObjChar* pChar, int nMP,
                         DWORD dwMPPercent, const RefSkill* pSkill);

    // The functions of the earlier parts (their BYTE* free functions before; GCharSkillBlock.cpp).
    // sub_59AFF0 (__stdcall block, skill; link in eax): 0xB0BE to the character's peer (the
    // skill ID, link +0x14, link +0x10, the link's string). eax: the send result.
    BOOL SendLinkData(const RefSkill* pSkill, const Skill::sLinkSkillData* pLink);
    // sub_59B300 (status in eax, block in ebx): the end of status 24 for a living character.
    void OnStatus24End(sGCharAbnormalStatus* pStatus);
    // sub_59DB10 (block in edi): a byte of the overlap is set in +0x1B0 or is one of the
    // overlap bytes of the skill being cast.
    BOOL HasOverlap(DWORD dwOverlap);
    // sub_59DE00 (block in edx, value in edi, parameter block or NULL in esi): the flags +0x1D0.
    void UpdateFlags(DWORD dwValue, Skill::sSkillActorData* pParams);
    // sub_59DEB0 (item in eax, block in ecx): the item leaves mapByItem of the 17 resistances.
    void RemoveItemResists(CGItem* pItem);
    // sub_59DE70 (index in eax, value in edx, source in ecx, block pushed; was the free
    // ParamBlock_AddSourceValue): (source, value) into mapByItem of the resistance nIndex
    // (map::insert: a source already there keeps its value). The source is an item, or the
    // NPC / siege structure itself for its reference resistances.
    void AddItemResist(int nIndex, DWORD dwValue, void* pSource);
    // sub_59E7C0 (block in eax): the sum of BYTE +0x20 of the entries (+8) of the map +0x234
    // whose BYTE +0x0C is not 3.
    int SumMasteryLevels();
    // sub_59E870 (block in eax; sub_4E30D0, sub_60C4B0): the highest BYTE +0x20 of the entries
    // (+8) of the map +0x234 whose BYTE +0x0C is not 3, 0 without one (al).
    BYTE GetMaxMasteryLevel();
    // sub_59AC40 (__stdcall block; CGameWorld's world entry of a GM): every skill of
    // g_listHarmonySkill goes into the map +0x228 as a new skill in state 3 (dw08 0). The insert
    // keeps an existing entry of the ID; the new skill then stays taken in its pool.
    void AddHarmonySkills();
    // sub_59EF90 (block in eax, skill ID in ebx, action ID in edi): the buff (m_listBuff) of the
    // skill in stage 1 or 2 (of the action when dwActionID is not 0), NULL without one.
    Skill::sSkillActor* FindBuff(DWORD dwSkillID, DWORD dwActionID);
    // sub_59F7B0 (block in eax; code name, count, value pushed): deletes nCount items of the
    // code name from the character's inventory slot by slot (InquireSameItem / DelItem_EXT).
    // 0x7805: too few items, 0x7803: a deletion failed, 0x7800: done.
    WORD DeleteItems(const char* pszCodeName, int nCount, DWORD dwValue);
    // sub_5A0240 (block in eax, owner pushed): every buff of the block leaves the parameters of
    // pOwner (the skill block of a silk pet loses the buffs of its owner).
    void RemoveOwnerBuffs(CGObjChar* pOwner);
    // sub_5A03A0 (__stdcall block; owner, damage): the partner of the character's link takes
    // its share (the first value of 'lkag' in percent) of *pnDamage; pOwner's command source
    // gets event 2.
    void ShareDamageWithLink(CGObjChar* pOwner, int* pnDamage);
    // sub_5A04A0 (amount in eax, block in ecx): every active link of the list +0x2E0 recovers
    // its share (the 'lkdh' percentages of amount / count, at most the third value) of HP / MP.
    void RecoverLinks(DWORD dwAmount);

    // Chunk 9 (GCharSkillBlock.cpp).
    // sub_59B8D0 (__stdcall block; skill, item serial, value): the skill of an item / a
    // transaction / a monster capsule. 'cbuf' with 'dura': a timed job of the player (kind 0,
    // the skill ID, the duration in seconds, the item serial). Else a target block (flags 0x20,
    // with 'msch' +0x20 = dwValue) must pass CheckSkillPreEngageCondition_2 (0xFFFF; an error
    // goes to SendError: FALSE); 'efr3' summons an NPC of table 0x1C at the owner's world (with
    // 'lnks' a link action to it: SendLinkData, AddAction); otherwise a buff action in state
    // 0x3000 (AddAction, SendCastStart, SendResult) whose parameter block is renewed. TRUE.
    BOOL UseSkill(const RefSkill* pSkill, __int64 nItemSerial, DWORD dwValue);
    // sub_59F0C0 (block in eax, skill ID in ebx): FindBuff (any action) and End with a
    // reason.
    void EndBuff(DWORD dwSkillID);
    // sub_59F0E0 (__stdcall block; sub_4E7160, sub_50F4E0): after an equipment change the active
    // buffs with 'reqi' (actor BYTE +0x20 1) are checked against the items: the buff of an
    // active skill (Basic_Activity) whose items are gone ends (not the SKILL_CH_FIRE_SHIELD_
    // ones); a passive one is applied again (sSkillActor::ApplyCharParams, +0x10 1) or taken off
    // ('real', the parameters, CParamKeeper, +0x10 0).
    void ReapplyItemBuffs();
    // sub_59F410 (level in al, block in ecx; code name, skill ID, flags pushed): 0x7800 when the
    // skill may go down to byLevel: 0x7801 not usable, 0x7802 not above byLevel, 0x7803 nothing
    // to pay / no item levels, 0x7804 too little gold (flags bit 0), the DeleteItems check (value
    // 1), 0x7806 a learned skill needs the group (above byLevel).
    WORD CheckSkillWithdraw(BYTE byLevel, const char* pszCodeName, DWORD dwSkillID,
                            DWORD dwFlags);
    // sub_59F610 (block in eax; code name, mastery ID, level, flags pushed): the same for a
    // mastery (0x7806: a learned skill needs the mastery above byLevel; the items only with flags
    // bit 1).
    WORD CheckMasteryWithdraw(const char* pszCodeName, DWORD dwMasteryID, BYTE byLevel,
                              DWORD dwFlags);
    // sub_59F8B0 (__stdcall block; code name, skill ID, level, flags; CGObjPC::OnSkillRestoreReq):
    // the skill goes down to byLevel (the level of its chain, or away): its buffs end, its
    // record is released, the lower level gets a new record (a passive one is engaged), the
    // _skill_manage job (op 2) is posted, then the items, the gold (flags bit 0) and the skill
    // points. 0x7800, 0x7801 for a bad code name, else the check's error or 0x7803.
    WORD WithdrawSkill(const char* pszCodeName, DWORD dwSkillID, BYTE byLevel, DWORD dwFlags);
    // sub_59FD60 (flags in eax; block, code name, mastery ID, level pushed;
    // CGObjPC::OnSkillRestore2Req): the mastery goes down to byLevel (op 3), the same way.
    WORD WithdrawMastery(DWORD dwFlags, const char* pszCodeName, DWORD dwMasteryID,
                         BYTE byLevel);
    // sub_59D3B0 (__stdcall): for a player the ID vectors rebuilt from the maps: m_vec2B8 the
    // IDs of the masteries not in state 3, m_vecSkillID per skill not in state 2 (and not
    // UI_SkillColumn 0xFF) the ID of the highest learned level of its group, once.
    void RebuildSkillLists();

private:
    // sub_59A5E0 (block in eax; the constructor, Release): the action slots +0x1D8 .. +0x224 and
    // +0x2F0 .. +0x2FC cleared.
    void ResetActionSlots();

public:
    CGObjChar*                          m_pOwner;               // +000
    CZoeZoeRnd                          m_Rnd;                  // +004 the rolls (Roll)
    SKILL_STATUS_RESIST                 m_aStatusResist[17];    // +014
    DWORD                               m_dw1AC;                // +1AC
    unsigned __int64                    m_aqwOverlap[4];        // +1B0 256 overlap bits
    DWORD                               m_dwFlags;              // +1D0 bit 0
    DWORD                               m_dw1D4;                // +1D4
    Skill::sSkillActor*                       m_pCasting;             // +1D8 (+0x18 -> +8 the skill)
    Skill::sSkillActor*                       m_pShieldBuff;          // +1DC 'pw'
    Skill::sSkillActor*                 m_pSummonAction;        // +1E0 the summon (its hawk
                                                                //      block: time, target)
    Skill::sSkillActor*                       m_pLinkedAction;        // +1E4
    Skill::sSkillActor*                 m_pHitmBuff;            // +1E8 'hitm' on the owner
    Skill::sSkillActor*                       m_pHideBuff;            // +1EC 'hide'
    Skill::sSkillActor*                       m_pTransformBuff;       // +1F0 (skill +0x4A4)
    Skill::sSkillActor*                       m_pSpeedBuff;           // +1F4 'hste' / 'hst2'
    Skill::sSkillActor*                       m_pAction1F8;           // +1F8 'rpkt'
    Skill::sSkillActor*                       m_pManaShieldBuff;      // +1FC 'dgmp'
    Skill::sSkillActor*                       m_pAbnormalReturnBuff;  // +200 'abnb'
    Skill::sSkillActor*                       m_pDamageReturnBuff;    // +204 'dmgr'
    Skill::sSkillActor*                       m_pDamageReturnBuff2;   // +208 'dmgr' (second)
    Skill::sSkillActor*                       m_pPartySplitBuff;      // +20C 'lkdd'
    Skill::sSkillActor*                       m_pLink;                // +210 the character's link
    Skill::sSkillActor*                       m_pStoneBuff;           // +214 'stns' (slot 360)
    Skill::sSkillActor*                       m_pAction218;           // +218
    Skill::sSkillActor*                       m_pAction21C;           // +21C 'dtt'
    Skill::sSkillActor*                       m_pAction220;           // +220 'dttp'
    const RefSkill*                     m_pChainSkill;          // +224 the skill a chain goes on with
    std::map<DWORD, Skill::sSkill*>     m_mapSkill;             // +228 the learned skills
    std::map<DWORD, Skill::sSkillMastery*> m_mapMastery;        // +234 by mastery ID
                                                                //      (+0x0C state, +8 ->
                                                                //      +0x20 the level)
    stdext::hash_map<DWORD, const DWORD*> m_mapParam;           // +240 the active parameters
    ActionList                          m_listBuff;             // +268
    std::list<Skill::sAfterEngageSkillActor*>      m_listParamStatus;      // +274
    std::list<Skill::sDamageReturnData*> m_listDamageReturn;    // +280 (Update)
    std::list<Skill::sTargetHitResult*> m_listReturnedHit;      // +28C
    std::vector<DWORD>                  m_vecEndedActionID;     // +298 (SendEndedActions)
    std::vector<DWORD>                  m_vecSkillID;           // +2A8 the learned skill IDs
    std::vector<DWORD>                  m_vec2B8;               // +2B8 (element type unknown)
    ActionList                          m_listLink;             // +2C8 'lkdr'
    ActionList                          m_listBreakable;        // +2D4
    ActionList                          m_listPartyLink;        // +2E0 (size +0x2E8)
    DWORD                               m_dwLastSkillID;        // +2EC a player's last area
                                                                //      skill (sub_58CB70)
    DWORD                               m_dw2F0;                // +2F0
    DWORD                               m_dw2F4;                // +2F4
    Skill::sSkillActor*                       m_pAction2F8;           // +2F8 'msr'
    Skill::sSkillActor*                       m_pBlockReturnBuff;     // +2FC 'bldr'
};

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_aStatusResist) == 0x14);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_aqwOverlap) == 0x1B0);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_pCasting) == 0x1D8);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_pStoneBuff) == 0x214);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_mapSkill) == 0x228);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_mapParam) == 0x240);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_listBuff) == 0x268);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_listReturnedHit) == 0x28C);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_vecSkillID) == 0x2A8);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_listLink) == 0x2C8);

C_ASSERT(FIELD_OFFSET(CGCharSkillBlock, m_dwLastSkillID) == 0x2EC);

C_ASSERT(sizeof(CGCharSkillBlock) == 0x300);

// sub_5A2940 (parameter in eax, the map +0x240 in ecx) is stdext::hash_map::erase(key) of
// m_mapParam: the count of the erased parameters.
// sub_599CC0 (the roll of CGCharSkillBlock::Roll): CZoeZoeRnd::Roll (ZoeZoeRnd.h).

class CGObjChar;

struct SKILL_AREA;

// SkillArea.cpp: the target collections of the area kinds 1 and 2 (the table 0xC63F64 that
// sub_58CB70 calls; kinds 3 .. 7 are sub_58B160 .. sub_58CA60 of GS61). The targets go into the
// std::vector<SKILLOBJ_TARGET> at +0x3C of the target block. eax: the index of the cell the
// search ended at, or (the maximum count reached) the maximum (kind 1) / the count (kind 2).

// sub_58A020 (__cdecl): around the caster; a monster caster starts with an empty list.
DWORD SkillArea_CollectAroundCaster(CGObjChar* pCaster, CGObjChar* pExcluded,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag);

// sub_58A7C0 (__cdecl): around the target (0 without one; nothing when the list has more than
// one entry; a 0x3D0 skill against a player empties it first).
DWORD SkillArea_CollectAroundTarget(CGObjChar* pCaster, CGObjChar* pTarget,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag);

// sub_58BEF0 (__cdecl; one of the kinds 3 .. 7 of the table): the caster (area flag 1) and the
// living members of the caster's party (any member with 'resu') in the near regions of the same
// world within the area radius. eax: 0 when the caster is no player or has no party, else the
// head node of the party's member list (what the loop leaves).
DWORD SkillArea_CollectParty(CGObjChar* pCaster, CGObjChar* pExcluded, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag);

// sub_58B160 (__cdecl; kind 3): the line from the caster towards the target (or, with flag 0x40
// of the target block, towards the point +0x30 in the region +0x2C; the target is then not
// excluded and the list is emptied), Y dropped, as long as the skill's range (the default range
// without one). Nothing without a target or when the list has more than one entry. The cells
// around the caster; every hit lies within the area radius of the line (SkillArea_IsInLine).
// eax: only its upper half reaches sub_58CB70's result (ignored by every caller); 0 here.
DWORD SkillArea_CollectLine(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                            Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag);

// sub_58B870 (__cdecl; kind 4): the same along the whole offset from the caster to the target
// (not normalized, Y kept); the cells around the target.
DWORD SkillArea_CollectLineToTarget(CGObjChar* pCaster, CGObjChar* pTarget,
                                    const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                    const SKILL_AREA* pArea, BYTE byFlag);

// sub_58C170 (__cdecl; kind 6): the chain. The candidates (area flags 4 / 5: the caster and the
// living party members; else the characters of the cells within (count + 1) * radius, at most
// 450, of the target) go into g_vecSkillChain. With 'eshp' and no target the candidate with the
// lowest HP rate within the radius of the caster becomes the target. Then count - 1 times the
// candidate nearest to the target (within the radius) is added with the lowered share.
// eax: the area flags (no target), the list size (more than one entry), else 0 (see
// SkillArea_CollectLine).
DWORD SkillArea_CollectChain(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag);

// sub_58CA60 (__cdecl; kind 7): a monster caster's squad. The caster (area flag 1) and the
// monsters of the AI squad attacking the target. eax: the IsMonster result of the caster when it
// is 0 or there is no target, 0 without a squad, else see the definition.
DWORD SkillArea_CollectSquad(CGObjChar* pCaster, CGObjChar* pTarget, const RefSkill* pSkill,
                             Skill::sSkillPreEngageData* pTargetBlock, const SKILL_AREA* pArea, BYTE byFlag);

// The collection of an area kind (0xC63F60 + 4 * kind; kinds 1 .. 7).
typedef DWORD (*PFN_SKILL_AREA_COLLECT)(CGObjChar* pCaster, CGObjChar* pTarget,
                                        const RefSkill* pSkill, Skill::sSkillPreEngageData* pTargetBlock,
                                        const SKILL_AREA* pArea, BYTE byFlag);

extern const PFN_SKILL_AREA_COLLECT g_apfnSkillAreaCollect[8];

// sub_58AF60 (caster in ebx, target in edi; direction, width pushed): TRUE when the target lies
// within nWidth plus its BC radius of the line from the caster along the direction (Y ignored)
// and not farther than both BC radii plus the direction's length (kinds 3 / 4).
BOOL SkillArea_IsInLine(CGObjChar* pCaster, CGObjChar* pTarget, float fDirX, float fDirY,
                        float fDirZ, int nWidth);

// sub_58C0E0 (character in edi, other in esi): TRUE when the other's HP percentage is higher.
BOOL SkillArea_HasLowerHPRate(CGObjChar* pChar, CGObjChar* pOther);

class CGObjChar;

namespace Skill
{

struct sTargetHitResult;

}  // namespace Skill

// SkillAttack.cpp: the attack of a skill on its targets (sub_58E5F0) and the abnormal states one
// hit gives its target (sub_590680).

// 0xC63C94: a value per level 0 .. 140 (the low WORD goes to +0x24 of a burn, status index 2;
// 'bu' +8 is the level). Chunk 109 reads it too.
extern const DWORD g_adwBurnValueByLevel[141];

class CGObjChar;

namespace Skill
{

// Skill::sAfterEngageSkillActor (vftable 0xAFE348, 0x34 bytes; pool 0xCE27B8, its array ctor
// 0x5B0210, New sub_5A9BC0, Delete sub_5A9BF0): the recovery parameters of an active skill.
// sSkillActor::AddParamStatus fills it, the list +0x274 of the skill block keeps it.
struct sAfterEngageSkillActor
{
    sAfterEngageSkillActor() : byInUse(0) {}
    // Skill::sAfterEngageSkillActor::vf00 (0x5A9C10): a block in use goes back to
    // g_SkillParamStatusPool; else "why do you about to delete already deleted !!!
    // [sAfterEngageSkillActor]" and an assert.
    virtual void Release();                     // 0
    // sub_5A9BC0 / sub_5A9BF0 (sTargetHitResult.cpp): the pool getter (+08 .. +1C and +24 ..
    // +30 cleared, +20 kept; in-use byte set) and release (back while in use, the pointer NULL).
    static sAfterEngageSkillActor* New();
    static void Delete(sAfterEngageSkillActor** ppData);

    BYTE            byInUse;        // +04
    BYTE            ab05[3];        // +05
    DWORD           dwTick;         // +08 GetTickCount() of the start
    const RefSkill* pSkill;       // +0C
    DWORD           dw10;           // +10
    const DWORD*    apParam[8];     // +14 the skill's +0x338 .. +0x350 and +0x364

    // sub_596A40 (status in ebx, character pushed; CGCharSkillBlock::Update): one step of the
    // parameters ('pmhp' / 'pmmp': the HP / MP loss of kind 0 or the recovery parameters 3 / 4
    // of kind 1 while the character's flag +0xA2D / +0xA2C is set; 'pmdg' / 'pmdp': the
    // parameters 178 / 179 or 5 / 6 once; 'php1' / 'pmp1': HP / MP down to 1; 'pao': the
    // character stops (motion 13 for the time); 'pcdu': the storage roll of a player). 0 when
    // the status ends (a time ran out, or one of the single shot parameters), else 1.
    BOOL Update(CGObjChar* pChar);
};

C_ASSERT(FIELD_OFFSET(sAfterEngageSkillActor, apParam) == 0x14);
C_ASSERT(sizeof(sAfterEngageSkillActor) == 0x34);

}  // namespace Skill

class CGObjChar;


// SkillEngage.cpp: the checks of a cast against its targets and the engage of a skill action
// (skill\SkillEngage of the original tree is a guess; the functions sit between 0x58CC70 and
// 0x596E50).

// sub_58CC70 (__cdecl character, target block, skill): 0x3003 without a skill; with target
// flag 1 every target (vector +0x3C) must exist, be near, not be the caster's sleep source
// (status 9), match the target kinds and groups of the skill (sub_58D7A0), be attackable by a
// hurting skill (slot 393), pass the PK relations of a player caster, 'reqa' / 'reqc' / 'mcap' /
// 'resu' / 'ca' / the link check (CGCharSkillBlock::CheckPartyLink) and accept the buff
// (CGCharSkillBlock::CanApplyBuff); with flag 2 the positions must not be empty. 0 or the error.
WORD Skill_CheckTargets(CGObjChar* pChar, Skill::sSkillPreEngageData* pBlock,
                        const RefSkill* pSkill);

// sub_58D480 (__cdecl character, skill): the weapon and equipment requirements of a player's
// skill ('reqi' slots, else ReqCast_Weapon1 / 2; the siege weapon authority for kind 16). 0,
// 0x300D or 0x300F (ax).
WORD Skill_CheckWeapon(CGObjChar* pChar, const RefSkill* pSkill);

// sub_58D7A0 (character in ebx, target in edi, skill in esi): the target kinds and groups of the
// skill (TargetGroup_*, TargetEtc_SelectDeadBody, the motion 8 of a target only with 'da').
// Always TRUE for a non-player caster or TargetGroup_DontCare.
BOOL Skill_IsValidTarget(CGObjChar* pChar, CGObjChar* pTarget, const RefSkill* pSkill);

// CheckSkillPreEngageCondition_2 (0x58D8F0; __cdecl character, target block, kind, skill): 0 or
// the first error of the checks (the skill of the target block's ID when pSkill is NULL; 0x3003
// without one): the sleep / stone states (0x3009; not for target flags 0x20), 'rpkt', 'qest'
// (skill objects / monsters nearby: 0x3037 / 0x3038), 'msch' (0x3031 / 0x3006 / 0x3008 /
// 0x3009 / 0x3039), 'hide' (0x3031 / 0x3028), 'reqc' (0x3036 / 0x3034 / 0x3032), the teleports,
// then by the bits of nKind: 1 the cool time (0x3005), 4 the weapon (Skill_CheckWeapon), 8 the
// targets (Skill_CheckTargets, 0x3009 / 0x3018 / 0x3006), 0x10 the HP / MP costs (0x3013 /
// 0x3004), 2 the buff rules (0x300C, CheckPartyLink), 0x20 the ammunition (0x300E), 0x40 every
// target exists (0x3006) and is in sight (0x3010).
WORD CheckSkillPreEngageCondition_2(CGObjChar* pChar, Skill::sSkillPreEngageData* pTargetBlock,
                                    int nKind,
                                    const RefSkill* pSkill);

// sSkillActor::CheckPreEngageCondition (0x58D8D0; action in eax): SkillGlobal.h.

