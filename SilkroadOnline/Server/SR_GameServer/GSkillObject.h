#pragma once

#include <winsock2.h>
#include <windows.h>
#include <map>
#include <set>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "BSNet/Session.h"
#include "SR_GameServer/GObj.h"

class CByteStream;
class CGObjChar;
struct RefSkill;
namespace Skill
{
struct sSkillActor;
struct sSkillActorData;
struct sSkillPreEngageData;
}
class CGSkillObject;

// GSkillObject.cpp: the skill object (CGSkillObject), the object a skill leaves on the ground
// (a trap, an area attack or an area buff of the caster). The skill and the caster come from the
// spawn argument of slot 212; Update (slot 211) looks for targets every 300 ms within the radius
// of the skill's area block.

// The skill objects are linked in CClassLink<CGSkillObject> (0xC825D8 .. 0xC825EC); its Unlink
// (sub_48DCD0) asserts that the list has a head.
// The specialisation precedes the CClassLink<> member, so every Unlink instantiation sees it.
template <>
struct CClassLinkTraits<CGSkillObject>
{
    enum { bAssertHead = 1 };
};

// What the skill object does with a target (+0x17C, set by slot 212).
enum
{
    SKILLOBJ_MODE_TRAP      = 0,    // the skill lists the RefObjIDs of the monsters it catches
    SKILLOBJ_MODE_ATTACK    = 1,    // the targets are collected and the attack is fired
    SKILLOBJ_MODE_BUFF      = 2,    // each target gets the buff while it stays in range
};

// The spawn argument of slot 212 (its fifth argument).
struct SKILLOBJ_SPAWN
{
    DWORD       dwSkillID;          // +0
    CGObjChar*  pCaster;            // +4
};

// The target entry of the target block of an attack (the vector +0x3C of the block +0x1C of the
// skill action, 8 bytes; sub_48DBB0 appends it).
struct SKILLOBJ_TARGET
{
    DWORD   dwGameID;               // +0
    BYTE    by04;                   // +4 0
    BYTE    by05;                   // +5 100
    WORD    w06;                    // +6 not set
};

C_ASSERT(sizeof(SKILLOBJ_TARGET) == 8);

// ---------------------------------------------------------------------------------------------
// CGSkillObject (vftable 0xAE8804, 300 slots; CBase vftable 0xAE8CB8, 0x190 bytes). Pool
// g_SkillObjectPool; its getter GObjPool_New5_2 (sub_48C950, GObjFactory.h) is defined in
// GSkillObject.cpp.

struct SKILL_AREA;

class CGSkillObject : public CGObj
{
public:
    // sub_48C9F0 (pool block constructor of sub_48E860): the link unlinked, the members
    // cleared (sub_48CAA0), the life state pointer (+0x30) to m_byLifeState.
    CGSkillObject();
    // sub_48CAE0 (deleting 0x48EB80 through the CBase thunk 0x48F300)
    virtual ~CGSkillObject();

    // CGSkillObject::vf00 (0x48CB70): CGObj::Reset, the members cleared, the link linked again.
    virtual void Reset();                                                   // 0
    // 0x5ECFD0
    virtual int IsSkillObject() { return 1; }                               // 48
    // CGSkillObject::vf211 (0x48CEA0)
    virtual void Update(float fElapsed);                                    // 211
    // CGSkillObject::vf212 (0x48CCC0): dwArg5 is the SKILLOBJ_SPAWN.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGSkillObject::vf213 (0x48C990): back to g_SkillObjectPool when taken (+0x140), else
    // logged.
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    // CGSkillObject::vf214 (0x48CB90)
    virtual void Release();                                                 // 214
    virtual void SetID64(__int64 nID64) {}                                  // 223 0x9371F0
    // 224 0x52DB70 (xor eax, eax: the high DWORD is what edx holds; 0 here)
    virtual __int64 GetID64() { return 0; }
    // CGSkillObject::vf294 (0x48CE60)
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294

    // sub_48CAA0 (object in eax): the members of the ctor and of Reset cleared.
    void ResetFields();

protected:
    // sub_48D690 (__stdcall): what the object does with a target in range; FALSE stops the
    // search of this update (a one-shot skill, +0x4A0).
    BOOL ApplyTo(CGObjChar* pTarget);
    // sub_48D9B0 (object in esi): fires the attack on the collected targets, then clears them.
    void FireAttack();

    // The area of the skill (its efr3 parameter block).
    const SKILL_AREA* GetArea() const;                      // rewrite helper

public:
    CClassLink<CGSkillObject>   m_Link;             // +14C
    DWORD               m_dwSkillID;                // +15C
    RefSkill*         m_pSkill;                   // +160
    DWORD               m_dwLastUpdate;             // +164 tick of the last target search
    DWORD               m_dwPartyID;                // +168 of a player caster
    DWORD               m_dwCreateTime;             // +16C tick of slot 212
    BYTE                m_byLifeState;              // +170 (CGObj +0x30 points here)
    BYTE                m_by171;                    // +171
    BYTE                m_pad172[2];                // +172
    DWORD               m_dwLastFire;               // +174 tick of the last attack
    DWORD               m_dwCasterID;               // +178
    BYTE                m_byMode;                   // +17C SKILLOBJ_MODE_*
    BYTE                m_pad17D[3];                // +17D
    Skill::sSkillActor*       m_pAction;                  // +180 the attack (SKILLOBJ_MODE_ATTACK)
    std::set<DWORD>     m_setTarget;                // +184 game IDs with the buff (MODE_BUFF)
};

