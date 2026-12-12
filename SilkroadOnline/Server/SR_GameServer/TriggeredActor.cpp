#include "SR_GameServer/TriggeredActor.h"
#include "ServerCommon/RefDataTeleport.h"

#include <deque>
#include <map>
#include <vector>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>
#include <list>
#include <string>
#include "BSLib/BSDebug.h"
#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/GameServerExtern.h"    // CMainProcess::SendToShardManager, CGame::FindPCByJID
#include "SR_GameServer/GItemEquip.h"          // CGObjPC::IsInFreeBattleTeam
#include "SR_GameServer/GItemMonsterCapsule.h" // CReferenceData::FindSkillByCodeName
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/EventHandlers.h"       // CEventHandlers::AddBeforeHandler
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/MainProcess.h"         // GetSingleton_CMainProcess (m_ShardInfo)
#include "SR_GameServer/Region.h"              // CRegion
#include "SR_GameServer/GObjMob.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include <stdlib.h>
#include "NavMesh_new/RegionManagerBody.h"      // IRegionManager::ResolveCell (slot 11)
#include "ServerCommon/InstanceRecords.h"       // CInstanceStruct
#include "ServerCommon/RefDataObj.h"            // RefObjCommon, RefTypeID_Is
#include "ServerCommon/ReferenceData.h"         // CReferenceData::FindRefObj
#include "ServerCommon/ShardDB.h"               // GetSingleton_CShardDB
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::FindWorld / SpawnMonster
#include "SR_GameServer/GameAI.h"               // CGameAI::FindForRef
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameWorld.h"            // CGameWorld::GetWorldMap
#include "SR_GameServer/GameWorldExtern.h"      // GameWorld_FindRegion, g_pRegionManager
#include "SR_GameServer/GObjChar.h"             // DBTable_ReleaseRecord
#include "SR_GameServer/MapFind.h"              // MapFindValue
#include "SR_GameServer/PublicInstance.h"       // CPublicInstanceWorldMgr::Find, FindLinked
#include "SR_GameServer/Transaction.h"          // GetSingleton_CLogBuilder
#include "BSLib/DB/Database.h"
#include "SR_GameServer/AsyncQuery.h"              // AQ_BrutalQuery
#include "SR_GameServer/ZoeZoeRnd.h"
#include "SR_GameServer/CmdSrcNet.h"            // CCmdSource
#include "SR_GameServer/GObjMoverByCmd.h"       // GOBJ_MOVE_INFO, GOBJ_MOVE_INFO::Write
#include "NavMesh_new/RegionID.h"               // RegionID::GetOffsetXZ
#include <strsafe.h>

// EventHandlers.cpp: the leaf functions of the game event handlers (GS88): the handler object
// CEVENTHandler (GObjMob.h) and the handler table CEventHandlers (GObj.h). The rest of both
// classes comes with a later chunk.

// CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE) == CSTR_EQUAL, the length of the
// second string taken first.
static inline BOOL StrEqualNoCase(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0x10001, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

// sub_63E5D0: push eax (the event), eax = the pushed kind, call sub_63D450.
BOOL CEventHandlers::HasNoHandlerOfEvent(int nEvent, int nKind)
{
    return HasNoHandler(nKind, nEvent);
}

// sub_640D30
void CTriggeredActor::Reset()
{
    m_dw48 = 0;
    m_dw94 = 0;
    m_dw40 = 0;
    m_dw44 = 0;
    m_dw98 = 0;
    m_vec4C.erase(m_vec4C.begin(), m_vec4C.end());
}

// sub_641160
TriggeredActorCommand* CTriggeredActor::PopQueued()
{
    TriggeredActorCommand* pResult = NULL;
    if (!m_queue.empty())
    {
        pResult = m_queue.front();
        m_queue.pop_front();
    }
    return pResult;
}

// ---------------------------------------------------------------------------------------------
// Chunk 81: the actor's constructor and destructor, the actor types

// sub_640A40
CTriggeredActor::CTriggeredActor()
{
    m_dw90 = MAKELONG(1, 1);
    Reset();
}

// CTriggeredActor::dtor. The step vector is walked with checked iterators (sub_641440 /
// sub_641470), then emptied (sub_6412D0). The trigger data still queued in m_queueData are
// deleted as well (the binary only tidies the deque).
CTriggeredActor::~CTriggeredActor()
{
    for (std::vector<TriggeredActorStep*>::iterator it = m_vec4C.begin(); it != m_vec4C.end();
         ++it)
    {
        if (*it)
            delete *it;                                     // sub_640990
    }
    m_vec4C.erase(m_vec4C.begin(), m_vec4C.end());
    for (std::deque<CTriggerDataPrototype*>::iterator itData = m_queueData.begin();
         itData != m_queueData.end(); ++itData)
        delete *itData;
    m_queueData.clear();
    for (TriggeredActorCommand* pCommand = PopQueued(); pCommand; pCommand = PopQueued())
        delete pCommand;                                    // sub_63E5F0
}

// CTriggeredWaveSpawner::ctor
CTriggeredWaveSpawner::CTriggeredWaveSpawner()
{
}

// CTriggeredWaveSpawner::vf04
CTriggeredActor* CTriggeredWaveSpawner::Clone()
{
    return new CTriggeredWaveSpawner;
}

// CTriggeredPortalSpawner::ctor
CTriggeredPortalSpawner::CTriggeredPortalSpawner()
{
}

// CTriggeredPortalSpawner::vf04
CTriggeredActor* CTriggeredPortalSpawner::Clone()
{
    return new CTriggeredPortalSpawner;
}

// CTriggeredMsgSender::ctor
CTriggeredMsgSender::CTriggeredMsgSender()
{
}

// CTriggeredMsgSender::vf04
CTriggeredActor* CTriggeredMsgSender::Clone()
{
    return new CTriggeredMsgSender;
}

// sub_640F90. The reference data is asserted before the lookup.
BOOL CTriggeredWaveSpawner::CheckRefObjCodeName(const std::string& strCodeName)
{
    if (!strCodeName.size())
        return FALSE;
    if (!GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName))
    {
        LogPrintf(0x2000000, "TriggeredActor(validate): Reference data not exists! %s",
                  strCodeName.c_str());
        BSAssertFail();
        return FALSE;
    }
    return TRUE;
}

// sub_644230 (asm: the radius is pushed as a float, the place as 0x18 bytes). The world is not
// checked for NULL (FindWorld asserts first).
CGObj* CTriggeredWaveSpawner::SpawnMonster(const DWORD* pdwWorldLayer, DWORD dwRefObjID,
                                           float fRadius, GOBJ_PLACE place)
{
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj((int)dwRefObjID);
    if (!pRef)
        return NULL;
    if (!RefTypeID_Is(pRef->GetTypeID(), 1, 1, 2, 1))
        return NULL;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld((WORD)*pdwWorldLayer);
    const BYTE* pRegion = GameWorld_FindRegion(pWorld->GetWorldMap(), place.wRegionID);
    if (!pRegion || !((const CRegion*)pRegion)->m_dw0C)
        return NULL;
    if (!place.dw00)
    {
        g_pRegionManager->ResolveCell(&place, NULL);
        if (!place.dw00)
            return NULL;
    }
    float fRandom = (float)((double)rand() / 32767.0);
    BYTE byRarity = pRef->Rarity;
    float fAngle = (float)((fRandom * 360.0 + 0.0) * 0.01745329238474369);
    void* pAI = GetSingleton_CGameAI()->FindForRef(pRef, byRarity);
    return (CGObj*)GetSingleton_CGameWorldMgr()->SpawnMonster(
        &place, *pdwWorldLayer, 0, (const BYTE*)pRef, 0, (INT_PTR)pAI, fAngle, fRadius,
        (BYTE)(byRarity & 0x0F), 0, 0, 0.0f, 1);
}

// sub_644020. The handler from operator new is used without a NULL check.
int CTriggeredWaveSpawner::SpawnWave(CTriggerData* pData)
{
    const RefObjCommon* pRef = GetSingleton_CGameReferenceData()->FindRefObj((int)pData->m_dwRefObjID);
    if (!pRef)
    {
        BSAssertFail();
        return 0;
    }
    WORD wRegionID = pData->m_wRegionID;
    Vector3 vPos = pData->m_vPos;
    for (DWORD i = 0; i < pData->m_dwCount; ++i)
    {
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = wRegionID;
        place.w0A = 0;          // the original leaves the stack's high WORD here
        place.x = vPos.x;
        place.y = vPos.y;
        place.z = vPos.z;
        CGObj* pMonster = SpawnMonster(&pData->m_pActor->m_dw90, (DWORD)pRef->ID, 20.0f, place);
        if (!pMonster)
            return 0;
        m_mapMonster.insert(std::map<DWORD, CGObj*>::value_type(pMonster->GetGameID(), pMonster));
        WaveSpawnerEventHandler::OnDead* pHandler = new WaveSpawnerEventHandler::OnDead;
        pHandler->m_pSpawner = this;
        pMonster->GetEventHandlers()->AddHandler(0, 2, pHandler, &pData->m_Links);
    }
    return 1;
}

// sub_643580
int CTriggeredPortalSpawner::SpawnPortal(CTriggerData* pData)
{
    if (CreatePortal(m_dw90, pData->m_wRegionID, pData->m_vPos.x, pData->m_vPos.y,
                     pData->m_vPos.z, pData->m_dwTargetWorldLayer, pData->m_wTargetRegionID,
                     pData->m_vTargetPos.x, pData->m_vTargetPos.y, pData->m_vTargetPos.z))
        return 1;
    BSAssertFail();
    return 0;
}

// sub_6435F0. The table is instance table 27 (_STRUCT); the shard DB's table vector must hold
// more than 0x1B entries (asserted, NULL). The NPC enters with the same place twice (slot
// 172); slot 77 takes the spawn description.
CGObjChar* CTriggeredPortalSpawner::CreatePortal(DWORD dwWorldLayer, WORD wRegionID, float x,
                                                 float y, float z, DWORD dwTargetWorldLayer,
                                                 WORD wTargetRegionID, float tx, float ty,
                                                 float tz)
{
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x1B);
    if (!pTable)
        return NULL;
    const BYTE* pRefObj;
    {
        std::string strCodeName("INS_QUEST_TELEPORT", 0x12);
        pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRefObj)
        return NULL;
    int nRefObjID = ((const RefObjCommon*)pRefObj)->ID;
    CInstanceStruct* pRecord = static_cast<CInstanceStruct*>(((CDBTable*)pTable)->CreateRecord());
    pRecord->m_nRefObjID = nRefObjID;       // raw store, no setter
    if (!nRefObjID)
        BSAssertFail();
    CGObjChar* pObj = CGObjFactory::CreateNPC(dwWorldLayer, pRecord, NULL, NULL, 1);
    if (!pObj)
    {
        ((CDBTable*)pTable)->FreeRecord(pRecord);
        return NULL;
    }
    GOBJ_PLACE place;
    place.dw00 = 0;
    place.dw04 = 0;
    place.wRegionID = wRegionID;
    place.w0A = 0;          // the original leaves the stack's high WORD here
    place.x = x;
    place.y = y;
    place.z = z;
    float fRand = (float)((double)rand() / 32767.0);
    float fAngle = (float)((fRand * 360.0 + 0.0) * 0.01745329238474369);
    CGObj* pGObj = (CGObj*)pObj;
    if (!pGObj->EnterWorld(dwWorldLayer, place, place, fAngle, 1))
    {
        GetSingleton_CGame()->RemoveObject(pGObj);
        return NULL;
    }
    GOBJ_SPAWN_INFO info;
    GAME_POINT aPoint[5];
    for (int i = 0; i < 5; ++i)
        aPoint[i].InitTarget();
    aPoint[0].dw00 = 2;
    aPoint[0].dw08 = dwTargetWorldLayer;
    aPoint[0].wRegionID = wTargetRegionID;
    aPoint[0].x = tx;
    aPoint[0].y = ty;
    aPoint[0].z = tz;
    info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
    info.vecPoint.push_back(aPoint[0]);
    if (pGObj->AttachCustomTeleportCapability((DWORD_PTR)&info))
        return pObj;
    GetSingleton_CGame()->RemoveObject(pGObj);
    return NULL;
}

