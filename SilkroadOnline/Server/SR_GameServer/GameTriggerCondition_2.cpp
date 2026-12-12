#include "SR_GameServer/GameTriggerCommon.h"
#include "SR_GameServer/GameTriggerAction.h"
#include "SR_GameServer/GameTriggerCondition_2.h"

#include <stdlib.h>

#include "ServerCommon/RefRecords.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/PoolObject.h"
#include "BSLib/BSDebug.h"
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameReferenceData
#include "SR_GameServer/AIHive.h"             // AI::CAIHive, AI::AI_HIVE_SLOT
#include "SR_GameServer/EventArg.h"           // CGameWorldLayer, CGameWorldMgr::FindWorld
#include "SR_GameServer/Game.h"               // CGame::FindObject
#include "SR_GameServer/GameAI.h"             // CGameAI::FindHive
#include "SR_GameServer/GameExtern.h"         // GetSingleton_CGameAI
#include "SR_GameServer/GameWorld.h"          // CGameWorld::GetLayer
#include "SR_GameServer/GObjMob.h"            // CGObjMob::m_dw1D20
#include "SR_GameServer/GameEventArg.h"       // CGameEventArg::Read
#include "SR_GameServer/GObjNPCNPC.h"         // CReferenceData::FindEventZoneByName
#include "SR_GameServer/GObjPC.h"             // CGObjPC::GetLevel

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
// CReferenceData (game server only)

// sub_68FD20
RefTriggerCommon* CReferenceData::FindTriggerCommon(int nID)
{
    RefTriggerCommonMap::iterator it = m_mapTriggerCommon.find(nID);
    if (it == m_mapTriggerCommon.end())
        return NULL;
    return it->second;
}

// sub_68FE60: the rows of the trigger ID (equal_range) in order.
RefTriggerVariable* CReferenceData::FindTriggerVariable(int nTriggerID, const std::string& strName)
{
    std::pair<RefTriggerVariableMap::iterator, RefTriggerVariableMap::iterator> range =
        m_mmapTriggerVariable.equal_range(nTriggerID);
    for (RefTriggerVariableMap::iterator it = range.first; it != range.second; ++it)
    {
        RefTriggerVariable* pVariable = it->second;
        if (TriggerString_Equals(pVariable->CodeName128.c_str(), strName.c_str()))
            return pVariable;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// The conditions (chunk 44)

// sub_6919E0 .. sub_691C10 (CGameTriggerCondition_*::Create)
#define GAME_TRIGGER_DEFINE_CREATE(Class)                                                   \
    Class* Class::Create()                                                                  \
    {                                                                                       \
        return PoolObject_Alloc<Class>();                                                   \
    }

GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_POSITION_EVENTZONE_IN)     // sub_6919E0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_POSITION_EVENTZONE_OUT)    // sub_691A30
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_MONSTER_KILL)              // sub_691A80
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_MONSTER_HIVE_KILL)         // sub_691AD0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_MONSTER_RARITY_KILL)       // sub_691B20
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_MONSTER_LEVEL_KILL)        // sub_691B70
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_VARIABLE_SINGLE)           // sub_691BC0
GAME_TRIGGER_DEFINE_CREATE(CGameTriggerCondition_USER_LEVEL)                // sub_691C10

// Util_StrCompareLocale (0x426F30; defined in GObjPC_2.cpp): 0 when the strings are equal.
int Util_StrCompareLocale(const char* psz1, const char* psz2);

// sub_68FF30
CGameTriggerParam::CGameTriggerParam(const RefTriggerConditionParam& src)
{
    m_strName.assign(src.ValueCodeName128, 0, std::string::npos);
    m_strValue.assign(src.Value, 0, std::string::npos);
    m_strType.assign(src.Type, 0, std::string::npos);
}

namespace
{

// The result text of OnTrue / OnFalse: "NEXT" (CompareStringA, the literal's length first),
// "RETURN_TRUE", "RETURN_FALSE" (Util_StrCompareLocale); 0 for another text.
DWORD TriggerCondition_ParseResult(const std::string& strText)
{
    if (TriggerScope_Equals(strText, "NEXT"))
        return GAME_TRIGGER_COND_NEXT;
    if (!Util_StrCompareLocale(strText.c_str(), "RETURN_TRUE"))
        return GAME_TRIGGER_COND_RETURN_TRUE;
    if (!Util_StrCompareLocale(strText.c_str(), "RETURN_FALSE"))
        return GAME_TRIGGER_COND_RETURN_FALSE;
    return 0;
}

}  // namespace

