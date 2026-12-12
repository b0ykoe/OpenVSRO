#include "SR_GameServer/GameTriggerCommon.h"
#include "SR_GameServer/GameTriggerAction.h"

#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/EventArg.h"            // CGameWorldMgr::CreateTeleport
#include "SR_GameServer/Game.h"                // GAME_GATE
#include "SR_GameServer/GObjStruct.h"          // CGObjEventZone::SetZoneState
#include "SR_GameServer/GObjNPCNPC.h"          // CReferenceData::FindEventZoneByName
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameReferenceData
#include "SR_GameServer/AIHive.h"              // AI::CAIHive, AI::AI_HIVE_SLOT
#include "SR_GameServer/AINest.h"              // AI::CNest
#include "SR_GameServer/GameAI.h"              // CGameAI::FindNestInWorld / FindHive
#include "SR_GameServer/GameExtern.h"          // GetSingleton_CGameAI
#include "SR_GameServer/GameWorld.h"           // CGameWorld::GetLayer
#include "SR_GameServer/EventHandlers.h"       // g_nRandLow / g_nRandHigh


namespace
{

// The string test of the triggers: CompareStringA(LOCALE_USER_DEFAULT, 0, ...) == CSTR_EQUAL
// with both lengths from lstrlenA (the second one is measured first).
BOOL TriggerString_Equals(const char* pszA, const char* pszB)
{
    int nLenB = lstrlenA(pszB);
    int nLenA = lstrlenA(pszA);
    return CompareStringA(LOCALE_USER_DEFAULT, 0, pszA, nLenA, pszB, nLenB) == CSTR_EQUAL;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The actions

// CGameTriggerAction::ctor
CGameTriggerAction::CGameTriggerAction()
{
    CGameTriggerAction::Clear();
}

// CGameTriggerAction::dtor
CGameTriggerAction::~CGameTriggerAction()
{
    CGameTriggerAction::Clear();
}

// CGameTriggerAction::vf01: the parameters are deleted, then the map nodes freed (_Erase).
void CGameTriggerAction::Clear()
{
    CGameTriggerCommon::Clear();
    m_dwDelay = 0;
    m_strParamGroup.clear();
    m_pTrigger = NULL;
    for (GameTriggerParamMap::iterator it = m_mapParam.begin(); it != m_mapParam.end(); ++it)
        delete it->second;
    m_mapParam.clear();
}

// CGameTriggerAction::vf01_wrap (0x683170): slot 1 of CREATEOBJECT_STRUCT and SWITCH_TELEPORT.
void CGameTriggerAction_CREATEOBJECT_STRUCT::Clear()
{
    CGameTriggerAction::Clear();
}

void CGameTriggerAction_SWITCH_TELEPORT::Clear()
{
    CGameTriggerAction::Clear();
}

// sub_683110
CGameTriggerAction_CREATEOBJECT_STRUCT::~CGameTriggerAction_CREATEOBJECT_STRUCT()
{
    CGameTriggerAction::Clear();
}

// sub_6842D0
CGameTriggerAction_SWITCH_TELEPORT::~CGameTriggerAction_SWITCH_TELEPORT()
{
    CGameTriggerAction::Clear();
}

// CGameTriggerAction_MONSTER_LOAD_MONSTER::ctor
CGameTriggerAction_MONSTER_LOAD_MONSTER::CGameTriggerAction_MONSTER_LOAD_MONSTER()
{
    CGameTriggerAction_MONSTER_LOAD_MONSTER::Clear();
}

// CGameTriggerAction_MONSTER_LOAD_MONSTER::dtor
CGameTriggerAction_MONSTER_LOAD_MONSTER::~CGameTriggerAction_MONSTER_LOAD_MONSTER()
{
    CGameTriggerAction_MONSTER_LOAD_MONSTER::Clear();
}

// CGameTriggerAction_MONSTER_LOAD_MONSTER::vf01
void CGameTriggerAction_MONSTER_LOAD_MONSTER::Clear()
{
    CGameTriggerAction::Clear();
    m_byFlags = 0;
    m_strMonster.clear();
    m_dwChance = 0;
    m_strTarget.clear();
    m_nCount = 0;
}

// CGameTriggerAction_MONSTER_LOAD_MONSTER::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_MONSTER_LOAD_MONSTER]" and
// an assert when it was not in use.
void CGameTriggerAction_MONSTER_LOAD_MONSTER::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_MONSTER_LOAD_MONSTER");
}

// CGameTriggerAction_VARIABLE_SUBTRACTION::ctor
CGameTriggerAction_VARIABLE_SUBTRACTION::CGameTriggerAction_VARIABLE_SUBTRACTION()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_SUBTRACTION::dtor
CGameTriggerAction_VARIABLE_SUBTRACTION::~CGameTriggerAction_VARIABLE_SUBTRACTION()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// sub_6853F0 (slot 1 of VARIABLE_VALUE / ADDITION / SUBTRACTION)
void CGameTriggerAction_VARIABLE_SUBTRACTION::Clear()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_SUBTRACTION::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_VARIABLE_SUBTRACTION]"
// and an assert when it was not in use (the pool's Free asserts a NULL object).
void CGameTriggerAction_VARIABLE_SUBTRACTION::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_VARIABLE_SUBTRACTION");
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerParam

// sub_6826E0
int CGameTriggerParam::GetFloat(float* pfOut) const
{
    if (!TriggerString_Equals(m_strType.c_str(), "FLOAT32"))
        return 0;
    *pfOut = (float)atof(m_strValue.c_str());
    return 1;
}

// sub_682670 (chunk 111)
int CGameTriggerParam::GetInt(int* pnOut) const
{
    if (!TriggerString_Equals(m_strType.c_str(), "INT32"))
        return 0;
    *pnOut = atol(m_strValue.c_str());
    return 1;
}

// sub_682750
int CGameTriggerParam::GetString(std::string* pstrOut) const

{
    if (!TriggerString_Equals(m_strType.c_str(), "STRING"))
        return 0;
    pstrOut->assign(m_strValue, 0, std::string::npos);
    return 1;
}

// sub_6825B0
CGameTriggerParam::CGameTriggerParam(const RefTriggerActionParam& src)
{
    m_strName.assign(src.ValueCodeName128, 0, std::string::npos);
    m_strValue.assign(src.Value, 0, std::string::npos);
    m_strType.assign(src.Type, 0, std::string::npos);
}

// ---------------------------------------------------------------------------------------------
// Chunk 44: the trigger build of a layer

namespace
{

// The game server's reference data (0xD6AA14, asserted).
inline CReferenceData* TriggerRefData()
{
    return GetSingleton_CGameReferenceData();
}

}  // namespace

// sub_681F30
RefTriggerEvent* CReferenceData::FindTriggerEvent(int nID)
{
    RefTriggerEventMap::iterator it = m_mapTriggerEvent.find(nID);
    if (it == m_mapTriggerEvent.end())
        return NULL;
    return it->second;
}

// sub_681CA0
RefTriggerCondition* CReferenceData::FindTriggerCondition(int nID)
{
    RefTriggerConditionMap::iterator it = m_mapTriggerCondition.find(nID);
    if (it == m_mapTriggerCondition.end())
        return NULL;
    return it->second;
}

