#include "SR_GameServer/BattleArena.h"
#include "SR_GameServer/BattleArenaInfoPoint.h"

#include "BSLib/BSDebug.h"

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet (dword_C8258C)
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager
#include <string.h>
#include <strsafe.h>
#include "SR_GameServer/GameTime.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GObjExtern.h"          // CReferenceData::GetLevelData
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/Game.h"                // CGame::m_mapPCByJID
#include "SR_GameServer/MapFind.h"             // MapFindValue
#include "SR_GameServer/GItemEquip.h"          // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjCOS.h"            // CGObjCOS::m_pOwner
#include "SR_GameServer/GObjPC.h"             // m_COSManager
#include "SR_GameServer/Region.h"              // CRegion
#include "SR_GameServer/MainProcess.h"         // GetSingleton_CMainProcess
#include <vector>
#include "SR_GameServer/BattleArenaInfoFlag.h"     // CBattleArenaManager, OnDead_Monster
#include "SR_GameServer/EventHandlers.h"           // CReferenceData::FindAA4ByName
#include "SR_GameServer/GameExtern.h"              // GetSingleton_CBattleArenaManager

namespace
{

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoPoint


const WORD MSG_BATTLE_ARENA_NOTIFY = 0x34D2;

const BYTE BATTLE_ARENA_NOTIFY_POINTS = 0x40;

const BYTE BATTLE_ARENA_NOTIFY_SCORE_BOARD = 0x41;

const DWORD BATTLE_ARENA_PLAYER_KILL_POINTS = 6;

const DWORD BATTLE_ARENA_SCORE_INTERVAL = 3000;

}  // namespace

// 0x663380: the top five entries stay uninitialised.
CBattleArenaInfoPoint::CBattleArenaInfoPoint()
{
    m_byTopCount = 0;
    m_adwScore[0] = 0;
    m_adwScore[1] = 0;
    m_dwLastScoreTick = 0;
    m_bScorePending = 0;
}

// 0x663490: the members only (list, monster map, point map), then the base.
CBattleArenaInfoPoint::~CBattleArenaInfoPoint()
{
}

// CBattleArenaInfoPoint::vf02
void CBattleArenaInfoPoint::FlushScore()
{
    if (m_bScorePending)
    {
        SendScoreBoard();
        m_dwLastScoreTick = GetTickCount();
        m_bScorePending = 0;
    }
}

// CBattleArenaInfoPoint::vf03: unsigned compare; the sbb / add of the binary on the whole eax.
int CBattleArenaInfoPoint::GetWinner()
{
    DWORD dwScore0 = m_adwScore[0];
    DWORD dwScore1 = m_adwScore[1];
    DWORD dwHigh = dwScore0 & ~0xFFu;
    if (dwScore0 > dwScore1)
        return (int)dwHigh;
    return (int)((dwHigh | (dwScore0 < dwScore1 ? 0xFFu : 0u)) + 2);
}

// CBattleArenaInfoPoint::vf07
void CBattleArenaInfoPoint::OnPlayerKilled(CGObj* pVictim, CGObj* pKiller)
{
    if (!pVictim || !pKiller || !pKiller->IsPC())
        return;
    AddPoints(pKiller, BATTLE_ARENA_PLAYER_KILL_POINTS);
    if (m_byTicketDropRate)
        DropTicket(pVictim, pKiller);
}

// CBattleArenaInfoPoint::vf08: the respawn tick is taken before the list node is made; an
// unknown monster is only asserted.
void CBattleArenaInfoPoint::OnMonsterKilled(CGObj* pMonster, CGObj* pKiller)
{
    if (!pMonster || !pKiller || !pKiller->IsPC())
        return;
    std::map<CGObj*, const SBattleArenaNPCData*>::iterator it = m_mapMonster.find(pMonster);
    if (it == m_mapMonster.end())
    {
        BSAssertFail();
        return;
    }
    const SBattleArenaNPCData* pData = it->second;
    DWORD dwPoints = pData->m_dwPoints;
    RESPAWN respawn;
    respawn.pData = pData;
    respawn.dwRespawnTick = GetTickCount() + 1000 * pData->m_dwRespawnSec;
    m_listRespawn.push_back(respawn);
    m_mapMonster.erase(it);
    if (dwPoints)
        AddPoints(pKiller, dwPoints);
    if (m_byTicketDropRate)
        DropTicket(pMonster, pKiller);
}

