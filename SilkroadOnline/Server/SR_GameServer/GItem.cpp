#include "SR_GameServer/GItem.h"

#include <math.h>
#include <stdlib.h>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSLib/Util/TimeSpan.h"           // CDateTime
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/TradeMgr.h"

#include <string.h>
#include <strsafe.h>
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/WorldLayerObjContainer.h"

// The texts of an item for the logs (LogBuilder): CGItem::GetText (sub_4909F0) and
// CGItem::AppendText (sub_491BD0). The magic parameters are named by the parameter code of their
// option descriptor (a multi-character constant: 'str' is 0x737472).

// sub_492480 (__stdcall): the options of the list that belong to the item (nItemDBID is its
// ID64) move to the record.
void CGItem::TakeBindingOptions(CInstanceItem::BindingOptionList* pList)
{
    if (pList->empty())
        return;
    __int64 nID64 = GetID64();
    CInstanceItem::BindingOptionList::iterator it = pList->begin();
    while (it != pList->end())
    {
        CInstanceBindingOptionWithItem* pOption = *it;
        if (nID64 != pOption->nItemDBID)
        {
            ++it;
            continue;
        }
        BYTE byType = pOption->GetOptType();
        if (!byType)
        {
            BSAssertFail();
            LogPrintf(0x2000000, "Invalid bind option type value is used!! (%d)", 0);
        }
        GetRecord()->AddBindingOption(byType, pOption);
        it = pList->erase(it);
    }
}

// ---------------------------------------------------------------------------------------------
// Stacks and rent

// Util_StrCompareLocale (0x426F30, pszA in edi, pszB in esi): 0 when the strings are equal.
static inline int Util_StrCompareLocale(const char* pszA, const char* pszB)
{
    int nLenB = lstrlenA(pszB);
    int nLenA = lstrlenA(pszA);
    return CompareStringA(0x400, 0, pszA, nLenA, pszB, nLenB) - 2;
}

// ---------------------------------------------------------------------------------------------
// The magic parameters

static inline RefMagicOptTables& GameRef_GetMagicOpt()
{
    return GetSingleton_CGameReferenceData()->m_MagicOpt;
}

// The MagParamNum of the record; above 12 it is logged and asserted (and used).
BYTE CInstanceItem::GetMagParamNumChecked()
{
    BYTE byNum = this->MagParamNum;
    if (byNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
        BSAssertFail();
    }
    return byNum;
}

