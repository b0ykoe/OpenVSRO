#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GParamKeeper.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"

// GCharAbnormalStatusMgr.cpp: the abnormal states (frozen, burnt, poisoned, stunned ...) of a
// character: 32 status slots, one handler per slot for the start, the tick and the end of the
// state, the update of the character's timer and the client data.

class CGObjChar;

class CMsg;

extern const DWORD g_adwAbnormalStatusMask[32];                                    // 0xC63EC8

// The arguments of CureStatus (sub_4A56C0).
struct ABNORMAL_CURE_COST
{
    DWORD           dwMask;         // +0 the statuses
    WORD            wCount;         // +4 passed to CFormulae::GetCountCost
};

struct ABNORMAL_CURE_CHANCE
{
    DWORD           dwMask;         // +0 the statuses
    int             nProb;          // +4 divided by the level difference
    DWORD           dwLevel;        // +8
};

// ---------------------------------------------------------------------------------------------
// The abnormal state manager of a character (0xE90 bytes).

class __single_inheritance CGCharAbnormalStatusMgr;

class CGCharAbnormalStatusMgr
{
public:
    enum
    {
        STATUS_COUNT = 32,

        EVENT_START = 0,
        EVENT_TICK = 1,
        EVENT_END = 2,
    };

    typedef void (CGCharAbnormalStatusMgr::*PFN_HANDLER)(BYTE byEvent,
                                                         sGCharAbnormalStatus* pStatus);

    // sub_4A40C0 (manager in eax): the slots, the handlers; slots 12, 23 and 25 .. 31 get none.
    CGCharAbnormalStatusMgr();
    // sub_4A41E0 (CGObjChar::dtor, GS25): Reset.
    ~CGCharAbnormalStatusMgr()
    {
        Reset();
    }

    // sub_4A41F0 (manager in edi, __stdcall; CGObjChar::vf212): the slot indexes and the owner.
    void Init(CGObjChar* pOwner);
    // sub_4A4230 (manager in eax; CGObjChar::vf214, thunk sub_4A41E0): everything off.
    void Reset();
    // sub_4A4270 (status in eax, manager in ebx; sub_593ED0): a new state from pStatus; FALSE
    // for a non-living owner, a weaker state than the active one or an unknown caster.
    BOOL AddStatus(const Skill::sAbnormalStatus* pStatus);
    // sub_4A4390 (manager in esi; sub_4A9900): ticks, ends what timed out, sends the change.
    void Update();
    // sub_4A5660 (index in dl, manager in esi; sub_58E5F0, sub_593800): ends one state.
    void RemoveStatus(BYTE byIndex);
    // sub_4A56C0 (__stdcall; CGItemExpendable::vf308 / vf327, sub_593F50): cures the active
    // states the arguments select (pdwMaxCount: that many, in random order).
    void CureStatus(const DWORD* pdwCostByIndex, const ABNORMAL_CURE_COST* pCost,
                    const ABNORMAL_CURE_CHANCE* pChance, const DWORD* pdwMaxCount);
    // sub_4A59F0 (__stdcall; sub_4A4390, sub_4DF290): ends every state.
    void ClearAll();
    // sub_4A5A50 (__stdcall; CGObjPC / CGObjNPC / CGObjCOS_GoldPet slot 310): the mask and the
    // levels of the states of kind 2.
    void WriteVitalInfo(CMsg* pMsg);

    // sub_4A5C60 (GS25): the 0x30D2 message of the states to the owner.
    void SendUpdate();
    // CGObjPC::SetField_0xE8C (0x4A5E10, GS25; manager in eax, value in cl)
    void SetClearPending(BYTE byValue)
    {
        m_byClearPending = byValue;
    }

private:
    // The deactivation the ends of a state share: the flags, then the end handler.
    void EndStatus(sGCharAbnormalStatus* pStatus, BYTE byCured);
    // The mask of the active states.
    DWORD CalcActiveMask() const;

