#include "SR_GameServer/Party.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/Formulae.h"            // g_pFormulae
#include "EngineCommon/EngineMath.h"            // RegionID::GetOffsetXZ
#include "SR_GameServer/GameServerExtern.h"    // CGame::FindPCByJID
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPCState.h"         // CGObjPC::OffsetTrijobExp

#include "SR_GameServer/GObjPC_Party.h"
#include "SR_GameServer/InstanceItem.h"        // STORAGE_UPDATE
#include <windows.h>
#include "BSNet/IBSNet.h"
#include "ServerCommon/PartyInfo.h"
#include "ServerCommon/PoolObject.h"            // PoolObject_FreePtr
#include "Common/Framework/MassiveMsg.h"
#include "SR_GameServer/BattleArena.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObj.h"                // CGObjPC::GetPartyID
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPCProvidedA.h"
#include "SR_GameServer/Transaction.h"         // sPartyMember, Transaction_NewMsg7C00
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/MainProcess.h"
#include <new>
#include "SR_GameServer/AsyncJobMgr.h"            // AJ_TELEPORT_POINT
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::Sub5F7400
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AgentMsg.h"
#include <string>
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_ShardManager/PackedDateTime.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/TriggeredActor.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GCharAbnormalStatusMgr.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjCOS_Pet.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/MainProcess.h"

// GObjPC_Party.cpp: the party requests of a player and the checks the party manager asks for
// (part 42). The party itself belongs to CPartyManager (0xD6A990); the party object of the
// player is m_pParty (+0x0C the JID of the master, BYTE +0x10 the flags, +0x1C the member
// count).

namespace
{

const WORD MSG_PARTY_INFO               = 0x3065;

const WORD MSG_PARTY_MATCHING_JOIN_ACK  = 0xB06D;

const WORD MSG_PARTY_UPDATE             = 0x3864;   // the change notice of a party

const WORD MSG_PARTY_CHAT               = 0x3026;

// The kinds of 0x3864.
const BYTE PARTY_UPDATE_DISMISS         = 1;
const BYTE PARTY_UPDATE_JOIN            = 2;
const BYTE PARTY_UPDATE_MEMBER_INFO     = 6;

const BYTE PARTY_INFO_MASK              = 0xFF;

const BYTE PARTY_TYPE_8_MEMBERS         = 0x01;     // also the experience share

const BYTE PARTY_TYPE_SHARED            = 0x02;     // the items (and gold) share

// The job states of slot 71 (GetJobState).
const BYTE JOB_TRADER                   = 1;

const BYTE JOB_THIEF                    = 2;

const BYTE JOB_HUNTER                   = 3;

// The OffsetGold reasons of the party shares.
const int GOLD_REASON_TRADE_PROFIT      = 20;

const int GOLD_REASON_HUNTER_PROFIT     = 21;

const int GOLD_REASON_PARTY_SHARE       = 23;

// GetWorldID (slot 5) as the DWORD the binary compares.
inline DWORD WorldOf(CGObjChar* pChar)
{
    GOBJ_POSITION pos;
    return *(DWORD*)pChar->GetWorldID(&pos);
}

// The party byte of the state block (CGObjPC::SetParty: 2 in a party, else 0; the matching join
// answer clears a 1).
const int PC_STATE_PARTY                = 7;

// ---------------------------------------------------------------------------------------------
// The failed party jobs of the query types 10 .. 13 (helpers of CPartyManager, sub_5BEAC0)


void PartyJob_SendError(trs_wait_response* pJob, WORD wOpcode, WORD wError, BOOL bClearState)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    pPC->SendError(wOpcode, wError);
    if (bClearState && !pPC->m_pParty)
        GObj_Cast(pPC)->m_pLifeState[7] = 0;
}

const WORD MSG_SM_TELEPORT_REPORT   = 0x7CE6;

const BYTE TELEPORT_REPORT_KIND     = 6;

// The inlined constructor of the point (both WORDs of +0 are 1; the world region overwrites
// them).
AJ_TELEPORT_POINT* NewTeleportPoint()
{
    AJ_TELEPORT_POINT* pPoint = (AJ_TELEPORT_POINT*)::operator new(sizeof(AJ_TELEPORT_POINT));
    if (pPoint)
    {
        ((WORD*)pPoint)[0] = 1;
        ((WORD*)pPoint)[1] = 1;
    }
    return pPoint;
}

void SetTeleportPoint(AJ_TELEPORT_POINT* pPoint, const DWORD* pdwWorldRegion, WORD wRegionID,
                      const Vector3* pPos)
{
    pPoint->dwWorldRegion = *pdwWorldRegion;
    pPoint->wRegionID = wRegionID;
    pPoint->vPos.x = pPos->x;
    pPoint->vPos.y = pPos->y;
    pPoint->vPos.z = pPos->z;
}

// The common tail: the last teleport position, the stop facing the move angle and the
// teleport job (state 1, kind 3, the point owned by the job).
void StartTeleport(CGObjPC* pPC, AJ_TELEPORT_POINT* pPoint, float fTimer)
{
    pPC->SaveCurPosAsLastTelPosition();
    pPC->StopMove(pPC->GetMoveAngle(), 1);
    ((CGObjChar*)pPC)->SetTeleportState((DWORD_PTR)pPoint, 1, 3, fTimer, AJ_TARGET_POINT);
}

const WORD MSG_TELEPORT_3833_ACK    = 0xB51C;

const BYTE MSG3833_TELEPORT         = 1;

const BYTE MSG3833_TELEPORT_ANSWER  = 4;

const WORD TELEPORT_ERROR_STATE     = 0x1C0B;

// The 12-byte position block of the 0x3833 message.
struct MSG3833_POS
{
    Vector3 vPos;
};

}  // namespace

// sub_5BA520
BOOL GameMsg3833_TeleportAndReport(CGObjPC* pPC, const Vector3* pPos,
                                   const DWORD* pdwWorldRegion, WORD wRegionID)
{
    AJ_TELEPORT_POINT* pPoint = NewTeleportPoint();
    if (!pPoint)
    {
        BSAssertFail();
        return FALSE;
    }
    SetTeleportPoint(pPoint, pdwWorldRegion, wRegionID, pPos);
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0xF4, 1, 0);
    StartTeleport(pPC, pPoint, 5.0f);

    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_SM_TELEPORT_REPORT);
    BYTE byKind = TELEPORT_REPORT_KIND;
    pMsg->WriteBytes(&byKind, 1);
    DWORD dwJID = pPC->GetJID();
    pMsg->WriteBytes(pdwWorldRegion, 4);
    pMsg->WriteBytes(&dwJID, 4);
    CMainProcess::SendToShardManager(pMsg);
    return TRUE;
}

// sub_5BA690
BOOL GameMsg3833_Teleport(CGObjPC* pPC, const Vector3* pPos, const DWORD* pdwWorldRegion,
                          WORD wRegionID)
{
    if (pPC->QB_IsBlocked(0x20000) || pPC->GetTeleportState() ||
        pPC->m_pLifeState[PC_STATE_PK] == 2 || pPC->IHaveCart())
    {
        return FALSE;
    }
    AJ_TELEPORT_POINT* pPoint = NewTeleportPoint();
    if (!pPoint)
    {
        BSAssertFail();
        return FALSE;
    }
    SetTeleportPoint(pPoint, pdwWorldRegion, wRegionID, pPos);
    GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0x51, 1, 0);
    StartTeleport(pPC, pPoint, 0.0f);
    return TRUE;
}

// sub_5BA490
WORD GameMsg3833_CheckEnterWorld(CGObjPC* pPC, const WORD* pwWorldLayer)
{
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pwWorldLayer[0]);
    if (!pWorld)
        return 2;
    if (pPC->m_pLifeState[6])
        return TELEPORT_ERROR_STATE;
    DWORD dwResult = pWorld->CheckEnter(pPC, pwWorldLayer[1]);
    if (dwResult == 1)
        return 1;
    WORD wError;
    GetSingleton_CGameWorldMgr()->ToErrorCode(&wError, &dwResult);
    return wError;
}

// sub_5BA170 (__stdcall packet): kind 1 teleports the player of the JID; kind 4 is the shard
// manager's answer to a teleport request of the player: 0xB51C {1} (the packet released after
// the send) or the error. The dispatcher ignores eax.
void __stdcall GameMsg_5BA170(CMsg* pMsg)
{
    BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
    if (byKind == MSG3833_TELEPORT)
    {
        DWORD dwWorldRegion = 0x10001;
        DWORD dwJID;
        WORD wRegionID;
        MSG3833_POS pos;
        DWORD dwValue;
        *pMsg >> dwJID;
        *pMsg >> dwWorldRegion;
        *pMsg >> wRegionID;
        *pMsg >> pos;
        *pMsg >> dwValue;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (pPC)
            GameMsg3833_Teleport(pPC, &pos.vPos, &dwWorldRegion, wRegionID);
        return;
    }
    if (byKind != MSG3833_TELEPORT_ANSWER)
    {
        BSAssertFail();
        return;
    }

    // The answer byte is read into the low byte of the DWORD that held the packet pointer.
    DWORD dwAnswer = (DWORD)(DWORD_PTR)pMsg;
    DWORD dwWorldRegion = 0x10001;
    WORD wError = 2;
    DWORD dwJID;
    WORD wRegionID;
    MSG3833_POS pos;
    DWORD dwValue;
    BYTE byAnswer;
    *pMsg >> byAnswer;
    dwAnswer = (dwAnswer & ~0xFFu) | byAnswer;
    *pMsg >> dwJID;
    *pMsg >> dwWorldRegion;
    *pMsg >> wRegionID;
    *pMsg >> pos;
    *pMsg >> dwValue;
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        BSAssertFail();
        pMsg->SkipRemaining();
        return;
    }
    if (byAnswer != 1)
    {
        pMsg->SkipRemaining();
        // BUG(GS-1753): the entry result is the DWORD whose upper bytes are those of the packet
        // pointer, so the error code depends on the packet's address (mostly 2).
        GetSingleton_CGameWorldMgr()->ToErrorCode(&wError, &dwAnswer);
        pPC->SendError(MSG_TELEPORT_3833_ACK, wError);
        return;
    }
    WORD wResult = GameMsg3833_CheckEnterWorld(pPC, (const WORD*)&dwWorldRegion);
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        pPC->SendError(MSG_TELEPORT_3833_ACK, wResult);
        return;
    }
    if (!GameMsg3833_TeleportAndReport(pPC, &pos.vPos, &dwWorldRegion, wRegionID))
    {
        BSAssertFail();
        pMsg->SkipRemaining();
        pPC->SendError(MSG_TELEPORT_3833_ACK, 2);
        return;
    }
    CMsg* pAck = pPC->AllocMsgForPeer(MSG_TELEPORT_3833_ACK);
    BYTE byResult = 1;
    pAck->WriteBytes(&byResult, 1);
    pPC->SendMsgToPeer(pAck);
    g_pBSNet->ReleaseMsg(pAck);
}

