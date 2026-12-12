#include "SR_GameServer/Quest/SummonScrollEvent.h"

#include <stdlib.h>
#include <string.h>
#include <strsafe.h>
#include <algorithm>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "ServerCommon/ReferenceData.h"         // CReferenceData::m_MagicOpt
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr::Sub5F6C90
#include "SR_GameServer/GameExtern.h"           // CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"     // GetSingleton_CGameReferenceData
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjChar.h"             // GOBJ_PARTY_INFO
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/MapFind.h"
#include "SR_GameServer/QuestGameServer.h"
#include "SR_GameServer/Quest/NormalEvent.h"    // g_pEventGameServer, g_szQuestDebugText

// SummonScrollEvent.cpp: CSummonScrollEvent (0x933560 .. 0x934DA0).

namespace
{

// The event IDs the slots test.
enum
{
    SUMMON_EVENT_10005 = 10005,
    SUMMON_EVENT_PANDORA_BOX = 10100,       // CQEV_PANDORA_BOX_100LV
    SUMMON_EVENT_10111 = 10111,
    SUMMON_EVENT_GUILD_SUPPORT = 11000,     // CQEV_GUILD_SUPPORT
};

// The monsters of SummonMonsters and the highest level of each band (sub_934470's tables);
// slot 17 registers them and MOB_CH_STRONG_MANGNYANG.
const int SUMMON_MOB_COUNT = 25;

const char* const s_apszSummonMob[SUMMON_MOB_COUNT] =
{
    "MOB_CH_YEOHA", "MOB_CH_TIGER", "MOB_CH_WHITETIGER_CLON", "MOB_CH_CHAKJI",
    "MOB_WC_DEVILBUG", "MOB_WC_DEMONHORSE", "MOB_WC_EARTHGHOST", "MOB_WC_HYEONGCHEON",
    "MOB_OA_ONG", "MOB_OA_BLACKROBBERARCHER_CLON", "MOB_OA_REDSCORPION", "MOB_KT_BUNWANG",
    "MOB_KT_WHITESPIDER", "MOB_KK_ISHADE_CLON", "MOB_KK_PENON_W", "MOB_KK_YETI_CLON",
    "MOB_TK_EDIMMU", "MOB_DH_SOLDIEREARTHGHOST", "MOB_TK_DEVILEYE", "MOB_TK_BONESOLDIER",
    "MOB_TK_BONEHUNTER", "MOB_TK_BONEGENERAL", "MOB_RM_ANTELOPE", "MOB_RM_WINGTRIBESPEAR_CLON",
    "MOB_RM_WINGTRIBESPEAR"
};

const int s_anSummonMobMaxLevel[SUMMON_MOB_COUNT] =
{
    12, 15, 18, 20, 23, 25, 28, 32, 35, 38, 43, 46, 50, 53, 58, 61, 64, 68, 71, 74, 78, 81, 84,
    86, 90
};

// The monsters of SummonStrongMonsters by level (30 .. 110).
const int STRONG_MOB_MIN_LEVEL = 30;
const int STRONG_MOB_MAX_LEVEL = 110;

const char* const s_apszStrongMob[STRONG_MOB_MAX_LEVEL - STRONG_MOB_MIN_LEVEL + 1] =
{
    "MOB_EVE_STRONG_WC_HYEONGCHEON", "MOB_EVE_STRONG_CA_PERYTON_CLON",
    "MOB_EVE_STRONG_OA_SCORPION", "MOB_EVE_STRONG_CA_ONG_CLON", "MOB_EVE_STRONG_CA_ONG",
    "MOB_EVE_STRONG_OA_YEOWA_CLON", "MOB_EVE_STRONG_OA_BLACKROBBERARCHER",
    "MOB_EVE_STRONG_CA_MONKEY_CLON", "MOB_EVE_STRONG_OA_BLACKROBBER",
    "MOB_EVE_STRONG_CA_GOLEM_CLON", "MOB_EVE_STRONG_OA_REDSCORPION",
    "MOB_EVE_STRONG_OA_REDEYEGHOST", "MOB_EVE_STRONG_OA_REDEYEGHOST_CLON",
    "MOB_EVE_STRONG_KT_ONG_CLON2", "MOB_EVE_STRONG_KT_BUNWANG_CLON", "MOB_EVE_STRONG_KT_BUNWANG",
    "MOB_EVE_STRONG_KT_DESERTTRUNKZ_CLON", "MOB_EVE_STRONG_KT_WHITESPIDER_CLON",
    "MOB_EVE_STRONG_KT_WHITESPIDER", "MOB_EVE_STRONG_KT_MUJIGI", "MOB_EVE_STRONG_KT_MUJIGI_CLON",
    "MOB_EVE_STRONG_KK_ISHADE", "MOB_EVE_STRONG_KK_SPIDER_CLON", "MOB_EVE_STRONG_KK_SPIDER",
    "MOB_EVE_STRONG_KK_PENON_F", "MOB_EVE_STRONG_KK_PENON_W", "MOB_EVE_STRONG_KK_PLANAR",
    "MOB_EVE_STRONG_KK_PLANAR_CLON", "MOB_EVE_STRONG_KK_GWHITESPIDER", "MOB_EVE_STRONG_KK_YETI",
    "MOB_EVE_STRONG_KK_YETI_CLON", "MOB_EVE_STRONG_DH_BUGGHOST_CLON",
    "MOB_EVE_STRONG_DH_WORKEARTHGHOST_CLON", "MOB_EVE_STRONG_DH_BUGGHOST",
    "MOB_EVE_STRONG_DH_WORKEARTHGHOST", "MOB_EVE_STRONG_DH_SOLDIEREARTHGHOST_CLON",
    "MOB_EVE_STRONG_DH_SOLDIEREARTHGHOST", "MOB_EVE_STRONG_DH_BLINDMON_CLON",
    "MOB_EVE_STRONG_DH_BLINDMON", "MOB_EVE_STRONG_DH_YACHA_CLON",
    "MOB_EVE_STRONG_RM_FEATHERMASK_CLON", "MOB_EVE_STRONG_TK_BONESOLDIER_CLON",
    "MOB_EVE_STRONG_RM_ROCKY_CLON", "MOB_EVE_STRONG_RM_FEATHERMASK",
    "MOB_EVE_STRONG_TK_BONEHUNTER_CLON", "MOB_EVE_STRONG_RM_GOAT_CLON",
    "MOB_EVE_STRONG_TK_BONEHUNTER", "MOB_EVE_STRONG_TK_BONEMAGE_CLON",
    "MOB_EVE_STRONG_RM_WINGTRIBE_CLON", "MOB_EVE_STRONG_TK_BONEGENERAL_CLON",
    "MOB_EVE_STRONG_RM_WINGTRIBE", "MOB_EVE_STRONG_TQ_TOMBSOLDIER_CLON2",
    "MOB_EVE_STRONG_RM_ANTELOPE_CLON", "MOB_EVE_STRONG_TQ_QINSHITOMBSTONE_CLON",
    "MOB_EVE_STRONG_TQ_TOMBARCHER_CLON2", "MOB_EVE_STRONG_RM_WINGTRIBESPEAR_CLON",
    "MOB_EVE_STRONG_TQ_TOMBSTONEGHOST_CLON2", "MOB_EVE_STRONG_RM_WINGTRIBESPEAR",
    "MOB_EVE_STRONG_TQ_ROYALSOLDIER_CLON2", "MOB_EVE_STRONG_TQ_ROYALSOLDIER_CLON",
    "MOB_EVE_STRONG_TQ_TOMBBUGGHOST_CLON2", "MOB_EVE_STRONG_TQ_SNAKESLAVE_CLON2",
    "MOB_EVE_STRONG_TQ_SNAKEWOMAN_CLON2", "MOB_EVE_STRONG_TQ_SNAKESLAVE_CLON",
    "MOB_EVE_STRONG_TQ_SNAKEDEMON_CLON2", "MOB_EVE_STRONG_TQ_SNAKESLAVE",
    "MOB_EVE_STRONG_TQ_SNAKEDEMON_CLON", "MOB_EVE_STRONG_TQ_SNAKEMAN_CLON2",
    "MOB_EVE_STRONG_TQ_SNAKEMAN_CLON", "MOB_EVE_STRONG_TQ_SNAKEMAN",
    "MOB_EVE_STRONG_TQ_MANGNYANG", "MOB_EVE_STRONG_SD_WENEG", "MOB_EVE_STRONG_SD_KEISAS",
    "MOB_EVE_STRONG_SD_SAND_HYENA", "MOB_EVE_STRONG_SD_RERET", "MOB_EVE_STRONG_SD_MUMMY_RAGE",
    "MOB_EVE_STRONG_SD_TELBASTA", "MOB_EVE_STRONG_SD_EVILBUG", "MOB_EVE_STRONG_SD_BLOODKHEPRI",
    "MOB_EVE_STRONG_SD_AKERU", "MOB_EVE_STRONG_SD_SOPEDU"
};

C_ASSERT(sizeof(s_apszStrongMob) / sizeof(s_apszStrongMob[0]) == 81);

inline void SendEventMessage(IGObj* pPlayer, const char* pszText)
{
    pPlayer->SendQuestEventMessage((DWORD_PTR)pszText, 1, 0);
}

// The summon loop of sub_933EE0 / sub_934470: a random angle (whole radians, 0 .. 6) and a
// radius of 20 .. 100 around the position; kind 1, no owner, flags 7. The place has no cell and
// no mesh object (+0A, the high WORD of the region DWORD, is stack garbage in the binary; 0 here).
void SpawnAround(const DWORD* pdwWorldInstance, DWORD dwRefObjID, DWORD dwAI,
                 const GOBJ_ENTRY_POINT& pos, int nCount)
{
    for (int i = nCount; i > 0; --i)
    {
        float fRand = (float)((double)rand() / 32767.0);
        float fAngle = (float)(fRand * 6.283185482025146 + 0.0);
        fRand = (float)((double)rand() / 32767.0);
        float fRadius = (float)(fRand * 80.0 + 20.0);
        GOBJ_PLACE place;
        place.dw00 = 0;
        place.dw04 = 0;
        place.wRegionID = pos.wRegionID;
        place.w0A = 0;
        place.x = pos.vPos.x;
        place.y = pos.vPos.y;
        place.z = pos.vPos.z;
        g_pEventGameServer->SpawnMonster(pdwWorldInstance, 1, dwRefObjID, dwAI, place,
                                         (DWORD)(WORD)(int)fAngle, fRadius, NULL, 7);
    }
}

}  // namespace