    void OnStatus00(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4570
    void OnStatus01(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A45D0
    void OnStatus02(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A46F0
    void OnStatus03(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4850
    void OnStatus04(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4940
    void OnStatus05(BYTE byEvent, sGCharAbnormalStatus* pStatus) {} // nullsub_2
    void OnStatus06(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A49F0
    void OnStatus07(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4A50
    void OnStatus08(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4A90
    void OnStatus09(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4BD0
    void OnStatus10(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4C60
    void OnStatus11(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4CC0
    void OnStatus13(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4E20
    void OnStatus14(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4EC0
    void OnStatus15(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4F20
    void OnStatus16(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A4F70
    void OnStatus17(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A5160
    void OnStatus18(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A5240
    void OnStatus19(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A5000
    void OnStatus20(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A50B0
    void OnStatus21(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A5320
    void OnStatus22(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A54A0
    void OnStatus24(BYTE byEvent, sGCharAbnormalStatus* pStatus);  // sub_4A5620

    // The shared bodies of 09 / 16, 17 / 18 and 21 / 22.
    void OnMonsterEvent(BYTE byEvent, sGCharAbnormalStatus* pStatus, int nKind);
    void OnReduceParam(BYTE byEvent, sGCharAbnormalStatus* pStatus, WORD wParam);
    void OnDrain(BYTE byEvent, sGCharAbnormalStatus* pStatus, WORD wRateParam,
                 WORD wValueParam, BOOL bMP);
    // The damage of the tick handlers 02 / 04 / 11: the caster (none when it is lost) and the
    // owner's slot 319.
    CGObjChar* FindTickCaster(sGCharAbnormalStatus* pStatus);

public:
    CGObjChar*              m_pOwner;               // +000
    DWORD                   m_dwMask;               // +004 the active states
    BYTE                    m_bySpeedState;         // +008 32 at the start, 1 / 8 by 01 / 08
    BYTE                    m_pad09[3];             // +009
    sGCharAbnormalStatus    m_aStatus[STATUS_COUNT]; // +00C
    PFN_HANDLER             m_apfnHandler[STATUS_COUNT]; // +E0C
    BYTE                    m_byClearPending;       // +E8C Update ends every state
    BYTE                    m_padE8D[3];            // +E8D
};

C_ASSERT(sizeof(CGCharAbnormalStatusMgr::PFN_HANDLER) == 4);

C_ASSERT(FIELD_OFFSET(CGCharAbnormalStatusMgr, m_aStatus) == 0x0C);

C_ASSERT(FIELD_OFFSET(CGCharAbnormalStatusMgr, m_apfnHandler) == 0xE0C);

C_ASSERT(FIELD_OFFSET(CGCharAbnormalStatusMgr, m_byClearPending) == 0xE8C);

C_ASSERT(sizeof(CGCharAbnormalStatusMgr) == 0xE90);

// ---------------------------------------------------------------------------------------------
// The parameter block of a character (+0x1EC, CParamKeeper): sub_4B3510 ParamKeeper_SetEntry
// (the key is the source: 5 or 0 here) and sub_4B3570 ParamBlock_Remove, GParamKeeper.h.

// ---------------------------------------------------------------------------------------------
// Provided by GS34 .. GS37 / GS64 (CGObjChar, CGObjPC, the skill part): the calls of the
// manager into its owner. Virtual slots in the comments. Slots 314 / 334: GParamKeeper.h.

// GObjChar_Slot300: CGObjChar::StopMove (slot 300).

// GObjChar_Slot304: CGObjMobile::IsMoving (slot 304; CGObjPC 0x4EF380; LINKGAP pass 3).

// GObjChar_SendParam140: CGObjChar::SendParam140 (slot 315).

// +0x4FC: the damage of a state (attacker, amount twice, 2, the status).
// GObjChar_TakeDamage: CGObjChar::TakeDamage (slot 319, 0x4A7500; LINKGAP pass 3).

// GObjChar_StopActions: CGObjChar::StopActions (slot 348).

// The object at +0x188 of a character and its slot 7 (+0x1C; monsters only here).
// GObjChar_CmdSourceOnEvent: CCmdSource::OnEvent (slot 7) of CGObjChar::m_pCmdSource (+0x188; LINKGAP pass 3).

class CInstanceStaticAvatar;

// PCStaticAvatar.cpp: the static avatar of a player (CGObjPC +0x1F20, 8 bytes): the record of
// the _STATICAVATAR table the player owns (CharData.h PCData::m_listStaticAvatar gives it).

struct PC_STATIC_AVATAR
{
    // sub_4A3E40 (holder in eax; CGObjPC::ctor)
    PC_STATIC_AVATAR()
    {
        dwValue = 0;
        pRecord = NULL;
    }

    // sub_4A3E60 (holder in esi; CGObjPC::vf214, and through sub_4A3E50 the ctor / dtor of
    // CGObjPC): the record goes back to its table; without a table it is logged (and kept).
    void Release();
    // sub_4A3EB0 (list in ecx, value in eax, holder in esi; CGObjPC::vf212): takes the first
    // record of the list (asserted non-empty). Always TRUE.
    BOOL Take(CDBRecordList* pList, DWORD_PTR dwValue);
    // sub_4A3F00 (holder in eax; sub_4F0F00): Param1 of the record.
    int GetParam() const;
    // sub_4A3F10 (value in ecx, holder in edx; CGItemExpendable::vf307 TypeID4 4, the RefObjID
    // of the item): Param1 becomes dwValue and the update is posted as an AQ_BrutalQuery; on
    // failure Param1 is set back. FALSE on failure.
    BOOL SetParam(DWORD dwValue);

    DWORD                   dwValue;    // +0
    CInstanceStaticAvatar*  pRecord;    // +4
};

C_ASSERT(sizeof(PC_STATIC_AVATAR) == 8);

// The holder in the player (+0x1F20): CGObjPC::m_StaticAvatar (GObjPC.h).
