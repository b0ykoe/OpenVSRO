#include "SR_GameServer/SiegeFortressCommon.h"
#include "NavMesh_new/RegionManagerBody.h"
#include "ServerCommon/RefDataTeleport.h"
#include "SR_GameServer/SiegeFortressMgr.h"

#include <map>
#include <string>

#include "BSLib/Util/TimeSpan.h"
#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_Siege.h"             // AQ_Siege
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"          // CGObjPC::GetGuildID
#include "SR_GameServer/Game.h"                // CGame::GetGameServerIDByIndex
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGuildManager
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameWorldMgr
#include "SR_GameServer/GObj.h"                // GObj_Cast
#include "SR_GameServer/GObjPC.h"              // AllocMsgForPeer / SendMsgToPeer
#include "SR_GameServer/GObjSiegeObject.h"            // CGObjSiegeObject (Sub633EC0)
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/MainProcess.h"
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager::SetMemberCC
#include "SR_GameServer/InstanceItem.h"
#include "ServerCommon/ShardDB.h"               // GetSingleton_CShardDB
#include "ServerCommon/RefDataObj.h"            // RefObjCommon
#include "ServerCommon/RefRecords.h"            // RefSiegeQuest
#include "ServerCommon/ReferenceData.h"
#include "NavMesh_new/RegionID.h"               // RegionID::GetOffsetXZ
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjExtern.h"           // CReferenceData::GetLevelData
#include "SR_GameServer/Party.h"                // CParty::m_listMember
#include "BSLib/ChunkAllocator.h"               // NetEngineLog
#include "ServerCommon/GuildCommon.h"           // GuildMember
#include "SR_GameServer/EventHandlers.h"        // CReferenceData::FindA34ByName
#include "SR_GameServer/GameWorldExtern.h"      // CReferenceData::Find0D0
#include "SR_GameServer/GObjNPCNPC.h"           // CReferenceData::FindEventZoneByName
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::FindWorld
#include "SR_GameServer/GameWorld.h"            // CGameWorld::CheckEnter / GetEntryKind
#include "SR_GameServer/ZoeZoeRnd.h"            // CGCharSkillBlock::m_listBuff / CanApplyBuff
#include "SR_GameServer/skill/SkillGlobal.h"
#include "SR_GameServer/SkillData.h"              // Skill::sSkillActor
#include "ServerCommon/PoolObject.h"             // PoolObject_LogDoubleRelease
#include "BSLib/Util/DateTimeUtil.h"

namespace
{

// The record of the fortress (+0x04; the callers assert it before each read).
inline CInstanceSiegeFortress* AssertedRecord(CInstanceSiegeFortress* pRecord)
{
    if (!pRecord)
        BSAssertFail();
    return pRecord;
}

}  // namespace

// sub_62E550
void sSiegeQuestPCStatus::Delete(sSiegeQuestPCStatus** ppEntry)
{
    sSiegeQuestPCStatus* pEntry = *ppEntry;
    if (!pEntry)
        return;
    if (pEntry->m_bInUse)
    {
        pEntry->m_bInUse = 0;
        pEntry->m_dwCharID = 0;
        pEntry->m_dwQuestType = 0;
        pEntry->m_byCount = 0;
        g_SiegeQuestPCStatusPool.Free(pEntry);
    }
    *ppEntry = NULL;
}

// 0xD6A9EC (GameServerExtern.h), set by the constructor of the static object.

// sub_62E2B0 (chunk 94; the dynamic initializer of the static object 0xD158C8, the constructor
// inlined): asserts that g_pSiegeFortressMgr was NULL and sets it before the members are built;
// m_dw10 0, the vector empty, m_dw3C 1.
CSiegeFortressMgr::CSiegeFortressMgr()
    : m_dw10(0),
      m_dw3C(1)
{
}

// 0xD158C8
CSiegeFortressMgr g_SiegeFortressMgr;

// CSiegeFortressMgr::dtor (the scalar deleting 0x62E430): the members (m_map30, m_map24,
// m_vec14, m_mapFortress), then g_pSiegeFortressMgr is cleared; here the global is cleared
// before the implicit member destructors run. The fortresses are not deleted.
CSiegeFortressMgr::~CSiegeFortressMgr()
{
}

// CSiegeFortressMgr::vf01
BOOL CSiegeFortressMgr::Initialize()
{
    BOOL bResult = LoadFortresses();
    if (!bResult)
        return bResult;
    AddSlot14();
    return TRUE;
}

// sub_62E680: every record of instance table 0x25 (_SiegeFortress, SelectAll on connection 6)
// becomes a CSiegeFortress (operator new 0x100, slot 1 SetRecord) in the map by FortressID.
// A fortress whose SetRecord fails is deleted and the records from its one on go back to the
// table.
BOOL CSiegeFortressMgr::LoadFortresses()
{
    CDBRecordList listRecord;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x25);
    if (!pTable)
    {
        LogPrintf(0x2000000, "Can't find Siege Fortress Instance Table");
        return FALSE;
    }
    if (!pTable->SelectAll(6, &listRecord))
    {
        LogPrintf(0x2000000, "Failed to Load Siege Fortress Instance Table");
        return FALSE;
    }
    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        CSiegeFortress* pFortress = new CSiegeFortress;
        if (!pFortress->SetRecord(static_cast<CInstanceSiegeFortress*>(*it)))
        {
            LogPrintf(0x2000000, "Failed to Create Siege Fortress Instance");
            delete pFortress;
            for (; it != listRecord.end(); ++it)
                pTable->FreeRecord(*it);
            return FALSE;
        }
        DWORD dwFortressID = (DWORD)AssertedRecord(pFortress->GetRecord())->FortressID;
        m_mapFortress.insert(FortressMap::value_type(dwFortressID, pFortress));
    }
    return LoadFortressData();
}

// sub_62EAD0 (manager in eax; LoadFortresses): slot 2 (Load) of every fortress; a NULL
// fortress or a failed Load is asserted and ends with FALSE.
BOOL CSiegeFortressMgr::LoadFortressData()
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress || !pFortress->Load())
        {
            BSAssertFail();
            return FALSE;
        }
    }
    return TRUE;
}

// sub_631D10 (manager in eax; Initialize): m_vec14 gets 7 elements (sub_635910 builds an empty
// map on the stack and resizes the vector with it, sub_636EC0).
void CSiegeFortressMgr::AddSlot14()
{
    m_vec14.resize(SIEGE_QUEST_TYPE_COUNT, SiegeQuestCountMap());
}

// sub_6353A0: the binary returns the WORD in ax; the upper half of eax is that of the fortress
// pointer (0 without a fortress).
DWORD CSiegeFortressMgr::Sub6353A0(DWORD dwID)
{
    CSiegeFortress* pFortress = FindFortress(dwID);
    if (!pFortress)
        return 0;
    return ((DWORD_PTR)pFortress & 0xFFFF0000) | pFortress->GetWord10();
}

// sub_62E540
sSiegeQuestPCStatus* sSiegeQuestPCStatus::New()
{
    sSiegeQuestPCStatus* pEntry = g_SiegeQuestPCStatusPool.Alloc();
    pEntry->m_bInUse = 1;
    return pEntry;
}

// sub_62E5C0
sSiegeQuestAccumulateDamage* sSiegeQuestAccumulateDamage::New()
{
    sSiegeQuestAccumulateDamage* pEntry = g_SiegeQuestAccumulateDamagePool.Alloc();
    pEntry->m_bInUse = 1;
    return pEntry;
}

// sub_62E5D0
void sSiegeQuestAccumulateDamage::Delete(sSiegeQuestAccumulateDamage** ppEntry)
{
    sSiegeQuestAccumulateDamage* pEntry = *ppEntry;
    if (!pEntry)
        return;
    if (pEntry->m_bInUse)
    {
        pEntry->m_bInUse = 0;
        pEntry->m_dwVictimGameID = 0;
        pEntry->m_dwAttackerID = 0;
        pEntry->m_dwDamage = 0;
        g_SiegeQuestAccumulateDamagePool.Free(pEntry);
    }
    *ppEntry = NULL;
}

// sSiegeQuestPCStatus::vf00 (chunk 109).
void sSiegeQuestPCStatus::Release()
{
    if (m_bInUse)
    {
        m_bInUse = 0;
        m_dwCharID = 0;
        m_dwQuestType = 0;
        m_byCount = 0;
        g_SiegeQuestPCStatusPool.Free(this);
    }
    else
    {
        PoolObject_LogDoubleRelease("sSiegeQuestPCStatus");
    }
}

// sSiegeQuestAccumulateDamage::vf00 (chunk 109)
void sSiegeQuestAccumulateDamage::Release()
{
    if (m_bInUse)
    {
        m_bInUse = 0;
        m_dwVictimGameID = 0;
        m_dwAttackerID = 0;
        m_dwDamage = 0;
        g_SiegeQuestAccumulateDamagePool.Free(this);
    }
    else
    {
        PoolObject_LogDoubleRelease("sSiegeQuestAccumulateDamage");
    }
}

// sub_62EBE0. The stream asserts and throws when it is full (CByteStream::Write).
void CSiegeFortressMgr::WriteGuildInfo(CMsgStream* pStream, DWORD dwGuildID)
{
    DWORD dwCollected = 0;
    pStream->Write<BYTE>(0);
    pStream->Write<BYTE>((BYTE)m_mapFortress.size());
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        if (!it->second)
            BSAssertFail();
        it->second->WriteGuildInfo(pStream, dwGuildID, &dwCollected);
    }
    DWORD dwFlags = IsSiegeRunning();
    if (IsRequestPeriod())
        dwFlags |= 2;
    if (IsTaxPeriod())
        dwFlags |= 4;
    pStream->Write<BYTE>((BYTE)dwFlags);
    pStream->Write<DWORD>(dwCollected);
}

// sub_62ED60
int CSiegeFortressMgr::HasStruct(DWORD dwSpotID)
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        if (!it->second)
            BSAssertFail();
        if (it->second->FindStruct(dwSpotID))
            return 1;
    }
    return 0;
}

// sub_62EDF0: the state is tested as a WORD (ax).
int CSiegeFortressMgr::HasActiveStruct(DWORD dwSpotID)
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        if (!it->second)
            BSAssertFail();
        CGObj* pStruct = it->second->FindStruct(dwSpotID);
        if (pStruct && ((CGObjSiegeStruct*)pStruct)->GetState())
            return 1;
    }
    return 0;
}

// sub_62EB50
BOOL CSiegeFortressMgr::IsSiegeRunning()
{
    return GetSingleton_CMainProcess()->GetShardInfo().bSiegeRunning == 1;
}

// sub_62EB80
BOOL CSiegeFortressMgr::IsRequestPeriod()
{
    return GetSingleton_CMainProcess()->GetShardInfo().bRequestPeriod == 1;
}

// sub_62EBB0
BOOL CSiegeFortressMgr::IsTaxPeriod()
{
    return GetSingleton_CMainProcess()->GetShardInfo().bTaxPeriod == 1;
}

// sub_631FE0: IntroductionModificationPermission is the column of the dirty group 10.
void CSiegeFortressMgr::SetIntroductionPermission(DWORD dwID, BYTE byValue)
{
    CSiegeFortress* pFortress = FindFortress(dwID);
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
    if (!pRecord)
    {
        BSAssertFail();
        return;
    }
    pRecord->SetColumn(&InstanceSiegeFortressData::IntroductionModificationPermission, byValue);
}

// sub_631FB0
void CSiegeFortressMgr::SetIntroduction(DWORD dwID, const std::string* pText)
{
    CSiegeFortress* pFortress = FindFortress(dwID);
    if (pFortress)
        pFortress->SetIntroduction(pText);
    else
        BSAssertFail();
}

// NoOp_11 (0x62ED40)
void CSiegeFortressMgr::Broadcast(CMsg* pMsg)
{
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
}

// sub_632020 (the job of the kind 3, 0xB05E): {3, 1, NPCHired} for a fortress, else {3, 2, WORD
// 3}. The record is asserted. eax: the send's result.
int CSiegeFortressMgr::Sub632020(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byValue = 3;
    pAck->WriteBytes(&byValue, 1);
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
    {
        BYTE byHired = AssertedRecord(pFortress->GetRecord())->NPCHired;
        byValue = 1;
        pAck->WriteBytes(&byValue, 1);
        pAck->WriteBytes(&byHired, 1);
    }
    else
    {
        WORD wError = 3;
        byValue = 2;
        pAck->WriteBytes(&byValue, 1);
        pAck->WriteBytes(&wError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_630CB0 (the caller: CWicket::vf10 kind 8). The count is read as 0xFF without a record
// (then nothing is stored).
void CSiegeFortressMgr::OnDungeonCreated(DWORD dwFortressID, const DWORD* pdwWorldKey)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    SiegeFortressDungeon& dungeon = pFortress->GetDungeon();
    dungeon.m_by40 = 1;
    if (pFortress->IsOnThisServer() == TRUE)
    {
        CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
        BYTE byCount = (BYTE)((pRecord ? pRecord->CreatedDungeonCount : 0xFF) + 1);
        if (pRecord)
            DBRecord_SetColumn(pRecord, CInstanceSiegeFortress::s_TableInfo,
                               pRecord->CreatedDungeonCount, byCount, 9);
        dungeon.m_dw04 = *pdwWorldKey;
        DWORD dwCharID = 0;
        CGObjPC* pPC = CGame::FindPCByJID(dungeon.m_Param.m_dw0);
        if (pPC)
            dwCharID = (DWORD)pPC->GetID64();       // slot 224, the low DWORD
        GetSingleton_CLogBuilder()->LogSiegeFortress(dwFortressID, NULL, 12, dwCharID, 0, 0);
    }
    DWORD dwGuildID = (DWORD)AssertedRecord(pFortress->GetRecord())->GuildID;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Create dungeon. Not found Guild[%d]",
                  AssertedRecord(pFortress->GetRecord())->GuildID);
        return;
    }
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
        return;
    pMsg->SetOpcode(0x385F);
    BYTE byKind = 21;
    pMsg->WriteBytes(&byKind, 1);
    CGuildManager* pGuildMgr = GetSingleton_CGuildManager();
    CAlliance* pAlliance = pGuildMgr->FindAlliance(pGuild->GetAllianceIDChecked());
    if (pAlliance)
        pAlliance->BroadcastMsg(pMsg);
    else
        pGuild->BroadcastToLocalMember(pMsg, 0);
}

// sub_630E50 (the callers: sub_5F7B50 / sub_5F80B0, CGameWorldMgr, for the worlds of the kind 8)
void CSiegeFortressMgr::CloseDungeon(DWORD dwFortressID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    SiegeFortressDungeon& dungeon = pFortress->GetDungeon();
    if (!dungeon.m_by40)
        return;
    dungeon.m_by40 = 0;
    if (pFortress->IsOnThisServer() == TRUE)
    {
        pFortress->PostQuery7();
        dungeon.m_by41 = 0;
        GetSingleton_CLogBuilder()->LogSiegeFortress(dwFortressID, NULL, 13, 0, 0, 0);
    }
    DWORD dwGuildID = (DWORD)AssertedRecord(pFortress->GetRecord())->GuildID;
    CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
    if (!pGuild)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Close dungeon. Not found Guild[%d]",
                  AssertedRecord(pFortress->GetRecord())->GuildID);
        return;
    }
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    if (!pMsg)
        return;
    pMsg->SetOpcode(0x385F);
    BYTE byKind = 22;
    pMsg->WriteBytes(&byKind, 1);
    CGuildManager* pGuildMgr = GetSingleton_CGuildManager();
    CAlliance* pAlliance = pGuildMgr->FindAlliance(pGuild->GetAllianceIDChecked());
    if (pAlliance)
        pAlliance->BroadcastMsg(pMsg);
    else
        pGuild->BroadcastToLocalMember(pMsg, 0);
}