// sub_663910: the players of the top five are looked up once before the members are walked;
// a missing one gets an empty name (the local empty std::string).
void CBattleArenaInfoPoint::SendScoreBoard()
{
    std::string strEmpty;
    CGObjPC* apTop[5];
    for (int i = 0; i < m_byTopCount; ++i)
        apTop[i] = CGame::FindPCByJID(m_aTop[i].dwJID);

    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(*it);
        if (!pPC)
            continue;
        CMsg* pMsg = GObj_Cast(pPC)->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
        BYTE byFF = 0xFF;
        BYTE byKind = BATTLE_ARENA_NOTIFY_SCORE_BOARD;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&m_adwScore[0], 4);
        pMsg->WriteBytes(&m_adwScore[1], 4);
        pMsg->WriteBytes(&m_byTopCount, 1);
        for (int i = 0; i < m_byTopCount; ++i)
        {
            BYTE byTeam = GetTeam(m_aTop[i].dwJID);
            pMsg->WriteBytes(&byTeam, 1);
            if (apTop[i])
                *pMsg << GetMemberName(GObj_Cast(apTop[i]));
            else
                *pMsg << strEmpty;
            pMsg->WriteBytes(&m_aTop[i].dwPoints, 4);
        }
        GObj_Cast(pPC)->SendMsgToPeer(pMsg);
    }
}

// sub_663E00
void CBattleArenaInfoPoint::AddPoints(CGObj* pKiller, DWORD dwPoints)
{
    if (!dwPoints)
        return;
    DWORD dwJID = pKiller->GetJID();
    BYTE byTeam = GetTeam(dwJID);
    if (byTeam == 0xFF)
        return;

    CMsg* pMsg = pKiller->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
    BYTE byFF = 0xFF;
    BYTE byKind = BATTLE_ARENA_NOTIFY_POINTS;
    pMsg->WriteBytes(&byFF, 1);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwPoints, 4);
    pKiller->SendMsgToPeer(pMsg);

    m_adwScore[byTeam] += dwPoints;
    std::map<DWORD, DWORD>::iterator it = m_mapPoints.find(dwJID);
    if (it == m_mapPoints.end())
    {
        m_mapPoints.insert(std::map<DWORD, DWORD>::value_type(dwJID, dwPoints));
    }
    else
    {
        dwPoints += it->second;
        it->second = dwPoints;
    }

    if (m_byTopCount)
    {
        UpdateTopFive(dwJID, dwPoints);
    }
    else
    {
        m_byTopCount = 1;
        m_aTop[0].dwPoints = dwPoints;
        m_aTop[0].dwJID = dwJID;
    }

    DWORD dwTick = GetTickCount();
    if (dwTick - m_dwLastScoreTick <= BATTLE_ARENA_SCORE_INTERVAL)
    {
        m_bScorePending = 1;
    }
    else
    {
        SendScoreBoard();
        m_dwLastScoreTick = dwTick;
    }
}

// sub_663F90: a known player's entry takes the new total and the walk starts above it; an
// unknown one is appended while there is room and the walk starts at the last entry. Every
// entry with fewer points (unsigned) moves down one place (not past the fifth).
int CBattleArenaInfoPoint::UpdateTopFive(DWORD dwJID, DWORD dwPoints)
{
    int i = 0;
    if (m_byTopCount)
    {
        while (m_aTop[i].dwJID != dwJID)
        {
            ++i;
            if (i >= m_byTopCount)
                break;
        }
        if (i < m_byTopCount)
            m_aTop[i--].dwPoints = dwPoints;
    }

    BYTE byCount = m_byTopCount;
    if (i == byCount)
    {
        if (byCount < 5)
        {
            m_aTop[byCount].dwPoints = dwPoints;
            m_aTop[m_byTopCount++].dwJID = dwJID;
        }
        --i;
    }

    for (; i >= 0; --i)
    {
        if (m_aTop[i].dwPoints >= dwPoints)
            break;
        if (i < 4)
            m_aTop[i + 1] = m_aTop[i];
        m_aTop[i].dwPoints = dwPoints;
        m_aTop[i].dwJID = dwJID;
    }
    return i;
}

// ---------------------------------------------------------------------------------------------
// Chunk 110: the set-up, the update and the monster spawns of the point arena