// ---------------------------------------------------------------------------------------------
// sPartyMember

// sub_5BAD30
sPartyMember::sPartyMember()
{
    m_dw00 = 0;
}

// sub_5BAE40
void sPartyMember::Clear()
{
    m_dw00 = 0;
    m_Info.Clear();
}

// sub_5BB0B0
BYTE sPartyMember::ReadInfo(CMsg* pMsg)
{
    return m_Info.Read(pMsg);
}

// sub_5BAE20
void sPartyMember::SetParty(CParty* pParty)
{
    m_dw00 = (DWORD_PTR)pParty;
    CGObjPC* pPC = CGame::FindPCByJID(m_Info.m_dwID);
    if (pPC)
        pPC->SetParty(pParty);
}

// ---------------------------------------------------------------------------------------------
// CParty

// sub_5BB650
CGObjPC* CParty::GetMasterPC()
{
    if (!m_dwMasterJID)
        BSAssertFail();
    return CGame::FindPCByJID(m_dwMasterJID);
}

// sub_5BB6D0
void CParty::CallMembersSlot419(DWORD dwArg1, DWORD dwArg2)
{
    PartyMemberList::iterator it = m_listMember.begin();
    while (it != m_listMember.end())
    {
        sPartyMember* pMember = *it;
        if (pMember)
        {
            ++it;
            CGObjPC* pPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
            if (pPC)
                pPC->vf419(dwArg1, dwArg2);
        }
        else
        {
            it = m_listMember.erase(it);
        }
    }
}

// sub_5BB8C0
void CParty::SendChat(const std::string& strText, const std::string& strName, void* pParty)
{
    CMsg* pMsg = CPartyManager::NewShardMsg(7);
    DWORD dwPartyID = ((const CParty*)pParty)->m_dwID;
    pMsg->WriteDword(dwPartyID);
    *pMsg << strName.c_str();
    *pMsg << strText.c_str();
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5BC340
DWORD CParty::CountMembers()
{
    DWORD dwSum = 0;
    int nMax = 0;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        int nLevel = (*it)->m_Info.m_bLevel;
        dwSum += nLevel;
        if (nLevel > nMax)
            nMax = (*it)->m_Info.m_bLevel;
    }
    DWORD dwAvg = dwSum / (DWORD)m_listMember.size();
    m_dwMaxLevel = (DWORD)nMax;
    m_dwAvgLevel = dwAvg;
    return dwAvg;
}

// sub_5BC650
void CParty::WriteToMsg(CMsg* pMsg)
{
    BYTE byMask = PARTY_INFO_MASK;
    pMsg->WriteBytes(&byMask, 1);
    if (byMask & 1)
    {
        pMsg->WriteBytes(&m_dwID, 4);
        pMsg->WriteBytes(&m_dwMasterJID, 4);
        pMsg->WriteBytes(&m_byType, 1);
    }
    if (byMask & 2)
    {
        BYTE byCount = (BYTE)m_listMember.size();
        if (byCount > ((m_byType & PARTY_TYPE_8_MEMBERS) ? 8 : 4))
            BSAssertFail();
        pMsg->WriteBytes(&byCount, 1);
        for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
            (*it)->m_Info.Write(pMsg, PARTY_INFO_MASK);
    }
}

// sub_5BB930
void CParty::SendInfoTo(CGObjPC* pPC)
{
    if (!pPC)
        return;
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_PARTY_INFO);
    WriteToMsg(pMsg);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5BBAE0
void CParty::AddMemberShares(CGObjPC* pPC)
{
    if (!pPC)
        return;
    if (!(m_byType & PARTY_TYPE_8_MEMBERS) || !(m_byType & PARTY_TYPE_SHARED))
        return;

    for (std::vector<DWORD>::iterator itID = pPC->m_vec21F0.begin();
         itID != pPC->m_vec21F0.end(); ++itID)
    {
        DWORD dwEventID = *itID;
        PartyShareMap::iterator it = m_mapShare.find(dwEventID);
        if (it == m_mapShare.end())
        {
            GOBJ_PARTY_SHARE share;
            share.byKind = (BYTE)pPC->vf423(dwEventID);
            share.byNext = 0;
            share.dw02 = 0;
            share.vecMemberJID.push_back(pPC->GetJID());
            m_mapShare.insert(PartyShareMap::value_type(dwEventID, share));
        }
        else
        {
            std::vector<DWORD>& vecJID = it->second.vecMemberJID;
            if (std::find(vecJID.begin(), vecJID.end(), pPC->GetJID()) == vecJID.end())
                vecJID.push_back(pPC->GetJID());
        }
    }
}

// sub_5BBD80. The second lookup of the binary is the map's operator[] (sub_5BFE90) on the same
// key.
int CParty::OnMemberQuestAccepted(CGObjPC* pPC, DWORD dwQuestID)
{
    if (!pPC)
        return 0;
    if (!(m_byType & PARTY_TYPE_8_MEMBERS) || !(m_byType & PARTY_TYPE_SHARED))
        return 0;
    PartyShareMap::iterator it = m_mapShare.find(dwQuestID);
    if (it == m_mapShare.end())
    {
        GOBJ_PARTY_SHARE share;
        share.byKind = (BYTE)pPC->vf423(dwQuestID);
        share.byNext = 0;
        share.dw02 = 0;
        share.vecMemberJID.push_back(pPC->GetJID());
        m_mapShare.insert(PartyShareMap::value_type(dwQuestID, share));
        return 1;
    }
    std::vector<DWORD>& vecJID = it->second.vecMemberJID;
    DWORD dwJID = pPC->GetJID();
    if (std::find(vecJID.begin(), vecJID.end(), dwJID) == vecJID.end())
        vecJID.push_back(pPC->GetJID());
    return 1;
}

// sub_5BC090
int CParty::OnMemberQuestRemoved(CGObjPC* pPC, DWORD dwQuestID)
{
    if (!pPC)
        return 0;
    if (!(m_byType & PARTY_TYPE_8_MEMBERS) || !(m_byType & PARTY_TYPE_SHARED))
        return 0;
    PartyShareMap::iterator it = m_mapShare.find(dwQuestID);
    if (it == m_mapShare.end())
        return 0;
    std::vector<DWORD>& vecJID = it->second.vecMemberJID;
    DWORD dwJID = pPC->GetJID();
    std::vector<DWORD>::iterator itJID = std::find(vecJID.begin(), vecJID.end(), dwJID);
    if (itJID == vecJID.end())
        return 0;
    vecJID.erase(itJID);
    if (vecJID.empty())
        m_mapShare.erase(it);
    return 1;
}

// sub_5BBF60
int CParty::RemoveMemberFromShares(DWORD dwJID)
{
    if (!dwJID)
        return 0;
    if (!(m_byType & PARTY_TYPE_8_MEMBERS) || !(m_byType & PARTY_TYPE_SHARED))
        return 0;
    for (PartyShareMap::iterator it = m_mapShare.begin(); it != m_mapShare.end();)
    {
        PartyShareMap::iterator itCur = it++;
        std::vector<DWORD>& vecJID = itCur->second.vecMemberJID;
        std::vector<DWORD>::iterator itJID = std::find(vecJID.begin(), vecJID.end(), dwJID);
        if (itJID != vecJID.end())
        {
            vecJID.erase(itJID);
            if (vecJID.empty())
                m_mapShare.erase(itCur);
        }
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CPartyManager

// 0xD6A990

// 0xCE2ECC: sub_5BDE00 is its dynamic initializer (the singleton step, the vftable, the hash
// map).
CPartyManager g_PartyManager;

// sub_5BDEF0: the hash map goes (sub_5BDEA0), then the singleton base clears g_pPartyManager.
CPartyManager::~CPartyManager()
{
}

// sub_5BACD0
CParty* CPartyManager::FindParty(DWORD dwPartyID)
{
    PartyHashMap::iterator it = m_hashParty.find((DWORD)dwPartyID);
    if (it == m_hashParty.end())
        return NULL;
    return it->second;
}

// sub_5BDB30: the distance with the Y offset, its square summed as a float.
BOOL CParty::IsInShareRange(const GOBJ_PLACE* pPlace, CGObjChar* pChar)
{
    if (!pChar)
        return FALSE;
    CGObj* pObj = GObj_Cast(pChar);
    const GOBJ_PLACE* pCharPlace = &pObj->GetPlace();
    Vector3 vFrom = { pCharPlace->x, pCharPlace->y, pCharPlace->z };
    WORD wRegion;
    const WORD* pCharRegion = pObj->GetRegionID(&wRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &pPlace->pos, &vFrom, pCharRegion, &pPlace->wRegionID);
    float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
    return sqrt((double)fSquare) <= 1000.0;
}

// sub_5BEA90 (player in eax, error in edx, opcode pushed): a party state byte 3 becomes 4,
// anything else 0; then the error.
void CPartyManager::SendInviteError(CGObjPC* pPC, WORD wError, WORD wOpcode)
{
    if (!pPC)
        return;
    BYTE* pState = GObj_Cast(pPC)->m_pLifeState;
    pState[PC_STATE_PARTY] = pState[PC_STATE_PARTY] != 3 ? 0 : 4;
    pPC->SendError(wOpcode, wError);
}

void trs_wait_response::FindPlayers(BYTE byKind, CGObjPC** ppRequester, CGObjPC** ppTarget) const
{
    if (byKind == 1)
    {
        *ppRequester = CGame::FindPCByJID(m_dwRequester);
        *ppTarget = CGame::FindPCByJID(m_dwTarget);
    }
    else
    {
        *ppRequester = (CGObjPC*)CGame::FindObjectByID(m_dwRequester);
        *ppTarget = (CGObjPC*)CGame::FindObjectByID(m_dwTarget);
    }
}

// sub_5BE9B0 (job in eax, error in ebx, kind pushed)
void CPartyManager::SendCreateFailed(trs_wait_response* pJob, WORD wError, BYTE byKind)
{
    CGObjPC* pRequester;
    CGObjPC* pTarget;
    pJob->FindPlayers(byKind, &pRequester, &pTarget);
    SendInviteError(pRequester, wError, 0xB060);
    SendInviteError(pTarget, wError, 0xB067);
}

// sub_5BEA20 (job in eax, error in ebx, kind pushed)
void CPartyManager::SendJoinFailed(trs_wait_response* pJob, WORD wError, BYTE byKind)
{
    CGObjPC* pRequester;
    CGObjPC* pTarget;
    pJob->FindPlayers(byKind, &pRequester, &pTarget);
    if (pRequester)
        pRequester->SendError(0xB062, wError);
    SendInviteError(pTarget, wError, 0xB067);
}

// sub_5BF9E0
void CPartyManager::SendJobErrorB069(trs_wait_response* pJob, WORD wError)
{
    PartyJob_SendError(pJob, 0xB069, wError, TRUE);
}

// sub_5BFA20
void CPartyManager::SendJobErrorB06A(trs_wait_response* pJob, WORD wError)
{
    PartyJob_SendError(pJob, 0xB06A, wError, FALSE);
}

// sub_5BFA50
void CPartyManager::SendJobErrorB06B(trs_wait_response* pJob, WORD wError)
{
    PartyJob_SendError(pJob, 0xB06B, wError, TRUE);
}

// sub_5BFA90
void CPartyManager::SendJobErrorB06C(trs_wait_response* pJob, WORD wError)
{
    PartyJob_SendError(pJob, 0xB06C, wError, FALSE);
}

// sub_5BFAC0
void CPartyManager::OnMatchingJoinAnswer(CMsg* pMsg)
{
    DWORD dwJID;
    BYTE byKind = 0;
    WORD wResult = 0;
    *pMsg >> dwJID;
    *pMsg >> byKind;
    *pMsg >> wResult;

    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC)
    {
        if (byKind == 2 || wResult != 1)
        {
            if (pPC->m_pLifeState[PC_STATE_PARTY] == 1)
                pPC->m_pLifeState[PC_STATE_PARTY] = 0;
        }
        CMsg* pAnswer = pPC->AllocMsgForPeer(MSG_PARTY_MATCHING_JOIN_ACK);
        pAnswer->WriteBytes(&byKind, 1);
        pAnswer->WriteBytes(&wResult, 2);
        pPC->SendMsgToPeer(pAnswer);
    }
    pMsg->SkipRemaining();
}

// sub_5BFD80
void CPartyManager::OnMatchingIDChanged(CMsg* pMsg)
{
    DWORD dwPartyID;
    DWORD dwJID;
    DWORD dwMatchingID;
    *pMsg >> dwPartyID;
    *pMsg >> dwJID;
    *pMsg >> dwMatchingID;
    if (!FindParty(dwPartyID))
        return;
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC && dwMatchingID)
        pPC->m_dwPartyMatchingID = dwMatchingID;
}

