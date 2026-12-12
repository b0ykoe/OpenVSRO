#include "SR_GameServer/BattleArena.h"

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
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CBattleArenaManager
#include "SR_GameServer/MapFind.h"             // MapFindValue
#include "SR_GameServer/GItemEquip.h"          // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjCOS.h"            // CGObjCOS::m_pOwner
#include "SR_GameServer/GObjPC.h"             // m_COSManager
#include "SR_GameServer/Region.h"              // CRegion
#include "SR_GameServer/MainProcess.h"         // GetSingleton_CMainProcess
#include "SR_GameServer/BattleArenaInfoFlag.h" // CBattleArenaManager
#include "SR_GameServer/EventHandlers.h"       // CReferenceData::GetParamString
#include "ServerCommon/RefRecords.h"           // RefGameWorld
#include "ServerCommon/ReferenceData.h"        // CReferenceData::FindTeleportByCodeName

#include <stdlib.h>
#include "SR_GameServer/EventArg.h"

// sub_661FC0 (__stdcall): the ticket roll's bias map is emptied once more after its
// construction (an inlined clear).
CBattleArenaInfo::CBattleArenaInfo()
{
    m_w2C = 1;
    m_w2E = 1;
    m_afRate[0] = 1.0f;
    m_by28 = 0;
    m_afRate[1] = 1.0f;
    m_by30 = 0;
    m_afRate[2] = 1.0f;
    m_byTicketDropRate = 1;
    m_Rnd.m_mapBias.clear();
    m_dw54 = 0;
    m_dw58 = 0;
    m_dwPlayStarted = 0;
}

// 0x6620C0: the members only.
CBattleArenaInfo::~CBattleArenaInfo()
{
}

// sub_662230
void CBattleArenaInfo::RemoveMember(DWORD dwJID)
{
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        if (*it == dwJID)
        {
            m_listMember.erase(it);
            return;
        }
    }
}

// sub_662380: the spread is (float)(rand() / 32767.0), then (float)((r + r - 1.0) * radius)
// added to the teleport's x / z; y is the teleport's.
BOOL CBattleArenaInfo::GetGatePosition(BYTE byTeam, WORD* pwRegion, Vector3* pPos)
{
    const RefGameWorld* pWorld = (const RefGameWorld*)GetGameWorldID();
    if (!pWorld)
    {
        LogPrintf(0x2000000, "Invalid RefGameWorld in Battle Arena %d!!", m_w2C);
        return FALSE;
    }
    std::string strTeleport;
    if (byTeam == 0)
    {
        GetSingleton_CGameReferenceData()->GetParamString("REF_TELEPORT_BATTLE_ARENA_A_GATE",
                                                          pWorld->ConfigGroupCodeName128,
                                                          strTeleport);
    }
    else if (byTeam == 1)
    {
        GetSingleton_CGameReferenceData()->GetParamString("REF_TELEPORT_BATTLE_ARENA_B_GATE",
                                                          pWorld->ConfigGroupCodeName128,
                                                          strTeleport);
    }
    else
    {
        LogPrintf(0x2000000, "Invalid Team in Battle Arena >> No.%d Team!!", byTeam);
        return FALSE;
    }

    RefTeleportRow* pTeleport = GetSingleton_CGameReferenceData()->FindTeleportByCodeName(strTeleport);
    if (!pTeleport)
    {
        LogPrintf(0x2000000, "No RefTeleport in Battle Arena %s!!", strTeleport.c_str());
        return FALSE;
    }
    if (!pTeleport->pGenRegion)
    {
        LogPrintf(0x2000000, "Invalid Teleport Region in Battle Arena %s!!",
                  pTeleport->CodeName128.c_str());
        return FALSE;
    }
    *pwRegion = *(const WORD*)pTeleport->pGenRegion;
    float r = (float)((double)rand() / 32767.0);
    float fOffsetX = (float)((r + r - 1.0) * (double)pTeleport->GenAreaRadius);
    r = (float)((double)rand() / 32767.0);
    float fOffsetZ = (float)((r + r - 1.0) * (double)pTeleport->GenAreaRadius);
    pPos->x = (float)((double)pTeleport->GenPos_X + fOffsetX);
    pPos->y = (float)pTeleport->GenPos_Y;
    pPos->z = (float)((double)pTeleport->GenPos_Z + fOffsetZ);
    return TRUE;
}