namespace
{

// ---------------------------------------------------------------------------------------------
// The rent period of an item (CInstanceRentItemInfo, ServerCommon/InstanceRecords.h)


// The CDateTime of a record time (the year sign-extended, the rest unsigned).
CDateTime RentTime_ToDateTime(const TIMESTAMP_STRUCT& ts)
{
    return CDateTime((short)ts.year, (WORD)ts.month, (WORD)ts.day, (WORD)ts.hour,
                     (WORD)ts.minute, (WORD)ts.second);
}

// The argument of the text of a magic parameter.
enum
{
    MAGTEXT_VALUE,              // the high DWORD of the parameter
    MAGTEXT_VALUE_MINUS_1,      // the high DWORD - 1
    MAGTEXT_VALUE_OR_MLEVEL,    // the high DWORD, the MLevel of the option when it is 0
    MAGTEXT_DESC10,             // the DWORD +0x10 of the descriptor
    MAGTEXT_DESC14_VALUE,       // the DWORD +0x14 of the descriptor, then the high DWORD
    MAGTEXT_NONE,
};

struct ITEM_MAGTEXT
{
    DWORD       dwCode;
    const char* pszFormat;
    BYTE        byArg;          // MAGTEXT_*
    BYTE        bCheck;         // a failed format is asserted
};

// sub_4909F0 (StringCchPrintfA results not checked).
const ITEM_MAGTEXT s_aGetText[] =
{
    { 0x7265696E, "reinforce +%d%%",        MAGTEXT_DESC10,             0 },    // 'rein'
    { 0x73747261, "AVT str +%d",            MAGTEXT_VALUE,              0 },    // 'stra'
    { 0x7374726A, "3job str +%d",           MAGTEXT_VALUE,              0 },    // 'strj'
    { 0x6E726570, "unreparable",            MAGTEXT_NONE,               0 },    // 'nrep'
    { 0x6D707267, "AVT mprg +%d%%",         MAGTEXT_VALUE,              0 },    // 'mprg'
    { 0x6D646961, "AVT mdia +%d%%",         MAGTEXT_VALUE,              0 },    // 'mdia'
    { 0x696E746A, "3job int +%d",           MAGTEXT_VALUE,              0 },    // 'intj'
    { 0x6C756361, "AVT luck +%d%%",         MAGTEXT_VALUE,              0 },    // 'luca'
    { 0x696E7461, "AVT int +%d",            MAGTEXT_VALUE,              0 },    // 'inta'
    { 0x68707267, "AVT hprg +%d%%",         MAGTEXT_VALUE,              0 },    // 'hprg'
    { 0x64727561, "AVT drua +%d%%",         MAGTEXT_VALUE,              0 },    // 'drua'
    { 0x00737472, "str +%d",                MAGTEXT_VALUE_OR_MLEVEL,    0 },    // 'str'
    { 0x64617261, "AVT dara +%d%%",         MAGTEXT_VALUE,              0 },    // 'dara'
    { 0x006D7061, "AVT mp +%d",             MAGTEXT_VALUE,              0 },    // 'mpa'
    { 0x00696E74, "int +%d",                MAGTEXT_VALUE_OR_MLEVEL,    0 },    // 'int'
    { 0x00687261, "AVT hr +%d%%",           MAGTEXT_VALUE,              0 },    // 'hra'
    { 0x00657261, "AVT er +%d%%",           MAGTEXT_VALUE,              0 },    // 'era'
    { 0x00687061, "AVT hp +%d",             MAGTEXT_VALUE,              0 },    // 'hpa'
    { 0x64757261, "dec-dura %d%%",          MAGTEXT_VALUE,              0 },    // 'dura'
    { 0x00726570, "rep: %d",                MAGTEXT_VALUE_MINUS_1,      0 },    // 'rep'
    { 0x61737472, "astr +%d",               MAGTEXT_VALUE,              0 },    // 'astr'
    { 0x61746861, "atha: %d",               MAGTEXT_VALUE,              0 },    // 'atha'
    { 0x00637269, "critical +%d",           MAGTEXT_VALUE,              0 },    // 'cri'
    { 0x00007A62, "anti-zombie +%d%%",      MAGTEXT_VALUE,              0 },    // 'zb'
    { 0x00617065, "ape: %d",                MAGTEXT_VALUE,              0 },    // 'ape'
    { 0x00627269, "block rate +%d",         MAGTEXT_VALUE,              0 },    // 'bri'
    { 0x00007073, "anti-toxin +%d%%",       MAGTEXT_VALUE,              0 },    // 'ps'
    { 0x00006870, "hp +%d%%",               MAGTEXT_VALUE,              0 },    // 'hp'
    { 0x00006872, "hr +%d%%",               MAGTEXT_VALUE,              0 },    // 'hr'
    { 0x00006D70, "mp +%d",                 MAGTEXT_VALUE,              0 },    // 'mp'
    { 0x0000667A, "anti-frost +%d%%",       MAGTEXT_VALUE,              0 },    // 'fz'
    { 0x00006275, "anti-burn +%d%%",        MAGTEXT_VALUE,              0 },    // 'bu'
    { 0x00006572, "er +%d%%",               MAGTEXT_VALUE,              0 },    // 'er'
    { 0x00006573, "anti-eshock +%d%%",      MAGTEXT_VALUE,              0 },    // 'es'
    { 0x72646969, "resist disease +%d%%",   MAGTEXT_VALUE,              0 },    // 'rdii'
    { 0x696E7476, "avatar int +%d",         MAGTEXT_VALUE,              0 },    // 'intv'
    { 0x6C75636B, "luck: %d",               MAGTEXT_VALUE,              0 },    // 'luck'
    { 0x72637369, "resist csmp +%d%%",      MAGTEXT_VALUE,              0 },    // 'rcsi'
    { 0x68706D70, "regen hpmp +%d%%",       MAGTEXT_VALUE,              0 },    // 'hpmp'
    { 0x64757275, "duru +%d%%",             MAGTEXT_VALUE,              0 },    // 'duru'
    { 0x6576626C, "evbl +%d%%",             MAGTEXT_VALUE,              0 },    // 'evbl'
    { 0x65766372, "evcr +%d%%",             MAGTEXT_VALUE,              0 },    // 'evcr'
    { 0x736F6C69, "solid: %d",              MAGTEXT_VALUE,              0 },    // 'soli'
    { 0x72666569, "resist fear +%d%%",      MAGTEXT_VALUE,              0 },    // 'rfei'
    { 0x72736C69, "resist sleep +%d%%",     MAGTEXT_VALUE,              0 },    // 'rsli'
    { 0x72737469, "resist stun +%d%%",      MAGTEXT_VALUE,              0 },    // 'rsti'
    { 0x73747276, "avatar str +%d",         MAGTEXT_VALUE,              0 },    // 'strv'
    { 0x756D7075, "NASRUN umpc +%d%%",      MAGTEXT_VALUE,              0 },    // 'umpu'
};

// sub_491BD0 (the entries with bCheck assert a failed format).
const ITEM_MAGTEXT s_aAppendText[] =
{
    { 0x72736C69, "resist sleep +%d%%",     MAGTEXT_VALUE,              1 },    // 'rsli'
    { 0x7265696E, "reinforce +%d%%",        MAGTEXT_DESC10,             1 },    // 'rein'
    { 0x72666569, "resist fear +%d%%",      MAGTEXT_VALUE,              1 },    // 'rfei'
    { 0x72646969, "resist disease +%d%%",   MAGTEXT_VALUE,              1 },    // 'rdii'
    { 0x6E726570, "unreparable",            MAGTEXT_NONE,               1 },    // 'nrep'
    { 0x72637369, "resist csmp +%d%%",      MAGTEXT_VALUE,              1 },    // 'rcsi'
    { 0x756D7075, "NASRUN umdc +%d%%",      MAGTEXT_VALUE,              1 },    // 'umpu'
    { 0x73747261, "Ava str +%d",            MAGTEXT_VALUE,              1 },    // 'stra'
    { 0x72737469, "resist stun +%d%%",      MAGTEXT_VALUE,              1 },    // 'rsti'
    { 0x736F6C69, "solid(%d%%): %d",        MAGTEXT_DESC14_VALUE,       0 },    // 'soli'
    { 0x6D707267, "Ava mprg +%d%%",         MAGTEXT_VALUE,              1 },    // 'mprg'
    { 0x68706D70, "regen hpmp +%d%%",       MAGTEXT_VALUE,              1 },    // 'hpmp'
    { 0x6576626C, "evbl +%d%%",             MAGTEXT_VALUE,              1 },    // 'evbl'
    { 0x65766372, "evcr +%d%%",             MAGTEXT_VALUE,              1 },    // 'evcr'
    { 0x64757275, "duru +%d%%",             MAGTEXT_VALUE,              1 },    // 'duru'
    { 0x64727561, "Ava daru +%d%%",         MAGTEXT_VALUE,              1 },    // 'drua'
    { 0x64757261, "flaw -%d%%",             MAGTEXT_VALUE,              1 },    // 'dura'
    { 0x6D646961, "Ava mdia +%d%%",         MAGTEXT_VALUE,              1 },    // 'mdia'
    { 0x6C75636B, "luck(%d%%): %d",         MAGTEXT_DESC14_VALUE,       0 },    // 'luck'
    { 0x68707267, "Ava hprg +%d%%",         MAGTEXT_VALUE,              1 },    // 'hprg'
    { 0x696E7461, "Ava int +%d",            MAGTEXT_VALUE,              1 },    // 'inta'
    { 0x64617261, "Ava dara +%d%%",         MAGTEXT_VALUE,              1 },    // 'dara'
    { 0x006D7061, "Ava mp +%d",             MAGTEXT_VALUE,              1 },    // 'mpa'
    { 0x00687261, "Ava hr +%d%%",           MAGTEXT_VALUE,              1 },    // 'hra'
    { 0x00696E74, "int +%d",                MAGTEXT_VALUE_OR_MLEVEL,    0 },    // 'int'
    { 0x00687061, "Ava hp +%d",             MAGTEXT_VALUE,              1 },    // 'hpa'
    { 0x00637269, "critical +%d",           MAGTEXT_VALUE,              1 },    // 'cri'
    { 0x00657261, "Ava er +%d%%",           MAGTEXT_VALUE,              1 },    // 'era'
    { 0x61746861, "atha(%d%%): %d",         MAGTEXT_DESC14_VALUE,       0 },    // 'atha'
    { 0x61737472, "astr +%d",               MAGTEXT_VALUE,              1 },    // 'astr'
    { 0x00726570, "rep: %d,",               MAGTEXT_VALUE_MINUS_1,      0 },    // 'rep'
    { 0x00737472, "str +%d",                MAGTEXT_VALUE_OR_MLEVEL,    0 },    // 'str'
    { 0x00627269, "block rate +%d",         MAGTEXT_VALUE,              1 },    // 'bri'
    { 0x00006872, "hr +%d%%",               MAGTEXT_VALUE,              1 },    // 'hr'
    { 0x0000667A, "anti-frostbite +%d%%",   MAGTEXT_VALUE,              1 },    // 'fz'
    { 0x00006870, "hp +%d",                 MAGTEXT_VALUE,              1 },    // 'hp'
    { 0x00006573, "anti-eshock +%d%%",      MAGTEXT_VALUE,              1 },    // 'es'
    { 0x00006275, "anti-burn +%d%%",        MAGTEXT_VALUE,              1 },    // 'bu'
    { 0x00006572, "er +%d%%",               MAGTEXT_VALUE,              1 },    // 'er'
    { 0x00007A62, "anti-zombie +%d%%",      MAGTEXT_VALUE,              1 },    // 'zb'
    { 0x00006D70, "mp +%d",                 MAGTEXT_VALUE,              1 },    // 'mp'
    { 0x00007073, "anti-toxin +%d%%",       MAGTEXT_VALUE,              1 },    // 'ps'
    { 0x00617065, "ape(%d%%): %d,",         MAGTEXT_DESC14_VALUE,       0 },    // 'ape'
};

const ITEM_MAGTEXT* MagText_Find(const ITEM_MAGTEXT* pTable, int nCount, DWORD dwCode)
{
    for (int i = 0; i < nCount; ++i)
    {
        if (pTable[i].dwCode == dwCode)
            return &pTable[i];
    }
    return NULL;
}

// The text of the entry into the buffer; the StringCchPrintfA result.
HRESULT MagText_Format(char* pszBuffer, size_t cchBuffer, const ITEM_MAGTEXT* pText,
                       const mfunc_desc* pDesc, DWORD dwValue, DWORD dwMLevel)
{
    const mfunc_single_range* pRange = (const mfunc_single_range*)pDesc;
    switch (pText->byArg)
    {
    case MAGTEXT_VALUE_MINUS_1:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat, dwValue - 1);
    case MAGTEXT_VALUE_OR_MLEVEL:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat,
                                dwValue ? dwValue : dwMLevel);
    case MAGTEXT_DESC10:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat, pRange->m_dwMin);
    case MAGTEXT_DESC14_VALUE:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat, pRange->m_dwMax, dwValue);
    case MAGTEXT_NONE:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat);
    default:
        return StringCchPrintfA(pszBuffer, cchBuffer, pText->pszFormat, dwValue);
    }
}