// vf04
int CSummonScrollEvent::Slot04()
{
    return g_pEventGameServer->Log(0, "Quest Uninitialize: [%d]", m_dwID);
}

// vf02. The handlers are called, not jumped to; eax is their result.
INT_PTR CSummonScrollEvent::RaiseEvent(DWORD_PTR dwArg1, DWORD dwEvent, DWORD dwKind,
                                       DWORD_PTR dwPlayer)
{
    IGObj* pObj = (IGObj*)dwArg1;
    IGObj* pPlayer = (IGObj*)dwPlayer;
    int nKind = (int)dwKind;
    switch (dwEvent)
    {
    case 4:
        return OnEvent04(pObj, 4, nKind, pPlayer);
    case 6:
        return OnEvent06(pObj, 6, nKind, pPlayer);
    case 9:
        return OnEvent09(pObj, 9, nKind, pPlayer);
    case 15:
        return OnEvent15(pObj, 15, nKind, pPlayer);
    case 20:
        return OnEvent20(pObj, 20, nKind, pPlayer);
    case 21:
        return OnEvent21(pObj, 21, nKind, pPlayer);
    case 28:
        return OnEvent28(pObj, 28, nKind, pPlayer);
    default:
        BSAssertFail();
        StringCchPrintfA(g_szQuestDebugText, 0x400, "UNHANDLED QUEST EVENT!! EVENTID[%d]",
                         dwEvent);
        OutputDebugStringA(g_szQuestDebugText);
        // eax is what OutputDebugStringA left.
        return 0;
    }
}

