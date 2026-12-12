#include "SR_GameServer/GameTime.h"

#include "BSLib/Util/TimeSpan.h"
#include "BSNet/Msg.h"

#include <stdlib.h>
#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerConfig.h"          // ServerConfig_FindExtraValue
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ShardInfo.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"
#include <winsock2.h>
#include <windows.h>
#include <math.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <string>
#include <vector>
#include "SR_GameServer/GameExtern.h"
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObj.h"              // CReferenceData::FindFortressID
#include "SR_GameServer/InstanceCOS.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"

// The lookups of the game server's reference data (CReferenceData, GS121) that the game
// uses: the maps are reached by their offsets until the class is ported.

namespace
{

// The percent value of a setting as a rate (the int is divided as a double).
inline void ReadPercent(const char* pszName, float& fValue)
{
    const char* pszValue = GameConfig_GetValue(pszName);
    if (pszValue)
        fValue = (float)((double)atol(pszValue) / 100.0);
}

// The rates that are logged: below 1.0 they become 1.0 ("system default"), from the limit on
// the limit; exactly 1.0 is logged as the default too.
void LoadLoggedRate(const char* pszName, float& fValue, float fLimit, const char* pszLog,
                    const char* pszDefaultLog)
{
    ReadPercent(pszName, fValue);
    if (fValue < 1.0f)
    {
        fValue = 1.0f;
        LogPrintf(0x1000000, pszDefaultLog);
        return;
    }
    if (fValue >= fLimit)
        fValue = fLimit;
    else if (fValue == 1.0f)
    {
        LogPrintf(0x1000000, pszDefaultLog);
        return;
    }
    LogPrintf(0x1000000, pszLog, (int)(fValue * 100.0));
}

// The rates that are only clamped to 1.0 .. fLimit.
void LoadClampedRate(const char* pszName, float& fValue, float fLimit)
{
    ReadPercent(pszName, fValue);
    if (fValue < 1.0f)
        fValue = 1.0f;
    else if (fValue >= fLimit)
        fValue = fLimit;
}

typedef std::map<DWORD, const BYTE*> RefByIDMap;

typedef stdext::hash_map<std::string, const BYTE*> RefByNameMap;

// The parameters of the world references: group name -> parameter record (RefGameWorldConfig:
// name +0x20, value +0x3C, type +0x58, std::string each; the original reads their buffers at
// +0x24 / +0x40 / +0x5C).
typedef std::multimap<std::string, const BYTE*> RefParamMap;

inline const std::string& RefParam_Name(const BYTE* pParam)
{
    return ((const RefGameWorldConfig*)pParam)->ValueCodeName128;
}

inline const std::string& RefParam_Value(const BYTE* pParam)
{
    return ((const RefGameWorldConfig*)pParam)->Value;
}

inline const std::string& RefParam_Type(const BYTE* pParam)
{
    return ((const RefGameWorldConfig*)pParam)->Type;
}

// CompareStringA(0x400, 0) == CSTR_EQUAL, the length of psz2 taken first.
inline BOOL IsSameString(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

// The body of sub_425370 / sub_4256B0: the first parameter of the group with the name and the
// type; NULL when there is none.
const BYTE* FindParam(RefParamMap& params, const std::string& strGroup,
                      const std::string& strName, const char* pszType)
{
    RefParamMap::iterator itEnd = params.upper_bound(strGroup);
    for (RefParamMap::iterator it = params.lower_bound(strGroup); it != itEnd; ++it)
    {
        const BYTE* pParam = it->second;
        if (IsSameString(RefParam_Name(pParam).c_str(), strName.c_str())
            && IsSameString(RefParam_Type(pParam).c_str(), pszType))
            return pParam;
    }
    return NULL;
}

inline const BYTE* FindByID(RefByIDMap& map, DWORD dwID)
{
    RefByIDMap::iterator it = map.find(dwID);
    if (it == map.end())
        return NULL;
    return it->second;
}

}  // namespace

// sub_4252B0 / sub_425370
BOOL CReferenceData::GetParamFloat(const char* pszName, const BYTE* pParams, float* pfValue)
{
    std::string strName(pszName);
    const BYTE* pParam = FindParam(reinterpret_cast<RefParamMap&>(m_mapGameWorldConfig),
                                   *(const std::string*)pParams, strName, "FLOAT32");
    if (!pParam)
        return FALSE;
    *pfValue = (float)atof(RefParam_Value(pParam).c_str());
    return TRUE;
}

// sub_4255F0 / sub_4256B0
BOOL CReferenceData::GetParamInt(const char* pszName, const BYTE* pParams, int* pnValue)
{
    std::string strName(pszName);
    const BYTE* pParam = FindParam(reinterpret_cast<RefParamMap&>(m_mapGameWorldConfig),
                                   *(const std::string*)pParams, strName, "INT32");
    if (!pParam)
        return FALSE;
    *pnValue = atol(RefParam_Value(pParam).c_str());
    return TRUE;
}

// sub_4257E0 (the map +0x92C)
const BYTE* CReferenceData::FindWorldRef(DWORD dwWorldID)
{
    return FindByID(reinterpret_cast<RefByIDMap&>(m_mapGameWorld), dwWorldID);
}

// sub_425CD0 (the map +0xD0)
const BYTE* CReferenceData::Find0D0(DWORD dwID)
{
    return FindByID(reinterpret_cast<RefByIDMap&>(m_mapEventZone), dwID);
}

// sub_425E30 (the map +0xC3C)
const BYTE* CReferenceData::FindWorld(WORD wWorldID)
{
    return FindByID(reinterpret_cast<RefByIDMap&>(m_mapGameWorldBindGameWorldGroup), wWorldID);
}

// sub_425E10
DWORD CReferenceData::GetWorldRefID(WORD wWorldID)
{
    const BYTE* pWorld = FindWorld(wWorldID);
    if (!pWorld)
        return 0;
    return (DWORD)((const RefTriggerBind*)pWorld)->ID2;
}

// sub_426690: the members in their order, then the three counters.
CharData::CharData()
{
    m_pRecord = NULL;
    m_dw4C = 0;
    m_dwSummonerGameID = 0;
}

// CharData::dtor (0x426570): the call of slot 2 is direct, as in any destructor.
CharData::~CharData()
{
    CharData::Release();
}

// CharData::vf01 (0x426440)
void CharData::Clear()
{
    m_pRecord = NULL;
    m_vecInventorySlot.clear();
    m_listItem.clear();
    m_vecAvatarSlot.clear();
    m_listAvatarItem.clear();
    m_dw4C = 0;
    m_dwSummonerGameID = 0;
    m_listTimedJob.clear();
    m_listBindingOption.clear();
    m_listRentItemInfo.clear();
}

// CharData::vf03 (0x424810)
BOOL CharData::IsEmpty()
{
    return m_pRecord == NULL && m_vecInventorySlot.empty() && m_listItem.empty() && m_listBindingOption.empty();
}

// sub_426760
const BYTE* CReferenceData::FindObjByCodeName(const std::string& strCodeName)
{
    RefObjByCodeNameHashMap::iterator it = m_hashRefObjByCodeName.find(strCodeName);
    if (it == m_hashRefObjByCodeName.end())
        return NULL;
    return (const BYTE*)it->second;
}

float   g_fExpRatio = 0.0f;

float   g_fExpRatio2 = 0.0f;

float   g_fDropItemRatio = 0.0f;

float   g_fDropGoldAmountCoef = 0.0f;

float   g_fHwanGainFactor = 0.0f;

float   g_fMonsterAggroLinkDecreaseRatio = 0.0f;

int     g_bFormulaDebugMessage = 0;

int     g_bDisplayWindowUpdate = 0;

WORD    g_wGiantMonsterSpawnRatio = 0;

float   g_fPCSpeedRatio = 0.0f;

int     g_bGObjCountEnabled = 0;

DWORD   g_dwC82544 = 0;

int     g_bWinterEvent2009 = 0;

float   g_fServerEventExpBonus = 0.0f;

float   g_fServerEventSPBonus = 0.0f;

DWORD   g_bEnableScheduleJobLogFatal = 0;

// sub_426B00: the map at 0xD6780C is g_ServerGlobals.mapExtra (block 0xD67550 + 0x2BC), the
// keys of the SR_GameServer block of server.cfg.
const char* GameConfig_GetValue(const char* pszName)
{
    return ServerConfig_FindExtraValue(pszName);
}

// sub_427050
void GameConfig_LoadRates()
{
    g_fExpRatio = 1.0f;
    g_fExpRatio2 = 1.0f;
    g_fDropItemRatio = 1.0f;
    g_fDropGoldAmountCoef = 1.0f;
    g_fHwanGainFactor = 100.0f;
    g_bGObjCountEnabled = 1;
    g_bDisplayWindowUpdate = 0;
    g_wGiantMonsterSpawnRatio = 14;
    g_fPCSpeedRatio = 1.0f;
    g_dwC82544 = 0;
    g_bWinterEvent2009 = 0;
    g_fMonsterAggroLinkDecreaseRatio = 0.5f;
    SYSTEMTIME time;
    GetLocalTime(&time);

    ReadPercent("MONSTER_AGGRO_LINK_DECREASE_RATIO", g_fMonsterAggroLinkDecreaseRatio);
    LoadLoggedRate("ExpRatio", g_fExpRatio, 2.5f, "Individual Exp Gain Ratio: %d",
                   "Individual Exp Gain Ratio: system default");
    LoadLoggedRate("ExpRatioParty", g_fExpRatio2, 2.5f, "Party Exp Gain Ratio: %d",
                   "Party Exp Gain Ratio: system default");
    LoadLoggedRate("DropItemRatio", g_fDropItemRatio, 3.0f, "Item Drop Ratio: %d",
                   "Item Drop Ratio: system default");
    LoadLoggedRate("DropGoldAmountCoef", g_fDropGoldAmountCoef, 2.5f,
                   "Gold Drop Amount Factor: %d", "Gold Drop Amount Factor: system default");
    LoadClampedRate("HwanGainFactor", g_fHwanGainFactor, 10.0f);

    const char* pszValue = GameConfig_GetValue("ShowFormulaDetail");
    if (pszValue)
        g_bFormulaDebugMessage = atol(pszValue) == 1;
    pszValue = GameConfig_GetValue("ShowGameServerDisplay");
    if (pszValue)
        g_bDisplayWindowUpdate = atol(pszValue) == 1;
    LoadClampedRate("PCSpeedRatio", g_fPCSpeedRatio, 3.0f);
    pszValue = GameConfig_GetValue("GiantMonster_SpawnRatio");
    if (pszValue)
        g_wGiantMonsterSpawnRatio = (WORD)(int)((double)atol(pszValue) / 100.0);
    if (!g_wGiantMonsterSpawnRatio)
        g_wGiantMonsterSpawnRatio = 14;

    pszValue = GameConfig_GetValue("WINTER_EVENT_2009");
    if (pszValue)
    {
        if (CompareNoCase(pszValue, "EVENT_ON") == CSTR_EQUAL)
        {
            g_bWinterEvent2009 = 1;
            LogPrintf(0x2000000, "WINTER EVENT 2009 START");
        }
        else
        {
            LogPrintf(0x2000000, "WINTER EVENT 2009 STOP");
        }
    }
    else
    {
        LogPrintf(0x2000000, "There is no %s info !!! is it ok?", "WINTER_EVENT_2009");
    }

    g_fServerEventSPBonus = 0.0f;
    g_fServerEventExpBonus = 0.0f;
    pszValue = GameConfig_GetValue("EnableScheduleJobLogFatal");
    if (pszValue)
        g_bEnableScheduleJobLogFatal = atol(pszValue) >= 1;
    char* pszFee = (char*)GameConfig_GetValue("SET_FEE_RATE");
    if (pszFee)
    {
        if (!g_pOpenMarketMgr)
            BSAssertFail();
        g_pOpenMarketMgr->SetSetFeeRates(pszFee);
    }
    pszFee = (char*)GameConfig_GetValue("SELL_FEE_RATE");
    if (pszFee)
    {
        if (!g_pOpenMarketMgr)
            BSAssertFail();
        g_pOpenMarketMgr->SetSellFeeRates(pszFee);
    }
}

// sub_426410
BOOL sShardInfo::IsBattleArenaEnabled() const
{
    return bBattleArenaRandom || bBattleArenaParty || bBattleArenaGuild || bBattleArenaJob;
}

// sub_427630
CGameTime::CGameTime()
{
    m_wDay = 0;
    m_byHour = 0;
    m_byMinute = 0;
    m_dwUpdateTick = 0;
    m_dwStartTick = 0;
    m_dwLastTick = 0;
    m_dwRate = 0;
    m_dwWrapCount = 0;
    m_qwBaseSeconds = 0;
}

// GetTickCount_wrap_3 (0x427660)
INT_PTR CGameTime::Start()
{
    m_dwStartTick = GetTickCount();
    m_dwLastTick = 0;
    m_dwWrapCount = 0;
    m_qwBaseSeconds = 0;
    m_dwRate = 30;
    return TRUE;
}

// sub_427690: the base is computed in 32 bits and sign-extended.
BOOL CGameTime::SetTime(WORD wDay, BYTE byHour, BYTE byMinute)
{
    m_dwStartTick = GetTickCount();
    m_dwLastTick = 0;
    m_dwWrapCount = 0;
    int nSeconds = 60 * (byMinute + 60 * (byHour + 24 * wDay));
    m_qwBaseSeconds = (unsigned __int64)(__int64)nSeconds;
    m_dwRate = 30;
    return TRUE;
}

// GetTickCount_wrap_4 (0x4276E0)
void CGameTime::Restart()
{
    DWORD dwNow = GetTickCount();
    if (m_dwStartTick == dwNow)
    {
        if (m_dwLastTick != 0 && m_dwLastTick < m_dwStartTick)
        {
            ++m_dwWrapCount;
            m_dwLastTick = dwNow;
            return;
        }
    }
    else if (m_dwStartTick > dwNow && m_dwLastTick != 0 && m_dwLastTick >= m_dwStartTick)
    {
        dwNow += 0xFFFFFFFF - m_dwLastTick;
        ++m_dwWrapCount;
    }
    m_dwLastTick = dwNow;
}

// sub_427720
void CGameTime::Advance()
{
    DWORD dwNow = GetTickCount();
    DWORD dwSeconds;
    if (m_dwWrapCount != 0)
    {
        if (dwNow == m_dwStartTick && m_dwLastTick < m_dwStartTick)
            dwSeconds = (0xFFFFFFFF / GetTicksPerSecond()) * m_dwWrapCount;
        else if (dwNow > m_dwStartTick)
            dwSeconds = (dwNow - m_dwStartTick) / GetTicksPerSecond()
                        + (0xFFFFFFFF / GetTicksPerSecond()) * m_dwWrapCount;
        else
            dwSeconds = (dwNow - m_dwLastTick - m_dwStartTick - 1) / GetTicksPerSecond()
                        + (0xFFFFFFFF / GetTicksPerSecond()) * m_dwWrapCount;
    }
    else
    {
        if (dwNow == m_dwStartTick && m_dwLastTick < m_dwStartTick)
            dwSeconds = 0xFFFFFFFF / GetTicksPerSecond();
        else if (dwNow >= m_dwStartTick)
            dwSeconds = (dwNow - m_dwStartTick) / GetTicksPerSecond();
        else
            dwSeconds = (dwNow - m_dwLastTick - m_dwStartTick - 1) / GetTicksPerSecond();
    }
    unsigned __int64 qwSeconds = (unsigned __int64)dwSeconds + m_qwBaseSeconds;
    m_byMinute = (BYTE)(qwSeconds / 60 % 60);
    m_byHour = (BYTE)(qwSeconds / 3600 % 24);
    m_wDay = (WORD)(qwSeconds / 86400);
    m_dwUpdateTick = GetTickCount();
}

// Util_StrCmpNoCase (0x426C40; LINKGAP pass: the ledger's "already" pointed at SR_ShardManager's
// copy 0x41C0B0 in ShardData.cpp, which the game server does not link; the bytes are the same):
// 0 when the strings are equal ignoring case (locale 0x400, flags 0x10001).
int Util_StrCmpNoCase(const char* psz1, const char* psz2)
{
    int nLen2 = lstrlenA(psz2);
    int nLen1 = lstrlenA(psz1);
    return CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE, psz1, nLen1,
                          psz2, nLen2) - CSTR_EQUAL;
}

// sub_4F8240
void CGameTime::WriteToMsg(CMsg* pMsg) const
{
    pMsg->WriteBytes(&m_wDay, 2);
    pMsg->WriteBytes(&m_byHour, 1);
    pMsg->WriteBytes(&m_byMinute, 1);
}
