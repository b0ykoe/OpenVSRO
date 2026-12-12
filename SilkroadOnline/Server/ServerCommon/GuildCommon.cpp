#include "ServerCommon/GuildCommon.h"

#include "BSLib/ChunkAllocator.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerFramework/ServerDataExtern.h"

const DWORD g_adwGuildMemberLimit[5] = { 15, 20, 25, 35, 50 };

const DWORD g_adwGuildWarVictoryPoint[8] =
{
    0, 5000, 10000, 50000, 100000, 150000, 250000, 300000
};

CChunkAllocatorST<GuildMember> GuildMember::s_Pool;

// ---------------------------------------------------------------------------------------------
// Record serialisation

void CInstanceGuildMember::WriteToMsg(CMsg* pMsg) const
{
    pMsg->WriteBytes(&CharID, 4);
    *pMsg << CharName.c_str();
    pMsg->WriteBytes(&MemberClass, 1);
    pMsg->WriteBytes(&CharLevel, 1);
    pMsg->WriteBytes(&GP_Donation, 4);
    pMsg->WriteBytes(&Permission, 4);
    pMsg->WriteBytes(&Contribution, 4);
    pMsg->WriteBytes(&GuildWarKill, 4);
    pMsg->WriteBytes(&GuildWarKilled, 4);
    *pMsg << Nickname.c_str();
    pMsg->WriteBytes(&RefObjID, 4);
    pMsg->WriteBytes(&SiegeAuthority, 1);
}

void CInstanceGuildMember::Serialize(CByteStream* pStream) const
{
    pStream->Write<DWORD>(CharID);
    pStream->WriteString(CharName.c_str());
    pStream->Write<BYTE>(MemberClass);
    pStream->Write<BYTE>(CharLevel);
    pStream->Write<DWORD>(GP_Donation);
    pStream->Write<DWORD>(Permission);
    pStream->Write<DWORD>(Contribution);
    pStream->Write<DWORD>(GuildWarKill);
    pStream->Write<DWORD>(GuildWarKilled);
    pStream->WriteString(Nickname.c_str());
    pStream->Write<DWORD>(RefObjID);
    pStream->Write<BYTE>(SiegeAuthority);
}

void CInstanceGuild::Serialize(CByteStream* pStream, BYTE byMask) const
{
    if (byMask & 0x01)
        pStream->Write<DWORD>(ID);
    if (byMask & 0x02)
        pStream->WriteString(Name.c_str());
    if (byMask & 0x04)
        pStream->Write<BYTE>(Lvl);
    if (byMask & 0x08)
        pStream->Write<DWORD>(GatheredSP);
    if (byMask & 0x10)
    {
        pStream->WriteString(MasterCommentTitle.c_str());
        pStream->WriteString(MasterComment.c_str());
    }
    if (byMask & 0x20)
        pStream->Write<DWORD>(CurCrestRev);
    if (byMask & 0x40)
        pStream->Write<BYTE>(MercenaryAttr);
}

void CInstanceGuild::WriteToMsg(CMsg* pMsg, BYTE byMask) const
{
    if (byMask & 0x01)
        pMsg->WriteBytes(&ID, 4);
    if (byMask & 0x02)
        *pMsg << Name.c_str();
    if (byMask & 0x04)
        pMsg->WriteBytes(&Lvl, 1);
    if (byMask & 0x08)
        pMsg->WriteBytes(&GatheredSP, 4);
    if (byMask & 0x10)
    {
        *pMsg << MasterCommentTitle.c_str();
        *pMsg << MasterComment.c_str();
    }
    if (byMask & 0x20)
        pMsg->WriteBytes(&CurCrestRev, 4);
    if (byMask & 0x40)
        pMsg->WriteBytes(&MercenaryAttr, 1);
}

void CInstanceGPHistory::WriteToMsg(CMsg* pMsg) const
{
    pMsg->WriteBytes(&ID, 4);
    pMsg->WriteBytes(&GuildID, 4);
    const TIMESTAMP_STRUCT& t = UsedTime;
    CDateTime dt(t.year, t.month, t.day, t.hour, t.minute, t.second);
    DWORD dwTime = (DWORD)dt.GetTime();
    pMsg->WriteBytes(&dwTime, 4);
    *pMsg << CharName.c_str();
    pMsg->WriteBytes(&UsedGP, 4);
    pMsg->WriteBytes(&Reason, 1);
}