// sub_6429D0. "ShardManager" / "Client" are compared with std::string::compare (case
// sensitive). The player is looked up in the map of CGame + 0x2290 (MapFindValue, the game
// asserted), as CGame::FindPCByJID does.
BOOL CTriggeredMsgSender::CTriggerData::Send()
{
    if (!this)
        return FALSE;
    CMsg* pMsg = m_pMsg;
    if (!m_strTarget.compare("ShardManager") && pMsg)
    {
        CMainProcess::SendToShardManager(pMsg);
        m_dwJID = 0;
        m_pMsg = NULL;
        return TRUE;
    }
    if (m_strTarget.compare("Client") || !pMsg)
        return FALSE;
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (!pPC)
        return FALSE;                   // kept for the next try (the destructor releases it)
    pPC->SendMsgToPeer(pMsg);
    m_dwJID = 0;
    m_pMsg = NULL;
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// TriggeredActorStep / CTriggerDataPrototype and the trigger data of the three actor types

// sub_641F40: the key is looked up twice.
std::string* TriggeredActorStep::FindParam(const std::string& strKey)
{
    if (m_mapParam.find(strKey) == m_mapParam.end())
        return NULL;
    return &m_mapParam.find(strKey)->second;
}

// sub_642060
int TriggeredActorStep::FindValue(const std::string& strKey, __int64* pnValue)
{
    ValueMap::iterator it = m_mapValue.find(strKey);
    if (it == m_mapValue.end())
        return 0;
    *pnValue = it->second;
    return 1;
}

// sub_641FA0
int TriggeredActorStep::GetMsgPtr(__int64* pnValue)
{
    return FindValue(std::string("MsgPtr"), pnValue);
}

// sub_6420D0
CTriggeredActor::CTriggerDataPrototype::CTriggerDataPrototype(CTriggeredActor* pActor, TriggeredActorStep* pStep)
{
    m_pStep = pStep;
    m_pActor = pActor;
}

// sub_642140
CTriggeredActor::CTriggerDataPrototype::~CTriggerDataPrototype()
{
    m_pStep = NULL;
}

// sub_6421A0. The temporary key of the test is freed before the second lookup; the value
// is copied (sub_402090) before _atoi64.
int CTriggeredActor::CTriggerDataPrototype::GetParamInt64(const char* pszKey, __int64* pnValue)
{
    if (!m_pStep)
    {
        BSAssertFail();
        return 0;
    }
    if (!m_pStep->FindParam(std::string(pszKey)))
        return 0;
    std::string strValue(*m_pStep->FindParam(std::string(pszKey)), 0, std::string::npos);
    *pnValue = _atoi64(strValue.c_str());
    if (errno == ERANGE)
        return 0;
    return 1;
}

// CTriggeredWaveSpawner::CTriggerData::ctor
CTriggeredWaveSpawner::CTriggerData::CTriggerData(CTriggeredActor* pActor,
                                                  TriggeredActorStep* pStep)
    : CTriggerDataPrototype(pActor, pStep)
{
    m_dwWorldLayer = MAKELONG(1, 1);
    m_dwRefObjID = 0;
    m_dwDelay = 0;
    m_wRegionID = 0;
    m_dwCount = 0;
    m_dwState = 0;
}

// CTriggeredWaveSpawner::CTriggerData::dtor
CTriggeredWaveSpawner::CTriggerData::~CTriggerData()
{
}

// CTriggeredPortalSpawner::CTriggerData::ctor
CTriggeredPortalSpawner::CTriggerData::CTriggerData(CTriggeredActor* pActor,
                                                    TriggeredActorStep* pStep)
    : CTriggerDataPrototype(pActor, pStep)
{
    m_dwTargetWorldLayer = MAKELONG(1, 1);
    m_dwDelay = 0;
}

// CTriggeredPortalSpawner::CTriggerData::dtor
CTriggeredPortalSpawner::CTriggerData::~CTriggerData()
{
}

// CTriggeredMsgSender::CTriggerData::ctor
CTriggeredMsgSender::CTriggerData::CTriggerData(CTriggeredActor* pActor,
                                                TriggeredActorStep* pStep)
    : CTriggerDataPrototype(pActor, pStep)
{
    m_dwDelay = 0;
    m_pMsg = NULL;
}

// CTriggeredMsgSender::CTriggerData::dtor
CTriggeredMsgSender::CTriggerData::~CTriggerData()
{
    m_dwJID = 0;
    if (m_pMsg)                                 // a message still held goes back to the pool
        g_pBSNet->ReleaseMsg(m_pMsg);
    m_pMsg = NULL;
}

// ---------------------------------------------------------------------------------------------
// CFlagWorldMatch

// sub_644380
CFlagWorldMatch::CFlagWorldMatch()
{
    m_wWorldID = 1;
    m_wLayerID = 1;
    for (int i = 0; i < 3; ++i)
    {
        m_aSpot[i].m_dw00 = 0;
        m_aSpot[i].m_dw04 = 0;
        m_aSpot[i].m_w08 = 0;
        m_aSpot[i].m_vPos.x = 0.0f;
        m_aSpot[i].m_vPos.y = 0.0f;
        m_aSpot[i].m_vPos.z = 0.0f;
        m_aState[i].m_dw00 = 1;
        m_aState[i].m_dw04 = 1;
        m_aState[i].m_dw08 = 0;
        m_aState[i].m_dw0C = 0;
        m_apTeamObj[i] = NULL;
    }
    m_by8C = 0;
    m_dwHolderJID = 0;
    m_dwC4 = 0;
    m_vecScore.push_back(0);
    m_vecScore.push_back(0);
}

// sub_6444E0
CFlagWorldMatch::~CFlagWorldMatch()
{
}

// sub_644800
void CFlagWorldMatch::AddMember(DWORD dwJID)
{
    if (std::find(m_listMember.begin(), m_listMember.end(), dwJID) != m_listMember.end())
    {
        BSAssertFail();
        return;
    }
    m_listMember.push_back(dwJID);
}

// sub_644880
void CFlagWorldMatch::RemoveMember(DWORD dwJID)
{
    std::list<DWORD>::iterator it = std::find(m_listMember.begin(), m_listMember.end(), dwJID);
    if (it != m_listMember.end())
        m_listMember.erase(it);
}

// sub_6448E0
void CFlagWorldMatch::SetTeamOfJID(DWORD dwJID, BYTE byTeam)
{
    m_mapTeam.insert(TeamByJIDMap::value_type(dwJID, byTeam));
}

// sub_644910
BYTE CFlagWorldMatch::GetTeamOfJID(DWORD dwJID)
{
    TeamByJIDMap::iterator it = m_mapTeam.find(dwJID);
    if (it == m_mapTeam.end())
        return 0xFF;
    return it->second;
}

// sub_644970
CFlagWorldMatch* CFlagWorldMatch::SetHolderJID(DWORD dwJID)
{
    m_dwHolderJID = dwJID;
    return this;
}

// ---------------------------------------------------------------------------------------------
// CFlagWorldManager

// sub_644CB0. The structure map is walked by its size taken before the loop.
BOOL CFlagWorldManager::Initialize()
{
    typedef std::map<DWORD, const BYTE*> RefStructureMap;
    RefStructureMap& mapStruct =
        (RefStructureMap&)GetSingleton_CGameReferenceData()->m_mapEventZone;
    RefStructureMap::iterator it = mapStruct.begin();
    size_t nCount = mapStruct.size();
    for (size_t i = 0; i < nCount; ++i, ++it)
    {
        const BYTE* pEntry = it->second;
        const std::string& strCodeName = ((const RefTeleportLinkedEvent*)pEntry)->CodeName128;
        if (StrEqualNoCase(strCodeName.c_str(), "STRUCTURE_POS_EVENT_GATE_BLUE")
            || StrEqualNoCase(strCodeName.c_str(), "STRUCTURE_POS_EVENT_GATE_RED"))
        {
            m_vecGatePos.push_back(pEntry);
        }
    }

    {
        std::string strSkill;
        strSkill.assign("SKILL_EVENT_FLAG_GET_01", 0x17);
        m_pFlagSkill1 = GetSingleton_CGameReferenceData()->FindSkillByCodeName(strSkill);
    }
    {
        std::string strSkill;
        strSkill.assign("SKILL_EVENT_FLAG_GET_01", 0x17);
        m_pFlagSkill2 = GetSingleton_CGameReferenceData()->FindSkillByCodeName(strSkill);
    }
    if (m_pFlagSkill1 && m_pFlagSkill2)
        return TRUE;
    LogPrintf(0x2000001, "Flag world skill effect not available!!");
    return FALSE;
}

// sub_6454B0
int CFlagWorldManager::MovePlayerToTeam(DWORD dwJID, DWORD* pdwWorldLayer, BYTE byTeam)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return 2;
    Vector3 vPos;
    GetTeamPosition(&vPos, byTeam);
    return GObj_Cast(pPC)->MoveTo(pdwWorldLayer, m_wRegionID, vPos.x, vPos.y, vPos.z, 2)
           == 0;
}

// sub_645520
void CFlagWorldManager::CreateMatch(CMsg* pMsg)
{
    WORD wWorldID;
    WORD wLayerID;
    *pMsg >> wWorldID;
    *pMsg >> wLayerID;
    CFlagWorldMatch* pMatch = new CFlagWorldMatch;
    pMatch->m_wWorldID = wWorldID;
    pMatch->m_wLayerID = wLayerID;
    m_mapMatch.insert(MatchMap::value_type(pMatch->GetWorldLayer(), pMatch));
}

// sub_645600
void CFlagWorldManager::AddMatchMember(CMsg* pMsg)
{
    WORD awWorldLayer[2] = { 1, 1 };
    DWORD dwJID;
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> dwJID;
    MatchMap::iterator it = m_mapMatch.find(MAKELONG(awWorldLayer[0], awWorldLayer[1]));
    if (it != m_mapMatch.end() && it->second)
        it->second->AddMember(dwJID);
}

// sub_6456A0
void CFlagWorldManager::RemoveMatchMember(CMsg* pMsg)
{
    WORD awWorldLayer[2] = { 1, 1 };
    DWORD dwJID;
    *pMsg >> awWorldLayer[0];
    *pMsg >> awWorldLayer[1];
    *pMsg >> dwJID;
    MatchMap::iterator it = m_mapMatch.find(MAKELONG(awWorldLayer[0], awWorldLayer[1]));
    if (it != m_mapMatch.end() && it->second)
        it->second->RemoveMember(dwJID);
}

// sub_645910. Other kinds are ignored (eax: kind - 2).
void CFlagWorldManager::OnParticipationResult(CMsg* pMsg)
{
    BYTE byKind = 0;
    *pMsg >> byKind;
    if (byKind != 1 && byKind != 2)
        return;
    DWORD dwJID;
    BYTE byResult;
    *pMsg >> dwJID;
    *pMsg >> byResult;
    if (!byResult)
    {
        std::list<DWORD>::iterator it =
            std::find(m_listParticipant.begin(), m_listParticipant.end(), dwJID);
        if (byKind == 1)
        {
            if (it == m_listParticipant.end())
                m_listParticipant.push_back(dwJID);
        }
        else if (it != m_listParticipant.end())
        {
            m_listParticipant.erase(it);
        }
    }
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return;
    CGObj* pObj = GObj_Cast(pPC);
    CMsg* pAck = pObj->AllocMsgForPeer(0x34B1);
    BYTE byAckKind = 0xFF;
    pAck->WriteBytes(&byAckKind, 1);
    pAck->WriteBytes(&byResult, 1);
    pObj->SendMsgToPeer(pAck);
}

// sub_645C40
BOOL CFlagWorldManager::IsParticipant(DWORD dwJID)
{
    std::list<DWORD>::iterator it = m_listParticipant.begin();
    while (it != m_listParticipant.end() && *it != dwJID)
        ++it;
    return it != m_listParticipant.end();
}

