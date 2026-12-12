#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <list>
#include <map>
#include <string>

#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/BattleArenaInfo.h"

class CGObj;

class CGObjChar;

class CByteStream;

class CMsg;

// ---------------------------------------------------------------------------------------------
// The NPC data of an arena (the 0x4C-byte records of the reference data map +0xAA4 under the
// code name of the arena's game world, CReferenceData::FindAA4ByName). Only the fields the
// ported code reads are named.

struct SBattleArenaNPCData
{
    std::string m_strCodeName;      // +00 the monster's code name
    WORD        m_wRegion;          // +1C
    short       m_sX;               // +1E
    short       m_sY;               // +20
    short       m_sZ;               // +22
    DWORD       m_dwTeam;           // +24 compared with CBattleArenaInfo::m_by30
    DWORD       m_dwPoints;         // +28 the points of a kill
    DWORD       m_dwCount;          // +2C the monsters spawned at the start
    DWORD       m_dwRespawnSec;     // +30 the respawn delay of a killed monster
    BYTE        m_by34;             // +34
    DWORD       m_dwRadius;         // +38
    BYTE        m_ab3C[0x10];       // +3C
};

C_ASSERT(FIELD_OFFSET(SBattleArenaNPCData, m_dwPoints) == 0x28);

C_ASSERT(FIELD_OFFSET(SBattleArenaNPCData, m_dwRespawnSec) == 0x30);

C_ASSERT(sizeof(SBattleArenaNPCData) == 0x4C);

// CBattleArenaInfoOccupy (the occupy arena): BattleArenaInfoOccupy.h.

// CBattleArenaInfoFlag (the flag arena): BattleArenaInfoFlag.h.


// sub_669F70 (world ID pushed, read as its low WORD; the arena infos' slots 1 / 4,
// CGameWorld_BattleArena::vf13, sub_662D00): the game world manager has the world in its map
// +0x48 (CGameWorldMgr::HasWorld48), 1 / 0.
BOOL BattleArena_HasGameWorld(DWORD dwWorldID);