// sub_5BB670 (party in edi, reason pushed).
void CParty::NotifyDismiss(WORD wReason)
{
    CMsg* pMsg = GameMsg_Alloc(MSG_PARTY_UPDATE);
    BYTE byKind = PARTY_UPDATE_DISMISS;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&wReason, 2);
    BroadcastToLocalMember(pMsg, 0);
    CallMembersSlot419(1, 0);
}

// Party_IsCompatibleType (0x5bc1c0, the game server's copy of SR_ShardManager's 0x44ed20).
BOOL CParty::IsCompatibleType(BYTE byType, BYTE byOther)
{
    switch (byType)
    {
    case 1:
    case 3:
        return byOther == 3 || byOther == 1;
    case 2:
        return byOther == 2;
    case 4:
        return byOther == 4;
    default:
        return FALSE;
    }
}

// sub_5BC210 (party in edi, member pushed). The 0x3864 notice goes out before the member is in
// the lists.
WORD CParty::AddMember(sPartyMember* pMember)
{
    if (!pMember)
        return 2;
    if (!m_listMember.empty())
    {
        if (!IsCompatibleType(pMember->m_Info.m_bPartyType,
                              m_listMember.front()->m_Info.m_bPartyType))
            return 0x2C23;
    }
    pMember->SetParty(this);
    CMsg* pMsg = GameMsg_Alloc(MSG_PARTY_UPDATE);
    BYTE byKind = PARTY_UPDATE_JOIN;
    pMsg->WriteBytes(&byKind, 1);
    pMember->m_Info.Write(pMsg, 0xFF);
    BroadcastToLocalMember(pMsg, 0);
    m_listMember.push_back(pMember);
    m_list20.push_back(pMember);
    CountMembers();
    CallMembersSlot419(2, pMember->m_Info.m_dwID);
    CGObjPC* pPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
    if (pPC)
    {
        SendInfoTo(pPC);
        AddMemberShares(pPC);
    }
    return 1;
}

// sub_5BDBD0 (packet in eax, party in ebx): the JID, then the member info parts of its mask.
void CParty::UpdateMemberInfo(CMsg* pMsg)
{
    DWORD dwJID;
    *pMsg >> dwJID;
    sPartyMember* pMember = GetMemberByJID(dwJID);
    if (!pMember)
        return;
    BYTE byMask = pMember->ReadInfo(pMsg);
    if (byMask & 2)
        CountMembers();
    CMsg* pNotice = GameMsg_Alloc(MSG_PARTY_UPDATE);
    BYTE byKind = PARTY_UPDATE_MEMBER_INFO;
    pNotice->WriteBytes(&byKind, 1);
    pNotice->WriteBytes(&dwJID, 4);
    pMember->m_Info.Write(pNotice, byMask);
    BroadcastToLocalMember(pNotice, dwJID);
}

// sub_5BDF90 (manager in eax; party ID, reason pushed). The shares are erased one by one (each
// vector destroyed), then the map is cleared again. The instance record a member entered last
// loses its dungeon key (group 2) and becomes the active one before the backup (slot 157,
// 0x200).
void CPartyManager::DismissParty(DWORD dwPartyID, WORD wReason)
{
    PartyHashMap::iterator itParty = m_hashParty.find((DWORD)dwPartyID);
    if (itParty == m_hashParty.end())
        return;
    CParty* pParty = itParty->second;
    pParty->NotifyDismiss(wReason);
    pParty->m_mapShare.clear();
    for (PartyMemberList::iterator it = pParty->m_listMember.begin();
         it != pParty->m_listMember.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pPC)
            continue;
        CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindLastEnteredInstanceData();
        if (!pData)
            continue;
        DBRecord_SetColumn(pData, CCharInstanceGameWorldData::s_TableInfo, pData->DungeonKeyID, 0,
                           2);
        pPC->m_WorldContext.m_pActiveData = pData;
        pPC->BackupData(0x200, 0);
    }
    CGObjPC* pMaster = pParty->GetMasterPC();
    if (pMaster)
    {
        GOBJ_POSITION pos;
        CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
        pWorldMgr->Sub5F7400(*(DWORD*)pMaster->GetWorldID(&pos), 0, dwPartyID);
    }
    m_hashParty.erase(itParty);
    PoolObject_FreePtr(pParty);
}

// sub_5BEDF0 (manager in edi, packet in esi; kind 6 of sub_5BEB80): the member info of a party.
void CPartyManager::OnMemberInfo(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (pParty)
        pParty->UpdateMemberInfo(pMsg);
}

// sub_5BEE30 (packet in esi, manager pushed; sub_5BEB80): the party ID and the reason BYTE.
void CPartyManager::OnDismiss(CMsg* pMsg)
{
    DWORD dwPartyID;
    BYTE byReason;
    *pMsg >> dwPartyID;
    *pMsg >> byReason;
    DismissParty(dwPartyID, byReason);
}

// sub_5BEF50 (__fastcall manager, packet; sub_5BEB80): the party chat: 0x3026 {4, name, text}
// to the members of a known party.
void CPartyManager::OnChat(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
        return;
    std::string strName;
    std::string strText;
    *pMsg >> strName >> strText;
    CMsg* pChat = GameMsg_Alloc(MSG_PARTY_CHAT);
    BYTE byKind = 4;
    pChat->WriteBytes(&byKind, 1);
    *pChat << strName.c_str();
    *pChat << strText.c_str();
    pParty->BroadcastToLocalMember(pChat, 0);
}

// sub_5BF150 (party ID in eax, manager in edx, player in ecx; CGame, the player's login): a
// player still in the member list of the party gets it back (CGObjPC::SetParty, the party
// info, its shares); otherwise 0x3864 {1, WORD 0x2C0B} to the player.
void CPartyManager::RejoinParty(DWORD dwPartyID, CGObjPC* pPC)
{
    if (!dwPartyID)
        return;
    CParty* pParty = FindParty(dwPartyID);
    if (pParty && pParty->GetMemberByJID(pPC->GetJID()))
    {
        pPC->SetParty(pParty);
        pParty->SendInfoTo(pPC);
        pParty->AddMemberShares(pPC);
        return;
    }
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_PARTY_UPDATE);
    BYTE byKind = PARTY_UPDATE_DISMISS;
    WORD wError = 0x2C0B;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&wError, 2);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5BDD70
void CParty::GetInfo(PARTY_INFO* pInfo)
{
    pInfo->dwAvgLevel = m_dwAvgLevel;
    pInfo->dwMaxLevel = m_dwMaxLevel;
    pInfo->nMemberCount = (DWORD)m_listMember.size();
    pInfo->byType = m_byType;
    pInfo->dwMasterJID = m_dwMasterJID;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
        pInfo->vecMemberID.push_back((*it)->m_Info.m_dwID);
}

// ---------------------------------------------------------------------------------------------
// The member info update and the shares of the party (0x5BB0C0 .. 0x5BD510)

// sub_5BB0C0. m_dwAngle holds the world / layer DWORD of slot 5 here.
BYTE sPartyMember::UpdateInfo(CGObjPC* pPC, BYTE byFlags)
{
    BYTE byMask = 0;
    if (byFlags & 0x08)
    {
        byMask = 0x02;
        m_Info.m_bLevel = pPC->GetLevel();
    }
    if (byFlags & 0x02)
    {
        int nOldHP = m_Info.m_bHPMP & 0x0F;
        int nHP;
        if (pPC->GetCurHP())
        {
            double dCurHP = (double)pPC->GetCurHP();
            float fRatio = (float)(dCurHP / (double)pPC->GetMaxHP());
            nHP = 1 - (int)(fRatio * -10.0);
        }
        else
        {
            nHP = 0;
        }
        if (nOldHP != nHP)
            byMask |= 0x04;

        int nOldMP = m_Info.m_bHPMP >> 4;
        double dCurMP = (double)pPC->GetCurMP();
        float fRatio = (float)(dCurMP / (double)pPC->GetMaxMP());
        int nMP = (int)(fRatio * 10.0);
        if (nOldMP != nMP)
            byMask |= 0x04;
        if (byMask & 0x04)
            m_Info.m_bHPMP = (BYTE)((nMP << 4) | (nHP & 0x0F));
    }
    if (byFlags & 0x01)
    {
        CGObj* pObj = GObj_Cast(pPC);
        float x = pObj->m_WorldContext.m_fX;
        float y = pObj->m_WorldContext.m_fY;
        float z = pObj->m_WorldContext.m_fZ;
        byMask |= 0x20;
        m_Info.m_wRegion = (short)pObj->m_WorldContext.m_wRegionID;
        m_Info.m_dwX = (DWORD)(int)x;
        m_Info.m_dwY = (DWORD)(int)y;
        m_Info.m_dwZ = (DWORD)(int)z;
        m_Info.m_dwAngle = WorldOf(pPC);
    }
    if (byFlags & 0x10)
    {
        byMask |= 0x40;
        pPC->GetGuildName(&m_Info.m_strGuildName);
    }
    if (byFlags & 0x20)
    {
        byMask |= 0x08;
        pPC->m_SkillBlock.GetTopMasteries(&m_Info.m_dwMastery1, &m_Info.m_dwMastery2);
    }
    if (byFlags & 0x40)
    {
        byMask |= 0x01;
        const char* pszName = pPC->GetCharName();
        m_Info.m_strName.assign(pszName, strlen(pszName));
        m_Info.m_dwRefObjID = pPC->GetRefObjID();
    }
    return byMask;
}