// CGameTriggerCondition::vf05: OnTrue is stored before OnFalse is parsed, so a bad OnFalse
// (asserted, 0) leaves OnTrue set.
int CGameTriggerCondition::Init(const RefTriggerCondition* pRef, CGameTrigger* pTrigger)
{
    if (!pRef || !pTrigger)
        return 0;
    const RefTriggerCommon* pCommon = GetSingleton_CGameReferenceData()->FindTriggerCommon(pRef->RefTriggerCommonID);
    if (!SetFromRef(pCommon))
        return 0;
    DWORD dwOnTrue = TriggerCondition_ParseResult(pRef->OnTrue);
    if (!dwOnTrue)
    {
        BSAssertFail();
        return 0;
    }
    m_dwOnTrue = dwOnTrue;
    DWORD dwOnFalse = TriggerCondition_ParseResult(pRef->OnFalse);
    if (!dwOnFalse)
    {
        BSAssertFail();
        return 0;
    }
    m_dwOnFalse = dwOnFalse;
    m_wSequence = (WORD)pRef->Sequence;
    m_strParamGroup.assign(pRef->ParamGroupCodeName128, 0, std::string::npos);
    m_pTrigger = pTrigger;
    return LoadParams(pRef->ParamGroupCodeName128) != 0;
}

// sub_6922E0: the range of the group in the multimap +0xC24 of the reference data (the end
// first: upper_bound, then lower_bound). A duplicate ValueCodeName128 keeps the first entry
// (the copy of the second is deleted).
BOOL CGameTriggerCondition::LoadParams(const std::string& strGroup)
{
    CReferenceData::RefTriggerConditionParamMap& mmapParam = GetSingleton_CGameReferenceData()->m_mmapTriggerConditionParam;
    CReferenceData::RefTriggerConditionParamMap::iterator itEnd = mmapParam.upper_bound(strGroup);
    for (CReferenceData::RefTriggerConditionParamMap::iterator it = mmapParam.lower_bound(strGroup);
         it != itEnd; ++it)
    {
        const RefTriggerConditionParam* pRow = it->second;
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

// sub_691F30
BOOL CGameTriggerCondition::CompareSequence(const CGameTriggerCondition* pLeft,
                                            const CGameTriggerCondition* pRight)
{
    return pLeft->m_wSequence < pRight->m_wSequence;
}

// sub_691DB0. The list is walked with checked iterators (STL_list_Xran_195).
void CGameTriggerConditionComposite::ReleaseConditions()
{
    for (std::list<CGameTriggerCondition*>::iterator it = m_listCondition.begin();
         it != m_listCondition.end(); ++it)
    {
        (*it)->Release();
    }
    m_listCondition.clear();
}

// sub_691D90
int CGameTriggerConditionComposite::ClearConditions()
{
    if (!m_listCondition.empty())
        ReleaseConditions();
    return 1;
}

// CGameTriggerConditionComposite::vf03
DWORD CGameTriggerConditionComposite::Test(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (m_listCondition.empty())
        return GAME_TRIGGER_COND_RETURN_TRUE;
    for (std::list<CGameTriggerCondition*>::iterator it = m_listCondition.begin();
         it != m_listCondition.end(); ++it)
    {
        CGameTriggerCondition* pCondition = *it;
        if (!pCondition)
            break;
        pArg->m_dwPos = 0;
        DWORD dwResult = pCondition->Test(pdwType, pArg);
        if (dwResult != GAME_TRIGGER_COND_NEXT)
            return dwResult;
    }
    BSAssertFail();
    return GAME_TRIGGER_COND_RETURN_FALSE;
}

// CGameTriggerConditionComposite::vf04
void CGameTriggerConditionComposite::Release()
{
    ReleaseConditions();
}

// sub_691ED0: list::sort with the predicate (sub_699080 / sub_699350 are the STL sort / merge).
int CGameTriggerConditionComposite::AddCondition(CGameTriggerCondition* pCondition)
{
    if (!pCondition)
        return 0;
    m_listCondition.push_back(pCondition);
    m_listCondition.sort(CGameTriggerCondition::CompareSequence);
    return 1;
}

// sub_691C60: the switch over TID2 / TID3 of the common row (asm; the low bytes of the
// shorts). The common row is not checked for NULL.
CGameTriggerCondition* CGameTriggerCondition::Create(const RefTriggerCondition* pRef,
                                                     CGameTrigger* pTrigger)
{
    if (!pRef || !pTrigger)
        return NULL;
    const RefTriggerCommon* pCommon = GetSingleton_CGameReferenceData()->FindTriggerCommon(pRef->RefTriggerCommonID);
    BYTE byTID1 = (BYTE)pCommon->TID1;
    BYTE byTID2 = (BYTE)pCommon->TID2;
    BYTE byTID3 = (BYTE)pCommon->TID3;
    CGameTriggerCondition* pCondition = NULL;
    BOOL bKnown = FALSE;
    if (byTID1 == 2)
    {
        bKnown = TRUE;
        if (byTID2 == 1 && byTID3 == 1)
            pCondition = CGameTriggerCondition_POSITION_EVENTZONE_IN::Create();
        else if (byTID2 == 1 && byTID3 == 2)
            pCondition = CGameTriggerCondition_POSITION_EVENTZONE_OUT::Create();
        else if (byTID2 == 2 && byTID3 == 1)
            pCondition = CGameTriggerCondition_MONSTER_KILL::Create();
        else if (byTID2 == 2 && byTID3 == 2)
            pCondition = CGameTriggerCondition_MONSTER_HIVE_KILL::Create();
        else if (byTID2 == 2 && byTID3 == 3)
            pCondition = CGameTriggerCondition_MONSTER_RARITY_KILL::Create();
        else if (byTID2 == 2 && byTID3 == 4)
            pCondition = CGameTriggerCondition_MONSTER_LEVEL_KILL::Create();
        else if (byTID2 == 3 && byTID3 == 1)
            pCondition = CGameTriggerCondition_VARIABLE_SINGLE::Create();
        else if (byTID2 == 4 && byTID3 == 1)
            pCondition = CGameTriggerCondition_USER_LEVEL::Create();
        else
            bKnown = FALSE;
    }
    if (!bKnown)
    {
        BSAssertFail();
        return NULL;
    }
    if (!pCondition)
        return NULL;
    if (pCondition->Init(pRef, pTrigger) != 1)
    {
        pCondition->Release();                  // a failed set-up goes back to its pool
        return NULL;
    }
    return pCondition;
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerCondition_USER_LEVEL (chunk 62)

// CGameTriggerCondition_USER_LEVEL::ctor
CGameTriggerCondition_USER_LEVEL::CGameTriggerCondition_USER_LEVEL()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_nLevel = 0;
}

// CGameTriggerCondition_USER_LEVEL::dtor
CGameTriggerCondition_USER_LEVEL::~CGameTriggerCondition_USER_LEVEL()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_nLevel = 0;
}

// CGameTriggerCondition_USER_LEVEL::vf01
void CGameTriggerCondition_USER_LEVEL::Clear()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_nLevel = 0;
}