// GuildWarRecord::SetSlotValue (game server 0x5CF790, SR_ShardManager 0x4359D0; same code).
void CInstanceGuildWar::SetPointGain(DWORD nIndex, int nValue)
{
    if (nIndex >= 2)
        BSAssertFail();
    DBRecord_SetColumn(this, s_TableInfo, PointGain[nIndex], nValue, 3);
}

// ---------------------------------------------------------------------------------------------
// GuildMember

void GuildMember::Release()
{
    PoolObject_Release(this, "GuildMember");
}

GuildMember* GuildMember::Alloc()
{
    return PoolObject_Alloc<GuildMember>();
}

void GuildMember::FreePtr(GuildMember*& pMember)
{
    PoolObject_FreePtr(pMember);
}

void GuildMember::SetNickname(const std::string& strNickname)
{
    if (m_pRecord)
        m_pRecord->SetColumn(&InstanceGuildMemberData::Nickname, std::string(strNickname));
    else
        BSAssertFail();
}

// Game server 0x5CFFE0 / 0x5D0000, SR_ShardManager 0x43FC30 / 0x43FC50 (same code).
BYTE GuildMember::GetSiegeAuthority() const
{
    if (!m_pRecord)
        return 0xFF;
    return m_pRecord->SiegeAuthority;
}

void GuildMember::SetSiegeAuthority(BYTE byAuthority)
{
    CInstanceGuildMember* pRecord = m_pRecord;
    if (pRecord)
        pRecord->SetColumn(&InstanceGuildMemberData::SiegeAuthority, byAuthority);
}

void GuildMember::WriteToMsg(CMsg* pMsg) const
{
    m_pRecord->WriteToMsg(pMsg);
    BYTE bState = (BYTE)m_dwState;
    pMsg->WriteBytes(&bState, 1);
}

void GuildMember::Serialize(CByteStream* pStream) const
{
    m_pRecord->Serialize(pStream);
    pStream->Write<BYTE>((BYTE)m_dwState);
}

// ---------------------------------------------------------------------------------------------
// CGuildCommon

CGuildCommon::CGuildCommon()
{
    m_pRecord = NULL;
    m_pMasterRecord = NULL;
    m_pLockMember = NULL;
}

CGuildCommon::~CGuildCommon()
{
    CGuildCommon::Clear();
    m_pRecord = NULL;
    m_pMasterRecord = NULL;
    m_pLockMember = NULL;
}

DWORD CGuildCommon::AddMember(DWORD dwState, CInstanceGuildMember* pRecord, CUser* pUser)
{
    GuildMember* pMember = GuildMember::Alloc();
    pMember->m_dwState = dwState;
    pMember->m_pRecord = pRecord;
    pMember->m_pUser = pUser;
    if (m_mapMember.find(pRecord->CharID) != m_mapMember.end())
        BSAssertFail();
    m_mapMember.insert(GuildMemberMap::value_type(pRecord->CharID, pMember));
    return CountMembers();
}

void CGuildCommon::WriteToMsg(CMsg* pMsg, BYTE bFlag)
{
    m_pRecord->WriteToMsg(pMsg, bFlag);
    BYTE bCount = (BYTE)m_mapMember.size();
    pMsg->WriteBytes(&bCount, 1);
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
        it->second->WriteToMsg(pMsg);
}

void CGuildCommon::Serialize(CByteStream* pStream, BYTE bFlag)
{
    m_pRecord->Serialize(pStream, bFlag);
    pStream->Write<BYTE>((BYTE)m_mapMember.size());
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
        it->second->Serialize(pStream);
}

void CGuildCommon::WriteInfo(CMsg* pMsg, BYTE bMask)
{
    pMsg->WriteBytes(&m_pRecord->ID, 4);
    if (bMask & 1)
        *pMsg << m_pRecord->Name.c_str();
    if (bMask & 2)
        pMsg->WriteBytes(&m_pRecord->Lvl, 1);
    if (bMask & 4)
    {
        if (m_pMasterRecord)
        {
            *pMsg << m_pMasterRecord->CharName.c_str();
            pMsg->WriteBytes(&m_pMasterRecord->RefObjID, 4);
        }
        else
        {
            BSAssertFail();
            DWORD dwRefObjID = 0;
            *pMsg << "Unknown";
            pMsg->WriteBytes(&dwRefObjID, 4);
        }
    }
    if (bMask & 8)
    {
        BYTE bCount = (BYTE)m_mapMember.size();
        pMsg->WriteBytes(&bCount, 1);
    }
}