// ---------------------------------------------------------------------------------------------
// The siege quests (0x630F90 .. 0x631D10)

// sub_630F90
int CSiegeFortressMgr::GetSiegeQuestType(CGObjChar* pChar)
{
    if (!pChar)
    {
        BSAssertFail();
        return 0;
    }
    if (pChar->IsSiegeStructType2())
        return 1;
    if (pChar->IsSiegeStructType3())
        return 2;
    if (pChar->IsSiegeStructType1())
        return 3;
    if (pChar->IsSiegeObjectType2())
        return 4;
    if (pChar->IsSiegeStructType5())
        return 5;
    if (pChar->IsSiegeObjectType1() || pChar->IsSiegeObjectType4())
        return 6;
    return pChar->IsPC() != 0 ? 7 : 0;
}

// Inlined in sub_631900, sub_6317D0, sub_631A80 and sub_631BD0.
__int64 CSiegeFortressMgr::GetSiegeQuestKey(CGObjChar* pChar)
{
    if (pChar->IsPC())
        return pChar->GetID64();
    return -(__int64)pChar->GetGameID();
}

// sub_631900
sSiegeQuestAccumulateDamage* CSiegeFortressMgr::FindTopAttacker(CGObjChar* pChar)
{
    if (!pChar)
    {
        BSAssertFail();
        return NULL;
    }
    SiegeQuestTopMap::iterator it = m_map30.find(GetSiegeQuestKey(pChar));
    if (it == m_map30.end())
        return NULL;
    return it->second;
}

// sub_6319A0
sSiegeQuestPCStatus* CSiegeFortressMgr::AddQuestKill(DWORD dwCharID, int nQuestType)
{
    if (nQuestType <= SIEGE_QUEST_TYPE_COUNT && nQuestType)
    {
        SiegeQuestCountMap& counts = m_vec14.at(nQuestType - 1);
        sSiegeQuestPCStatus* pEntry = counts[dwCharID];
        if (!pEntry)
        {
            pEntry = sSiegeQuestPCStatus::New();
            if (pEntry)
            {
                pEntry->m_dwCharID = dwCharID;
                pEntry->m_dwQuestType = nQuestType;
                counts[dwCharID] = pEntry;
            }
        }
        if (pEntry)
        {
            ++pEntry->m_byCount;
            return pEntry;
        }
    }
    BSAssertFail();
    return NULL;
}

// sub_631A30
void CSiegeFortressMgr::UpdateTopAttacker(sSiegeQuestAccumulateDamage* pStatus, __int64 nVictimKey)
{
    if (!pStatus)
    {
        BSAssertFail();
        return;
    }
    sSiegeQuestAccumulateDamage* pTop = m_map30[nVictimKey];
    if (!pTop || (pTop->m_dwAttackerID != pStatus->m_dwAttackerID
                  && pTop->m_dwDamage < pStatus->m_dwDamage))
        m_map30[nVictimKey] = pStatus;
}

// sub_6317D0: only an attacking player and a victim with a quest type count.
void CSiegeFortressMgr::AddQuestDamage(CGObjChar* pAttacker, CGObjChar* pChar, int nDamage)
{
    if (!pAttacker || !pChar)
    {
        BSAssertFail();
        return;
    }
    if (!pAttacker->IsPC() || !GetSiegeQuestType(pChar))
        return;
    __int64 nVictimKey = GetSiegeQuestKey(pChar);
    SiegeQuestDamageMap& damage = m_map24[nVictimKey];
    sSiegeQuestAccumulateDamage* pStatus = damage[(DWORD)pAttacker->GetID64()];
    if (pStatus)
    {
        pStatus->m_dwDamage += nDamage;
    }
    else
    {
        pStatus = sSiegeQuestAccumulateDamage::New();
        if (!pStatus)
        {
            BSAssertFail();
            return;
        }
        pStatus->m_dwVictimGameID = pChar->GetGameID();
        pStatus->m_dwAttackerID = (DWORD)pAttacker->GetID64();
        pStatus->m_dwDamage = nDamage;
        damage[(DWORD)pAttacker->GetID64()] = pStatus;
    }
    UpdateTopAttacker(pStatus, nVictimKey);
}

// sub_631BD0
void CSiegeFortressMgr::RemoveTopAttacker(CGObjChar* pChar)
{
    if (!pChar)
    {
        BSAssertFail();
        return;
    }
    SiegeQuestTopMap::iterator it = m_map30.find(GetSiegeQuestKey(pChar));
    if (it != m_map30.end())
        m_map30.erase(it);
}

// sub_631A80
void CSiegeFortressMgr::ClearQuestDamage(CGObjChar* pChar)
{
    if (!pChar)
    {
        BSAssertFail();
        return;
    }
    SiegeQuestVictimMap::iterator it = m_map24.find(GetSiegeQuestKey(pChar));
    if (it == m_map24.end())
        return;
    SiegeQuestDamageMap& damage = it->second;
    for (SiegeQuestDamageMap::iterator itDamage = damage.begin(); itDamage != damage.end();
         ++itDamage)
        sSiegeQuestAccumulateDamage::Delete(&itDamage->second);
    damage.clear();
    m_map24.erase(it);
    RemoveTopAttacker(pChar);
}

// sub_631C70
void CSiegeFortressMgr::ResetQuestKills(int nQuestType, DWORD dwCharID)
{
    if (nQuestType > SIEGE_QUEST_TYPE_COUNT || !nQuestType)
    {
        BSAssertFail();
        return;
    }
    SiegeQuestCountMap& counts = m_vec14.at(nQuestType - 1);
    SiegeQuestCountMap::iterator it = counts.find(dwCharID);
    if (it == counts.end())
    {
        BSAssertFail();
        return;
    }
    sSiegeQuestPCStatus* pEntry = it->second;
    if (!pEntry)
    {
        BSAssertFail();
        return;
    }
    pEntry->m_byCount = 0;
}

namespace
{

// The member checks of sub_6313E0 / sub_631630: alive (slot 62 is 1), in the world of the
// player (slot 5) and within 1000 of him (the X / Z offset).
BOOL SiegeQuest_IsMemberInRange(CGObjPC* pMember, CGObjPC* pPC)
{
    if (pMember->GetLifeState() != 1)
        return FALSE;
    GOBJ_POSITION posPC;
    GOBJ_POSITION posMember;
    DWORD dwWorld = *(DWORD*)pPC->GetWorldID(&posPC);
    if (dwWorld != *(DWORD*)pMember->GetWorldID(&posMember))
        return FALSE;
    Vector3 vMember = GObj_Cast(pMember)->GetPlace().pos;
    Vector3 vPC = GObj_Cast(pPC)->GetPlace().pos;
    WORD wMemberRegion;
    WORD wPCRegion;
    const WORD* pMemberRegion = GObj_Cast(pMember)->GetRegionID(&wMemberRegion);
    const WORD* pPCRegion = GObj_Cast(pPC)->GetRegionID(&wPCRegion);
    Vector3 vOffset;
    RegionID::GetOffsetXZ(&vOffset, &vPC, &vMember, pPCRegion, pMemberRegion);
    return vOffset.Length() <= 1000.0;
}

}  // namespace

// sub_6313E0
void CSiegeFortressMgr::GiveQuestItemToParty(CParty* pParty, CGObjPC* pPC, DWORD dwFortressID,
                                             DWORD dwRefItemID, DWORD dwCount)
{
    if (!pPC || !pParty)
    {
        BSAssertFail();
        return;
    }
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj(dwRefItemID);
    if (!pRef)
    {
        BSAssertFail();
        return;
    }
    for (PartyMemberList::iterator it = pParty->m_listMember.begin();
         it != pParty->m_listMember.end(); ++it)
    {
        sPartyMember* pMember = *it;
        if (!pMember)
        {
            BSAssertFail();
            return;
        }
        CGObjPC* pMemberPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
        if (!pMemberPC || !SiegeQuest_IsMemberInRange(pMemberPC, pPC))
            continue;
        DWORD dwResult = 1;     // AddItem_EXT's result (its low WORD is tested)
        pMemberPC->AddItem_EXT(0, pRef->CodeName128.c_str(), dwCount, &dwResult, 6, 0, 0, 0, 0,
                               1, 0, 0);
        BYTE byOperation;
        if ((WORD)dwResult == 1)
        {
            byOperation = 26;
        }
        else
        {
            CMsg* pMsg = pMemberPC->AllocMsgForPeer(0x385F);
            if (!pMsg)
            {
                BSAssertFail();
                return;
            }
            BYTE byKind = 24;
            pMsg->WriteBytes(&byKind, 1);
            pMemberPC->SendMsgToPeer(pMsg);
            byOperation = 27;
        }
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        pLog->LogSiegeFortress(dwFortressID, "Item", byOperation,
                               (DWORD)pMemberPC->GetID64(), dwRefItemID, dwCount);
    }
}

// sub_631630: the skill points go to OffsetExpPoint as a sign-extended 64-bit value (the low
// and high DWORD in the fourth and fifth argument).
void CSiegeFortressMgr::GiveQuestSPToParty(CParty* pParty, DWORD dwFortressID, CGObjPC* pPC,
                                           int nSP)
{
    if (!pPC || !pParty)
    {
        BSAssertFail();
        return;
    }
    for (PartyMemberList::iterator it = pParty->m_listMember.begin();
         it != pParty->m_listMember.end(); ++it)
    {
        sPartyMember* pMember = *it;
        if (!pMember)
        {
            BSAssertFail();
            return;
        }
        CGObjPC* pMemberPC = CGame::FindPCByJID(pMember->m_Info.m_dwID);
        if (!pMemberPC || !SiegeQuest_IsMemberInRange(pMemberPC, pPC))
            continue;
        pMemberPC->OffsetExpPoint(0, 0, 0, nSP, nSP < 0 ? -1 : 0, 0);
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        pLog->LogSiegeFortress(dwFortressID, "Skill Point", 26, (DWORD)pMemberPC->GetID64(), 0,
                               (DWORD)nSP);
    }
}

// sub_631050: the kill of a victim with a quest type; the top attacker (or, when he is
// offline, the killer) counts it, then every quest row of the type whose target count he has
// reached gives its rewards (item 1, skill points 2; to his party when he has one) and a row that
// does not accumulate starts his count again.
void CSiegeFortressMgr::OnQuestKill(DWORD dwFortressID, CGObjChar* pAttacker, CGObjChar* pChar,
                                    int nQuestType)
{
    if (!pAttacker || !pChar)
    {
        BSAssertFail();
        return;
    }
    if (!nQuestType || nQuestType > SIEGE_QUEST_TYPE_COUNT)
        return;
    if (nQuestType == 6 && !IsSiegeRunning())
        return;
    sSiegeQuestAccumulateDamage* pTop = FindTopAttacker(pChar);
    if (!pTop)
    {
        BSAssertFail();
        return;
    }
    sSiegeQuestPCStatus* pCount = AddQuestKill(pTop->m_dwAttackerID, nQuestType);
    if (!pCount)
    {
        BSAssertFail();
        return;
    }
    // BUG(GS-2332): with the top attacker offline the killer gets the rewards and the count
    // reset below uses the killer's CharID: the top attacker's count stays (asserted when the
    // killer has no count of the type).
    CGObjPC* pPC = CGame::FindPCByCharID(pTop->m_dwAttackerID);
    if (!pPC)
        pPC = (CGObjPC*)pAttacker;
    ClearQuestDamage(pChar);

    CReferenceData* pRefData =
        GetSingleton_CGameReferenceData();
    typedef CReferenceData::RefSiegeQuestMap QuestMap;
    typedef CReferenceData::RefSiegeQuestRewardMap RewardMap;
    std::pair<QuestMap::iterator, QuestMap::iterator> quests =
        pRefData->m_mmapSiegeQuest.equal_range((int)(BYTE)nQuestType);
    for (QuestMap::iterator itQuest = quests.first; itQuest != quests.second; ++itQuest)
    {
        const RefSiegeQuest* pQuest = itQuest->second;
        if (!pQuest)
        {
            BSAssertFail();
            return;
        }
        if (pCount->m_byCount != pQuest->RewardConditionTargetCount)
            continue;
        pRefData = GetSingleton_CGameReferenceData();
        std::pair<RewardMap::iterator, RewardMap::iterator> rewards =
            pRefData->m_mmapSiegeQuestReward.equal_range(pQuest->QuestID);
        for (RewardMap::iterator it = rewards.first; it != rewards.second; ++it)
        {
            const RefSiegeQuestRewardData* pReward = it->second;
            if (!pReward)
            {
                BSAssertFail();
                return;
            }
            if (pReward->RewardType == 1)
            {
                if (pPC->m_pParty)
                {
                    GiveQuestItemToParty(pPC->m_pParty, pPC, dwFortressID, pReward->RewardRefID,
                                         pReward->RewardValue);
                    continue;
                }
                const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj(pReward->RewardRefID);
                if (!pRef)
                {
                    BSAssertFail();
                    return;
                }
                DWORD dwResult = 1;     // AddItem_EXT's result (its low WORD is tested)
                pPC->AddItem_EXT(0, pRef->CodeName128.c_str(), pReward->RewardValue, &dwResult,
                                 6, 0, 0, 0, 0, 1, 0, 0);
                BYTE byOperation;
                if ((WORD)dwResult == 1)
                {
                    byOperation = 26;
                }
                else
                {
                    CMsg* pMsg = pPC->AllocMsgForPeer(0x385F);
                    if (!pMsg)
                    {
                        BSAssertFail();
                        return;
                    }
                    BYTE byKind = 24;
                    pMsg->WriteBytes(&byKind, 1);
                    pPC->SendMsgToPeer(pMsg);
                    byOperation = 27;
                }
                CLogBuilder* pLog = GetSingleton_CLogBuilder();
                pLog->LogSiegeFortress(dwFortressID, "Item", byOperation,
                                       (DWORD)pPC->GetID64(), pReward->RewardRefID,
                                       pReward->RewardValue);
            }
            else if (pReward->RewardType == 2)
            {
                // The skill points per GUST_Mob_Exp (+0x1C) of the level row: a party shares
                // those of its average level by its member count (unsigned division).
                CParty* pParty = pPC->m_pParty;
                if (pParty)
                {
                    const BYTE* pLevelData = GetSingleton_CGameReferenceData()->GetLevelData((int)pParty->m_dwAvgLevel);
                    if (!pLevelData)
                    {
                        BSAssertFail();
                        return;
                    }
                    DWORD dwSP = (DWORD)((const RefLevelData*)pLevelData)->GUST_Mob_Exp *
                                 pReward->RewardValue / (DWORD)pParty->m_listMember.size();
                    GiveQuestSPToParty(pParty, dwFortressID, pPC, (int)dwSP);
                    continue;
                }
                const BYTE* pLevelData = GetSingleton_CGameReferenceData()->GetLevelData(pPC->GetLevel());
                if (!pLevelData)
                {
                    BSAssertFail();
                    return;
                }
                int nSP = ((const RefLevelData*)pLevelData)->GUST_Mob_Exp * pReward->RewardValue;
                pPC->OffsetExpPoint(0, 0, 0, nSP, 0, 0);
                CLogBuilder* pLog = GetSingleton_CLogBuilder();
                pLog->LogSiegeFortress(dwFortressID, "Skill Point", 26, (DWORD)pPC->GetID64(),
                                       (DWORD)nSP, 0);
            }
        }
        if (!pQuest->IsAccumulation)
            ResetQuestKills(nQuestType, (DWORD)pPC->GetID64());
    }
}