// sub_681A10
RefTriggerAction* CReferenceData::FindTriggerAction(int nID)
{
    RefTriggerActionMap::iterator it = m_mapTriggerAction.find(nID);
    if (it == m_mapTriggerAction.end())
        return NULL;
    return it->second;
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerVariable

// sub_67DEB0
int CGameTriggerVariable::Init(const RefTriggerVariable* pRef)
{
    if (!pRef)
        return 0;
    m_nBindTriggerID = pRef->BindTriggerID;
    m_strCodeName.assign(pRef->CodeName128, 0, std::string::npos);
    m_strType.assign(pRef->Type, 0, std::string::npos);
    m_nValue = pRef->Value;
    m_strComment.assign(pRef->Comment129, 0, std::string::npos);
    return 1;
}

// sub_67DF20
void CGameTriggerVariable::ReleaseAll(GameTriggerVariableMap* pMap)
{
    for (GameTriggerVariableMap::iterator it = pMap->begin(); it != pMap->end(); ++it)
    {
        if (it->second)
            it->second->Release();
    }
    pMap->clear();
}

// NoOp_12 (0x67DF00)
int CGameTriggerVariable::ClearMap(GameTriggerVariableMap* pMap)
{
    if (pMap->size() > 0)
        ReleaseAll(pMap);
    return 1;
}

// sub_67DFB0's inner loop.
void CGameTriggerVariable::LoadOfTrigger(int nTriggerID, GameTriggerVariableMap* pMap,
                                         LPCSTR pszScope)
{
    CReferenceData::RefTriggerVariableMap& mmap = TriggerRefData()->m_mmapTriggerVariable;
    std::pair<CReferenceData::RefTriggerVariableMap::iterator,
              CReferenceData::RefTriggerVariableMap::iterator> range =
        mmap.equal_range(nTriggerID);
    for (CReferenceData::RefTriggerVariableMap::iterator it = range.first; it != range.second;
         ++it)
    {
        RefTriggerVariable* pRow = it->second;
        if (!TriggerString_Equals(pRow->Type.c_str(), pszScope))
            continue;
        CGameTriggerVariable* pVariable = PoolObject_Alloc<CGameTriggerVariable>();
        // A variable whose Init fails goes back to its pool (the binary keeps it taken).
        if (pVariable->Init(pRow) != 1)
        {
            pVariable->Release();
            continue;
        }
        // A second variable of the same CodeName128 is not inserted and goes back to its pool.
        if (!pMap->insert(GameTriggerVariableMap::value_type(pRow->CodeName128, pVariable)).second)
            pVariable->Release();
    }
}

// sub_67DFB0: the scope names are compared before the reference data is asserted.
int CGameTriggerVariable::LoadVariables(DWORD dwOwnerID, GameTriggerVariableMap* pMap,
                                        LPCSTR pszScope)
{
    if (TriggerString_Equals("Gameworld", pszScope) || TriggerString_Equals("Layer", pszScope))
    {
        CReferenceData* pRef = TriggerRefData();
        typedef CReferenceData::RefTriggerBindMap BindMap;
        std::pair<BindMap::iterator, BindMap::iterator> categories =
            pRef->m_mmapGameWorldBindTriggerCategory.equal_range((int)dwOwnerID);
        for (BindMap::iterator itCat = categories.first; itCat != categories.second; ++itCat)
        {
            RefTriggerBind* pCategory = itCat->second;
            std::pair<BindMap::iterator, BindMap::iterator> triggers =
                TriggerRefData()->m_mmapTriggerCategoryBindTrigger.equal_range(pCategory->ID2);
            for (BindMap::iterator itTrig = triggers.first; itTrig != triggers.second; ++itTrig)
                LoadOfTrigger(itTrig->second->ID2, pMap, pszScope);
        }
        return 1;
    }
    if (TriggerString_Equals("Trigger", pszScope))
    {
        LoadOfTrigger((int)dwOwnerID, pMap, pszScope);
        return 1;
    }
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CGameTrigger

// sub_67DC60 (chunk 96). The results of Reset and Init are not tested.
CGameTrigger::CGameTrigger(const RefTrigger* pRef, DWORD dwWorldLayer)
    : m_dwWorldLayer(MAKELONG(1, 1))
{
    CGameTriggerVariable::ClearMap(&m_mapVariable);
    Reset();
    Init(pRef, dwWorldLayer);
}

// CGameTrigger::dtor (chunk 111). The variable map's own destructor (sub_5EB210) runs
// ReleaseAll once more after the code name; the map is empty by then.
CGameTrigger::~CGameTrigger()
{
    Clear();
    CGameTriggerVariable::ReleaseAll(&m_mapVariable);
}

// sub_67E670 (chunk 111)
void CGameTrigger::Clear()
{
    m_pEventMap = NULL;
    m_Events.ReleaseEvents();
    m_Conditions.ReleaseConditions();
    m_Actions.ReleaseActions();
    CGameTriggerVariable::ReleaseAll(&m_mapVariable);
    m_nRefTriggerID = 0;
    m_dwIsActive = 1;
    m_dwIsRepeat = 0;
}

// sub_67EB20 (chunk 111; checked iterators in the binary)
void CGameTrigger::ReleaseTriggers(std::map<DWORD, CGameTrigger*>* pMap)
{
    // The binary only clears the triggers (operator new 0x198 in LoadTriggers) and leaks them;
    // the destructor runs the same Clear.
    for (std::map<DWORD, CGameTrigger*>::iterator it = pMap->begin(); it != pMap->end(); ++it)
        delete it->second;
    pMap->clear();
}

// NoOp_13 (chunk 111)
int CGameTrigger::ClearTriggerMap(std::map<DWORD, CGameTrigger*>* pMap)
{
    if (pMap->size() > 0)
        ReleaseTriggers(pMap);
    return 1;
}

// sub_67E600 (chunk 96)
int CGameTrigger::Reset()

{
    m_pEventMap = NULL;
    int nResult;
    if (m_Events.ResetEvents() != 1 || m_Conditions.ClearConditions() != 1
        || m_Actions.ClearActions() != 1
        || (nResult = CGameTriggerVariable::ClearMap(&m_mapVariable)) != 1)
    {
        BSAssertFail();
        return 0;
    }
    m_nRefTriggerID = 0;
    m_dwIsActive = 1;
    m_dwIsRepeat = 0;
    return nResult;
}

// sub_67EBD0 (chunk 96). The bind maps are the multimaps of the reference data (equal_range),
// the trigger rows a checked find.
int CGameTrigger::LoadTriggers(std::map<DWORD, CGameTrigger*>* pMap, DWORD dwWorldLayer,
                               GameTriggerEventMap* pEventMap)
{
    if (!pEventMap)
    {
        BSAssertFail();
        return 0;
    }
    typedef CReferenceData::RefTriggerBindMap BindMap;
    std::pair<BindMap::iterator, BindMap::iterator> categories =
        TriggerRefData()->m_mmapGameWorldBindTriggerCategory.equal_range((int)(WORD)dwWorldLayer);
    for (BindMap::iterator itCat = categories.first; itCat != categories.second; ++itCat)
    {
        RefTriggerBind* pCategory = itCat->second;
        std::pair<BindMap::iterator, BindMap::iterator> triggers =
            TriggerRefData()->m_mmapTriggerCategoryBindTrigger.equal_range(pCategory->ID2);
        for (BindMap::iterator itTrig = triggers.first; itTrig != triggers.second; ++itTrig)
        {
            CReferenceData::RefTriggerMap& mapTrigger = TriggerRefData()->m_mapTrigger;
            CReferenceData::RefTriggerMap::iterator itRef = mapTrigger.find(itTrig->second->ID2);
            if (itRef == mapTrigger.end() || !itRef->second)
            {
                BSAssertFail();
                return 0;
            }
            CGameTrigger* pTrigger = new CGameTrigger(itRef->second, dwWorldLayer);
            if (!pTrigger)
                return 0;
            if (pTrigger->Load(pEventMap) != 1)
            {
                delete pTrigger;
                return 0;
            }
            // BUG(GS-3110): a trigger whose ID is in the map already is not inserted and never
            // deleted (bound through two categories of the world).
            pMap->insert(std::map<DWORD, CGameTrigger*>::value_type(
                (DWORD)pTrigger->m_nRefTriggerID, pTrigger));
        }
    }
    return 1;
}

// sub_67EAA0
int CGameTrigger::Init(const RefTrigger* pRef, DWORD_PTR dwWorldLayer)
{
    if (!pRef)
    {
        BSAssertFail();
        return 0;
    }
    m_nRefTriggerID = pRef->ID;
    m_dwIsActive = pRef->IsActive;
    m_dwIsRepeat = pRef->IsRepeat;
    m_dwWorldLayer = (DWORD)dwWorldLayer;
    m_strCodeName.assign(pRef->CodeName128, 0, std::string::npos);
    return 1;
}

// sub_67E4C0 (the checked iterator's throws cannot happen).
CGameTriggerVariable* CGameTriggerVariable::Find(GameTriggerVariableMap* pMap,
                                                 const std::string& strName)
{
    GameTriggerVariableMap::iterator it = pMap->find(strName);
    if (it == pMap->end())
        return NULL;
    return it->second;
}

// sub_67EAF0
CGameTriggerVariable* CGameTrigger::FindVariable(const std::string& strName)
{
    return CGameTriggerVariable::Find(&m_mapVariable, strName);
}

// sub_67EA60
BOOL CGameTrigger::TestConditions(CGameEventArg* pArg, const DWORD* pdwType)
{
    return m_Conditions.Test(pdwType, pArg) == 2;
}

// sub_67EA80
INT_PTR CGameTrigger::RunActions(CGameEventArg* pArg, const DWORD* pdwType)
{
    return m_Actions.Execute(pdwType, pArg);
}

// sub_67EA20
void CGameTrigger::OnEvent(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (m_dwIsActive && TestConditions(pArg, pdwType))
    {
        RunActions(pArg, pdwType);
        if (!m_dwIsRepeat)
            m_dwIsActive = 0;
    }
}

// sub_67E510
int CGameTrigger::ClearEventMap(GameTriggerEventMap* pMap)
{
    if (pMap->size())
        pMap->clear();
    return 1;
}

// sub_67E570
void CGameTrigger::FireEvents(GameTriggerEventMap* pMap, const DWORD* pdwType,
                              CGameEventArg* pArg)
{
    std::pair<GameTriggerEventMap::iterator, GameTriggerEventMap::iterator> range =
        pMap->equal_range(*pdwType);
    for (GameTriggerEventMap::iterator it = range.first; it != range.second; ++it)
    {
        CGameTriggerEvent* pEvent = it->second;
        if (pEvent)
        {
            pArg->m_dwPos = 0;
            pEvent->OnEvent(pdwType, pArg);
        }
        else
        {
            BSAssertFail();
        }
    }
}

// sub_67E740
int CGameTrigger::LoadEvents(GameTriggerEventMap* pEventMap)
{
    if (!pEventMap)
    {
        BSAssertFail();
        return 0;
    }
    typedef CReferenceData::RefTriggerBindMap BindMap;
    std::pair<BindMap::iterator, BindMap::iterator> range =
        TriggerRefData()->m_mmapTriggerBindEvent.equal_range(m_nRefTriggerID);
    for (BindMap::iterator it = range.first; it != range.second; ++it)
    {
        RefTriggerBind* pBind = it->second;
        if (!pBind)
            return 0;
        RefTriggerEvent* pRow = TriggerRefData()->FindTriggerEvent(pBind->ID2);
        CGameTriggerEvent* pEvent = CGameTriggerEvent::Create(pRow, this);
        if (!pEvent)
            return 0;
        // BUG(GS-2071): the events stay in the layer's event map when a later step of Load
        // fails and sub_67EBD0 deletes the trigger.
        if (m_Events.AddEvent(pEvent) != 1 || CGameTriggerEvent::Register(pEvent, pEventMap) != 1)
        {
            BSAssertFail();
            return 0;
        }
    }
    m_pEventMap = pEventMap;
    return 1;
}

// sub_67E860
int CGameTrigger::LoadConditions()
{
    typedef CReferenceData::RefTriggerBindMap BindMap;
    std::pair<BindMap::iterator, BindMap::iterator> range =
        TriggerRefData()->m_mmapTriggerBindCondition.equal_range(m_nRefTriggerID);
    for (BindMap::iterator it = range.first; it != range.second; ++it)
    {
        RefTriggerBind* pBind = it->second;
        if (!pBind)
            return 0;
        RefTriggerCondition* pRow = TriggerRefData()->FindTriggerCondition(pBind->ID2);
        CGameTriggerCondition* pCondition = CGameTriggerCondition::Create(pRow, this);
        if (!pCondition || m_Conditions.AddCondition(pCondition) != 1)
            return 0;
    }
    return 1;
}

// sub_67E940
int CGameTrigger::LoadActions()
{
    typedef CReferenceData::RefTriggerBindMap BindMap;
    std::pair<BindMap::iterator, BindMap::iterator> range =
        TriggerRefData()->m_mmapTriggerBindAction.equal_range(m_nRefTriggerID);
    for (BindMap::iterator it = range.first; it != range.second; ++it)
    {
        RefTriggerBind* pBind = it->second;
        if (!pBind)
            return 0;
        RefTriggerAction* pRow = TriggerRefData()->FindTriggerAction(pBind->ID2);
        CGameTriggerAction* pAction = CGameTriggerAction::Create(pRow, this);
        if (!pAction || m_Actions.AddAction(pAction) != 1)
            return 0;
    }
    return 1;
}

// sub_67E6D0
int CGameTrigger::Load(GameTriggerEventMap* pEventMap)
{
    int nResult;
    if (!m_nRefTriggerID || LoadEvents(pEventMap) != 1 || LoadConditions() != 1 ||
        LoadActions() != 1 ||
        (nResult = CGameTriggerVariable::LoadVariables((DWORD)m_nRefTriggerID, &m_mapVariable,
                                                       "Trigger")) != 1)
    {
        BSAssertFail();
        return 0;
    }
    return nResult;
}

// ---------------------------------------------------------------------------------------------
// The actions

// sub_685410 .. sub_685780 (CGameTriggerAction_*::Create; sub_687260 is the pool's Alloc of
// MESSAGE_NOTIFY_WINDOW reached through a one-byte entry).
#define GAME_TRIGGER_DEFINE_CREATE(Class)                                                   \
    Class* Class::Create()                                                                  \
    {                                                                                       \
        return PoolObject_Alloc<Class>();                                                   \
    }

GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_MONSTER_LOAD_MONSTER)     // sub_685410
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_MONSTER_ACTIVE_NEST)      // sub_685460
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_CREATEOBJECT_STRUCT)      // sub_6854B0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_CREATEOBJECT_TELEPORT)    // sub_685500