BOOL CGuildCommon::IsHostileGuild(DWORD dwGuildID)
{
    return FindHostileEntry(dwGuildID) != NULL;
}

GuildMember* CGuildCommon::FindMember(DWORD dwCharID)
{
    if (!dwCharID)
        return NULL;
    GuildMemberMap::iterator it = m_mapMember.find(dwCharID);
    if (it == m_mapMember.end())
        return NULL;
    return it->second;
}

BOOL CGuildCommon::IsMemberMaster(DWORD dwCharID)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return FALSE;
    if (!pMember->m_pRecord)
        BSAssertFail();
    return pMember->IsMaster();
}

BOOL CGuildCommon::MemberHasPermission8(DWORD dwCharID)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        return FALSE;
    CInstanceGuildMember* pRecord = pMember->m_pRecord;
    if (!pRecord)
        BSAssertFail();
    return (pRecord->Permission & 8) == 8;
}

void CGuildCommon::SetLockMember(DWORD dwCharID)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (pMember)
    {
        m_pLockMember = pMember;
        m_dwLockCharID = dwCharID;
    }
}

// Game server 0x5D12B0 / 0x5D12D0, SR_ShardManager 0x440E70 / 0x440E90 (same code; the shard
// manager passes byAuthority in bl, the game server on the stack).
BYTE CGuildCommon::GetMemberSiegeAuthority(DWORD dwCharID)
{
    GuildMember* pMember = FindMember(dwCharID);
    if (!pMember)
        BSAssertFail();
    return pMember->GetSiegeAuthority();
}

DWORD CGuildCommon::CountMembersWithSiegeAuthority(BYTE byAuthority)
{
    DWORD dwCount = 0;
    for (GuildMemberMap::iterator it = m_mapMember.begin();
         it != m_mapMember.end(); ++it)
    {
        if (it->second->GetSiegeAuthority() == byAuthority)
            ++dwCount;
    }
    return dwCount;
}

GUILD_HOSTILE_ENTRY* CGuildCommon::FindHostileEntry(DWORD dwGuildID)
{
    GuildHostileMap::iterator it = m_mapHostile.find(dwGuildID);
    if (it == m_mapHostile.end())
        return NULL;
    return &it->second;
}

DWORD CGuildCommon::CountMembers()
{
    DWORD dwSum = 0;
    DWORD dwMax = 0;
    for (GuildMemberMap::iterator it = m_mapMember.begin(); it != m_mapMember.end(); ++it)
    {
        DWORD dwLevel = it->second->m_pRecord->CharLevel;
        dwSum += dwLevel;
        if (dwLevel > dwMax)
            dwMax = it->second->m_pRecord->CharLevel;
    }
    DWORD dwAvg = dwSum / (DWORD)m_mapMember.size();
    m_dwMaxLevel = dwMax;
    m_dwAvgLevel = dwAvg;
    return dwAvg;
}

BOOL CGuildCommon::IsMemberCountFull()
{
    BYTE bLevel = m_pRecord->Lvl;
    if (!bLevel)
    {
        BSAssertFail();
        bLevel = 1;
    }
    BYTE bIndex = (BYTE)(bLevel - 1);
    if (bIndex >= 5)
        BSAssertFail();
    return m_mapMember.size() >= g_adwGuildMemberLimit[bIndex];
}

BOOL CGuildCommon::AddHostileGuild(CInstanceGuildWar* pWar)
{
    DWORD dwOther = pWar->Guild[0];
    if (dwOther == GetID())
        dwOther = pWar->Guild[1];
    if (m_mapHostile.find(dwOther) != m_mapHostile.end())
    {
        BSAssertFail();
        return FALSE;
    }
    GUILD_HOSTILE_ENTRY entry;
    entry.dwSide = (DWORD)pWar->Guild[0] != GetID();
    entry.pWar = pWar;
    m_mapHostile.insert(GuildHostileMap::value_type(dwOther, entry));
    return TRUE;
}

