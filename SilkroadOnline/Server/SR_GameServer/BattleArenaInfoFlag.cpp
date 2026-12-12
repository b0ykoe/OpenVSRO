#include "SR_GameServer/BattleArena.h"
#include "SR_GameServer/BattleArenaInfoOccupy.h"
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
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/BattleArenaInfoFlag.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"            // RefObjItem::SetID
#include "ServerCommon/ReferenceData.h"         // RefSetItemGroup, RefMagicOptGroup
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/InstanceItem.h"
#include "EngineCommon/EngineMath.h"
#include "NavMesh_new/RegionID.h"
#include "NavMesh_new/RegionManagerBody.h"      // g_pRegionManager slots 11 / 12
#include "ServerCommon/RefRecords.h"            // RefSkill
#include "SR_GameServer/CmdSrcNet.h"            // CCmdSource
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::FindWorld / SpawnMonster
#include "SR_GameServer/EventHandlers.h"        // CReferenceData::FindAA4ByName
#include "SR_GameServer/GameAI.h"               // CGameAI::FindForRef
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameWorldExtern.h"      // GameWorld_FindRegion, g_pRegionManager
#include "SR_GameServer/GItemMonsterCapsule.h"  // CReferenceData::FindSkillByCodeName
#include "SR_GameServer/GObjMoverByCmd.h"       // GOBJ_MOVE_INFO, GOBJ_MOVE_INFO::Write

namespace
{

const WORD MSG_SHARD_BATTLE_ARENA = 0x74D0;

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoPoint


const WORD MSG_BATTLE_ARENA_NOTIFY = 0x34D2;

// ---------------------------------------------------------------------------------------------
// Chunk 43


// The JID AreEnemies uses: a player's own, a COS's owner's (0 without owner), else 0.
DWORD ArenaJID(CGObjChar* pChar)
{
    if (GObj_Cast(pChar)->IsPC())
        return GObj_Cast(pChar)->GetJID();
    if (GObj_Cast(pChar)->IsCOS())
    {
        CGObjChar* pOwner = static_cast<CGObjCOS*>(pChar)->m_pOwner;
        if (pOwner)
            return GObj_Cast(pOwner)->GetJID();
    }
    return 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CBattleArenaInfoFlag (chunk 60)

namespace
{

// The kinds of the 0x34D2 messages of the flag arena (after the 0xFF).
const BYTE FLAG_NOTIFY_TAKEN_OWN    = 0x80;     // + the carrier's name
const BYTE FLAG_NOTIFY_TAKEN_OTHER  = 0x81;
const BYTE FLAG_NOTIFY_CAPTURE      = 0x82;
const BYTE FLAG_NOTIFY_DROPPED      = 0x83;
const BYTE FLAG_NOTIFY_DELIVERED    = 0x84;     // + team, name
const BYTE FLAG_NOTIFY_FLAP_BUSY    = 0x85;
const BYTE FLAG_NOTIFY_POLE_BUSY    = 0x86;
const BYTE FLAG_NOTIFY_BLOCKED      = 0x87;
const BYTE FLAG_NOTIFY_SCORE        = 0x88;     // + red, blue score

// CBattleArenaInfo::SendNotify's value for a carrier at a flap / a second flag.
const BYTE FLAG_NOTIFY_HAS_FLAG     = 0x89;

const DWORD FLAG_KIND_FLAP = 1;
const DWORD FLAG_KIND_POLE = 2;

// 0x34D2 {0xFF, byKind} to the player.
void SendFlagNotify(CGObj* pPC, BYTE byKind)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
    BYTE byFF = 0xFF;
    pMsg->WriteBytes(&byFF, 1);
    pMsg->WriteBytes(&byKind, 1);
    pPC->SendMsgToPeer(pMsg);
}

// CompareStringA(0x400, 0x10001) of the code name with the name (the inline test of
// sub_664A00 / vf06).
bool IsCodeName(const char* pszCodeName, const char* pszName)
{
    int nNameLen = lstrlenA(pszName);
    int nCodeLen = lstrlenA(pszCodeName);
    return CompareStringA(0x400, 0x10001, pszCodeName, nCodeLen, pszName, nNameLen) ==
           CSTR_EQUAL;
}

inline CGObjChar* AsChar(CGObj* pObj)
{
    return static_cast<CGObjChar*>(pObj);
}

inline CGObjPC* AsPC(CGObj* pObj)
{
    return static_cast<CGObjPC*>(pObj);
}

}  // namespace

// CBattleArenaInfoFlag::ctor (0x664030): the base, the flag map (sub_666100), the carrier map
// (sub_528BD0) and the list; the score tick, the pending flag and both scores 0 (m_pFlagSkill
// is left as it is).
CBattleArenaInfoFlag::CBattleArenaInfoFlag()
{
    m_dwScoreTick = 0;
    m_bScorePending = 0;
    m_wBlueScore = 0;
    m_wRedScore = 0;
}

// 0x664150
CBattleArenaInfoFlag::~CBattleArenaInfoFlag()
{
}

// sub_6656A0 (player in eax, arena pushed): a carrier drops his flag: a flag object
// ("NPC_BATTLE_ARENA_FLAGWAR_FLAG", radius 0, flags 0xFF) spawns at his place (asserted when
// the spawn fails) and joins the dropped flags, the JID leaves the carrier map, every member
// online gets 0x34D2 {0xFF, 0x83}. Nothing for NULL or a player without a flag.
void CBattleArenaInfoFlag::DropFlag(CGObj* pPC)
{
    if (!pPC)
        return;
    std::map<DWORD, DWORD>::iterator itCarrier = m_mapCarrier.find(pPC->GetJID());
    if (itCarrier == m_mapCarrier.end())
        return;
    GetSingleton_CBattleArenaManager();
    CGObj* pFlag = CBattleArenaManager::SpawnArenaMonster("NPC_BATTLE_ARENA_FLAGWAR_FLAG",
                                                          &pPC->GetPlace(), &m_w2C, 0.0f, 0xFF);
    if (!pFlag)
    {
        BSAssertFail();
        return;
    }
    m_listDropped.push_back(pFlag);
    m_mapCarrier.erase(itCarrier);
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID(*it);
        if (pMember)
            SendFlagNotify(GObj_Cast(pMember), FLAG_NOTIFY_DROPPED);
    }
}

// sub_665510 (__stdcall; slot 4): the carriers who are gone leave the carrier map; the ones who
// carried their flag for more than 60 seconds are collected and drop it (DropFlag), and their
// capture ends (CancelCapture). The checked iterators are walked as plain iterators.
void CBattleArenaInfoFlag::DropExpiredFlags()
{
    std::vector<CGObjPC*> vecExpired;
    for (std::map<DWORD, DWORD>::iterator it = m_mapCarrier.begin(); it != m_mapCarrier.end();)
    {
        DWORD dwTick = it->second;
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
        {
            it = m_mapCarrier.erase(it);
            continue;
        }
        if (GetTickCount() - dwTick > 60000)
            vecExpired.push_back(pPC);
        ++it;
    }
    for (std::vector<CGObjPC*>::iterator it = vecExpired.begin(); it != vecExpired.end(); ++it)
    {
        CGObjPC* pPC = *it;
        DropFlag(GObj_Cast(pPC));
        CancelCapture(GObj_Cast(pPC));
    }
}

// CBattleArenaInfoFlag::vf04 (0x664FB0): for a world the manager (asserted) knows: the base
// update, the captures, the expired carriers, then a pending score (at most every 3 seconds).
void CBattleArenaInfoFlag::Update()
{
    GetSingleton_CBattleArenaManager();
    if (!BattleArena_HasGameWorld(m_w2C))
        return;
    CBattleArenaInfo::Update();
    UpdateCaptures();
    DropExpiredFlags();
    if (m_bScorePending)
    {
        DWORD dwTick = GetTickCount();
        if (dwTick - m_dwScoreTick > 3000)
        {
            SendScore();
            m_dwScoreTick = dwTick;
            m_bScorePending = 0;
        }
    }
}

// CBattleArenaInfoFlag::vf05 (0x6658B0): event 4 goes to the base; any other event drops the
// member's flag and ends his capture.
void CBattleArenaInfoFlag::OnMemberEvent(CGObj* pObj, BYTE byEvent)
{
    if (!pObj)
        return;
    if (byEvent == 4)
    {
        CBattleArenaInfo::OnMemberEvent(pObj, 4);
        return;
    }
    DropFlag(pObj);
    CancelCapture(pObj);
}

// CBattleArenaInfoFlag::vf07 (0x665BD0): a killed player drops his flag and ends his capture;
// the ticket may drop (m_byTicketDropRate set); the other team scores (a red victim: blue, a
// blue one: red); the score goes out at most every 3 seconds, else it is marked pending.
void CBattleArenaInfoFlag::OnPlayerKilled(CGObj* pVictim, CGObj* pKiller)
{
    if (!pVictim || !pVictim->IsPC())
        return;
    DropFlag(pVictim);
    CancelCapture(pVictim);
    if (m_byTicketDropRate)
        DropTicket(pVictim, pKiller);
    BYTE byTeam = GetTeam(pVictim->GetJID());
    if (byTeam == 0)
        ++m_wBlueScore;
    else if (byTeam == 1)
        ++m_wRedScore;
    DWORD dwTick = GetTickCount();
    if (dwTick - m_dwScoreTick <= 3000)
    {
        m_bScorePending = 1;
    }
    else
    {
        SendScore();
        m_dwScoreTick = dwTick;
    }
}