// The bracketed list of the magic parameters ("[a, b]"); a parameter without an option is left
// out (and gets no separator). bGetText: the texts of sub_4909F0 (an unknown code is asserted),
// otherwise the ones of sub_491BD0.
void MagText_Build(CInstanceItem* pRecord, BOOL bGetText, char* pszBuffer, size_t cchBuffer,
                   std::string& strParams)
{
    strParams.assign("[");
    int nNum = pRecord->MagParamNum;
    for (int i = 0; i < nNum; ++i)
    {
        unsigned __int64 nParam = pRecord->MagParam[i];
        pszBuffer[0] = 0;
        DWORD dwValue = (DWORD)(nParam >> 32);
        DWORD dwMLevel = 0;
        mfunc_desc* pDesc = GetSingleton_CGameReferenceData()
                                ->m_MagicOpt.FindMagicOption((WORD)nParam, &dwMLevel);
        if (!pDesc)
            continue;
        DWORD dwCode = pDesc->m_dwCode;
        if (bGetText)
        {
            const ITEM_MAGTEXT* pText =
                MagText_Find(s_aGetText, sizeof(s_aGetText) / sizeof(s_aGetText[0]), dwCode);
            if (pText)
            {
                MagText_Format(pszBuffer, cchBuffer, pText, pDesc, dwValue, dwMLevel);
            }
            else
            {
                StringCchPrintfA(pszBuffer, cchBuffer, "unknown magic opt!!![%d]", dwCode);
                BSAssertFail();
            }
        }
        else
        {
            const ITEM_MAGTEXT* pText = MagText_Find(
                s_aAppendText, sizeof(s_aAppendText) / sizeof(s_aAppendText[0]), dwCode);
            if (pText)
            {
                if (MagText_Format(pszBuffer, cchBuffer, pText, pDesc, dwValue, dwMLevel) &&
                    pText->bCheck)
                {
                    BSAssertFail();
                }
            }
            else
            {
                StringCchPrintfA(pszBuffer, cchBuffer, "unknown bless[%d]", dwCode);
            }
        }
        strParams.append(pszBuffer, strlen(pszBuffer));
        if (i < nNum - 1)
            strParams.append(", ", 2);
    }
    strParams.append("]", 1);
}

void String_AppendIfAny(std::string* pstrTo, const std::string& str)
{
    if (str.size())
        pstrTo->append(str, 0, std::string::npos);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// CGItem

BS_IMPLEMENT_RUNTIME_CLASS(CGItem, NULL, NULL, &CGObj::classCGObj)

CGItem::CGItem()
{
    m_byLifeState = 0;
    m_by18D = 0;
    m_pLifeState = &m_byLifeState;
}

CGItem::~CGItem()
{
}

void CGItem::Reset()
{
    CGObj::Reset();
    m_fPickOwnerTime = 0.0f;
    m_pOwner = NULL;
    m_dwPickOwnerJID = 0;
    m_dwOwnerID = 0;
    m_dwItemLock = 0;
    m_nID64 = 0;
    m_nSerial = 0;
}

BOOL CGItem::EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                        DWORD dwFlag)
{
    GetSingleton_CMap();
    CMap::FitPlace(&place2, &dwWorldRegion, 1, place);
    if (!CGObj::EnterWorld(dwWorldRegion, place, place2, f, dwFlag))
        return FALSE;
    m_fLifeStateTime = 0.0f;
    GetSingleton_CGame()->AddItem(this);
    return TRUE;
}