BOOL CGuildCommon::RemoveHostileGuild(CInstanceGuildWar* pWar)
{
    DWORD dwOther = pWar->Guild[0];
    if (dwOther == (DWORD)m_pRecord->ID)
        dwOther = pWar->Guild[1];
    GuildHostileMap::iterator it = m_mapHostile.find(dwOther);
    if (it == m_mapHostile.end())
        return FALSE;
    m_mapHostile.erase(it);
    return TRUE;
}

BOOL CGuildCommon::AddGPHistory(CInstanceGPHistory* pRecord, BYTE bFront)
{
    if (!pRecord)
    {
        BSAssertFail();
        return FALSE;
    }
    if (bFront == 1)
        m_listGPHistory.push_front(pRecord);
    else
        m_listGPHistory.push_back(pRecord);
    return TRUE;
}

void CGuildCommon::WriteLastGPHistory(CMsg* pMsg)
{
    if (m_listGPHistory.empty())
        return;
    CInstanceGPHistory* pRecord = m_listGPHistory.front();
    if (pRecord)
        pRecord->WriteToMsg(pMsg);
}

// ---------------------------------------------------------------------------------------------
// CGuildMgrCommon

CGuildCommon* CGuildMgrCommon::FindGuild(DWORD dwGuildID)
{
    if (!dwGuildID)
        return NULL;
    GuildMap::iterator it = m_mapGuild.find(dwGuildID);
    if (it == m_mapGuild.end())
        return NULL;
    return it->second;
}

CAlliance* CGuildMgrCommon::AddAlliance(CInstanceAlliedClan* pRecord)
{
    DWORD dwAllianceID = pRecord->ID;
    AllianceMap::iterator it = m_mapAlliance.find(dwAllianceID);
    if (it == m_mapAlliance.end())
    {
        // CAlliance_MakeMapValue (0x4432a0) / CAlliance::CopyToMapValue (0x445780): the value
        // is built from a temporary alliance and copied into the node.
        CAlliance alliance;
        m_mapAlliance.insert(AllianceMap::value_type(dwAllianceID, alliance));
        it = m_mapAlliance.find(dwAllianceID);
    }
    it->second.m_pRecord = pRecord;
    return &it->second;
}

CAlliance* CGuildMgrCommon::FindAlliance(DWORD dwAllianceID)
{
    if (!dwAllianceID)
        return NULL;
    AllianceMap::iterator it = m_mapAlliance.find(dwAllianceID);
    if (it == m_mapAlliance.end())
        return NULL;
    return &it->second;
}

BOOL CGuildMgrCommon::AllianceHasGuild(DWORD dwAllianceID, DWORD dwGuildID)
{
    AllianceMap::iterator it = m_mapAlliance.find(dwAllianceID);
    if (it == m_mapAlliance.end())
        return FALSE;
    return it->second.HasGuild(dwGuildID);
}

void CGuildMgrCommon::LinkGuildWars()
{
    for (GuildWarMap::iterator it = m_mapGuildWar.begin(); it != m_mapGuildWar.end(); ++it)
        AddHostileGuilds(it->second);
}

BOOL CGuildMgrCommon::AddGuildWar(CInstanceGuildWar* pWar)
{
    if (m_mapGuildWar.find(pWar->ID) != m_mapGuildWar.end())
        return FALSE;
    AddHostileGuilds(pWar);
    m_mapGuildWar.insert(GuildWarMap::value_type(pWar->ID, pWar));
    return TRUE;
}

CInstanceGuildWar* CGuildMgrCommon::FindGuildWar(DWORD dwWarID)
{
    GuildWarMap::iterator it = m_mapGuildWar.find(dwWarID);
    if (it == m_mapGuildWar.end())
        return NULL;
    return it->second;
}

// ---------------------------------------------------------------------------------------------
// sGuildJobData

void sGuildJobData::Write(CMsg* pMsg) const
{
    pMsg->WriteBytes(&m_b00, 1);
    pMsg->WriteBytes(&m_dw04, 4);
    pMsg->WriteBytes(&m_b01, 1);
    pMsg->WriteBytes(&m_dw08, 4);
}