// sub_645790: the substring is a local std::string (destroyed on every return).
BYTE CFlagWorldManager::GetKisaengFlag(CGObjChar* pNPC, CGObjChar* pPC)
{
    if (!pNPC || !pPC || !GObj_Cast(pNPC)->IsNPCNPC() || !GObj_Cast(pPC)->IsPC()
        || !GetSingleton_CMainProcess()->m_ShardInfo.bFlagEvent)
    {
        return 0;
    }
    std::string strCode;
    strCode.assign("NPC_CH_EVENT_KISAENG1");
    if (!strstr(GObj_Cast(pNPC)->GetCodeName(), strCode.c_str()))
        return 0;
    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    if (std::find(m_listParticipant.begin(), m_listParticipant.end(), dwJID)
        == m_listParticipant.end())
    {
        return 1;
    }
    return 2;
}

// sub_645E20
BOOL CFlagWorldManager::SendShardResult74B0(DWORD dwValue)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x74B0);
    BYTE byKind = 2;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwValue, 4);
    CMainProcess::SendToShardManager(pMsg);
    return TRUE;
}

// sub_646A70
void CFlagWorldManager::CloseEntry()
{
    if (m_bEntryOpen)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(0x74B0);
        BYTE byKind = 9;
        pMsg->WriteBytes(&byKind, 1);
        CMainProcess::SendToShardManager(pMsg);
        m_bEntryOpen = 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the event monsters of a flag world match

// sub_644690
std::string CFlagWorldMatch::GetEventMonsterCodeName() const
{
    switch (m_by8C)
    {
    case 0:
    case 1:
        return std::string("MOB_EV_BEAR_25");
    case 2:
        return std::string("MOB_EV_FOX_45");
    case 3:
        return std::string("MOB_EV_RAVEN_60");
    case 4:
        return std::string("MOB_EV_PENGUIN_75");
    case 5:
        return std::string("MOB_EV_KANGAROO_85");
    case 6:
        return std::string("MOB_EV_JINN_95");
    default:
    {
        BSAssertFail();
        std::string str;
        str.assign("MOB_EV_BEAR_25", 14);
        return str;
    }
    }
}

// sub_6447A0. The cleared place, then the position (the stores in the binary's order).
GOBJ_PLACE CFlagWorldManager::GetEventMonsterPlace(int nSecond)
{
    GOBJ_PLACE place;
    place.z = 0.0f;
    place.dw00 = 0;
    place.y = 0.0f;
    place.dw04 = 0;
    place.x = 0.0f;
    place.wRegionID = 0x8009;
    if (nSecond)
    {
        place.x = 607.0f;
        place.y = 0.0f;
        place.z = 200.0f;
    }
    else
    {
        place.x = 1314.0f;
        place.y = 0.0f;
        place.z = 255.0f;
    }
    return place;
}

// sub_6445A0
FlagWorldTeamSpot* FlagWorldTeamSpot::SetForTeam(int nTeam)
{
    m_vPos.z = 0.0f;
    m_vPos.y = 0.0f;
    m_dw00 = 0;
    m_vPos.x = 0.0f;
    m_dw04 = 0;
    m_w08 = 0;
    switch (nTeam)
    {
    case 0:
        m_w08 = 0x8009;
        m_vPos.x = 992.0f;
        m_vPos.y = 0.0f;
        m_vPos.z = -340.0f;
        break;
    case 1:
        m_w08 = 0x8009;
        m_vPos.x = 1578.0f;
        m_vPos.y = 0.0f;
        m_vPos.z = 202.0f;
        break;
    case 2:
        m_w08 = 0x8009;
        m_vPos.x = 339.0f;
        m_vPos.y = 0.0f;
        m_vPos.z = 198.0f;
        break;
    default:
        BSAssertFail();
        break;
    }
    return this;
}

// sub_644A80
void CFlagWorldMatch::RemovePlayer(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    DWORD dwJID = pObj->GetJID();
    std::map<DWORD, DWORD>::iterator it = m_map28.find(dwJID);
    if (it != m_map28.end())
        m_map28.erase(it);
}

// sub_645740
Vector3* CFlagWorldManager::GetTeamPosition(Vector3* pPos, BYTE byTeam)
{
    if (byTeam == 0)
    {
        pPos->x = 2104.0f;
        pPos->y = 0.0f;
        pPos->z = -8.0f;
    }
    else if (byTeam == 1)
    {
        pPos->x = -183.0f;
        pPos->y = 0.0f;
        pPos->z = 5.0f;
    }
    else
    {
        pPos->x = 0.0f;
        pPos->y = 0.0f;
        pPos->z = 0.0f;
    }
    return pPos;
}

// ---------------------------------------------------------------------------------------------
// Chunk 43

// sub_645B70. The match lookup is the folded hash map find of CPartyManager::FindParty.
void CFlagWorldManager::WriteToStream(CByteStream* pStream, CGObjPC* pPC)
{
    if (!pPC)
        return;
    GOBJ_POSITION pos;
    GObj_Cast(pPC)->GetWorldID(&pos);
    if (pos.wGameWorldID != 1)
    {
        MatchMap::iterator it = m_mapMatch.find(*(DWORD*)&pos);
        CFlagWorldMatch* pMatch = it == m_mapMatch.end() ? NULL : it->second;
        if (pMatch)
        {
            pStream->Write<BYTE>(pMatch->GetTeamOfJID(GObj_Cast(pPC)->GetJID()));
            return;
        }
    }
    pStream->Write<BYTE>(0xFF);
}

// sub_646160
BOOL CFlagWorldManager::Sub646160(CGObjChar* pOwner, CGObjChar* pCaster)
{
    GOBJ_POSITION posCaster;
    GOBJ_POSITION posOwner;
    if (*(DWORD*)GObj_Cast(pCaster)->GetWorldID(&posCaster)
        != *(DWORD*)GObj_Cast(pOwner)->GetWorldID(&posOwner))
        return 0;
    MatchMap::iterator it = m_mapMatch.find(*(DWORD*)GObj_Cast(pCaster)->GetWorldID(&posOwner));
    CFlagWorldMatch* pMatch = it == m_mapMatch.end() ? NULL : it->second;
    if (!pMatch)
        return 0;
    if (GObj_Cast(pCaster)->IsMonster())
        return 1;
    if (GObj_Cast(pOwner)->IsMonster())
        return 1;
    if (GObj_Cast(pCaster)->IsPC() && GObj_Cast(pOwner)->IsPC())
    {
        BYTE byTeam = pMatch->GetTeamOfJID(GObj_Cast(pCaster)->GetJID());
        if (byTeam != pMatch->GetTeamOfJID(GObj_Cast(pOwner)->GetJID()))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// The triggered actors (chunk 44)

// sub_63EC40
__int64 TriggeredActor_HashName(std::string strName)
{
    const char* p = strName.c_str();
    __int64 nHash = 5381;
    while (*p)
    {
        nHash = nHash * 33 + (__int64)(signed char)*p;
        ++p;
    }
    return nHash;
}

// sub_640D50
void CTriggeredActor::Trigger(const std::string& strName)
{
    if (!m_dw94 && !Initialize())
    {
        BSAssertFail();
        m_dw94 = 4;
    }
    std::map<std::string, int>::iterator it = m_mapCondition.find(strName);
    if (it != m_mapCondition.end())
        ++it->second;
    if (m_dw94 != 1)
    {
        LogPrintf(0x2000000, "CTriggeredActor::Trigger -> Trigger status is invalid!!");
        BSAssertFail();
        return;
    }
    if (m_mapCondition.size())
    {
        for (it = m_mapCondition.begin(); it != m_mapCondition.end(); ++it)
        {
            if (!it->second)
                return;
        }
    }
    m_dw94 = 2;
}

// sub_640E50
void CTriggeredActor::ProcessQueue()
{
    if (m_dw94 != 2)
        return;
    while (!m_queueData.empty())
    {
        CTriggerDataPrototype* pData = m_queueData.at(0);
        if (ProcessData(pData) != 1)
            break;
        if (pData)
            delete pData;
        m_queueData.pop_front();
    }
    if (m_queueData.empty())
        m_dw94 = 4;
}

// sub_63F060: both maps hold objects deleted through their deleting destructor (the actors
// through 0x40B510, the same NULL-checked delete).
void CTriggeredActorMgr::Clear()
{
    ActorMap::iterator it;
    for (it = m_mapPrototype.begin(); it != m_mapPrototype.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapPrototype.clear();
    for (it = m_mapActor.begin(); it != m_mapActor.end(); ++it)
    {
        if (it->second)
            delete it->second;
    }
    m_mapActor.clear();
}

// sub_63EE90: an existing key keeps its entry (the new prototype is then lost).
void CTriggeredActorMgr::RegisterPrototypes()
{
    CTriggeredActor* pActor = new CTriggeredWaveSpawner;
    m_mapPrototype.insert(ActorMap::value_type(TriggeredActor_HashName("WaveSpawner"), pActor));
    pActor = new CTriggeredPortalSpawner;
    m_mapPrototype.insert(ActorMap::value_type(TriggeredActor_HashName("PortalSpawner"), pActor));
    pActor = new CTriggeredMsgSender;
    m_mapPrototype.insert(ActorMap::value_type(TriggeredActor_HashName("MsgSender"), pActor));
}

// sub_63F1A0
void CTriggeredActorMgr::Reset()
{
    Clear();
    RegisterPrototypes();
}

// sub_63F2E0
void CTriggeredActorMgr::PushCommand(TriggeredActorCommand* pCommand)
{
    if (!pCommand)
        BSAssertFail();
    m_queueCommand.push_back(pCommand);
}

// ---------------------------------------------------------------------------------------------
// Chunk 80: the actor names, the actor creation and the update of the manager

// sub_63E5A0 (CEventHandlers, EventHandlers.h). The default list is the owner's member right
// after the handlers (raw offset: the owner classes, the quests, are not typed here).
int CEventHandlers::AddBeforeHandler(int nEvent, CEVENTHandler* pHandler, LinkMap* pList)
{
    if (!pHandler)
        BSAssertFail();
    LinkMap* pLinks = pList ? pList : (LinkMap*)((BYTE*)this + sizeof(CEventHandlers));
    return AddHandler(0, nEvent, pHandler, pLinks);
}

// sub_63E7D0
void CTriggeredActor::SetTypeName(const char* pszType)
{
    std::string strType(pszType, strlen(pszType));
    m_strType.assign(strType, 0, std::string::npos);
}

// sub_63E690
void CTriggeredActor::SetName(const char* pszName)
{
    std::string strName(pszName, strlen(pszName));
    SetName(strName);
}

// sub_63E740
void CTriggeredActor::SetName(const std::string& strName)
{
    m_strName.assign(strName, 0, std::string::npos);
    __int64 nHash = TriggeredActor_HashName(std::string(strName, 0, std::string::npos));
    m_dw40 = (DWORD)nHash;
    m_dw44 = (DWORD)(nHash >> 32);
}

// sub_63F1B0. 0x63FB80 is a find.
CTriggeredActor* CTriggeredActorMgr::CreateActor(DWORD dwValue, const char* pszType,
                                                 const char* pszName)
{
    __int64 nTypeHash = TriggeredActor_HashName(std::string(pszType, strlen(pszType)));
    ActorMap::iterator it = m_mapPrototype.find(nTypeHash);
    if (it == m_mapPrototype.end())
        return NULL;
    CTriggeredActor* pActor = it->second->Clone();
    if (!pActor)
    {
        BSAssertFail();
        return NULL;
    }
    pActor->m_dw90 = dwValue;
    pActor->SetTypeName(pszType);
    pActor->SetName(pszName);
    __int64 nKey = ((__int64)pActor->m_dw44 << 32) | pActor->m_dw40;
    m_mapActor.insert(ActorMap::value_type(nKey, pActor));
    return pActor;
}

// sub_63F300 (asm). The queue copy is a std::deque<CTriggeredActor*> (sub_63FBF0 / sub_63FF60).
void CTriggeredActorMgr::Update()
{
    while (!m_queueCommand.empty())
    {
        TriggeredActorCommand* pCommand = m_queueCommand.front();
        if (!pCommand)
        {
            BSAssertFail();
            return;
        }
        m_queueCommand.pop_front();
        Trigger(pCommand->m_str00, pCommand->m_str1C);
        delete pCommand;
    }

    std::deque<CTriggeredActor*> queueActor;
    for (ActorMap::iterator it = m_mapActor.begin(); it != m_mapActor.end(); ++it)
    {
        CTriggeredActor* pActor = it->second;
        if (!pActor)
        {
            BSAssertFail();
            return;
        }
        queueActor.push_back(pActor);
    }
    while (!queueActor.empty())
    {
        CTriggeredActor* pActor = queueActor.front();
        if (!pActor)
        {
            BSAssertFail();
            return;
        }
        queueActor.pop_front();
        if (pActor->m_dw94 == 0 && !pActor->Initialize())
        {
            BSAssertFail();
            pActor->m_dw94 = 4;
        }
        pActor->ProcessQueue();
        for (TriggeredActorCommand* pQueued = pActor->PopQueued(); pQueued;
             pQueued = pActor->PopQueued())
            m_queueCommand.push_back(pQueued);
        if (pActor->IsDone())
        {
            __int64 nKey = ((__int64)pActor->m_dw44 << 32) | pActor->m_dw40;
            ActorMap::iterator itActor = m_mapActor.find(nKey);
            if (itActor == m_mapActor.end())
            {
                BSAssertFail();
                return;
            }
            m_mapActor.erase(itActor);
            delete pActor;                                      // CCmdSrcNet::Destroy (0x40B510)
            return;
        }
    }
}

// sub_63F650
void CTriggeredActorMgr::Trigger(const std::string& strTrigger, const std::string& strActor)
{
    __int64 nKey = TriggeredActor_HashName(std::string(strActor, 0, std::string::npos));
    ActorMap::iterator it = m_mapActor.find(nKey);
    if (it == m_mapActor.end())
        return;
    CTriggeredActor* pActor = it->second;
    if (!pActor)
    {
        BSAssertFail();
        return;
    }
    pActor->Trigger(strTrigger);
}

// ---------------------------------------------------------------------------------------------
// Chunk 66 (a callee of CGuildManager::RequestWar; order2 chunk 93)

// sub_648220 (IDA's CPartyManager::FindParty_wrap; world / layer in eax, manager in edi): the
// match lookup (the folded find of 0x645BE0) of the DWORD; neg / sbb / neg gives 1 or 0.
BOOL CFlagWorldManager::HasWorld(const DWORD* pdwWorldLayer)
{
    return m_mapMatch.find(*pdwWorldLayer) != m_mapMatch.end();
}

namespace
{

// The 0x34B1 notice {byKind} to every game world (the inlined AllocMsg).
void FlagWorld_BroadcastKind(BYTE byKind)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x34B1);
    pMsg->WriteBytes(&byKind, 1);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

}  // namespace

// sub_645450
void CFlagWorldManager::OnMsgKind2()
{
    m_dwLastTick = 0;
    FlagWorld_BroadcastKind(2);
}

// sub_645EA0
void CFlagWorldManager::OnStarted()
{
    m_dwState = 1;
    m_dwTickBase = GetTickCount();
    FlagWorld_BroadcastKind(4);
}

// sub_645F10: the hash map's clear is inlined in the binary.
int CFlagWorldManager::OnFinished()
{
    m_bEntryOpen = 0;
    m_dwState = 0;
    FlagWorld_BroadcastKind(5);
    for (MatchMap::iterator it = m_mapMatch.begin(); it != m_mapMatch.end(); ++it)
    {
        CFlagWorldMatch* pMatch = it->second;
        if (!pMatch)
            continue;
        if (!g_pGameWorldMgr)
            BSAssertFail();
        CGameWorld* pWorld = g_pGameWorldMgr->FindWorld(pMatch->m_wWorldID);
        CGameWorldLayer* pLayer = pWorld ? pWorld->GetLayer(pMatch->m_wLayerID) : NULL;
        if (!pLayer)
        {
            delete pMatch;                      // the world or layer is gone: no one to send out
            continue;
        }
        GObjUserMap* pUsers = pLayer->GetUsers();
        for (GObjUserMap::iterator itObj = pUsers->begin(); itObj != pUsers->end(); ++itObj)
        {
            if (itObj->second)
                itObj->second->LeaveWorldReq();
        }
        delete pMatch;
    }
    m_mapMatch.clear();
    return 1;
}

// sub_646AC0: the reference data is asserted (GetSingleton) and the world is asserted, then
// read.
void CFlagWorldManager::SendRandomMatchWorld()
{
    const BYTE* pWorld = (const BYTE*)GetSingleton_CGameReferenceData()->FindGameWorldByCodeName((std::string("INS_EVENT_RANDOMMATCH")));
    if (!pWorld)
        BSAssertFail();
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x34B1);
    BYTE byKind = 8;
    WORD wWorldID = *(const WORD*)pWorld;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&wWorldID, 2);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

// sub_6460C0: the match lookup is the folded CPartyManager::FindParty code (NULL for a NULL
// entry too).
DWORD CFlagWorldManager::GetGateTeamScore(const DWORD* pdwWorldLayer, const DWORD* pdwZone)
{
    DWORD nIndex = 0;
    for (std::vector<const BYTE*>::reverse_iterator it = m_vecGatePos.rbegin();
         it != m_vecGatePos.rend(); ++it)
    {
        if (*pdwZone == *(const DWORD*)*it)
            break;
        ++nIndex;
    }
    MatchMap::iterator itMatch = m_mapMatch.find(*pdwWorldLayer);
    if (itMatch == m_mapMatch.end() || !itMatch->second)
        return 0;
    return itMatch->second->m_vecScore.at(nIndex);
}

// sub_644980: the JID lookup is a find (STL_tree_LowerBound_15).
void CFlagWorldMatch::OnMemberResurrect(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    if (*(DWORD*)pObj->GetWorldID(&pos) != GetWorldLayer())
        return;
    if (m_map28.find(pObj->GetJID()) != m_map28.end())
        return;
    DWORD dwTick = GetTickCount() + 30000;
    m_map28.insert(std::map<DWORD, DWORD>::value_type(pObj->GetJID(), dwTick));
    CMsg* pMsg = pObj->AllocMsgForPeer(0x34B1);
    BYTE byFF = 0xFF;
    BYTE byNotice = 0x0D;
    pMsg->WriteBytes(&byFF, 1);
    pMsg->WriteBytes(&byNotice, 1);
    pObj->SendMsgToPeer(pMsg);
}

// ---------------------------------------------------------------------------------------------
// Chunk 95

// sub_6410B0
void CTriggeredActor::QueueCommand(const std::string& strFirst, const std::string& strSecond)
{
    TriggeredActorCommand* pCommand = new TriggeredActorCommand;
    if (pCommand)
    {
        pCommand->m_str00 = strFirst.c_str();
        pCommand->m_str1C = strSecond.c_str();
    }
    m_queue.push_back(pCommand);
}

// sub_642CE0
int CTriggeredActor::CTriggerDataPrototype::GetParamDword(const char* pszKey, DWORD* pdwValue)
{
    __int64 nValue = 0;
    int nResult = GetParamInt64(pszKey, &nValue);
    if (nResult != 1)
        return 0;
    *pdwValue = (DWORD)nValue;
    return nResult;
}

// sub_642D20. The value is copied (sub_402090) before atof.
int CTriggeredActor::CTriggerDataPrototype::GetParamFloat(const char* pszKey, float* pfValue)
{
    if (!m_pStep)
    {
        BSAssertFail();
        return 0;
    }
    if (!m_pStep->FindParam(std::string(pszKey)))
        return 0;
    std::string strValue(*m_pStep->FindParam(std::string(pszKey)), 0, std::string::npos);
    *pfValue = (float)atof(strValue.c_str());
    return 0;
}

// sub_6441D0
int CTriggeredWaveSpawner::RemoveMonster(DWORD dwGameID)
{
    std::map<DWORD, CGObj*>::iterator it = m_mapMonster.find(dwGameID);
    if (it == m_mapMonster.end())
        return 0;
    m_mapMonster.erase(it);
    return 1;
}

namespace WaveSpawnerEventHandler
{

// WaveSpawnerEventHandler::OnDead::vf01 (victim, killer): the victim leaves the spawner's
// monsters (when there is a spawner), then the handler unlinks itself. 0.
int OnDead::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    if (m_pSpawner)
        m_pSpawner->RemoveMonster(((CGObj*)dwVictim)->GetGameID());
    Unlink();
    return 0;
}

}  // namespace WaveSpawnerEventHandler

// ---------------------------------------------------------------------------------------------
// Chunk 110: the steps, the set-up of the actors and their trigger data, the data processing

// sub_641E90
std::string* TriggeredActorStep::FindParam(const char* pszKey)
{
    return FindParam(std::string(pszKey));
}

// sub_640F10. The step's m_dw00 takes the actor's m_dw48 after the constructor cleared it.
TriggeredActorStep* CTriggeredActor::AddStep()
{
    TriggeredActorStep* pStep = new TriggeredActorStep;
    pStep->m_dw00 = m_dw48;
    m_vec4C.push_back(pStep);
    return pStep;
}

// sub_640FF0
void CTriggeredActor::AddCondition(const std::string& strName)
{
    if (m_mapCondition.find(strName) != m_mapCondition.end())
    {
        BSAssertFail();
        return;
    }
    m_mapCondition.insert(std::map<std::string, int>::value_type(strName, 0));
}

// CTriggeredActor::CTriggerDataPrototype::vf01. The parameter is looked up twice.
int CTriggeredActor::CTriggerDataPrototype::Load()
{
    if (!m_pStep || !m_pActor)
        return 0;
    for (int i = 1; i < 50; ++i)
    {
        char szKey[40];
        sprintf_s(szKey, sizeof(szKey), "NeededTrigger%d", i);
        if (!m_pStep->FindParam(szKey))
            break;
        m_pActor->AddCondition(*m_pStep->FindParam(szKey));
    }
    return 1;
}

// sub_643920
int CTriggeredActor::CTriggerDataPrototype::GetParamWord(const char* pszKey, WORD* pwValue)
{
    __int64 nValue = 0;
    int nResult = GetParamInt64(pszKey, &nValue);
    if (nResult != 1)
        return 0;
    *pwValue = (WORD)nValue;
    return nResult;
}

// The region of the reference data (sub_404CC0 on the region map; the reference data asserted).
static BOOL TriggerData_IsKnownRegion(WORD wRegionID)
{
    return MapFindValue(GetSingleton_CGameReferenceData()->GetRegionMap(),
                        (DWORD)wRegionID) != NULL;
}

void CTriggeredActor::CTriggerDataPrototype::LoadDelay(DWORD* pdwDelay)
{
    if (m_pStep->FindParam("Delay"))
    {
        __int64 nValue = 0;
        if (GetParamInt64("Delay", &nValue) == 1)
            *pdwDelay = (DWORD)nValue;
    }
    else
    {
        *pdwDelay = 0;
    }
}

void CTriggeredActor::CTriggerDataPrototype::LoadTrigger(std::string* pstrTrigger)
{
    if (m_pStep->FindParam("Trigger"))
        pstrTrigger->assign(*m_pStep->FindParam("Trigger"), 0, std::string::npos);
}

// CTriggeredMsgSender::CTriggerData::vf01. Every failure after the base's Load is asserted. The
// target is compared case sensitively (std::string::compare); "MsgPtr" holds the message
// pointer in its low DWORD.
int CTriggeredMsgSender::CTriggerData::Load()
{
    if (!CTriggerDataPrototype::Load())
        return 0;
    LoadDelay(&m_dwDelay);
    if (!m_pStep->FindParam("Target"))
    {
        BSAssertFail();
        return 0;
    }
    std::string strTarget(*m_pStep->FindParam("Target"), 0, std::string::npos);
    if (strTarget.compare("ShardManager") && strTarget.compare("Client"))
    {
        BSAssertFail();
        return 0;
    }
    m_strTarget.assign(strTarget, 0, std::string::npos);
    if (m_pStep->FindParam("UserJID"))
    {
        if (strTarget.compare("Client"))
        {
            BSAssertFail();
            return 0;
        }
        GetParamDword("UserJID", &m_dwJID);
    }
    else if (!strTarget.compare("Client"))
    {
        BSAssertFail();
        return 0;
    }
    __int64 nMsg = 0;
    if (!m_pStep->GetMsgPtr(&nMsg))
    {
        BSAssertFail();
        return 0;
    }
    CMsg* pMsg = (CMsg*)(INT_PTR)nMsg;
    if (strTarget.compare("Client") || pMsg->GetOpcode() != 0x2209)
    {
        if (strTarget.compare("ShardManager"))
        {
            BSAssertFail();
            return 0;
        }
    }
    m_pMsg = pMsg;
    LoadTrigger(&m_strTrigger);
    return 1;
}

// CTriggeredPortalSpawner::CTriggerData::vf01. The code name is copied first; the positions
// are read with GetParamFloat (its result is not checked).
int CTriggeredPortalSpawner::CTriggerData::Load()
{
    if (!CTriggerDataPrototype::Load())
        return 0;
    LoadDelay(&m_dwDelay);
    if (!m_pStep->FindParam("CodeName"))
    {
        BSAssertFail();
        return 0;
    }
    std::string strCodeName(*m_pStep->FindParam("CodeName"), 0, std::string::npos);
    if (!m_pStep->FindParam("Pos_RegionID"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamWord("Pos_RegionID", &m_wRegionID);
    if (!TriggerData_IsKnownRegion(m_wRegionID) || !m_pStep->FindParam("Pos_X"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_X", &m_vPos.x);
    if (!m_pStep->FindParam("Pos_Y"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_Y", &m_vPos.y);
    if (!m_pStep->FindParam("Pos_Z"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_Z", &m_vPos.z);
    if (!m_pStep->FindParam("DestPos_RegionID"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamWord("DestPos_RegionID", &m_wTargetRegionID);
    if (!TriggerData_IsKnownRegion(m_wTargetRegionID) || !m_pStep->FindParam("DestPos_X"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("DestPos_X", &m_vTargetPos.x);
    if (!m_pStep->FindParam("DestPos_Y"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("DestPos_Y", &m_vTargetPos.y);
    if (!m_pStep->FindParam("DestPos_Z"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("DestPos_Z", &m_vTargetPos.z);
    LoadTrigger(&m_strTrigger);
    CPublicInstance* pInstance = GetSingleton_CPublicInstanceWorldMgr()->Find(&m_pActor->m_dw90);
    if (!pInstance)
    {
        BSAssertFail();
        return 0;
    }
    CPublicInstance* pTarget = pInstance->FindLinked(strCodeName);
    if (!pTarget)
    {
        BSAssertFail();
        return 0;
    }
    m_dwTargetWorldLayer = MAKELONG(pTarget->m_w34, pTarget->m_w36);
    return 1;
}

// CTriggeredWaveSpawner::CTriggerData::vf01. The code name is looked up again for the log.
int CTriggeredWaveSpawner::CTriggerData::Load()
{
    if (!CTriggerDataPrototype::Load() || !m_pStep)
        return 0;
    if (m_pStep->FindParam("Delay"))
        GetParamDword("Delay", &m_dwDelay);
    else
        m_dwDelay = 0;
    if (!m_pStep->FindParam("CodeName"))
    {
        BSAssertFail();
        return 0;
    }
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(*m_pStep->FindParam("CodeName"));
    if (!pRefObj)
    {
        LogPrintf(0x2000000, "CTriggerData(CTriggeredWaveSpawner): Reference data not exists! %s",
                  m_pStep->FindParam("CodeName")->c_str());
        BSAssertFail();
        return 0;
    }
    m_dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
    if (!m_pStep->FindParam("Pos_RegionID"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamWord("Pos_RegionID", &m_wRegionID);
    if (!TriggerData_IsKnownRegion(m_wRegionID) || !m_pStep->FindParam("Pos_X"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_X", &m_vPos.x);
    if (!m_pStep->FindParam("Pos_Y"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_Y", &m_vPos.y);
    if (!m_pStep->FindParam("Pos_Z"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamFloat("Pos_Z", &m_vPos.z);
    if (!m_pStep->FindParam("Count"))
    {
        BSAssertFail();
        return 0;
    }
    GetParamDword("Count", &m_dwCount);
    LoadTrigger(&m_strTrigger);
    return 1;
}

// The slot 5 of the three actor types (0x6427A0 / 0x643300 / 0x643C50, one shape): every step
// of the type name becomes a trigger data through pfnAdd. The end of the step vector is taken
// once (checked iterators).
template <class TActor>
static int TriggeredActor_InitializeSteps(TActor* pActor, const char* pszType,
                                          int (TActor::*pfnAdd)(TriggeredActorStep*))
{
    std::vector<TriggeredActorStep*>::iterator itEnd = pActor->m_vec4C.end();
    for (std::vector<TriggeredActorStep*>::iterator it = pActor->m_vec4C.begin(); it != itEnd;
         ++it)
    {
        TriggeredActorStep* pStep = *it;
        if (!pStep)
            continue;
        if (!pStep->FindParam("Type"))
        {
            BSAssertFail();
            return 0;
        }
        if (!pStep->FindParam("Type")->compare(pszType) && !(pActor->*pfnAdd)(pStep))
            return 0;
    }
    pActor->m_dw94 = 1;
    return 1;
}

// sub_6428C0. The data's slot 1 runs, its result is not checked.
int CTriggeredMsgSender::AddMsgData(TriggeredActorStep* pStep)
{
    if (!pStep)
    {
        BSAssertFail();
        return 0;
    }
    __int64 nMsg;
    if (!pStep->FindParam("Target") || !pStep->GetMsgPtr(&nMsg))
        return 0;
    CTriggerData* pData = new CTriggerData(this, pStep);
    pData->Load();
    m_queueData.push_back(pData);
    return 1;
}

// CTriggeredMsgSender::vf05
int CTriggeredMsgSender::Initialize()
{
    return TriggeredActor_InitializeSteps(this, "SendMsg", &CTriggeredMsgSender::AddMsgData);
}

// CTriggeredMsgSender::vf02
int CTriggeredMsgSender::ProcessData(CTriggerDataPrototype* pData)
{
    if (!pData)
    {
        BSAssertFail();
        return 0;
    }
    CTriggerData* pMsgData = static_cast<CTriggerData*>(pData);
    if (pMsgData->Send() != 1)
        return 0;
    QueueCommand(m_strName, pMsgData->m_strTrigger);
    return 1;
}

// sub_643420
int CTriggeredPortalSpawner::AddPortalData(TriggeredActorStep* pStep)
{
    if (!pStep)
    {
        BSAssertFail();
        return 0;
    }
    if (!pStep->FindParam("Pos_RegionID") || !pStep->FindParam("Pos_X") ||
        !pStep->FindParam("Pos_Y") || !pStep->FindParam("Pos_Z") ||
        !pStep->FindParam("DestPos_RegionID") || !pStep->FindParam("DestPos_X") ||
        !pStep->FindParam("DestPos_Y") || !pStep->FindParam("DestPos_Z"))
        return 0;
    CTriggerData* pData = new CTriggerData(this, pStep);
    pData->Load();
    m_queueData.push_back(pData);
    return 1;
}

// CTriggeredPortalSpawner::vf05
int CTriggeredPortalSpawner::Initialize()
{
    return TriggeredActor_InitializeSteps(this, "RuntimePortal",
                                          &CTriggeredPortalSpawner::AddPortalData);
}

// CTriggeredPortalSpawner::vf02
int CTriggeredPortalSpawner::ProcessData(CTriggerDataPrototype* pData)
{
    if (!pData)
    {
        BSAssertFail();
        return 0;
    }
    CTriggerData* pPortalData = static_cast<CTriggerData*>(pData);
    if (SpawnPortal(pPortalData) != 1)
        return 0;
    QueueCommand(m_strName, pPortalData->m_strTrigger);
    return 1;
}

// sub_643D70
int CTriggeredWaveSpawner::AddWaveData(TriggeredActorStep* pStep)
{
    if (!pStep)
    {
        BSAssertFail();
        return 0;
    }
    if (!pStep->FindParam("CodeName") || !CheckRefObjCodeName(*pStep->FindParam("CodeName")) ||
        !pStep->FindParam("Pos_RegionID") || !pStep->FindParam("Pos_X") ||
        !pStep->FindParam("Pos_Y") || !pStep->FindParam("Pos_Z"))
        return 0;
    CTriggerData* pData = new CTriggerData(this, pStep);
    pData->Load();
    m_queueData.push_back(pData);
    return 1;
}

// CTriggeredWaveSpawner::vf05
int CTriggeredWaveSpawner::Initialize()
{
    return TriggeredActor_InitializeSteps(this, "MobShower", &CTriggeredWaveSpawner::AddWaveData);
}

// CTriggeredWaveSpawner::vf02
int CTriggeredWaveSpawner::ProcessData(CTriggerDataPrototype* pData)
{
    if (!pData)
    {
        BSAssertFail();
        return 1;
    }
    CTriggerData* pWave = static_cast<CTriggerData*>(pData);
    if (pWave->m_dwState == 0)
    {
        if (SpawnWave(pWave) != 1)
            return 1;
        pWave->m_dwState = 1;
        return 0;
    }
    if (pWave->m_dwState != 1 || m_mapMonster.size())
        return 0;
    if (!m_strName.size() || !pWave->m_strTrigger.size())
        return 1;
    QueueCommand(m_strName, pWave->m_strTrigger);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// Chunk 110: the flag world (the shard manager's 0x34B1, the participation request, the event
// monsters, the flag pole names)

// sub_644630
const char* CFlagWorldManager::GetFlagPoleCodeName(int nTeam, int nKind)
{
    if (nKind == 0)
    {
        if (nTeam == 0)
            return "NPC_EVENT_FLAGWAR_FLAP_FLAGPOLE_WHITE";
        if (nTeam == 1)
            return "NPC_EVENT_FLAGWAR_FLAP_FLAGPOLE_RED";
        if (nTeam == 2)
            return "NPC_EVENT_FLAGWAR_FLAP_FLAGPOLE_BLUE";
    }
    else if (nKind == 1)
    {
        if (nTeam == 0)
            return "NPC_EVENT_FLAGWAR_FLAGPOLE_WHITE";
        if (nTeam == 1)
            return "NPC_EVENT_FLAGWAR_FLAGPOLE_RED";
        if (nTeam == 2)
            return "NPC_EVENT_FLAGWAR_FLAGPOLE_BLUE";
    }
    BSAssertFail();
    return "";
}

// sub_645C90. The game is asserted before the player lookup (CGame::FindPCByJID).
int CFlagWorldManager::RequestParticipation(DWORD dwJID)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return 0;
    BYTE byMaxLevel = pPC->GetMaxLevel();
    if (byMaxLevel < 20)
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(0x34B1);
        BYTE byFF = 0xFF;
        BYTE byKind = 5;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byKind, 1);
        pPC->SendMsgToPeer(pMsg);
        return 0;
    }
    if (!CanParticipate(dwJID))
    {
        CMsg* pMsg = pPC->AllocMsgForPeer(0x34B1);
        BYTE byFF = 0xFF;
        BYTE byKind = 0x15;
        pMsg->WriteBytes(&byFF, 1);
        pMsg->WriteBytes(&byKind, 1);
        pPC->SendMsgToPeer(pMsg);
        return 0;
    }
    DWORD dwTime = (DWORD)m_dt60.GetTime();
    CLogBuilder* pLog = GetSingleton_CLogBuilder();
    DWORD dwLevel = (DWORD)pPC->GetLevel() << 8;
    pLog->LogChar(NULL, pPC, 0xEA, dwTime, dwLevel | 1);
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x74B0);
    BYTE byKind = 1;
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&dwJID, 4);
    pMsg->WriteBytes(&byMaxLevel, 1);
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

// sub_645E80
int CFlagWorldManager::OnParticipationReq(DWORD dwJID)
{
    if (IsParticipant(dwJID))
        return SendShardResult74B0(dwJID);
    return RequestParticipation(dwJID);
}

namespace FLAG_WORLD_EVENT_HANDLERS
{

// FLAG_WORLD_EVENT_HANDLERS::OnDead_Monster::vf01
int OnDead_Monster::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    if (!dwVictim || !dwKiller)
        return 2;
    if (!((CGObj*)dwVictim)->IsChar())
    {
        BSAssertFail();
        return 2;
    }
    return 3;
}

}  // namespace FLAG_WORLD_EVENT_HANDLERS

// sub_646510. The match is looked up again for each place; the key monster index is
// rand() % 10 per place.
int CFlagWorldManager::SpawnEventMonsters(const DWORD* pdwWorldLayer)
{
    for (int nPlace = 0; nPlace < 2; ++nPlace)
    {
        MatchMap::iterator itMatch = m_mapMatch.find(*pdwWorldLayer);
        CFlagWorldMatch* pMatch = itMatch != m_mapMatch.end() ? itMatch->second : NULL;
        if (!pMatch)
            break;
        DWORD dwKeyIndex = (DWORD)(rand() % 10);
        for (DWORD i = 0; i < 10; ++i)
        {
            CGObj* pMonster;
            {
                std::string strCodeName = pMatch->GetEventMonsterCodeName();
                GOBJ_PLACE place = GetEventMonsterPlace(nPlace);
                pMonster = SpawnMonsterAt(strCodeName.c_str(), &place,
                                          (const WORD*)pdwWorldLayer, 300.0f);
            }
            if (!pMonster)
            {
                BSAssertFail();                         // a failed spawn is skipped
                continue;
            }
            CEventHandlers* pHandlers = pMonster->GetEventHandlers();
            if (!pHandlers)
            {
                BSAssertFail();
                return 0;
            }
            if (i == dwKeyIndex)
                pHandlers->AddHandler(0, 2, new FLAG_WORLD_EVENT_HANDLERS::OnDead_Monster_Key,
                                      NULL);
            pHandlers->AddHandler(2, 2, new FLAG_WORLD_EVENT_HANDLERS::OnDead_Monster, NULL);
        }
    }
    return 1;
}

// sub_644FA0. The kind is read with the direction flag of the packet (CMsg::operator>>); the
// kind 1 world / layer WORDs start at 1. The kinds 10 and 15 .. 254 are asserted.
void CFlagWorldManager::OnMsg34B1(CMsg* pMsg)
{
    BYTE byKind = 0;
    *pMsg >> byKind;
    switch (byKind)
    {
    case 1:     // a member's team: move him to the team's start, then the team / level class
    {
        DWORD dwJID = 0;
        WORD awWorldLayer[2] = { 1, 1 };
        BYTE byTeam = 0;
        BYTE byLevelClass = 0;
        *pMsg >> dwJID;
        *pMsg >> awWorldLayer[0];
        *pMsg >> awWorldLayer[1];
        *pMsg >> byTeam;
        *pMsg >> byLevelClass;
        if (byTeam != 0 && byTeam != 1)
        {
            BSAssertFail();
            LogPrintf(0x2000001, "Abnormal Team Number!!. TeamNo : %d", byTeam);
            return;
        }
        int nResult = MovePlayerToTeam(dwJID, (DWORD*)awWorldLayer, byTeam);
        if (nResult == 1)
        {
            CGObjPC* pPC = CGame::FindPCByJID(dwJID);
            if (!pPC)
                return;
            CMsg* pNotice = pPC->AllocMsgForPeer(0x34B1);
            BYTE byFF = 0xFF;
            BYTE byNotice = 1;
            pNotice->WriteBytes(&byFF, 1);
            pNotice->WriteBytes(&byNotice, 1);
            pPC->SendMsgToPeer(pNotice);
            return;
        }
        if (nResult != 0 && nResult != 2)
        {
            BSAssertFail();
            return;
        }
        MatchMap::iterator it = m_mapMatch.find(*(DWORD*)awWorldLayer);
        CFlagWorldMatch* pMatch = it != m_mapMatch.end() ? it->second : NULL;
        if (!pMatch)
        {
            BSAssertFail();
            return;
        }
        if (byLevelClass > 6)
            BSAssertFail();
        pMatch->m_by8C = byLevelClass;
        pMatch->SetTeamOfJID(dwJID, byTeam);
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        DWORD dwTime = (DWORD)m_dt60.GetTime();
        CLogBuilder* pLog = GetSingleton_CLogBuilder();
        DWORD dwLevel = (DWORD)pPC->GetLevel() << 8;
        pLog->LogChar(NULL, pPC, 0xEA, dwTime, dwLevel | 2);
        return;
    }
    case 2:     // the event time
    {
        DWORD dwTime = 0;
        *pMsg >> dwTime;
        m_dt60.m_time = (__time32_t)dwTime;     // CDateTime(__time32_t) on the member
        OnMsgKind2();
        return;
    }
    case 3:
        EndParticipation();
        return;
    case 4:
        OnStarted();
        return;
    case 5:
        OnFinished();
        return;
    case 6:
        CreateMatch(pMsg);
        return;
    case 7:
        AddMatchMember(pMsg);
        return;
    case 8:
        SendRandomMatchWorld();
        return;
    case 9:
        AwardWinners();
        return;
    case 11:
        RemoveMatchMember(pMsg);
        return;
    case 12:    // the entry time is over
        m_dwTickBase = GetTickCount() - 1210000;
        return;
    case 13:
    case 14:    // relayed to every game world (the world manager asserted)
    {
        CMsg* pRelay = g_pBSNet->AllocMsg(FALSE);
        pRelay->SetOpcode(0x34B1);
        pRelay->WriteBytes(&byKind, 1);
        GetSingleton_CGameWorldMgr()->Broadcast(pRelay);
        return;
    }
    case 0xFF:  // a notice for one player
    {
        DWORD dwJID = 0;
        BYTE byNotice = 0;
        *pMsg >> dwJID;
        *pMsg >> byNotice;
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (!pPC)
            return;
        CMsg* pNotice = pPC->AllocMsgForPeer(0x34B1);
        BYTE byFF = 0xFF;
        pNotice->WriteBytes(&byFF, 1);
        pNotice->WriteBytes(&byNotice, 1);
        pPC->SendMsgToPeer(pNotice);
        return;
    }
    default:
        BSAssertFail();
        return;
    }
}

// ---------------------------------------------------------------------------------------------
// CFlagWorldManager: the static object and its construction (chunk 95)

// 0xD6A9F4
CFlagWorldManager* g_pFlagWorldManager = NULL;

// 0xD15948 (dynamic initializer sub_644AF0, atexit destructor sub_644C00).
CFlagWorldManager g_FlagWorldManager;

// sub_644AF0: the binary sets g_pFlagWorldManager before it builds the members (nothing runs in
// between). m_dwState, m_dwLastTick and m_dt60 are not written (zero as a static object).
CFlagWorldManager::CFlagWorldManager()
{
    if (g_pFlagWorldManager)
        BSAssertFail();
    g_pFlagWorldManager = this;
    m_bEntryOpen = 0;
    m_wRegionID = 0x8009;
    m_dwTickBase = 0xFFFFFFFF;
    m_pFlagSkill2 = NULL;
    m_pFlagSkill1 = NULL;
}

// sub_644C00 (the atexit function with the inlined destructor): the binary clears
// g_pFlagWorldManager after the members are destroyed, the body here before.
CFlagWorldManager::~CFlagWorldManager()
{
    g_pFlagWorldManager = NULL;
}

// sub_646230
CGObj* CFlagWorldManager::SpawnMonsterAt(const char* pszCodeName, GOBJ_PLACE* pPlace,
                                         const WORD* pwWorldKey, float fRadius)
{
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(std::string(pszCodeName));
    if (!pRefObj)
    {
        BSAssertFail();
        return NULL;
    }
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(pwWorldKey[0]);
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
    BYTE byFlags = ((const RefObjCommon*)pRefObj)->Rarity;
    double dDegrees = fRandom * 360.0;
    float fAngle = (float)((dDegrees + 0.0) * 0.01745329238474369);
    void* pAI = GetSingleton_CGameAI()->FindForRef(
        reinterpret_cast<const RefObjCommon*>(pRefObj), byFlags);
    return (CGObj*)GetSingleton_CGameWorldMgr()->SpawnMonster(
        pPlace, *(const DWORD*)pwWorldKey, 0, pRefObj, 0, (INT_PTR)pAI, fAngle, fRadius,
        (BYTE)(byFlags & 0x0F), 0, 0, 0.0f, 1);
}

namespace FLAG_WORLD_EVENT_HANDLERS
{

// FLAG_WORLD_EVENT_HANDLERS::OnDead_Monster_Key::vf01
int OnDead_Monster_Key::Handle(CGameEventArg* pArg)
{
    DWORD_PTR dwVictim = 0;
    DWORD_PTR dwKiller = 0;
    pArg->Read(&dwVictim, sizeof(dwVictim));
    pArg->Read(&dwKiller, sizeof(dwKiller));
    CGObj* pVictim = (CGObj*)dwVictim;
    if (!pVictim || !dwKiller)
        return 2;
    if (pVictim->IsChar())
    {
        if (!g_pFlagWorldManager)
            BSAssertFail();
        GOBJ_POSITION pos;
        if (CFlagWorldManager::SpawnMonsterAt("NPC_EVENT_FLAGWAR_MASTERKEY", &pVictim->GetPlace(),
                                              (const WORD*)pVictim->GetWorldID(&pos), 0.0f))
        {
            Unlink();
            return 0;
        }
    }
    BSAssertFail();
    return 2;
}

}  // namespace FLAG_WORLD_EVENT_HANDLERS

// ---------------------------------------------------------------------------------------------
// CFlagWorldManager 0x646850 .. 0x6485A0 (chunks 75 / 80 / 93 / 95 / 108 / 110): the flag poles,
// the entry, the flag holder, the participants and the end of the flag world. Moved here from
// TJ_PenaltyKeeper.cpp in the cleanup pass (the obj of TriggeredActor.cpp runs to 0x649DA0).

namespace
{

// 0x34B1 {0xFF, byKind} to the object.
void FlagWorld_SendNotice(CGObj* pObj, BYTE byKind)
{
    CMsg* pMsg = pObj->AllocMsgForPeer(0x34B1);
    BYTE byFF = 0xFF;
    pMsg->WriteBytes(&byFF, 1);
    pMsg->WriteBytes(&byKind, 1);
    pObj->SendMsgToPeer(pMsg);
}

// The player gets the move command 0x7021 to 10 from the flag on the line from the flag to him
// (GetOffsetXZ with the flag's position and region first); every product and sum is stored as a
// float before the cast to int. A refused message is skipped and released.
void FlagWorld_MoveToFlag(CGObj* pPC, CGObj* pFlag)
{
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
    float fX = (float)(vDir.x * 10.0);
    float fY = (float)(vDir.y * 10.0);
    float fZ = (float)(10.0 * vDir.z);
    float fDestX = fX + vBase.x;
    float fDestY = vBase.y + fY;
    float fDestZ = vBase.z + fZ;
    move.x = (int)fDestX;
    move.y = (int)fDestY;
    move.z = (int)fDestZ;
    CCmdSource* pSource = static_cast<CGObjChar*>(pPC)->m_pCmdSource;
    CMsg* pMsg = pSource->AllocCmdMsg(0x7021);
    move.Write(pMsg, FALSE);
    if (!static_cast<CGObjChar*>(pPC)->m_pCmdSource->PushCmd(pMsg))
    {
        pMsg->SkipRemaining();
        static_cast<CGObjChar*>(pPC)->m_pCmdSource->ReleaseCmdMsg(pMsg);
    }
}

// Every player object of the layer of pPC gets 0x34B1 {0x0A, the game ID of pPC}.
void FlagWorld_NotifyLayer(CGObj* pPC)
{
    GObjUserMap* pUsers = pPC->m_WorldContext.m_pLayer->GetUsers();
    for (GObjUserMap::iterator it = pUsers->begin(); it != pUsers->end(); ++it)
    {
        CGObj* pUser = it->second;
        if (!pUser || !pUser->IsPC())
            continue;
        CMsg* pMsg = pUser->AllocMsgForPeer(0x34B1);
        DWORD dwGameID = pPC->GetGameID();
        BYTE byKind = 0x0A;
        pMsg->WriteBytes(&byKind, 1);
        pMsg->WriteBytes(&dwGameID, 4);
        pUser->SendMsgToPeer(pMsg);
    }
}

}  // namespace

// GetTickCount_wrap_11 (0x648230)
BOOL CFlagWorldManager::IsIntervalElapsed()
{
    DWORD dwTick = GetTickCount() - 10000 - m_dwTickBase;
    if (dwTick - m_dwLastTick <= 10000)
        return FALSE;
    m_dwLastTick = dwTick;
    return TRUE;
}

// sub_648270. g_pMap is only asserted (GetSingleton_CMap); the region ID is read before the
// world / layer.
BOOL CFlagWorldManager::CanParticipate(DWORD dwJID)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
        return FALSE;
    CGObj* pObj = GObj_Cast(pPC);
    if (!pObj->IsPC())
        return FALSE;
    if (pObj->GetLifeState() != 1)
        return FALSE;
    BYTE byState = pObj->m_pLifeState[6];
    if (byState == 7 || byState == 4 || byState == 6 || byState == 2 || pObj->GetJobState() != 4
        || pPC->IsInFreeBattleTeam() || pPC->GetGuildByte44())
    {
        return FALSE;
    }
    GetSingleton_CMap();
    WORD wRegionID;
    wRegionID = *pObj->GetRegionID(&wRegionID);
    GOBJ_POSITION pos;
    CRegion* pRegion = (CRegion*)CMap::FindRegion((DWORD*)pObj->GetWorldID(&pos), wRegionID);
    if (!pRegion)
    {
        BSAssertFail();
        return FALSE;
    }
    if (((const RefRegionRow*)pRegion->m_pRef)->IsBattleField == 1)
        return FALSE;
    return pObj->QB_IsBlocked(0x40000) != 1;
}

// sub_648360. The JIDs are read while 4 bytes are left.
void CFlagWorldManager::OnParticipantLevelsReq(CMsg* pMsg)
{
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0xB4B7);
    while (pMsg->GetUnreadSize() >= 4)
    {
        DWORD dwJID;
        *pMsg >> dwJID;
        BYTE byResult;
        if (!CGame::FindPCByJID(dwJID))
        {
            byResult = 2;
            pOut->WriteBytes(&dwJID, 4);
        }
        else
        {
            BOOL bCan = CanParticipate(dwJID);
            pOut->WriteBytes(&dwJID, 4);
            byResult = bCan ? 1 : 0;
        }
        pOut->WriteBytes(&byResult, 1);
    }
    CMainProcess::SendToShardManager(pOut);
}

// sub_646EA0
void CFlagWorldManager::OnGateSelected(CGObj* pObj)
{
    GOBJ_POSITION pos;
    BYTE byTeam = 0;
    CFlagWorldMatch* pMatch = NULL;
    MatchMap::iterator itMatch = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (itMatch != m_mapMatch.end())
        pMatch = itMatch->second;
    if (pMatch)
    {
        byTeam = pMatch->GetTeamOfJID(pObj->GetJID());
        pMatch->m_vecScore.at(byTeam) = 1;
    }
    else
    {
        BSAssertFail();
        return;
    }
    DWORD dwGate = 0;
    int nIndex = 0;
    for (std::vector<const BYTE*>::reverse_iterator it = m_vecGatePos.rbegin();
         it != m_vecGatePos.rend(); ++it, ++nIndex)
    {
        if (nIndex == byTeam)
        {
            dwGate = *(const DWORD*)*it;
            break;
        }
    }
    for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
         it != pMatch->m_mapTeam.end(); ++it)
    {
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
            continue;
        GOBJ_POSITION posPC;
        if (*(DWORD*)GObj_Cast(pPC)->GetWorldID(&posPC) != pMatch->GetWorldLayer())
            continue;
        CMsg* pMsg = GObj_Cast(pPC)->AllocMsgForPeer(0x34B1);
        BYTE abyKind[2] = { 0xFF, 0x0B };
        pMsg->WriteBytes(&abyKind[0], 1);
        pMsg->WriteBytes(&abyKind[1], 1);
        pMsg->WriteBytes(&dwGate, 4);
        pMsg->WriteBytes(&byTeam, 1);
        *pMsg << pObj->GetCharName();
        GObj_Cast(pPC)->SendMsgToPeer(pMsg);
    }
}

// sub_6473B0
void CFlagWorldManager::ReleaseFlag(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    MatchMap::iterator it = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (it == m_mapMatch.end() || !it->second)
        return;
    CFlagWorldMatch* pMatch = it->second;
    if (pMatch->m_dwHolderJID)
        return;
    for (int i = 0; i < 3; ++i)
    {
        FlagWorldTeamState& state = pMatch->m_aState[i];
        if (state.m_dw0C && (!state.m_dw08 || state.m_dw08 == pObj->GetJID()))
        {
            state.m_dw0C = 0;
            state.m_dw04 = 1;
            state.m_dw08 = 0;
        }
    }
    ((CGObjPC*)pObj)->SetAsyncQueryPending(0);
    ((CGObjPC*)pObj)->vf426();
}

// sub_6470A0. The match lookup is the folded CPartyManager::FindParty code.
void CFlagWorldManager::TakeFlagNPC(CGObj* pNPC, CGObj* pPC)
{
    if (!pPC || !pNPC || !pPC->IsPC() || !pNPC->IsNPC())
        return;
    GOBJ_PLACE place = pPC->GetPlace();
    if (g_pRegionManager->ResolveMove(1, 1, &pNPC->GetPlace(), &place, NULL, NULL) == 1)
    {
        FlagWorld_SendNotice(pPC, 0x18);
        return;
    }
    pNPC->SetLifeState(3, 0xFF, 0.0f);
    GOBJ_POSITION pos;
    MatchMap::iterator it = m_mapMatch.find(*(DWORD*)pPC->GetWorldID(&pos));
    if (it == m_mapMatch.end() || !it->second)
    {
        BSAssertFail();
        return;
    }
    DWORD dwJID = pPC->GetJID();
    GOBJ_POSITION posKey;
    SetFlagHolder((const DWORD*)pPC->GetWorldID(&posKey), dwJID);
    ((CGObjPC*)pPC)->vf426();
}

// sub_6471D0. The checked tree iterators of the team map are walked as plain iterators; for a
// player that is not the holder the loop stops at its first entry (no message).
void CFlagWorldManager::OnPlayerDead(CGObj* pObj)
{
    if (!pObj)
        return;
    GOBJ_POSITION pos;
    MatchMap::iterator itMatch = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (itMatch == m_mapMatch.end() || !itMatch->second)
        return;
    CFlagWorldMatch* pMatch = itMatch->second;
    BOOL bHolder = FALSE;
    if (pMatch->m_dwHolderJID == pObj->GetJID())
    {
        bHolder = TRUE;
        if (!g_pFlagWorldManager)
            BSAssertFail();
        GOBJ_POSITION posKey;
        if (!SpawnMonsterAt("NPC_EVENT_FLAGWAR_FLAG", &pObj->GetPlace(),
                            (const WORD*)pObj->GetWorldID(&posKey), 0.0f))
        {
            BSAssertFail();
            return;
        }
        GOBJ_POSITION posHolder;
        SetFlagHolder((const DWORD*)pObj->GetWorldID(&posHolder), 0);
        for (int i = 0; i < 3; ++i)
        {
            pMatch->m_aState[i].m_dw0C = 0;
            pMatch->m_aState[i].m_dw08 = 0;
            pMatch->m_aState[i].m_dw04 = 1;
        }
    }
    for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
         it != pMatch->m_mapTeam.end(); ++it)
    {
        if (!bHolder)
            break;
        CGObjPC* pPC = CGame::FindPCByJID(it->first);
        if (!pPC)
            continue;
        GOBJ_POSITION posPC;
        if (*(DWORD*)GObj_Cast(pPC)->GetWorldID(&posPC) != pMatch->GetWorldLayer())
            continue;
        FlagWorld_SendNotice(GObj_Cast(pPC), 0x0F);
    }
}

// sub_647D40. The checked tree iterators of the team map are walked as plain iterators.
void CFlagWorldManager::SetFlagHolder(const DWORD* pdwWorldLayer, DWORD dwJID)
{
    MatchMap::iterator itMatch = m_mapMatch.find(*pdwWorldLayer);
    if (itMatch == m_mapMatch.end() || !itMatch->second)
    {
        BSAssertFail();
        return;
    }
    CFlagWorldMatch* pMatch = itMatch->second;
    if (!dwJID)
    {
        if (pMatch->m_dwHolderJID)
        {
            CGObjPC* pOld = CGame::FindPCByJID(pMatch->m_dwHolderJID);
            if (pOld)
            {
                BYTE byTeam = pMatch->GetTeamOfJID(pMatch->m_dwHolderJID);
                if (byTeam > 1)
                {
                    BSAssertFail();
                    LogPrintf(0x2000001, "Abnormal Team Number!!. TeamNo : %d", byTeam);
                    return;
                }
                pMatch->m_dwC4 = 0;
                const RefSkill* pSkill = byTeam ? m_pFlagSkill2 : m_pFlagSkill1;
                ((CGObjChar*)pOld)->m_SkillBlock.EndBuff((DWORD)pSkill->ID);
                pOld->SetAsyncQueryPending(0);
            }
        }
        pMatch->SetHolderJID(dwJID);
        return;
    }
    if (dwJID == pMatch->m_dwHolderJID)
    {
        pMatch->SetHolderJID(dwJID);
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        pMatch->SetHolderJID(dwJID);
        return;
    }
    BYTE byTeam = pMatch->GetTeamOfJID(dwJID);
    if (byTeam > 1)
    {
        LogPrintf(0x2000001, "Abnormal TeamNumber for Flagworld!!. TeamNo : %d", byTeam);
        BSAssertFail();
        return;
    }
    const RefSkill* pSkill = byTeam ? m_pFlagSkill2 : m_pFlagSkill1;
    if (!pSkill)
    {
        LogPrintf(0x2000001, "EngageBuffSkill Failed. m_pSkillEffect[ %d ] == NULL", byTeam);
        BSAssertFail();
        return;
    }
    // The binary tests the address of the skill block (+0xA30) for NULL.
    if ((DWORD_PTR)pPC == (DWORD_PTR)0 - FIELD_OFFSET(CGObjChar, m_SkillBlock))
    {
        LogPrintf(0x2000001, "SkillManager is NULL!!!");
        BSAssertFail();
        return;
    }
    if (!((CGObjChar*)pPC)->m_SkillBlock.UseSkill(pSkill,
                                                  0, 0))
    {
        LogPrintf(0x2000001, "EngageBuffSkill Failed( %s). TeamNo : %d",
                  pSkill->Basic_Code.c_str(), byTeam);
        BSAssertFail();
        return;
    }
    pMatch->m_dwC4 = GetTickCount();
    for (CFlagWorldMatch::TeamByJIDMap::iterator it = pMatch->m_mapTeam.begin();
         it != pMatch->m_mapTeam.end(); ++it)
    {
        BYTE byEntryTeam = it->second;
        CGObjPC* pMember = CGame::FindPCByJID(it->first);
        if (!pMember)
            continue;
        GOBJ_POSITION pos;
        if (*(DWORD*)GObj_Cast(pMember)->GetWorldID(&pos) != pMatch->GetWorldLayer())
            continue;
        CMsg* pMsg = GObj_Cast(pMember)->AllocMsgForPeer(0x34B1);
        BYTE byFF = 0xFF;
        pMsg->WriteBytes(&byFF, 1);
        if (byEntryTeam == byTeam)
        {
            BYTE byKind = 9;
            pMsg->WriteBytes(&byKind, 1);
            *pMsg << GObj_Cast(pPC)->GetCharName();
        }
        else
        {
            BYTE byKind = 10;
            pMsg->WriteBytes(&byKind, 1);
        }
        GObj_Cast(pMember)->SendMsgToPeer(pMsg);
    }
    pPC->SetAsyncQueryPending(0);
    pMatch->SetHolderJID(dwJID);
}

// DB_AddFlagEventParticipant (0x6480E0)
// sub_6484E0
void CFlagWorldManager::BeginParticipation(DWORD dwEntryOpen)
{
    m_bEntryOpen = dwEntryOpen;
    OnMsgKind2();
}

// sub_6484F0. The broadcast of kind 3 is inlined (SendKindToWorlds' code).
void CFlagWorldManager::EndParticipation()
{
    m_listParticipant.clear();
    SendKindToWorlds(3);
}

// sub_648550
void CFlagWorldManager::SendKindToWorlds(BYTE byKind)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x34B1);
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
}

// sub_6485A0
void CFlagWorldManager::FinishFlagWorld()
{
    OnFinished();
}

// DB_AddFlagEventParticipant (0x6480E0)
BOOL CFlagWorldManager::AddEventParticipant(CGObjPC* pPC)
{
    if (!pPC || !GObj_Cast(pPC)->IsPC())
        return FALSE;
    char szQuery[0xC00];
    StringCchPrintfA(szQuery, 0xC00, "exec _AddFlagEventParticipant %d",
                     GObj_Cast(pPC)->GetJID());
    std::string strQuery(szQuery);
    AQ_BrutalQuery::Post(strQuery.c_str());
    FlagWorld_SendNotice(GObj_Cast(pPC), 0x0C);
    return TRUE;
}

// sub_647460 (chunk 76, C75 pending). The team index loop compares the team object's game ID
// with the flag's (the flag's is read first).
void CFlagWorldManager::TakeFlag(CGObj* pFlag, CGObj* pObj)
{
    if (!pObj || !pFlag)
    {
        BSAssertFail();
        return;
    }
    if (!pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    MatchMap::iterator itMatch = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (itMatch == m_mapMatch.end() || !itMatch->second)
        return;
    CFlagWorldMatch* pMatch = itMatch->second;
    unsigned int nTeam = 0;
    for (;;)
    {
        CGObj* pTeamObj = pMatch->GetTeamObject(nTeam);
        DWORD dwFlagID = pFlag->GetGameID();
        if (pTeamObj->GetGameID() == dwFlagID)
            break;
        if (++nTeam >= 3)
            break;
    }
    switch (nTeam)
    {
    case 0:
        break;
    case 1:
        if (pMatch->GetTeamOfJID(pObj->GetJID()) != 1)
            return;
        break;
    case 2:
        if (pMatch->GetTeamOfJID(pObj->GetJID()) != 0)
            return;
        break;
    default:
        BSAssertFail();
        return;
    }
    FlagWorldTeamState* pState = &pMatch->m_aState[nTeam];
    if (pState->m_dw00 != 0)
        return;
    if (pState->m_dw0C)
    {
        CMsg* pMsg = pObj->AllocMsgForPeer(0x34B1);
        BYTE byResult = 0xFF;
        BYTE byKind = 0x12;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&byKind, 1);
        pObj->SendMsgToPeer(pMsg);
        return;
    }
    if (!pObj->IsInRange(pFlag, 15.0f))
    {
        FlagWorld_MoveToFlag(pObj, pFlag);
        return;
    }
    FlagWorld_NotifyLayer(pObj);
    pState->m_dw0C = GetTickCount() + 5000;
    pState->m_dw04 = 1;
    pState->m_dw08 = pObj->GetJID();
    ((CGObjPC*)pObj)->SetAsyncQueryPending(1);
    ((CGObjPC*)pObj)->vf426();
}

// sub_647880 (chunk 76, C75 pending). Here the team object's game ID is read first.
void CFlagWorldManager::ReturnFlag(CGObj* pFlag, CGObj* pObj)
{
    if (!pObj || !pFlag)
    {
        BSAssertFail();
        return;
    }
    if (!pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    MatchMap::iterator itMatch = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (itMatch == m_mapMatch.end() || !itMatch->second)
        return;
    CFlagWorldMatch* pMatch = itMatch->second;
    DWORD dwHolderJID = pMatch->m_dwHolderJID;
    if (pObj->GetJID() != dwHolderJID)
        return;
    unsigned int nTeam = 0;
    for (;;)
    {
        DWORD dwTeamObjID = pMatch->GetTeamObject(nTeam)->GetGameID();
        if (dwTeamObjID == pFlag->GetGameID())
            break;
        if (++nTeam >= 3)
            break;
    }
    switch (nTeam)
    {
    case 0:
        return;
    case 1:
        if (pMatch->GetTeamOfJID(pObj->GetJID()) != 0)
            return;
        break;
    case 2:
        if (pMatch->GetTeamOfJID(pObj->GetJID()) != 1)
            return;
        break;
    default:
        BSAssertFail();
        return;
    }
    FlagWorldTeamState* pState = &pMatch->m_aState[nTeam];
    if (pState->m_dw00 != 1)
        return;
    if (pState->m_dw0C)
    {
        CMsg* pMsg = pObj->AllocMsgForPeer(0x34B1);
        BYTE byResult = 0xFF;
        BYTE byKind = 0x13;
        pMsg->WriteBytes(&byResult, 1);
        pMsg->WriteBytes(&byKind, 1);
        pObj->SendMsgToPeer(pMsg);
        return;
    }
    if (!pObj->IsInRange(pFlag, 15.0f))
    {
        FlagWorld_MoveToFlag(pObj, pFlag);
        return;
    }
    FlagWorld_NotifyLayer(pObj);
    pState->m_dw0C = GetTickCount() + 5000;
    pState->m_dw04 = 0;
    pState->m_dw08 = 0;
    ((CGObjPC*)pObj)->SetAsyncQueryPending(1);
    ((CGObjPC*)pObj)->vf426();
}

// sub_646A20
void CFlagWorldManager::OpenEntry()
{
    if (m_bEntryOpen != 1)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(0x74B0);
        BYTE byKind = 8;
        pMsg->WriteBytes(&byKind, 1);
        CMainProcess::SendToShardManager(pMsg);
        m_bEntryOpen = 1;
    }
}

// sub_648030 (TJ_PenaltyKeeper.obj by the address)
void CFlagWorldManager::OnResurrect(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    GOBJ_POSITION pos;
    MatchMap::iterator it = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (it == m_mapMatch.end() || !it->second)
        return;
    it->second->OnMemberResurrect(pObj);
}

// sub_648080 (player in eax, manager in ecx; CGameWorld_Flag::OnPCLeave): the match lookup is the
// folded find of CPartyManager::FindParty (NULL without a match).
void CFlagWorldManager::OnPlayerLeave(CGObj* pObj)
{
    if (!pObj || !pObj->IsPC())
        return;
    OnPlayerDead(pObj);
    ReleaseFlag(pObj);
    GOBJ_POSITION pos;
    MatchMap::iterator it = m_mapMatch.find(*(DWORD*)pObj->GetWorldID(&pos));
    if (it == m_mapMatch.end() || !it->second)
        return;
    it->second->RemovePlayer(pObj);
}

// sub_646860. The team object getter / setter are CFlagWorldMatch::GetTeamObject /
// SetTeamObject (sub_644580 / sub_644590); the spot is a local FlagWorldTeamSpot used as the
// place (the same 0x18 byte layout as GOBJ_PLACE).
void CFlagWorldManager::ResetFlagPoles(const DWORD* pdwWorldLayer, int nTeam, int nKind)
{
    MatchMap::iterator it = m_mapMatch.find(*pdwWorldLayer);
    CFlagWorldMatch* pMatch = it != m_mapMatch.end() ? it->second : NULL;
    if (!pMatch)
    {
        BSAssertFail();
        return;
    }
    for (int i = 0; i < 3; ++i)
    {
        int nPoleKind = (i == nTeam && nKind == 1) ? 0 : 1;
        if (pMatch->GetTeamObject(i))
        {
            pMatch->GetTeamObject(i)->SetLifeState(3, 0xFF, 0.0f);
            pMatch->SetTeamObject(i, NULL);
            pMatch->m_aState[i].m_dw00 = 1;
        }
        if (pMatch->GetTeamObject(i))
            continue;
        FlagWorldTeamSpot spot;
        GOBJ_PLACE* pPlace = reinterpret_cast<GOBJ_PLACE*>(spot.SetForTeam(i));
        CGObj* pPole = SpawnMonsterAt(GetFlagPoleCodeName(i, nPoleKind), pPlace,
                                      (const WORD*)pdwWorldLayer, 0.0f);
        if (!pPole)
            BSAssertFail();
        pMatch = pMatch->SetTeamObject(i, pPole);
        pMatch->m_aState[i].m_dw00 = nPoleKind;
    }
}

// sub_646850
int CFlagWorldManager::SpawnInitialFlagPoles(const DWORD* pdwWorldLayer)
{
    ResetFlagPoles(pdwWorldLayer, 0, 1);
    return 1;
}

// sub_647CA0. The lengths are taken second string first.
int CFlagWorldManager::GetWinningTeam(const DWORD* pdwWorldLayer)
{
    MatchMap::iterator it = m_mapMatch.find(*pdwWorldLayer);
    CFlagWorldMatch* pMatch = it != m_mapMatch.end() ? it->second : NULL;
    if (!pMatch)
    {
        BSAssertFail();
        return -1;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!pMatch->GetTeamObject(i))
            continue;
        CGObj* pPole = pMatch->GetTeamObject(i);
        const char* pszFlap = GetFlagPoleCodeName(i, 0);
        const char* pszCodeName = pPole->GetCodeName();
        int nFlap = lstrlenA(pszFlap);
        int nCodeName = lstrlenA(pszCodeName);
        if (CompareStringA(0x400, 0x10001, pszCodeName, nCodeName, pszFlap, nFlap) ==
            CSTR_EQUAL)
            return i;
    }
    return -1;
}

// sub_646BE0. The game world manager is asserted before the broadcast; the item add result is
// not checked.
void CFlagWorldManager::AwardWinners()
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x34B1);
    BYTE byKind = 9;
    pMsg->WriteBytes(&byKind, 1);
    GetSingleton_CGameWorldMgr()->Broadcast(pMsg);
    m_bEntryOpen = 0;
    for (MatchMap::iterator it = m_mapMatch.begin(); it != m_mapMatch.end(); ++it)
    {
        CFlagWorldMatch* pMatch = it->second;
        if (!pMatch)
            continue;
        DWORD dwWorldLayer = pMatch->GetWorldLayer();
        int nWinner = GetWinningTeam(&dwWorldLayer);
        BYTE byWinnerTeam;
        if (nWinner == 1)
            byWinnerTeam = 0;
        else if (nWinner == 2)
            byWinnerTeam = 1;
        else
            byWinnerTeam = 0xFF;
        for (CFlagWorldMatch::TeamByJIDMap::iterator itTeam = pMatch->m_mapTeam.begin();
             itTeam != pMatch->m_mapTeam.end(); ++itTeam)
        {
            CGObjPC* pPC = CGame::FindPCByJID(itTeam->first);
            if (!pPC)
                continue;
            GOBJ_POSITION pos;
            if (pMatch->GetWorldLayer() != *(DWORD*)pPC->GetWorldID(&pos))
                continue;
            BYTE byFF = 0xFF;
            if (byWinnerTeam == pMatch->GetTeamOfJID(pPC->GetJID()))
            {
                DWORD dwResult = 0;
                pPC->AddItem_EXT(0, "ITEM_ETC_E080723_ICETROPHY", 1, &dwResult, 1, 0, 0, 0, 0, 1,
                                 0, 0);
                DWORD dwTime = (DWORD)m_dt60.GetTime();
                CLogBuilder* pLog = GetSingleton_CLogBuilder();
                DWORD dwLevel = (DWORD)pPC->GetLevel() << 8;
                pLog->LogChar(NULL, pPC, 0xEA, dwTime, dwLevel | 4);
                CMsg* pNotice = pPC->AllocMsgForPeer(0x34B1);
                BYTE byNotice = 0x11;
                pNotice->WriteBytes(&byFF, 1);
                pNotice->WriteBytes(&byNotice, 1);
                pPC->SendMsgToPeer(pNotice);
            }
            else
            {
                CMsg* pNotice = pPC->AllocMsgForPeer(0x34B1);
                pNotice->WriteBytes(&byFF, 1);
                BYTE byNotice = (nWinner == 1 || nWinner == 2) ? 0x16 : 0x17;
                pNotice->WriteBytes(&byNotice, 1);
                pPC->SendMsgToPeer(pNotice);
                pPC->LeaveWorldReq();
            }
        }
    }
}