// CBattleArenaInfoFlag::vf01. The NPC data record is read for its region and short position;
// the place has no cell (SpawnArenaMonster resolves it).
// "No NPC Data in Battle Arena %s!!" gets the code name of the world (the binary passes the
// 28-byte std::string object by value; %s takes its first DWORD as the pointer).
void CBattleArenaInfoFlag::Initialize()
{
    m_dwScoreTick = 0;
    m_bScorePending = 0;
    m_wBlueScore = 0;
    m_wRedScore = 0;
    m_pFlagSkill = GetSingleton_CGameReferenceData()->FindSkillByCodeName(std::string("SKILL_BATTLE_ARENA_FLAG_GET_01", 30));
    if (!m_pFlagSkill)
        BSAssertFail();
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
    int nDropRate;
    pRefData->GetParamInt("BATTLE_ARENA_TICKET_DROP_RATE", pConfig, &nDropRate);
    m_byTicketDropRate = (BYTE)nDropRate;
    const std::vector<SBattleArenaNPCData>* pNPCs =
        (const std::vector<SBattleArenaNPCData>*)GetSingleton_CGameReferenceData()->FindAA4ByName(
            ((const RefGameWorld*)pRefWorld)->WorldCodeName128);
    if (!pNPCs)
    {
        LogPrintf(0x2000000, "No NPC Data in Battle Arena %s!!",
                  ((const RefGameWorld*)pRefWorld)->WorldCodeName128.c_str());
        BSAssertFail();
    }
    for (std::vector<SBattleArenaNPCData>::const_iterator it = pNPCs->begin();
         it != pNPCs->end(); ++it)
    {
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = it->m_wRegion;
        place.x = (float)it->m_sX;
        place.y = (float)it->m_sY;
        place.z = (float)it->m_sZ;
        GetSingleton_CBattleArenaManager();
        CGObj* pFlag = CBattleArenaManager::SpawnArenaMonster(it->m_strCodeName.c_str(), &place,
                                                              pwWorld, 0.0f, 0xFF);
        if (pFlag)
            RegisterFlag(pFlag);
    }
}

// sub_6647E0. The team map is walked (not the member list); the carrier's tick is taken
// before the insert.
BYTE CBattleArenaInfoFlag::PickUpFlag(DWORD dwJID)
{
    CGObjPC* pCarrier = CGame::FindPCByJID(dwJID);
    if (!pCarrier)
        return 0;
    BYTE byTeam = GetTeam(dwJID);
    if (byTeam == 0xFF)
    {
        BSAssertFail();
        return 0;
    }
    if (m_pFlagSkill &&
        !pCarrier->m_SkillBlock.UseSkill(m_pFlagSkill, 0, 0))
    {
        LogPrintf(0x2000001, "EngageBuffSkill Failed (%s)", m_pFlagSkill->Basic_Code.c_str());
        BSAssertFail();
        return 0;
    }
    CGObj* pCarrierObj = GObj_Cast(pCarrier);
    BYTE byBodyMode = pCarrierObj->GetBodyMode();
    if (byBodyMode == 4 || pCarrierObj->GetBodyMode() == 7 || pCarrierObj->GetBodyMode() == 6)
        pCarrierObj->SetBodyMode(0, 0xFF, 0.0f, 0);
    m_mapCarrier.insert(std::map<DWORD, DWORD>::value_type(dwJID, GetTickCount()));
    for (std::map<DWORD, BYTE>::iterator it = m_mapTeamByJID.begin(); it != m_mapTeamByJID.end();
         ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
            continue;
        CGObj* pObj = GObj_Cast(pPC);
        CMsg* pMsg = pObj->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
        BYTE byFF = 0xFF;
        pMsg->WriteBytes(&byFF, 1);
        if (it->second == byTeam)
        {
            BYTE byKind = FLAG_NOTIFY_TAKEN_OWN;
            pMsg->WriteBytes(&byKind, 1);
            *pMsg << GetMemberName(pCarrierObj);
        }
        else
        {
            BYTE byKind = FLAG_NOTIFY_TAKEN_OTHER;
            pMsg->WriteBytes(&byKind, 1);
        }
        pObj->SendMsgToPeer(pMsg);
    }
    ((CGObjChar*)pCarrier)->SetAsyncQueryPending(0);
    return 1;
}

