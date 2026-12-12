#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <string>

#include "SR_GameServer/BattleArena.h"

class CGObj;

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoOccupy (vftable 0xB058C4, 10 slots, 0x98 bytes: operator new in sub_6685E0;
// ctor 0x662EC0 __stdcall, destructor 0x662F70, deleting destructor vf00 0x662F50): the occupy
// arena. The players of each team standing in the occupy zone (m_strZoneName) are kept in a list
// per team; every third update the team members online get the two counts. Slots 2 / 3 / 5 .. 8
// are CBattleArenaInfo's (slot 3 the folded "return 2" 0x9A7320).

class CBattleArenaInfoOccupy : public CBattleArenaInfo
{
public:
    // 0x662EC0: the lists and the empty zone name; the update counter is not initialised.
    CBattleArenaInfoOccupy();
    // 0x662F70
    virtual ~CBattleArenaInfoOccupy();                                      // 0 (0x662F50)
    // CBattleArenaInfoOccupy::vf01 (0x663010): the update counter is reset; a missing game world
    // only logs "Invalid RefGameWorld in InitMatchData() %d!!".
    virtual void Initialize();                                              // 1 (0x663010)
    // CBattleArenaInfoOccupy::vf04 (0x663180): CBattleArenaInfo::Update, then every third call
    // 0x34D2 {0xFF, 0x20, the occupant counts of team 0 and 1 (BYTE)} to every team member
    // online.
    virtual void Update();                                                  // 4 (0x663180)
    // CBattleArenaInfoOccupy::vf09 (0x6632A0, retn 0Ch; object, zone, enter): when the zone's
    // code name equals m_strZoneName (CompareStringA 0x400 / NORM_IGNORECASE |
    // NORM_IGNOREKANATYPE), the player enters (nEnter 1: AddOccupant) or leaves (RemoveOccupant)
    // the occupants of his team. dwArg2 is an object with the code name (std::string) at +0x20;
    // its class is not identified yet (the caller of the arenas' slot 9 is in a later chunk).
    virtual void Slot09(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3);          // 9 (0x6632A0)

    // sub_663040 (team in al; arena, JID pushed): the JID joins the occupants of the team; a JID
    // that is there logs "%d User Already in OccupyZone", a team above 1 "Invalid Team
    // index(%d) in BattleArena AddOccupy()".
    void AddOccupant(BYTE byTeam, DWORD dwJID);
    // sub_6630F0 (team in al, JID in ebx, arena pushed): the JID leaves the occupants of the
    // team; "%d User doesn't exist in OccupyZone" / "Invalid Team index(%d) in BattleArena
    // RemoveOccupy()" otherwise.
    void RemoveOccupant(BYTE byTeam, DWORD dwJID);

public:
    std::list<DWORD>    m_alistOccupant[2]; // +60 JIDs in the occupy zone per team
    BYTE                m_byUpdateCount;    // +78 not initialised by the constructor
    std::string         m_strZoneName;      // +7C the occupy zone (code name)
};

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoOccupy, m_alistOccupant) == 0x60);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoOccupy, m_byUpdateCount) == 0x78);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoOccupy, m_strZoneName) == 0x7C);

C_ASSERT(sizeof(CBattleArenaInfoOccupy) == 0x98);
