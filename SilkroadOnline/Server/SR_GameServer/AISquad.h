#pragma once
#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <vector>
#include "SR_GameServer/AITactics.h"

namespace AI
{

// GameAI.h: the AI system: CGameAI (0xD6A96C) with its tactics, AI messages, hives and tactics
// groups, the squads of AI::CSquadManager and the direction helpers. The members of AI::CSquad
// but AddTactics / ReleasePlace / ChangePlace are in AISquad.cpp.


class CSquadManager;

// ---------------------------------------------------------------------------------------------
// AI::CSquad (vftable 0xAF9B30): the monsters that attack one target, each on one of the 8
// places around it.

class CSquad
{
public:
    // sub_55DD60 (the element constructor of the squad pool): no target, no places counted;
    // the manager and the places are left as they are.
    CSquad();
    // sub_55DDD0 (AI::CSquad::vector_deleting_dtor 0x421BD0, identical code folded)
    virtual ~CSquad();                                                          // 0

    // sub_55DE20 (target ID in edi, squad in esi, manager pushed): FALSE when the target does
    // not exist; the squad is emptied.
    BYTE Init(DWORD_PTR dwTargetID, CSquadManager* pManager);
    // sub_55DF10 (squad in eax, tactics pushed): the place (0 .. 7) of the tactics around the
    // target (+A8 of the tactics), -1 when there is none.
    int TakePlace(CTactics* pTactics);
    // sub_55DE60 (squad in esi; the squad pointer of the caller, tactics pushed): the tactics
    // leaves the squad (an empty squad goes back to the manager and *ppSquad becomes NULL).
    BYTE Leave(CSquad** ppSquad, CTactics* pTactics);
    // sub_55DC30 (tactics in edi, squad pushed): the tactics leaves the members and its place;
    // FALSE when it was no member.
    BYTE RemoveMember(CTactics* pTactics);
    // sub_55DB40 (try counter in eax, slot in ecx, squad in ebx, tactics pushed): the next free
    // place nTry steps after or before the slot; -1 when both are taken (or the slot is -1).
    int FindFreePlace(int* pnTry, int nSlot, CTactics* pTactics);

    // sub_545660 (squad in eax, place in ecx, tactics pushed): the place is freed when the
    // tactics holds it; returns the squad.
    CSquad* ReleasePlace(DWORD dwPlace, CTactics* pTactics);
    // sub_545620 (squad in eax, tactics in edx): the tactics gives up its place (if it holds
    // it) and takes a new one; -1 without a place while the squad has 8 members, else 0.
    int ChangePlace(CTactics* pTactics);

    // sub_53D8A0 (tactics in edi; squad, bForce pushed): the tactics joins (not beyond the
    // owner's squad size unless bForced, not twice) when it gets a place; FALSE otherwise.
    BYTE AddTactics(CTactics* pTactics, BYTE bForce);

public:
    DWORD                           m_dw04;                 // +04
    DWORD                           m_dwTargetID;           // +08
    int                             m_nPlaceCount;          // +0C
    CSquadManager*                  m_pManager;             // +10
    std::map<DWORD, CTactics*>      m_mapMember;            // +14 by tactics ID
    CTactics*                       m_apPlace[8];           // +20
};

C_ASSERT(FIELD_OFFSET(CSquad, m_mapMember) == 0x14);

C_ASSERT(FIELD_OFFSET(CSquad, m_apPlace) == 0x20);

}  // namespace AI