// CGameTriggerCondition_USER_LEVEL::vf04
void CGameTriggerCondition_USER_LEVEL::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_USER_LEVEL");
}

// ---------------------------------------------------------------------------------------------
// CGameTriggerCondition_MONSTER_HIVE_KILL / _MONSTER_RARITY_KILL (chunk 70; slot 5 chunk 111)

namespace
{

// The event 1-4-1 (a monster was killed): the three type bytes.
inline bool TriggerEvent_IsMonsterKill(const DWORD* pdwType)
{
    const BYTE* pbyType = (const BYTE*)pdwType;
    return pbyType[0] == 1 && pbyType[1] == 4 && pbyType[2] == 1;
}

}  // namespace

// CGameTriggerCondition_MONSTER_HIVE_KILL::ctor
CGameTriggerCondition_MONSTER_HIVE_KILL::CGameTriggerCondition_MONSTER_HIVE_KILL()
{
    CGameTriggerCondition::Clear();
    m_pHive = NULL;
    m_pSlot = NULL;
    m_dwHiveID = 0;
    m_dwMaxCount = 0;
}

// sub_690910
CGameTriggerCondition_MONSTER_HIVE_KILL::~CGameTriggerCondition_MONSTER_HIVE_KILL()
{
    CGameTriggerCondition::Clear();
    m_pHive = NULL;
    m_pSlot = NULL;
    m_dwHiveID = 0;
    m_dwMaxCount = 0;
}

// CGameTriggerCondition_MONSTER_HIVE_KILL::vf01
void CGameTriggerCondition_MONSTER_HIVE_KILL::Clear()
{
    CGameTriggerCondition::Clear();
    m_pHive = NULL;
    m_pSlot = NULL;
    m_dwHiveID = 0;
    m_dwMaxCount = 0;
}

// CGameTriggerCondition_MONSTER_HIVE_KILL::vf03
DWORD CGameTriggerCondition_MONSTER_HIVE_KILL::Test(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (!TriggerEvent_IsMonsterKill(pdwType))
        return m_dwOnFalse;
    WORD awWorldLayer[2] = { 1, 1 };
    pArg->Read(awWorldLayer, 4);
    DWORD dwGameID;
    pArg->Read(&dwGameID, 4);
    pArg->Read(&dwGameID, 4);
    CGObj* pObj = GetSingleton_CGame()->FindObject(dwGameID);
    if (!pObj || !pObj->IsMonster() || ((CGObjMob*)pObj)->m_dw1D20 != m_dwHiveID)
        return m_dwOnFalse;
    // BUG(GS-2591): the slot of the first counted kill's layer is kept for good; kills in other
    // layers count there, and the pointer into the layer's vector is never refreshed.
    if (!m_pSlot)
    {
        WORD wWorldID = awWorldLayer[0];
        m_pHive = GetSingleton_CGameAI()->FindHive(wWorldID, m_dwHiveID);
        CGameWorld* pWorld = GetSingleton_CGameWorldMgr()->FindWorld(wWorldID);
        if (!m_pHive || !pWorld)
            return m_dwOnFalse;
        CGameWorldLayer* pLayer = pWorld->GetLayer(awWorldLayer[1]);
        if (!pLayer)
            return m_dwOnFalse;
        m_pSlot = &pLayer->m_vecHiveSlot.at(m_pHive->m_dwIndex);
        if (!m_pSlot)
            return m_dwOnFalse;
        m_dwMaxCount = m_pHive->GetNestMaxTotalCount();
    }
    if (++m_pSlot->dw34 < m_dwMaxCount)
        return m_dwOnFalse;
    return m_dwOnTrue;
}

