#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/ParamKeeper.h"

#include "BSLib/BSDebug.h"
#include "BSNet/NetEngineLog.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjChar.h"

// The parameter definitions (0xC64110): ID, minimum, maximum, base value, neutral value.
const PARAM_DEF g_aParamDef[] =
{
    {      0,          1,        140,     0,     0 },
    {      1,          0,    9999999,     0,     0 },
    {      2,          0,    9999999,     0,     0 },
    {      3,          0, 2100000000,     0,     0 },
    {      4,          0, 2100000000,     0,     0 },
    {      5,          0,    9999999,     0,     0 },
    {      6,          0,    9999999,     0,     0 },
    {      7,          0,      10000,     0,     0 },
    {      8,          0,      10000,     0,     0 },
    {      9,          0,      65535,     0,     0 },
    {     11,          0,      65535,     0,     0 },
    {     10,          0,        100,     0,     0 },
    {     12,          0,        100,     0,     0 },
    {     13,          0,    9999999,     0,     0 },
    {     14,          0,    9999999,     0,     0 },
    {     15,          0,    9999999,     0,     0 },
    {     16,          0,    9999999,     0,     0 },
    {     17,          0,    9999999,     0,     0 },
    {     18,          0,    9999999,     0,     0 },
    {     19,          0,    9999999,     0,     0 },
    {     20,          0,    9999999,     0,     0 },
    {     21,          0,    9999999,     0,     0 },
    {     22,          0,    9999999,     0,     0 },
    {     23,          0,    9999999,     0,    -1 },
    {     24,          0,    9999999,     0,    -1 },
    {     25,          0,        100,     0,     0 },
    {     26,          0,        100,     0,     0 },
    {     27,          0,        100,     0,     0 },
    {     28,          0,        100,     0,     0 },
    {     29,          0,        100,     0,     0 },
    {     30,          0,        100,     0,     0 },
    {     31,          0,        100,     0,     0 },
    {     32,          0,        100,     0,     0 },
    {     33,          0,    9999999,     0,     0 },
    {     34,          0,       1000,   100,     0 },
    {     35,          0,       1000,   100,     0 },
    {     36,          0,       1000,   100,     0 },
    {     37,          0,       1000,   100,     0 },
    {     38,          0,       1000,     0,     0 },
    {     39,          0,       1000,     0,     0 },
    {     40,          0,       1000,     0,     0 },
    {     41,          0,       1000,     0,     0 },
    {     42,          0,       1000,     0,     0 },
    {     43,          0,       1000,     0,     0 },
    {     44,          0,       1000,     0,     0 },
    {     45,          0,       1000,     0,     0 },
    {     46,          0,       1000,     0,     0 },
    {     47,          0,       1000,     0,     0 },
    {     48,          0,       1000,     0,     0 },
    {     49,          0,       1000,     0,     0 },
    {     58,          0,       1000,     0,    -1 },
    {     59,          0,       1000,     0,    -1 },
    {     50,          0,       1000,   100,    -1 },
    {     51,          0,       1000,   100,    -1 },
    {     52,          0,    9999999,     0,     0 },
    {     53,          0,    9999999,     0,     0 },
    {     54,          0,    9999999,     0,     0 },
    {     55,          0,    9999999,     0,     0 },
    {     56,          0,        100,     0,    -1 },
    {     57,          0,        100,     0,    -1 },
    {    128,          0,       1000,     0,     0 },
    {    129,          0,       1000,     0,     0 },
    {    130,          0,       1000,     0,     0 },
    {    131,          0,       1000,     0,     0 },
    {    132,          0,        100,     0,     0 },
    {    133,          0,        100,     0,     0 },
    {    134,          0,        100,     0,     0 },
    {    135,          0,        100,     0,     0 },
    {    136,          0,        100,     0,     0 },
    {    137,          0,        100,     0,     0 },
    {    138,          0,        100,     0,     0 },
    {    139,          0,        100,     0,     0 },
    {    140,          0,       1000,   100,     0 },
    {    141,          0,        100,     0,     0 },
    {    143,          0,        100,     0,     0 },
    {    144,          0,        100,     0,     0 },
    {    170,          0,        100,     0,     0 },
    {    171,          0,        100,     0,     0 },
    {    145,          0,    9999999,     0,     0 },
    {    146,          0,    9999999,     0,     0 },
    {    147,          0,    9999999,     0,     0 },
    {    148,          0,    9999999,     0,     0 },
    {    149,          0,    9999999,     0,     0 },
    {    150,          0,    9999999,     0,     0 },
    {    169,          0,        100,     0,    -1 },
    {    256,          0,       1000,     0,    -1 },
    {    257,          0,       1000,     0,    -1 },
    {     60,          0,    9999999,     0,     0 },
    {    258,          0,       1000,     0,    -1 },
    {    172,          0,        100,     0,     0 },
    {    173,          0,        100,     0,     0 },
    {    174,          0,        100,     0,     0 },
    {    175,          0,        100,     0,     0 },
    {    176,          0,        100,     0,     0 },
    {    177,          0,        100,     0,     0 },
    {    178,          0,        100,     0,     0 },
    {    179,          0,        100,     0,     0 },
    {    180,          0,        100,     0,     0 },
    {    181,          0,        100,     0,     0 },
    {    182,          0,        100,     0,     0 },
    {    189,          0,        100,     0,     0 },
    {    190,          0,     999999,     0,     0 },
    {    191,          0,     999999,     0,     0 },
    {    192,          0,     999999,     0,     0 },
    {    193,          0,     999999,     0,     0 },
    {    183,          0,        100,     0,     0 },
    {    184,          0,       1000,     0,     0 },
    {    185,          0,    9999999,     0,     0 },
    {    186,          0,       1000,     0,     0 },
    {    202,          0,       1000,     0,     0 },
    {    187,          0,        100,     0,     0 },
    {    188,          0,        100,     0,     0 },
    {    259,          0,        100,     0,     0 },
    {    194,          0,        100,     0,     0 },
    {    195,          0,        100,     0,     0 },
    {    196,          0,        100,     0,     0 },
    {    197,          0,        100,     0,     0 },
    {    198,          0,        100,     0,     0 },
    {    199,          0,        100,     0,     0 },
    {    200,          0,        100,     0,     0 },
    { 0xFFFF,          0,          0,     0,     0 },
};