// CGameTriggerAction_MONSTER_ACTIVE_NEST::ctor
CGameTriggerAction_MONSTER_ACTIVE_NEST::CGameTriggerAction_MONSTER_ACTIVE_NEST()
{
    CGameTriggerAction::Clear();
    m_dwNestID = 0;
}

// sub_682E50
CGameTriggerAction_MONSTER_ACTIVE_NEST::~CGameTriggerAction_MONSTER_ACTIVE_NEST()
{
    CGameTriggerAction::Clear();
    m_dwNestID = 0;
}

// CGameTriggerAction_MONSTER_ACTIVE_NEST::vf01
void CGameTriggerAction_MONSTER_ACTIVE_NEST::Clear()
{
    CGameTriggerAction::Clear();
    m_dwNestID = 0;
}

// CGameTriggerAction_MONSTER_ACTIVE_NEST::vf03: eax is the last lookup's result (the callers
// ignore it); 0 here.
INT_PTR CGameTriggerAction_MONSTER_ACTIVE_NEST::Execute(const DWORD* /*pdwType*/,
                                                    CGameEventArg* pArg)
{
    WORD awWorldLayer[2] = { 1, 1 };
    pArg->Read(awWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    WORD wWorldID = awWorldLayer[0];
    AI::CNest* pNest = GetSingleton_CGameAI()->FindNestInWorld(wWorldID, m_dwNestID);
    if (!pNest || !pNest->m_pRef)
        return 0;
    AI::CAIHive* pHive = GetSingleton_CGameAI()->FindHive(wWorldID, pNest->m_pRef->HiveID);
    if (!pHive)
        return 0;
    CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
    if (!pWorld)
        return 0;
    CGameWorldLayer* pLayer = pWorld->GetLayer(awWorldLayer[1]);
    if (!pLayer)
        return 0;
    AI::AI_HIVE_SLOT& slot = pLayer->m_vecHiveSlot.at(pHive->m_dwIndex);
    slot.vecNest.at(pNest->m_dwIndex).bNoRespawnType = 1;
    return 0;
}

// CGameTriggerAction_MONSTER_ACTIVE_NEST::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_MONSTER_ACTIVE_NEST]" and
// an assert when it was not in use.
void CGameTriggerAction_MONSTER_ACTIVE_NEST::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_MONSTER_ACTIVE_NEST");
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_CREATEOBJECT_TELEPORT]"
// and an assert when it was not in use.
void CGameTriggerAction_CREATEOBJECT_TELEPORT::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_CREATEOBJECT_TELEPORT");
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::ctor
CGameTriggerAction_CREATEOBJECT_TELEPORT::CGameTriggerAction_CREATEOBJECT_TELEPORT()
{
    CGameTriggerAction_CREATEOBJECT_TELEPORT::Clear();
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::dtor
CGameTriggerAction_CREATEOBJECT_TELEPORT::~CGameTriggerAction_CREATEOBJECT_TELEPORT()
{
    CGameTriggerAction_CREATEOBJECT_TELEPORT::Clear();
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::vf01
void CGameTriggerAction_CREATEOBJECT_TELEPORT::Clear()
{
    CGameTriggerAction::Clear();
    m_strCodeName.clear();
    m_fX = 0.0f;
    m_fY = 0.0f;
    m_wRegionID = 0;
    m_fZ = 0.0f;
    m_wDestRegionID = 0;
    m_fDestX = 0.0f;
    m_fDestY = 0.0f;
    m_fDestZ = 0.0f;
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::vf03: the world / layer and one more DWORD (not
// used) come from the argument; the gate is at the place +0x90 of that world / layer, its one
// point (kind 2) is the place +0xA0 there, anybody may use it (condition kind 1, empty set). A
// failed teleport asserts.
INT_PTR CGameTriggerAction_CREATEOBJECT_TELEPORT::Execute(const DWORD* /*pdwType*/,
                                                      CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    GAME_GATE gate;
    GAME_POINT dest;
    dest.dw04 = 0;
    gate.point.x = m_fX;
    gate.point.y = m_fY;
    gate.point.z = m_fZ;
    gate.point.dw00 = dwWorldLayer;
    dest.dw08 = dwWorldLayer;
    dest.x = m_fDestX;
    gate.point.wRegionID = m_wRegionID;
    dest.y = m_fDestY;
    dest.z = m_fDestZ;
    gate.info.x.nKind = GOBJ_SPAWN_NOT_IN_SET;
    dest.dw00 = 2;
    dest.wRegionID = m_wDestRegionID;
    dest.w0E = 0;           // the original leaves the stack's WORD here
    gate.info.vecPoint.push_back(dest);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    if (!g_pGameWorldMgr->CreateTeleport(m_strCodeName.c_str(), &gate))
        BSAssertFail();
    return 0;               // the binary returns void (eax a leftover)
}
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_SWITCH_EVENTZONE)         // sub_685550
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_SWITCH_TRIGGER)           // sub_6855A0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_SWITCH_TELEPORT)          // sub_6855F0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_MESSAGE_NOTIFY_WINDOW)    // sub_685640
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_MESSAGE_SYSTEM_WINDOW)    // sub_685690
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_VARIABLE_VALUE)           // sub_6856E0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_VARIABLE_ADDITION)        // sub_685730
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerAction_VARIABLE_SUBTRACTION)     // sub_685780