C_ASSERT(FIELD_OFFSET(CGSkillObject, m_Link) == 0x14C);
C_ASSERT(FIELD_OFFSET(CGSkillObject, m_dwSkillID) == 0x15C);
C_ASSERT(FIELD_OFFSET(CGSkillObject, m_byLifeState) == 0x170);
C_ASSERT(FIELD_OFFSET(CGSkillObject, m_dwCasterID) == 0x178);
C_ASSERT(FIELD_OFFSET(CGSkillObject, m_pAction) == 0x180);
C_ASSERT(FIELD_OFFSET(CGSkillObject, m_setTarget) == 0x184);
C_ASSERT(sizeof(CGSkillObject) == 0x190);

// The pool of the skill objects (0xCCEE70; dynamic initializer 0xACB640 -> sub_48DEB0, exit
// destructor sub_48DF80): no init function, 500 per block, "CGSkillObject". The pointer to
// member of a class with two bases is 8 bytes, so the pool members sit 4 bytes later than in
// the other pools.
extern CChunkAllocatorST<CGSkillObject> g_SkillObjectPool;

// The region cells near a skill (0xCE2678): CMap::CollectCells fills it; the skill code walks it.
extern std::vector<void*> g_vecSkillCells;

// sub_48DD60 (__cdecl; the skill object and the skill checks of the skill part): makes room for
// 16 cells.
void SkillCells_Reserve();

// ---------------------------------------------------------------------------------------------
// Provided by the skill part (RefSkill, the data of a skill of the reference data map +0x888)

// +0x294: the area block of the skill.
struct SKILL_AREA
{
    DWORD   dw00;           // +00
    DWORD   dw04;           // +04
    DWORD   dwRadius;       // +08
    DWORD   dwMaxCount;     // +0C 0: any number of targets
    DWORD   dw10;           // +10
    DWORD   dwFlags;        // +14 SKILL_AREA_*
    inline double GetRadius() const;
    // The targets of the area (kind +4, asserted above 7; kind 5 also for the area flags 4 / 5
    // exactly) through g_apfnSkillAreaCollect. The first entry of the list (a character) is the
    // target, its game ID goes to +0x14 of the block; a player caster remembers the skill ID.
    // 0x3006 without a skill, else 0.
    WORD CollectTargets(CGObjChar* pCaster, Skill::sSkillPreEngageData* pTargetBlock, const RefSkill* pSkill,
                        BYTE byFlag) const;                                 // 0x58CB70
};

enum
{
    SKILL_AREA_CASTER       = 0x01,     // the caster is a target
    SKILL_AREA_PARTY        = 0x02,
    SKILL_AREA_08           = 0x08,
    SKILL_AREA_04           = 0x04,
    SKILL_AREA_OBJECTS      = 0x10,     // the other objects of the cells are searched too
    SKILL_AREA_20           = 0x20,
};

// sub_58CB70: SKILL_AREA::CollectTargets (SkillArea.h). sub_58E5F0 (the attack):
// sSkillActorData::HitTargets (SkillAttack.h); sub_593800: sSkillActorData::ApplyHitResult (there too). The
// results to the region: CGCharSkillBlock::SendSkillResult / SendObjectResult (sub_59B220 /
// sub_59B2A0, GObjChar.h).
// GS63: the buffs of a character (its block +0xA30). sub_59EF90 / sub_59DB10 / sub_59E220:
// CGCharSkillBlock::FindBuff / HasOverlap / AddAction; sub_59EFF0: Skill::sSkillActor::End. The
// heal and the target relations of the area flags 8, 4 and 0x20 (sub_5A09F0, sub_5A1AD0,
// sub_5A1B70, sub_5A1BB0) are CGCharSkillBlock::ApplyHeal / IsAttackableTarget / IsPartyMember /
// IsOwnGuildSiegeObject (GObjChar.h).

// ---------------------------------------------------------------------------------------------
// CMap::CollectCells: Map.cpp; provided by GS47 (the region cells)

// RegionCell_GetChars / RegionCell_GetObjects: CMsgBlock::GetObjLayerPCs / GetObjLayerObjs
// (sub_534740 / sub_534770; the cells of g_vecSkillCells are message blocks; LINKGAP pass 3).

// ---------------------------------------------------------------------------------------------
// Provided by GS34 / GS36 (CGObjChar) and the monster part

// slots 355 (+0x58C), 393 (+0x624) and 405 (+0x654) of a character.
// GObjChar_IsEnemy: CGObjChar::IsEnemy (slot 355, 0x4A98A0; LINKGAP pass 3).
// GObjChar_CheckAttackable: CGObjChar::CheckAttackable (slot 393, 0x4AA640; LINKGAP pass 3).
// GObjChar_Slot405: slot 405 of a siege struct (CGObjSiegeStruct::GetState) / siege object
// (CGObjSiegeObject::GetOwnerLevel) by the callers' type tests (LINKGAP pass 3).