WORD CSiegeFortress::CheckOwnerMaster(CGObjPC* pPC)
{
    CGuild* pGuild = GetOwnerGuild();
    if (!pGuild || pGuild->GetID() != pPC->GetGuildID())
        return 0x2806;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        return 0x2807;
    return 0;
}

// sub_62F4E0 (the job of the kind 0, 0xB05E; packet in eax, manager and player pushed): {0, 1,
// WriteTaxInfo} for a fortress, else {0, 2, WORD 3}. A tax income (slot 4) that differs from the
// record's Tax is saved first (PostTaxAccumulate; "Failed Update Accumulated Tax[COLLECT_TAX] 2"
// when it fails) and set to the record's Tax (slot 5), then logged. eax: the send's result.
int CSiegeFortressMgr::Sub62F4E0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byValue = 0;
    pAck->WriteBytes(&byValue, 1);
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
    {
        byValue = 1;
        pAck->WriteBytes(&byValue, 1);
        pFortress->WriteTaxInfo(pAck);
        __int64 nTax = AssertedRecord(pFortress->GetRecord())->Tax;
        if (pFortress->GetTaxIncome() != nTax)
        {
            if (!pFortress->PostTaxAccumulate())
                LogPrintf(0x2000000, "Failed Update Accumulated Tax[COLLECT_TAX] 2");
            pFortress->SetTaxIncome(AssertedRecord(pFortress->GetRecord())->Tax);
            LogPrintf(0x2000001, "Before COLLECT_TAX DB work 2 :: CurrentTax = %I64d",
                      AssertedRecord(pFortress->GetRecord())->Tax);
        }
    }
    else
    {
        WORD wError = 3;
        byValue = 2;
        pAck->WriteBytes(&byValue, 1);
        pAck->WriteBytes(&wError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_62F640 (the job of the kind 1, 0xB05E; packet in eax, player in edi, manager pushed): the
// fortress ID and the new tax ratio (-20 .. 20, else 0x2815). Outside the tax period 0x2808, no
// fortress 3, the same ratio 0x2838, the owner check, else PostTaxRatio: its non-zero result
// is returned without an answer; 0 becomes the error 2. The error: {1, 2, WORD error}.
int CSiegeFortressMgr::Sub62F640(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    short nTaxRatio;
    *pMsg >> dwFortressID;
    *pMsg >> nTaxRatio;
    DWORD dwError;
    if ((WORD)(nTaxRatio + 20) > 40)
    {
        dwError = 0x2815;
    }
    else if (!IsTaxPeriod())
    {
        dwError = 0x2808;
    }
    else
    {
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
        {
            dwError = 3;
        }
        else if ((short)pFortress->GetTaxRatio() == nTaxRatio)
        {
            dwError = 0x2838;
        }
        else
        {
            dwError = pFortress->CheckOwnerMaster(pPC);
            if (!dwError)
            {
                int nResult = pFortress->PostTaxRatio(pPC, nTaxRatio);
                if (nResult)
                    return nResult;
                dwError = 2;
            }
        }
    }
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byKind = 1;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_62F7C0 (the job of the kind 2, 0xB05E; packet in eax, player in edi, manager pushed): the
// fortress ID and the tax to collect (a negative QWORD becomes 0). Outside the tax period
// 0x2808, no fortress 3, the owner check, else PostTaxCollect (its non-zero result returned
// without an answer; 0: error 2). The error: {2, 2, WORD error}.
int CSiegeFortressMgr::Sub62F7C0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    __int64 nTax;
    *pMsg >> dwFortressID;
    *pMsg >> nTax;
    if (nTax < 0)
        nTax = 0;
    DWORD dwError;
    if (!IsTaxPeriod())
    {
        dwError = 0x2808;
    }
    else
    {
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
        {
            dwError = 3;
        }
        else
        {
            dwError = pFortress->CheckOwnerMaster(pPC);
            if (!dwError)
            {
                int nResult = pFortress->PostTaxCollect(pPC, nTax);
                if (nResult)
                    return nResult;
                dwError = 2;
            }
        }
    }
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byKind = 2;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_632100 (the job of the kind 4, 0xB05E; packet in eax, player in edi, manager pushed): the
// fortress ID and the NPC bits to hire. While a siege runs 0x2818, no fortress 3, the owner
// check, a bit already hired 0x2809, less than 30000 gold of the player 0x280F, less than 3000
// GatheredSP of the guild 0x280E (its record is read unchecked), else PostHiredNPC with the old
// and the new bits (its non-zero result returned without an answer; 0: error 2). The error:
// {4, 2, WORD error}.
int CSiegeFortressMgr::Sub632100(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    BYTE byHire;
    *pMsg >> dwFortressID;
    *pMsg >> byHire;
    DWORD dwError;
    if (IsSiegeRunning())
    {
        dwError = 0x2818;
    }
    else
    {
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
        {
            dwError = 3;
        }
        else
        {
            dwError = pFortress->CheckOwnerMaster(pPC);
            if (!dwError)
            {
                BYTE byHired = pFortress->GetNPCHired();
                if (byHired & byHire)
                {
                    dwError = 0x2809;
                }
                else if (pPC->GetPCRecord()->RemainGold < 30000)
                {
                    dwError = 0x280F;
                }
                else if (pFortress->GetOwnerGuild()->m_pRecord->GatheredSP < 3000)
                {
                    dwError = 0x280E;
                }
                else
                {
                    int nResult = pFortress->PostHiredNPC(pPC, byHire | byHired);
                    if (nResult)
                        return nResult;
                    dwError = 2;
                }
            }
        }
    }
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byKind = 4;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_635190: CSiegeFortress::WriteOwnerStateToStream of the fortress; 0 without it.
BOOL CSiegeFortressMgr::WriteFortressOwnerState(CMsgStream* pStream, DWORD dwFortress,
                                                CGObjPC* pPC)
{
    CSiegeFortress* pFortress = FindFortress(dwFortress);
    if (!pFortress)
        return FALSE;
    return pFortress->WriteOwnerStateToStream(pPC, pStream);
}

// sub_635170: CSiegeFortress::WriteGuildListToStream of the fortress (nothing without it).
void CSiegeFortressMgr::WriteFortressGuildList(CMsgStream* pStream, DWORD dwFortress)
{
    CSiegeFortress* pFortress = FindFortress(dwFortress);
    if (pFortress)
        pFortress->WriteGuildListToStream(pStream);
}

// sub_6351C0: CSiegeFortress::WriteBattleRecordToStream of the fortress; 0 without it.
BOOL CSiegeFortressMgr::WriteFortressBattleRecord(CGObjPC* pPC, CMsgStream* pStream,
                                                  DWORD dwFortress)
{
    CSiegeFortress* pFortress = FindFortress(dwFortress);
    if (!pFortress)
        return FALSE;
    return pFortress->WriteBattleRecordToStream(pPC, pStream);
}

// sub_6351F0 (manager in eax; the closing of a server cord): every fortress of this server
// saves its tax (PostTaxAccumulate, the result ignored) and logs it.
void CSiegeFortressMgr::OnServerClosed()
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress || !pFortress->IsOnThisServer())
            continue;
        pFortress->PostTaxAccumulate();
        LogPrintf(0x2000001, "At Shutdown Server, Save Siege data :: CurrentTax = %I64d",
                  AssertedRecord(pFortress->GetRecord())->Tax);
    }
}

// sub_6322A0 (the job of the kind 5, 0xB05E). The schedule is the shard information's
// SYSTEMTIME +0x28 (the previous siege begin) and +0x38 (the next one); each WORD goes as its low
// byte.
int CSiegeFortressMgr::Sub6322A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byValue = 5;
    pAck->WriteBytes(&byValue, 1);
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
    {
        const sShardInfo& info = GetSingleton_CMainProcess()->GetShardInfo();
        BYTE abySchedule[10];
        abySchedule[0] = (BYTE)info.stPrevSiegeBegin.wMonth;
        abySchedule[1] = (BYTE)info.stPrevSiegeBegin.wDay;
        abySchedule[2] = (BYTE)info.stPrevSiegeBegin.wDayOfWeek;
        abySchedule[3] = (BYTE)info.stPrevSiegeBegin.wHour;
        abySchedule[4] = (BYTE)info.stPrevSiegeBegin.wMinute;
        abySchedule[5] = (BYTE)info.stSiegeBegin.wMonth;
        abySchedule[6] = (BYTE)info.stSiegeBegin.wDay;
        abySchedule[7] = (BYTE)info.stSiegeBegin.wDayOfWeek;
        abySchedule[8] = (BYTE)info.stSiegeBegin.wHour;
        abySchedule[9] = (BYTE)info.stSiegeBegin.wMinute;
        byValue = 1;
        pAck->WriteBytes(&byValue, 1);
        for (int i = 0; i < 10; ++i)
            pAck->WriteBytes(&abySchedule[i], 1);   // one byte per write, like the binary
        pFortress->WriteHasOpenRequest(pAck);
    }
    else
    {
        DWORD dwError = 3;
        byValue = 2;
        pAck->WriteBytes(&byValue, 1);
        pAck->WriteBytes(&dwError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// ---------------------------------------------------------------------------------------------
// Chunk 58: the structure jobs of the NPC request 0x705E and the structure hooks.

namespace
{

// The error answer of the structure jobs: {kind, 2, WORD error} (the low WORD of dwError).
// eax: the send's result.
int SiegeJob_SendError(CGObjPC* pPC, BYTE byKind, DWORD dwError)
{
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// The same, then 0 (the jobs that return 0 after their error answer).
int SiegeJob_Refuse(CGObjPC* pPC, BYTE byKind, DWORD dwError)
{
    SiegeJob_SendError(pPC, byKind, dwError);
    return 0;
}

// The entries of the reference data the structure jobs read by their offsets (the map +0xD0 of
// CReferenceData::Find0D0 and the event zones of CReferenceData::FindEventZoneByName): the
// ID (the RefEventStructID of the spot, DWORD +0), the code name of the structure
// (std::string +0x50) and the code name of the game world (std::string +0x6C).
inline DWORD SiegeSpot_GetID(const BYTE* pEntry)
{
    return *(const DWORD*)pEntry;
}

inline const std::string& SiegeSpot_GetStructCodeName(const BYTE* pEntry)
{
    return ((const RefTeleportLinkedEvent*)pEntry)->astrParam[0];
}

inline const std::string& SiegeSpot_GetWorldCodeName(const BYTE* pEntry)
{
    return ((const RefTeleportLinkedEvent*)pEntry)->astrParam[1];
}

// The entries of the vector +0xA34 (CReferenceData::FindA34ByName, by the structure's code
// name): the code name of the destroyed structure (std::string +0x20) and of the upgrade of
// each level 0 .. 3 (std::string +0x3C + 0x1C * level).
inline const std::string& SiegeUpgrade_GetBaseCodeName(const BYTE* pEntry)
{
    return ((const RefSiegeStructUpgrade*)pEntry)->BaseStructcodename;
}

inline const std::string& SiegeUpgrade_GetLevelCodeName(const BYTE* pEntry, BYTE byLevel)
{
    return ((const RefSiegeStructUpgrade*)pEntry)->UpgradeStructname[byLevel];
}

// The ItemRefID of a forge (sub_61C9F0, the GuildID getter folded for the DWORD +0x1C; the
// record asserted, then read).
inline DWORD SiegeForge_GetItemRefID(SiegeFortressItemForge* pForge)
{
    if (!pForge->m_pRecord)
        BSAssertFail();
    return (DWORD)pForge->GetRecord()->ItemRefID;
}

// The Amount of a forge (sub_61CA10, the TaxRatio getter folded for the WORD +0x20).
inline WORD SiegeForge_GetAmount(SiegeFortressItemForge* pForge)
{
    if (!pForge->m_pRecord)
        BSAssertFail();
    return (WORD)pForge->GetRecord()->Amount;
}

// The guild checks of the forge jobs: the owner guild of the fortress is the player's guild
// (else 0x2806) and the player is its master or has the siege authority bit (else 0x2817).
// 0 when allowed.
DWORD SiegeForgeJob_CheckGuild(CSiegeFortress* pFortress, CGObjPC* pPC, BYTE byAuthority)
{
    CGuild* pGuild = pFortress->GetOwnerGuild();
    if (!pGuild || pGuild->GetID() != pPC->GetGuildID())
        return 0x2806;
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()) &&               // slot 224
        !(pGuild->GetMemberSiegeAuthority((DWORD)pPC->GetID64()) & byAuthority))
        return 0x2817;
    return 0;
}

// The body of sub_6324A0 / sub_632580: {kind, 1, fortress ID, the forge info} or {kind, 2,
// WORD 3}.
int SiegeForgeJob_SendInfo(CSiegeFortressMgr* pMgr, CGObjPC* pPC, CMsg* pMsg, BYTE byKind,
                           BOOL bForgeKind)
{
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    pAck->WriteBytes(&byKind, 1);
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CSiegeFortress* pFortress = pMgr->FindFortress(dwFortressID);
    if (pFortress)
    {
        BYTE byResult = 1;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&dwFortressID, 4);
        if (bForgeKind)
            pFortress->WriteItemForgeInfo1(pAck);
        else
            pFortress->WriteItemForgeInfo0(pAck);
    }
    else
    {
        DWORD dwError = 3;
        BYTE byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&dwError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// The body of sub_632E50 / sub_632FE0: the fortress ID and the ItemRefID. While a siege runs
// 0x2818; no fortress 3; the guild checks; no forge of the kind 0x2819; a forge of another item
// 3. Else PostItemForgeRemove: its result when non-zero, else the error 2.
int SiegeForgeJob_Remove(CSiegeFortressMgr* pMgr, CGObjPC* pPC, CMsg* pMsg, BYTE byKind,
                         BOOL bForgeKind, BYTE byAuthority)
{
    DWORD dwFortressID;
    DWORD dwItemRefID;
    *pMsg >> dwFortressID;
    *pMsg >> dwItemRefID;
    DWORD dwError;
    if (pMgr->IsSiegeRunning())
    {
        dwError = 0x2818;
    }
    else
    {
        CSiegeFortress* pFortress = pMgr->FindFortress(dwFortressID);
        if (!pFortress)
            return SiegeJob_SendError(pPC, byKind, 3);
        dwError = SiegeForgeJob_CheckGuild(pFortress, pPC, byAuthority);
        if (!dwError)
        {
            SiegeFortressItemForge* pForge = pFortress->FindItemForge(bForgeKind);
            if (!pForge)
            {
                dwError = 0x2819;
            }
            else if (SiegeForge_GetItemRefID(pForge) != dwItemRefID)
            {
                dwError = 3;
            }
            else
            {
                int nResult = pFortress->PostItemForgeRemove(pPC, (int)dwItemRefID);
                if (nResult)
                    return nResult;
                dwError = 2;
            }
        }
    }
    return SiegeJob_SendError(pPC, byKind, dwError);
}

// The body of sub_633170 / sub_6333C0: the fortress ID, the ItemRefID and the count (WORD).
// While a siege runs 0x2818; no fortress 3; the guild checks; no forge of the kind 0x2819; a
// forge of another item 3; not Finished 0x281A; a count above the Amount or above the item's
// MaxStack (unsigned) 0x281B; no empty inventory slot (slot 138 with 0 and the error's address)
// 0x281C. Else PostItemForgeCollect: its result when non-zero, else the error 2. The item
// reference is asserted, then read.
int SiegeForgeJob_Collect(CSiegeFortressMgr* pMgr, CGObjPC* pPC, CMsg* pMsg, BYTE byKind,
                          BOOL bForgeKind, BYTE byAuthority)
{
    DWORD dwError = 1;
    DWORD dwFortressID;
    DWORD dwItemRefID;
    WORD wCount;
    *pMsg >> dwFortressID;
    *pMsg >> dwItemRefID;
    *pMsg >> wCount;
    if (pMgr->IsSiegeRunning())
    {
        dwError = 0x2818;
    }
    else
    {
        CSiegeFortress* pFortress = pMgr->FindFortress(dwFortressID);
        if (!pFortress)
            return SiegeJob_SendError(pPC, byKind, 3);
        dwError = SiegeForgeJob_CheckGuild(pFortress, pPC, byAuthority);
        if (!dwError)
        {
            SiegeFortressItemForge* pForge = pFortress->FindItemForge(bForgeKind);
            if (!pForge)
            {
                dwError = 0x2819;
            }
            else if (SiegeForge_GetItemRefID(pForge) != dwItemRefID)
            {
                dwError = 3;
            }
            else if (!pForge->GetFinished())
            {
                dwError = 0x281A;
            }
            else
            {
                const RefObjItem* pRef = (const RefObjItem*)GetSingleton_CGameReferenceData()->FindRefObj((int)dwItemRefID);
                if (!pRef)
                    BSAssertFail();
                if (SiegeForge_GetAmount(pForge) < wCount ||
                    (DWORD)pRef->MaxStack < (DWORD)wCount)
                {
                    dwError = 0x281B;
                }
                else if (!pPC->FindEmptySlotNum(0, (DWORD_PTR)&dwError))
                {
                    dwError = 0x281C;
                }
                else
                {
                    int nResult = pFortress->PostItemForgeCollect(pPC, pForge, wCount);
                    if (nResult)
                        return nResult;
                    dwError = 2;
                }
            }
        }
    }
    return SiegeJob_SendError(pPC, byKind, dwError);
}

// The TIMESTAMP_STRUCT of a point in time (the six component getters, fraction 0).
void SiegeForge_GetTimestamp(CDateTime& dt, TIMESTAMP_STRUCT* pts)
{
    pts->year = (SQLSMALLINT)dt.GetYear();
    pts->month = (SQLUSMALLINT)dt.GetMonth();
    pts->day = (SQLUSMALLINT)dt.GetDay();
    pts->hour = (SQLUSMALLINT)dt.GetHour();
    pts->minute = (SQLUSMALLINT)dt.GetMinute();
    pts->second = (SQLUSMALLINT)dt.GetSecond();
    pts->fraction = 0;
}

// The body of sub_632660 / sub_632A50 (chunk 109): the fortress ID, the ItemRefID and the count
// (WORD). While a siege runs 0x2818; no fortress 3; a forge of the kind already 0x280A; the guild
// checks (0x2806 / 0x2817, as SiegeForgeJob_CheckGuild); no forge row of the item at the
// fortress 3; an item of the wrong kind (the first kind refuses, the second needs the TypeID
// 3-3-3-2; the item reference is not checked for NULL) 3; a count above 20 0x2816. The costs
// are the row's gold, GP and minutes times the count (unsigned), times 0.85 when a member of the
// owner guild has the siege authority, truncated. Gold above the player's (64-bit) 0x280F, GP
// above the guild's GatheredSP (signed) 0x280E. Else PostItemForgeAdd from now to now + the
// time: its result when non-zero, else the error 2. The error: {kind, 2, WORD error}.
int SiegeForgeJob_Add(CSiegeFortressMgr* pMgr, CGObjPC* pPC, CMsg* pMsg, BYTE byKind,
                      BOOL bForgeKind, BYTE byAuthority)
{
    DWORD dwFortressID;
    DWORD dwItemRefID;
    WORD wCount;
    *pMsg >> dwFortressID;
    *pMsg >> dwItemRefID;
    *pMsg >> wCount;
    DWORD dwError;
    if (pMgr->IsSiegeRunning())
        return SiegeJob_SendError(pPC, byKind, 0x2818);
    CSiegeFortress* pFortress = pMgr->FindFortress(dwFortressID);
    if (!pFortress)
        return SiegeJob_SendError(pPC, byKind, 3);
    if (pFortress->FindItemForge(bForgeKind))
        return SiegeJob_SendError(pPC, byKind, 0x280A);
    CGuild* pGuild = pFortress->GetOwnerGuild();
    if (!pGuild || pGuild->GetID() != pPC->GetGuildID())
        return SiegeJob_SendError(pPC, byKind, 0x2806);
    if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()) &&               // slot 224
        !(pGuild->GetMemberSiegeAuthority((DWORD)pPC->GetID64()) & byAuthority))
        return SiegeJob_SendError(pPC, byKind, 0x2817);
    const RefSiegeFortressItemForgeData* pRow =
        (const RefSiegeFortressItemForgeData*)GetSingleton_CGameReferenceData()->FindItemForge(dwItemRefID,
                                                                                               dwFortressID);  // sub_63BCA0
    if (!pRow)
        return SiegeJob_SendError(pPC, byKind, 3);
    WORD wTypeID = GetSingleton_CGameReferenceData()
                       ->FindRefObj((int)dwItemRefID)->TypeID;
    BOOL bType = TypeID_Is3_3_3(&wTypeID) && (wTypeID & 0xF800) == 0x1000;
    if (bType != bForgeKind)
        return SiegeJob_SendError(pPC, byKind, 3);
    if (wCount > 20)
        return SiegeJob_SendError(pPC, byKind, 0x2816);
    float fRate = pGuild->HasMemberWithSiegeAuthority(byAuthority) ? 0.85f : 1.0f;
    DWORD dwCount = wCount;
    DWORD dwGold = (DWORD)(__int64)((double)(DWORD)(dwCount * pRow->ReqGold) * fRate);
    int nGP = (int)(__int64)((double)(DWORD)(dwCount * pRow->ReqGP) * fRate);
    if (pPC->GetPCRecord()->RemainGold < (__int64)dwGold)
        return SiegeJob_SendError(pPC, byKind, 0x280F);
    if (pGuild->m_pRecord->GatheredSP < nGP)
        return SiegeJob_SendError(pPC, byKind, 0x280E);
    DWORD dwSeconds =
        (DWORD)(__int64)((double)(DWORD)(60 * dwCount * pRow->ForgeTimeMin) * fRate);
    CDateTime dtNow = CDateTime::GetCurrent();
    TIMESTAMP_STRUCT tsStart;
    SiegeForge_GetTimestamp(dtNow, &tsStart);
    dtNow += CTimeSpan(0, 0, 0, (int)dwSeconds);                            // sub_975400
    TIMESTAMP_STRUCT tsFinish;
    SiegeForge_GetTimestamp(dtNow, &tsFinish);
    int nResult = pFortress->PostItemForgeAdd(&tsFinish, pPC, dwItemRefID, wCount, &tsStart,
                                              dwGold, (DWORD)nGP);          // Initialize_10
    if (nResult)
        return nResult;
    dwError = 2;
    return SiegeJob_SendError(pPC, byKind, dwError);
}

} // namespace

// sub_632660 (the job of the kind 14, 0xB05E; packet in eax, player in ebx, manager pushed; chunk
// 109): a forge of the first kind; siege authority bit 8 (and the discount of sub_5D13C0).
int CSiegeFortressMgr::Sub632660(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Add(this, pPC, pMsg, 14, FALSE, 0x08);
}

// sub_632A50 (kind 18): the twin for the second forge kind; siege authority bit 0x10 (sub_5D1350).
int CSiegeFortressMgr::Sub632A50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Add(this, pPC, pMsg, 18, TRUE, 0x10);
}