// CGameTriggerCondition_MONSTER_HIVE_KILL::vf04
void CGameTriggerCondition_MONSTER_HIVE_KILL::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_MONSTER_HIVE_KILL");
}

// CGameTriggerCondition_MONSTER_RARITY_KILL::ctor
CGameTriggerCondition_MONSTER_RARITY_KILL::CGameTriggerCondition_MONSTER_RARITY_KILL()
{
    CGameTriggerCondition::Clear();
    m_byRarity = 0xFF;
}

// sub_690C60
CGameTriggerCondition_MONSTER_RARITY_KILL::~CGameTriggerCondition_MONSTER_RARITY_KILL()
{
    CGameTriggerCondition::Clear();
    m_byRarity = 0xFF;
}

// CGameTriggerCondition_MONSTER_RARITY_KILL::vf01
void CGameTriggerCondition_MONSTER_RARITY_KILL::Clear()
{
    CGameTriggerCondition::Clear();
    m_byRarity = 0xFF;
}

// CGameTriggerCondition_MONSTER_RARITY_KILL::vf03: the BYTE read replaces only the low byte of
// the local.
DWORD CGameTriggerCondition_MONSTER_RARITY_KILL::Test(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (!TriggerEvent_IsMonsterKill(pdwType))
        return m_dwOnFalse;
    DWORD dwValue = 0x00010001;
    pArg->Read(&dwValue, 4);
    pArg->Read(&dwValue, 4);
    pArg->Read(&dwValue, 4);
    pArg->Read(&dwValue, 1);
    if (m_byRarity == (BYTE)dwValue)
        return m_dwOnTrue;
    return m_dwOnFalse;
}

// CGameTriggerCondition_MONSTER_RARITY_KILL::vf04
void CGameTriggerCondition_MONSTER_RARITY_KILL::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_MONSTER_RARITY_KILL");
}

// ---------------------------------------------------------------------------------------------
// The leaf conditions of chunk 76: POSITION_EVENTZONE_IN / _OUT, MONSTER_KILL,
// MONSTER_LEVEL_KILL and VARIABLE_SINGLE (constructors, destructors, slots 1 / 3 / 4 / 5 as far
// as this chunk has them).

namespace
{

inline bool TriggerEvent_IsPositionEventZone(const DWORD* pdwType)
{
    const BYTE* pbyType = (const BYTE*)pdwType;
    return pbyType[0] == 1 && pbyType[1] == 3 && pbyType[2] == 1;
}

// Slot 5 of the event zone conditions: the zone of EVENT_ZONE_SELECT; NULL (asserted for a
// missing parameter or a value that is no STRING) on failure.
const BYTE* TriggerCondition_FindZoneParam(GameTriggerParamMap& mapParam)
{
    CGameTriggerParam* pParam = mapParam[std::string("EVENT_ZONE_SELECT")];
    if (!pParam)
    {
        BSAssertFail();
        return NULL;
    }
    std::string strZone;
    if (!pParam->GetString(&strZone))
    {
        BSAssertFail();
        return NULL;
    }
    return GetSingleton_CGameReferenceData()->FindEventZoneByName(strZone);
}

}  // namespace