// sub_6636D0. The place is built once (cell 0, the WORD region and the short coordinates of
// the record); the radius is the DWORD +0x38 as a float.
int CBattleArenaInfoPoint::SpawnMonsters(int nCount, const SBattleArenaNPCData* pData)
{
    if (!pData)
        BSAssertFail();
    GOBJ_PLACE place;
    place.wRegionID = pData->m_wRegion;
    place.x = (float)pData->m_sX;
    place.dw00 = 0;
    place.dw04 = 0;
    place.y = (float)pData->m_sY;
    place.z = (float)pData->m_sZ;
    if (!nCount)
        return 1;
    const WORD* pwWorld = &m_w2C;
    do
    {
        GetSingleton_CBattleArenaManager();
        CGObj* pMonster = CBattleArenaManager::SpawnArenaMonster(
            pData->m_strCodeName.c_str(), &place, pwWorld, (float)pData->m_dwRadius,
            pData->m_by34);
        if (pMonster)
        {
            CEventHandlers* pHandlers = pMonster->GetEventHandlers();
            if (pHandlers)
            {
                pHandlers->AddHandler(0, 2, new BATTLE_ARENA_EVENT_HANDLERS::OnDead_Monster,
                                      NULL);
                m_mapMonster.insert(std::map<CGObj*, const SBattleArenaNPCData*>::value_type(
                    pMonster, pData));
            }
            else
            {
                BSAssertFail();
            }
        }
    }
    while (--nCount);
    return 1;
}

// CBattleArenaInfoPoint::vf01. The NPC data vector is walked with checked iterators, its end
// taken once.
void CBattleArenaInfoPoint::Initialize()
{
    m_byTopCount = 0;
    m_adwScore[0] = 0;
    m_adwScore[1] = 0;
    m_dwLastScoreTick = 0;
    m_bScorePending = 0;
    GetSingleton_CBattleArenaManager();
    WORD* pwWorld = &m_w2C;
    if (!BattleArena_HasGameWorld(*pwWorld))
        return;
    const BYTE* pRefWorld = (const BYTE*)GetGameWorldID();
    if (!pRefWorld)
    {
        LogPrintf(0x2000000, "Invalid RefGameWorld in Battle Arena %d!!", *pwWorld);
        BSAssertFail();
    }
    CReferenceData* pRefData = GetSingleton_CGameReferenceData();
    const BYTE* pConfig =
        (const BYTE*)&((const RefGameWorld*)pRefWorld)->ConfigGroupCodeName128;
    pRefData->GetParamFloat("BATTLE_ARENA_REWARD_WIN", pConfig, &m_afRate[0]);
    pRefData->GetParamFloat("BATTLE_ARENA_REWARD_LOSE", pConfig, &m_afRate[1]);
    pRefData->GetParamFloat("BATTLE_ARENA_REWARD_DRAW", pConfig, &m_afRate[2]);
    int nDropRate = 0;
    pRefData->GetParamInt("BATTLE_ARENA_TICKET_DROP_RATE", pConfig, &nDropRate);
    m_byTicketDropRate = (BYTE)nDropRate;
    const std::string& strWorld = ((const RefGameWorld*)pRefWorld)->WorldCodeName128;
    const std::vector<SBattleArenaNPCData>* pNPCs =
        (const std::vector<SBattleArenaNPCData>*)GetSingleton_CGameReferenceData()->FindAA4ByName(strWorld);
    if (!pNPCs)
    {
        LogPrintf(0x2000000, "No NPC Data in Battle Arena %s!!", strWorld.c_str());
        BSAssertFail();
        return;
    }
    std::vector<SBattleArenaNPCData>::const_iterator itEnd = pNPCs->end();
    for (std::vector<SBattleArenaNPCData>::const_iterator it = pNPCs->begin(); it != itEnd; ++it)
    {
        if (it->m_dwTeam == (DWORD)m_by30)
            SpawnMonsters((int)it->m_dwCount, &*it);
    }
}

// CBattleArenaInfoPoint::vf04. The respawn list is walked with checked iterators.
void CBattleArenaInfoPoint::Update()
{
    GetSingleton_CBattleArenaManager();
    if (!BattleArena_HasGameWorld(m_w2C))
        return;
    CBattleArenaInfo::Update();
    DWORD dwNow = GetTickCount();
    if (m_bScorePending && dwNow - m_dwLastScoreTick > BATTLE_ARENA_SCORE_INTERVAL)
    {
        SendScoreBoard();
        m_dwLastScoreTick = dwNow;
        m_bScorePending = 0;
    }
    std::list<RESPAWN>::iterator it = m_listRespawn.begin();
    while (it != m_listRespawn.end())
    {
        if (dwNow < it->dwRespawnTick)
        {
            ++it;
            continue;
        }
        SpawnMonsters(1, it->pData);
        it = m_listRespawn.erase(it);
    }
}