void CGItem::Update(float fElapsed)
{
    if (m_pOwner)
        BSAssertFail();
    if (GetLifeState() != 2)
        BSAssertFail();
    if (m_dwPickOwnerJID && m_dwPickOwnerJID != (DWORD)-1)
    {
        m_fPickOwnerTime = m_fPickOwnerTime + fElapsed;
        if (m_fPickOwnerTime >= 30.0)
            ReleasePickOwner();
    }
    CGObj::Update(fElapsed);
}

BOOL CGItem::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord, DWORD_PTR dwArg4,
                        DWORD_PTR dwArg5)
{
    if (!CGObj::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5))
        return FALSE;
    m_nID64 = static_cast<CInstanceItem*>(pRecord)->ID64;
    if (dwArg5)
        TakeBindingOptions((CInstanceItem::BindingOptionList*)dwArg5);
    return TRUE;
}

void CGItem::Release()
{
    GetRecord()->ReleaseBindingOptions();
    GetRecord()->ReleaseRentInfo();
    CGObj::Release();
    m_strDropper.clear();
    m_byLifeState = 0;
    m_by18D = 0;
}

void CGItem::LeaveWorld()
{
    GetSingleton_CGame()->RemoveItem(this);
    CGObj::LeaveWorld();
}

// The ID64 the item had goes to m_nID64; the record is set without a dirty group.
void CGItem::SetID64(__int64 nID64)
{
    CInstanceItem* pRecord = GetRecord();
    m_nID64 = pRecord->ID64;
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->ID64, nID64, 0);
}

__int64 CGItem::GetID64()
{
    return GetRecord()->ID64;
}

// 0x490210 (CGItem slot 226 is the same code)
void CGObj::Despawn()
{
    SetLifeState(2, 0xFF, 0.0f);
}

BYTE CGItem::SetSpawnLifeState()
{
    return SetLifeState(2, 0xFF, 0.0f);
}

void CGItem::WriteStateToStream(CByteStream* pStream, int nMode)
{
    CGObj::WriteStateToStream(pStream, nMode);
    if (nMode == 2 && !m_pOwner)
    {
        BYTE byHasPickOwner = m_dwPickOwnerJID != 0;
        pStream->Write<BYTE>(byHasPickOwner);
        if (byHasPickOwner == 1)
            pStream->Write<DWORD>(m_dwPickOwnerJID);
        pStream->Write<BYTE>(GetRarityFlags());
    }
}

void CGItem::WriteToStream(CByteStream* pStream, int nMode)
{
    switch (nMode)
    {
    case 1:
        if (!m_pOwner)
            BSAssertFail();
        m_pRecord->Write(pStream, 1);
        break;
    case 2:
        m_pRecord->Write(pStream, 2);
        if (!m_pOwner)
            WriteStateToStream(pStream, 2);
        break;
    case 4:
        if (m_pOwner)
            BSAssertFail();
        m_pRecord->Write(pStream, 4);
        break;
    default:
        BSAssertFail();
        break;
    }
}

// sub_4909F0 (item in ecx; kind, string pushed; DB_Insert_Skill, sub_4781C0). byKind: 1 the
// name, 2 the IDs, 4 the count, 8 the options.
void CGItem::GetText(BYTE byKind, std::string* pstrText)
{
    pstrText->clear();
    const RefObjCommonRow* pRef = m_pRecord->m_pRefObj;
    if (!pRef)
        return;
    char szText[0x800];
    memset(szText, 0, sizeof(szText));
    std::string strName;
    std::string strIDs;
    std::string strCount;
    std::string strDetail;

    szText[0] = 0;
    if (byKind & 1)
    {
        if (StringCchPrintfA(szText, 0x800, "[%s]", pRef->ObjName128.c_str()))
            BSAssertFail();
        strName.assign(szText, strlen(szText));
    }
    szText[0] = 0;
    if (byKind & 2)
    {
        if (StringCchPrintfA(szText, 0x800, "[DBID: %I64d, RefID: %d]", GetRecord()->ID64,
                             GetRecord()->RefItemID))
        {
            BSAssertFail();
        }
        strIDs.assign(szText, strlen(szText));
    }
    szText[0] = 0;
    if (byKind & 4)
    {
        HRESULT hr;
        if (IsExpendables())
        {
            if (IsGold())
                hr = StringCchPrintfA(szText, 0x800, " [Amount: %d]", GetRecord()->Data);
            else
                hr = StringCchPrintfA(szText, 0x800, " [Count:%d]", GetRecord()->Data);
        }
        else if (IsEquip())
        {
            hr = StringCchPrintfA(szText, 0x800, " [Dur: %d/%d]", GetRecord()->Data,
                                  (DWORD)((const CGItemEquip*)this)->m_nMaxDurability);
        }
        else if (IsContainerSummonerItem() == 1)
        {
            hr = StringCchPrintfA(szText, 0x800, " [Assigned COS: %d]",
                                  GetRecord()->Data);
        }
        else
        {
            strcpy_s(szText, 0x800, " [?]");
            hr = S_OK;
        }
        if (hr)
            BSAssertFail();
        strCount.assign(szText, strlen(szText));
    }

    szText[0] = 0;
    if (IsEquip() && (byKind & 8))
    {
        std::string strGender;
        std::string strOpt;
        std::string strVar;
        std::string strParams;
        BYTE byGender = static_cast<const RefObjItem*>(pRef)->ReqGender;
        if (byGender == 1)
            strGender.assign("[M] ");
        else if (byGender == 0)
            strGender.assign("[F] ");
        if (GetOptLevel(TRUE, 0))
        {
            BYTE byOptLevel = GetOptLevel(TRUE, 0);
            if (StringCchPrintfA(szText, 0x800, "[Opt: +%d] ", byOptLevel))
                BSAssertFail();
            strOpt.assign(szText);
        }
        if (GetRecord()->Variance)
        {
            if (StringCchPrintfA(szText, 0x800, "[Var: %I64d] ", GetRecord()->Variance))
                BSAssertFail();
            strVar.assign(szText);
        }
        if (GetRecord()->MagParamNum)
            MagText_Build(GetRecord(), TRUE, szText, 0x800, strParams);
        String_AppendIfAny(&strDetail, strGender);
        String_AppendIfAny(&strDetail, strOpt);
        String_AppendIfAny(&strDetail, strVar);
        String_AppendIfAny(&strDetail, strParams);
    }
    else if (IsTypeID_3_3_14_2())
    {
        if (byKind & 8)
        {
            CInstanceItem* pRecord = GetRecord();
            BYTE byNum = pRecord->MagParamNum;
            StringCchPrintfA(szText, 0x800, "^^%d^^", (DWORD)pRecord->MagParam[0]);
            strDetail.append(szText, strlen(szText));
            StringCchPrintfA(szText, 0x800, " ^^%d^^", (DWORD)GetRecord()->MagParam[1]);
            strDetail.append(szText, strlen(szText));
            for (int i = 2; i < byNum; ++i)
            {
                // ",%I64d" (the binary's "%i64d" is %i followed by "64d", without the high DWORD).
                StringCchPrintfA(szText, 0x800, ",%I64d", GetRecord()->MagParam[i]);
                strDetail.append(szText, strlen(szText));
            }
        }
    }

    String_AppendIfAny(pstrText, strName);
    String_AppendIfAny(pstrText, strIDs);
    String_AppendIfAny(pstrText, strCount);
    String_AppendIfAny(pstrText, strDetail);
}