// sub_664A00. The first four names are compared with CompareStringA, the last two with
// Util_StrCmpNoCase.
void CBattleArenaInfoFlag::RegisterFlag(CGObj* pObj)
{
    DWORD dwKind;
    DWORD dwTeam;
    if (IsCodeName(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_WHITE"))
    {
        dwKind = FLAG_KIND_FLAP;
        dwTeam = 2;
    }
    else if (IsCodeName(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_RED"))
    {
        dwKind = FLAG_KIND_FLAP;
        dwTeam = 0;
    }
    else if (IsCodeName(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_BLUE"))
    {
        dwKind = FLAG_KIND_FLAP;
        dwTeam = 1;
    }
    else if (IsCodeName(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_WHITE"))
    {
        dwKind = FLAG_KIND_POLE;
        dwTeam = 2;
    }
    else if (Util_StrCmpNoCase(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_RED") == 0)
    {
        dwKind = FLAG_KIND_POLE;
        dwTeam = 0;
    }
    else if (Util_StrCmpNoCase(pObj->GetCodeName(), "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_BLUE") == 0)
    {
        dwKind = FLAG_KIND_POLE;
        dwTeam = 1;
    }
    else
    {
        return;
    }
    FLAG_ENTRY entry;
    entry.dwTeam = dwTeam;
    entry.dwCaptureTick = 0;
    entry.dwKind = dwKind;
    entry.dwCaptureJID = 0;
    m_mapFlag.insert(FlagMap::value_type(pObj, entry));
}

// sub_664D60. The direction is from the flag to the player (GetOffsetXZ with the flag's
// region first), normalized; the destination is cast to int per axis. The message goes through
// the player's command source; a refused one is skipped and released.
int CBattleArenaInfoFlag::PullToFlag(CGObj* pPC, CGObj* pFlag, float fRange)
{
    if (pPC->IsInRange(pFlag, fRange + 5.0f))
        return 1;
    Vector3 vPC = pPC->GetPlace().pos;
    Vector3 vFlag = pFlag->GetPlace().pos;
    WORD wPCRegion;
    const WORD* pwPCRegion = pPC->GetRegionID(&wPCRegion);
    WORD wFlagRegion;
    const WORD* pwFlagRegion = pFlag->GetRegionID(&wFlagRegion);
    Vector3 vDir;
    RegionID::GetOffsetXZ(&vDir, &vFlag, &vPC, pwFlagRegion, pwPCRegion);
    vDir.Normalize();
    GOBJ_MOVE_INFO move;
    move.byType = 1;
    move.bySpeedMode = 1;
    WORD wRegion;
    move.wRegionID = *pFlag->GetRegionID(&wRegion);
    Vector3 vBase = pFlag->GetPlace().pos;
    move.x = (int)(vDir.x * fRange + vBase.x);
    move.y = (int)(vBase.y + vDir.y * fRange);
    move.z = (int)(vBase.z + fRange * vDir.z);
    CCmdSource* pSource = AsChar(pPC)->m_pCmdSource;
    CMsg* pMsg = pSource->AllocCmdMsg(0x7021);
    move.Write(pMsg, FALSE);
    if (!AsChar(pPC)->m_pCmdSource->PushCmd(pMsg))
    {
        pMsg->SkipRemaining();
        AsChar(pPC)->m_pCmdSource->ReleaseCmdMsg(pMsg);
    }
    return 0;
}

// sub_6652A0. The flag skill is asserted, not tested.
void CBattleArenaInfoFlag::DeliverFlag(CGObj* pPC)
{
    if (!m_pFlagSkill)
        BSAssertFail();
    AsChar(pPC)->m_SkillBlock.EndBuff(m_pFlagSkill->ID);
    AsChar(pPC)->SetAsyncQueryPending(0);
    std::map<DWORD, DWORD>::iterator itCarrier = m_mapCarrier.find(pPC->GetJID());
    if (itCarrier == m_mapCarrier.end())
    {
        BSAssertFail();
        return;
    }
    m_mapCarrier.erase(itCarrier);
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID(*it);
        if (!pMember)
            continue;
        CGObj* pObj = GObj_Cast(pMember);
        CMsg* pMsg = pObj->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
        BYTE byTeam = GetTeam(pPC->GetJID());
        BYTE byKind = FLAG_NOTIFY_DELIVERED;
        BYTE byFF = 0xFF;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&byTeam, 1);
        *pMsg << GetMemberName(pPC);
        pObj->SendMsgToPeer(pMsg);
    }
}

// sub_6654C0 (byte_AE07FC: "")
const char* CBattleArenaInfoFlag::GetFlagCodeName(DWORD dwTeam, DWORD dwKind)
{
    if (dwKind == FLAG_KIND_FLAP)
    {
        switch (dwTeam)
        {
        case 0:
            return "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_RED";
        case 1:
            return "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_BLUE";
        case 2:
            return "NPC_BATTLE_ARENA_FLAGWAR_FLAP_FLAGPOLE_WHITE";
        }
        return "";
    }
    if (dwKind != FLAG_KIND_POLE)
        return "";
    if (dwTeam == 0)
        return "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_RED";
    if (dwTeam == 1)
        return "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_BLUE";
    if (dwTeam == 2)
        return "NPC_BATTLE_ARENA_FLAGWAR_FLAGPOLE_WHITE";
    return "";
}

// sub_6658F0
BYTE* CBattleArenaInfoFlag::CountFlaps(BYTE* pbyRed, BYTE* pbyBlue)
{
    BYTE byBlue = 0;
    BYTE byRed = 0;
    for (FlagMap::iterator it = m_mapFlag.begin(); it != m_mapFlag.end(); ++it)
    {
        if (it->second.dwKind != FLAG_KIND_FLAP)
            continue;
        if (it->second.dwTeam == 0)
            ++byRed;
        else if (it->second.dwTeam == 1)
            ++byBlue;
    }
    *pbyBlue = byBlue;
    *pbyRed = byRed;
    return pbyBlue;
}

// sub_665990
void CBattleArenaInfoFlag::SendScore()
{
    BYTE byRed;
    BYTE byBlue;
    CountFlaps(&byRed, &byBlue);
    DWORD dwRedScore = m_wRedScore + 1000 * byRed;
    DWORD dwBlueScore = m_wBlueScore + 1000 * byBlue;
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID(*it);
        if (!pMember)
            continue;
        CGObj* pObj = GObj_Cast(pMember);
        CMsg* pMsg = pObj->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
        BYTE byFF = 0xFF;
        BYTE byKind = FLAG_NOTIFY_SCORE;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwRedScore, 4);
        pMsg->WriteBytes(&dwBlueScore, 4);
        pObj->SendMsgToPeer(pMsg);
    }
}

// CBattleArenaInfoFlag::vf03
int CBattleArenaInfoFlag::GetWinner()
{
    BYTE byRed;
    BYTE byBlue;
    CountFlaps(&byRed, &byBlue);
    DWORD dwRed = m_wRedScore + 1000 * byRed;
    DWORD dwBlue = m_wBlueScore + 1000 * byBlue;
    if (dwRed > dwBlue)
        return 0;
    return 2 - (dwRed < dwBlue ? 1 : 0);
}

// sub_665430: the manager is asserted, the spawn gets the old object's place, radius 0 and
// flags 0xFF.
CGObj* CBattleArenaInfoFlag::RespawnFlag(const FLAG_ENTRY* pEntry, CGObj* pOld)
{
    DWORD dwKind = (pEntry->dwKind == FLAG_KIND_FLAP) ? FLAG_KIND_POLE : FLAG_KIND_FLAP;
    GetSingleton_CBattleArenaManager();
    CGObj* pNew = CBattleArenaManager::SpawnArenaMonster(GetFlagCodeName(pEntry->dwTeam, dwKind),
                                                         &pOld->GetPlace(), &m_w2C, 0.0f, 0xFF);
    pOld->SetLifeState(3, 0xFF, 0.0f);
    return pNew;
}

// sub_664600
void CBattleArenaInfoFlag::OnTouchDroppedFlag(CGObj* pPC, CGObj* pFlag)
{
    if (!pPC || !pFlag)
        return;
    if (!pPC->IsPC() || !pFlag->IsNPC())
        return;
    if (m_mapCarrier.find(pPC->GetJID()) != m_mapCarrier.end())
    {
        GetSingleton_CBattleArenaManager();
        CBattleArenaInfo::SendNotify(pPC, FLAG_NOTIFY_HAS_FLAG);
        return;
    }
    GOBJ_PLACE place = pPC->GetPlace();
    if (g_pRegionManager->ResolveMove(1, 1, &pFlag->GetPlace(), &place, NULL, NULL) == 1)
    {
        SendFlagNotify(pPC, FLAG_NOTIFY_BLOCKED);
        return;
    }
    std::list<CGObj*>::iterator it = m_listDropped.begin();
    while (it != m_listDropped.end() && *it != pFlag)
        ++it;
    if (it == m_listDropped.end() || !PullToFlag(pPC, pFlag, 10.0f))
        return;
    GetSingleton_CBattleArenaManager();
    CBattleArenaManager::StopPCActions(AsPC(pPC));
    if (PickUpFlag(pPC->GetJID()))
    {
        m_listDropped.erase(it);
        pFlag->SetLifeState(3, 0xFF, 0.0f);
    }
}

// sub_664F10
void CBattleArenaInfoFlag::BeginCapture(FLAG_ENTRY* pEntry, CGObj* pPC)
{
    SendFlagNotify(pPC, FLAG_NOTIFY_CAPTURE);
    pEntry->dwCaptureTick = GetTickCount() + 5000;
    pEntry->dwCaptureJID = pPC->GetJID();
    AsChar(pPC)->SetAsyncQueryPending(1);
    GetSingleton_CBattleArenaManager();
    CBattleArenaManager::StopPCActions(AsPC(pPC));
}

// sub_664B90
void CBattleArenaInfoFlag::TouchFlap(FLAG_ENTRY* pEntry, CGObj* pPC, CGObj* pFlag)
{
    if (!pPC || !pFlag)
    {
        BSAssertFail();
        return;
    }
    if (!pPC->IsPC() || pEntry->dwKind != FLAG_KIND_FLAP)
        return;
    if (pEntry->dwTeam == GetTeam(pPC->GetJID()))
        return;
    if (pEntry->dwCaptureTick)
        SendFlagNotify(pPC, FLAG_NOTIFY_FLAP_BUSY);
    else if (PullToFlag(pPC, pFlag, 10.0f))
        BeginCapture(pEntry, pPC);
}

// sub_664C70
void CBattleArenaInfoFlag::TouchPole(FLAG_ENTRY* pEntry, CGObj* pPC, CGObj* pFlag)
{
    if (!pPC || !pFlag)
    {
        BSAssertFail();
        return;
    }
    if (!pPC->IsPC())
        return;
    if (pEntry->dwKind != FLAG_KIND_POLE)
    {
        GetSingleton_CBattleArenaManager();
        CBattleArenaInfo::SendNotify(pPC, FLAG_NOTIFY_HAS_FLAG);
        return;
    }
    if (pEntry->dwTeam != GetTeam(pPC->GetJID()))
        return;
    if (pEntry->dwCaptureTick)
        SendFlagNotify(pPC, FLAG_NOTIFY_POLE_BUSY);
    else if (PullToFlag(pPC, pFlag, 10.0f))
        BeginCapture(pEntry, pPC);
}

// CBattleArenaInfoFlag::vf06
void CBattleArenaInfoFlag::Slot06(CGObj* pObj1, CGObj* pObj2)
{
    if (pObj1->GetBodyMode() == 2)
        return;
    const char* pszName = pObj2->GetCodeName();
    int nLen1 = lstrlenA("NPC_BATTLE_ARENA_FLAGWAR_FLAG");
    int nLen2 = lstrlenA(pszName);
    if (CompareStringA(0x400, 0x10001, pszName, nLen2, "NPC_BATTLE_ARENA_FLAGWAR_FLAG", nLen1) ==
        CSTR_EQUAL)
    {
        OnTouchDroppedFlag(pObj1, pObj2);
        return;
    }
    FlagMap::iterator it = m_mapFlag.find(pObj2);
    if (it == m_mapFlag.end())
        return;
    FLAG_ENTRY* pEntry = &it->second;
    if (m_mapCarrier.find(pObj1->GetJID()) == m_mapCarrier.end())
        TouchFlap(pEntry, pObj1, pObj2);
    else
        TouchPole(pEntry, pObj1, pObj2);
}

// sub_665030. The new objects are collected in a vector of their own and registered after the
// walk; an erased entry continues with the node after it.
int CBattleArenaInfoFlag::UpdateCaptures()
{
    std::vector<CGObj*> vecNew;
    FlagMap::iterator it = m_mapFlag.begin();
    while (it != m_mapFlag.end())
    {
        FLAG_ENTRY& entry = it->second;
        if (entry.dwCaptureTick && entry.dwCaptureTick <= GetTickCount())
        {
            CGObjPC* pPC = CGame::FindPCByJID(entry.dwCaptureJID);
            CGObj* pOld = it->first;
            if (pPC)
            {
                GetSingleton_CBattleArenaManager();
                CBattleArenaManager::StopPCActions(pPC);
                if (entry.dwKind == FLAG_KIND_FLAP)
                    PickUpFlag(GObj_Cast(pPC)->GetJID());
                else if (entry.dwKind == FLAG_KIND_POLE)
                    DeliverFlag(GObj_Cast(pPC));
                else
                    BSAssertFail();
                CGObj* pNew = RespawnFlag(&entry, pOld);
                if (pNew)
                {
                    vecNew.push_back(pNew);
                    it = m_mapFlag.erase(it);
                    continue;
                }
                BSAssertFail();
            }
            else
            {
                entry.dwCaptureTick = 0;
                entry.dwCaptureJID = 0;
            }
        }
        ++it;
    }
    for (std::vector<CGObj*>::iterator itNew = vecNew.begin(); itNew != vecNew.end(); ++itNew)
        RegisterFlag(*itNew);
    if (!vecNew.empty())
    {
        DWORD dwTick = GetTickCount();
        if (dwTick - m_dwScoreTick <= 3000)
        {
            m_bScorePending = 1;
        }
        else
        {
            SendScore();
            m_dwScoreTick = dwTick;
        }
    }
    return 0;
}

// sub_665810: only the first capture of the player.
void CBattleArenaInfoFlag::CancelCapture(CGObj* pPC)
{
    if (!pPC)
        return;
    for (FlagMap::iterator it = m_mapFlag.begin(); it != m_mapFlag.end(); ++it)
    {
        if (it->second.dwCaptureJID == pPC->GetJID())
        {
            it->second.dwCaptureJID = 0;
            it->second.dwCaptureTick = 0;
            break;
        }
    }
    AsChar(pPC)->SetAsyncQueryPending(0);
    GetSingleton_CBattleArenaManager();
    CBattleArenaManager::StopPCActions(AsPC(pPC));
}

// CBattleArenaInfoFlag::vf02: only the first entry with a capturing player.
void CBattleArenaInfoFlag::FlushScore()
{
    if (m_bScorePending)
    {
        SendScore();
        m_dwScoreTick = GetTickCount();
        m_bScorePending = 0;
    }
    for (FlagMap::iterator it = m_mapFlag.begin(); it != m_mapFlag.end(); ++it)
    {
        if (!it->second.dwCaptureJID)
            continue;
        CGObjPC* pPC = CGame::FindPCByJID(it->second.dwCaptureJID);
        if (pPC)
        {
            ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
            GetSingleton_CBattleArenaManager();
            CBattleArenaManager::StopPCActions(pPC);
        }
        it->second.dwCaptureJID = 0;
        it->second.dwCaptureTick = 0;
        return;
    }
}

// sub_669A00. The code name string is built only for the lookup; the world manager is
// asserted (GetSingleton_CGameWorldMgr).
CGObj* CBattleArenaManager::SpawnArenaMonster(const char* pszCodeName, GOBJ_PLACE* pPlace,
                                              const WORD* pwWorldID, float fRadius, BYTE byFlags)
{
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszCodeName));
    if (!pRefObj)
        return NULL;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(*pwWorldID);
    if (!pWorld)
    {
        BSAssertFail();
        return NULL;
    }
    const BYTE* pRegion = GameWorld_FindRegion(pWorld->GetWorldMap(), pPlace->wRegionID);
    if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
        return NULL;
    if (!pPlace->dw00)
    {
        g_pRegionManager->ResolveCell(pPlace, NULL);
        if (!pPlace->dw00)
            return NULL;
    }
    float fRandom = (float)((double)rand() / 32767.0);
    double dDegrees = fRandom * 360.0;
    BYTE byKindFlags = ((const RefObjCommon*)pRefObj)->Rarity;
    if (byFlags != 0xFF)
        byKindFlags = byFlags;
    void* pAI = GetSingleton_CGameAI()->FindForRef(
        reinterpret_cast<const RefObjCommon*>(pRefObj), byKindFlags);
    float fAngle = (float)((dDegrees + 0.0) * 0.01745329238474369);
    return (CGObj*)GetSingleton_CGameWorldMgr()->SpawnMonster(
        pPlace, *(const DWORD*)pwWorldID, 0, pRefObj, 0, (INT_PTR)pAI, fAngle, fRadius,
        (BYTE)(byKindFlags & 0x0F), 0, 0, 0.0f, 1);
}

// sub_669EF0
void CBattleArenaManager::StopPCActions(CGObjPC* pPC)
{
    if (pPC)
        pPC->vf426();
}

// sub_6675C0
CBattleArenaInfo* CBattleArenaManager::FindArena(DWORD dwWorld)
{
    stdext::hash_map<DWORD, CBattleArenaInfo*>::iterator it = m_hmArena.find(dwWorld);
    if (it == m_hmArena.end())
        return NULL;
    return it->second;
}

// sub_668DE0 (manager in eax, world in esi)
void CBattleArenaManager::BeginPlay(DWORD dwWorld)
{
    LogPrintf(0x2000000, "Battle Arena Begin Play %d!!", dwWorld);
    CBattleArenaInfo* pArena = FindArena(dwWorld);
    if (pArena)
        pArena->Set58(m_dw114)->SendBeginPlay();
}

// sub_667640
DWORD CBattleArenaManager::GetSlotFlag(BYTE byRow, BYTE byColumn)
{
    return m_ab00[byRow * 3 + byColumn];
}

// sub_667660
DWORD CBattleArenaManager::IsSlotTimeOver(BYTE byRow, BYTE byColumn)
{
    DWORD dwFlag = GetSlotFlag(byRow, byColumn);
    if (!dwFlag)
        return dwFlag;
    return m_adw68[byRow * 3 + byColumn] + 15000 < GetTickCount() ? 1 : 0;
}

// sub_6676A0
DWORD CBattleArenaManager::GetTableValue(BYTE byRow, BYTE byColumn)
{
    return m_abTable[byRow][byColumn];
}

// sub_669940: the tick is taken before the flag is read.
DWORD CBattleArenaManager::GetSlotElapsed(BYTE byRow, BYTE byColumn)
{
    DWORD dwElapsed = GetTickCount() + (DWORD)-15000 - m_adw68[byRow * 3 + byColumn];
    return GetSlotFlag(byRow, byColumn) ? dwElapsed : 0;
}

// sub_669980
int CBattleArenaManager::UpdateArena(DWORD dwWorld)
{
    CBattleArenaInfo* pArena = FindArena(dwWorld);
    if (!pArena)
        return 2;
    if (!IsSlotTimeOver(pArena->GetKind(), pArena->Get32()))
        return 2;
    if (GetTableValue(pArena->GetKind(), pArena->Get32()))
        return 0;
    if (pArena->UpdatePlayTime())
        pArena->Update();
    return 2;
}

// sub_669BD0
void CBattleArenaManager::OnResurrect(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    CBattleArenaInfo* pArena = FindArena(*(DWORD*)pObj->GetWorldID(&pos));
    if (pArena)
        pArena->OnMemberResurrect(pObj);
}

namespace
{

const WORD MSG_BATTLE_ARENA_NOTICE = 0x34D2;

// The 0x34D2 notice {byType, byKind[, wValue]} to every game world (the inlined AllocMsg, the
// game world manager asserted).
void BattleArena_BroadcastNotice(BYTE byType, BYTE byKind, const WORD* pwValue)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_BATTLE_ARENA_NOTICE);
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&byKind, 1);
    if (pwValue)
        pMsg->WriteBytes(pwValue, 2);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

}  // namespace

// sub_667760: the kind is read as a BYTE (a missing byte leaves 0, which asserts).
void CBattleArenaManager::OnMsg34D2(CMsg* pMsg)
{
    BYTE byType = 0;
    *pMsg >> byType;
    switch (byType)
    {
    case 1:
        OnMemberJoined(pMsg);
        break;
    case 2:
    {
        BYTE byKind;
        DWORD dwValue;
        WORD wValue;
        *pMsg >> byKind;
        *pMsg >> dwValue;
        *pMsg >> wValue;
        m_dw108 = dwValue;
        m_w10C = wValue;
        m_w10E = (WORD)byKind;
        m_dw110 = 0;
        OnParticipationStarted(byKind);
        break;
    }
    case 3:
    {
        BYTE byKind;
        *pMsg >> byKind;
        OnParticipationEnded(byKind);
        break;
    }
    case 4:
    {
        BYTE byRow;
        BYTE byColumn;
        *pMsg >> byRow;
        *pMsg >> byColumn;
        OnStartIn10Sec(byRow, byColumn);
        break;
    }
    case 5:
    {
        BYTE byKind;
        *pMsg >> byKind;
        CloseArenas(byKind);
        break;
    }
    case 6:
        CreateArena(pMsg);
        break;
    case 7:
        AddArenaMember(pMsg);
        break;
    case 8:
    {
        DWORD dwWorld;
        *pMsg >> dwWorld;
        *pMsg >> m_dw114;
        BeginPlay(dwWorld);
        break;
    }
    case 9:
    {
        BYTE byKind;
        *pMsg >> byKind;
        FinishArenas(byKind);
        break;
    }
    case 11:
        OnMemberRemoved(pMsg);
        break;
    case 13:
    {
        BYTE byKind;
        *pMsg >> byKind;
        Notify5MinutesLeft(byKind);
        break;
    }
    case 14:
    {
        BYTE byKind;
        *pMsg >> byKind;
        Notify1MinuteLeft(byKind);
        break;
    }
    case 15:
    {
        BYTE byKind;
        *pMsg >> byKind;
        NotifyParticipate(byKind);
        break;
    }
    case 16:
        SetArenaLevel(pMsg);
        break;
    case 18:
    {
        m_dw110 = 1;
        BYTE byValue;
        *pMsg >> byValue;
        break;
    }
    case 0xFF:
    {
        DWORD dwJID;
        BYTE byNotice;
        *pMsg >> dwJID;
        *pMsg >> byNotice;
        if (byNotice)
        {
            std::map<DWORD, DWORD>::iterator it = m_mapRegistered.find(dwJID);
            if (it != m_mapRegistered.end())
                m_mapRegistered.erase(it);
        }
        CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
        CBattleArenaInfo::SendNotify(pPC, byNotice);
        break;
    }
    default:
        BSAssertFail();
        break;
    }
}

// sub_6681D0
void CBattleArenaManager::OnParticipationStarted(BYTE byKind)
{
    m_adw98[byKind][0] = 0;
    m_adw98[byKind][1] = 0;
    m_adw98[byKind][2] = 0;
    m_adwD0[byKind] = 1;
    BattleArena_BroadcastNotice(2, byKind, &m_w10C);
    LogPrintf(0, "BattleArena : Participation Started %d", byKind);
}

// sub_669EB0
void CBattleArenaManager::BeginParticipation(DWORD dwValue, BYTE byKind, WORD wValue)
{
    m_dw108 = dwValue;
    m_w10C = wValue;
    m_w10E = (WORD)byKind;
    m_dw110 = 0;
    OnParticipationStarted(byKind);
}

// sub_6682A0: the packet is allocated before the members change.
void CBattleArenaManager::OnParticipationEnded(BYTE byKind)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_BATTLE_ARENA_NOTICE);
    m_adwD0[byKind] = 0;
    m_w10C = 0;
    m_w10E = 4;
    BYTE byType = 3;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&m_w10C, 2);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
    LogPrintf(0, "BattleArena : Participation Ended %d", byKind);
}

