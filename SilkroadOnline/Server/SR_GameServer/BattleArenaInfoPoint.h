#pragma once
#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>
#include "SR_GameServer/BattleArena.h"

class CGObj;

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoPoint (vftable 0xB058F0, 0xC0 bytes; ctor 0x663380, dtor 0x663490, deleting
// destructor 0x663420): the point arena. Killed players give 6 points, killed monsters the
// points of their NPC data; the team scores and the top five go to every member (0x34D2, kind
// 0x41), at most every 3 seconds. A killed monster respawns after its delay (Update). Slots 5,
// 6 and 9 are CBattleArenaInfo's.

class CBattleArenaInfoPoint : public CBattleArenaInfo
{
public:
    // A killed monster waiting for its respawn (the list +0x80).
    struct RESPAWN
    {
        const SBattleArenaNPCData*  pData;          // +00
        DWORD                       dwRespawnTick;  // +04 GetTickCount() of the respawn
    };

    // A player of the top five (+0x8C), points first.
    struct TOP_ENTRY
    {
        DWORD   dwPoints;   // +00
        DWORD   dwJID;      // +04
    };

    // 0x663380 (__stdcall)
    CBattleArenaInfoPoint();
    // 0x663490 (deleting destructor CBattleArenaInfoPoint::vf00 0x663420)
    virtual ~CBattleArenaInfoPoint();                                       // 0

    // CBattleArenaInfoPoint::vf01 (0x663530, chunk 110): the scores, the top count and the
    // score board state are reset; for a world of the battle arena (BattleArena_HasGameWorld;
    // the manager asserted) the reward rates (BATTLE_ARENA_REWARD_WIN / _LOSE / _DRAW) and the
    // ticket drop rate come from the parameters of the world reference ("Invalid RefGameWorld
    // in Battle Arena %d!!" asserted without one), then every NPC data record of the world's code
    // name ("No NPC Data in Battle Arena %s!!" asserted without one: no spawns) of the
    // arena's team (m_by30) spawns its m_dwCount monsters (SpawnMonsters).
    virtual void Initialize();                                              // 1
    // CBattleArenaInfoPoint::vf02 (0x663B60): a pending score board goes out now.
    virtual void FlushScore();                                              // 2
    // CBattleArenaInfoPoint::vf03 (0x663B90): team 0 with more points: al 0; team 1 with more:
    // al 1; a draw: al 2. The upper bits of eax are those of team 0's score (+1 for team 1).
    virtual int GetWinner();                                                // 3
    // CBattleArenaInfoPoint::vf04 (0x663BB0, chunk 110): for a world of the battle arena the base
    // update, a pending score board once 3 s passed since the last one, then every due respawn
    // (one monster each, SpawnMonsters) leaves the list.
    virtual void Update();                                                  // 4
    // CBattleArenaInfoPoint::vf07 (0x663DC0): a player killed by a player: 6 points, then the
    // ticket roll.
    virtual void OnPlayerKilled(CGObj* pVictim, CGObj* pKiller);            // 7
    // CBattleArenaInfoPoint::vf08 (0x663CA0): a monster of the arena killed by a player: it
    // waits for its respawn, its points go to the killer, then the ticket roll.
    virtual void OnMonsterKilled(CGObj* pMonster, CGObj* pKiller);          // 8

    // sub_6636D0 (count in ecx, NPC data in esi, arena pushed; chunk 110): nCount monsters of
    // the NPC data spawn at its place (CBattleArenaManager::SpawnArenaMonster with its radius
    // and BYTE +0x34; the manager asserted each time; a NULL data is asserted, then read); each
    // gets BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster (kind 0, event 2) and goes into
    // m_mapMonster (a monster without handlers is asserted). Always 1.
    int SpawnMonsters(int nCount, const SBattleArenaNPCData* pData);
    // sub_663910 (__thiscall): the score board (0x34D2 {0xFF, 0x41, the two scores, the top
    // count, per entry the team, the name and the points}) to every member online.
    void SendScoreBoard();
    // sub_663E00 (killer in eax, arena and points pushed): the points go to the killer's
    // player and team (0x34D2 {0xFF, 0x40, points} to him) and into the top five; the score
    // board goes out unless one went out in the last 3 seconds (then it is marked pending).
    void AddPoints(CGObj* pKiller, DWORD dwPoints);
    // sub_663F90 (arena in ecx, JID in ebx, points in edi): the player's new total moves up in
    // the top five (a new player enters while there are fewer than five, or replaces the last
    // one with fewer points). eax: the index the walk stopped at (-1 .. 3).
    int UpdateTopFive(DWORD dwJID, DWORD dwPoints);

public:
    DWORD                                               m_adwScore[2];      // +60 per team
    std::map<DWORD, DWORD>                              m_mapPoints;        // +68 JID -> points
    std::map<CGObj*, const SBattleArenaNPCData*>        m_mapMonster;       // +74 the spawned
    std::list<RESPAWN>                                  m_listRespawn;      // +80
    TOP_ENTRY                                           m_aTop[5];          // +8C
    BYTE                                                m_byTopCount;       // +B4
    DWORD                                               m_dwLastScoreTick;  // +B8
    BYTE                                                m_bScorePending;    // +BC
};

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_adwScore) == 0x60);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_mapPoints) == 0x68);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_mapMonster) == 0x74);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_listRespawn) == 0x80);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_aTop) == 0x8C);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_byTopCount) == 0xB4);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_dwLastScoreTick) == 0xB8);

C_ASSERT(FIELD_OFFSET(CBattleArenaInfoPoint, m_bScorePending) == 0xBC);

C_ASSERT(sizeof(CBattleArenaInfoPoint) == 0xC0);