// vf26: a code name without a reference object is asserted (0), as in RegisterAtRefObj.
int CSummonScrollEvent::RegisterAtMob(const char* pszCodeName)
{
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    const BYTE* pRefObj =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pRefObj)
    {
        BSAssertFail();
        return 0;
    }
    const DWORD& dwRefObjID = (DWORD)((const RefObjCommon*)pRefObj)->ID;
    if (!dwRefObjID)
    {
        BSAssertFail();
        return 0;
    }
    RefObjQuestIDMap::iterator it = g_mapRefObjEventIDs.find(dwRefObjID);
    if (it == g_mapRefObjEventIDs.end())
    {
        std::vector<DWORD>* pVec = new std::vector<DWORD>;
        pVec->push_back(m_dwID);
        g_mapRefObjEventIDs.insert(RefObjQuestIDMap::value_type(dwRefObjID, pVec));
        return 1;
    }
    std::vector<DWORD>* pVec = g_mapRefObjEventIDs[dwRefObjID];
    if (std::find(pVec->begin(), pVec->end(), m_dwID) == pVec->end())
        g_mapRefObjEventIDs[dwRefObjID]->push_back(m_dwID);
    return 1;
}

// vf27: the summon events wait for the death of their monsters (event 6). Else the ID.
INT_PTR CSummonScrollEvent::OnEvent04(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    DWORD dwID = m_dwID;
    if (dwID == SUMMON_EVENT_10005 || dwID == SUMMON_EVENT_PANDORA_BOX ||
        dwID == SUMMON_EVENT_GUILD_SUPPORT || dwID == SUMMON_EVENT_10111)
        return (INT_PTR)pPlayer->RegisterEventHandler(1, dwID, 6);
    return (int)dwID;
}