// sub_668350
void CBattleArenaManager::NotifyParticipate(BYTE byKind)
{
    BattleArena_BroadcastNotice(15, byKind, &m_w10C);
    LogPrintf(0, "BattleArena : Let's Participate battle arena %d", byKind);
}

// sub_6683F0
void CBattleArenaManager::Notify5MinutesLeft(BYTE byKind)
{
    BattleArena_BroadcastNotice(13, byKind, &m_w10C);
    LogPrintf(0, "BattleArena : 5 minutes remain, battle arena %d", byKind);
}

// sub_668490
void CBattleArenaManager::Notify1MinuteLeft(BYTE byKind)
{
    BattleArena_BroadcastNotice(14, byKind, &m_w10C);
    LogPrintf(0, "BattleArena : 1 minute remain, battle arena %d", byKind);
}

// sub_668B40: the column goes as the third BYTE (no WORD).
void CBattleArenaManager::OnStartIn10Sec(BYTE byRow, BYTE byColumn)
{
    LogPrintf(0x2000000, "Battle Arena Start in 10 sec %d %d!!", byRow, byColumn);
    int nSlot = byColumn + byRow * 3;
    m_ab00[nSlot] = 1;
    m_adw68[nSlot] = GetTickCount();
    m_byE0 = 0;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_BATTLE_ARENA_NOTICE);
    BYTE byType = 4;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&byRow, 1);
    pMsg->WriteBytes(&byColumn, 1);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