ParamDefMap g_mapParamDef;

CChunkAllocatorST<CParamElementCategory> CParamElementCategory::s_Pool(NULL, 0, 500,
                                                                       "CParamElementCategory");

CChunkAllocatorST<CParam> CParam::s_Pool(NULL, 0, 500, "CParam");

// sub_4B3960 (InitializeGame): the definitions by ID; a repeated ID keeps the first.
void GameInit_ParamDefs()
{
    for (const PARAM_DEF* pDef = g_aParamDef; pDef->wID != 0xFFFF; ++pDef)
        g_mapParamDef.insert(ParamDefMap::value_type(pDef->wID, pDef));
}

// ---------------------------------------------------------------------------------------------
// CParamKeeper

CParamKeeper::CParamKeeper()
{
    memset(m_apParam, 0, sizeof(m_apParam));
}

void CParamKeeper::Reset()
{
    for (ParamList::iterator it = m_listParam.begin(); it != m_listParam.end(); ++it)
    {
        CParam* pParam = *it;
        m_apParam[pParam->m_wID] = NULL;
        pParam->Reset();
        CParam::Destroy(&pParam);
    }
    m_listParam.clear();
    m_bDirty = 0;
    m_pOwner = NULL;
}

void CParamKeeper::Set(WORD wID, int nKind, DWORD_PTR dwKey, float fValue)
{
    GetParam(wID);
    m_apParam[wID]->SetModifier(nKind, dwKey, fValue);
    m_bDirty = 1;
}