// vf03
INT_PTR CSummonScrollEvent::OnAccepted(CGObjPC* pPC)
{
    IGObj* pObj = pPC;
    DWORD_PTR* pData = (DWORD_PTR*)pObj->GetVolatileEventData(m_dwID);
    pData[0] = (DWORD_PTR)pObj->RegisterEventHandler(1, m_dwID, 4);
    INT_PTR nResult = (INT_PTR)pObj->RegisterEventHandler(1, m_dwID, 21);
    pData[3] = (DWORD_PTR)nResult;
    return nResult;
}

// sub_934A70
float* CSummonScrollEvent::BuildCumulativeRatios()
{
    float* pLast = m_afCumRatio;
    m_afCumRatio[0] = m_afRatio[0];
    for (int i = 1; i < m_nPayItemCount; ++i)
    {
        m_afCumRatio[i] = m_afRatio[i] + m_afCumRatio[i - 1];
        pLast = &m_afCumRatio[i];
    }
    return pLast;
}

// vf17
int CSummonScrollEvent::Slot17()
{
    m_byEvent = 1;
    m_nAutoQuest = 1;
    if (!SetupConfig())
    {
        BSAssertFail();
        g_pEventGameServer->Log(0x2000000, "Quest SetupConfig fail : %d", m_dwID);
        return 0;
    }
    for (int i = 0; i < m_nPayItemCount; ++i)
    {
        if (!g_pEventGameServer->IsRefObjCodeName(m_apszPayItem[i]))
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : [%d] -> %s",
                                    m_dwID, m_apszPayItem[i]);
            return 0;
        }
    }
    for (int i = 0; i < m_nDropItemCount; ++i)
    {
        if (!g_pEventGameServer->IsRefObjCodeName(m_apszDropItem[i]))
        {
            BSAssertFail();
            g_pEventGameServer->Log(0x2000000, "false codename[ ITEM] in Quest : [%d] -> %s",
                                    m_dwID, m_apszDropItem[i]);
            return 0;
        }
        if (!RegisterAtItem(m_apszDropItem[i]))
        {
            BSAssertFail();
            return 0;
        }
    }
    BuildCumulativeRatios();
    static const char* const s_apszMob[SUMMON_MOB_COUNT + 1] =
    {
        "MOB_CH_YEOHA", "MOB_CH_TIGER", "MOB_CH_WHITETIGER_CLON", "MOB_CH_CHAKJI",
        "MOB_WC_DEVILBUG", "MOB_WC_DEMONHORSE", "MOB_WC_EARTHGHOST", "MOB_WC_HYEONGCHEON",
        "MOB_OA_ONG", "MOB_OA_BLACKROBBERARCHER_CLON", "MOB_OA_REDSCORPION", "MOB_KT_BUNWANG",
        "MOB_KT_WHITESPIDER", "MOB_KK_ISHADE_CLON", "MOB_KK_PENON_W", "MOB_KK_YETI_CLON",
        "MOB_TK_EDIMMU", "MOB_DH_SOLDIEREARTHGHOST", "MOB_TK_DEVILEYE", "MOB_TK_BONESOLDIER",
        "MOB_TK_BONEHUNTER", "MOB_TK_BONEGENERAL", "MOB_RM_ANTELOPE",
        "MOB_RM_WINGTRIBESPEAR_CLON", "MOB_RM_WINGTRIBESPEAR", "MOB_CH_STRONG_MANGNYANG"
    };
    for (unsigned int i = 0; i < SUMMON_MOB_COUNT + 1; ++i)
    {
        if (!RegisterAtMob(s_apszMob[i]))
        {
            BSAssertFail();
            return 0;
        }
    }
    return 1;
}