// ---------------------------------------------------------------------------------------------
// Chunk 87: the composites, the CREATEOBJECT_STRUCT / SWITCH_TELEPORT pool slots and the
// trigger variable's reset

// CGameTriggerConditionComposite::ctor
CGameTriggerConditionComposite::CGameTriggerConditionComposite()
{
    ClearConditions();
}

// CGameTriggerConditionComposite::dtor
CGameTriggerConditionComposite::~CGameTriggerConditionComposite()
{
    ReleaseConditions();
}

// CGameTriggerActionComposite::ctor
CGameTriggerActionComposite::CGameTriggerActionComposite()
{
    ClearActions();
}

// CGameTriggerActionComposite::dtor
CGameTriggerActionComposite::~CGameTriggerActionComposite()
{
    ReleaseActions();
}

// sub_685960. The vector is walked by index without the checked access.
void CGameTriggerActionComposite::ReleaseActions()
{
    for (unsigned int i = 0; i < m_vecAction.size(); ++i)
        m_vecAction[i]->Release();
    m_vecAction.clear();
}

// sub_685940
int CGameTriggerActionComposite::ClearActions()
{
    if (!m_vecAction.empty())
        ReleaseActions();
    return 1;
}

// CGameTriggerActionComposite::vf03 (the checked access STL_vector_Xran_194)
INT_PTR CGameTriggerActionComposite::Execute(const DWORD* pdwType, CGameEventArg* pArg)
{
    INT_PTR nResult = 0;
    unsigned int i;
    for (i = 0; i < m_vecAction.size(); ++i)
    {
        pArg->m_dwPos = 0;
        nResult = m_vecAction.at(i)->Execute(pdwType, pArg);
    }
    if (i)
        nResult = (int)m_vecAction.size();
    return nResult;
}

// CGameTriggerActionComposite::vf04
void CGameTriggerActionComposite::Release()
{
    ReleaseActions();
}

// CGameTriggerAction_CREATEOBJECT_STRUCT::ctor
CGameTriggerAction_CREATEOBJECT_STRUCT::CGameTriggerAction_CREATEOBJECT_STRUCT()
{
    CGameTriggerAction::Clear();
}

// CGameTriggerAction_CREATEOBJECT_STRUCT::vf04: the in-use byte goes, slot 1, the pool.
void CGameTriggerAction_CREATEOBJECT_STRUCT::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_CREATEOBJECT_STRUCT");
}

// CGameTriggerAction_SWITCH_TELEPORT::ctor
CGameTriggerAction_SWITCH_TELEPORT::CGameTriggerAction_SWITCH_TELEPORT()
{
    CGameTriggerAction::Clear();
}

// CGameTriggerAction_SWITCH_TELEPORT::vf04 (the pool's Free sub_68AE20, partly a shared tail
// 0x68705F)
void CGameTriggerAction_SWITCH_TELEPORT::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_SWITCH_TELEPORT");
}

// sub_67DC30
void CGameTriggerVariable::Reset()
{
    m_nBindTriggerID = 0;
    m_strCodeName.clear();
    m_strType.clear();
    m_nValue = 0;
    m_strComment.clear();
}

// CGameTriggerVariable::dtor
CGameTriggerVariable::~CGameTriggerVariable()
{
    Reset();
}

// sub_67DAF0 (chunk 111)
CGameTriggerVariable::CGameTriggerVariable()
{
    Reset();
}

// The pool of the variables (0xD16210 built by sub_67F3F0, named by sub_67FD30; chunk 111).
CChunkAllocatorST<CGameTriggerVariable> CGameTriggerVariable::s_Pool(NULL, 0, 500,
                                                                      "CGameTriggerVariable");