// sub_6324A0 (the job of the kind 13, 0xB05E; packet in eax, player in edi, manager pushed):
// the info of the first item forge kind (WriteItemForgeInfo0). eax: the send's result.
int CSiegeFortressMgr::Sub6324A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_SendInfo(this, pPC, pMsg, 13, FALSE);
}

// sub_632580 (kind 17): the twin of sub_6324A0 for the second forge kind.
int CSiegeFortressMgr::Sub632580(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_SendInfo(this, pPC, pMsg, 17, TRUE);
}

// sub_632E50 (the job of the kind 15, 0xB05E; packet in eax, player in edi, manager pushed):
// the removal of the first forge kind; siege authority bit 8.
int CSiegeFortressMgr::Sub632E50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Remove(this, pPC, pMsg, 15, FALSE, 0x08);
}

// sub_632FE0 (kind 19): the twin for the second forge kind; siege authority bit 0x10.
int CSiegeFortressMgr::Sub632FE0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Remove(this, pPC, pMsg, 19, TRUE, 0x10);
}

// sub_633170 (the job of the kind 16, 0xB05E; packet in eax; manager, player pushed): the
// collection of the first forge kind; siege authority bit 8.
int CSiegeFortressMgr::Sub633170(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Collect(this, pPC, pMsg, 16, FALSE, 0x08);
}

// sub_6333C0 (kind 20): the twin for the second forge kind; siege authority bit 0x10.
int CSiegeFortressMgr::Sub6333C0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    return SiegeForgeJob_Collect(this, pPC, pMsg, 20, TRUE, 0x10);
}

// sub_634020 (the job of the kind 23, 0xB05E; packet in eax, player in edi, manager and game ID
// pushed): the fortress ID; the object of the game ID must be a barricade (slot 254, else
// 0x282B) of the player's guild (0x282C) and the player a siege commander, deputy or
// authority 4 of his guild (0x282F; a missing guild member is asserted, then read); a missing
// fortress or a structure in state 1 gives 3. Else the structure's HP become 0, its state 1, and
// PostStructRemove's result is returned. The error: {23, 2, WORD error}.
int CSiegeFortressMgr::Sub634020(CGObjPC* pPC, CMsg* pMsg, DWORD dwGameID)
{
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    DWORD dwError;
    CGObjChar* pObj = CGame::FindObjectByID(dwGameID);
    if (!pObj || !pObj->IsSiegeStructType6())
    {
        dwError = 0x282B;
    }
    else
    {
        CGObjSiegeStruct* pStruct = static_cast<CGObjSiegeStruct*>(pObj);
        DWORD dwOwnerGuildID = pStruct->GetOwnerGuildID();
        if (pPC->GetGuildID() != dwOwnerGuildID)
        {
            dwError = 0x282C;
        }
        else
        {
            CGuild* pGuild = pPC->m_pGuildMember;
            GuildMember* pMember = pGuild->FindMember((DWORD)pPC->GetID64());
            if (!pMember)
                BSAssertFail();
            if (!pMember->IsSiegeCommander() && !pMember->IsSiegeDeputy()
                && !pMember->IsSiegeAuthority4())
            {
                dwError = 0x282F;
            }
            else
            {
                CSiegeFortress* pFortress = FindFortress(dwFortressID);
                if (!pFortress || pStruct->GetState() == 1)
                {
                    dwError = 3;
                }
                else
                {
                    pStruct->SetCurHP(0);
                    pStruct->SetState(1, 0);
                    DWORD dwSpotID = pStruct->GetRefEventStructID();
                    return pFortress->PostStructRemove(dwSpotID, pPC);
                }
            }
        }
    }
    return SiegeJob_SendError(pPC, 23, dwError);
}