// sub_668BF0: the slot bytes are written in the binary's order; the arenas are deleted through
// their slot 0 (1) before the hash map is emptied (the inlined clear).
void CBattleArenaManager::CloseArenas(BYTE byKind)
{
    m_dw110 = 0;
    m_mapRegistered.clear();
    BYTE* pbySlot = &m_ab00[byKind * 3];
    pbySlot[12] = 0;
    pbySlot[0] = 0;
    m_abTable[byKind][0] = 1;
    pbySlot[13] = 0;
    pbySlot[1] = 0;
    m_abTable[byKind][1] = 1;
    pbySlot[14] = 0;
    pbySlot[2] = 0;
    m_abTable[byKind][2] = 1;
    m_adwD0[byKind] = 0;
    BattleArena_BroadcastNotice(5, byKind, NULL);
    for (stdext::hash_map<DWORD, CBattleArenaInfo*>::iterator it = m_hmArena.begin();
         it != m_hmArena.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_hmArena.clear();
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SHARD_BATTLE_ARENA);
    BYTE byType = 17;
    pMsg->WriteBytes(&byType, 1);
    pMsg->WriteBytes(&byKind, 1);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_669440
BOOL CBattleArenaManager::IsRegistered(DWORD dwJID)
{
    return m_mapRegistered.find(dwJID) != m_mapRegistered.end();
}

// sub_6697F0: the bytes are taken before the message is allocated (IBSNet slot 18 with FALSE).
int CBattleArenaManager::SendRegistration(DWORD dwJID)
{
    std::map<DWORD, DWORD>::iterator it = m_mapRegistered.find(dwJID);
    if (it == m_mapRegistered.end())
        return 0;
    DWORD dwValue = it->second;
    BYTE byLow = (BYTE)dwValue;
    BYTE byHigh = (BYTE)(dwValue >> 16);
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SHARD_BATTLE_ARENA);
    BYTE byTwo = 2;
    pMsg->WriteBytes(&byTwo, 1);
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteBytes(&byHigh, 1);
    pMsg->WriteBytes(&byLow, 1);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_6698D0: an unknown world reads through NULL (the callers pass the world of a running
// arena).
BYTE CBattleArenaManager::NotifyPlayStarted(DWORD dwWorld)
{
    CBattleArenaInfo* pArena = FindArena(dwWorld);
    if (pArena->IsPlayStarted())
        return 1;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SHARD_BATTLE_ARENA);
    BYTE byKind = 8;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwWorld, 4);
    CMainProcess::SendToShardManager(pMsg);
    return (BYTE)(DWORD_PTR)pArena->SetPlayStarted();
}

// sub_669DD0
WORD CBattleArenaManager::GetNPCFlags(CGObjChar* pPC, CGObjChar* pNPC)
{
    if (!pNPC || !pPC || !GObj_Cast(pNPC)->IsNPCNPC() || !GObj_Cast(pPC)->IsPC())
        return 0;
    if (!GetSingleton_CMainProcess()->m_ShardInfo.IsBattleArenaEnabled())
        return 0;
    if (!strstr(GObj_Cast(pNPC)->GetCodeName(), "NPC_BATTLE_ARENA_MANAGER"))
        return 0;
    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    if (m_mapRegistered.find(dwJID) != m_mapRegistered.end())
        return 0x8000;
    return (WORD)(m_w10E | m_w10C);
}

// sub_667620
void CBattleArenaManager::ResetSlot(BYTE byRow, BYTE byColumn)
{
    int nIndex = byRow * 3 + byColumn;
    m_ab00[nIndex] = 0;
    m_adw68[nIndex] = (DWORD)-1;
}

// sub_669270
void CBattleArenaInfo::SendNotify(CGObj* pPC, BYTE byValue)
{
    if (!pPC)
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(0x34D2);
    BYTE byFlag = 0xFF;
    pMsg->WriteBytes(&byFlag, 1);
    pMsg->WriteBytes(&byValue, 1);
    pPC->SendMsgToPeer(pMsg);
}

// sub_6692D0
void CBattleArenaInfo::SendNotify2(CGObj* pPC, BYTE byValue1, BYTE byValue2)
{
    if (!pPC)
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(0x34D2);
    BYTE abHead[2] = { 0xFF, 0 };
    pMsg->WriteBytes(&abHead[0], 1);
    pMsg->WriteBytes(&abHead[1], 1);
    pMsg->WriteBytes(&byValue1, 1);
    pMsg->WriteBytes(&byValue2, 1);
    pPC->SendMsgToPeer(pMsg);
}

// sub_669070
void CBattleArenaInfo::GiveReward(CGObj* pPC, BYTE byResult, CMsg* pMsg)
{
    DWORD dwReward = 0;
    CReferenceData* pRef = GetSingleton_CGameReferenceData();
    const BYTE* pLevelData = pRef->GetLevelData(pPC->GetLevel());
    if (pLevelData)
    {
        // x87: the float rate times the unsigned GUST_Mob_Exp, stored with truncation as a
        // 64-bit integer whose low DWORD is the reward.
        float fRate = GetRate(byResult);
        // GUST_Mob_Exp
        double dExp = (double)(DWORD)((const RefLevelData*)pLevelData)->GUST_Mob_Exp;
        dwReward = (DWORD)(__int64)(fRate * dExp);
    }

    BYTE byCoins;
    if (byResult)
    {
        if (!m_byKind || m_byKind == 1)
            byCoins = 1;
        else
            byCoins = 2;
    }
    else if (!m_byKind || m_byKind == 1)
        byCoins = 5;
    else
        byCoins = 7;
    pMsg->WriteBytes(&byCoins, 1);
    pMsg->WriteBytes(&dwReward, 4);

    BYTE byLogged = byCoins;
    DWORD dwResult = 0;
    pPC->AddItem_EXT(0, "ITEM_ETC_ARENA_COIN", byCoins, &dwResult, 1, 0, 0, 0, 0, 1, 0, 0);
    if ((WORD)dwResult == 0x1807)
    {
        CBattleArenaInfo::SendNotify(pPC, 0xF2);
        byLogged = 0;
    }
    pPC->OffsetExpPoint(0, 0, 0, (int)dwReward, 0, 0);

    char szDesc[0x200];
    StringCchPrintfA(szDesc, 0x200, "%d %d", byResult, byLogged);
    GetSingleton_CLogBuilder()->LogChar(szDesc, (CGObjPC*)pPC, 0xEF, 5, dwReward);
}

// sub_667B40
void CBattleArenaManager::OnMsgB4D0(CMsg* pMsg)
{
    BYTE byType = 0;
    *pMsg >> byType;
    if (byType == 1)
    {
        DWORD dwJID;
        BYTE byResult;
        *pMsg >> dwJID;
        *pMsg >> byResult;
        CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
        BYTE byValue = 0;
        BYTE byValue2 = 0;
        if (!byResult)
        {
            *pMsg >> byValue;
            *pMsg >> byValue2;
            std::map<DWORD, DWORD>::iterator it = m_mapRegistered.find(dwJID);
            if (it != m_mapRegistered.end())
                BSAssertFail();
            m_mapRegistered.insert(std::map<DWORD, DWORD>::value_type(
                dwJID, byValue2 | ((DWORD)byValue << 16)));
        }
        if (!pPC)
            return;
        if (byResult)
        {
            CBattleArenaInfo::SendNotify(GObj_Cast(pPC), byResult);
            return;
        }
        CBattleArenaInfo::SendNotify2(GObj_Cast(pPC), byType, byValue);
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0xEF, 1,
                                            byValue2 | ((DWORD)byValue << 16));
    }
    else if (byType == 2)
    {
        DWORD dwJID;
        BYTE byResult;
        *pMsg >> dwJID;
        *pMsg >> byResult;
        CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
        BYTE byValue = 0;
        BYTE byValue2 = 0;
        if (!byResult)
        {
            *pMsg >> byValue;
            *pMsg >> byValue2;
            std::map<DWORD, DWORD>::iterator it = m_mapRegistered.find(dwJID);
            if (it == m_mapRegistered.end())
                BSAssertFail();
            else
                m_mapRegistered.erase(it);
        }
        if (!pPC)
            return;
        if (byResult)
        {
            CBattleArenaInfo::SendNotify(GObj_Cast(pPC), byResult);
            return;
        }
        CBattleArenaInfo::SendNotify2(GObj_Cast(pPC), byType, byValue);
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0xEF, 2,
                                            byValue2 | ((DWORD)byValue << 16));
    }
}