// sub_5BB970
BOOL CParty::SetShareNext(DWORD dwEventID, BYTE byNext, DWORD dw02)
{
    PartyShareMap::iterator it = m_mapShare.find(dwEventID);
    if (it == m_mapShare.end())
        return FALSE;
    it->second.byNext = byNext;
    it->second.dw02 = dw02;
    return TRUE;
}

// sub_5BB9E0
BOOL CParty::FillShare(GOBJ_PARTY_SHARE* pShare, DWORD dwEventID)
{
    PartyShareMap::iterator it = m_mapShare.find(dwEventID);
    if (it == m_mapShare.end())
        return FALSE;
    GOBJ_PARTY_SHARE& share = it->second;
    if (share.vecMemberJID.empty())
    {
        BSAssertFail();
        return FALSE;
    }
    pShare->vecMemberJID.clear();
    for (std::vector<DWORD>::iterator itJID = share.vecMemberJID.begin();
         itJID != share.vecMemberJID.end(); ++itJID)
    {
        pShare->vecMemberJID.push_back(*itJID);
    }
    pShare->byKind = share.byKind;
    pShare->byNext = share.byNext;
    pShare->dw02 = share.dw02;
    return TRUE;
}

// sub_5BC7F0
BOOL CParty::ShareGold(CGObjPC* pPC, DWORD dwAmount, GOBJ_PLACE place)
{
    if (!(m_byType & PARTY_TYPE_SHARED))
    {
        BSAssertFail();
        return FALSE;
    }
    if ((int)dwAmount <= 0 || m_listMember.size() == 0)
        return TRUE;

    std::vector<CGObjPC*> vecMember;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        sPartyMember* pInfo = *it;
        CGObjPC* pMember = CGame::FindPCByJID(pInfo->m_Info.m_dwID);
        if (!pMember)
            continue;
        BOOL bTake = (pPC->GetJID() == pInfo->m_Info.m_dwID);
        if (!bTake)
        {
            DWORD dwMemberWorld = WorldOf(pMember);
            bTake = (WorldOf(pPC) == dwMemberWorld &&
                     IsInShareRange(&place, pMember) == TRUE);
        }
        if (bTake)
            vecMember.push_back(pMember);
    }

    int nCount = (int)vecMember.size();
    if (nCount == 0)
        return FALSE;

    // The binary does the split in 64 bits and clamps both parts at 0 (never negative here).
    __int64 nShare = (__int64)(dwAmount / (DWORD)nCount);
    __int64 nRest = (__int64)(dwAmount % (DWORD)nCount);
    if (nShare < 0)
        nShare = 0;
    if (nRest < 0)
        nRest = 0;

    if (nShare > 0)
    {
        for (int i = 0; i < nCount; ++i)
        {
            CGObjPC* pMember = vecMember[i];
            if (!pMember)
                continue;
            if (pMember == pPC)
                pMember->OffsetGold(nShare + nRest, GOLD_REASON_PARTY_SHARE, 1, 1);
            else
                pMember->OffsetGold(nShare, GOLD_REASON_PARTY_SHARE, 1, 1);
        }
    }
    else
    {
        if ((__int64)dwAmount >= (__int64)nCount)
            BSAssertFail();
        pPC->OffsetGold(nRest, GOLD_REASON_PARTY_SHARE, 1, 1);
    }
    return TRUE;
}

// sub_5BCA60
BOOL CParty::ShareKillExp(CGObjChar* pKiller, CGObjChar* pNPC, DWORD dwDamage, WORD* pwCount)
{
    if (!(m_byType & PARTY_TYPE_8_MEMBERS))
    {
        BSAssertFail();
        return FALSE;
    }

    std::vector<CGObjPC*> vecMember;
    int nLevelSum = 0;

    // The centre of the share: the killer, the NPC without one.
    CGObjChar* pCenter = pKiller ? pKiller : pNPC;
    WORD wBuffer;
    WORD wCenterRegion = *GObj_Cast(pCenter)->GetRegionID(&wBuffer);
    Vector3 vCenter;
    vCenter.x = GObj_Cast(pCenter)->m_WorldContext.m_fX;
    vCenter.y = GObj_Cast(pCenter)->m_WorldContext.m_fY;
    vCenter.z = GObj_Cast(pCenter)->m_WorldContext.m_fZ;
    DWORD dwCenterWorld = WorldOf(pCenter);

    float fBonus = 1.0f;
    int nCountry0 = 0;          // members of country 0
    int nOtherCountry = 0;      // members of another country
    int nMaxLevel = 0;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pMember || pMember->GetLifeState() != 1)
            continue;
        if (dwCenterWorld != WorldOf(pMember))
            continue;

        CGObj* pObj = GObj_Cast(pMember);
        Vector3 vMember;
        vMember.x = pObj->m_WorldContext.m_fX;
        vMember.y = pObj->m_WorldContext.m_fY;
        vMember.z = pObj->m_WorldContext.m_fZ;
        WORD wRegion;
        Vector3 vOffset;
        RegionID::GetOffsetXZ(&vOffset, &vCenter, &vMember, &wCenterRegion,
                           pObj->GetRegionID(&wRegion));
        float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
        if (sqrt((double)fSquare) <= 1000.0)
        {
            if ((int)pMember->GetLevel() > nMaxLevel)
                nMaxLevel = pMember->GetLevel();
            if (pObj->m_pRecord->m_pRefObj->Country)
                ++nOtherCountry;
            else
                ++nCountry0;
            nLevelSum += pMember->GetLevel();
            vecMember.push_back(pMember);
        }
    }

    *pwCount = (WORD)vecMember.size();
    if (nOtherCountry > 0)
    {
        float fCountry0 = (float)((double)nCountry0 * 0.1f);
        fBonus = (float)(1.0 + (double)(nOtherCountry - 1) * 0.2f + fCountry0);
    }
    else if (nCountry0 > 0 && nCountry0 == (int)vecMember.size())
    {
        fBonus = (float)(1.0 + (double)(nCountry0 - 1) * 0.1f);
    }

    float fRate = 1.0f;
    if (pNPC->IsMonster() && pNPC->IsPartySupportMonster())
    {
        int nCount = (int)vecMember.size();
        if (nCount > 0)
        {
            int nAvgLevel = nLevelSum / nCount;
            if (!g_pFormulae)
                BSAssertFail();
            fRate = CFormulae::GetReachedRate(pNPC->GetLevel(), nAvgLevel);
        }
    }

    for (std::vector<CGObjPC*>::iterator it = vecMember.begin(); it != vecMember.end(); ++it)
    {
        CGObjPC* pMember = *it;
        float fShareBonus = fBonus;
        float fLevelRate = (float)((double)pMember->GetLevel() / (double)nLevelSum);
        if (fLevelRate > 0.7 && vecMember.size() >= 3 && nMaxLevel >= 21)
            fShareBonus = (float)(((double)fBonus - 1.0) * 0.5 + 1.0);
        float fExp = (float)((double)fLevelRate * fShareBonus * fRate);
        pMember->GainKillExp(pNPC, dwDamage, fExp, 3);
    }
    return TRUE;
}

// sub_5BCF30
void CParty::GiveHwanPoints(CGObjChar* pTarget, DWORD dwCount)
{
    if (!(m_byType & PARTY_TYPE_8_MEMBERS))
    {
        BSAssertFail();
        return;
    }
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pMember || pMember->GetLifeState() != 1)
            continue;
        DWORD dwMemberWorld = WorldOf(pMember);
        if (WorldOf(pTarget) == dwMemberWorld)
            pMember->AddHwanCount((int)dwCount, (int)GObj_Cast(pTarget)->m_dwGameID);
    }
}

// sub_5BCFF0
void CParty::CollectJobMembersInRange(BYTE byJob, CGObjPC* pPC,
                                      std::vector<CGObjPC*>* pvecMember)
{
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pMember || pMember->GetLifeState() != 1)
            continue;
        DWORD dwMemberWorld = WorldOf(pMember);
        if (WorldOf(pPC) != dwMemberWorld)
            continue;

        CGObj* pObj = GObj_Cast(pMember);
        CGObj* pPCObj = GObj_Cast(pPC);
        Vector3 vMember;
        vMember.x = pObj->m_WorldContext.m_fX;
        vMember.y = pObj->m_WorldContext.m_fY;
        vMember.z = pObj->m_WorldContext.m_fZ;
        Vector3 vPC;
        vPC.x = pPCObj->m_WorldContext.m_fX;
        vPC.y = pPCObj->m_WorldContext.m_fY;
        vPC.z = pPCObj->m_WorldContext.m_fZ;
        WORD awRegion[2];
        const WORD* pMemberRegion = pObj->GetRegionID(&awRegion[0]);
        const WORD* pPCRegion = pPCObj->GetRegionID(&awRegion[1]);
        Vector3 vOffset;
        RegionID::GetOffsetXZ(&vOffset, &vPC, &vMember, pPCRegion, pMemberRegion);
        float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
        if (sqrt((double)fSquare) <= 1000.0 && pMember->GetJobState() == byJob)
            pvecMember->push_back(pMember);
    }
}

// sub_5BD180
BOOL CParty::ShareTradeProfit(__int64* pnProfit, CGObjPC* pPC, __int64 nAmount)
{
    if (!pPC)
        BSAssertFail();

    BYTE byJob = pPC->GetJobState();
    if (byJob == JOB_TRADER)
    {
        std::vector<CGObjPC*> vecTrader;
        CollectJobMembersInRange(JOB_TRADER, pPC, &vecTrader);
        float fTraderRate = (float)((double)(DWORD)(vecTrader.size() - 1) * 0.05f + 1.0);
        __int64 nProfit = (__int64)((double)*pnProfit * fTraderRate);

        std::vector<CGObjPC*> vecHunter;
        CollectJobMembersInRange(JOB_HUNTER, pPC, &vecHunter);
        float fProfit = (float)nProfit;
        __int64 nTrader = (__int64)(4.0 / (double)(DWORD)(vecHunter.size() + 4) * fProfit);
        pPC->OffsetGold(nTrader - *pnProfit + nAmount, GOLD_REASON_TRADE_PROFIT, 1, 0);
        *pnProfit = nProfit;

        DWORD dwHunters = (DWORD)vecHunter.size();
        if (dwHunters)
        {
            float fPart = (float)((double)dwHunters / (double)(DWORD)(dwHunters + 4));
            __int64 nHunter = (__int64)((double)fProfit * fPart * (double)1.05f /
                                        (double)dwHunters);
            for (std::vector<CGObjPC*>::iterator it = vecHunter.begin(); it != vecHunter.end();
                 ++it)
            {
                (*it)->OffsetGold(nHunter, GOLD_REASON_HUNTER_PROFIT, 1, 0);
            }
        }
        return TRUE;
    }
    if (byJob == JOB_THIEF)
    {
        std::vector<CGObjPC*> vecThief;
        CollectJobMembersInRange(JOB_THIEF, pPC, &vecThief);
        float fRate = (float)((double)(DWORD)(vecThief.size() - 1) * 0.05f + 1.0);
        __int64 nShare = (__int64)((double)nAmount * fRate / (double)(DWORD)vecThief.size());
        for (std::vector<CGObjPC*>::iterator it = vecThief.begin(); it != vecThief.end(); ++it)
            (*it)->OffsetGold(nShare, GOLD_REASON_TRADE_PROFIT, 1, 0);
        return TRUE;
    }
    return FALSE;
}