// CGameTriggerVariable::vf01
void CGameTriggerVariable::Release()
{
    PoolObject_Release(this, "CGameTriggerVariable");
}

// sub_685A30
int CGameTriggerActionComposite::AddAction(CGameTriggerAction* pAction)
{
    if (!pAction)
        return 0;
    m_vecAction.push_back(pAction);
    return 1;
}

// CGameTriggerAction::vf05: the trigger is set only after LoadParams succeeded.
int CGameTriggerAction::Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger)
{
    if (!pRef || !pTrigger)
        return 0;
    const RefTriggerCommon* pCommon = GetSingleton_CGameReferenceData()->FindTriggerCommon(pRef->RefTriggerCommonID);
    if (!SetFromRef(pCommon))
        return 0;
    m_dwDelay = pRef->Delay;
    m_strParamGroup.assign(pRef->ParamGroupCodeName128, 0, std::string::npos);
    if (!LoadParams(pRef->ParamGroupCodeName128))
        return 0;
    m_pTrigger = pTrigger;
    return 1;
}

// sub_685AE0: the range of the group in the multimap +0xC30 of the reference data (the end
// first: upper_bound, then lower_bound). A duplicate ValueCodeName128 keeps the first entry
// (the copy of the second is deleted).
BOOL CGameTriggerAction::LoadParams(const std::string& strGroup)
{
    CReferenceData::RefTriggerActionParamMap& mmapParam = GetSingleton_CGameReferenceData()->m_mmapTriggerActionParam;
    CReferenceData::RefTriggerActionParamMap::iterator itEnd = mmapParam.upper_bound(strGroup);
    for (CReferenceData::RefTriggerActionParamMap::iterator it = mmapParam.lower_bound(strGroup);
         it != itEnd; ++it)
    {
        const RefTriggerActionParam* pRow = it->second;
        CGameTriggerParam* pParam = pRow ? new CGameTriggerParam(*pRow) : NULL;
        if (!pParam)
        {
            for (GameTriggerParamMap::iterator itParam = m_mapParam.begin();
                 itParam != m_mapParam.end(); ++itParam)
                delete itParam->second;
            m_mapParam.clear();
            BSAssertFail();
            return FALSE;
        }
        if (!m_mapParam.insert(GameTriggerParamMap::value_type(pParam->m_strName, pParam)).second)
            delete pParam;
    }
    return TRUE;
}

// sub_6857D0: the switch over TID2 / TID3 of the common row (asm; the low bytes of the
// shorts). The common row is not checked for NULL.
CGameTriggerAction* CGameTriggerAction::Create(const RefTriggerAction* pRef,
                                               CGameTrigger* pTrigger)
{
    if (!pRef)
        return NULL;
    const RefTriggerCommon* pCommon = TriggerRefData()->FindTriggerCommon(pRef->RefTriggerCommonID);
    BYTE byTID1 = (BYTE)pCommon->TID1;
    BYTE byTID2 = (BYTE)pCommon->TID2;
    BYTE byTID3 = (BYTE)pCommon->TID3;
    CGameTriggerAction* pAction = NULL;
    BOOL bKnown = TRUE;
    if (byTID1 == 3)
    {
        switch (byTID2)
        {
        case 1:
            if (byTID3 == 1)
                pAction = CGameTriggerAction_MONSTER_LOAD_MONSTER::Create();
            else if (byTID3 == 2)
                pAction = CGameTriggerAction_MONSTER_ACTIVE_NEST::Create();
            else
                bKnown = FALSE;
            break;
        case 2:
            if (byTID3 == 1)
                pAction = CGameTriggerAction_CREATEOBJECT_STRUCT::Create();
            else if (byTID3 == 2)
                pAction = CGameTriggerAction_CREATEOBJECT_TELEPORT::Create();
            else
                bKnown = FALSE;
            break;
        case 3:
            if (byTID3 == 1)
                pAction = CGameTriggerAction_SWITCH_EVENTZONE::Create();
            else if (byTID3 == 2)
                pAction = CGameTriggerAction_SWITCH_TRIGGER::Create();
            else if (byTID3 == 3)
                pAction = CGameTriggerAction_SWITCH_TELEPORT::Create();
            else
                bKnown = FALSE;
            break;
        case 4:
            if (byTID3 == 1)
                pAction = CGameTriggerAction_MESSAGE_NOTIFY_WINDOW::Create();
            else if (byTID3 == 2)
                pAction = CGameTriggerAction_MESSAGE_SYSTEM_WINDOW::Create();
            else
                bKnown = FALSE;
            break;
        case 5:
            if (byTID3 == 1)
                pAction = CGameTriggerAction_VARIABLE_VALUE::Create();
            else if (byTID3 == 2)
                pAction = CGameTriggerAction_VARIABLE_ADDITION::Create();
            else if (byTID3 == 3)
                pAction = CGameTriggerAction_VARIABLE_SUBTRACTION::Create();
            else
                bKnown = FALSE;
            break;
        default:
            bKnown = FALSE;
            break;
        }
        if (bKnown)
        {
            if (pAction && pAction->Init(pRef, pTrigger) == 1)
                return pAction;
            if (pAction)                        // a failed set-up goes back to its pool
                pAction->Release();
            return NULL;
        }
    }
    BSAssertFail();
    return NULL;
}

// sub_67E530: the multimap insert is the STL sub_67F710.
int CGameTriggerEvent::Register(CGameTriggerEvent* pEvent, GameTriggerEventMap* pMap)
{
    if (!pEvent)
        return 0;
    pMap->insert(GameTriggerEventMap::value_type(pEvent->m_dw3C, pEvent));
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerAction_SWITCH_EVENTZONE (chunk 67)

// CGameTriggerAction_SWITCH_EVENTZONE::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_SWITCH_EVENTZONE]" and an
// assert when it was not in use.
void CGameTriggerAction_SWITCH_EVENTZONE::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_SWITCH_EVENTZONE");
}

// CGameTriggerAction_SWITCH_EVENTZONE::ctor
CGameTriggerAction_SWITCH_EVENTZONE::CGameTriggerAction_SWITCH_EVENTZONE()
{
    CGameTriggerAction_SWITCH_EVENTZONE::Clear();
}

// CGameTriggerAction_SWITCH_EVENTZONE::dtor
CGameTriggerAction_SWITCH_EVENTZONE::~CGameTriggerAction_SWITCH_EVENTZONE()
{
    CGameTriggerAction_SWITCH_EVENTZONE::Clear();
}

// sub_683EA0
void CGameTriggerAction_SWITCH_EVENTZONE::Clear()
{
    CGameTriggerAction::Clear();
    m_pZoneRef = NULL;
    m_strSwitch.clear();
}