WORD CGItem::DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3)
{
    BSAssertFail();
    return 2;
}

void CGItem::UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    BSAssertFail();
}

void CGItem::UsePotion(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3)
{
    BSAssertFail();
}

void CGItem::UseMiscItem(CMsg* pMsg, WORD* pwResult, int* pnUsed, DWORD_PTR dwArg4)
{
    BSAssertFail();
}

// 1 when the item is used up (gold, or merged into the picker's stack in the slot) and ends; 0
// when it goes to the picker. An item that is not on the ground returns 1 at once.
int CGItem::PickUp(BYTE bySlot, CGObjChar* pPicker)
{
    if (GetLifeState() != 2)
        return 1;
    int nUsed = 0;
    if (IsGold() == 1)
    {
        if (GetID64() || bySlot != 0xFE)
            BSAssertFail();
        if (GObj_Cast(pPicker)->IsPC() == 1)
            static_cast<CGObjPC*>(pPicker)->AddGold(GetRecord()->Data);
        nUsed = 1;
    }
    else if (IsExpendables() == 1)
    {
        CGItem* pStack = pPicker->GetInventoryItem(bySlot);
        if (pStack)
        {
            if (!pStack->GetRecord()->ID64)
                BSAssertFail();
            int nCount = 0;
            if (pStack->GetMergeCount(this, &nCount) == 1)
            {
                if (nCount < GetStockCount())
                    BSAssertFail();
                pStack->AddStockCount(nCount);
            }
            else
            {
                BSAssertFail();
            }
            nUsed = 1;
        }
    }
    if (!m_pRegion)
        BSAssertFail();
    if (nUsed == 1)
    {
        SetOwner(NULL);
        SetLifeState(3, 0xFF, 0.0f);
    }
    else
    {
        SetOwner(GObj_Cast(pPicker));
        SetLifeState(0, 0xFF, 0.0f);
    }
    GetSingleton_CGame()->RemoveItem(this);
    LeaveWorld();
    return nUsed;
}

// The item lands 8 .. 20 away from the position in a random direction (a monster owner by its
// class: 3 / 8 10 .. 30, 4 10 .. 40, 5 20 .. 100); when it cannot enter there, it enters at the
// position itself.
int CGItem::DropToGround(DWORD dwWorldRegion, DWORD_PTR dwPlace00, DWORD_PTR dwPlace04,
                         WORD wRegionID,
                         float x, float y, float z, DWORD dwFlag)
{
    float fMin = 8.0f;
    float fMax = 20.0f;
    m_WorldContext.m_dw0C = dwPlace04;
    m_WorldContext.m_wRegionID = wRegionID;
    m_WorldContext.m_fX = x;
    m_WorldContext.m_fY = y;
    m_WorldContext.m_fZ = z;
    m_WorldContext.m_dw08 = 0;
    if (m_pOwner && m_pOwner->IsMonster() == 1)
    {
        switch (m_pOwner->GetMonsterClass())
        {
        case 3:
        case 8:
            fMin = 10.0f;
            fMax = 30.0f;
            break;
        case 4:
            fMin = 10.0f;
            fMax = 40.0f;
            break;
        case 5:
            fMin = 20.0f;
            fMax = 100.0f;
            break;
        default:
            fMin = 8.0f;
            fMax = 20.0f;
            break;
        }
    }
    float fAngle = (float)((float)(rand() / 32767.0) * 6.283185482025146 + 0.0);
    float fRandom = (float)(rand() / 32767.0);
    float fDistance = fMin + (fMax - fMin) * fRandom;
    float fDX = (float)cos(fAngle) * fDistance;
    float fDZ = (float)sin(fAngle) * fDistance;
    SetID64(0);
    x = x + fDX;
    z = z + fDZ;

    if (m_pOwner)
    {
        if (m_pOwner->IsCOS() && !((CGObjCOS*)m_pOwner)->m_pOwner)
            m_strDropper.assign("unknown pc", 10);
        else
            m_strDropper.assign(m_pOwner->GetCharName());
    }
    else
    {
        m_strDropper.assign("unknown", 7);
    }
    SetOwner(NULL);

    // The place is the stored one; the second place gets the offset position.
    GOBJ_PLACE place = *(GOBJ_PLACE*)&m_WorldContext.m_dw08;
    GOBJ_PLACE place2 = place;
    place2.dw00 = dwPlace00;
    place2.dw04 = dwPlace04;
    place2.wRegionID = wRegionID;
    place2.x = x;
    place2.y = y;
    place2.z = z;
    float fDir = (float)((float)(rand() / 32767.0) * 6.283185482025146 + 0.0);
    int nResult = EnterWorld(dwWorldRegion, place, place2, fDir, dwFlag);
    if (nResult)
        return nResult;

    place = *(GOBJ_PLACE*)&m_WorldContext.m_dw08;
    place2 = place;
    fDir = (float)((float)(rand() / 32767.0) * 6.283185482025146 + 0.0);
    return EnterWorld(dwWorldRegion, place, place2, fDir, dwFlag);
}

CGItem* CGItem::SplitStack(int nCount)
{
    BSAssertFail();
    return NULL;
}

int CGItem::DecStockCount(int nCount)
{
    BSAssertFail();
    return 1;
}

