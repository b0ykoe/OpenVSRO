#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <vector>

#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/OverlappedJobMgr.h"

// The members of CGame that are classes of later parts. Only the size and the calls of the
// game are fixed here; each owner replaces its block with the class.

class CMsg;

class CGame;

C_ASSERT(sizeof(stdext::hash_set<DWORD>) == 0x28);

class CGObjFactory;