// sub_934AB0: the draw is a float of 0 .. 100.
int CSummonScrollEvent::PickPayItemIndex()
{
    float fRand = (float)((double)rand() / 32767.0);
    float fDraw = (float)(fRand * 100.0 + 0.0);
    int nCount = m_nPayItemCount;
    if (nCount <= 0)
        return 0;
    for (int i = 0; i < nCount; ++i)
    {
        if (m_afCumRatio[i] > fDraw)
            return i;
    }
    return 0;
}

// vf28: a monster of class 7 (the summoned ones) of an event other than 10100 / 11000 dies:
// three gold drops of the monster's level (4 x the _RefDropGold value) and one pay item (index 0,
// the first item, with the count 2500). The early exits leave the ID or the class in eax.
INT_PTR CSummonScrollEvent::OnEvent06(IGObj* pObj, int nEvent, int nKind, IGObj* pPlayer)
{
    if (m_dwID == SUMMON_EVENT_PANDORA_BOX || m_dwID == SUMMON_EVENT_GUILD_SUPPORT)
        return (int)m_dwID;
    BYTE byClass = pObj->GetMonsterClass();
    if (byClass != 7)
        return byClass;     // the binary leaves the full eax of the call
    for (int i = 3; i > 0; --i)
    {
        BYTE byLevel = pObj->GetLevel();
        CReferenceData* pRef = GetSingleton_CGameReferenceData();
        int nGold = pRef->m_MagicOpt.PickDropGold(byLevel);
        if (nGold > 0)
            pObj->ForceDropItem((DWORD_PTR)"ITEM_ETC_GOLD_03", (DWORD)(4 * nGold),
                                pPlayer->GetGameID(), 0, 1, 0, 0, 0);
    }
    int nIndex = PickPayItemIndex();
    DWORD dwCount = nIndex ? 1 : 2500;
    return pObj->ForceDropItem((DWORD_PTR)m_apszPayItem[nIndex], dwCount,
                               pPlayer->GetGameID(), 0, 1, 0, 0, 0);
}