// The event zone conditions (bFlag: the argument's flag that answers m_dwOnTrue, 1 IN / 0 OUT).
// The pools' Release logs "why do you about to delete already deleted !!! [<class>]".
#define GAME_TRIGGER_DEFINE_EVENTZONE(Class, bFlag)                                         \
    Class::Class()                                                                          \
    {                                                                                       \
        CGameTriggerCondition::Clear();                                                     \
        m_pZoneRef = NULL;                                                                  \
    }                                                                                       \
    Class::~Class()                                                                         \
    {                                                                                       \
        CGameTriggerCondition::Clear();                                                     \
        m_pZoneRef = NULL;                                                                  \
    }                                                                                       \
    void Class::Clear()                                                                     \
    {                                                                                       \
        CGameTriggerCondition::Clear();                                                     \
        m_pZoneRef = NULL;                                                                  \
    }                                                                                       \
    int Class::Init(const RefTriggerCondition* pRef, CGameTrigger* pTrigger)                \
    {                                                                                       \
        if (!CGameTriggerCondition::Init(pRef, pTrigger))                                   \
            return 0;                                                                       \
        m_pZoneRef = TriggerCondition_FindZoneParam(m_mapParam);                            \
        return m_pZoneRef ? 1 : 0;                                                          \
    }                                                                                       \
    DWORD Class::Test(const DWORD* pdwType, CGameEventArg* pArg)                            \
    {                                                                                       \
        if (!TriggerEvent_IsPositionEventZone(pdwType))                                     \
            return m_dwOnFalse;                                                             \
        DWORD dwValue = 0x00010001;                                                         \
        DWORD dwZoneID;                                                                     \
        pArg->Read(&dwValue, 4);                                                            \
        pArg->Read(&dwValue, 4);                                                            \
        pArg->Read(&dwZoneID, 4);                                                           \
        pArg->Read(&dwValue, 1);                                                            \
        if (*(const DWORD*)m_pZoneRef == dwZoneID && (BYTE)dwValue == (bFlag))              \
            return m_dwOnTrue;                                                              \
        return m_dwOnFalse;                                                                 \
    }                                                                                       \
    void Class::Release()                                                                   \
    {                                                                                       \
        PoolObject_Release(this, #Class);                                                   \
    }

// 0x68FFF0 / sub_690060 / 0x6902B0 / vf05 0x6900D0 / vf03 0x690230 / vf04 0x6919F0
GAME_TRIGGER_DEFINE_EVENTZONE(CGameTriggerCondition_POSITION_EVENTZONE_IN, 1)
// 0x6902D0 / sub_690340 / 0x6902B0 / vf05 0x6903B0 / vf03 0x690510 / vf04 0x691A40
GAME_TRIGGER_DEFINE_EVENTZONE(CGameTriggerCondition_POSITION_EVENTZONE_OUT, 0)

// CGameTriggerCondition_MONSTER_KILL::ctor
CGameTriggerCondition_MONSTER_KILL::CGameTriggerCondition_MONSTER_KILL()
{
    CGameTriggerCondition::Clear();
    m_dwRefObjID = 0;
}

// sub_690600
CGameTriggerCondition_MONSTER_KILL::~CGameTriggerCondition_MONSTER_KILL()
{
    CGameTriggerCondition::Clear();
    m_dwRefObjID = 0;
}

// CGameTriggerCondition::vf01_wrap (0x6902B0)
void CGameTriggerCondition_MONSTER_KILL::Clear()
{
    CGameTriggerCondition::Clear();
    m_dwRefObjID = 0;
}

// CGameTriggerCondition_MONSTER_KILL::vf05
int CGameTriggerCondition_MONSTER_KILL::Init(const RefTriggerCondition* pRef,
                                             CGameTrigger* pTrigger)
{
    // The base's set-up runs once (the binary calls it twice).
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pParam = m_mapParam[std::string("MONSTER_SELECT")];
    if (!pParam)
    {
        BSAssertFail();
        return 0;
    }
    std::string strCodeName;
    if (!pParam->GetString(&strCodeName))
    {
        BSAssertFail();
        return 0;
    }
    const BYTE* pObjRef =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pObjRef)
        return 0;
    m_dwRefObjID = (DWORD)((const RefObjCommon*)pObjRef)->ID;
    return 1;
}

// CGameTriggerCondition_MONSTER_KILL::vf03
DWORD CGameTriggerCondition_MONSTER_KILL::Test(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (!TriggerEvent_IsMonsterKill(pdwType))
        return m_dwOnFalse;
    DWORD dwValue = 0x00010001;
    DWORD dwGameID;
    pArg->Read(&dwValue, 4);
    pArg->Read(&dwValue, 4);
    pArg->Read(&dwGameID, 4);
    pArg->Read(&dwValue, 1);
    CGObj* pObj = GetSingleton_CGame()->FindObject(dwGameID);
    if (pObj && pObj->IsMonster() && m_dwRefObjID == pObj->GetRefObjID())
        return m_dwOnTrue;
    return m_dwOnFalse;
}

// CGameTriggerCondition_MONSTER_KILL::vf04
void CGameTriggerCondition_MONSTER_KILL::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_MONSTER_KILL");
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::ctor
CGameTriggerCondition_MONSTER_LEVEL_KILL::CGameTriggerCondition_MONSTER_LEVEL_KILL()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_byLevel = 0xFF;
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::dtor
CGameTriggerCondition_MONSTER_LEVEL_KILL::~CGameTriggerCondition_MONSTER_LEVEL_KILL()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_byLevel = 0xFF;
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::vf01
void CGameTriggerCondition_MONSTER_LEVEL_KILL::Clear()
{
    CGameTriggerCondition::Clear();
    m_strSign.clear();
    m_byLevel = 0xFF;
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::vf04
void CGameTriggerCondition_MONSTER_LEVEL_KILL::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_MONSTER_LEVEL_KILL");
}