// sub_5BD510
BOOL CParty::ShareTradeExp(CGObjPC* pPC, __int64 nValue)
{
    if (!pPC)
        BSAssertFail();

    BYTE byJob = pPC->GetJobState();
    if (byJob == JOB_TRADER)
    {
        std::vector<CGObjPC*> vecMember;
        CollectJobMembersInRange(JOB_TRADER, pPC, &vecMember);
        if (!g_pFormulae)
            BSAssertFail();
        pPC->OffsetTrijobExp(g_pFormulae->CalcValueByKind(pPC, nValue));

        // The same vector, emptied, collects the hunters.
        vecMember.clear();
        CollectJobMembersInRange(JOB_HUNTER, pPC, &vecMember);
        DWORD dwCount = (DWORD)vecMember.size();
        float fRate = (float)(((double)(DWORD)(dwCount - 1) * 0.05f + 1.0) /
                              (double)(DWORD)(dwCount + 4));
        for (std::vector<CGObjPC*>::iterator it = vecMember.begin(); it != vecMember.end(); ++it)
        {
            CGObjPC* pHunter = *it;
            if (!g_pFormulae)
                BSAssertFail();
            int nExp = g_pFormulae->CalcValueByKind(pHunter, nValue);
            pHunter->OffsetTrijobExp((int)((double)nExp * fRate));
        }
        return TRUE;
    }
    if (byJob == JOB_THIEF)
    {
        std::vector<CGObjPC*> vecThief;
        CollectJobMembersInRange(JOB_THIEF, pPC, &vecThief);
        float fRate = (float)((double)(DWORD)(vecThief.size() - 1) * 0.05f + 1.0);
        if (!g_pFormulae)
            BSAssertFail();
        int nExp = g_pFormulae->CalcValueByKind(pPC, nValue);
        int nShare = (int)((double)nExp * fRate / (double)(DWORD)vecThief.size());
        for (std::vector<CGObjPC*>::iterator it = vecThief.begin(); it != vecThief.end(); ++it)
            (*it)->OffsetTrijobExp(nShare);
        return TRUE;
    }
    return FALSE;
}

// sub_5BD7F0. The members are taken in the target's world within 1000 of the target (a hunter
// killer: only the hunters); each gets CalcLevelValueRate(member, target) * its level / the
// level sum * (1 + 0.05 per other member). The killer's job state is read once.
BOOL CParty::ShareTrijobExp(CGObjPC* pPC, CGObjChar* pTarget)
{
    if (!pPC)
        BSAssertFail();
    if (!pTarget)
        BSAssertFail();
    BYTE byJob = pPC->GetJobState();
    if (byJob == 4)
    {
        BSAssertFail();
        return FALSE;
    }

    std::vector<CGObjPC*> vecMember;
    int nLevelSum = 0;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        CGObjPC* pMember = CGame::FindPCByJID((*it)->m_Info.m_dwID);
        if (!pMember || pMember->GetLifeState() != 1)
            continue;
        DWORD dwTargetWorld = WorldOf(pTarget);
        if (WorldOf(pMember) != dwTargetWorld)
            continue;

        CGObj* pObj = GObj_Cast(pMember);
        CGObj* pTargetObj = GObj_Cast(pTarget);
        Vector3 vMember;
        vMember.x = pObj->m_WorldContext.m_fX;
        vMember.y = pObj->m_WorldContext.m_fY;
        vMember.z = pObj->m_WorldContext.m_fZ;
        Vector3 vTarget;
        vTarget.x = pTargetObj->m_WorldContext.m_fX;
        vTarget.y = pTargetObj->m_WorldContext.m_fY;
        vTarget.z = pTargetObj->m_WorldContext.m_fZ;
        WORD awRegion[2];
        const WORD* pMemberRegion = pObj->GetRegionID(&awRegion[0]);
        const WORD* pTargetRegion = pTargetObj->GetRegionID(&awRegion[1]);
        Vector3 vOffset;
        RegionID::GetOffsetXZ(&vOffset, &vTarget, &vMember, pTargetRegion, pMemberRegion);
        float fSquare = vOffset.y * vOffset.y + vOffset.x * vOffset.x + vOffset.z * vOffset.z;
        if (sqrt((double)fSquare) <= 1000.0)
        {
            if (byJob != JOB_HUNTER || pMember->GetJobState() == JOB_HUNTER)
            {
                nLevelSum += pMember->GetLevel();
                vecMember.push_back(pMember);
            }
        }
    }

    float fRate = (float)((double)(DWORD)(vecMember.size() - 1) * 0.05000000074505806 + 1.0);
    for (std::vector<CGObjPC*>::iterator it = vecMember.begin(); it != vecMember.end(); ++it)
    {
        CGObjPC* pMember = *it;
        float fShare = (float)((double)(int)pMember->GetLevel() / (double)nLevelSum);
        if (!g_pFormulae)
            BSAssertFail();
        int nExp = g_pFormulae->CalcLevelValueRate(pMember, pTarget);
        pMember->OffsetTrijobExp((int)((double)nExp * ((double)fShare * (double)fRate)));
    }
    return TRUE;
}

// sub_5BDC80. Only a party with type bit 1 (the items are shared) and an update with both
// players, the RefObjID (+0x3C), the TypeID (+0x40) and the value (+0x44) set; the value goes as
// a DWORD (3-3-5 except TypeID4 1), a WORD (other 3-3 items) or the BYTE 1.
void CParty::NotifyPickedItem(STORAGE_UPDATE* pUpdate)
{
    if (!(m_byType & 2) || !pUpdate->m_pPC || !pUpdate->m_pPC2 || !pUpdate->m_adwParam[1] ||
        !pUpdate->m_adwParam[2] || !pUpdate->m_adwParam[3])
    {
        return;
    }
    DWORD dwJID = pUpdate->m_pPC->GetJID();
    WORD wTypeID = (WORD)pUpdate->m_adwParam[2];
    CMsg* pMsg = GameMsg_Alloc(0x3068);
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteDword(pUpdate->m_adwParam[1]);
    if (InstanceItem_IsTypeID_3_3_5_Not1(wTypeID))
    {
        pMsg->WriteDword(pUpdate->m_adwParam[3]);
    }
    else if (InstanceItem_IsTypeID(wTypeID, 3))
    {
        WORD wValue = (WORD)pUpdate->m_adwParam[3];
        pMsg->WriteBytes(&wValue, 2);
    }
    else
    {
        BYTE byOne = 1;
        pMsg->WriteBytes(&byOne, 1);
    }
    BroadcastToLocalMember(pMsg, dwJID);
}

// sub_5BE280. The state byte 4 (a matching entry without a party) becomes 3, any other 1.
WORD CPartyManager::InviteToNewParty(CGObjPC* pInviter, CGObjPC* pTarget, BYTE byType)
{
    if (pInviter->m_pParty || pTarget->m_pParty)
        BSAssertFail();
    if (trs_wait_response::Post(2, byType, pTarget, GObj_Cast(pInviter)->m_dwGameID, 0, 0, 0, 0) != 1)
        return 2;
    BYTE* pState = GObj_Cast(pInviter)->m_pLifeState;
    pState[PC_STATE_PARTY] = (BYTE)(2 * (pState[PC_STATE_PARTY] == 4) + 1);
    GObj_Cast(pTarget)->m_pLifeState[PC_STATE_PARTY] = 1;
    return 1;
}

// sub_5BE2F0
WORD CPartyManager::InviteToParty(CGObjPC* pInviter, CGObjPC* pTarget, BYTE byFlags)
{
    if (pTarget->m_pParty)
        BSAssertFail();
    if (trs_wait_response::Post(3, byFlags, pTarget, GObj_Cast(pInviter)->m_dwGameID,
                             pInviter->m_pParty->m_dwID, 0, 0, 0) != 1)
    {
        return 2;
    }
    GObj_Cast(pTarget)->m_pLifeState[PC_STATE_PARTY] = 1;
    return 1;
}

// sub_5BE350. The object IDs of the question (+2C / +30) find the players; the target's party
// state byte must still be 1. Query type 2 (a new party) takes any answer but 0, type 3 (join)
// only 1.
void CPartyManager::OnWaitResponse(trs_wait_response* pJob, BYTE byAnswer)
{
    CGObjPC* pRequester = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwRequester);
    CGObjPC* pTarget = (CGObjPC*)CGame::FindObjectByID(pJob->m_dwTarget);
    switch (pJob->m_byQueryType)
    {
    case 2:
        if (!pRequester)
            SendCreateFailed(pJob, 0x2C0E, 0);
        else if (!pTarget)
            SendCreateFailed(pJob, 3, 0);
        else if (GObj_Cast(pTarget)->m_pLifeState[PC_STATE_PARTY] != 1)
            SendCreateFailed(pJob, 2, 0);
        else if (!byAnswer)
            SendCreateFailed(pJob, 0x2C0C, 0);
        else if (PostPartyJob(0, pRequester, pJob, pTarget) != 1)
            SendCreateFailed(pJob, 2, 0);
        return;
    case 3:
        if (!pRequester)
            SendJoinFailed(pJob, 0x2C0E, 0);
        else if (!pTarget)
            SendJoinFailed(pJob, 3, 0);
        else if (GObj_Cast(pTarget)->m_pLifeState[PC_STATE_PARTY] != 1)
            SendJoinFailed(pJob, 2, 0);
        else if (byAnswer != 1)
            SendJoinFailed(pJob, 0x2C17, 0);
        else if (PostPartyJob(2, pRequester, pJob, pTarget) != 1)
            SendJoinFailed(pJob, 2, 0);
        return;
    default:
        BSAssertFail();
        return;
    }
}

// sub_5BE490
int CPartyManager::SendLeaveRequest(CParty* pParty, DWORD dwJID, BYTE byReason)
{
    CMsg* pMsg = NewShardMsg(3);
    DWORD dwPartyID = pParty->m_dwID;
    pMsg->WriteDword(dwPartyID);
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteBytes(&byReason, 1);
    return CMainProcess::SendToShardManager(pMsg);
}