// CGameTriggerAction_SWITCH_EVENTZONE::vf05
int CGameTriggerAction_SWITCH_EVENTZONE::Init(const RefTriggerAction* pRef,
                                              CGameTrigger* pTrigger)
{
    if (!CGameTriggerAction::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pZoneParam = m_mapParam[std::string("EVENT_ZONE_SELECT")];
    CGameTriggerParam* pSwitchParam = m_mapParam[std::string("ON_OFF_SWITCH")];
    if (!pZoneParam || !pSwitchParam)
        return 0;
    std::string strZone;
    if (!pZoneParam->GetString(&strZone))
        return 0;
    m_pZoneRef = GetSingleton_CGameReferenceData()->FindEventZoneByName(strZone);
    if (!m_pZoneRef)
        return 0;
    if (!pSwitchParam->GetString(&m_strSwitch))
        return 0;
    return 1;
}

// CGameTriggerAction_SWITCH_EVENTZONE::vf03: the world / layer and one more DWORD (not used)
// come from the argument; the event zone object of the zone ID there gets slot 306
// (CGObjEventZone::SetZoneState) 2 for "ON", 1 for "OFF" (CompareStringA locale 0x400, flags
// 0); another text or a missing object asserts. eax: the slot's or the assert's result.
INT_PTR CGameTriggerAction_SWITCH_EVENTZONE::Execute(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    if (!g_pGame)
        BSAssertFail();
    CGObj* pObj = CGame::FindListBObject(&dwWorldLayer, *(const int*)m_pZoneRef);
    if (!pObj)
    {
        BSAssertFail();
        return 0;
    }
    const char* pszSwitch = m_strSwitch.c_str();
    if (CompareStringA(0x400, 0, pszSwitch, lstrlenA(pszSwitch), "ON", lstrlenA("ON")) ==
        CSTR_EQUAL)
    {
        return ((CGObjEventZone*)pObj)->SetZoneState(2);
    }
    if (CompareStringA(0x400, 0, pszSwitch, lstrlenA(pszSwitch), "OFF", lstrlenA("OFF")) ==
        CSTR_EQUAL)
    {
        return ((CGObjEventZone*)pObj)->SetZoneState(1);
    }
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerAction_SWITCH_TRIGGER (chunk 75)

// CGameTriggerAction_SWITCH_TRIGGER::ctor
CGameTriggerAction_SWITCH_TRIGGER::CGameTriggerAction_SWITCH_TRIGGER()
{
    CGameTriggerAction_SWITCH_TRIGGER::Clear();
}

// CGameTriggerAction_SWITCH_TRIGGER::dtor
CGameTriggerAction_SWITCH_TRIGGER::~CGameTriggerAction_SWITCH_TRIGGER()
{
    CGameTriggerAction_SWITCH_TRIGGER::Clear();
}

// sub_683EA0 (folded with CGameTriggerAction_SWITCH_EVENTZONE::Clear)
void CGameTriggerAction_SWITCH_TRIGGER::Clear()
{
    CGameTriggerAction::Clear();
    m_dwTriggerID = 0;
    m_strSwitch.clear();
}

// CGameTriggerAction_SWITCH_TRIGGER::vf03
INT_PTR CGameTriggerAction_SWITCH_TRIGGER::Execute(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameTrigger* pTrigger = CGameWorldMgr::FindTrigger(dwWorldLayer, m_dwTriggerID);
    if (!pTrigger)
        return BSAssertFail();
    const char* pszSwitch = m_strSwitch.c_str();
    if (CompareStringA(0x400, 0, pszSwitch, lstrlenA(pszSwitch), "ON", lstrlenA("ON")) ==
        CSTR_EQUAL)
    {
        pTrigger->m_dwIsActive = 1;
        return 0;
    }
    if (CompareStringA(0x400, 0, pszSwitch, lstrlenA(pszSwitch), "OFF", lstrlenA("OFF")) ==
        CSTR_EQUAL)
    {
        pTrigger->m_dwIsActive = 0;
        return 0;
    }
    return BSAssertFail();
}

// CGameTriggerAction_SWITCH_TRIGGER::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_SWITCH_TRIGGER]" and an
// assert when it was not in use.
void CGameTriggerAction_SWITCH_TRIGGER::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_SWITCH_TRIGGER");
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerAction_VARIABLE_VALUE (chunk 75)

// CGameTriggerAction_VARIABLE_VALUE::ctor
CGameTriggerAction_VARIABLE_VALUE::CGameTriggerAction_VARIABLE_VALUE()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_VALUE::dtor
CGameTriggerAction_VARIABLE_VALUE::~CGameTriggerAction_VARIABLE_VALUE()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// sub_6853F0 (the folded slot 1)
void CGameTriggerAction_VARIABLE_VALUE::Clear()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_VALUE::vf03
INT_PTR CGameTriggerAction_VARIABLE_VALUE::Execute(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    int nRefTriggerID = m_pTrigger->m_nRefTriggerID;
    RefTriggerVariable* pRef =
        TriggerRefData()->FindTriggerVariable(nRefTriggerID, m_strVariable);
    if (!pRef)
        return 0;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameTriggerVariable* pVariable = g_pGameWorldMgr->FindTriggerVariable(
        m_pTrigger->m_dwWorldLayer, &pRef->CodeName128, &pRef->Type,
        (DWORD)m_pTrigger->m_nRefTriggerID);
    if (pVariable)
        pVariable->m_nValue = m_nValue;
    return (INT_PTR)pVariable;
}

// CGameTriggerAction_VARIABLE_VALUE::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_VARIABLE_VALUE]" and an
// assert when it was not in use.
void CGameTriggerAction_VARIABLE_VALUE::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_VARIABLE_VALUE");
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerAction_MESSAGE_NOTIFY_WINDOW / _MESSAGE_SYSTEM_WINDOW and
// CGameTriggerAction_VARIABLE_ADDITION (chunk 76)

// The constructor, destructor, slots 1 / 3 / 4 / 5 of a message window action; byType is the
// notice type SendNoticeToUsers sends (1 notify window, 2 system window).
#define GAME_TRIGGER_DEFINE_MESSAGE_WINDOW(Class, byType)                                   \
    Class::Class()                                                                          \
    {                                                                                       \
        Class::Clear();                                                                     \
    }                                                                                       \
    Class::~Class()                                                                         \
    {                                                                                       \
        Class::Clear();                                                                     \
    }                                                                                       \
    void Class::Clear()                                                                     \
    {                                                                                       \
        CGameTriggerAction::Clear();                                                        \
        m_strText.clear();                                                                  \
        m_strTarget.clear();                                                                \
    }                                                                                       \
    int Class::Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger)                   \
    {                                                                                       \
        if (!CGameTriggerAction::Init(pRef, pTrigger))                                      \
            return 0;                                                                       \
        CGameTriggerParam* pTextParam = m_mapParam[std::string("STRING_INPUT")];            \
        CGameTriggerParam* pTargetParam =                                                   \
            m_mapParam[std::string("TARGET_PLAYER_INS_SELECT")];                            \
        return pTextParam && pTargetParam && pTextParam->GetString(&m_strText)              \
               && pTargetParam->GetString(&m_strTarget);                                    \
    }                                                                                       \
    INT_PTR Class::Execute(const DWORD* /*pdwType*/, CGameEventArg* pArg)                       \
    {                                                                                       \
        WORD awWorldLayer[2] = { 1, 1 };                                                    \
        pArg->Read(awWorldLayer, 4);                                                        \
        DWORD dwID;                                                                         \
        pArg->Read(&dwID, 4);                                                               \
        if (!g_pGameWorldMgr)                                                               \
            BSAssertFail();                                                                 \
        int nMode = CGameWorldMgr::ToTargetMode(&m_strTarget);                              \
        if (!nMode)                                                                         \
            return 0;                                                                       \
        if (!g_pGameWorldMgr)                                                               \
            BSAssertFail();                                                                 \
        return g_pGameWorldMgr->SendNoticeToUsers(awWorldLayer, dwID, &m_strText, nMode,    \
                                                  byType);                                  \
    }                                                                                       \
    void Class::Release()                                                                   \
    {                                                                                       \
        PoolObject_Release(this, #Class);                                                   \
    }

// sub_684680 is slot 1 of both; vf04 logs "why do you about to delete already deleted !!!
// [<class>]" and asserts when the action was not in use.
GAME_TRIGGER_DEFINE_MESSAGE_WINDOW(CGameTriggerAction_MESSAGE_NOTIFY_WINDOW, 1)  // 0x684330 ..
GAME_TRIGGER_DEFINE_MESSAGE_WINDOW(CGameTriggerAction_MESSAGE_SYSTEM_WINDOW, 2)  // 0x6846B0 ..

// CGameTriggerAction_VARIABLE_ADDITION::ctor
CGameTriggerAction_VARIABLE_ADDITION::CGameTriggerAction_VARIABLE_ADDITION()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_ADDITION::dtor
CGameTriggerAction_VARIABLE_ADDITION::~CGameTriggerAction_VARIABLE_ADDITION()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// sub_6853F0 (the folded slot 1)
void CGameTriggerAction_VARIABLE_ADDITION::Clear()
{
    CGameTriggerAction::Clear();
    m_strVariable.clear();
    m_nValue = 0;
}

// CGameTriggerAction_VARIABLE_ADDITION::vf03
INT_PTR CGameTriggerAction_VARIABLE_ADDITION::Execute(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    int nRefTriggerID = m_pTrigger->m_nRefTriggerID;
    RefTriggerVariable* pRef =
        TriggerRefData()->FindTriggerVariable(nRefTriggerID, m_strVariable);
    if (!pRef)
        return 0;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameTriggerVariable* pVariable = g_pGameWorldMgr->FindTriggerVariable(
        m_pTrigger->m_dwWorldLayer, &pRef->CodeName128, &pRef->Type,
        (DWORD)m_pTrigger->m_nRefTriggerID);
    if (pVariable)
        pVariable->m_nValue += m_nValue;
    return (INT_PTR)pVariable;
}

// CGameTriggerAction_VARIABLE_ADDITION::vf04: the in-use byte goes, slot 1, the pool;
// "why do you about to delete already deleted !!! [CGameTriggerAction_VARIABLE_ADDITION]" and
// an assert when it was not in use.
void CGameTriggerAction_VARIABLE_ADDITION::Release()
{
    PoolObject_Release(this, "CGameTriggerAction_VARIABLE_ADDITION");
}

// sub_67EED0: the lengths are taken name first.
CGameTrigger* CGameTrigger::FindByCodeName(std::map<DWORD, CGameTrigger*>* pMap,
                                           const std::string* pName)
{
    for (std::map<DWORD, CGameTrigger*>::iterator it = pMap->begin(); it != pMap->end(); ++it)
    {
        CGameTrigger* pTrigger = it->second;
        if (!pTrigger)
            continue;
        const char* pszOwn = pTrigger->m_strCodeName.c_str();
        const char* pszName = pName->c_str();
        int nNameLength = lstrlenA(pszName);
        int nOwnLength = lstrlenA(pszOwn);
        if (CompareStringA(0x400, 0, pszOwn, nOwnLength, pszName, nNameLength) == CSTR_EQUAL)
            return pTrigger;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// Chunk 111: the slots 5 (Init) of the leaf actions and the slots 3 of MONSTER_LOAD_MONSTER /
// VARIABLE_SUBTRACTION. The parameters are looked up with the map's operator[] (sub_685C70,
// which inserts a NULL entry for a missing name), all of them before the first test.

// CGameTriggerAction_MONSTER_LOAD_MONSTER::vf05. The chance is FLOAT_INPUT * 1000000.0
// (dbl_B45BC0) truncated to 64 bits (fistp under a truncating control word); its low DWORD,
// at most 1000000 (unsigned).
int CGameTriggerAction_MONSTER_LOAD_MONSTER::Init(const RefTriggerAction* pRef,
                                                 CGameTrigger* pTrigger)
{
    if (!CGameTriggerAction::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pFlags = m_mapParam[std::string("NUM_INPUT_1", 0xB)];
    CGameTriggerParam* pMonster = m_mapParam[std::string("MONSTER_SELECT", 0xE)];
    CGameTriggerParam* pChance = m_mapParam[std::string("FLOAT_INPUT", 0xB)];
    CGameTriggerParam* pTarget = m_mapParam[std::string("TARGET_PLAYER_INS_SELECT", 0x18)];
    CGameTriggerParam* pCount = m_mapParam[std::string("NUM_INPUT_2", 0xB)];
    if (!pFlags || !pMonster || !pChance || !pTarget || !pCount)
        return 0;
    int nFlags;
    if (!pFlags->GetInt(&nFlags))
        return 0;
    m_byFlags = (BYTE)nFlags;
    float fChance;
    if (!pMonster->GetString(&m_strMonster) || !pChance->GetFloat(&fChance))
        return 0;
    DWORD dwChance = (DWORD)(__int64)((double)fChance * 1000000.0);
    m_dwChance = dwChance;
    if (dwChance >= 1000000)
        dwChance = 1000000;
    m_dwChance = dwChance;
    return pTarget->GetString(&m_strTarget) && pCount->GetInt(&m_nCount) != 0;
}

// CGameTriggerAction_MONSTER_LOAD_MONSTER::vf03
INT_PTR CGameTriggerAction_MONSTER_LOAD_MONSTER::Execute(const DWORD* /*pdwType*/,
                                                    CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwID;
    pArg->Read(&dwID, 4);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    int nMode = CGameWorldMgr::ToTargetMode(&m_strTarget);
    if (!nMode)
        return 0;
    g_nRandLow = rand();
    g_nRandHigh = rand();
    DWORD dwDraw = (DWORD)g_nRandLow | ((DWORD)g_nRandHigh << 15);
    int nResult = (int)(dwDraw / 1000000);
    if (m_dwChance >= dwDraw % 1000000 + 1)
    {
        if (!g_pGameWorldMgr)
            BSAssertFail();
        nResult = g_pGameWorldMgr->SpawnMonstersAroundUsers(
            nMode, dwID, m_strMonster.c_str(), m_byFlags, (BYTE)m_nCount,
            (const WORD*)&dwWorldLayer, 300.0f);
        if (!nResult)
        {
            // The binary returns the assert's eax.
            BSAssertFail();
            return 0;
        }
    }
    return nResult;
}

// CGameTriggerAction_MONSTER_ACTIVE_NEST::vf05: NEST_MONSTER_SELECT (missing: asserted, 0).
int CGameTriggerAction_MONSTER_ACTIVE_NEST::Init(const RefTriggerAction* pRef,
                                                CGameTrigger* pTrigger)
{
    if (!CGameTriggerAction::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pNest = m_mapParam[std::string("NEST_MONSTER_SELECT", 0x13)];
    if (!pNest)
    {
        BSAssertFail();
        return 0;
    }
    int nNestID;
    if (!pNest->GetInt(&nNestID))
        return 0;
    m_dwNestID = (DWORD)nNestID;
    return 1;
}

// CGameTriggerAction_CREATEOBJECT_TELEPORT::vf05: RUNTIME_POTAL_SELECT (the binary's spelling;
// the code name), NUM_INPUT_1 (the region), FLOAT_INPUT_1 .. 3 (the place), NUM_INPUT_2 (the
// destination region), FLOAT_INPUT_4 .. 6 (the destination). 0 when one is missing or of
// another type; the members read so far stay.
int CGameTriggerAction_CREATEOBJECT_TELEPORT::Init(const RefTriggerAction* pRef,
                                                  CGameTrigger* pTrigger)
{
    if (!CGameTriggerAction::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pCodeName = m_mapParam[std::string("RUNTIME_POTAL_SELECT", 0x14)];
    CGameTriggerParam* pRegion = m_mapParam[std::string("NUM_INPUT_1", 0xB)];
    CGameTriggerParam* pX = m_mapParam[std::string("FLOAT_INPUT_1", 0xD)];
    CGameTriggerParam* pY = m_mapParam[std::string("FLOAT_INPUT_2", 0xD)];
    CGameTriggerParam* pZ = m_mapParam[std::string("FLOAT_INPUT_3", 0xD)];
    CGameTriggerParam* pDestRegion = m_mapParam[std::string("NUM_INPUT_2", 0xB)];
    CGameTriggerParam* pDestX = m_mapParam[std::string("FLOAT_INPUT_4", 0xD)];
    CGameTriggerParam* pDestY = m_mapParam[std::string("FLOAT_INPUT_5", 0xD)];
    CGameTriggerParam* pDestZ = m_mapParam[std::string("FLOAT_INPUT_6", 0xD)];
    if (!pCodeName)
        return 0;
    if (!pRegion || !pX || !pY || !pZ || !pDestRegion || !pDestX || !pDestY || !pDestZ)
        return 0;
    if (!pCodeName->GetString(&m_strCodeName))
        return 0;
    int nRegion;
    if (!pRegion->GetInt(&nRegion))
        return 0;
    m_wRegionID = (WORD)nRegion;
    if (!pX->GetFloat(&m_fX) || !pY->GetFloat(&m_fY) || !pZ->GetFloat(&m_fZ))
        return 0;
    if (!pDestRegion->GetInt(&nRegion))
        return 0;
    m_wDestRegionID = (WORD)nRegion;
    if (!pDestX->GetFloat(&m_fDestX) || !pDestY->GetFloat(&m_fDestY))
        return 0;
    return pDestZ->GetFloat(&m_fDestZ) != 0;
}

// CGameTriggerAction_SWITCH_TRIGGER::vf05: TRIGGER_SELECT (the trigger ID) and ON_OFF_SWITCH.
int CGameTriggerAction_SWITCH_TRIGGER::Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger)
{
    if (!CGameTriggerAction::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pTriggerParam = m_mapParam[std::string("TRIGGER_SELECT", 0xE)];
    CGameTriggerParam* pSwitch = m_mapParam[std::string("ON_OFF_SWITCH", 0xD)];
    int nTriggerID;
    if (!pTriggerParam || !pSwitch || !pTriggerParam->GetInt(&nTriggerID))
        return 0;
    m_dwTriggerID = (DWORD)nTriggerID;
    return pSwitch->GetString(&m_strSwitch) != 0;
}

// The slots 5 of VARIABLE_VALUE / ADDITION / SUBTRACTION (three copies in the binary):
// VARIABLE_SELECT (the variable's code name) and NUM_INPUT (the value). A missing parameter
// or a variable name of another type is asserted: 0.
#define GAME_TRIGGER_ACTION_VARIABLE_INIT(Class)                                            \
    int Class::Init(const RefTriggerAction* pRef, CGameTrigger* pTrigger)                   \
    {                                                                                       \
        if (!CGameTriggerAction::Init(pRef, pTrigger))                                      \
            return 0;                                                                       \
        CGameTriggerParam* pVariable = m_mapParam[std::string("VARIABLE_SELECT", 0xF)];     \
        CGameTriggerParam* pValue = m_mapParam[std::string("NUM_INPUT", 9)];                \
        if (pVariable && pValue && pVariable->GetString(&m_strVariable))                    \
            return pValue->GetInt(&m_nValue) != 0;                                          \
        BSAssertFail();                                                                     \
        return 0;                                                                           \
    }

// CGameTriggerAction_VARIABLE_VALUE::vf05
GAME_TRIGGER_ACTION_VARIABLE_INIT(CGameTriggerAction_VARIABLE_VALUE)
// CGameTriggerAction_VARIABLE_ADDITION::vf05
GAME_TRIGGER_ACTION_VARIABLE_INIT(CGameTriggerAction_VARIABLE_ADDITION)
// CGameTriggerAction_VARIABLE_SUBTRACTION::vf05
GAME_TRIGGER_ACTION_VARIABLE_INIT(CGameTriggerAction_VARIABLE_SUBTRACTION)

#undef GAME_TRIGGER_ACTION_VARIABLE_INIT

// CGameTriggerAction_VARIABLE_SUBTRACTION::vf03: as VARIABLE_ADDITION, but the variable's
// m_nValue loses m_nValue. eax: the variable, or NULL.
INT_PTR CGameTriggerAction_VARIABLE_SUBTRACTION::Execute(const DWORD* /*pdwType*/,
                                                    CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    int nRefTriggerID = m_pTrigger->m_nRefTriggerID;
    RefTriggerVariable* pRef =
        TriggerRefData()->FindTriggerVariable(nRefTriggerID, m_strVariable);
    if (!pRef)
        return 0;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    CGameTriggerVariable* pVariable = g_pGameWorldMgr->FindTriggerVariable(
        m_pTrigger->m_dwWorldLayer, &pRef->CodeName128, &pRef->Type,
        (DWORD)m_pTrigger->m_nRefTriggerID);
    if (pVariable)
        pVariable->m_nValue -= m_nValue;
    return (INT_PTR)pVariable;
}

// ---------------------------------------------------------------------------------------------
// The pools of the leaves (LINKGAP pass). Each dynamic initializer constructs its pool without
// an init function, 500 per block, and names it (the immediate of its SetName instance, read
// from the exe); the atexit destructor follows each initializer.
CChunkAllocatorST<CGameTriggerAction_MONSTER_LOAD_MONSTER> CGameTriggerAction_MONSTER_LOAD_MONSTER::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_MONSTER_LOAD_MONSTER");                     // 0xD16270, initializer 0x685F60
CChunkAllocatorST<CGameTriggerAction_MONSTER_ACTIVE_NEST> CGameTriggerAction_MONSTER_ACTIVE_NEST::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_MONSTER_ACTIVE_NEST");                      // 0xD162D0, initializer 0x6861E0
CChunkAllocatorST<CGameTriggerAction_CREATEOBJECT_STRUCT> CGameTriggerAction_CREATEOBJECT_STRUCT::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_CREATEOBJECT_STRUCT");                      // 0xD16330, initializer 0x686460
CChunkAllocatorST<CGameTriggerAction_CREATEOBJECT_TELEPORT> CGameTriggerAction_CREATEOBJECT_TELEPORT::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_CREATEOBJECT_TELEPORT");                    // 0xD16390, initializer 0x6866E0
CChunkAllocatorST<CGameTriggerAction_SWITCH_EVENTZONE> CGameTriggerAction_SWITCH_EVENTZONE::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_SWITCH_EVENTZONE");                         // 0xD163F0, initializer 0x686960
CChunkAllocatorST<CGameTriggerAction_SWITCH_TRIGGER> CGameTriggerAction_SWITCH_TRIGGER::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_SWITCH_TRIGGER");                           // 0xD16450, initializer 0x686BE0
CChunkAllocatorST<CGameTriggerAction_SWITCH_TELEPORT> CGameTriggerAction_SWITCH_TELEPORT::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_SWITCH_TELEPORT");                          // 0xD164B0, initializer 0x686E60
CChunkAllocatorST<CGameTriggerAction_MESSAGE_NOTIFY_WINDOW> CGameTriggerAction_MESSAGE_NOTIFY_WINDOW::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_MESSAGE_NOTIFY_WINDOW");                    // 0xD16510, initializer 0x6870E0
CChunkAllocatorST<CGameTriggerAction_MESSAGE_SYSTEM_WINDOW> CGameTriggerAction_MESSAGE_SYSTEM_WINDOW::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_MESSAGE_SYSTEM_WINDOW");                    // 0xD16570, initializer 0x687360
CChunkAllocatorST<CGameTriggerAction_VARIABLE_VALUE> CGameTriggerAction_VARIABLE_VALUE::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_VARIABLE_VALUE");                           // 0xD165D0, initializer 0x6875E0
CChunkAllocatorST<CGameTriggerAction_VARIABLE_ADDITION> CGameTriggerAction_VARIABLE_ADDITION::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_VARIABLE_ADDITION");                        // 0xD16630, initializer 0x687860
CChunkAllocatorST<CGameTriggerAction_VARIABLE_SUBTRACTION> CGameTriggerAction_VARIABLE_SUBTRACTION::s_Pool(NULL, 0, 500,
    "CGameTriggerAction_VARIABLE_SUBTRACTION");                     // 0xD16690, initializer 0x687AE0