// 0x9A7320 (ReturnConst_2_2): mov al, 2 (the upper bits of eax are what the caller left).
int CBattleArenaInfo::GetWinner()
{
    return 2;
}

// CBattleArenaInfo::vf04
void CBattleArenaInfo::Update()
{
    CBattleArenaManager* pMgr = GetSingleton_CBattleArenaManager();
    if (pMgr->m_dw110)
        return;

    std::map<DWORD, DWORD>::iterator it = m_mapRespawnTick.begin();
    while (it != m_mapRespawnTick.end())
    {
        DWORD dwJID = it->first;
        if (it->second > GetTickCount())
        {
            ++it;
            continue;
        }
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (pPC && pPC->GetLifeState() == 2)
        {
            pPC->ReturnToTown(1);
            int nHP = (int)pPC->GetParam(3);
            int nMP = (int)pPC->GetParam(4);
            pPC->Recover(nHP, nMP, 8);
            pPC->SendVitalChange();
            BYTE byTeam = GetTeam(dwJID);
            WORD wRegion;
            Vector3 vPos;
            if (GetGatePosition(byTeam, &wRegion, &vPos))
                pPC->MoveTo((DWORD*)&m_w2C, wRegion, vPos.x, vPos.y, vPos.z, 2);
            else
                BSAssertFail();
        }
        it = m_mapRespawnTick.erase(it);
    }
}

// CBattleArenaInfo::vf05
void CBattleArenaInfo::OnMemberEvent(CGObj* pObj, BYTE byEvent)
{
    if (byEvent != 4 || !pObj || !pObj->IsPC())
        return;
    DWORD dwJID = pObj->GetJID();
    RemoveMember(dwJID);
    std::map<DWORD, BYTE>::iterator it = m_mapTeamByJID.find(dwJID);
    if (it == m_mapTeamByJID.end())
        return;
    m_mapTeamByJID.erase(it);
    CLogBuilder* pLog = GetSingleton_CLogBuilder();
    DWORD dwValue = (DWORD)GetKind() << 16;
    dwValue |= Get32();
    pLog->LogChar(NULL, (CGObjPC*)pObj, 239, 8, dwValue);
}

// sub_662D00 (__stdcall arena; CBattleArenaManager::BeginPlay): the manager singleton is only
// asserted.
void CBattleArenaInfo::SendBeginPlay()
{
    GetSingleton_CBattleArenaManager();
    if (!BattleArena_HasGameWorld(m_w2C))
        return;
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(*it);
        if (!pPC)
            continue;
        CMsg* pMsg = pPC->AllocMsgForPeer(0x34D2);
        BYTE byKind = 8;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&m_dw58, 4);
        pPC->SendMsgToPeer(pMsg);
    }
}

// sub_662DD0 (chunk 60)
const char* CBattleArenaInfo::GetMemberName(CGObj* pPC)
{
    if (m_byKind == 3)
        return pPC->GetNickName();
    return pPC->GetCharName();
}

// sub_662150
CBattleArenaInfo* CBattleArenaInfo::Set58(DWORD dwValue)
{
    m_dw58 = dwValue;
    return this;
}

// sub_662290
BYTE CBattleArenaInfo::GetTeam(DWORD dwJID)
{
    std::map<DWORD, BYTE>::iterator it = m_mapTeamByJID.find(dwJID);
    if (it == m_mapTeamByJID.end())
        return 0xFF;
    return it->second;
}

// sub_662830
float CBattleArenaInfo::GetRate(BYTE byIndex)
{
    if (byIndex >= 3)
        return 1.0f;
    return m_afRate[byIndex];
}

// sub_662320
DWORD_PTR CBattleArenaInfo::GetGameWorldID()
{
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    CGameWorld* pWorld = pMgr->FindWorld(m_w2C);
    if (pWorld)
        return (DWORD_PTR)pWorld->GetRef();
    LogPrintf(0x2000000, "Failed to find GameWorld in Battle Arena %d!!", m_w2C);
    return 0;
}