// sub_5BE1A0 (JID in ebx; party, mode pushed; CGObjPC's leave / kick, the callers assert the
// manager): a member of the party leaves it: mode 1 clears the DungeonKeyID of the instance
// record the player entered last (sub_449160, column 2), which becomes the active one and is
// backed up (0x200); modes 2 / 4 go to the shard manager (SendLeaveRequest). Then the JID
// leaves the shares and an online player gets slot 10 of his game world (kind 1). A NULL party
// is asserted.
void CPartyManager::RemoveMember(DWORD dwJID, CParty* pParty, BYTE byMode)
{
    if (!pParty)
    {
        BSAssertFail();
        return;
    }
    if (!pParty->GetMemberByJID(dwJID))
        return;
    if (byMode == 1)
    {
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (pPC)
        {
            CCharInstanceGameWorldData* pData = pPC->m_WorldContext.FindLastEnteredInstanceData();
            if (pData)
            {
                DBRecord_SetColumn(pData, CCharInstanceGameWorldData::s_TableInfo,
                                   pData->DungeonKeyID, 0, 2);
                pPC->m_WorldContext.m_pActiveData = pData;
                pPC->BackupData(0x200, 0);
            }
        }
    }
    else if (byMode == 2 || byMode == 4)
    {
        SendLeaveRequest(pParty, dwJID, byMode);
    }
    pParty->RemoveMemberFromShares(dwJID);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC)
    {
        CGameWorldMgr* pWorldMgr = GetSingleton_CGameWorldMgr();
        GOBJ_POSITION pos;
        pWorldMgr->Sub5F7400(*(DWORD*)pPC->GetWorldID(&pos), 1, (DWORD_PTR)pPC);
    }
}

// sub_5BEAC0 (job in eax, error in ecx; trs_wait_response::Fail with query types 2 / 3,
// trs_sm_partyjob's timeout / failure; the manager is only asserted by the callers): the failed
// party transaction answers the players by its opcode and query type: 0x3080 (the question)
// with type 2 / 3: SendCreateFailed / SendJoinFailed of kind 0; 0xB866 (the shard manager's
// job) with type 0 / 2: kind 1; types 10 .. 13: SendJobErrorB069 .. B06C. Any other pair asserts.
void CPartyManager::OnTrsFailed(trs_wait_response* pJob, WORD wError)
{
    if (pJob->m_wOpcode == 0x3080)
    {
        if (pJob->m_byQueryType == 2)
            SendCreateFailed(pJob, wError, 0);
        else if (pJob->m_byQueryType == 3)
            SendJoinFailed(pJob, wError, 0);
        else
            BSAssertFail();
        return;
    }
    if (pJob->m_wOpcode != 0xB866)
    {
        BSAssertFail();
        return;
    }
    switch (pJob->m_byQueryType)
    {
    case 0:
        SendCreateFailed(pJob, wError, 1);
        break;
    case 2:
        SendJoinFailed(pJob, wError, 1);
        break;
    case 10:
        SendJobErrorB069(pJob, wError);
        break;
    case 11:
        SendJobErrorB06A(pJob, wError);
        break;
    case 12:
        SendJobErrorB06B(pJob, wError);
        break;
    case 13:
        SendJobErrorB06C(pJob, wError);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_5BE4F0. The binary writes through the NULL result of a failed operator new. Kind 0 owns
// the job by the requester, kind 2 by the target.
int CPartyManager::PostPartyJob(BYTE byKind, CGObjPC* pRequester, trs_wait_response* pQuestion,
                                CGObjPC* pTarget)
{
    if (!pRequester || !pTarget)
        BSAssertFail();
    CGObjPC* pOwner = byKind ? pTarget : pRequester;
    trs_sm_partyjob* pJob = new trs_sm_partyjob(GObj_Cast(pOwner)->m_dwGameID);
    pJob->m_byQueryType = byKind;
    pJob->m_dwRequester = pRequester->GetJID();
    pJob->m_dwTarget = pTarget->GetJID();
    pJob->m_dwParam1 = pQuestion->m_dwParam1;
    switch (byKind)
    {
    case 0:
    {
        sPartyMember* pMember = new sPartyMember;
        pMember->FillFromPC(pRequester);
        pJob->m_dwParam2 = (DWORD_PTR)pMember;
        pMember = new sPartyMember;
        pMember->FillFromPC(pTarget);
        pJob->m_dwParam3 = (DWORD_PTR)pMember;
        break;
    }
    case 2:
        pJob->m_dwSubjectID = pQuestion->m_dwSubjectID;
        break;
    default:
        BSAssertFail();
        break;
    }
    int nResult = GetSingleton_COverlappedJobMgr()->Start(pJob);
    if (nResult != 1)
    {
        pJob->OnFailure(2);
        delete pJob;
        return 0;
    }
    return nResult;
}

// ---------------------------------------------------------------------------------------------
// Chunk 50

namespace
{

// 0xCE2EF8: the agent message of the party broadcasts.
CAgentMsg s_PartyAgentMsg;

}  // namespace

// sub_5BB770
LONG CParty::BroadcastToLocalMember(CMsg* pMsg, DWORD dwExceptJID)
{
    s_PartyAgentMsg.Reset();
    int nCount = 0;
    PartyMemberList::iterator it = m_listMember.begin();
    while (it != m_listMember.end())
    {
        sPartyMember* pMember = *it;
        if (!pMember)
        {
            LogPrintf(0x2000000, "Party::BroadcastToLocalMember(), Member pointer is NULL!!");
            it = m_listMember.erase(it);
            continue;
        }
        ++it;
        if (dwExceptJID && pMember->m_Info.m_dwID == dwExceptJID)
            continue;
        CGObjPC* pPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
        if (!pPC)
            continue;
        if (pPC->GetClientContext())
        {
            s_PartyAgentMsg.AddTargetClient(pPC->GetClientContext());
            ++nCount;
        }
        else
        {
            LogPrintf(0x2000001,
                      "CParty::BroadcastToLocalMember() - Cant get client context from PC!!!");
        }
    }
    if (nCount > 0)
        s_PartyAgentMsg.Send(pMsg);
    pMsg->SkipRemaining();
    return g_pBSNet->ReleaseMsg(pMsg);
}

// GetMemberByJID (0x5BC5B0)
sPartyMember* CParty::GetMemberByJID(DWORD dwJID)
{
    PartyMemberList::iterator it = m_listMember.begin();
    while (it != m_listMember.end())
    {
        sPartyMember* pMember = *it;
        if (pMember)
        {
            if (pMember->m_Info.m_dwID == dwJID)
                return pMember;
            ++it;
        }
        else
        {
            LogPrintf(0x2000000,
                      "GetMemberByJID() Can't find member!! cant' get member pointer!!");
            it = m_listMember.erase(it);
        }
    }
    return NULL;
}

// sub_5B9E00. The overlapped job manager is only asserted. The 4 bytes of slot 5 (world and
// region), the region (+0x84) and the position (+0x88) of the place are written as they are.
BOOL CGObjPC::RequestGuildRecall()
{
    GetSingleton_COverlappedJobMgr();
    CMsg* pMsg = Transaction_NewMsg7C00(GetJID(), 0x7030);
    if (!pMsg)
    {
        BSAssertFail();
        return FALSE;
    }
    GOBJ_POSITION pos;
    pMsg->WriteBytes(GetWorldID(&pos), 4);
    GOBJ_PLACE& place = GetPlace();
    pMsg->WriteBytes(&place.wRegionID, 2);
    pMsg->WriteBytes(&place.pos, 12);
    const BYTE* pItem = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string("ITEM_ETC_GUILD_RECALL"));
    if (!pItem)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return FALSE;
    }
    DWORD dwSeconds = (DWORD)(static_cast<const RefObjItem*>((const RefObjCommonRow*)pItem)
                                  ->Params[1].Param / 1000);
    pMsg->WriteBytes(&dwSeconds, 4);
    CMainProcess::SendToShardManager(pMsg);
    return TRUE;
}

// sub_5B9F70 (__thiscall player, JID pushed; CGObjPC's call of a party member, the call user
// manager asserted by the caller): the transaction message 0x751A (Transaction_NewMsg7C00 with
// the player's JID) {the JID, the player's world and layer, a random start position of the
// world (region, the integer position as floats), 5} to the shard manager. 1; 0 (asserted)
// without the message, the world or a start position.
BOOL CGObjPC::RequestUserRecall(DWORD dwJID)
{
    GetSingleton_COverlappedJobMgr();
    CMsg* pMsg = Transaction_NewMsg7C00(GetJID(), 0x751A);
    if (!pMsg)
    {
        BSAssertFail();
        return FALSE;
    }
    pMsg->WriteBytes(&dwJID, 4);
    DWORD dwWorld = MAKELONG(m_WorldContext.m_wWorldID, m_WorldContext.m_wLayerID);
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)dwWorld);
    if (!pWorld)
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return FALSE;
    }
    std::vector<RefInstanceWorldStartPosData*> vecStartPos(pWorld->m_vecStartPos);
    if (vecStartPos.empty())
    {
        BSAssertFail();
        g_pBSNet->ReleaseMsg(pMsg);
        return FALSE;
    }
    DWORD dwIndex = (DWORD)rand() % (DWORD)vecStartPos.size();
    pMsg->WriteBytes(&dwWorld, 4);
    pMsg->WriteBytes(&vecStartPos.at(dwIndex)->RegionID, 2);
    float fValue = (float)vecStartPos.at(dwIndex)->PosX;
    pMsg->WriteBytes(&fValue, 4);
    fValue = (float)vecStartPos.at(dwIndex)->PosY;
    pMsg->WriteBytes(&fValue, 4);
    fValue = (float)vecStartPos.at(dwIndex)->PosZ;
    pMsg->WriteBytes(&fValue, 4);
    DWORD dwFive = 5;
    pMsg->WriteBytes(&dwFive, 4);
    CMainProcess::SendToShardManager(pMsg);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Chunk 66: the party members, the party loads and the answers of the shard manager
// (0x5BAD90 .. 0x5BFC50)

namespace
{

const WORD MSG_PARTY_CREATE_ACK         = 0xB060;   // the party exists (the master)

const WORD MSG_PARTY_JOIN_ACK           = 0xB067;   // the party exists (the other members)

const BYTE PARTY_UPDATE_LEAVE           = 3;

const BYTE PARTY_UPDATE_MASTER          = 9;

// The kinds of the shard manager's 0x3864 sent by the game server.
const BYTE PARTY_SHARD_ABORT_CREATE     = 3;

const BYTE PARTY_SHARD_MEMBER_INFO      = 6;

const BYTE PARTY_SHARD_MATCHING_ABORT   = 12;

// The answer {1, JID of the player} of a party the player is in now.
void SendPartyJoinedTo(CGObjPC* pPC, WORD wOpcode)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(wOpcode);
    DWORD dwJID = pPC->GetJID();
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&dwJID, 4);
    pPC->SendMsgToPeer(pMsg);
}