// sub_668E20
void CBattleArenaManager::FinishArenas(BYTE byKind)
{
    for (int i = 0; i < 3; ++i)
    {
        m_ab00[(byKind + 4) * 3 + i] = 0;
        m_abTable[byKind][i] = 1;
    }
    m_dw114 = 0;

    for (stdext::hash_map<DWORD, CBattleArenaInfo*>::iterator it = m_hmArena.begin();
         it != m_hmArena.end(); ++it)
    {
        CBattleArenaInfo* pArena = it->second;
        if (!pArena)
            continue;
        pArena->FlushScore();
        BYTE byWinner = (BYTE)pArena->GetWinner();
        std::map<DWORD, BYTE>& mapTeam = pArena->m_mapTeamByJID;
        for (std::map<DWORD, BYTE>::iterator itJID = mapTeam.begin(); itJID != mapTeam.end();
             ++itJID)
        {
            CGObjPC* pPC = CGame::FindPCByJID(itJID->first);
            if (!pPC)
                continue;
            GOBJ_POSITION pos;
            DWORD dwWorldLayer = pArena->GetWorldLayer();
            if (*(DWORD*)GObj_Cast(pPC)->GetWorldID(&pos) != dwWorldLayer)
                continue;

            CMsg* pMsg = GObj_Cast(pPC)->AllocMsgForPeer(MSG_BATTLE_ARENA_NOTIFY);
            BYTE byValue = 9;
            pMsg->WriteBytes(&byValue, 1);
            pMsg->WriteBytes(&byKind, 1);
            GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0xEF, 4, byKind);
            BYTE byTeam = pArena->GetTeam(GObj_Cast(pPC)->GetJID());
            if (byWinner == byTeam)
            {
                byValue = 1;
                pMsg->WriteBytes(&byValue, 1);
                pArena->GiveReward(GObj_Cast(pPC), 0, pMsg);
            }
            else if (byWinner == 0 || byWinner == 1)
            {
                byValue = 2;
                pMsg->WriteBytes(&byValue, 1);
                pArena->GiveReward(GObj_Cast(pPC), 1, pMsg);
            }
            else
            {
                byValue = 3;
                pMsg->WriteBytes(&byValue, 1);
                pArena->GiveReward(GObj_Cast(pPC), 2, pMsg);
            }
            GObj_Cast(pPC)->SendMsgToPeer(pMsg);
        }
    }
}

// sub_668080. g_pMap is only asserted (GetSingleton_CMap); the job state is asked again for
// every comparison of the kind 3.
BYTE CBattleArenaManager::CanJoin(DWORD dwJID, BYTE byKind)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return 9;
    CGObj* pObj = GObj_Cast(pPC);
    if (!pObj->IsPC())
        return 9;
    if (pObj->GetLifeState() != 1)
        return 9;
    if (pPC->IsInFreeBattleTeam())
        return 9;
    BYTE byState = pObj->m_pLifeState[6];
    if (byState == 7 || byState == 4 || byState == 6 || byState == 2
        || pPC->GetGuildByte44())
    {
        return 9;
    }
    GetSingleton_CMap();
    WORD wRegionID;
    wRegionID = *pObj->GetRegionID(&wRegionID);
    GOBJ_POSITION pos;
    CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)pObj->GetWorldID(&pos), wRegionID);
    if (!pRegion)
    {
        BSAssertFail();
        return 9;
    }
    if (((const RefRegionRow*)pRegion->m_pRef)->IsBattleField == 1)
        return 9;
    BYTE byJobState = pObj->GetJobState();
    if (byKind == 3)
    {
        if (byJobState != 1 && pObj->GetJobState() != 3 && pObj->GetJobState() != 2)
            return 13;
    }
    else if (byJobState != 4)
    {
        return 13;
    }
    if (pPC->m_COSManager.GetRide() || pPC->m_COSManager.GetCart())
        return 9;
    return pObj->QB_IsBlocked(0x40000) != 1 ? 0 : 9;
}

// sub_667E60. The JIDs are read while 4 bytes are left; the second byte of the request is sent
// back as it is.
void CBattleArenaManager::OnJoinCheckReq(CMsg* pMsg)
{
    BYTE byKind;
    BYTE byValue;
    *pMsg >> byKind;
    *pMsg >> byValue;
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0xB4D1);
    pOut->WriteBytes(&byKind, 1);
    pOut->WriteBytes(&byValue, 1);
    while (pMsg->GetUnreadSize() >= 4)
    {
        DWORD dwJID;
        *pMsg >> dwJID;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        BYTE byResult;
        if (pPC)
        {
            byResult = CanJoin(dwJID, byKind);
            pOut->WriteBytes(&dwJID, 4);
            pOut->WriteBytes(&byResult, 1);
            byResult = GObj_Cast(pPC)->GetMaxLevel();
        }
        else
        {
            BYTE byOffline = 3;
            byResult = 0;
            pOut->WriteBytes(&dwJID, 4);
            pOut->WriteBytes(&byOffline, 1);
        }
        pOut->WriteBytes(&byResult, 1);
    }
    CMainProcess::SendToShardManager(pOut);
}

// sub_6685E0. The table entry is [kind][type] (sub_667620 resets the same slot).
void CBattleArenaManager::CreateArena(CMsg* pMsg)
{
    WORD w2E;
    WORD w2C;
    BYTE byKind;
    BYTE byType;
    *pMsg >> w2E;
    *pMsg >> w2C;
    *pMsg >> byKind;
    *pMsg >> byType;
    CBattleArenaInfo* pArena;
    switch (byType)
    {
    case 0:
        pArena = new CBattleArenaInfoOccupy;
        break;
    case 1:
        pArena = new CBattleArenaInfoPoint;
        break;
    case 2:
        pArena = new CBattleArenaInfoFlag;
        break;
    default:
        BSAssertFail();
        return;
    }
    pArena->SetWorld(w2C, w2E);
    pArena->SetKind(byKind, byType);
    m_abTable[byKind][byType] = 0;
    ResetSlot(byKind, byType);
    m_hmArena.insert(stdext::hash_map<DWORD, CBattleArenaInfo*>::value_type(
        pArena->GetWorldLayer(), pArena));
}

// sub_6687B0
void CBattleArenaManager::AddArenaMember(CMsg* pMsg)
{
    WORD awWorldLayer[2] = { 1, 1 };
    DWORD dwJID;
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> dwJID;
    CBattleArenaInfo* pArena = FindArena(MAKELONG(awWorldLayer[0], awWorldLayer[1]));
    if (pArena)
        pArena->AddMember(dwJID);
}

// sub_668A70
void CBattleArenaManager::SetArenaLevel(CMsg* pMsg)
{
    BYTE byLevel = 0;
    WORD awWorldLayer[2] = { 1, 1 };
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> byLevel;
    LogPrintf(0, "BattleArena : Level Info %d, LV %d", awWorldLayer[0], byLevel);
    CBattleArenaInfo* pArena = FindArena(MAKELONG(awWorldLayer[0], awWorldLayer[1]));
    if (pArena)
        pArena->SetTeamAndInitialize(byLevel);
    else
        BSAssertFail();
}

// sub_669C80
BOOL CBattleArenaManager::AreEnemies(CGObjChar* pOwner, CGObjChar* pCaster)
{
    GOBJ_POSITION posCaster;
    GOBJ_POSITION posOwner;
    if (*(DWORD*)GObj_Cast(pCaster)->GetWorldID(&posCaster)
        != *(DWORD*)GObj_Cast(pOwner)->GetWorldID(&posOwner))
        return 0;
    CBattleArenaInfo* pArena = FindArena(*(DWORD*)GObj_Cast(pCaster)->GetWorldID(&posCaster));
    if (!pArena || (GObj_Cast(pCaster)->IsMonster() && GObj_Cast(pOwner)->IsMonster()))
        return 0;
    if (GObj_Cast(pCaster)->IsMonster() || GObj_Cast(pOwner)->IsMonster())
        return 1;
    DWORD dwCasterJID = ArenaJID(pCaster);
    DWORD dwOwnerJID = ArenaJID(pOwner);
    if (!dwCasterJID || !dwOwnerJID)
        return 0;
    BYTE byOwnerTeam = pArena->GetTeam(dwOwnerJID);
    return pArena->GetTeam(dwCasterJID) != byOwnerTeam;
}

// sub_669F00
BOOL CBattleArenaManager::WriteToStream(CGObjPC* pPC, CByteStream* pStream)
{
    if (!pPC)
        return 0;
    GOBJ_POSITION pos;
    GObj_Cast(pPC)->GetWorldID(&pos);
    CBattleArenaInfo* pArena = FindArena(*(DWORD*)&pos);
    if (!pArena)
        return 0;
    pStream->Write<BYTE>(pArena->GetTeam(GObj_Cast(pPC)->GetJID()));
    return 1;
}

// sub_669F70
BOOL BattleArena_HasGameWorld(DWORD dwWorldID)
{
    return GetSingleton_CGameWorldMgr()->HasWorld48((WORD)dwWorldID) != 0;
}

// ---------------------------------------------------------------------------------------------
// CAlchemyMagicOptionOP (chunk 62)

// The pool's dynamic initializer (sub_66B280; the AUTO pass took it for an STL instance).
CChunkAllocatorST<CAlchemyMagicOptionOP> CAlchemyMagicOptionOP::s_Pool(NULL, 0, 500,
                                                                       "CAlchemyMagicOptionOP");

// sub_66B110 (__cdecl): a block of the pool, marked in use.
IBindingOptionOP* BindingOptionOP_New1()
{
    CAlchemyMagicOptionOP* pOP = CAlchemyMagicOptionOP::s_Pool.Alloc();
    pOP->m_bInUse = 1;
    return pOP;
}

// CAlchemyMagicOptionOP::vf09: as CSetMagicOptionOP::Delete.
void CAlchemyMagicOptionOP::Delete()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "CAlchemyMagicOptionOP");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    Reset();
    s_Pool.Free(this);
}

// CAlchemyMagicOptionOP::vf03 (__thiscall, the owner is not read)
WORD CAlchemyMagicOptionOP::Apply(CGObjPC* /*pOwner*/, CGItem* pItem)
{
    BYTE byCount = pItem->GetRecord()->GetMagParamNumChecked();
    for (int i = 0; i < (int)byCount; ++i)
    {
        WORD wHigh = 0;
        DWORD dwValue = 0;
        DWORD dwMLevel = 0;
        mfunc_desc* pDesc = pItem->GetMagParamDesc(i, &wHigh, &dwValue, &dwMLevel);
        if (pDesc)
            ((CGItemEquip*)pItem)->ApplyMagicOptParam(pDesc->m_dwCode, (int)dwValue, dwMLevel,
                                                      NULL);
        else
            BSAssertFail();
    }
    return 1;
}