// sub_633610 (the job of the kind 6, __stdcall manager, player): the request state of the
// player's guild: {6, 1, the month / day / hour / minute bytes of the siege begin, the siege
// end, the period begin and the period end of the shard information, then 1, the FortressID
// and the RequestType of the guild's request (FindRequestOfGuild; its record asserted), or
// 0}; without a guild {6, 2, WORD 0x280B}. eax: the send's result.
int CSiegeFortressMgr::Sub633610(CGObjPC* pPC, CMsg* /*pMsg*/, CGObjChar* /*pNPC*/)
{
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return SiegeJob_SendError(pPC, 6, 0x280B);
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    BYTE byValue = 6;
    pAck->WriteBytes(&byValue, 1);
    BYTE byResult = 1;
    pAck->WriteBytes(&byResult, 1);
    const sShardInfo& info = GetSingleton_CMainProcess()->GetShardInfo();
    const SYSTEMTIME* apTime[4] =
    {
        &info.stSiegeBegin, &info.stSiegeEnd, &info.stPeriodBegin, &info.stPeriodEnd,
    };
    for (int i = 0; i < 4; ++i)
    {
        // One byte per write, like the binary.
        byValue = (BYTE)apTime[i]->wMonth;
        pAck->WriteBytes(&byValue, 1);
        byValue = (BYTE)apTime[i]->wDay;
        pAck->WriteBytes(&byValue, 1);
        byValue = (BYTE)apTime[i]->wHour;
        pAck->WriteBytes(&byValue, 1);
        byValue = (BYTE)apTime[i]->wMinute;
        pAck->WriteBytes(&byValue, 1);
    }
    SiegeFortressRequest* pRequest = FindRequestOfGuild(pGuild->GetID());
    if (!pRequest)
    {
        byValue = 0;
        pAck->WriteBytes(&byValue, 1);
    }
    else
    {
        if (!pRequest->GetRecord())
            BSAssertFail();
        BYTE byType = pRequest->GetRecord()->RequestType;
        if (!pRequest->GetRecord())
            BSAssertFail();
        DWORD dwFortressID = (DWORD)pRequest->GetRecord()->FortressID;
        byValue = 1;
        pAck->WriteBytes(&byValue, 1);
        pAck->WriteBytes(&dwFortressID, 4);
        pAck->WriteBytes(&byType, 1);
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_633910 (the job of the kind 7; packet in edx, NPC in ecx, player in edi, manager pushed):
// the fortress ID and the request type. A guild asks to take part in the siege: outside the
// request period 0x2814, no fortress 3, an NPC that is not the fortress's request NPC 0x283A,
// no guild 0x280B, a guild that holds a fortress or this one 0x2811, a type that is not its
// alliance state with the fortress 0x2812, not the master 0x2807, a guild level below 3
// 0x280C, fewer than 7 members (the low byte of the count) 0x280D, for type 0 less gold than
// the fortress's RequestFee 0x280F, a request already made 0x2810; else the request job
// (PostRequestAdd; 2 when it fails). The error: {7, 2, WORD error}. eax: a leftover on success
// (the dispatcher ignores it).
int CSiegeFortressMgr::Sub633910(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC)
{
    DWORD dwFortressID;
    BYTE byType;
    *pMsg >> dwFortressID;
    *pMsg >> byType;
    if (!IsRequestPeriod())
        return SiegeJob_SendError(pPC, 7, 0x2814);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return SiegeJob_SendError(pPC, 7, 3);
    std::string strName(pNPC->GetCodeName());
    if (!GetSingleton_CGameReferenceData()->IsFortressRequestNPC(dwFortressID, strName))
    {
        return SiegeJob_SendError(pPC, 7, 0x283A);
    }
    DWORD dwError;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        dwError = 0x280B;
    else if (CGuild::HasFortress(pGuild))
        dwError = 0x2811;
    else if (pFortress->GetGuildID() == pGuild->GetID())
        dwError = 0x2811;
    else if ((DWORD)byType != (DWORD)pFortress->IsAllianceGuild(pGuild->GetID()))
        dwError = 0x2812;
    else if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        dwError = 0x2807;
    else if (CGuild::GetLevelChecked(pGuild) < 3)
        dwError = 0x280C;
    else if ((BYTE)pGuild->m_mapMember.size() < 7)
        dwError = 0x280D;
    else
    {
        BOOL bGold = TRUE;
        if (!byType)
        {
            const RefSiegeFortress* pRef = pFortress->GetRef();
            if (!pRef)
                BSAssertFail();
            bGold = pPC->GetPCRecord()->RemainGold >= (__int64)(DWORD)pRef->RequestFee;
        }
        if (!bGold)
            dwError = 0x280F;
        else if (FindRequestOfGuild(pGuild->GetID()))
            dwError = 0x2810;
        else if (pFortress->PostRequestAdd(pGuild->GetID(), pPC, byType))
            return 1;
        else
            dwError = 2;
    }
    return SiegeJob_SendError(pPC, 7, dwError);
}

// sub_633C40 (the job of the kind 8; NPC in ecx, player in edi; manager, packet pushed): the
// fortress ID. The guild's request is withdrawn: outside the request period 0x2814, no fortress
// 3, not the fortress's request NPC 0x283B, no guild 0x280B, not the master 0x2807, the
// fortress's own guild 0x2811, no request 0x2813, a request for another fortress 3; else the
// remove job (PostRequestRemove with the player's guild ID; 2 when it fails). The error: {8, 2,
// WORD error}. eax: a leftover on success.
int CSiegeFortressMgr::Sub633C40(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC)
{
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    if (!IsRequestPeriod())
        return SiegeJob_SendError(pPC, 8, 0x2814);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return SiegeJob_SendError(pPC, 8, 3);
    std::string strName(pNPC->GetCodeName());
    if (!GetSingleton_CGameReferenceData()->IsFortressRequestNPC(dwFortressID, strName))
    {
        return SiegeJob_SendError(pPC, 8, 0x283B);
    }
    DWORD dwError;
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
    {
        dwError = 0x280B;
    }
    else if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
    {
        dwError = 0x2807;
    }
    else if (pFortress->GetGuildID() == pGuild->GetID())
    {
        dwError = 0x2811;
    }
    else
    {
        SiegeFortressRequest* pRequest = FindRequestOfGuild(pGuild->GetID());
        if (!pRequest)
        {
            dwError = 0x2813;
        }
        else
        {
            // sub_627B80 folded: the FortressID of the request's record (asserted).
            if (!pRequest->GetRecord())
                BSAssertFail();
            if ((DWORD)pRequest->GetRecord()->FortressID != pFortress->GetFortressID())
                dwError = 3;
            else if (pFortress->PostRequestRemove(pPC->GetGuildID(), pPC))
                return 1;
            else
                dwError = 2;
        }
    }
    return SiegeJob_SendError(pPC, 8, dwError);
}

// sub_633EC0 (the job of the kind 22; packet in eax, player in esi; manager, game ID pushed): the
// fortress ID. A siege object of the player's guild is removed: no object or not a siege object
// (slot 241) 0x282A, another guild's object 0x282C, a member (asserted) who is neither the
// commander nor authority 4 0x282E, no fortress 3; else PostObjectRemove of the object's ID
// (its result is returned). The error: {22, 2, WORD error} and the send's result.
int CSiegeFortressMgr::Sub633EC0(CGObjPC* pPC, CMsg* pMsg, DWORD dwGameID)
{
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    DWORD dwError;
    CGObjChar* pObj = CGame::FindObjectByID(dwGameID);
    if (!pObj || !pObj->IsSiegeObject())
    {
        dwError = 0x282A;
    }
    else
    {
        CGObjSiegeObject* pSiegeObj = static_cast<CGObjSiegeObject*>(pObj);
        DWORD dwOwnerGuildID = pSiegeObj->GetOwnerGuildID();
        if (pPC->GetGuildID() != dwOwnerGuildID)
        {
            dwError = 0x282C;
        }
        else
        {
            CGuild* pGuild = pPC->m_pGuildMember;
            GuildMember* pMember = pGuild->FindMember((DWORD)pPC->GetID64());
            if (!pMember)
                BSAssertFail();
            if (!pMember->IsSiegeCommander() && !pMember->IsSiegeAuthority4())
            {
                dwError = 0x282E;
            }
            else
            {
                CSiegeFortress* pFortress = FindFortress(dwFortressID);
                if (pFortress)
                    return pFortress->PostObjectRemove(pSiegeObj->GetSiegeObjectID(), pPC);
                dwError = 3;
            }
        }
    }
    return SiegeJob_SendError(pPC, 22, dwError);
}

// sub_6341B0 (the job of the kind 10, 0xB05E; packet in eax, player in ebx, manager pushed): the
// fortress ID and the spot ID. No spot entry 3, no reference object of its structure 0x281E, a
// structure of TypeID 1-2-5-6 refused (0x281F: only that type is built here), a spot of another
// fortress 0x2820; else BuildStruct of the structure for the player's guild (its result is
// ignored) when the fortress exists, and 1 (also without the fortress). The error: {10, 2, WORD
// error} and 0.
int CSiegeFortressMgr::Sub6341B0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    DWORD dwSpotID;
    *pMsg >> dwFortressID;
    *pMsg >> dwSpotID;
    DWORD dwError;
    const BYTE* pEntry = GetSingleton_CGameReferenceData()->Find0D0(dwSpotID);
    if (!pEntry)
    {
        dwError = 3;
    }
    else
    {
        const RefObjChar* pRefObj = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindObjByCodeName(SiegeSpot_GetStructCodeName(pEntry));
        if (!pRefObj)
        {
            dwError = 0x281E;
        }
        else
        {
            WORD wTypeID = pRefObj->TypeID;
            if (!TypeID_Is1_2_5_6(&wTypeID))
            {
                dwError = 0x281F;
            }
            else if (GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(SiegeSpot_GetWorldCodeName(pEntry))
                     != dwFortressID)
            {
                dwError = 0x2820;
            }
            else
            {
                CSiegeFortress* pFortress = FindFortress(dwFortressID);
                if (pFortress)
                {
                    pFortress->BuildStruct(pPC, pPC->GetGuildID(), dwSpotID,
                                           (DWORD)pRefObj->ID, (DWORD)pRefObj->MaxHP);
                }
                return 1;
            }
        }
    }
    return SiegeJob_Refuse(pPC, 10, dwError);
}

// sub_634350 (the job of the kind 11, 0xB05E; packet in ecx, manager and player pushed): the
// fortress ID, the spot ID and (forward) the upgrade level 0 .. 3. The checks in order: the spot
// entry (3), the reference object of its structure (0x2821), not of TypeID 1-2-5-6 (0x2822),
// TypeID 1-2-5-5 or no siege running (0x2818), the level (0x2824), the spot's fortress
// (0x2823), the fortress and its structure on the spot (3), full HP (0x2839), the structure's
// reference object, its upgrade entry and the upgrade's reference object of the level, the
// player's guild and guild member (3), a siege commander or authority 4 (0x2833), the upgrade's
// ReqLevel1 against the player's level (0x2834), Except_1 of the structure against the gold
// (0x2835), Except_2 against the guild's GatheredSP (0x2836), Except_3 against the minutes since
// the structure was made (0x2837). Then a SiegeFortressStruct of the upgrade (the owner guild of
// the structure, MakeDate now) goes to AddRequest (its result ignored) and 1. The error: {11, 2,
// WORD error} and 0.
int CSiegeFortressMgr::Sub634350(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    DWORD dwSpotID;
    *pMsg >> dwFortressID;
    *pMsg >> dwSpotID;
    const BYTE* pEntry = GetSingleton_CGameReferenceData()->Find0D0(dwSpotID);
    if (!pEntry)
        return SiegeJob_Refuse(pPC, 11, 3);
    const RefObjChar* pRefObj = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindObjByCodeName(SiegeSpot_GetStructCodeName(pEntry));
    if (!pRefObj)
        return SiegeJob_Refuse(pPC, 11, 0x2821);
    WORD wTypeID = pRefObj->TypeID;
    if (TypeID_Is1_2_5_6(&wTypeID))
        return SiegeJob_Refuse(pPC, 11, 0x2822);
    wTypeID = pRefObj->TypeID;
    if (!TypeID_Is1_2_5_5(&wTypeID) && IsSiegeRunning())
        return SiegeJob_Refuse(pPC, 11, 0x2818);
    BYTE byLevel = pMsg->ReadForwardOnly<BYTE>();
    if (byLevel > 3)
        return SiegeJob_Refuse(pPC, 11, 0x2824);
    if (dwFortressID != GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(SiegeSpot_GetWorldCodeName(pEntry)))
        return SiegeJob_Refuse(pPC, 11, 0x2823);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return SiegeJob_Refuse(pPC, 11, 3);
    CGObjSiegeStruct* pStruct =
        static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(SiegeSpot_GetID(pEntry)));
    if (!pStruct || pStruct->GetRefEventStructID() != SiegeSpot_GetID(pEntry))
        return SiegeJob_Refuse(pPC, 11, 3);
    int nMaxHP = pStruct->GetMaxHP();
    if (pStruct->GetCurHP() != nMaxHP)
        return SiegeJob_Refuse(pPC, 11, 0x2839);
    const RefObjChar* pStructRef = static_cast<const RefObjChar*>(pStruct->m_pRecord->m_pRefObj);
    if (!pStructRef)
        return SiegeJob_Refuse(pPC, 11, 3);
    const BYTE* pUpgrade;
    {
        std::string strCodeName(pStruct->GetCodeName());
        pUpgrade = GetSingleton_CGameReferenceData()->FindA34ByName(strCodeName);
    }
    if (!pUpgrade)
        return SiegeJob_Refuse(pPC, 11, 3);
    const RefObjChar* pNewRef = (const RefObjChar*)GetSingleton_CGameReferenceData()->FindObjByCodeName(SiegeUpgrade_GetLevelCodeName(pUpgrade, byLevel));
    if (!pNewRef)
        return SiegeJob_Refuse(pPC, 11, 3);
    CGuild* pGuild = pPC->m_pGuildMember;
    if (!pGuild)
        return SiegeJob_Refuse(pPC, 11, 3);
    GuildMember* pMember = pGuild->FindMember((DWORD)pPC->GetID64());
    if (!pMember)
        return SiegeJob_Refuse(pPC, 11, 3);
    if (!pMember->IsSiegeCommander() && !pMember->IsSiegeAuthority4())
        return SiegeJob_Refuse(pPC, 11, 0x2833);
    if (pNewRef->ReqLevel[0].Level > pPC->GetLevel())
        return SiegeJob_Refuse(pPC, 11, 0x2834);
    if ((__int64)(DWORD)pStructRef->Except[0].Value > pPC->GetPCRecord()->RemainGold)
        return SiegeJob_Refuse(pPC, 11, 0x2835);
    if ((DWORD)pStructRef->Except[1].Value > (DWORD)pGuild->m_pRecord->GatheredSP)
        return SiegeJob_Refuse(pPC, 11, 0x2836);

    // The minutes since the structure was made (as CSiegeFortress::WriteStructRemainTimes: the
    // components of now first, then the MakeDate).
    CDateTime dtCurrent = CDateTime::GetCurrent();
    WORD wYear = (WORD)dtCurrent.GetYear();
    WORD wMonth = (WORD)dtCurrent.GetMonth();
    WORD wDay = (WORD)dtCurrent.GetDay();
    WORD wHour = (WORD)dtCurrent.GetHour();
    WORD wMinute = (WORD)dtCurrent.GetMinute();
    WORD wSecond = (WORD)dtCurrent.GetSecond();
    const TIMESTAMP_STRUCT* pMade = pStruct->GetMakeDate();
    CDateTime dtMade(pMade->year, pMade->month, pMade->day, pMade->hour, pMade->minute,
                     pMade->second);
    CDateTime dtNow((short)wYear, wMonth, wDay, wHour, wMinute, wSecond);
    DWORD dwMinutes = (DWORD)(dtNow - dtMade).GetTotalMinutes();
    if ((DWORD)pStructRef->Except[2].Value > dwMinutes)
        return SiegeJob_Refuse(pPC, 11, 0x2837);

    SiegeFortressStruct* pRequest = SiegeFortressStruct::Alloc();
    pRequest->dwFortressID = dwFortressID;
    pRequest->dwOwnerGuildID = pStruct->GetOwnerGuildID();
    pRequest->dwRefEventStructID = SiegeSpot_GetID(pEntry);
    pRequest->dwRefObjID = (DWORD)pNewRef->ID;
    pRequest->nHP = pNewRef->MaxHP;
    pRequest->wState = 0;
    GM_GetLocalTimestamp(&pRequest->MakeDate);
    pFortress->AddRequest(pPC, pRequest, byLevel);
    return 1;
}

// sub_634850 (the job of the kind 24, 0xB05E; packet in eax, player in edi, manager pushed):
// {24, 1, the fortress ID, WriteStructRemainTimes} and 1 for a fortress, else {24, 2, WORD 3}
// and 0.
int CSiegeFortressMgr::Sub634850(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    BYTE byKind = 24;
    BYTE byResult;
    if (pFortress)
    {
        byResult = 1;
        pAck->WriteBytes(&byKind, 1);
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&dwFortressID, 4);
        pFortress->WriteStructRemainTimes(pAck);
        pPC->SendMsgToPeer(pAck);
        return 1;
    }
    DWORD dwError = 3;
    byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    pPC->SendMsgToPeer(pAck);
    return 0;
}

// sub_634950 (the job of the kind 12, 0xB05E; packet in eax, manager and player pushed): the
// repair of a structure. The fortress ID and the spot ID; while a siege runs 0x2818, no spot
// entry or structure 3, no reference object 0x2825, a spot of another fortress 0x2826, no gold
// 0x2830. Without the fortress: 1 and no answer. A destroyed structure (HP 0) must be revivable
// (slot 55, else 0x2832) and its CostRevive is taken from the gold first (0x2830 when it is
// more). CalcRepair's error (other than 1) is answered. Without HP to add the structure is
// revived with 1 HP when it was destroyed (else 0x2830); otherwise the cost and the revive cost
// become the pending gold of the structure (CLAMP 1 .. the player's gold, the original line
// 3891) and the HP are added. Then the state 0 (forced) and PostStructUpdate with 12 (its result
// ignored): 1. The error: {12, 2, WORD error} and 0.
int CSiegeFortressMgr::Sub634950(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    DWORD dwFortressID;
    DWORD dwSpotID;
    *pMsg >> dwFortressID;
    *pMsg >> dwSpotID;
    DWORD dwError = 1;
    if (IsSiegeRunning())
        return SiegeJob_Refuse(pPC, 12, 0x2818);
    const BYTE* pEntry = GetSingleton_CGameReferenceData()->Find0D0(dwSpotID);
    if (!pEntry)
        return SiegeJob_Refuse(pPC, 12, 3);
    if (!GetSingleton_CGameReferenceData()->FindObjByCodeName(SiegeSpot_GetStructCodeName(pEntry)))
        return SiegeJob_Refuse(pPC, 12, 0x2825);
    if (dwFortressID != GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(SiegeSpot_GetWorldCodeName(pEntry)))
        return SiegeJob_Refuse(pPC, 12, 0x2826);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return 1;
    CGObjSiegeStruct* pStruct = static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(dwSpotID));
    if (!pStruct)
        return SiegeJob_Refuse(pPC, 12, 3);
    __int64 nGold = pPC->GetPCRecord()->RemainGold;
    if (nGold <= 0)
        return SiegeJob_Refuse(pPC, 12, 0x2830);
    DWORD dwRevive = 0;
    if (!pStruct->GetCurHP())
    {
        if (!pStruct->CanRevive())
            return SiegeJob_Refuse(pPC, 12, 0x2832);
        if (!pStruct->m_pRecord->m_pRefObj)
            BSAssertFail();
        dwRevive = (DWORD)pStruct->m_pRecord->m_pRefObj->CostRevive;
        if ((__int64)dwRevive > nGold)
            return SiegeJob_Refuse(pPC, 12, 0x2830);
        nGold -= dwRevive;
        if (nGold < 0)
            BSAssertFail();
    }
    int nHP = 0;
    DWORD dwCost = pStruct->CalcRepair(nGold, &nHP, (WORD*)&dwError);
    if ((WORD)dwError != 1)
        return SiegeJob_Refuse(pPC, 12, dwError);
    if (!nHP)
    {
        if (!dwRevive)
            return SiegeJob_Refuse(pPC, 12, 0x2830);
        pStruct->Recover(1, 0, 0x200);
    }
    else
    {
        DWORD dwTotal = dwCost + dwRevive;
        __int64 nMax = pPC->GetPCRecord()->RemainGold;
        __int64 nPending;
        if (nMax < 1)
        {
            NetEngineLog(0x2000001,
                         "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                         1.0, (double)nMax,
                         "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\"
                         "SiegeFortressMgr.cpp",
                         3891);
            nPending = 1;
        }
        else
        {
            nPending = dwTotal < 1 ? 1 : dwTotal;
        }
        nMax = pPC->GetPCRecord()->RemainGold;
        if (nPending >= nMax)
            nPending = nMax;
        pStruct->m_nPendingGold = nPending;
        pStruct->Recover(nHP, 0, 0x200);
    }
    pStruct->SetState(0, 1);
    pFortress->PostStructUpdate(pPC, pStruct, 0x0C);
    return 1;
}