void CParamKeeper::Link(WORD wID, WORD wTargetID, int nKind)
{
    GetParam(wID);
    GetParam(wTargetID);
    m_apParam[wID]->AddLink(m_apParam[wTargetID], nKind);
}

void CParamKeeper::Remove(WORD wID, DWORD_PTR dwKey)
{
    if (wID >= PARAM_ID_MAX)
        BSAssertFail();
    if (!m_apParam[wID])
        BSAssertFail();
    BYTE bRemoved = m_apParam[wID]->Remove(dwKey);
    if (dwKey != 6 && (wID == PARAM_ID_18 || wID == PARAM_ID_17))
    {
        if (!bRemoved)
        {
            m_bDirty = 1;
            return;
        }
        m_pOwner->UpdateSpeed();
    }
    if (bRemoved && GObj_Cast(m_pOwner)->IsPC())
        m_pOwner->SendCharStats();
    m_bDirty = 1;
}

void CParamKeeper::RemoveFromAll(DWORD_PTR dwKey)
{
    for (ParamList::iterator it = m_listParam.begin(); it != m_listParam.end(); ++it)
        (*it)->Remove(dwKey);
    m_bDirty = 1;
}

void CParamKeeper::RemoveFromAllAndNotify(DWORD_PTR dwKey)
{
    BYTE bChanged = 0;
    BYTE bChanged17 = 0;
    for (ParamList::iterator it = m_listParam.begin(); it != m_listParam.end(); ++it)
    {
        CParam* pParam = *it;
        BYTE bRemoved = pParam->Remove(dwKey);
        if (dwKey != 6 && (pParam->m_wID == PARAM_ID_17 || pParam->m_wID == PARAM_ID_18))
        {
            if (!bRemoved)
                continue;
            bChanged17 = 1;
        }
        if (bRemoved && !bChanged)
            bChanged = 1;
    }
    if (bChanged17)
        m_pOwner->UpdateSpeed();
    if (bChanged && GObj_Cast(m_pOwner)->IsPC())
        m_pOwner->SendCharStats();
    m_bDirty = 1;
}

float CParamKeeper::GetValue(WORD wID)
{
    if (wID >= PARAM_ID_MAX)
        BSAssertFail();
    GetParam(wID);
    if (!m_apParam[wID])
        BSAssertFail();
    return m_apParam[wID]->GetValue();
}

void CParamKeeper::Update()
{
    if (!m_bDirty)
        return;
    ParamList::iterator it = m_listParam.begin();
    while (it != m_listParam.end())
    {
        CParam* pParam = *it;
        if (pParam)
        {
            pParam->Calc();
            ++it;
        }
        else
        {
            LogPrintf(0x2000001, "ParamKeeper has NULL Param Entry!!! will be removed forcely.");
            it = m_listParam.erase(it);
        }
    }
    m_bDirty = 0;
}

float CParamKeeper::GetBaseModifier(WORD wID, DWORD_PTR dwKey)
{
    if (!m_apParam[wID])
        return 0.0f;
    return m_apParam[wID]->GetBaseModifier(dwKey);
}

void CParamKeeper::GetParam(WORD wID)
{
    CParam** ppSlot = &m_apParam[wID];
    if (*ppSlot)
        return;
    ParamDefMap::iterator it = g_mapParamDef.find(wID);
    if (it == g_mapParamDef.end())
    {
        BSAssertFail();
        return;
    }
    CParam* pParam = CParam::Create();
    if (!pParam)
    {
        LogPrintf(0x2000001, "failed to alloc CParam!!! maybe insufficient system resource!!! "
                             "plz check current memory status!!!");
        BSAssertFail();
        return;
    }
    m_listParam.push_back(pParam);
    *ppSlot = pParam;
    const PARAM_DEF* pDef = it->second;
    pParam->Init(wID, (float)pDef->nMin, (float)pDef->nMax, (float)pDef->nBase,
                 (float)pDef->nNeutral);
}

float CGObjChar::GetRefParam(DWORD dwID)
{
    // CGObjChar +0x1EC
    return (&m_Param)->GetValue((WORD)dwID);
}