// The answer {1, ...} of a matching job (query types 10 .. 13).
CMsg* NewMatchingAnswer(CGObjPC* pPC, WORD wOpcode)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(wOpcode);
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    return pMsg;
}

// The matching job of a requester that is gone: 0x3864 {12, subject ID} to the shard manager.
void SendMatchingAbort(trs_sm_partyjob* pJob)
{
    CMsg* pMsg = CPartyManager::NewShardMsg(PARTY_SHARD_MATCHING_ABORT);
    pMsg->WriteDword(pJob->m_dwSubjectID);
    CMainProcess::SendToShardManager(pMsg);
}

}  // namespace

// sub_5BAD90
sPartyMember::~sPartyMember()
{
    if (g_pGame)
    {
        if (m_Info.m_dwID)
        {
            CGObjPC* pPC = CGame::FindPCByJID(m_Info.m_dwID);
            if (pPC)
            {
                pPC->SetParty(NULL);
                pPC->m_dwPartyMatchingID = 0;
            }
        }
        m_dw00 = 0;
    }
}

// sub_5BAE80. The HP / MP tenths are truncated doubles; the guild name comes from slot 94.
void sPartyMember::FillFromPC(CGObjPC* pPC)
{
    if (!pPC)
        return;
    m_Info.m_dwID = pPC->GetJID();
    if (pPC->GetJobState() == 4)
    {
        const char* pszName = pPC->GetCharName();
        m_Info.m_strName.assign(pszName, strlen(pszName));
        if (!m_Info.m_strName.size())
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Party Matching Data was in trouble!! (CharName)");
        }
    }
    else
    {
        const char* pszName = pPC->GetNickName();
        m_Info.m_strName.assign(pszName, strlen(pszName));
        if (!m_Info.m_strName.size())
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Party Matching Data was in trouble!! (NickName) CharName - %s",
                      pPC->GetCharName());
        }
    }
    m_Info.m_bPartyType = pPC->GetJobState();
    pPC->GetGuildName(&m_Info.m_strGuildName);
    m_Info.m_dwRefObjID = pPC->GetRefObjID();
    m_Info.m_bLevel = pPC->GetLevel();
    int nCurHP = pPC->GetCurHP();
    int nHP = (int)((double)nCurHP / (double)pPC->GetMaxHP() * 10.0);
    m_Info.m_bHPMP ^= (m_Info.m_bHPMP ^ (BYTE)nHP) & 0x0F;
    int nCurMP = pPC->GetCurMP();
    int nMaxMP = pPC->GetMaxMP();
    BYTE byHP = m_Info.m_bHPMP & 0x0F;
    int nMP = (int)((double)nCurMP / (double)nMaxMP * 10.0);
    m_Info.m_bHPMP = (BYTE)(byHP | (nMP << 4));
    CGObj* pObj = GObj_Cast(pPC);
    m_Info.m_wRegion = (short)pObj->m_WorldContext.m_wRegionID;
    m_Info.m_dwX = (DWORD)(int)pObj->m_WorldContext.m_fX;
    m_Info.m_dwY = (DWORD)(int)pObj->m_WorldContext.m_fY;
    m_Info.m_dwZ = (DWORD)(int)pObj->m_WorldContext.m_fZ;
    m_Info.m_dwAngle = WorldOf(pPC);
    pPC->m_SkillBlock.GetTopMasteries(&m_Info.m_dwMastery1, &m_Info.m_dwMastery2);
}

// sub_5BB340
int CParty::Init(DWORD_PTR dwID, BYTE byType, DWORD dwMasterJID)
{
    m_dwID = (DWORD)dwID;
    m_byType = byType;
    m_dwMasterJID = dwMasterJID;
    return 1;
}

// sub_5BB360. The member allocation is not checked (a NULL member would be read into).
int CParty::LoadFromMsg(CMsg* pMsg, DWORD dwID)
{
    m_dwID = (DWORD)dwID;
    *pMsg >> m_dwMasterJID;
    *pMsg >> m_byType;
    int nCount = pMsg->ReadForwardOnly<BYTE>();
    for (int i = 0; i < nCount; ++i)
    {
        sPartyMember* pMember = new sPartyMember;
        pMember->ReadInfo(pMsg);
        if (AddMember(pMember) != 1)
        {
            BSAssertFail();
            delete pMember;
            return 0;
        }
    }
    return 1;
}

// sub_5BB460
int CParty::LoadFromMatchingMsg(CMsg* pMsg, DWORD dwID)
{
    m_dwID = (DWORD)dwID;
    *pMsg >> m_dwMasterJID;
    *pMsg >> m_byType;
    int nCount = pMsg->ReadForwardOnly<BYTE>();
    for (int i = 0; i < nCount; ++i)
    {
        sPartyMember* pMember = new sPartyMember;
        pMember->ReadInfo(pMsg);
        CGObjPC* pPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
        if (pPC)
        {
            SendPartyJoinedTo(pPC, pMember->m_Info.m_dwID == m_dwMasterJID ? MSG_PARTY_CREATE_ACK
                                                                          : MSG_PARTY_JOIN_ACK);
        }
        if (AddMember(pMember) != 1)
        {
            BSAssertFail();
            delete pMember;
            return 0;
        }
    }
    return 1;
}

// sub_5BC390. The instance record's dungeon key is cleared through the column setter (group 2,
// asserted when the table is not ready), as in CPartyManager::DismissParty.
int CParty::RemoveMember(DWORD dwJID, BYTE byReason)
{
    if (m_listMember.empty())
        return 1;
    BOOL bMaster = dwJID == m_dwMasterJID;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        sPartyMember* pMember = *it;
        if (pMember->m_Info.m_dwID != dwJID)
            continue;
        CMsg* pMsg = GameMsg_Alloc(MSG_PARTY_UPDATE);
        BYTE byKind = PARTY_UPDATE_LEAVE;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwJID, 4);
        pMsg->WriteBytes(&byReason, 1);
        BroadcastToLocalMember(pMsg, 0);
        CallMembersSlot419(3, dwJID);
        for (std::list<void*>::iterator itOther = m_list20.begin(); itOther != m_list20.end();
             ++itOther)
        {
            if (((sPartyMember*)*itOther)->m_Info.m_dwID == dwJID)
            {
                if (pMember != (sPartyMember*)*itOther)
                    BSAssertFail();
                m_list20.erase(itOther);
                break;
            }
        }
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (pPC)
        {
            CCharInstanceGameWorldData* pData =
                pPC->m_WorldContext.FindLastEnteredInstanceData();
            if (pData)
            {
                DBRecord_SetColumn(pData, CCharInstanceGameWorldData::s_TableInfo,
                                   pData->DungeonKeyID, 0, 2);
                pPC->m_WorldContext.m_pActiveData = pData;
                pPC->BackupData(0x200, 0);
            }
        }
        delete pMember;
        m_listMember.erase(it);
        break;
    }
    if (bMaster && !m_listMember.empty())
    {
        m_dwMasterJID = m_listMember.front()->m_Info.m_dwID;
        CMsg* pMsg = GameMsg_Alloc(MSG_PARTY_UPDATE);
        BYTE byKind = PARTY_UPDATE_MASTER;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&m_dwMasterJID, 4);
        BroadcastToLocalMember(pMsg, 0);
        CallMembersSlot419(9, m_dwMasterJID);
    }
    if (!m_listMember.empty())
        CountMembers();
    return 1;
}

// sub_5BC730
void CParty::SendMemberInfoToShard(CGObjPC* pPC, BYTE byFlags)
{
    if (pPC->IsPC() != 1)
        BSAssertFail();
    sPartyMember* pMember = GetMemberByJID(pPC->GetJID());
    if (!pMember)
        return;
    BYTE byMask = pMember->UpdateInfo(pPC, byFlags);
    if (!byMask)
        return;
    CMsg* pMsg = CPartyManager::NewShardMsg(PARTY_SHARD_MEMBER_INFO);
    DWORD dwJID = pPC->GetJID();
    DWORD dwPartyID = m_dwID;
    pMsg->WriteDword(dwPartyID);
    pMsg->WriteBytes(&dwJID, 4);
    pMember->m_Info.Write(pMsg, byMask);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5BDF50
CMsg* CPartyManager::NewShardMsg(BYTE byKind)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(MSG_PARTY_UPDATE);
    pMsg->WriteBytes(&byKind, 1);
    return pMsg;
}

// sub_5BE680
void CPartyManager::OnJobResult(trs_sm_partyjob* pJob)
{
    switch (pJob->m_byQueryType)
    {
    case 0:
        OnCreateJobResult(pJob);
        break;
    case 2:
        OnJoinJobResult(pJob);
        break;
    case 10:
        OnMatchingRegistered(pJob);
        break;
    case 11:
        OnMatchingChanged(pJob);
        break;
    case 12:
        OnMatchingDeleted(pJob);
        break;
    case 13:
        OnMatchingListed(pJob);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_5BE710
void CPartyManager::OnCreateJobResult(trs_sm_partyjob* pJob)
{
    DWORD_PTR dwPartyID = pJob->m_dwSubjectID;
    if (!dwPartyID || m_hashParty.find((DWORD)dwPartyID) != m_hashParty.end())
        BSAssertFail();
    CGObjPC* pRequester = CGame::FindPCByJID(pJob->m_dwRequester);
    CGObjPC* pTarget = CGame::FindPCByJID(pJob->m_dwTarget);
    if (pJob->m_dwParam2 && pJob->m_dwParam3 && pRequester && pTarget)
    {
        CParty* pParty = PoolObject_Alloc<CParty>();                    // sub_5BB2C0
        pParty->Init(dwPartyID, (BYTE)pJob->m_dwParam1, pJob->m_dwRequester);
        SendPartyJoinedTo(pRequester, MSG_PARTY_CREATE_ACK);
        if (!pJob->m_dwParam2)
            BSAssertFail();
        if (pParty->AddMember((sPartyMember*)pJob->m_dwParam2) != 1)
            BSAssertFail();
        SendPartyJoinedTo(pTarget, MSG_PARTY_JOIN_ACK);
        if (!pJob->m_dwParam3)
            BSAssertFail();
        if (pParty->AddMember((sPartyMember*)pJob->m_dwParam3) != 1)
            BSAssertFail();
        pJob->m_dwParam3 = 0;
        pJob->m_dwParam2 = 0;
        m_hashParty.insert(PartyHashMap::value_type(dwPartyID, pParty));
        return;
    }
    CMsg* pMsg = NewShardMsg(PARTY_SHARD_ABORT_CREATE);
    BYTE byOne = 1;
    pMsg->WriteDword(dwPartyID);
    pMsg->WriteBytes(&pJob->m_dwRequester, 4);
    pMsg->WriteBytes(&byOne, 1);
    CMainProcess::SendToShardManager(pMsg);
}

// sub_5BE940
void CPartyManager::OnJoinJobResult(trs_sm_partyjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwTarget);
    if (pPC)
        SendPartyJoinedTo(pPC, MSG_PARTY_JOIN_ACK);
}

// sub_5BF7D0
void CPartyManager::OnMatchingRegistered(trs_sm_partyjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        SendMatchingAbort(pJob);
        return;
    }
    CMsg* pMsg = NewMatchingAnswer(pPC, 0xB069);
    pJob->m_Entry.WriteToMsg(pMsg);
    pPC->SendMsgToPeer(pMsg);
    if (!pPC->m_pParty)
        GObj_Cast(pPC)->m_pLifeState[PC_STATE_PARTY] = 4;
    pPC->m_dwPartyMatchingID = pJob->m_Entry.m_dwID;
}