__int64 CGItem::GetSerial()
{
    return GetRecord()->Serial64;
}

void CGItem::SetSerial(__int64 nSerial)
{
    CInstanceItem* pRecord = GetRecord();
    m_nSerial = pRecord->Serial64;
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->Serial64, nSerial, 0);
}

void CGItem::SetOwner(CGObj* pOwner)
{
    m_pOwner = pOwner;
    if (pOwner)
        m_dwOwnerID = pOwner->m_dwGameID;
}

// sub_491BD0 (string in ecx, item pushed; DB_Insert_Skill): the gender, OptLevel, Variance and
// magic parameters of an equipment (by the reference object of its RefItemID).
void CGItem::AppendText(std::string* pstrText)
{
    const RefObjCommonRow* pRef = (const RefObjCommonRow*)(const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(GetRecord()->RefItemID);
    if (!pRef)
        return;
    WORD wTypeID = pRef->TypeID;
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0xC || (wTypeID & 0x60) != 0x20)
        return;
    std::string strGender;
    std::string strOpt;
    std::string strVar;
    std::string strParams;
    char szText[0x400];
    BYTE byGender = static_cast<const RefObjItem*>(pRef)->ReqGender;
    if (byGender == 1)
        strGender.assign("[M] ", 4);
    else if (byGender == 0)
        strGender.assign("[F] ");
    CInstanceItem* pRecord = GetRecord();
    if (pRecord->OptLevel)
    {
        szText[0] = 0;
        if (StringCchPrintfA(szText, 0x400, "[OptLvl: +%d] ", pRecord->OptLevel))
            BSAssertFail();
        strOpt.assign(szText, strlen(szText));
    }
    if (GetRecord()->Variance)
    {
        szText[0] = 0;
        if (StringCchPrintfA(szText, 0x400, "[Var: %I64d] ", GetRecord()->Variance))
            BSAssertFail();
        strVar.assign(szText, strlen(szText));
    }
    if (GetRecord()->MagParamNum)
        MagText_Build(GetRecord(), FALSE, szText, 0x400, strParams);
    pstrText->append(strGender, 0, std::string::npos);
    pstrText->append(strOpt, 0, std::string::npos);
    pstrText->append(strVar, 0, std::string::npos);
    pstrText->append(strParams, 0, std::string::npos);
}

BOOL CGItem::IsRentItem()
{
    return GetRentType() != 0;
}

// The original tests slot 49 (CanTrade) first.
void CGItem::ReleasePickOwner()
{
    if (!CanTrade() || !m_dwPickOwnerJID)
        return;
    m_dwPickOwnerJID = 0;
    CMsg* pMsg = GameMsg_Alloc(0x304D);
    pMsg->WriteBytes(&m_dwGameID, 4);
    SendToRegion((CGObjChar*)this, pMsg);
}

BYTE CGItem::GetRarityFlags()
{
    BYTE byRarity = m_pRecord->m_pRefObj->Rarity;
    if (HasMagParam() == 1 && !(byRarity & 2))
        byRarity |= 1;
    return byRarity;
}

// ---------------------------------------------------------------------------------------------
// The item slot calls of the other parts

BOOL CGItem::GetMergeCount(CGItem* pSrc, int* pnCount)
{
    *pnCount = 0;
    if (!pSrc || !this)
        return FALSE;
    if (pSrc->IsExpendables() != 1 || IsExpendables() != 1)
        return FALSE;
    if (pSrc->GetRefObjID() != GetRefObjID())
        return FALSE;
    if (GetStockCount() >= GetMaxStack())
        return FALSE;
    if (pSrc->IsSpecialty() &&
        Util_StrCompareLocale(pSrc->GetRecord()->CreaterName.c_str(),
                              GetRecord()->CreaterName.c_str()))
    {
        return FALSE;
    }
    WORD wTypeID;
    if (TypeID_Is3_3_13_15(GetTID(&wTypeID)) &&
        (((const RefObjItem*)m_pRecord->m_pRefObj)->Params[5].Param & 2))
    {
        return FALSE;
    }
    int nSrcRent = pSrc->GetRentType();
    int nDestRent = GetRentType();
    if (nSrcRent != nDestRent || (nSrcRent & 2) ||
        (nSrcRent == 1 && !IsSameRent(pSrc)))
    {
        return FALSE;
    }
    int nSrcCount = pSrc->GetStockCount();
    int nDestCount = GetStockCount();
    int nCount = GetMaxStack() - nDestCount;
    *pnCount = nCount;
    if (nCount > nSrcCount)
        nCount = nSrcCount;
    *pnCount = nCount;
    return TRUE;
}

int CGItem::GetRentType()
{
    return GetRecord()->GetRentType();
}

BOOL CGItem::IsSameRent(CGItem* pOther)
{
    if (!this)
        return FALSE;
    return pOther->GetRecord()->IsSameRent(GetRecord());
}

// sub_492680
int CGItem::GetRentState()
{
    return GetRecord()->CheckRentPeriod();
}

BYTE CGItem::AttachRentInfo(CInstanceRentItemInfo* pRentInfo)
{
    return GetRecord()->AttachRentInfo(pRentInfo);
}

WORD* TypeID_Make(WORD* pwOut, BYTE byTypeID1, WORD wTypeID4, BYTE byTypeID3, BYTE byBionic,
                  BYTE byTypeID2)
{
    DWORD dw = (byTypeID3 & 0xF) | ((DWORD)wTypeID4 << 4);
    dw = (dw << 2) | (byTypeID2 & 3);
    dw = (dw << 3) | (byTypeID1 & 7);
    dw = (dw << 1) | (byBionic & 1);
    *pwOut = (WORD)(dw << 1);
    return pwOut;
}

mfunc_desc* CGItem::GetMagParamAt(int nIndex, WORD* pwID, WORD* pwHigh, DWORD* pdwValue)
{
    if (nIndex < 0)
        return NULL;
    BYTE byNum = GetRecord()->GetMagParamNumChecked();
    if (nIndex >= byNum)
        return NULL;
    *pwID = 0;
    *pwHigh = 0;
    *pdwValue = 0;
    unsigned __int64 nParam = GetRecord()->MagParam[nIndex];
    *pdwValue = (DWORD)(nParam >> 32);
    *pwID = (WORD)nParam;
    *pwHigh = (WORD)((DWORD)nParam >> 16);
    return GameRef_GetMagicOpt().FindMagicOption(*pwID, NULL);
}

