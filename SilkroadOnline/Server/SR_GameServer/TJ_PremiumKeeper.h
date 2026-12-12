#pragma once
#include <winsock2.h>
#include <windows.h>
#include <list>
#include <set>
#include <string>
#include <vector>
#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/CompositeItemWork.h"

// ---------------------------------------------------------------------------------------------
// CTJ_PremiumKeeper (vftable 0xB04FBC, 16 slots, 0x24 bytes; ctor 0x650260, dtor sub_6502C0;
// pool 0xD15BD8, categories 3 / 9): the premium service ticket of a player (the service set
// entry of CGObjPC::OnServiceEntryReq). The record keeps the JobID (the RefObjID of the ticket
// item), the TimeToKeep (the days left in the low byte, the seconds of the current day above),
// Data1 (the start time), Data2 (two WORDs of minutes: the high one counts down first, then the
// low one; the low one is refilled from Params[2] / 1000 every day) and Data4 (the
// bonus state byte, toggled through OnServiceEntryReq). The ticket's item parameters are set
// on the owner: 0x100 (Params[3]) and 0x102 (Params[4]) while minutes are left and the bonus
// is off, 0x101 (Params[1]) while days are left.

class CTJ_PremiumKeeper : public CTimedJob
{
public:
    // 0x650260 (__thiscall)
    CTJ_PremiumKeeper();
    // sub_6502C0 (the eh vector destructor of the pool): CTimedJob's destructor only.
    virtual ~CTJ_PremiumKeeper();                                           // 0

    // CTJ_PremiumKeeper::vf08 (0x6529D0): the seconds of the day run on (m_f14); at a full day
    // (86400) one day goes (log 0x65), the minutes are refilled and the record is saved and
    // reported (0x3206); the minutes count down while the owner's bonus flag is set and the
    // bonus is off (m_f18); every 600 seconds (m_f0C) the record is saved and reported; a
    // request to switch the bonus (m_dw20) takes effect (logs 0x67 / 0x68; switching on waits
    // 20 seconds in m_f1C). With no day and no minute left the ticket ends: log 0x66, the
    // parameters removed, 0x3206 and 0 (the job ends); else 1.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_PremiumKeeper::vf09 (0x653790): the two ticks cleared, then CTimedJob's slot 9.
    virtual void Clear();                                                   // 9
    // CTJ_PremiumKeeper::vf10 (0x652470): slot 9, then back to g_TJPremiumKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_PremiumKeeper::vf12 (0x6524B0): the parameters are set; a new ticket (Data1 0) gets
    // its days from the TimeToKeep (seconds / 86400), the start time and the minutes (log
    // 0x64); a running one catches up with the time since its start (the days that passed go,
    // log 0x65, the record is saved). An ended ticket (no time left) gets TimeToKeep and Data2
    // 0. Then 0x3206 {category, 1, JobID, the day DWORD, Data2[, Data4]}. Always 1.
    virtual INT_PTR Start();                                                   // 12
    // CTJ_PremiumKeeper::vf15 (0x6537A0): the byte +0x0D of the owner's +0x30 block; 0
    // (asserted) for an owner that is no player.
    virtual BYTE Slot15();                                                  // 15

    // sub_653560 (job in esi, value in al; sub_51A840 CGObjPC::OnServiceEntryReq): the player's
    // request on the ticket. 1 when it was accepted (m_dw20 = 1), else 0 after an answer
    // 0x3206 or a disconnect.
    int OnServiceEntryReq(BYTE byValue);
    // sub_653510 (job in esi; CGObjPC::IsUsingBunusTimeOfGoldTimeItem): slot 15 and the
    // record's Data2 are both set.
    BOOL IsBonusTime();

public:
    float   m_f14;          // +14
    float   m_f18;          // +18
    float   m_f1C;          // +1C
    DWORD   m_dw20;         // +20 1 while a request is accepted
};

C_ASSERT(sizeof(CTJ_PremiumKeeper) == 0x24);

// The pool of the premium keepers (0xD15BD8; the dynamic initializer 0x657900 passes no init
// function, 500 items per block and the name "CTJ_PremiumKeeper"; defined in
// TJ_PremiumKeeper.cpp; CTimedJobManager::CreateJob reaches Alloc through the ICF thunk
// 0x652460, the AllocItemBlock / Free bodies 0x65B0A0 are the template's).
extern CChunkAllocatorST<CTJ_PremiumKeeper> g_TJPremiumKeeperPool;