// sub_634C90 (the job of the kind 21, 0xB05E; packet in eax, player in ebx; manager, NPC
// pushed): the fortress ID and the new state (WORD). The NPC's reference object names its event
// zone (OrgObjCodeName128); no reference object 3, no zone 0x2828 (0x2827 for a state other than
// 0), a zone of another fortress 0x2829, no structure on the zone's spot 3, a structure whose
// state has bit 0 set 0x283C (the error: {21, 2, WORD error}, the send's result). Without the
// fortress 0. Else SetState with the state; PostStructUpdate with 0x15 when it returned 1 (its
// result returned), else SetState's result.
int CSiegeFortressMgr::Sub634C90(CGObjPC* pPC, CMsg* pMsg, CGObjChar* pNPC)
{
    DWORD dwFortressID;
    WORD wState;
    *pMsg >> dwFortressID;
    *pMsg >> wState;
    const RefObjCommon* pRefObj = pNPC->m_pRecord->m_pRefObj;
    if (!pRefObj)
        return SiegeJob_SendError(pPC, 21, 3);
    const BYTE* pZone = GetSingleton_CGameReferenceData()->FindEventZoneByName(pRefObj->OrgObjCodeName128);
    if (!pZone)
        return SiegeJob_SendError(pPC, 21, (WORD)(0x2828 - (wState != 0)));
    if (dwFortressID != GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(SiegeSpot_GetWorldCodeName(pZone)))
        return SiegeJob_SendError(pPC, 21, 0x2829);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return 0;
    CGObjSiegeStruct* pStruct =
        static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(SiegeSpot_GetID(pZone)));
    if (!pStruct)
        return SiegeJob_SendError(pPC, 21, 3);
    if (pStruct->GetState() & 1)
        return SiegeJob_SendError(pPC, 21, 0x283C);
    int nResult = pStruct->SetState(wState, 0);
    if (nResult == 1)
        return pFortress->PostStructUpdate(pPC, pStruct, 0x15);
    return nResult;
}

// sub_634E30 (the GM command's kind 21; packet in eax; manager, player pushed): the fortress ID,
// the spot ID and the state (BYTE, 0 or 2; any other: 0). No spot entry, a spot of another
// fortress or no structure on the spot: 0; without the fortress 1. Else SetState with the state
// and, when it returned 1, PostStructUpdate with 0x15 for the player (pNPC; its result
// ignored): 1.
int CSiegeFortressMgr::Sub634E30(CGObjPC* /*pPC*/, CMsg* pMsg, CGObjChar* pNPC)
{
    DWORD dwFortressID;
    DWORD dwSpotID;
    BYTE byState;
    *pMsg >> dwFortressID;
    *pMsg >> dwSpotID;
    *pMsg >> byState;
    if (byState != 2 && byState != 0)
        return 0;
    const BYTE* pEntry = GetSingleton_CGameReferenceData()->Find0D0(dwSpotID);
    if (!pEntry)
        return 0;
    if (dwFortressID != GetSingleton_CGameReferenceData()->FindFortressIDOfWorld(SiegeSpot_GetWorldCodeName(pEntry)))
        return 0;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return 1;
    CGObjSiegeStruct* pStruct =
        static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(SiegeSpot_GetID(pEntry)));
    if (!pStruct)
        return 0;
    if (pStruct->SetState(byState, 0) == 1)
        pFortress->PostStructUpdate(static_cast<CGObjPC*>(pNPC), pStruct, 0x15);
    return 1;
}

// sub_634F60 (fortress ID in eax; the manager and the spot ID pushed): PostStructRemove of the
// spot without a player when the fortress exists.
void CSiegeFortressMgr::Sub634F60(DWORD dwFortressID, DWORD dwRefEventStructID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
        pFortress->PostStructRemove(dwRefEventStructID, NULL);
}

// sub_635100 (chunk 94; fortress ID in eax, the manager and the object ID pushed).
void CSiegeFortressMgr::RemoveObject(DWORD dwFortressID, DWORD dwObjectID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
        pFortress->PostObjectRemove(dwObjectID, NULL);
}

// sub_635130 (chunk 94): an unknown object asserts. eax as RemoveObject.
void CSiegeFortressMgr::SaveObject(DWORD dwFortressID, DWORD dwObjectID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return;
    CGObjSiegeObject* pObject = pFortress->FindObject(dwObjectID);
    if (pObject)
        pFortress->PostObjectUpdate(pObject);
    else
        BSAssertFail();
}

// sub_634F90 (fortress ID in eax; the manager and the spot ID pushed): PostStructUpdate of the
// structure of the spot without a player and with the value 0. eax: as Sub634F60.
void CSiegeFortressMgr::SaveStruct(DWORD dwFortressID, DWORD dwRefEventStructID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
    {
        CGObjSiegeStruct* pStruct =
            static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(dwRefEventStructID));
        if (pStruct)
            pFortress->PostStructUpdate(NULL, pStruct, 0);
    }
}

// sub_634FD0 (__stdcall manager, fortress ID, spot ID): a destroyed structure of type 5 is
// replaced: the reference object of the destroyed structure (the upgrade entry of its code name,
// std::string +0x20) becomes a SiegeFortressStruct (no owner guild, HP 0, MakeDate now) that
// goes to AddRequest without a player and with the value 0. Nothing without the fortress, the
// structure, a structure of another type, the entry or the reference object.
void CSiegeFortressMgr::Sub634FD0(DWORD dwFortressID, DWORD dwRefEventStructID)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return;
    CGObjSiegeStruct* pStruct =
        static_cast<CGObjSiegeStruct*>(pFortress->FindStruct(dwRefEventStructID));
    if (!pStruct || !pStruct->IsSiegeStructType5())
        return;
    const BYTE* pUpgrade;
    {
        std::string strCodeName(pStruct->GetCodeName());
        pUpgrade = GetSingleton_CGameReferenceData()->FindA34ByName(strCodeName);
    }
    if (!pUpgrade)
        return;
    const RefObjCommon* pRefObj = (const RefObjCommon*)GetSingleton_CGameReferenceData()->FindObjByCodeName(SiegeUpgrade_GetBaseCodeName(pUpgrade));
    if (!pRefObj)
        return;
    SiegeFortressStruct* pRequest = SiegeFortressStruct::Alloc();
    pRequest->dwFortressID = dwFortressID;
    pRequest->dwOwnerGuildID = 0;
    pRequest->dwRefEventStructID = pStruct->GetRefEventStructID();
    pRequest->dwRefObjID = (DWORD)pRefObj->ID;
    pRequest->nHP = 0;
    pRequest->wState = 0;
    GM_GetLocalTimestamp(&pRequest->MakeDate);
    pFortress->AddRequest(NULL, pRequest, 0);
}

// sub_6352C0 (fortress ID in eax, attacker in ecx, damage in ebx, manager pushed): the
// attacker's guild (the attacker is a player: TakeDamageInSiege checked it) adds the damage to
// its stone state of the fortress (PostStoneStateUpdate) or, without one, gets a new stone state
// (PostStoneStateAdd). A missing fortress is asserted.
void CSiegeFortressMgr::Sub6352C0(DWORD dwFortressID, CGObjChar* pAttacker, int nDamage)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pPC = static_cast<CGObjPC*>(pAttacker);
    // BUG(GS-2352): the test is the stone state's AccumulateDamage, not the stone state itself:
    // a guild whose stone state holds 0 damage gets one more stone state (and record) per hit.
    if (!pFortress->GetStoneStateDamage(pPC->GetGuildID()))
    {
        pFortress->PostStoneStateAdd(nDamage, pPC);
        return;
    }
    SiegeFortressStoneState* pStoneState = pFortress->FindStoneState(pPC->GetGuildID());
    if (pStoneState)
    {
        pStoneState->AddDamage(nDamage);
        pFortress->PostStoneStateUpdate(pStoneState);
    }
}

// ---------------------------------------------------------------------------------------------
// Chunk 76: the guild introduction, bless buff and dungeon jobs of the NPC request 0x705E and
// the fortress queries of sub_4C93D0 / the guild code.

// sub_62F940 (the job of the kind 25, 0xB05E; packet in eax, player in ebx, manager pushed): the
// introduction of the fortress for a member of its owner guild: {25, 1, DWORD fortress ID, the
// text}; {25, 2, WORD 0x2806} for another guild, {25, 2, WORD 3} without the fortress. Asserted
// without the player or the answer. eax: the send's result.
int CSiegeFortressMgr::Sub62F940(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
        return BSAssertFail();
    BYTE byKind = 25;
    pAck->WriteBytes(&byKind, 1);
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    BYTE byResult;
    if (pFortress)
    {
        CGuild* pGuild = pFortress->GetOwnerGuild();
        if (pGuild && pGuild->GetID() == pPC->GetGuildID())
        {
            byResult = 1;
            pAck->WriteBytes(&byResult, 1);
            pAck->WriteBytes(&dwFortressID, 4);
            *pAck << pFortress->GetGuildIntroduction();
        }
        else
        {
            DWORD dwError = 0x2806;
            byResult = 2;
            pAck->WriteBytes(&byResult, 1);
            pAck->WriteBytes(&dwError, 2);
        }
    }
    else
    {
        DWORD dwError = 3;
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&dwError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_62FA80 (the job of the kind 26, 0xB05E; packet in ecx, player in edi, manager pushed): the
// fortress ID and the new introduction text. No fortress {26, 2, WORD 3}; another guild 0x2806;
// not the guild master (slot 224) 0x2807; no record or IntroductionModificationPermission not 1
// 0x284C; a text longer than 0x78 0x283F; else PostModifyIntroduction and the answer is released
// unsent. Asserted without the player or the answer. eax: a leftover (the binary's function
// ends with the string's destructor), kept for the kind table's shared int; CGObjPC::
// OnSiegeNPCReq (0x519E60) passes it on to the player's message handler table.
int CSiegeFortressMgr::Sub62FA80(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
    {
        BSAssertFail();
        return 0;
    }
    std::string strText;
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    *pMsg >> strText;
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        BSAssertFail();
        return 0;
    }
    BYTE byKind = 26;
    pAck->WriteBytes(&byKind, 1);
    BYTE byResult = 2;
    DWORD dwError;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        dwError = 3;
    }
    else
    {
        CGuild* pGuild = pFortress->GetOwnerGuild();
        if (!pGuild || pPC->GetGuildID() != pGuild->GetID())
        {
            dwError = 0x2806;
        }
        else if (!pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
        {
            dwError = 0x2807;
        }
        else
        {
            CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
            if (!pRecord || pRecord->IntroductionModificationPermission != 1)
            {
                dwError = 0x284C;
            }
            else if (strText.size() > 0x78)
            {
                dwError = 0x283F;
            }
            else
            {
                pFortress->PostModifyIntroduction(pPC, &strText);
                g_pBSNet->ReleaseMsg(pAck);
                return 0;
            }
        }
    }
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    pPC->SendMsgToPeer(pAck);
    return 0;
}

// sub_62FD50 (chunk 94; the job of the kind 27, 0xB05E; packet in eax, player in edi, manager
// pushed): the fortress ID is read before the answer is allocated. {27, 1, the GP history list
// of the owner guild} when the player belongs to the owner guild, else {27, 2, WORD 0x2806};
// {27, 2, WORD 3} without the fortress. Asserted without the player or the answer. eax: the
// send's result.
int CSiegeFortressMgr::Sub62FD50(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
        return BSAssertFail();
    BYTE byKind = 27;
    pAck->WriteBytes(&byKind, 1);
    BYTE byResult;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
    {
        CGuild* pGuild = pFortress->GetOwnerGuild();
        if (pGuild && pGuild->GetID() == pPC->GetGuildID())
        {
            byResult = 1;
            pAck->WriteBytes(&byResult, 1);
            pGuild->WriteGPHistoryList(pAck);
        }
        else
        {
            WORD wError = 0x2806;
            byResult = 2;
            pAck->WriteBytes(&byResult, 1);
            pAck->WriteBytes(&wError, 2);
        }
    }
    else
    {
        WORD wError = 3;
        byResult = 2;
        pAck->WriteBytes(&byResult, 1);
        pAck->WriteBytes(&wError, 2);
    }
    return pPC->SendMsgToPeer(pAck);
}

// sub_62FE70 (the job of the kind 28, 0xB05E; player in eax; manager, packet pushed): the
// fortress ID and the bless ID. No fortress 3; no guild for the record's TempGuildID (else
// GuildID) 0x2806; a player of neither the guild nor its alliance 0x283D; no bless row 0x2840; a
// bless row of another fortress 3. A siege bless buff already on the player, or a buff that
// cannot be applied, answers CGObjPC::SendError(0xB070, 0x300C) and returns its result. The bless
// skill not ready (IsSkillReady(skill, 0, 1)) 0x284A, less gold than NeedGold 0x280F, no guild
// 0x280B, less GatheredSP than NeedGP 0x280E; else PostQuery6 with the BlessID: its non-zero
// result is returned without an answer, 0 becomes 0x2841. The error: {28, 2, WORD error}; without
// the answer the packet is marked read and the code asserts. Asserted without the player.
int CSiegeFortressMgr::Sub62FE70(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    DWORD dwBlessID;
    *pMsg >> dwFortressID;
    *pMsg >> dwBlessID;
    DWORD dwError;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        dwError = 3;
        goto SendError;
    }
    {
        DWORD dwGuildID;
        if (AssertedRecord(pFortress->GetRecord())->TempGuildID)
            dwGuildID = AssertedRecord(pFortress->GetRecord())->TempGuildID;
        else
            dwGuildID = AssertedRecord(pFortress->GetRecord())->GuildID;
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(dwGuildID);
        if (!pGuild)
        {
            dwError = 0x2806;
            goto SendError;
        }
        if (pGuild->GetID() != pPC->GetGuildID()
            && pGuild->GetAllianceIDChecked() != pPC->GetAllianceID())
        {
            dwError = 0x283D;
            goto SendError;
        }
        CReferenceData* pRefData =
            GetSingleton_CGameReferenceData();
        RefSiegeBlessBuffData* pBless = pRefData->FindSiegeBlessBuff(dwBlessID);
        if (!pBless)
        {
            dwError = 0x2840;
            goto SendError;
        }
        if ((DWORD)pBless->FortressID != dwFortressID)
        {
            dwError = 3;
            goto SendError;
        }
        // sub_46C1F0: find in the skill map +0x888, NULL for an unknown ID.
        const CReferenceData::RefSkillMap& skills =
            GetSingleton_CGameReferenceData()->m_mapSkill;
        CReferenceData::RefSkillMap::const_iterator itSkill = skills.find(pBless->RefBlessBuffID);
        const RefSkill* pSkill =
            itSkill == skills.end() ? NULL : itSkill->second;
        CGCharSkillBlock::ActionList& buffs = pPC->m_SkillBlock.m_listBuff;
        for (CGCharSkillBlock::ActionList::iterator it = buffs.begin(); it != buffs.end(); ++it)
        {
            Skill::sSkillActor* pAction = *it;
            if (!pAction)
                continue;
            DWORD dwSkillID = pAction->pTargetBlock->dwSkillID;
            if (GetSingleton_CGameReferenceData()->IsSiegeBlessBuff(dwSkillID) == 1)
                return pPC->SendError(0xB070, 0x300C);
        }
        if (!pPC->m_Block1F40.IsSkillReady(pSkill, 0, 1))
        {
            dwError = 0x284A;
            goto SendError;
        }
        if (!pPC->m_SkillBlock.CanApplyBuff(pSkill, pPC))
            return pPC->SendError(0xB070, 0x300C);
        if (pPC->GetPCRecord()->RemainGold < pBless->NeedGold)
        {
            dwError = 0x280F;
            goto SendError;
        }
        if (!pPC->m_pGuildMember)
        {
            dwError = 0x280B;
            goto SendError;
        }
        if (pPC->m_pGuildMember->m_pRecord->GatheredSP < pBless->NeedGP)
        {
            dwError = 0x280E;
            goto SendError;
        }
        int nResult = pFortress->PostQuery6(pPC, (DWORD)pBless->BlessID);
        if (nResult)
            return nResult;
        dwError = 0x2841;
    }
SendError:
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        pMsg->SkipRemaining();
        return BSAssertFail();
    }
    BYTE byKind = 28;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_6301A0 (chunk 94; the job of the kind 29, 0xB05E; player in ebx; manager, packet pushed):