// sub_66E1E0 (the code of CSocketOptionOP::AddBindingOption, folded)
BYTE CAlchemyMagicOptionOP::AddBindingOption(DWORD /*dwArg1*/, DWORD /*dwArg2*/)
{
    LogPrintf(0x2000001, "## Illegal ## CSocketOptionOP::AddBindingOption Entered!");
    BSAssertFail();
    return 0;
}

// sub_66B220 (CSocketOptionOP::RemoveBindingOption is folded into this code)
BYTE CAlchemyMagicOptionOP::RemoveBindingOption(DWORD /*dwArg1*/, DWORD /*dwArg2*/,
                                                DWORD /*dwArg3*/)
{
    LogPrintf(0x2000001, "## Illegal ## CSocketOptionOP::RemoveBindingOption Entered!");
    BSAssertFail();
    return 0;
}

// CAlchemyMagicOptionOP::vf06
void CAlchemyMagicOptionOP::PutOnTheBindingItem(CGObjPC* /*pOwner*/, CGItem* /*pItem*/)
{
    LogPrintf(0x2000001, "## Illegal ##  CAlchemyMagicOptionOP::PutonTheBindingItem Entered!");
    BSAssertFail();
}

// CAlchemyMagicOptionOP::vf07
void CAlchemyMagicOptionOP::PutoutTheBindingItem(CGObjPC* /*pOwner*/, CGItem* /*pItem*/)
{
    LogPrintf(0x2000001, "## Illegal ##  CAlchemyMagicOptionOP::PutoutTheBindingItem Entered!");
    BSAssertFail();
}

// sub_66C050 (slot 2 of the three operators): slot 9.
void IBindingOptionOP::Release()
{
    Delete();
}

// sub_66BED0 (__cdecl): a block of the CSetMagicOptionOP pool, marked in use.
IBindingOptionOP* BindingOptionOP_New2()
{
    CSetMagicOptionOP* pOP = CSetMagicOptionOP::s_Pool.Alloc();
    pOP->m_bInUse = 1;
    return pOP;
}

// ---------------------------------------------------------------------------------------------
// CSetMagicOptionOP (chunk 52)

CChunkAllocatorST<CSetMagicOptionOP> CSetMagicOptionOP::s_Pool(NULL, 0, 500, "CSetMagicOptionOP");

namespace
{

// The game server's reference data is laid out as CReferenceData (asserted like
// GetSingleton_CGameReferenceData).
inline CReferenceData* SetMagicOption_GetRefData()
{
    return GetSingleton_CGameReferenceData();
}

// The SetID of the reference object of an item (RefObjItem +0x1AC).
inline DWORD SetMagicOption_GetSetID(CGItem* pItem)
{
    return (DWORD)static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)->SetID;
}

}  // namespace

// CSetMagicOptionOP::vf09: a block that is not taken is logged and asserted; else slot 1 runs
// after the flag is cleared and the block goes back to the pool.
void CSetMagicOptionOP::Delete()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "CSetMagicOptionOP");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    Reset();
    s_Pool.Free(this);
}

// sub_66C3D0
DWORD CSetMagicOptionOP::GetSetMaskBit(BYTE byCount)
{
    if (byCount < 2)
        return 0;
    DWORD dwBit = 1;
    if (byCount > 2)
    {
        int nCount = (BYTE)(byCount - 2);
        do
        {
            dwBit *= 2;
            --nCount;
        }
        while (nCount);
    }
    return dwBit;
}

// CSetMagicOptionOP::vf00: the inventory of the owner (its address tested against NULL) gives
// its 13 equipment slots to slot 6. eax is not used by the callers.
void CSetMagicOptionOP::Init(CGObjPC* pOwner)
{
    CGStorage* pInventory = &pOwner->m_Inventory;
    if (!pInventory)
    {
        LogPrintf(0x2000001, "## %s %d ## Invalid data is used!", "CSetMagicOptionOP::Init", 278);
        return;
    }
    for (int i = 0; i < 13; ++i)
    {
        CGItem* pItem = pInventory->GetItem(i);
        if (pItem && GObj_Cast(pItem)->IsEquip())
            PutOnTheBindingItem(pOwner, pItem);
    }
}

// CSetMagicOptionOP::vf04
BYTE CSetMagicOptionOP::AddBindingOption(DWORD /*dwArg1*/, DWORD /*dwArg2*/)
{
    LogPrintf(0x2000001, "## Illegal ## CSetMagicOptionOP::AddBindingOption Entered!");
    BSAssertFail();
    return 0;
}

// CSetMagicOptionOP::vf05
BYTE CSetMagicOptionOP::RemoveBindingOption(DWORD /*dwArg1*/, DWORD /*dwArg2*/, DWORD /*dwArg3*/)
{
    LogPrintf(0x2000001, "## Illegal ## CSetMagicOptionOP::RemoveBindingOption Entered!");
    BSAssertFail();
    return 0;
}

// CSetMagicOptionOP::vf07: an item of a set that is not counted is logged.
void CSetMagicOptionOP::PutoutTheBindingItem(CGObjPC* /*pOwner*/, CGItem* pItem)
{
    if (!pItem->IsSetItem())
        return;
    DWORD dwSetID = SetMagicOption_GetSetID(pItem);
    SetStatusMap::iterator it = m_mapStatus.find(dwSetID);
    if (it == m_mapStatus.end())
    {
        LogPrintf(0x2000001, "## %s %d ## Invalid data is used! [SetID:%d]",
                  "CSetMagicOptionOP::PutoutTheBindingItem", 373, dwSetID);
        return;
    }
    --it->second.m_byCount;
    it->second.m_bDirty = 1;
    if (!it->second.m_byCount)
        m_mapStatus.erase(it);
}

// CSetMagicOptionOP::vf06: a new set starts with the count 1.
void CSetMagicOptionOP::PutOnTheBindingItem(CGObjPC* /*pOwner*/, CGItem* pItem)
{
    if (!pItem->IsSetItem())
        return;
    DWORD dwSetID = SetMagicOption_GetSetID(pItem);
    SetStatusMap::iterator it = m_mapStatus.find(dwSetID);
    if (it == m_mapStatus.end())
    {
        m_mapStatus.insert(std::make_pair(dwSetID, CSetOptionStatus()));
        return;
    }
    ++it->second.m_byCount;
    it->second.m_bDirty = 1;
}

// CSetMagicOptionOP::vf01
void CSetMagicOptionOP::Reset()
{
    m_mapStatus.clear();
}

// sub_66C360
WORD CSetMagicOptionOP::GetSetMagicOptGroup(DWORD dwSetID, BYTE byCount, DWORD* pdwGroup)
{
    DWORD dwMask = GetSetMaskBit(byCount);
    if (dwMask)
    {
        RefSetItemGroup* pGroup =
            MapFindValue(SetMagicOption_GetRefData()->m_mapSetItemGroup, dwSetID);
        if (!pGroup)
        {
            LogPrintf(0x2000001, "This SetID[%d] is not registered in _RefSetItemGroup table!!",
                      dwSetID);
            BSAssertFail();
            return 2;
        }
        *pdwGroup = pGroup->GetMagicOptGroup(dwMask);
    }
    return 1;
}

// sub_66C6F0: the SetID is the key of the entries (the set item option level gets the value 0;
// sub_4AB370 only reads al).
void CSetMagicOptionOP::RemoveSetOptions(CGObjPC* pOwner, DWORD_PTR dwSetID)
{
    pOwner->ApplySetItemOptLevel2ThisGroup(0, (void*)dwSetID);
    pOwner->m_Param.RemoveFromAllAndNotify(dwSetID);
    pOwner->m_SkillBlock.RemoveItemResists((CGItem*)dwSetID);
}