// sub_5BF870
void CPartyManager::OnMatchingChanged(trs_sm_partyjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
    {
        SendMatchingAbort(pJob);
        return;
    }
    CMsg* pMsg = NewMatchingAnswer(pPC, 0xB06A);
    pJob->m_Entry.WriteToMsg(pMsg);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5BF900
void CPartyManager::OnMatchingDeleted(trs_sm_partyjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg = NewMatchingAnswer(pPC, 0xB06B);
    pMsg->WriteDword(pJob->m_dwSubjectID);
    pPC->SendMsgToPeer(pMsg);
    if (!pPC->m_pParty)
        GObj_Cast(pPC)->m_pLifeState[PC_STATE_PARTY] = 0;
    pPC->m_dwPartyMatchingID = 0;
}

// sub_5BF980
void CPartyManager::OnMatchingListed(trs_sm_partyjob* pJob)
{
    CGObjPC* pPC = CGame::FindPCByJID(pJob->m_dwRequester);
    if (!pPC)
        return;
    CMsg* pMsg = NewMatchingAnswer(pPC, 0xB06C);
    pMsg->CopyPayloadFrom(&pJob->m_Msg, 1);
    pPC->SendMsgToPeer(pMsg);
}

// sub_5BED20
void CPartyManager::OnMemberJoined(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
        return;
    sPartyMember* pMember = new sPartyMember;
    pMember->ReadInfo(pMsg);
    if (pParty->AddMember(pMember) != 1)
        delete pMember;
}

// sub_5BEEA0
void CPartyManager::OnMemberLeft(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
        return;
    DWORD dwJID;
    BYTE byReason;
    *pMsg >> dwJID;
    *pMsg >> byReason;
    if (byReason == 3)
        BSAssertFail();
    pParty->RemoveMember(dwJID, byReason);
}

// sub_5BF0E0
void CPartyManager::OnPartyCreated(CMsg* pMsg)
{
    DWORD dwPartyID = pMsg->ReadForwardOnly<DWORD>();
    if (!dwPartyID)
    {
        BSAssertFail();
        return;
    }
    if (FindParty(dwPartyID))
        return;
    CParty* pParty = PoolObject_Alloc<CParty>();                        // sub_5BB2C0
    pParty->LoadFromMsg(pMsg, dwPartyID);
    m_hashParty.insert(PartyHashMap::value_type(dwPartyID, pParty));
}

// sub_5BFBE0
void CPartyManager::OnMatchingPartyCreated(CMsg* pMsg)
{
    DWORD dwPartyID = pMsg->ReadForwardOnly<DWORD>();
    if (!dwPartyID)
    {
        BSAssertFail();
        return;
    }
    if (FindParty(dwPartyID))
        return;
    CParty* pParty = PoolObject_Alloc<CParty>();                        // sub_5BB2C0
    pParty->LoadFromMatchingMsg(pMsg, dwPartyID);
    m_hashParty.insert(PartyHashMap::value_type(dwPartyID, pParty));
}

// sub_5BFC50. The member allocation is not checked.
void CPartyManager::OnMatchingMemberJoined(CMsg* pMsg)
{
    DWORD dwPartyID;
    *pMsg >> dwPartyID;
    CParty* pParty = FindParty(dwPartyID);
    if (!pParty)
        return;
    sPartyMember* pMember = new sPartyMember;
    pMember->ReadInfo(pMsg);
    CGObjPC* pPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
    if (pPC)
        SendPartyJoinedTo(pPC, MSG_PARTY_JOIN_ACK);
    if (pParty->AddMember(pMember) != 1)
        delete pMember;
}

// sub_5BEB80
WORD CPartyManager::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 1:
        OnDismiss(pMsg);
        break;
    case 2:
        OnMemberJoined(pMsg);
        break;
    case 3:
        OnMemberLeft(pMsg);
        break;
    case 6:
        OnMemberInfo(pMsg);
        break;
    case 7:
        OnChat(pMsg);
        break;
    case 8:
        OnPartyCreated(pMsg);
        break;
    case 15:
        OnMatchingPartyCreated(pMsg);
        break;
    case 16:
        OnMatchingMemberJoined(pMsg);
        break;
    case 17:
        OnMatchingJoinAnswer(pMsg);
        break;
    case 18:
        OnMatchingIDChanged(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
    pMsg->SkipRemaining();
    return pMsg->m_wReadPos;
}

// ---------------------------------------------------------------------------------------------
// Chunk 86: the party matching requests of a player

// sub_5BF1F0
BYTE CPartyManager::SendMatchingJoin(CGObjPC* pPC, sPartyInfo* pInfo)
{
    GetSingleton_COverlappedJobMgr();
    CMsg* pMsg = Transaction_NewMsg7C00(pPC->GetJID(), 0x706D);
    if (pInfo->m_Member.m_bPartyType != 4)
        pInfo->m_Member.m_strGuildName.clear();
    pInfo->Write(pMsg);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_5BF2A0. The binary would write through the NULL result of a failed operator new.
WORD CPartyManager::SendMatchingJob(CMsg* pMsg, CGObjPC* pPC, BYTE byQueryType)
{
    if (!pPC)
        BSAssertFail();
    trs_sm_partyjob* pJob = new trs_sm_partyjob(pPC->m_dwGameID);
    pJob->m_byQueryType = byQueryType;
    pJob->m_dwRequester = pPC->GetJID();
    pJob->m_dwTarget = 0;
    pJob->m_dwParam1 = 0;
    WORD wResult = 1;
    switch (byQueryType)
    {
    case 10:
        pJob->m_Entry.ReadFromMsg(pMsg);
        pJob->m_Entry.m_dwPartyID = pPC->GetPartyID();
        if (!PartyMatch_IsJoinAllowed(pPC->GetJobState(), pJob->m_Entry.m_byPurpose))
            wResult = 0x2C23;
        if (!pPC->GetPartyID())
            pJob->m_strText = pPC->GetNickName();
        if (wResult != 1)
        {
            delete pJob;
            return wResult;
        }
        break;
    case 11:
        pJob->m_Entry.ReadFromMsg(pMsg);
        pJob->m_dwSubjectID = pJob->m_Entry.m_dwID;
        pJob->m_Entry.m_dwPartyID = pPC->GetPartyID();
        if (!PartyMatch_IsJoinAllowed(pPC->GetJobState(), pJob->m_Entry.m_byPurpose))
        {
            delete pJob;
            return 0x2C23;
        }
        break;
    case 12:
        pMsg->ReadDword(pJob->m_dwSubjectID);
        break;
    case 13:
        // The page byte is read into the query type parameter, as in the binary.
        *pMsg >> byQueryType;
        pJob->m_dwParam1 = byQueryType;
        pJob->m_dwSubjectID = pPC->GetJID();
        break;
    default:
        BSAssertFail();
        break;
    }
    if (GetSingleton_COverlappedJobMgr()->Start(pJob) == 1)
        return 1;
    pJob->OnFailure(2);
    delete pJob;
    return 2;
}

// sub_5BF4D0
WORD CPartyManager::RequestMatchingRegister(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckPartyMatchingForm();
    if (wResult == 1)
        return SendMatchingJob(pMsg, pPC, 10);
    return wResult;
}

// sub_5BF500
WORD CPartyManager::RequestMatchingChange(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckPartyMatchingMaster();
    if (wResult == 1)
        return SendMatchingJob(pMsg, pPC, 11);
    return wResult;
}

// sub_5BF530
WORD CPartyManager::RequestMatchingDelete(CGObjPC* pPC, CMsg* pMsg)
{
    WORD wResult = pPC->CheckPartyMatchingEntry();
    if (wResult == 1)
        return SendMatchingJob(pMsg, pPC, 12);
    return wResult;
}

// sub_5BF560
WORD CPartyManager::RequestMatchingList(CMsg* pMsg, CGObjPC* pPC)
{
    return SendMatchingJob(pMsg, pPC, 13);
}

// sub_5BF570. The request's destructor is sub_5BF6F0 (the implicit ~sPartyInfo).
WORD CPartyManager::RequestMatchingJoin(CMsg* pMsg, CGObjPC* pPC)
{
    WORD wResult = pPC->CheckPartyMatchingJoin();
    if (wResult != 1)
        return wResult;
    sPartyMember member;
    member.FillFromPC(pPC);
    sPartyInfo info;
    *pMsg >> info.m_dwPartyID;
    pPC->m_SkillBlock.GetTopMasteries(&info.m_dw04, &info.m_dw08);
    info.m_bSetting = pPC->GetJobState();
    PartyMemberInfo_Copy(&info.m_Member, &member.m_Info);
    member.Clear();
    if (!SendMatchingJoin(pPC, &info))
        return 2;
    pPC->m_pLifeState[PC_STATE_PARTY] = 1;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The pool of the parties

// sub_5C09E0
CChunkAllocatorST<CParty> CParty::s_Pool(NULL, 0, 500, "CParty");

// CParty::vf00
void CParty::Release()
{
    if (!m_bInUse)
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]", "CParty");
        BSAssertFail();
        return;
    }
    m_bInUse = 0;
    ResetForPool();
    s_Pool.Free(this);
}

// sub_5BAA60 (inlined in the pool's sub_5C1DD0): the binary clears type, master JID and ID
// before and after the lists and the share map (sub_5BFE20) are built.
CParty::CParty()
{
    m_byType = 0;
    m_dwMasterJID = 0;
    m_dwID = 0;
    m_byType = 0;
    m_dwMasterJID = 0;
    m_dwID = 0;
    m_dwMaxLevel = 0;
    m_dwAvgLevel = 0;
}

// CParty::dtor
CParty::~CParty()
{
    ResetForPool();
}

// sub_5BABA0. The binary checks the iterators (_Xran).
void CParty::ResetForPool()
{
    m_byType = 0;
    m_dwMasterJID = 0;
    m_dwID = 0;
    for (PartyMemberList::iterator it = m_listMember.begin(); it != m_listMember.end(); ++it)
    {
        sPartyMember* pMember = *it;
        if (pMember)
            delete pMember;
    }
    m_listMember.clear();
    m_list20.clear();
    m_dwMaxLevel = 0;
    m_dwAvgLevel = 0;
}