mfunc_desc* CGItem::GetMagParamDesc(int nIndex, WORD* pwHigh, DWORD* pdwValue, DWORD* pdwMLevel)
{
    if (nIndex < 0)
        return NULL;
    BYTE byNum = GetRecord()->GetMagParamNumChecked();
    if (nIndex >= byNum)
        return NULL;
    unsigned __int64 nParam = GetRecord()->MagParam[nIndex];
    *pdwValue = (DWORD)(nParam >> 32);
    *pwHigh = (WORD)((DWORD)nParam >> 16);
    return GameRef_GetMagicOpt().FindMagicOption((WORD)nParam, pdwMLevel);
}

int CGItem::FindMagParam(DWORD dwCode, WORD* pwHigh, DWORD* pdwValue, mfunc_desc** ppDesc,
                         WORD* pwID)
{
    for (int i = 0; ; ++i)
    {
        BYTE byNum = GetRecord()->GetMagParamNumChecked();
        if (i >= byNum)
        {
            *pwID = 0;
            *pwHigh = 0;
            *pdwValue = 0;
            return -1;
        }
        unsigned __int64 nParam = GetRecord()->MagParam[i];
        *pdwValue = (DWORD)(nParam >> 32);
        *pwID = (WORD)nParam;
        *pwHigh = (WORD)((DWORD)nParam >> 16);
        mfunc_desc* pDesc = GameRef_GetMagicOpt().FindMagicOption(*pwID, NULL);
        if (pDesc && pDesc->m_dwCode == dwCode)
        {
            if (ppDesc)
                *ppDesc = pDesc;
            return i;
        }
    }
}

RefMagicOptLevel* CGItem::FindMagicOptLevel3(const std::string& strName)
{
    RefMagicOptGroupByName* pGroup = GameRef_GetMagicOpt().FindMagicOptByCodeName(strName);
    if (!pGroup)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Can't find Magic [%s] option from Ref Table!", strName.c_str());
        return NULL;
    }
    RefMagicOptLevel* pLevel = MagOptEachLevel_FindByID(pGroup, 3);
    if (!pLevel)
    {
        BSAssertFail();
        LogPrintf(0x2000001, "Can't find [%s] Level [%d]  Item Magic Option!", strName.c_str(),
                  3);
        return NULL;
    }
    return pLevel;
}

BOOL CGItem::AddMagParam(DWORD dwLow, DWORD dwHigh)
{
    if (!IsEquip())
        return FALSE;
    BYTE byNum = GetRecord()->GetMagParamNumChecked();
    if (byNum >= GetMagParamCapacity())
        return FALSE;
    CInstanceItem* pRecord = GetRecord();
    pRecord->SetMagParam(byNum, ((__int64)dwHigh << 32) | dwLow);
    pRecord = GetRecord();
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->MagParamNum,
                       (BYTE)(pRecord->MagParamNum + 1), 5);
    return TRUE;
}

BOOL CGItem::SetMagParam(int nIndex, DWORD dwLow, DWORD dwHigh)
{
    if (!IsEquip() || nIndex < 0 || nIndex >= GetMagParamCapacity() ||
        nIndex >= GetMagParamNum())
    {
        return FALSE;
    }
    GetRecord()->SetMagParam(nIndex, ((__int64)dwHigh << 32) | dwLow);
    return TRUE;
}

BOOL CGItem::RemoveMagParam(int nIndex)
{
    if (!IsEquip() || nIndex < 0 || nIndex >= GetMagParamCapacity() ||
        nIndex >= GetMagParamNum())
    {
        return FALSE;
    }
    int nNum = GetMagParamNum();
    for (int i = nIndex + 1; i < nNum; ++i)
    {
        CInstanceItem* pRecord = GetRecord();
        pRecord->SetMagParam(i - 1, pRecord->MagParam[i]);
    }
    GetRecord()->SetMagParam(nNum - 1, 0);
    CInstanceItem* pRecord = GetRecord();
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->MagParamNum,
                       (BYTE)(pRecord->MagParamNum - 1), 5);
    return TRUE;
}

BOOL CGItem::IsCreatedBy(CGObjChar* pPC)
{
    if (GetRecord()->CreaterName.size() == 0)
        return FALSE;
    const char* pszCreator = GetRecord()->CreaterName.c_str();
    const char* pszName = IsSpecialty() ? GObj_Cast(pPC)->GetNickName()
                                               : GObj_Cast(pPC)->GetCharName();
    int nNameLen = lstrlenA(pszName);
    int nCreatorLen = lstrlenA(pszCreator);
    return CompareStringA(0x400, 0, pszCreator, nCreatorLen, pszName, nNameLen) == 2;
}

BYTE CGItem::GetMagParamCapacity()
{
    if (!IsEquip())
        return 0;
    CInstanceItem* pRecord = GetRecord();
    BYTE byNum = pRecord->MagParamNum;
    BYTE byMax = static_cast<RefObjItem*>(pRecord->m_pRefObj)->MaxMagicOptCount;
    if (byNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
        BSAssertFail();
    }
    BYTE byExtra = 0;
    for (int i = 0; i < byNum; ++i)
    {
        WORD wID = (WORD)GetRecord()->MagParam[i];
        DWORD dwMLevel;
        mfunc_desc* pDesc = GameRef_GetMagicOpt().FindMagicOption(wID, &dwMLevel);
        if (!pDesc)
        {
            LogPrintf(0x2000001, "Magopt ID = %d is not exist!!", wID);
            BSAssertFail();
        }
        else if (pDesc->m_dwCode == 0x64757261 /* 'dura' */ ||
                 pDesc->m_dwCode == 0x6E726570 /* 'nrep' */)
        {
            ++byExtra;
        }
    }
    BYTE byCapacity = (BYTE)(byMax + byExtra);
    if (byCapacity >= 12)
        byCapacity = 12;
    return byCapacity;
}

