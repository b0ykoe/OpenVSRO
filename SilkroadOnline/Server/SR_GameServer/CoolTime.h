#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <set>

#include "SR_GameServer/CoolTimeInfo.h"

class CGObjPC;
class CInstanceTimedJob;
struct RefSkill;

// The cool time block of a player (0x60; ctor sub_64B140, dtor sub_64B2C0). Its class name is not
// known.
struct PC_BLOCK_1F40
{
    typedef std::map<DWORD, sCoolTimeInfo*>             CoolTimeMap;
    typedef stdext::hash_map<BYTE, sCoolTimeInfo*>      GroupMap;

    PC_BLOCK_1F40();                            // sub_64B140
    ~PC_BLOCK_1F40();                           // sub_64B2C0

    // sub_64C040 (CoolTimeID in eax; block, RefObjID pushed): TRUE when the cool time of the
    // first group byte of the ID that has a running entry is over (the entry is ended and the
    // group's slot set to NULL), or of the RefObjID without a CoolTimeID; FALSE while it runs.
    BOOL IsCoolTimeOver(int nCoolTimeID, DWORD dwRefObjID);
    // sub_64C1A0 (skill in eax; block, flag, bAnySkill pushed): TRUE when the skill may be used
    // as far as the cool times go: not a usable skill of the player (unless bAnySkill) or no
    // reuse delay; FALSE during the common delay (+0x50 / +0x54), with nFlag for a chain start
    // skill (activity 2, duration, no chain code) during +0x58 / +0x5C, or while the cool time
    // of the skill's group (+0x8F) or of the skill runs.
    BOOL IsSkillReady(const RefSkill* pSkill, int nFlag, BYTE bAnySkill);

    // sub_64B340 (__stdcall; CGObjPC::vf214): back to the empty state: the owner and the four
    // delay values cleared, every item / skill cool time back to its pool, the record set and
    // the three maps emptied.
    void Clear();
    // sub_64BAE0 (__stdcall; CGObjPC::vf391): 0x3077 to the owner: the item cool times (count
    // BYTE, then RefObjID / duration of every entry with a record), the same for the skill cool
    // times. BUG(GS-2050): the counts are the map sizes, the entries without a record are not
    // written.
    void OnEnterWorld();
    // sub_64CC40 (block in eax; sub_59A680 with the owner +0x1F40): the common and chain delays
    // (+0x50 .. +0x5C) cleared. Returns the block.
    PC_BLOCK_1F40* ResetDelays();
    // sub_64C320 (block in ecx; CUsedItemLimit::Use): the cool time of an item: nothing for
    // a duration of 0. Below 5 minutes the item's entry (new from the pool when there is none)
    // runs without a record; from 5 minutes on a free slot of a JobID 100 record (TimeToKeep
    // bits 1 / 2: RefObjID, now, the duration and the serial into Data1 .. Data5 / Data6 ..
    // Data8 and Serial64) keeps it and the record is written back (AQ_BrutalQuery); without
    // such a record a new timed job (category 6, job ID 100) is added through the owner's slot
    // 374. Every non-zero byte of the CoolTimeID points its group entry at the item's entry.
    void StartItemCoolTime(DWORD dwRefObjID, int nCoolTimeID, int nCoolTime, __int64 nSerial);
    // sub_64C700 (block in ecx, skill in edx; CheckSkillPreEngageCondition, the skill action
    // handlers, sub_6232C0): nothing without a skill. The reuse delay of the skill: for a chain
    // start skill (activity 2 with an action duration) the cast and action time scaled by the
    // owner's parameter 140 (percent) plus the rest of the reuse delay after that time, else the
    // reuse delay; the common delay (+0x50 / +0x54) takes the skill's cool time when it has one,
    // the chain delay (+0x58 / +0x5C) the scaled time of a chain start skill. A delay of 0 with
    // the skill's DWORD +0x358 set ends here. Below 5 minutes the skill's entry (new from the
    // pool when there is none) runs without a record; from 5 minutes on a free slot of a JobID
    // 200 record (the TimeToKeep bits 1, 2, 4, 8, 0x10; the skill ID and the time into its Data
    // columns / Serial64) keeps it and the record is written back (AQ_BrutalQuery); without such
    // a record a new timed job (category 6, job ID 200) is added through the owner's slot 374.
    // The group's entry (+0x8F) is set too.
    void StartSkillCoolTime(const RefSkill* pSkill);
    // sub_64B5F0 (remaining ms in eax; block, record, kind, RefObjID, elapsed seconds pushed;
    // RestoreFromRecord): an item cool time of the record restarts with the time left after
    // the elapsed seconds; FALSE for an unknown item, no time or 3 ms and less left. The entry
    // (new from the pool) is set for the RefObjID and for every group byte of the item's
    // CoolTimeID.
    BOOL RestoreItemCoolTime(DWORD dwRemain, CInstanceTimedJob* pRecord, DWORD dwKind,
                             DWORD dwRefObjID, int nElapsed);
    // sub_64B6E0 (elapsed seconds in eax, block in ecx; record, kind, skill ID pushed;
    // RestoreFromRecord): the same for a skill: its reuse delay (a chain start skill without
    // its cast and action time) less the elapsed time; the entry is set for the skill and for
    // its group byte (+0x8F).
    BOOL RestoreSkillCoolTime(int nElapsed, CInstanceTimedJob* pRecord, DWORD dwKind,
                              DWORD dwSkillID);
    // sub_64BC40 (__fastcall: block, record; CTJ_CoolTimeKeeper::Start): every used slot of a
    // JobID 100 record (items: Data1 .. Data5 and Data6 .. Data8 / Serial64) or JobID 200 record
    // (skills: Data1 / Data2 .. Data7 / Data8, Serial64) restarts its cool time; a slot whose
    // time is over is cleared and its TimeToKeep bit dropped. A record with slots left is
    // written back when a slot was cleared (AQ_BrutalQuery) and joins the record set (1);
    // else it leaves the set (0).
    int RestoreFromRecord(CInstanceTimedJob* pRecord);

    CGObjPC*                        m_pOwner;           // +00
    std::set<CInstanceTimedJob*>    m_setRecord;        // +04 the JobID 100 records
    CoolTimeMap                     m_mapItem;          // +10 by RefObjID
    CoolTimeMap                     m_mapSkill;         // +1C by skill ID
    GroupMap                        m_mapGroup;         // +28 by group byte
    DWORD                           m_dwCommonTick;     // +50
    DWORD                           m_dwCommonDelay;    // +54
    DWORD                           m_dwChainTick;      // +58
    DWORD                           m_dwChainDelay;     // +5C
};

C_ASSERT(FIELD_OFFSET(PC_BLOCK_1F40, m_mapItem) == 0x10);

C_ASSERT(FIELD_OFFSET(PC_BLOCK_1F40, m_mapGroup) == 0x28);

C_ASSERT(FIELD_OFFSET(PC_BLOCK_1F40, m_dwCommonTick) == 0x50);

C_ASSERT(sizeof(PC_BLOCK_1F40) == 0x60);