// vf01: the item is used in a field region (the region's +2 BYTE) by a player of level 10 or
// more (30 for the events 10100 and 11000, which are refused in the worlds of Sub5F6C90). 10100
// goes to slot 24; 10005, 11000 and 10111 summon one monster when the item is the event's
// first drop item and the player is not in a party (none otherwise).
int CSummonScrollEvent::CheckRaise(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    IGObj* pPlayer = (IGObj*)dwArg1;
    IGObj* pItem = (IGObj*)dwArg2;
    // The position lives on the stack (the binary allocates 14 bytes and frees them only on two
    // paths).
    GOBJ_ENTRY_POINT entryPos;
    GOBJ_ENTRY_POINT* pPos = &entryPos;
    pPlayer->GetPosInfo(pPos);
    GOBJ_POSITION pos;
    m_dwWorldInstance = *(DWORD*)pPlayer->GetWorldID(&pos);
    RefRegionData* pRegion = MapFindValue(
        GetSingleton_CGameReferenceData()->GetRegionMap(), (DWORD)pPos->wRegionID);
    if (!pRegion)
        return 0;
    // 0 for a town region.
    if (!((const RefRegionRow*)pRegion)->IsBattleField)
    {
        if (m_dwID == SUMMON_EVENT_10005 || m_dwID == SUMMON_EVENT_GUILD_SUPPORT)
        {
            SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_0818_01");
        }
        else if (m_dwID == SUMMON_EVENT_PANDORA_BOX || m_dwID == SUMMON_EVENT_10111)
        {
            SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_KISAENG_060517_N");
            return 0;
        }
        return 0;
    }
    if (pPlayer->GetLevel() < 30 &&
        (m_dwID == SUMMON_EVENT_PANDORA_BOX || m_dwID == SUMMON_EVENT_GUILD_SUPPORT))
    {
        SendEventMessage(pPlayer, "UIIT_MSG_PANDORA_USE_ERROR");
        return 0;
    }
    if (m_dwID == SUMMON_EVENT_PANDORA_BOX || m_dwID == SUMMON_EVENT_GUILD_SUPPORT)
    {
        DWORD dwWorldRegion = *(DWORD*)pPlayer->GetWorldID(&pos);
        if (GetSingleton_CGameWorldMgr()->Sub5F6C90(dwWorldRegion))
        {
            SendEventMessage(pPlayer, "UIIT_MSG_ARENA_ERR_PANDORA_USE");
            return 0;
        }
    }
    if (pPlayer->GetLevel() < 10)
    {
        SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_0729_02");
        return 0;
    }
    if (m_dwID != SUMMON_EVENT_10005 && m_dwID != SUMMON_EVENT_GUILD_SUPPORT &&
        m_dwID != SUMMON_EVENT_10111)
    {
        if (m_dwID != SUMMON_EVENT_PANDORA_BOX)
            return 0;
        OnUseBox(pPlayer, pPos);
        SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_KISAENG_060517_M");
        return 1;
    }

    GOBJ_PARTY_INFO* pParty = new GOBJ_PARTY_INFO;
    // The count of a party member stays 0: the binary stores the party's +8 into another local
    // and summons nothing.
    int nCount = 0;
    if (!g_pEventGameServer->CompareText(pItem->GetCodeName(), m_apszDropItem[0]))
    {
        if (!pPlayer->GetPartyInfo((DWORD_PTR)pParty))
        {
            nCount = 1;
            SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_0729_03");
        }
        else
        {
            SendEventMessage(pPlayer, "SN_TALK_QEV_CH_EVENT_KISAENG_060517_L");
        }
    }
    if (m_dwID == SUMMON_EVENT_GUILD_SUPPORT)
        SummonStrongMonsters(pPlayer, nCount);
    else
        SummonMonsters(pPlayer, nCount);
    delete pParty;
    return 1;
}