// CSetMagicOptionOP::vf03: every changed set gets the group of its count; a new group takes the
// options of the old one off and puts its magic options (type 2 rows) on through the item, with
// the SetID as the source. The group variable is set once before the loop: a set whose count
// gives no mask bit keeps the group of the set before it.
WORD CSetMagicOptionOP::Apply(CGObjPC* pOwner, CGItem* pItem)
{
    DWORD dwGroup = 0;
    for (SetStatusMap::iterator it = m_mapStatus.begin(); it != m_mapStatus.end(); ++it)
    {
        CSetOptionStatus& status = it->second;
        if (!status.m_bDirty)
            continue;
        // BUG(GS-2230): below two items dwGroup is not written and keeps the group of the set
        // before it.
        if (GetSetMagicOptGroup(it->first, status.m_byCount, &dwGroup) != 1)
            continue;
        BOOL bChanged = dwGroup != status.m_dwMagicOptGroup;
        if (bChanged == 1)
            status.m_dwMagicOptGroup = dwGroup;
        status.m_bDirty = 0;
        if (!bChanged)
            continue;
        RemoveSetOptions(pOwner, it->first);
        if (!dwGroup)
            continue;
        CReferenceData::RefMagicOptGroupVector vecRow;
        if (!SetMagicOption_GetRefData()->GetMagicOptGroup(dwGroup, vecRow))
        {
            LogPrintf(0x2000000, "Invalid Set ID is used!! [SetID:%d] [MagicOptGroupID:%d]",
                      it->first, dwGroup);
            BSAssertFail();
            continue;
        }
        for (size_t i = 0; i < vecRow.size(); ++i)
        {
            RefMagicOptGroup* pRow = vecRow.at(i);
            if (pRow->Type != 2)
                continue;
            std::map<WORD, RefMagicOptLevel*>& mapLevel =
                SetMagicOption_GetRefData()->m_MagicOpt.m_mapMagicOptLevel;
            std::map<WORD, RefMagicOptLevel*>::iterator itLevel =
                mapLevel.find((WORD)pRow->MagicOptID);  // ShardMap_LowerBound 0x60B010 is a find
            if (itLevel == mapLevel.end() || !itLevel->second->pDesc)
            {
                LogPrintf(0x2000001, "Magic option ID = %d is not exist!!", pRow->MagicOptID);
                BSAssertFail();
                return 0x1811;
            }
            ((CGItemEquip*)pItem)->ApplyMagicOptParam(itLevel->second->pDesc->m_dwCode,
                                                      (int)pRow->CustomValue, pRow->MLevel,
                                                      (void*)(DWORD_PTR)it->first);
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CBattleArenaManager (chunk 75)

// sub_6676C0
BOOL CBattleArenaManager::IsArenaSlotTimeOver(const DWORD* pdwWorld)
{
    CBattleArenaInfo* pArena = FindArena(*pdwWorld);
    if (!pArena)
        return FALSE;
    return IsSlotTimeOver(pArena->GetKind(), pArena->Get32()) != 0;
}

// sub_668530
int CBattleArenaManager::MovePlayerToGate(const DWORD* pdwWorld, DWORD dwJID, BYTE byTeam)
{
    CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
    if (!pPC)
        return 2;
    CBattleArenaInfo* pArena = FindArena(*pdwWorld);
    if (!pArena)
        return 1;
    WORD wRegionID;
    Vector3 vPos;
    if (!pArena->GetGatePosition(byTeam, &wRegionID, &vPos))
        return 1;
    return GObj_Cast(pPC)->MoveTo((DWORD*)pdwWorld, wRegionID, vPos.x, vPos.y, vPos.z, 2) == 0;
}

// sub_6688F0
void CBattleArenaManager::OnMemberJoined(CMsg* pMsg)
{
    DWORD dwJID = 0;
    BYTE byTeam = 0;
    WORD awWorldLayer[2] = { 1, 1 };
    *pMsg >> dwJID;
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> byTeam;
    DWORD dwWorld = MAKELONG(awWorldLayer[0], awWorldLayer[1]);
    int nResult = MovePlayerToGate(&dwWorld, dwJID, byTeam);
    if (nResult == 1)
    {
        CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
        CBattleArenaInfo::SendNotify(pPC, 8);
        return;
    }
    if (nResult != 0 && nResult != 2)
    {
        BSAssertFail();
        return;
    }
    CBattleArenaInfo* pArena = FindArena(dwWorld);
    if (!pArena)
    {
        BSAssertFail();
        return;
    }
    pArena->AddTeamMember(dwJID, byTeam);
    CGObjPC* pPC = MapFindValue(GetSingleton_CGame()->m_mapPCByJID, dwJID);
    if (pPC)
    {
        GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0xEF, 3,
                                            byTeam | ((DWORD)awWorldLayer[0] << 16));
    }
}

// sub_668850
void CBattleArenaManager::OnMemberRemoved(CMsg* pMsg)
{
    WORD awWorldLayer[2] = { 1, 1 };
    DWORD dwJID;
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> dwJID;
    CBattleArenaInfo* pArena = FindArena(MAKELONG(awWorldLayer[0], awWorldLayer[1]));
    if (pArena)
        pArena->RemoveMember(dwJID);
}

// sub_669C20
void CBattleArenaManager::OnMemberEvent(CGObj* pObj, BYTE byEvent)
{
    if (!pObj || !pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    CBattleArenaInfo* pArena = FindArena(*(DWORD*)pObj->GetWorldID(&pos));
    if (!pArena)
        return;
    pArena->OnMemberEvent(pObj, byEvent);
    pArena->EraseRespawnTick(pObj);
}

// ---------------------------------------------------------------------------------------------
// Chunk 110: the manager object, the arena state check of the attack checks and the
// registration request of a player

// 0xD6A9FC
CBattleArenaManager* g_pBattleArenaManager = NULL;

// 0xD15ED8 (dynamic initializer sub_6673E0, atexit destructor sub_667520).
CBattleArenaManager g_BattleArenaManager;

// sub_6673E0: the binary sets g_pBattleArenaManager before it builds the members (nothing runs
// in between).
CBattleArenaManager::CBattleArenaManager()
{
    if (g_pBattleArenaManager)
        BSAssertFail();
    g_pBattleArenaManager = this;
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 3; ++j)
        {
            m_ab00[i * 3 + j] = 0;
            m_ab00[0x0C + i * 3 + j] = 0;
            m_abTable[i][j] = 0;
            m_adwD0[i] = 0;
        }
    }
    m_w10C = 0;
    m_w10E = 4;
    m_dw114 = 0;
}

// sub_667520: the binary clears g_pBattleArenaManager after the members are destroyed, the
// body here before.
CBattleArenaManager::~CBattleArenaManager()
{
    g_pBattleArenaManager = NULL;
}

// sub_667700
BOOL CBattleArenaManager::IsArenaInPlay(const DWORD* pdwWorld)
{
    CBattleArenaInfo* pArena = FindArena(*pdwWorld);
    if (!pArena)
        return FALSE;
    if (!IsSlotTimeOver(pArena->GetKind(), pArena->Get32()))
        return FALSE;
    return GetTableValue(pArena->GetKind(), pArena->Get32()) != 1;
}

// sub_669350. The two BYTEs are read with the direction flag of the packet.
void CBattleArenaManager::OnPlayerRequest(DWORD dwJID, BYTE byRequest, CMsg* pMsg)
{
    if (byRequest == 1)
    {
        if (IsRegistered(dwJID))
        {
            CBattleArenaInfo::SendNotify(CGame::FindPCByJID(dwJID), 2);
            pMsg->SkipRemaining();
            return;
        }
        BYTE byKind;
        BYTE byValue;
        *pMsg >> byKind;
        *pMsg >> byValue;
        RequestRegistration(pMsg, dwJID, byKind, byValue);
    }
    else if (byRequest == 2 && !SendRegistration(dwJID))
    {
        CBattleArenaInfo::SendNotify(CGame::FindPCByJID(dwJID), 1);
    }
}

// sub_669480. The game is asserted before the player lookup (CGame::FindPCByJID).
int CBattleArenaManager::RequestRegistration(CMsg* pMsg, DWORD dwJID, BYTE byKind,
                                             BYTE byValue)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        pMsg->SkipRemaining();
        return 0;
    }
    BYTE byMaxLevel = pPC->GetMaxLevel();
    if (byMaxLevel < 20)
    {
        CBattleArenaInfo::SendNotify(pPC, 5);
        pMsg->SkipRemaining();
        return 0;
    }
    // BUG(GS-3395): byKind comes from the client and is not checked against the 4 entries.
    if (!((const DWORD*)((const BYTE*)this + FIELD_OFFSET(CBattleArenaManager, m_adwD0)))[byKind])
    {
        CBattleArenaInfo::SendNotify(pPC, 4);
        pMsg->SkipRemaining();
        return 0;
    }
    if (byKind == 1)
    {
        if (!pPC->IsPartyMaster())
        {
            CBattleArenaInfo::SendNotify(pPC, 11);
            pMsg->SkipRemaining();
            return 0;
        }
    }
    else if (byKind == 2 && !pPC->IsGuildMaster())
    {
        CBattleArenaInfo::SendNotify(pPC, 12);
        pMsg->SkipRemaining();
        return 0;
    }
    BYTE byError = CanJoin(dwJID, byKind);
    if (byError)
    {
        CBattleArenaInfo::SendNotify(pPC, byError);
        pMsg->SkipRemaining();
        return 0;
    }
    CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
    pReq->SetOpcode(0x74D0);
    BYTE byOne = 1;
    switch (byKind)
    {
    case 0:
        pReq->WriteBytes(&byOne, 1);
        pReq->WriteBytes(&dwJID, 4);
        pReq->WriteBytes(&byKind, 1);
        pReq->WriteBytes(&byValue, 1);
        pReq->WriteBytes(&byMaxLevel, 1);
        break;
    case 1:
    {
        DWORD dwPartyID = pPC->GetPartyID();
        pReq->WriteBytes(&byOne, 1);
        pReq->WriteBytes(&dwJID, 4);
        pReq->WriteBytes(&byKind, 1);
        pReq->WriteBytes(&byValue, 1);
        pReq->WriteBytes(&dwPartyID, 4);
        break;
    }
    case 2:
    {
        if (pMsg->GetUnreadSize() < 4)
        {
            pMsg->SkipRemaining();
            CBattleArenaInfo::SendNotify(pPC, 1);
            g_pBSNet->ReleaseMsg(pReq);
            return 0;
        }
        DWORD dwGuildID = pPC->GetGuildID();
        pReq->WriteBytes(&byOne, 1);
        pReq->WriteBytes(&dwJID, 4);
        pReq->WriteBytes(&byKind, 1);
        pReq->WriteBytes(&byValue, 1);
        pReq->WriteBytes(&dwGuildID, 4);
        while (pMsg->GetUnreadSize() >= 4)
        {
            DWORD dwMember;
            *pMsg >> dwMember;
            pReq->WriteBytes(&dwMember, 4);
        }
        break;
    }
    case 3:
    {
        BYTE byJobState = pPC->GetJobState();
        pReq->WriteBytes(&byOne, 1);
        pReq->WriteBytes(&dwJID, 4);
        pReq->WriteBytes(&byKind, 1);
        pReq->WriteBytes(&byValue, 1);
        pReq->WriteBytes(&byMaxLevel, 1);
        pReq->WriteBytes(&byJobState, 1);
        break;
    }
    default:
        break;
    }
    CMainProcess::SendToShardManager(pReq);
    pMsg->SkipRemaining();
    return 1;
}