// the dungeon of the fortress. Errors {29, 2, WORD}: 3 without the fortress, 0x280B for a
// player without a guild, 0x283D when neither the alliance nor the guild is the owner's,
// 0x2842 without the siege dungeon row. Else a dungeon count (0xFF without the record) at the
// row's MaxCreateCount or above is reset when it is outdated (PostQuery9), then {29, 1, the
// count, the dungeon's open byte (1 and m_by41, or 0), the entry kind of the player in the
// dungeon world (slot 27 with the layer of the dungeon key: 1 -> 1, 3 -> 0)}. Asserted without
// the player, the answer, the dungeon world or for another entry kind (the answer then leaks).
// eax: the send's result.
int CSiegeFortressMgr::Sub6301A0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    WORD wError;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        wError = 3;
    }
    else if (!pPC->m_pGuildMember)
    {
        wError = 0x280B;
    }
    // BUG(GS-3071): the alliance IDs are compared first: a player whose guild has no alliance
    // passes when the owner guild has none either (0 == 0), so any guild member gets the dungeon
    // answer and may reset the count.
    else if (pFortress->GetOwnerAllianceID() != pPC->GetAllianceID() &&
             pFortress->GetGuildID() != pPC->GetGuildID())
    {
        wError = 0x283D;
    }
    else
    {
        CReferenceData* pRefData =
            GetSingleton_CGameReferenceData();
        const RefSiegeDungeonData* pDungeon = pRefData->FindSiegeDungeon(dwFortressID);
        if (pDungeon)
        {
            BYTE byMax = pDungeon->MaxCreateCount;
            if (byMax)
            {
                CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
                BYTE byCount = pRecord ? pRecord->CreatedDungeonCount : 0xFF;
                if (byMax >= byCount && pFortress->IsDungeonCountOutdated())
                    pFortress->PostQuery9();
            }
            CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
            if (!pAck)
                return BSAssertFail();
            CInstanceSiegeFortress* pRecord = pFortress->GetRecord();
            BYTE byCount = pRecord ? pRecord->CreatedDungeonCount : 0xFF;
            BYTE byKind = 29;
            BYTE byResult = 1;
            pAck->WriteBytes(&byKind, 1);
            pAck->WriteBytes(&byResult, 1);
            pAck->WriteBytes(&byCount, 1);
            SiegeFortressDungeon& dungeon = pFortress->GetDungeon();
            if (dungeon.m_by40)
            {
                BYTE byOpen = 1;
                BYTE by41 = dungeon.m_by41;
                pAck->WriteBytes(&byOpen, 1);
                pAck->WriteBytes(&by41, 1);
            }
            else
            {
                BYTE byOpen = 0;
                pAck->WriteBytes(&byOpen, 1);
            }
            CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)pDungeon->WorldID);
            if (!pWorld)
                return BSAssertFail();
            DWORD dwLayer = HIWORD(dungeon.m_dw04);
            BYTE byEntry;
            switch (pWorld->GetEntryKind(pPC, &dwLayer))
            {
            case 1:
                byEntry = 1;
                break;
            case 3:
                byEntry = 0;
                break;
            default:
                return BSAssertFail();
            }
            pAck->WriteBytes(&byEntry, 1);
            return pPC->SendMsgToPeer(pAck);
        }
        wError = 0x2842;
    }
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        pMsg->SkipRemaining();
        return BSAssertFail();
    }
    BYTE byKind = 29;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&wError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_630760 (the job of the kind 31, 0xB05E; __stdcall manager, player, packet): the player
// enters the open dungeon of the fortress. Not alive (slot 62 not 1) 0x2848; no fortress 3; no
// guild of the player 0x2806; neither the owner guild nor its alliance 0x283D; no dungeon row,
// world or world reference 0x2842; the dungeon not open (m_Dungeon.m_by40) 0x2847; the world
// reference's WORD +0x24 equal to the enter count m_by41 0x2849. Slot 20 of the world (the layer
// of the dungeon key) 1 or 2: without m_dw3C 0x284B; else slot 27 (with that layer): 1 moves the
// player (slot 153, then slot 222 to the dungeon's region / position, mode 2) and counts the
// entry (eax: the move's); 3 checks EntryGold (0x280F) and the guild's GatheredSP against
// EntryGP (0x280E, the guild record read unchecked), then PostQuery8 (its non-zero result
// returned, 0 falls to 0x2848); any other kind returns kind - 3 without an answer. Another slot 20
// result 0x2848. The error: {31, 2, WORD error}; without the answer the packet is marked read and
// the code asserts. Asserted without the player.
int CSiegeFortressMgr::Sub630760(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    DWORD dwError;
    if (pPC->GetLifeState() != 1)
    {
        dwError = 0x2848;  // 0x6309A4
        goto SendError;
    }
    {
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
        {
            dwError = 3;
            goto SendError;
        }
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild(pPC->GetGuildID());
        if (!pGuild)
        {
            dwError = 0x2806;
            goto SendError;
        }
        if (pGuild->GetID() != pFortress->GetGuildID()
            && pGuild->GetAllianceIDChecked() != pFortress->GetOwnerAllianceID())
        {
            dwError = 0x283D;
            goto SendError;
        }
        CReferenceData* pRefData =
            GetSingleton_CGameReferenceData();
        RefSiegeDungeonData* pDungeon = pRefData->FindSiegeDungeon(dwFortressID);
        if (!pDungeon)
        {
            dwError = 0x2842;
            goto SendError;
        }
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)pDungeon->WorldID);
        if (!pWorld)
        {
            dwError = 0x2842;
            goto SendError;
        }
        const BYTE* pWorldRef =
            GetSingleton_CGameReferenceData()->FindWorldRef(pDungeon->WorldID);
        if (!pWorldRef)
        {
            dwError = 0x2842;
            goto SendError;
        }
        SiegeFortressDungeon& dungeon = pFortress->m_Dungeon;
        if (!dungeon.m_by40)
        {
            dwError = 0x2847;
            goto SendError;
        }
        if ((WORD)((const RefGameWorld*)pWorldRef)->WorldMaxUserCount == (WORD)dungeon.m_by41)
        {
            dwError = 0x2849;
            goto SendError;
        }
        WORD wEnter = (WORD)pWorld->CheckEnter(pPC, HIWORD(dungeon.m_dw04));
        if (wEnter == 1 || wEnter == 2)
        {
            if (!m_dw3C)
            {
                dwError = 0x284B;
                goto SendError;
            }
            DWORD dwLayer = HIWORD(dungeon.m_dw04);
            int nKind = pWorld->GetEntryKind(pPC, &dwLayer) - 1;
            if (nKind == 0)
            {
                pPC->SaveCurPosAsLastTelPosition();
                DWORD dwKey = GameWorld_MakeKey(LOWORD(dungeon.m_dw04), (WORD)dwLayer);
                int nResult = pPC->MoveTo(&dwKey, dungeon.m_w00, dungeon.m_vPos.x,
                                          dungeon.m_vPos.y, dungeon.m_vPos.z, 2);
                ++dungeon.m_by41;
                return nResult;
            }
            nKind -= 2;
            if (nKind)
                return nKind;
            if (pDungeon->EntryGold > pPC->GetPCRecord()->RemainGold)
            {
                dwError = 0x280F;
                goto SendError;
            }
            if (pDungeon->EntryGP > pGuild->m_pRecord->GatheredSP)
            {
                dwError = 0x280E;
                goto SendError;
            }
            int nResult = pFortress->PostQuery8(pPC);
            if (nResult)
                return nResult;
        }
        dwError = 0x2848;  // 0x6309A4
    }
SendError:
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        pMsg->SkipRemaining();
        return BSAssertFail();
    }
    BYTE byKind = 31;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_630AC0 (the job of the kind 32, 0xB05E; player in esi; manager, packet pushed): a player in
// the dungeon world of the fortress goes back to his return point A (layer 1, mode 2; eax: the
// move's result). Not alive 5; no fortress 3 (the record asserted); a player of neither the
// record's GuildID nor the owner alliance 0x283D; no dungeon row 0x2842; another world 3; no
// return point 5. The error: {32, 2, WORD error}; without the answer the packet is marked read
// and the code asserts. Asserted without the player.
int CSiegeFortressMgr::Sub630AC0(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
        return BSAssertFail();
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    GOBJ_POSITION pos;
    WORD wWorldID = *(const WORD*)pPC->GetWorldID(&pos);
    DWORD dwError;
    if (pPC->GetLifeState() != 1)
    {
        dwError = 5;
        goto SendError;
    }
    {
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
        {
            dwError = 3;
            goto SendError;
        }
        if (pPC->GetGuildID() != (DWORD)AssertedRecord(pFortress->GetRecord())->GuildID
            && pPC->GetAllianceID() != pFortress->GetOwnerAllianceID())
        {
            dwError = 0x283D;
            goto SendError;
        }
        CReferenceData* pRefData =
            GetSingleton_CGameReferenceData();
        RefSiegeDungeonData* pDungeon = pRefData->FindSiegeDungeon(dwFortressID);
        if (!pDungeon)
        {
            dwError = 0x2842;
            goto SendError;
        }
        if (wWorldID != (WORD)pDungeon->WorldID)
        {
            dwError = 3;
            goto SendError;
        }
        WORD wRegionID;
        Vector3 vPos;
        WORD wReturnWorld;
        if (pPC->GetReturnPointA(&wRegionID, &vPos, &wReturnWorld))
        {
            DWORD dwKey = MAKELONG(wReturnWorld, 1);
            return pPC->MoveTo(&dwKey, wRegionID, vPos.x, vPos.y, vPos.z, 2);
        }
        dwError = 5;
    }
SendError:
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        pMsg->SkipRemaining();
        return BSAssertFail();
    }
    BYTE byKind = 32;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    return pPC->SendMsgToPeer(pAck);
}

// sub_635370
BOOL CSiegeFortressMgr::Sub635370(DWORD dwID, WORD* pwResult, CGObjPC* pPC)
{
    CSiegeFortress* pFortress = FindFortress(dwID);
    if (!pFortress)
        return FALSE;
    return pFortress->CheckGuildMember(pPC, pwResult);
}

// sub_6353C0
BOOL CSiegeFortressMgr::Sub6353C0(DWORD dwFortressID, int nKind)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return FALSE;
    return pFortress->TestNPCHired((BYTE)nKind);
}

// sub_6353F0. GetOwnerGuild runs twice.
BOOL CSiegeFortressMgr::Sub6353F0(DWORD dwFortressID, DWORD dwGuildID)
{
    if (!dwGuildID)
        return FALSE;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress || !pFortress->GetOwnerGuild())
        return FALSE;
    return pFortress->GetOwnerGuild()->GetID() == dwGuildID;
}

// sub_635440
BOOL CSiegeFortressMgr::Sub635440(DWORD dwFortressID, DWORD dwGuildID)
{
    if (!dwGuildID)
        return FALSE;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    return pFortress && pFortress->IsAllianceGuild(dwGuildID);
}

// sub_635470: FALSE when a fortress of the map has the guild in its siege (IsSiegeGuild).
BOOL CSiegeFortressMgr::Sub635470(DWORD dwGuildID)
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (pFortress && pFortress->IsSiegeGuild(dwGuildID))
            return FALSE;
    }
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Chunk 108

// sub_62E980 (manager in eax; CGame start-up after the game worlds). With the shard's siege
// running (bSiegeRunning 1) and +0x10 still 0: every fortress of this server gets
// OnSiegeServerReady, +0x10 becomes 1 and the region manager's slot 8 the zone callback
// sub_62E640 (OnZoneEvent). With the siege not running: a fortress of this server with a temporal owner (the
// record asserted) ends its siege (ApplySiegeFinished); slot 8 gets 0. Otherwise nothing. al: the
// slot's result, or the flag byte.
BYTE CSiegeFortressMgr::OnGameWorldsCreated()
{
    if (!g_pMainProcess)
        BSAssertFail();
    BYTE bySiege = g_pMainProcess->m_ShardInfo.bSiegeRunning;
    if (bySiege == 1 && !m_dw10)
    {
        for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
        {
            CSiegeFortress* pFortress = it->second;
            if (pFortress->IsOnThisServer())
                pFortress->OnSiegeServerReady();
        }
        m_dw10 = 1;
        return (BYTE)g_pRegionManager->SetMemberCC(
            (DWORD_PTR)&CSiegeFortressMgr::OnZoneEvent);
    }
    if (bySiege)
        return bySiege;
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress->IsOnThisServer())
            continue;
        if (!pFortress->GetRecord())
            BSAssertFail();
        if (pFortress->GetRecord()->TempGuildID)
            pFortress->ApplySiegeFinished();                                // sub_61F1E0
    }
    return (BYTE)g_pRegionManager->SetMemberCC(0);
}

// ---------------------------------------------------------------------------------------------
// Chunk 109: the clear functions, the siege start / end, the shard notices and the jobs of the
// dungeon and the kills

// CSiegeFortressMgr::vf02
void CSiegeFortressMgr::Clear()
{
    ClearQuests();
    DeleteFortresses();
}

// sub_631D20. The vector and the maps are walked with checked iterators in the binary.
void CSiegeFortressMgr::ClearQuests()
{
    for (std::vector<SiegeQuestCountMap>::iterator itType = m_vec14.begin();
         itType != m_vec14.end(); ++itType)
    {
        for (SiegeQuestCountMap::iterator it = itType->begin(); it != itType->end(); ++it)
            sSiegeQuestPCStatus::Delete(&it->second);                        // sub_62E550
        itType->clear();
    }
    for (SiegeQuestVictimMap::iterator itVictim = m_map24.begin(); itVictim != m_map24.end();
         ++itVictim)
    {
        SiegeQuestDamageMap& mapDamage = itVictim->second;
        for (SiegeQuestDamageMap::iterator it = mapDamage.begin(); it != mapDamage.end(); ++it)
            sSiegeQuestAccumulateDamage::Delete(&it->second);                // sub_62E5D0
        mapDamage.clear();
    }
    m_map24.clear();
    m_map30.clear();
}

