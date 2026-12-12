#pragma once
#include <winsock2.h>
#include <windows.h>
#include <map>
#include <vector>
#include "BSLib/StdextHash.h"
#include "SR_GameServer/AITactics.h"

// 0xC82620 (AITactics.h)
extern DWORD g_dwAITick;

namespace AI
{

// GameAI.h: the AI system: CGameAI (0xD6A96C) with its tactics, AI messages, hives and tactics
// groups, the squads of AI::CSquadManager and the direction helpers. The members of AI::CSquad
// but AddTactics / ReleasePlace / ChangePlace are in AISquad.cpp.


class CSquadManager;

// ---------------------------------------------------------------------------------------------
// AI::CSquadManager (vftable 0xAF967C, 0xCC bytes; CGameAI +3C, made by CGameAI::Initialize).

class CSquadManager
{
public:
    // sub_54A890 (__stdcall)
    CSquadManager();
    // sub_54A900 (deleting AI::CSquadManager::vf00 0x54AAA0): the squads are forgotten, then
    // the members go.
    virtual ~CSquadManager();                                                   // 0

    // sub_53D940 (manager in eax; target ID, tactics, bForce pushed): the tactics joins the
    // squad of the target, a new one when the target has none. The squad, NULL when it did not
    // join (asserts without a tactics, or without a target and a tactics).
    CSquad* JoinSquad(DWORD dwTargetID, CTactics* pTactics, BYTE bForce);
    // sub_54A990 (in eax): the 8 unit directions (X, 0, Z) of the squad places, 22 + 45 * n
    // degrees. Returns the X of the last one (left in eax).
    DWORD InitPlaceDirections();
    // sub_55DCC0 (squad pointer in eax, manager in edi; AISquad.cpp): the squad of the target of
    // *ppSquad goes back to the pool and out of the map; FALSE (asserted) when the map has
    // none.
    BYTE ReleaseSquad(CSquad** ppSquad);
    // sub_5875D0 (manager in eax, target ID pushed; the skill areas of a squad): the squad of
    // the target, NULL without one.
    CSquad* FindSquad(DWORD dwTargetID) const
    {
        std::map<DWORD, CSquad*>::const_iterator it = m_mapSquad.find(dwTargetID);
        return it == m_mapSquad.end() ? NULL : it->second;
    }

public:
    std::map<DWORD, CSquad*>        m_mapSquad;             // +04 by target ID
    // +10 (sub_542950 / sub_5429A0) "AI::CSquad"
    CChunkAllocatorST<CSquad>       m_SquadAlloc;
    Vector3                         m_avPlaceDir[8];        // +6C
};

C_ASSERT(FIELD_OFFSET(CSquadManager, m_SquadAlloc) == 0x10);

C_ASSERT(FIELD_OFFSET(CSquadManager, m_avPlaceDir) == 0x6C);

C_ASSERT(sizeof(CSquadManager) == 0xCC);

}  // namespace AI
