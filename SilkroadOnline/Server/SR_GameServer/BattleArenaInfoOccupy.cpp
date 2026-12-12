#include "SR_GameServer/BattleArenaInfoOccupy.h"
#include "ServerCommon/RefDataTeleport.h"

#include "BSNet/Msg.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/Game.h"                // CGame::FindPCByJID
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjPC.h"
#include "BSLib/BSDebug.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"   // CBattleArenaManager, OnDead_Monster
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"           // g_pBattleArenaManager

namespace
{

const WORD MSG_BATTLE_ARENA_NOTIFY      = 0x34D2;

const BYTE BATTLE_ARENA_NOTIFY_INFO     = 0xFF;

const BYTE BATTLE_ARENA_INFO_OCCUPANTS  = 0x20;

}  // namespace

// CBattleArenaInfoOccupy::ctor
CBattleArenaInfoOccupy::CBattleArenaInfoOccupy()
{
}

// CBattleArenaInfoOccupy::dtor
CBattleArenaInfoOccupy::~CBattleArenaInfoOccupy()
{
}

// CBattleArenaInfoOccupy::vf01
void CBattleArenaInfoOccupy::Initialize()
{
    m_byUpdateCount = 0;
    if (!GetGameWorldID())
        LogPrintf(0x2000000, "Invalid RefGameWorld in InitMatchData() %d!!", m_w2C);
}

// sub_663040
void CBattleArenaInfoOccupy::AddOccupant(BYTE byTeam, DWORD dwJID)
{
    if (byTeam > 1)
    {
        LogPrintf(0x2000000, "Invalid Team index(%d) in BattleArena AddOccupy()", byTeam);
        return;
    }
    std::list<DWORD>& listOccupant = m_alistOccupant[byTeam];
    for (std::list<DWORD>::iterator it = listOccupant.begin(); it != listOccupant.end(); ++it)
    {
        if (*it == dwJID)
        {
            LogPrintf(0x2000000, "%d User Already in OccupyZone", dwJID);
            return;
        }
    }
    listOccupant.push_back(dwJID);
}

// sub_6630F0
void CBattleArenaInfoOccupy::RemoveOccupant(BYTE byTeam, DWORD dwJID)
{
    if (byTeam > 1)
    {
        LogPrintf(0x2000000, "Invalid Team index(%d) in BattleArena RemoveOccupy()", byTeam);
        return;
    }
    std::list<DWORD>& listOccupant = m_alistOccupant[byTeam];
    for (std::list<DWORD>::iterator it = listOccupant.begin(); it != listOccupant.end(); ++it)
    {
        if (*it == dwJID)
        {
            listOccupant.erase(it);
            return;
        }
    }
    LogPrintf(0x2000000, "%d User doesn't exist in OccupyZone", dwJID);
}

// CBattleArenaInfoOccupy::vf04: the counts are the low bytes of the list sizes.
void CBattleArenaInfoOccupy::Update()
{
    CBattleArenaInfo::Update();
    if (++m_byUpdateCount < 3)
        return;
    m_byUpdateCount = 0;
    for (std::map<DWORD, BYTE>::iterator it = m_mapTeamByJID.begin();
         it != m_mapTeamByJID.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
            continue;
        CMsg* pMsg = pPC->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
        BYTE byCount0 = (BYTE)m_alistOccupant[0].size();
        BYTE byCount1 = (BYTE)m_alistOccupant[1].size();
        BYTE abHeader[2] = { BATTLE_ARENA_NOTIFY_INFO, BATTLE_ARENA_INFO_OCCUPANTS };
        pMsg->WriteBytes(&abHeader[0], 1);
        pMsg->WriteBytes(&abHeader[1], 1);
        pMsg->WriteBytes(&byCount0, 1);
        pMsg->WriteBytes(&byCount1, 1);
        pPC->SendMsgToPeer(pMsg);
    }
}

// CBattleArenaInfoOccupy::vf09: the JID is read once for the list and once more for the team.
void CBattleArenaInfoOccupy::Slot09(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3)
{
    CGObj* pObj = (CGObj*)dwArg1;
    if (!dwArg2 || !pObj)
        return;
    // The zone object's code name (see the declaration).
    const std::string& strZone = ((const RefTeleportLinkedEvent*)dwArg2)->str20;
    const char* pszOwn = m_strZoneName.c_str();
    const char* pszZone = strZone.c_str();
    int nOwnLength = lstrlenA(pszOwn);
    int nZoneLength = lstrlenA(pszZone);
    if (CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, pszZone, nZoneLength,
                       pszOwn, nOwnLength) != CSTR_EQUAL)
        return;
    DWORD dwJID = pObj->GetJID();
    BYTE byTeam = GetTeam(pObj->GetJID());
    if (dwArg3 == 1)
        AddOccupant(byTeam, dwJID);
    else
        RemoveOccupant(byTeam, dwJID);
}

// ---------------------------------------------------------------------------------------------
// BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster (chunk 95; BattleArenaInfoFlag.h)

namespace BATTLE_ARENA_EVENT_HANDLERS
{

// BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster::vf01
int OnDead_Monster::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwMonster = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwMonster, sizeof(dwMonster));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pMonster = (CGObj*)dwMonster;
    CGObj* pKiller = (CGObj*)dwKiller;
    if (!pMonster || !pKiller || !pKiller->IsPC())
        return 2;
    if (!g_pBattleArenaManager)
        BSAssertFail();
    CBattleArenaManager* pMgr = g_pBattleArenaManager;
    GOBJ_POSITION pos;
    CBattleArenaInfo* pArena = pMgr->FindArena(*(DWORD*)pMonster->GetWorldID(&pos));
    if (!pArena)
    {
        BSAssertFail();
        return 2;
    }
    BYTE by32 = pArena->Get32();
    BYTE byKind = pArena->GetKind();
    if (GetSingleton_CBattleArenaManager()->GetTableValue(byKind, by32))
        return 2;
    pArena->OnMonsterKilled(pMonster, pKiller);
    return 1;
}

}  // namespace BATTLE_ARENA_EVENT_HANDLERS