// CGameTriggerCondition_VARIABLE_SINGLE::ctor
CGameTriggerCondition_VARIABLE_SINGLE::CGameTriggerCondition_VARIABLE_SINGLE()
{
    CGameTriggerCondition::Clear();
    m_pVariable = NULL;
    m_strSign.clear();
    m_nValue = 0;
}

// CGameTriggerCondition_VARIABLE_SINGLE::dtor
CGameTriggerCondition_VARIABLE_SINGLE::~CGameTriggerCondition_VARIABLE_SINGLE()
{
    CGameTriggerCondition::Clear();
    m_pVariable = NULL;
    m_strSign.clear();
    m_nValue = 0;
}

// CGameTriggerCondition_VARIABLE_SINGLE::vf01
void CGameTriggerCondition_VARIABLE_SINGLE::Clear()
{
    CGameTriggerCondition::Clear();
    m_pVariable = NULL;
    m_strSign.clear();
    m_nValue = 0;
}

// CGameTriggerCondition_VARIABLE_SINGLE::vf04
void CGameTriggerCondition_VARIABLE_SINGLE::Release()
{
    PoolObject_Release(this, "CGameTriggerCondition_VARIABLE_SINGLE");
}

// ---------------------------------------------------------------------------------------------
// Chunk 111: the slots 5 (Init) of the leaf conditions, the slots 3 of MONSTER_LEVEL_KILL /
// VARIABLE_SINGLE / USER_LEVEL and the sign test. The parameters are looked up with the map's
// operator[] (sub_692490, which inserts a NULL entry for a missing name).

namespace
{

// The sign kinds of SIGN_SELECT (sub_691F50).
enum
{
    TRIGGER_SIGN_LEFT_BIG           = 1,
    TRIGGER_SIGN_RIGHT_BIG          = 2,
    TRIGGER_SIGN_EQUAL              = 3,
    TRIGGER_SIGN_NOT_EQUAL          = 4,
    TRIGGER_SIGN_LEFT_BIG_EQUAL     = 5,
    TRIGGER_SIGN_RIGHT_BIG_EQUAL    = 6
};

// sub_691F50 (__cdecl sign text): "SIGN_LEFT_BIG" 1, "SIGN_RIGHT_BIG" 2, "SIGN_EQUAL" 3,
// "SIGN_NOT_EQUAL" 4, "SIGN_LEFT_BIG_EQUAL" 5, "SIGN_RIGHT_BIG_EQUAL" 6 (CompareStringA 0x400,
// flags 0; the first four inlined, the last two through Util_StrCompareLocale); another text
// asserts: 0.
int TriggerSign_GetKind(const std::string& strSign)
{
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_LEFT_BIG"))
        return TRIGGER_SIGN_LEFT_BIG;
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_RIGHT_BIG"))
        return TRIGGER_SIGN_RIGHT_BIG;
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_EQUAL"))
        return TRIGGER_SIGN_EQUAL;
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_NOT_EQUAL"))
        return TRIGGER_SIGN_NOT_EQUAL;
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_LEFT_BIG_EQUAL"))
        return TRIGGER_SIGN_LEFT_BIG_EQUAL;
    if (!Util_StrCompareLocale(strSign.c_str(), "SIGN_RIGHT_BIG_EQUAL"))
        return TRIGGER_SIGN_RIGHT_BIG_EQUAL;
    BSAssertFail();
    return 0;
}

// sub_6920B0 (sign in eax, left in edi, right in esi): the signed compare of the sign kind.
// Another kind asserts; the binary then returns the assert's eax (FALSE here).
BOOL TriggerSign_Test(const std::string& strSign, int nLeft, int nRight)
{
    switch (TriggerSign_GetKind(strSign))
    {
    case TRIGGER_SIGN_LEFT_BIG:
        return nLeft > nRight;
    case TRIGGER_SIGN_RIGHT_BIG:
        return nLeft < nRight;
    case TRIGGER_SIGN_EQUAL:
        return nLeft == nRight;
    case TRIGGER_SIGN_NOT_EQUAL:
        return nLeft != nRight;
    case TRIGGER_SIGN_LEFT_BIG_EQUAL:
        return nLeft >= nRight;
    case TRIGGER_SIGN_RIGHT_BIG_EQUAL:
        return nLeft <= nRight;
    default:
        BSAssertFail();
        return FALSE;
    }
}

}  // namespace