// sub_933EE0
void CSummonScrollEvent::SummonStrongMonsters(IGObj* pPlayer, int nCount)
{
    GOBJ_ENTRY_POINT pos;
    pPlayer->GetPosInfo(&pos);
    BYTE byLevel = pPlayer->GetLevel();
    if (byLevel < STRONG_MOB_MIN_LEVEL)
        return;
    if (byLevel > STRONG_MOB_MAX_LEVEL)
        byLevel = STRONG_MOB_MAX_LEVEL;
    const char* pszMob = s_apszStrongMob[byLevel - STRONG_MOB_MIN_LEVEL];
    DWORD dwRefObjID = GetRefObjID(pszMob);
    DWORD dwAI = g_pEventGameServer->GetAIOfCodeName(std::string(pszMob, strlen(pszMob)), 0);
    SpawnAround(&m_dwWorldInstance, dwRefObjID, dwAI, pos, nCount);
}

// sub_934470: the ID of every band's monster is looked up until the band is found. A level
// above 90 cannot pass the last band (the level is cut to 90).
void CSummonScrollEvent::SummonMonsters(IGObj* pPlayer, int nCount)
{
    GOBJ_ENTRY_POINT* pPos = (GOBJ_ENTRY_POINT*)operator new(sizeof(GOBJ_ENTRY_POINT));
    pPlayer->GetPosInfo(pPos);
    if (pPos)
    {
        BYTE byLevel = pPlayer->GetLevel();
        if (byLevel >= 10)
        {
            int nLevel = byLevel > 90 ? 90 : byLevel;
            DWORD dwRefObjID = 0;
            DWORD dwAI = 0;
            for (int i = 0; i < SUMMON_MOB_COUNT; ++i)
            {
                DWORD dwID = GetRefObjID(s_apszSummonMob[i]);
                if (nLevel <= s_anSummonMobMaxLevel[i])
                {
                    const char* pszMob = s_apszSummonMob[i];
                    dwRefObjID = dwID;
                    dwAI = g_pEventGameServer->GetAIOfCodeName(
                        std::string(pszMob, strlen(pszMob)), 0);
                    break;
                }
            }
            SpawnAround(&m_dwWorldInstance, dwRefObjID, dwAI, *pPos, nCount);
        }
    }
    operator delete(pPos);
}

// sub_934CC0
DWORD CSummonScrollEvent::GetRefObjID(const char* pszCodeName)
{
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    const BYTE* pRefObj =
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (pRefObj)
        return (DWORD)((const RefObjCommon*)pRefObj)->ID;
    BSAssertFail();
    return 0;
}

// vf25 (0x934B20): the same code as CBasicQuest::vf79 (0x926B20).
int CSummonScrollEvent::RegisterAtItem(const char* pszCodeName)
{
    return RegisterAtRefObj(pszCodeName);
}

// CSummonScrollEvent::ctor (0x933560; C140 porter; the name in edx, the object pushed):
// CQuestBase with the code name (sub_871AE0), the vftable, the ID 0 and both WORDs of
// m_dwWorldInstance 1.
CSummonScrollEvent::CSummonScrollEvent(const char* pszCodeName)
    : CQuestBase(pszCodeName)
{
    m_dwID = 0;
    m_dwWorldInstance = 0x00010001;     // WORD +2BC 1, WORD +2BE 1
}

// sub_9335F0 (the destructor; C140 porter, inline in the ledger): the vftable, then the members
// (CQuestBase's).
CSummonScrollEvent::~CSummonScrollEvent()
{
}