// sub_662840: the killer's game ID is taken before the drop (the binary pushes the five zero
// arguments of ForceDropItem before the GetGameID call).
int CBattleArenaInfo::DropTicket(CGObj* pVictim, CGObj* pKiller)
{
    int nResult = m_Rnd.Roll(m_byTicketDropRate, 1111);
    if (!nResult)
        return nResult;
    DWORD dwOwnerID = pKiller->GetGameID();
    return pVictim->ForceDropItem((DWORD_PTR)"ITEM_ETC_BATTLE_ARENA_TICKET", 1, dwOwnerID,
                                  0, 0, 0, 0, 0);
}

// sub_662180
void CBattleArenaInfo::AddTeamMember(DWORD dwJID, BYTE byTeam)
{
    m_mapTeamByJID.insert(std::map<DWORD, BYTE>::value_type(dwJID, byTeam));
}

// sub_6621B0
void CBattleArenaInfo::AddMember(DWORD dwJID)
{
    for (std::list<DWORD>::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        if (*it == dwJID)
        {
            BSAssertFail();
            return;
        }
    }
    m_listMember.push_back(dwJID);
}

// sub_6622F0
CBattleArenaInfo* CBattleArenaInfo::SetKind(BYTE byKind, BYTE by32)
{
    m_byKind = byKind;
    m_by32 = by32;
    return this;
}

// sub_662300
CBattleArenaInfo* CBattleArenaInfo::SetWorld(WORD w2C, WORD w2E)
{
    m_w2C = w2C;
    m_w2E = w2E;
    return this;
}

// 0x662310
WORD* CBattleArenaInfo::GetWorldPtr()
{
    return &m_w2C;
}

// 0x662800
std::map<DWORD, BYTE>* CBattleArenaInfo::GetTeamMap()
{
    return &m_mapTeamByJID;
}

// sub_6627E0
void CBattleArenaInfo::SetTeamAndInitialize(BYTE byValue)
{
    if (byValue > 6)
        BSAssertFail();
    m_by30 = byValue;
    Initialize();
}

// sub_662770
void CBattleArenaInfo::EraseRespawnTick(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    std::map<DWORD, DWORD>::iterator it = m_mapRespawnTick.find(pObj->GetJID());
    if (it != m_mapRespawnTick.end())
        m_mapRespawnTick.erase(it);
}

// ---------------------------------------------------------------------------------------------
// Chunk 93

// sub_662890: the difference is compared unsigned (jbe); m_dw54 takes the new time before the
// tenth step is checked.
int CBattleArenaInfo::UpdatePlayTime()
{
    if (!g_pBattleArenaManager)
        BSAssertFail();
    DWORD dwElapsed = g_pBattleArenaManager->GetSlotElapsed(m_byKind, m_by32);
    if (dwElapsed - m_dw54 <= 1000)
        return 0;
    ++m_by28;
    m_dw54 = dwElapsed;
    if (m_by28 >= 10)
    {
        for (std::map<DWORD, BYTE>::iterator it = m_mapTeamByJID.begin();
             it != m_mapTeamByJID.end(); ++it)
        {
            CGObjPC* pPC = CGame::FindPCByJID(it->first);
            if (!pPC)
                continue;
            CMsg* pMsg = pPC->AllocMsgForPeer(0x34D2);
            BYTE by32 = Get32();
            BYTE byKind = GetKind();
            BYTE byFF = 0xFF;
            BYTE byNotice = 0xF0;
            pMsg->WriteBytes(&byFF, 1);
            pMsg->WriteBytes(&byNotice, 1);
            pMsg->WriteBytes(&m_dw58, 4);
            pMsg->WriteBytes(&m_dw54, 4);
            pMsg->WriteBytes(&byKind, 1);
            pMsg->WriteBytes(&by32, 1);
            pPC->SendMsgToPeer(pMsg);
        }
        m_by28 = 0;
    }
    return 1;
}

// sub_662680: both lookups are finds (STL_tree_LowerBound_3 / _15).
void CBattleArenaInfo::OnMemberResurrect(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    if (m_mapTeamByJID.find(pObj->GetJID()) == m_mapTeamByJID.end())
        return;
    if (m_mapRespawnTick.find(pObj->GetJID()) != m_mapRespawnTick.end())
        return;
    DWORD dwTick = GetTickCount() + 10000;
    m_mapRespawnTick.insert(std::map<DWORD, DWORD>::value_type(pObj->GetJID(), dwTick));
    GetSingleton_CBattleArenaManager();
    CBattleArenaInfo::SendNotify(pObj, 0xF1);
}