// CGameTriggerCondition_MONSTER_HIVE_KILL::vf05: HIVE_MONSTER_SELECT (the hive ID); a missing
// or non-INT32 parameter is asserted: 0.
int CGameTriggerCondition_MONSTER_HIVE_KILL::Init(const RefTriggerCondition* pRef,
                                                 CGameTrigger* pTrigger)
{
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pHive = m_mapParam[std::string("HIVE_MONSTER_SELECT", 0x13)];
    if (!pHive || !pHive->GetInt((int*)&m_dwHiveID))
    {
        BSAssertFail();
        return 0;
    }
    return 1;
}

// CGameTriggerCondition_MONSTER_RARITY_KILL::vf05: NUM_INPUT (the rarity); a missing or
// non-INT32 parameter is asserted: 0.
int CGameTriggerCondition_MONSTER_RARITY_KILL::Init(const RefTriggerCondition* pRef,
                                                   CGameTrigger* pTrigger)
{
    // The binary runs the base's set-up twice (the first result ignored); the second LoadParams
    // found every name in the map already and leaked its parameter copies.
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pRarity = m_mapParam[std::string("NUM_INPUT", 9)];
    int nRarity;
    if (!pRarity || !pRarity->GetInt(&nRarity))
    {
        BSAssertFail();
        return 0;
    }
    m_byRarity = (BYTE)nRarity;
    return 1;
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::vf05: SIGN_SELECT and NUM_INPUT (the level). A
// missing parameter or a non-INT32 level is asserted: 0; a non-STRING sign is 0 without one.
int CGameTriggerCondition_MONSTER_LEVEL_KILL::Init(const RefTriggerCondition* pRef,
                                                  CGameTrigger* pTrigger)
{
    // As MONSTER_RARITY_KILL, the base's set-up runs once (twice in the binary).
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pSign = m_mapParam[std::string("SIGN_SELECT", 0xB)];
    CGameTriggerParam* pLevel = m_mapParam[std::string("NUM_INPUT", 9)];
    if (pSign && pLevel)
    {
        if (!pSign->GetString(&m_strSign))
            return 0;
        int nLevel;
        if (pLevel->GetInt(&nLevel))
        {
            m_byLevel = (BYTE)nLevel;
            return 1;
        }
    }
    BSAssertFail();
    return 0;
}

// CGameTriggerCondition_MONSTER_LEVEL_KILL::vf03: for the event 1-4-1 the argument's world /
// layer DWORD (twice; 0x00010001 before), the game ID of the killed object and a BYTE (into
// the first local); a living object (slot 10) whose level (slot 73) passes the sign against
// m_byLevel answers m_dwOnTrue, else m_dwOnFalse.
DWORD CGameTriggerCondition_MONSTER_LEVEL_KILL::Test(const DWORD* pdwType, CGameEventArg* pArg)
{
    if (!TriggerEvent_IsMonsterKill(pdwType))
        return m_dwOnFalse;
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwGameID;
    pArg->Read(&dwGameID, 4);
    pArg->Read(&dwWorldLayer, 1);
    CGObj* pObj = GetSingleton_CGame()->FindObject(dwGameID);
    if (pObj && pObj->IsMonster())
    {
        int nLevel = m_byLevel;
        if (TriggerSign_Test(m_strSign, pObj->GetLevel(), nLevel))
            return m_dwOnTrue;
    }
    return m_dwOnFalse;
}

// CGameTriggerCondition_VARIABLE_SINGLE::vf05: VARIABLE_SELECT (the name of a variable of the
// trigger's _RefTriggerVariable rows), SIGN_SELECT, NUM_INPUT. The variable of the row's
// CodeName128 and Type in the trigger's world / layer is kept (CGameWorldMgr::
// FindTriggerVariable). A missing parameter or a non-STRING name is asserted: 0; no trigger,
// no row, no variable or a wrong sign / value type: 0.
int CGameTriggerCondition_VARIABLE_SINGLE::Init(const RefTriggerCondition* pRef,
                                               CGameTrigger* pTrigger)
{
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pVariable = m_mapParam[std::string("VARIABLE_SELECT", 0xF)];
    CGameTriggerParam* pSign = m_mapParam[std::string("SIGN_SELECT", 0xB)];
    CGameTriggerParam* pValue = m_mapParam[std::string("NUM_INPUT", 9)];
    if (!pVariable || !pSign || !pValue)
    {
        BSAssertFail();
        return 0;
    }
    std::string strName;
    if (!pVariable->GetString(&strName))
    {
        BSAssertFail();
        return 0;
    }
    CGameTrigger* pOwner = m_pTrigger;
    if (!pOwner)
        return 0;
    RefTriggerVariable* pRow = GetSingleton_CGameReferenceData()
                                   ->FindTriggerVariable(pOwner->m_nRefTriggerID, strName);
    if (!pRow)
        return 0;
    m_pVariable = GetSingleton_CGameWorldMgr()->FindTriggerVariable(
        m_pTrigger->m_dwWorldLayer, &pRow->CodeName128, &pRow->Type,
        (DWORD)m_pTrigger->m_nRefTriggerID);
    if (!m_pVariable)
        return 0;
    if (pSign->GetString(&m_strSign) && pValue->GetInt(&m_nValue))
        return 1;
    return 0;
}

// CGameTriggerCondition_VARIABLE_SINGLE::vf03: two DWORDs of the argument (not used); the
// variable's value against m_nValue with the sign (m_pVariable is not checked for NULL).
DWORD CGameTriggerCondition_VARIABLE_SINGLE::Test(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwUnused;
    pArg->Read(&dwUnused, 4);
    if (TriggerSign_Test(m_strSign, m_pVariable->m_nValue, m_nValue))
        return m_dwOnTrue;
    return m_dwOnFalse;
}

// CGameTriggerCondition_USER_LEVEL::vf05: SIGN_SELECT and NUM_INPUT (the level). A missing
// parameter is asserted: 0; a wrong type: 0.
int CGameTriggerCondition_USER_LEVEL::Init(const RefTriggerCondition* pRef,
                                          CGameTrigger* pTrigger)
{
    if (!CGameTriggerCondition::Init(pRef, pTrigger))
        return 0;
    CGameTriggerParam* pSign = m_mapParam[std::string("SIGN_SELECT", 0xB)];
    CGameTriggerParam* pLevel = m_mapParam[std::string("NUM_INPUT", 9)];
    if (!pSign || !pLevel)
    {
        BSAssertFail();
        return 0;
    }
    if (!pSign->GetString(&m_strSign))
        return 0;
    return pLevel->GetInt(&m_nLevel) != 0;
}

// CGameTriggerCondition_USER_LEVEL::vf03: the world / layer DWORD (1 / 1 before) and the JID
// of the argument; the player of the JID (CGame::FindPCByJID) whose level (slot 73) passes the
// sign against m_nLevel answers m_dwOnTrue, else m_dwOnFalse.
DWORD CGameTriggerCondition_USER_LEVEL::Test(const DWORD* /*pdwType*/, CGameEventArg* pArg)
{
    DWORD dwWorldLayer = MAKELONG(1, 1);
    pArg->Read(&dwWorldLayer, 4);
    DWORD dwJID;
    pArg->Read(&dwJID, 4);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC && TriggerSign_Test(m_strSign, pPC->GetLevel(), m_nLevel))
        return m_dwOnTrue;
    return m_dwOnFalse;
}

