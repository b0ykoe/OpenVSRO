#pragma once

#include <winsock2.h>
#include <windows.h>

#include "SR_GameServer/CompositeItemWork.h"

class CMsg;
struct ITimedJobCommonData;

// ---------------------------------------------------------------------------------------------
// The works CTJ_CompositeItemKeeper::CreateWork (slot 15, chunk 65) creates. Chunk 65 only
// declares them (the constructors and slots come with the chunks named at each one).

// CUsedObjectLimit (vftable 0xB05140, 8 slots, 0x1C bytes; ctor 0x653940 chunk 70): a work
// with a limited number of uses (the counts in the record's Data5, see GetRemainCount). The four
// opcodes are those of the messages of the derived work (0 after Reset).
class CUsedObjectLimit : public CCompositeItemWork
{
public:
    // CUsedObjectLimit::ctor (0x653940, chunk 70): the base, then Reset.
    CUsedObjectLimit();

    // CUsedObjectLimit::vf01 (0x653B40; CUsedItemLimit / CUsedQuestLimit inherit it): a used up
    // period (GetRemainSeconds 0 or less) is renewed (RenewPeriod); with m_dw0C set the message
    // of m_awOpcode[0] {job ID, seconds to TimeToKeep, Data2, BYTE remaining count} is sent
    // when allocated.
    virtual void OnStart();                                                 // 1
    // CUsedObjectLimit::vf02 (0x653C30): the base's AddValue; a used up period (Data4) is
    // renewed, the job's save statement posted (AQ_BrutalQuery) and, with m_dw0C, the message of
    // m_awOpcode[3] {job ID, Data2} sent when allocated. Once m_fValue reaches m_f04 it loses
    // m_f04 and, with m_dw0C, an allocated message of m_awOpcode[2] {job ID, seconds to
    // TimeToKeep, Data2, BYTE remaining count} is sent.
    virtual void AddValue(float fValue);                                    // 2
    // CUsedObjectLimit::vf03 (0x653F00, chunk 70): the base's, then the opcodes 0.
    virtual void Reset();                                                   // 3
    // CUsedObjectLimit::vf04 (0x653E80): with m_dw0C set, the message of m_awOpcode[1] {job ID,
    // Data2} (sent only when allocated).
    virtual void OnEnd();                                                   // 4
    // Slot 7 (retn 4): the use of the item with the use message; the result code (1 used).
    virtual WORD Use(CMsg* pMsg) = 0;                                       // 7

    // sub_653A10 (work in eax; vf01): the seconds left until Data4 of the job's record
    // (CTimedJob::GetRemainSeconds with time(NULL), taken before the record is read).
    int GetRemainSeconds();
    // sub_653A40 (seconds in eax, work in ecx; vf01 / vf02, chunk 110): a positive value is
    // asserted. Else Data4 of the record moves on by the periods (Data3 seconds each) that have
    // passed plus one (CDateTime + CTimeSpan), the remaining count is refilled to the start
    // count (Data5 = max | max << 16) and the renewal is logged (LogUse 2, the remaining count).
    void RenewPeriod(int nRemainSeconds);                                   // 0x653A40
    // sub_6538D0 (__usercall: work in esi; RenewPeriod, CUsedItemLimit::vf07): the item log 122
    // of the use through the timed job manager (slot 5) when the owner is a player (slot 7),
    // else asserted. Class fix (chunk 110): a member of CUsedObjectLimit (RenewPeriod calls it).
    void LogUse(BYTE byFrom, BYTE byTo, int nJobID, int nData1, INT_PTR nData2,
                ITimedJobCommonData* pRecord);                              // 0x6538D0
    // sub_654790 (work in eax; CGObjPC::OnServiceUse2Req, chunk 110): the owner must be a player
    // and Data2 of the record the ID of an item 3-3-3-4 without the bionic bit (asserted, 2
    // without the player or the item; 2 for another type); the player's avatar notice value
    // (+0x21D4) becomes Data2 and the use is logged (LogUse 1, 0xFF). 1. The binary returns ax.
    WORD UseAvatarNotice();                                                 // 0x654790

public:
    WORD    m_awOpcode[4];  // +14
};

C_ASSERT(FIELD_OFFSET(CUsedObjectLimit, m_awOpcode) == 0x14);
C_ASSERT(sizeof(CUsedObjectLimit) == 0x1C);