// sub_62E8A0 (an AUTO ledger had it as an STL clear; it frees the fortresses). A NULL fortress is
// asserted, then called through.
void CSiegeFortressMgr::DeleteFortresses()
{
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress)
            BSAssertFail();
        pFortress->Clear();                                                 // slot 3
        delete pFortress;                                                   // slot 0 with 1
    }
    m_mapFortress.clear();
}

// sub_62E640. The zone object of the region manager has no type in the rewrite (a void* of the
// region manager's maps), so its kind (+0x2C) and its D0 reference ID (+0x04) are read by offset.
BOOL __cdecl CSiegeFortressMgr::OnZoneEvent(void* pZone)
{
    if (!pZone)
        return 1;
    const SNavCallBack* pData = (const SNavCallBack*)pZone;
    if (pData->m_dwGate != 1)
        return 0;
    if (!g_pGame)
        BSAssertFail();
    return CGame::IsRef0D0FortressFree(pData->m_dwZoneID);     // sub_418170
}

// sub_6354F0. The FortressID of the log is read from the record (asserted).
DWORD_PTR CSiegeFortressMgr::OnSiegeStarted()
{
    if (!g_pMainProcess)
        BSAssertFail();
    g_pMainProcess->m_ShardInfo.bSiegeRunning = 1;
    if (m_dw10)
        return (DWORD_PTR)g_pMainProcess;
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (!pFortress->IsOnThisServer())
            continue;
        pFortress->OnSiegeServerReady();                                    // sub_61F130
        if (!m_dw10)
            m_dw10 = 1;
        DWORD dwFortressID = (DWORD)AssertedRecord(pFortress->GetRecord())->FortressID;
        GetSingleton_CLogBuilder()->LogSiegeFortress(dwFortressID, NULL, 1, 0, 0, 0);
    }
    return g_pRegionManager->SetMemberCC((DWORD_PTR)&CSiegeFortressMgr::OnZoneEvent);
}

// sub_6355E0
DWORD CSiegeFortressMgr::OnSiegeEnded(const SYSTEMTIME* pEnd, const SYSTEMTIME* pBegin)
{
    if (!g_pMainProcess)
        BSAssertFail();
    sShardInfo& info = g_pMainProcess->m_ShardInfo;
    info.stPrevSiegeBegin = info.stSiegeBegin;
    info.bSiegeRunning = 0;
    info.stSiegeBegin = *pBegin;
    info.stSiegeEnd = *pEnd;
    m_dw3C = 1;
    ClearQuests();
    for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
    {
        CSiegeFortress* pFortress = it->second;
        if (pFortress->IsOnThisServer())
        {
            pFortress->ApplySiegeFinished();                                // sub_61F1E0
            DWORD dwFortressID = (DWORD)AssertedRecord(pFortress->GetRecord())->FortressID;
            GetSingleton_CLogBuilder()->LogSiegeFortress(dwFortressID, NULL, 2, 0, 0, 0);
        }
        if (pFortress->HasRequests())
            pFortress->ClearRequests();                                     // sub_628CA0
    }
    m_dw10 = 0;
    return (DWORD)g_pRegionManager->SetMemberCC(0);
}

namespace
{

// The notice {kind} of the shard to every player of the game worlds (NoOp_11).
void SiegeShard_BroadcastKind(CSiegeFortressMgr* pMgr, BYTE byKind)
{
    CMsg* pMsg = GameMsg_Alloc(0x385F);
    pMsg->WriteBytes(&byKind, 1);
    pMgr->Broadcast(pMsg);
}

}  // namespace

// sub_62EE90 (GameMsg_62EE90 before chunk 109). The kinds: 1 the war period begins (m_dw3C 0),
// 2 the siege starts (as OnSiegeStarted, with the fortress IDs from the getter), 3 .. 5 and 9
// are passed on, 6 the siege ends (as OnSiegeEnded with the two times of the packet, the notice
// first), 7 the tax ratio, 8 the owner guild, 12 / 13 a guild request added / removed, 25 a
// dungeon entry is given back (m_Dungeon.m_by41 - 1 on this server), 26 the introduction
// (with the answer {26, 1} to the player of the CharID; an unknown fortress marks the packet
// read, logs "Not find siege fortress[%d]" and asserts), 49 / 50 the tax period and 51 / 52 the
// request period (52 with its two times). The passed-on kinds go to every player (0x385F {kind});
// another kind is asserted. The fortress of 7 / 8 / 12 / 13 is asserted when missing.
void CSiegeFortressMgr::OnShardMsg(CMsg* pMsg)
{
    BYTE byKind;
    pMsg->Read(byKind);                                                     // sub_5217A0
    switch (byKind)
    {
    case 1:
        m_dw3C = 0;
        SiegeShard_BroadcastKind(this, byKind);
        return;
    case 2:
    {
        GetSingleton_CMainProcess()->m_ShardInfo.bSiegeRunning = 1;
        SiegeShard_BroadcastKind(this, byKind);
        if (m_dw10)
            return;
        for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
        {
            CSiegeFortress* pFortress = it->second;
            if (!pFortress->IsOnThisServer())
                continue;
            pFortress->OnSiegeServerReady();
            if (!m_dw10)
                m_dw10 = 1;
            CLogBuilder* pLog = GetSingleton_CLogBuilder();
            pLog->LogSiegeFortress(pFortress->GetFortressID(), NULL, 1, 0, 0, 0);
        }
        g_pRegionManager->SetMemberCC((DWORD_PTR)&CSiegeFortressMgr::OnZoneEvent);
        return;
    }
    case 3:
    case 4:
    case 5:
    case 9:
        SiegeShard_BroadcastKind(this, byKind);
        return;
    case 6:
    {
        sShardInfo& info = GetSingleton_CMainProcess()->m_ShardInfo;
        info.bSiegeRunning = 0;
        SYSTEMTIME stBegin;
        SYSTEMTIME stEnd;
        pMsg->Read(stBegin);                                                // sub_404B40
        pMsg->Read(stEnd);
        info.stPrevSiegeBegin = info.stSiegeBegin;
        info.stSiegeBegin = stBegin;
        info.stSiegeEnd = stEnd;
        SiegeShard_BroadcastKind(this, byKind);
        m_dw3C = 1;
        ClearQuests();                                                      // sub_631D20
        for (FortressMap::iterator it = m_mapFortress.begin(); it != m_mapFortress.end(); ++it)
        {
            CSiegeFortress* pFortress = it->second;
            if (pFortress->IsOnThisServer())
            {
                pFortress->ApplySiegeFinished();
                CLogBuilder* pLog = GetSingleton_CLogBuilder();
                pLog->LogSiegeFortress(pFortress->GetFortressID(), NULL, 2, 0, 0, 0);
            }
            if (pFortress->HasRequests())
                pFortress->ClearRequests();
        }
        m_dw10 = 0;
        g_pRegionManager->SetMemberCC(0);
        return;
    }
    case 7:
    {
        DWORD dwFortressID;
        WORD wTaxRatio;
        *pMsg >> dwFortressID;
        *pMsg >> wTaxRatio;
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
            BSAssertFail();
        pFortress->SetTaxRatio(wTaxRatio);                                  // sub_61E970
        return;
    }
    case 8:
    {
        DWORD dwFortressID;
        DWORD dwGuildID;
        *pMsg >> dwFortressID;
        *pMsg >> dwGuildID;
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
            BSAssertFail();
        pFortress->OnOwnerGuildChanged(dwGuildID);                          // sub_61EA30
        return;
    }
    case 12:
    case 13:
    {
        DWORD dwFortressID;
        DWORD dwGuildID;
        BYTE byRequestType;
        *pMsg >> dwFortressID;
        *pMsg >> dwGuildID;
        *pMsg >> byRequestType;                                             // sub_404C80
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (!pFortress)
            BSAssertFail();
        if (byKind == 12)
            pFortress->AddGuildRequest(dwGuildID, byRequestType);           // sub_61E620
        else
            pFortress->RemoveGuildRequest(dwGuildID, byRequestType);        // sub_61E7E0
        return;
    }
    case 25:
    {
        DWORD dwFortressID;
        *pMsg >> dwFortressID;
        CSiegeFortress* pFortress = FindFortress(dwFortressID);
        if (pFortress && pFortress->IsOnThisServer() == 1 && pFortress->GetDungeon().m_by41)
            --pFortress->GetDungeon().m_by41;
        return;
    }
    case 26:
    {
        DWORD dwFortressID;
        DWORD dwCharID;
        *pMsg >> dwFortressID;
        *pMsg >> dwCharID;
        if (!FindFortress(dwFortressID))
        {
            pMsg->SkipRemaining();
            LogPrintf(0x2000001, "Not find siege fortress[%d]", dwFortressID);
            BSAssertFail();
            return;
        }
        std::string strText;
        *pMsg >> strText;                                                   // sub_404B60
        SetIntroduction(dwFortressID, &strText);                            // sub_631FB0
        CGObjPC* pPC = CGame::FindPCByCharID(dwCharID);                     // sub_485DF0
        if (pPC)
        {
            CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
            if (pAck)
            {
                BYTE byAckKind = 26;
                BYTE byResult = 1;
                pAck->WriteBytes(&byAckKind, 1);
                pAck->WriteBytes(&byResult, 1);
                pPC->SendMsgToPeer(pAck);
            }
        }
        return;
    }
    case 49:
        GetSingleton_CMainProcess()->m_ShardInfo.bTaxPeriod = 1;
        SiegeShard_BroadcastKind(this, byKind);
        return;
    case 50:
        GetSingleton_CMainProcess()->m_ShardInfo.bTaxPeriod = 0;
        SiegeShard_BroadcastKind(this, byKind);
        return;
    case 51:
        GetSingleton_CMainProcess()->m_ShardInfo.bRequestPeriod = 1;
        SiegeShard_BroadcastKind(this, byKind);
        return;
    case 52:
    {
        sShardInfo& info = GetSingleton_CMainProcess()->m_ShardInfo;
        info.bRequestPeriod = 0;
        pMsg->Read(info.stPeriodBegin);
        pMsg->Read(info.stPeriodEnd);
        SiegeShard_BroadcastKind(this, byKind);
        return;
    }
    default:
        BSAssertFail();
        return;
    }
}

// sub_635340
BOOL CSiegeFortressMgr::CanPassGate(DWORD dwFortressID, CGObjPC* pPC, WORD* pwError)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
        return FALSE;
    return pFortress->CheckAdmission(pPC, pwError);                         // sub_61D3D0
}

// sub_635290: the killed player and the killer are players (the caller checks IsPC).
void CSiegeFortressMgr::Sub635290(DWORD dwFortressID, CGObjChar* pAttacker, CGObjChar* pChar)
{
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (pFortress)
        pFortress->OnBattleDeath(static_cast<CGObjPC*>(pChar),
                                 static_cast<CGObjPC*>(pAttacker));         // sub_61F2D0
}

// sub_630450 (the job of the kind 30, 0xB05E; player in edi; manager, packet pushed): a member
// of the owner guild with the siege authority 1, 2 or 4 opens the dungeon of the fortress. No
// fortress 3; no guild 0x280B; another guild 0x2806 (the record asserted); another authority
// 0x283E; no dungeon row or world 0x2842; the dungeon open 0x2844; MaxCreateCount reached
// (CreatedDungeonCount, -1 without a record) 0x2843; m_dw3C 0 0x284B; no world reference 2.
// Then the JID of the player goes into the dungeon's parameters (+0x00), which are copied into
// the parameters of the new instance world (key m_Dungeon.m_dw04, CreateInstanceWorld): {30, 1},
// else 0x2845. The error {30, 2, WORD error}; without a packet the request is marked read and
// asserted. eax: a leftover (the binary returns nothing).
int CSiegeFortressMgr::Sub630450(CGObjPC* pPC, CMsg* pMsg, CGObjChar* /*pNPC*/)
{
    if (!pPC)
    {
        BSAssertFail();
        return 0;
    }
    sGameWorldCreateParam param;                                            // sub_471410
    DWORD dwFortressID;
    *pMsg >> dwFortressID;
    DWORD dwError;
    CSiegeFortress* pFortress = FindFortress(dwFortressID);
    if (!pFortress)
    {
        dwError = 3;
    }
    else if (!pPC->m_pGuildMember)
    {
        dwError = 0x280B;
    }
    else
    {
        CGuild* pGuild = pPC->m_pGuildMember;
        CInstanceSiegeFortress* pRecord = AssertedRecord(pFortress->GetRecord());
        BYTE byAuthority = 0;
        const RefSiegeDungeonData* pDungeon = NULL;
        if ((DWORD)pRecord->GuildID != pPC->GetGuildID())
        {
            dwError = 0x2806;
        }
        else if (!(byAuthority = pGuild->GetMemberSiegeAuthority((DWORD)pPC->GetID64())) ||
                 (byAuthority > 2 && byAuthority != 4))
        {
            dwError = 0x283E;
        }
        else if (!(pDungeon = GetSingleton_CGameReferenceData()->FindSiegeDungeon(dwFortressID)) ||
                 !GetSingleton_CGameWorldMgr()->FindWorld((WORD)pDungeon->WorldID))
        {
            dwError = 0x2842;
        }
        else if (pFortress->GetDungeon().m_by40)
        {
            dwError = 0x2844;
        }
        else if (pDungeon->MaxCreateCount &&
                 pDungeon->MaxCreateCount == (pFortress->GetRecord()
                                                  ? pFortress->GetRecord()->CreatedDungeonCount
                                                  : 0xFF))
        {
            dwError = 0x2843;
        }
        else if (!m_dw3C)
        {
            dwError = 0x284B;
        }
        else if (!GetSingleton_CGameReferenceData()->FindWorldRef((DWORD)pDungeon->WorldID))  // sub_4257E0
        {
            dwError = 2;
        }
        else
        {
            SiegeFortressDungeon& dungeon = pFortress->GetDungeon();
            dungeon.m_Param.m_dw0 = pPC->GetJID();                         // slot 2
            dungeon.m_Param.CopyTo(param);
            DWORD dwWorldKey = dungeon.m_dw04;
            if (GetSingleton_CGameWorldMgr()->CreateInstanceWorld(pPC, &dwWorldKey, &param) == 1)
            {
                CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
                if (pAck)
                {
                    BYTE byKind = 30;
                    BYTE byResult = 1;
                    pAck->WriteBytes(&byKind, 1);
                    pAck->WriteBytes(&byResult, 1);
                    pPC->SendMsgToPeer(pAck);
                }
                return 0;
            }
            dwError = 0x2845;
        }
    }
    CMsg* pAck = pPC->AllocMsgForPeer(0xB05E);
    if (!pAck)
    {
        pMsg->SkipRemaining();
        BSAssertFail();
        return 0;
    }
    BYTE byKind = 30;
    BYTE byResult = 2;
    pAck->WriteBytes(&byKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pAck->WriteBytes(&dwError, 2);
    pPC->SendMsgToPeer(pAck);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The pools of the siege quest entries (LINKGAP pass; no init function, 500 per block, the
// names from their SetName instances 0x637600 / 0x637770).
CChunkAllocatorST<sSiegeQuestPCStatus> g_SiegeQuestPCStatusPool(NULL, 0, 500,
    "sSiegeQuestPCStatus");                                         // 0xD15808, initializer 0x636290
CChunkAllocatorST<sSiegeQuestAccumulateDamage> g_SiegeQuestAccumulateDamagePool(NULL, 0, 500,
    "sSiegeQuestAccumulateDamage");                                 // 0xD15868, initializer 0x636510