// The new parameter keeps only the ID of the low DWORD (the high WORD of it is dropped).
void CGItem::UseRepairCount()
{
    WORD wID = 0;
    DWORD dwValue = 0;
    WORD wHigh;
    mfunc_desc* pDesc;
    int nIndex = FindMagParam(0x726570 /* 'rep' */, &wHigh, &dwValue, &pDesc, &wID);
    if (nIndex == -1 || dwValue <= 1)
        return;
    SetMagParam(nIndex, wID, dwValue - 1);
    static_cast<CGItemEquip*>(this)->UpdateStats(0);
    std::string strQuery;
    GetRecord()->BuildUpdate(strQuery, -1);                      // sub_9742D0
    if (strQuery.size())
        AQ_BrutalQuery::Post(strQuery);
    CGObj* pOwner = m_pOwner;
    if (pOwner)
    {
        CGStorage* pInventory = ((CGObjPC*)pOwner)->GetInventory();
        BYTE bySlot = pInventory->FindItemSlotFrom(this, 0);
        if (bySlot == 0xFF)
            BSAssertFail();
        static_cast<CGObjPC*>(pOwner)->SendItemChange(pInventory, bySlot, 0x20, 0, 0);
    }
}

BOOL CGItem::CheckReqLevel(CGObjChar* pChar, WORD* pwError)
{
    *pwError = 2;
    if (!pChar)
        return FALSE;
    if (!IsItem())
        return FALSE;
    DWORD dwRequired = 0;
    DWORD dwMet = 0;
    int nNone = 0;
    for (int i = 0; i < 4; ++i)
    {
        int nType = m_pRecord->m_pRefObj->ReqLevel[i].Type;
        if (nType == -1)
        {
            ++nNone;
            continue;
        }
        const RefObjReqLevel& req = m_pRecord->m_pRefObj->ReqLevel[i];
        BYTE byLevel = req.Type >= 0 ? req.Level : 0;
        if (nType > 16)
        {
            if (nType >= 0x201 && nType <= 0x206)
            {
                dwRequired |= 2;
                if (byLevel <= pChar->m_SkillBlock.GetMasteryLevel(nType))
                    dwMet |= 2;
                continue;
            }
            if (nType == 0x301)
            {
                dwRequired |= 4;
                if (byLevel > pChar->GetHwanLevel())
                {
                    *pwError = 0x18F7;
                    return FALSE;
                }
                dwMet |= 4;
                continue;
            }
        }
        else if (nType == 16 || (nType >= 2 && nType <= 4))
        {
            continue;
        }
        else if (nType == 1)
        {
            dwRequired |= 1;
            if (byLevel <= GObj_Cast(pChar)->GetLevel())
                dwMet |= 1;
            continue;
        }
        LogPrintf(0x2000001,
                  "This Mastery Type is not exist! (DEC:%d)(Hex:%x), Item's RefObjID(%d)", nType,
                  nType, GetRefObjID());
        BSAssertFail();
        return FALSE;
    }
    if (nNone == 4)
        return TRUE;
    for (int nBit = 0; nBit < 3; ++nBit)
    {
        if (((dwRequired >> nBit) & 1) && !((dwMet >> nBit) & 1))
        {
            *pwError = 0x186C;
            return FALSE;
        }
    }
    return TRUE;
}

// sub_490390
BOOL CGItem::IsVisibleEquip()
{
    if (!IsEquip())
        return FALSE;
    if (IsAvatarItem() == 1 || IsDevilSpirit() == 1)
        return TRUE;
    int n = GetEquipSlot();
    return n < 9 && n != -1;
}

// ---------------------------------------------------------------------------------------------
// The binding options

CInstanceItem::BindingOptionList* CGItem::FindBindingOptions(BYTE byType)
{
    return GetRecord()->FindBindingOptions(byType);
}

CInstanceBindingOptionWithItem* CGItem::GetBindOption(BYTE bySlot)
{
    CInstanceBindingOptionWithItem* pOption =
        GetRecord()->FindBindingOption(bySlot);
    if (pOption)
        return pOption;
    LogPrintf(0x1000000,
              "##Invalid arguments used!![ItemDBID:%I64d][OptType:%d][idx:%d]## %s %s %d",
              GetID64(), 1, bySlot,
              "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GItem.cpp",
              "CGItem::GetBindOption", 2105);
    return NULL;
}

void CGItem::AddBindingOption(BYTE byType, CInstanceBindingOptionWithItem* pOption)
{
    GetRecord()->AddBindingOption(byType, pOption);
}

// sub_4925D0: the size of the type 1 list (the sockets).
DWORD CGItem::GetBindingOption1()
{
    CInstanceItem::BindingOptionList* pList =
        GetRecord()->FindBindingOptions(1);
    if (!pList)
        return 0;
    return (DWORD)pList->size();
}

BYTE CGItem::GetSocketState(BYTE bySlot)
{
    CInstanceItem::BindingOptionList* pList =
        GetRecord()->FindBindingOptions(1);
    if (!pList)
        return 0;
    CInstanceItem::BindingOptionList::iterator it = pList->begin();
    while (it != pList->end() && (*it)->nSlot != bySlot)
        ++it;
    if (it == pList->end())
        return 0;
    return (BYTE)(((*it)->nOptID != 0) + 1);
}

// sub_85F9B0
int CInstanceRentItemInfo::CheckPeriod()
{
    CDateTime now = CDateTime::GetCurrent();
    short nYear = (short)now.GetYear();
    WORD wMonth = (WORD)now.GetMonth();
    WORD wDay = (WORD)now.GetDay();
    WORD wHour = (WORD)now.GetHour();
    WORD wMinute = (WORD)now.GetMinute();
    WORD wSecond = (WORD)now.GetSecond();

    // Without rent type bit 0 the binary returns an uninitialised stack value when bit 1 is
    // clear too; 0 here.
    int nResult = 0;
    if ((BYTE)nRentType & 1)
    {
        CDateTime timeBegin = RentTime_ToDateTime(PeriodBeginTime);
        CDateTime timeNow(nYear, wMonth, wDay, wHour, wMinute, wSecond);
        if ((timeNow - timeBegin).m_lSpan < 0)
            return 0;
        CDateTime timeEnd = RentTime_ToDateTime(PeriodEndTime);
        CDateTime timeNow2(nYear, wMonth, wDay, wHour, wMinute, wSecond);
        if ((timeNow2 - timeEnd).m_lSpan >= 0)
            return 2;
        nResult = 1;
    }
    if ((BYTE)nRentType & 2)
    {
        CDateTime timeMeter = RentTime_ToDateTime(MeterRateTime);
        CDateTime timeNow(nYear, wMonth, wDay, wHour, wMinute, wSecond);
        return ((timeNow - timeMeter).m_lSpan >= 0) + 1;
    }
    return nResult;
}