// ---------------------------------------------------------------------------------------------
// The pools of the leaves (LINKGAP pass). Each dynamic initializer constructs its pool without
// an init function, 500 per block, and names it (the immediate of its SetName instance, read
// from the exe); the atexit destructor follows each initializer.
CChunkAllocatorST<CGameTriggerCondition_POSITION_EVENTZONE_IN> CGameTriggerCondition_POSITION_EVENTZONE_IN::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_POSITION_EVENTZONE_IN");                 // 0xD166F0, initializer 0x6926D0
CChunkAllocatorST<CGameTriggerCondition_POSITION_EVENTZONE_OUT> CGameTriggerCondition_POSITION_EVENTZONE_OUT::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_POSITION_EVENTZONE_OUT");                // 0xD16750, initializer 0x692950
CChunkAllocatorST<CGameTriggerCondition_MONSTER_KILL> CGameTriggerCondition_MONSTER_KILL::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_MONSTER_KILL");                          // 0xD167B0, initializer 0x692BD0
CChunkAllocatorST<CGameTriggerCondition_MONSTER_HIVE_KILL> CGameTriggerCondition_MONSTER_HIVE_KILL::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_MONSTER_HIVE_KILL");                     // 0xD16810, initializer 0x692E50
CChunkAllocatorST<CGameTriggerCondition_MONSTER_RARITY_KILL> CGameTriggerCondition_MONSTER_RARITY_KILL::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_MONSTER_RARITY_KILL");                   // 0xD16870, initializer 0x6930D0
CChunkAllocatorST<CGameTriggerCondition_MONSTER_LEVEL_KILL> CGameTriggerCondition_MONSTER_LEVEL_KILL::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_MONSTER_LEVEL_KILL");                    // 0xD168D0, initializer 0x693350
CChunkAllocatorST<CGameTriggerCondition_VARIABLE_SINGLE> CGameTriggerCondition_VARIABLE_SINGLE::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_VARIABLE_SINGLE");                       // 0xD16930, initializer 0x6935D0
CChunkAllocatorST<CGameTriggerCondition_USER_LEVEL> CGameTriggerCondition_USER_LEVEL::s_Pool(NULL, 0, 500,
    "CGameTriggerCondition_USER_LEVEL");                            // 0xD16990, initializer 0x693850
