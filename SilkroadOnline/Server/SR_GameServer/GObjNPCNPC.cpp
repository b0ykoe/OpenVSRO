#include "SR_GameServer/GObjNPCNPC.h"

#include <stdlib.h>
#include <string.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/MapFind.h"

#include <set>
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_Siege.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GCharAutoCommandActor.h"
#include "SR_GameServer/EventHandlers.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GObjSiegeStruct.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/Transaction.h"
#include "BSLib/StdextHash.h"
#include <strsafe.h>
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/BuyBackItem.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/RefDataTeleport.h"
#include "ServerCommon/RefRecords.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GPackageItem.h"         // CGShopAppGroup
#include "SR_GameServer/ShopAppFactory.h"       // CGShopFactory
#include "BSLib/DB/Database.h"
#include "SR_GameServer/EventArg.h"

// CGObjNPCNPC: the NPC parts of the player's requests (0x4C7A10 .. 0x4C8180, 0x4C90D0, 0x4C9110)
// and the talk helpers of GObjChar.h (0x4C93D0, 0x4C95C0).

// CGObjNPCNPC: the item quotations of the special merchants (0x4C5D60, 0x4C81D0 .. 0x4C8F90).

namespace
{

    // The reference object of the record (record +0x18).
    inline const BYTE* NPCNPC_GetRef(CGObj* pObj)
    {
        return (const BYTE*)((const CInstanceObj*)pObj->m_pRecord)->m_pRefObj;
    }

    // CompareStringA (LOCALE_USER_DEFAULT, NORM_IGNORECASE | NORM_IGNOREKANATYPE) == CSTR_EQUAL.
    inline BOOL NPCNPC_IsSameName(const char* psz, const char* pszName)
    {
        return CompareStringA(0x400, 0x10001, psz, lstrlenA(psz), pszName,
                              lstrlenA(pszName)) == CSTR_EQUAL;
    }

    // The interactions slot 212 adds by the code name: when the code name contains one of the
    // names (strstr), the kinds are added in order (slot 89). The rules run in this order.
    struct NPCNPC_INTERACTION_RULE
    {
        const char* const*  ppszNames;
        int                 nNames;
        BYTE                abyKind[2];
        int                 nKinds;
    };

    const char* const s_apszWarehouse[] = { "WAREHOUSE", "warehouse", "NPC_SD_M_AREA_WAREHOUSE",
                                            "NPC_SD_T_AREA_WAREHOUSE2" };

    const char* const s_apszSmithArmor[] = {
        "NPC_CH_SMITH", "NPC_CH_ARMOR", "NPC_WC_SMITH", "NPC_WC_ARMOR", "NPC_KT_SMITH",
        "NPC_KT_ARMOR", "NPC_EU_SMITH", "NPC_EU_ARMOR", "NPC_CA_SMITH", "NPC_CA_ARMOR",
        "NPC_SD_M_AREA_SMITH", "NPC_SD_M_AREA_ARMOR", "NPC_SD_T_AREA_SMITH", "NPC_SD_T_AREA_ARMOR" };

    const char* const s_apszSmith[] = {
        "NPC_CH_SMITH", "NPC_WC_SMITH", "NPC_KT_SMITH", "NPC_EU_SMITH", "NPC_CA_SMITH",
        "NPC_SD_M_AREA_SMITH", "NPC_SD_T_AREA_SMITH" };

    const char* const s_apszHorse[] = {
        "NPC_CH_HORSE", "NPC_WC_HORSE", "NPC_KT_HORSE", "NPC_EU_HORSE", "NPC_CA_HORSE",
        "NPC_SD_M_AREA_HORSE" };

    const char* const s_apszGuild[] = {
        "NPC_CH_GENARAL_SP", "NPC_WC_GUILD", "NPC_KT_GUILD", "NPC_EU_GUILD", "NPC_CA_GUILD",
        "NPC_SD_M_AREA_GUILD", "NPC_SD_T_AREA_GUILD2" };

    const char* const s_apszSoldier[] = { "NPC_CH_SOLDIER_EM1", "NPC_EU_ADVICE3" };

    const char* const s_apszThiefBuy[] = { "NPC_TD_THIEF_BUY" };

    const char* const s_apszMinister[] = { "NPC_CH_GENARAL_SW", "NPC_WC_GENARAL_SW",
                                           "NPC_KT_MINISTER" };

    const char* const s_apszMerchant[] = {
        "NPC_CH_DOCTOR", "NPC_WC_DOCTOR", "NPC_KT_DESIGNER", "NPC_EU_MERCHANT", "NPC_CA_MERCHANT",
        "NPC_SD_M_AREA_MERCHANT" };

    const char* const s_apszHunter[] = {
        "NPC_CH_GENARAL_SW", "NPC_WC_GENARAL_SW", "NPC_KT_MINISTER", "NPC_EU_HUNTER",
        "NPC_CA_HUNTER", "NPC_SD_M_AREA_HUNTER" };

    const char* const s_apszThiefSell[] = { "NPC_TD_THIEF_SELL", "NPC_SD_T_AREA_THIEF" };

    const char* const s_apszSpecial[] = {
        "NPC_CH_SPECIAL2", "NPC_WC_SPECIAL2", "NPC_TK_SPECIAL", "NPC_RM_SPECIAL", "NPC_EU_SPECIAL",
        "NPC_CA_SPECIAL", "NPC_SD_M_AREA_SPECIAL", "NPC_SD_M_AREA_SPECIAL2",
        "NPC_SD_M_AREA_SPECIAL3" };

    const char* const s_apszOfficial[] = {
        "NPC_CH_FORTRESS_OFFICIAL", "NPC_WC_FORTRESS_OFFICIAL", "NPC_KT_FORTRESS_OFFICIAL",
        "NPC_EU_FORTRESS_OFFICIAL", "NPC_CA_FORTRESS_OFFICIAL" };

    const char* const s_apszManager[] = {
        "NPC_CH_FORTRESS_MANAGER1", "NPC_CH_FORTRESS_MANAGER2", "NPC_WC_FORTRESS_MANAGER1",
        "NPC_WC_FORTRESS_MANAGER2", "NPC_KT_FORTRESS_MANAGER", "NPC_EU_FORTRESS_MANAGER",
        "NPC_CA_FORTRESS_MANAGER1", "NPC_CA_FORTRESS_MANAGER2" };

    const char* const s_apszBattleAide[] = {
        "NPC_CH_FORTRESS_BATTLEAIDE1", "NPC_CH_FORTRESS_BATTLEAIDE2",
        "NPC_WC_FORTRESS_BATTLEAIDE1", "NPC_WC_FORTRESS_BATTLEAIDE2",
        "NPC_KT_FORTRESS_BATTLEAIDE", "NPC_EU_FORTRESS_BATTLEAIDE",
        "NPC_CA_FORTRESS_BATTLEAIDE1", "NPC_CA_FORTRESS_BATTLEAIDE2" };

    const char* const s_apszFortressSmith[] = {
        "NPC_CH_FORTRESS_SMITH1", "NPC_CH_FORTRESS_SMITH2", "NPC_WC_FORTRESS_SMITH1",
        "NPC_WC_FORTRESS_SMITH2", "NPC_KT_FORTRESS_SMITH", "NPC_EU_FORTRESS_SMITH",
        "NPC_CA_FORTRESS_SMITH1", "NPC_CA_FORTRESS_SMITH2" };

    const char* const s_apszTrainer[] = {
        "NPC_CH_FORTRESS_TRAINER1", "NPC_CH_FORTRESS_TRAINER2", "NPC_WC_FORTRESS_TRAINER1",
        "NPC_WC_FORTRESS_TRAINER2", "NPC_KT_FORTRESS_TRAINER", "NPC_EU_FORTRESS_TRAINER",
        "NPC_CA_FORTRESS_TRAINER1", "NPC_CA_FORTRESS_TRAINER2" };

    const char* const s_apszPulley[] = {
        "STRUCTURE_GATE_PULLEY_JA_01", "STRUCTURE_GATE_PULLEY_JA_02",
        "STRUCTURE_GATE_PULLEY_JA_03", "STRUCTURE_GATE_PULLEY_BJ_01",
        "STRUCTURE_GATE_PULLEY_BJ_02", "STRUCTURE_GATE_PULLEY_HT_01",
        "STRUCTURE_GATE_PULLEY_HT_02", "STRUCTURE_GATE_PULLEY_HT_03" };

    const char* const s_apszAgent[] = { "NPC_SD_THIEF_AGENT_CHANGER", "NPC_SD_GUILD_AGENT",
                                        "NPC_SD_GUILD_AGENT2", "NPC_SD_GUILD_AGENT3" };

#define NPCNPC_RULE1(names, k1)     { names, _countof(names), { k1, 0 }, 1 }

#define NPCNPC_RULE2(names, k1, k2) { names, _countof(names), { k1, k2 }, 2 }

    // The rules before the agents (0x4C6501 .. 0x4C6D5D).
    const NPCNPC_INTERACTION_RULE s_aRuleFirst[] =
    {
        NPCNPC_RULE2(s_apszWarehouse, 3, 1),
        NPCNPC_RULE1(s_apszSmithArmor, 4),
        NPCNPC_RULE1(s_apszSmith, 0x20),
        NPCNPC_RULE2(s_apszHorse, 1, 0x0B),
        NPCNPC_RULE2(s_apszGuild, 0x0F, 1),
        NPCNPC_RULE1(s_apszSoldier, 0x1E),
        NPCNPC_RULE2(s_apszThiefBuy, 0x0C, 0x0D),
        NPCNPC_RULE1(s_apszMinister, 0x0E),
        NPCNPC_RULE1(s_apszMerchant, 0x14),
        NPCNPC_RULE1(s_apszHunter, 0x16),
        NPCNPC_RULE1(s_apszThiefSell, 0x15),
    };

    // The rules after the agents (0x4C6E0B .. 0x4C75B1).
    const NPCNPC_INTERACTION_RULE s_aRuleSecond[] =
    {
        NPCNPC_RULE1(s_apszSpecial, 0x0C),
        NPCNPC_RULE2(s_apszOfficial, 0x18, 1),
        NPCNPC_RULE1(s_apszManager, 0x17),
        NPCNPC_RULE2(s_apszBattleAide, 0x19, 1),
        NPCNPC_RULE2(s_apszFortressSmith, 0x1A, 4),
        NPCNPC_RULE1(s_apszTrainer, 0x1B),
        NPCNPC_RULE1(s_apszPulley, 0x1F),
    };

    BOOL NPCNPC_ContainsAny(const char* pszCode, const char* const* ppszNames, int nNames)
    {
        for (int i = 0; i < nNames; ++i)
        {
            if (strstr(pszCode, ppszNames[i]))
                return TRUE;
        }
        return FALSE;
    }

    void NPCNPC_ApplyRules(CGObjNPCNPC* pNPC, const char* pszCode,
                           const NPCNPC_INTERACTION_RULE* pRules, int nRules)
    {
        for (int i = 0; i < nRules; ++i)
        {
            const NPCNPC_INTERACTION_RULE& rule = pRules[i];
            if (!NPCNPC_ContainsAny(pszCode, rule.ppszNames, rule.nNames))
                continue;
            for (int k = 0; k < rule.nKinds; ++k)
                pNPC->AddAvailableInteraction(rule.abyKind[k]);
        }
    }

    const char s_szNPCNPCFile[] =
        "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjNPCNPC.cpp";

    inline __int64 NPCReq_GetGold(CGObjChar* pPC)
    {
        return ((CInstancePC*)pPC->m_pRecord)->RemainGold;
    }

    // The reference object of a record (record +0x18).
    inline const BYTE* NPCReq_GetRef(CGObj* pObj)
    {
        return (const BYTE*)((const CInstanceObj*)pObj->m_pRecord)->m_pRefObj;
    }

    // sub_4C7D20 / sub_4C7DA0: the storage load of the player for the NPC.
    WORD NPCReq_LoadStorage(CGObjNPCNPC* pNPC, CGObjChar* pPC, BYTE byInteraction, int nTarget)
    {
        if (!pNPC->HasAvailableInteraction(byInteraction))
            return 0x1C0F;
        if (!pPC || !pPC->GetID64())
            BSAssertFail();
        AQ_CharDataLoader* pJob = AQ_CharDataLoader::Alloc();           // sub_43D100
        DWORD dwCharID = (DWORD)pPC->GetID64();
        pJob->Init(pPC->GetJID(), dwCharID, nTarget, (DWORD_PTR)pNPC);      // sub_43D140
        return GameDBJob_Post(pJob, 0) ? 1 : 2;                         // sub_4E7350
    }

    const char s_szClamp[] =
        "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d";

    // The reference object of a record (record +0x18).
    inline const BYTE* NPCQuot_GetRef(CGObj* pObj)
    {
        return (const BYTE*)((const CInstanceObj*)pObj->m_pRecord)->m_pRefObj;
    }

}  // namespace

// sub_4C81D0
__int64 CGObjNPCNPC::GetRefPriceOf(CGItem* pItem, int nCount)
{
    if (!pItem)
        return 0;
    return (__int64)(pItem->GetRefPrice() * nCount);
}

namespace
{


// CompareStringA(0x400, 0x10001) == CSTR_EQUAL over the length of the constant for both
// strings: a prefix test.
inline BOOL HasPrefixNoCase(const char* psz, const char* pszPrefix)
{
    int nLength = lstrlenA(pszPrefix);
    return CompareStringA(0x400, 0x10001, psz, nLength, pszPrefix, nLength) == CSTR_EQUAL;
}

}  // namespace

NPC_ITEM_QUOTATION* CGObjNPCNPC::FindQuotation(DWORD dwRefItemID)
{
    NPCQuotationMap::iterator it = m_mapQuotation.find(dwRefItemID);
    if (it == m_mapQuotation.end())
        return NULL;
    return &it->second;
}

// 0xCD3540: the pool of the town NPCs (the dynamic initializer calls the constructor sub_4C9A50
// with an empty init member pointer; the name is set by sub_4CA360; destroyed by sub_4C9B20).
CChunkAllocatorST<CGObjNPCNPC> CGObjNPCNPC::s_Pool(NULL, 0, 500, "CGObjNPCNPC");

// sub_4C5DC0 (CGObjFactory::NewObject): an NPC of the pool, reset and marked as alive.
CGObj* GObjPool_New1_2_2()
{
    return GObjPool_New(CGObjNPCNPC::s_Pool);
}

void CGObjNPCNPC::Reset()
{
    CGObjNPC::Reset();                                                  // sub_4C3600
    m_setInteraction.clear();
    m_pShop = NULL;
}

WORD CGObjNPCNPC::OnRepairRequest(CGObjChar* pPC, CMsg* pMsg)
{
    if (!HasAvailableInteraction(4))
    {
        pMsg->SkipRemaining();
        return 5;
    }
    if (NPCReq_GetGold(pPC) <= 0)
    {
        pMsg->SkipRemaining();
        return 0x1C07;
    }

    BYTE byKind;
    *pMsg >> byKind;                                // CMsg::Read_BYTE / sub_5217A0
    if (byKind == 1)
        return RepairItem(pPC, pMsg->ReadForwardOnly<BYTE>());
    if (byKind == 2)
    {
        int nCapacity = pPC->m_Inventory.m_nCapacity;
        for (int i = 0; i < nCapacity; ++i)
        {
            if (RepairItem(pPC, (BYTE)i) == 0x1C07)
                break;
        }
        return 1;
    }
    BSAssertFail();
    return 2;
}

WORD CGObjNPCNPC::RepairItem(CGObjChar* pPC, BYTE bySlot)
{
    if (NPCReq_GetGold(pPC) <= 0)
        return 0x1C07;
    CGItem* pItem = pPC->GetInventoryItem(bySlot);                      // slot 350
    if (!pItem)
        return 3;
    if (!pItem->CanRepair() || !pItem->IsEquip())
        return 0x1C11;
    if (pItem->IsAccessory() == 1 || pItem->IsJobEquip() == 1)
        return 1;

    __int64 nGold = NPCReq_GetGold(pPC);
    if (nGold <= 0)
        return 0x1C07;
    CGItemEquip* pEquip = (CGItemEquip*)pItem;
    DWORD dwRevive = 0;
    if (pEquip->m_bBroken == 1)
    {
        if (!pItem->CanRevive())
            return 0x1C12;
        const BYTE* pRef = NPCReq_GetRef(pItem);
        if (!pRef)
            BSAssertFail();
        dwRevive = (DWORD)((const RefObjCommon*)pRef)->CostRevive;
        if ((__int64)dwRevive > nGold)
            return 0x1C07;
        nGold -= dwRevive;
        if (nGold < 0)
            BSAssertFail();
    }

    int nRepair = 0;
    WORD wResult = 2;
    DWORD dwCost = pEquip->CalcRepair(nGold, &nRepair, &wResult);      // sub_496E60
    if (wResult != 1)
        return wResult;
    if (!nRepair)
    {
        if (!dwRevive)
            return 0x1C07;
        // sub_4E7210
        static_cast<CGObjPC*>(pPC)->ApplyRepair(bySlot, 1, (__int64)dwRevive);
    }
    else
    {
        // CLAMP(cost, 1, RemainGold).
        __int64 nTotal = (unsigned __int64)(DWORD)(dwCost + dwRevive);
        __int64 nMax = NPCReq_GetGold(pPC);
        if (nMax < 1)
        {
            NetEngineLog(0x2000001,
                         "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                         1.0, (double)nMax, s_szNPCNPCFile, 1214);
            nTotal = 1;
            if (nTotal >= nMax)
                nTotal = nMax;
        }
        else if (nTotal < 1)
        {
            nTotal = 1;
        }
        else if (nTotal >= nMax)
        {
            nTotal = nMax;
        }
        // sub_4E7210
        static_cast<CGObjPC*>(pPC)->ApplyRepair(bySlot, nRepair, nTotal);
    }
    pItem->UseRepairCount();                                        // sub_491890
    return 1;
}

WORD CGObjNPCNPC::OnChestRequest(CGObjChar* pPC)
{
    return NPCReq_LoadStorage(this, pPC, 3, CHAR_STORAGE_CHEST);
}

WORD CGObjNPCNPC::OnAvatarStorageRequest(CGObjChar* pPC)
{
    return NPCReq_LoadStorage(this, pPC, 15, CHAR_STORAGE_AVATAR);
}

WORD CGObjNPCNPC::OnGachaRequest(CGObjChar* pPC, CMsg* pMsg)
{
    std::string strUnused;                          // constructed and destroyed, never used
    DWORD dwKey = pMsg->ReadForwardOnly<DWORD>();
    BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
    if (!HasAvailableInteraction(0x11))
        return 0x1C0F;
    if (!pPC || !pPC->GetID64())
        BSAssertFail();
    if ((int)bySlot >= pPC->m_Inventory.m_nSize)
        return 0x1806;
    if (!g_pGameReferenceData)
        BSAssertFail();
    const RefGachaNpcMapData* pEntry = MapFindValue(
        ((CReferenceData*)g_pGameReferenceData)->m_mapGachaNpcMap,
        (DWORD)GetRefObjID());                                          // sub_4CCB70
    if (!pEntry)
        return 0x1C0F;
    CGItem* pItem = pPC->m_Inventory.GetItem(bySlot);                   // sub_4B8000
    if (!pItem)
        return 0x1809;
    WORD wTypeID;
    if (!TypeID_Is3_3_14_1(pItem->GetTID(&wTypeID)))
        return 0x1806;
    if (pItem->GetRentState() != 1)
        return 0x183D;

    WORD wRoll = (WORD)(rand() % 10000);
    const BYTE* pReward = (const BYTE*)GetSingleton_CGameReferenceData()->FindWinReward((DWORD)pEntry->SelectionGachaID,
                                                                                        dwKey); // sub_4CC9D0
    if (!pReward)
        return 2;
    BOOL bWin = wRoll < ((const RefGachaItemSetRow*)pReward)->w0C;
    DWORD dwWinItemID = ((const RefGachaItemSetRow*)pReward)->RefItemID;
    if (!bWin)
    {
        WORD wLoseRoll = (WORD)(rand() % 10000);
        pReward = (const BYTE*)GetSingleton_CGameReferenceData()->RollLoseReward((DWORD)pEntry->WasteGachaID,
                                                                                 wLoseRoll);
        if (!pReward)                                                   // sub_4CC5D0
            return 2;
    }
    if (!static_cast<CGObjPC*>(pPC)->ExchangeGachaItem(
        bWin, bySlot, ((const RefGachaItemSetRow*)pReward)->RefItemID,
                                  ((const RefGachaItemSetRow*)pReward)->Count,
                                  (const RefGachaItemSetRow*)pReward))  // sub_4EDD20
        return 5;
    // BUG(GS-592): the log names the win reward's item even when a lose reward was given.
    GetSingleton_CLogBuilder()->LogItem(pPC, NULL, 0x70, bySlot, (BYTE)bWin,
                                        ((const RefGachaItemSetRow*)pReward)->Count, dwWinItemID,
                                            NULL, NULL,
                                        0);
    return 1;
}

WORD CGObjNPCNPC::OnInteraction18Request(CGObjChar* pPC)
{
    if (!HasAvailableInteraction(18))
        return 0x1C0F;
    if (!pPC || !pPC->GetID64())
        BSAssertFail();
    return static_cast<CGObjPC*>(pPC)->Sub4ED910() ? 1 : 5;
}

BOOL CGObjNPCNPC::OnStorageLoaded(AQ_CharDataLoader* pJob, CGObjChar* pPC)
{
    switch (pJob->m_nTarget)
    {
    case CHAR_STORAGE_CHEST:
        // sub_4E1A30
        return static_cast<CGObjPC*>(pPC)->OnChestLoaded(&pJob->m_Data);
    case CHAR_STORAGE_COS:
        return 1;
    case CHAR_STORAGE_AVATAR:
        // sub_4E1AD0
        return static_cast<CGObjPC*>(pPC)->OnAvatarInventoryLoaded(&pJob->m_Data);
    }
    BSAssertFail();
    return 0;
}

BOOL CGObjNPCNPC::IsShopItem(CGItem* pItem)
{
    if (!pItem || !m_pShop)
        return 0;
    return m_pShop->HasRefItem(pItem->GetRefObjID());
}

void CGObjNPCNPC::LoadQuotations()
{
    if (!GetRefObjID())
        BSAssertFail();

    CDBRecordList listRecord;
    char szClause[0xC00];
    if (StringCchPrintfA(szClause, sizeof(szClause), "WHERE AssocNPC=%d", GetRefObjID()) != S_OK)
        BSAssertFail();
    if (!g_pShardDB)
        BSAssertFail();
    g_pShardDB->GetTable(9)->SelectWhere(szClause, 1, &listRecord, 1);  // result not checked
    if (listRecord.empty())
        BSAssertFail();

    for (CDBRecordList::iterator it = listRecord.begin(); it != listRecord.end(); ++it)
    {
        CInstanceQuot* pRecord = (CInstanceQuot*)*it;
        if (!pRecord->Service || !pRecord->BaseStockAmount)
        {
            if (!g_pShardDB)
                BSAssertFail();
            g_pShardDB->GetTable(9)->FreeRecord(pRecord);        // sub_972210
            continue;
        }

        if (pRecord->AssocNPC != (int)GetRefObjID())
            BSAssertFail();
        if (!g_pGameReferenceData)
            BSAssertFail();
        // A missing reference item is not checked (the original reads +0x9C of NULL).
        DWORD dwRefPrice =
            *(const DWORD*)((const BYTE*)((CReferenceData*)(g_pGameReferenceData))->FindRefObj(pRecord->RefItemID)
                            + 0x9C);

        NPC_ITEM_QUOTATION quot;
        quot.pRecord = pRecord;
        quot.dwBasePrice = dwRefPrice;
        float fFluctuate = (float)pRecord->FluctuateAmount;
        double dBaseStock = (double)pRecord->BaseStockAmount;
        int nUpper = (int)(__int64)((pRecord->BaseQuot - pRecord->Quot_LB) * fFluctuate / 0.01
                                    + dBaseStock);
        quot.nUpperStock = nUpper;
        int nLower = (int)(__int64)(dBaseStock
                                    - fFluctuate * (pRecord->Quot_UB - pRecord->BaseQuot) / 0.01);
        quot.nLowerStock = nLower;
        if ((DWORD)pRecord->CurStockAmount < (DWORD)(nLower - 1))
            BSAssertFail();
        if ((DWORD)pRecord->CurStockAmount > (DWORD)nUpper)
            BSAssertFail();

        float fRefPrice = (float)dwRefPrice;
        int nSteps = (pRecord->CurStockAmount - pRecord->BaseStockAmount)
                     / pRecord->FluctuateAmount;
        if (fRefPrice - nSteps * (double)0.01f <= 0.0)
            BSAssertFail();
        nSteps = (pRecord->CurStockAmount - pRecord->BaseStockAmount) / pRecord->FluctuateAmount;
        quot.dwPrice = (DWORD)(__int64)(fRefPrice - nSteps * (double)0.01f);
        if (!dwRefPrice)
            quot.dwBasePrice = 1;
        UpdateQuotationPrice(&quot);

        if (m_mapQuotation.find(pRecord->RefItemID) != m_mapQuotation.end())
            BSAssertFail();
        m_mapQuotation.insert(NPCQuotationMap::value_type(pRecord->RefItemID, quot)); // sub_4C9780
    }

    // Every item of the reference set +0x22C needs a quotation unless the shop lists it.
    if (!g_pGameReferenceData)
        BSAssertFail();
    const std::set<DWORD>& setItem = g_pGameReferenceData->m_set22C;
    std::set<DWORD>::const_iterator itItem = setItem.begin();
    if (!g_pGameReferenceData)
        BSAssertFail();
    for (; itItem != setItem.end(); ++itItem)                            // sub_425080
    {
        DWORD dwRefItemID = *itItem;
        if (m_mapQuotation.find(dwRefItemID) != m_mapQuotation.end())
            continue;
        if (m_pShop->HasRefItem(dwRefItemID))
            continue;

        if (!g_pGameReferenceData)
            BSAssertFail();
        // sub_426110: the object hash +0x68; a missing object is read at NULL as the original.
        typedef CReferenceData::RefObjHashMap RefObjHash;
        const RefObjHash& hashObj = g_pGameReferenceData->m_hashRefObj;
        RefObjHash::const_iterator itObj = hashObj.find(dwRefItemID);
        const RefObjCommon* pObj = (itObj == hashObj.end()) ? NULL : itObj->second;
        const std::string& strCodeName = pObj->CodeName128;
        BSMessageBoxPrintf("Insert %s to the _ItemQuotation table", strCodeName.c_str());
        if (!BSAssertDialog(1596, s_szNPCNPCFile, "FALSE"))
            DebugBreak();
        exit(0);
    }
}

BOOL CGObjNPCNPC::UpdateQuotationPrice(NPC_ITEM_QUOTATION* pQuot)
{
    if (!pQuot->dwBasePrice)
        BSAssertFail();
    CInstanceQuot* pRecord = pQuot->pRecord;
    float fStep = (float)((double)(pRecord->CurStockAmount - pRecord->BaseStockAmount)
                          / pRecord->FluctuateAmount * 0.01);
    float fRate = pRecord->BaseQuot - fStep;
    if (pRecord->Quot_UB < pRecord->Quot_LB)
    {
        NetEngineLog(0x2000001, s_szClamp, (double)pRecord->Quot_LB, (double)pRecord->Quot_UB,
                     s_szNPCNPCFile, 1617);
        fRate = pRecord->Quot_LB;
    }
    if (pRecord->Quot_LB > fRate)
        fRate = pRecord->Quot_LB;
    else if (!(pRecord->Quot_UB > fRate))
        fRate = pRecord->Quot_UB;

    DWORD dwBasePrice = pQuot->dwBasePrice;
    DWORD dwOldPrice = pQuot->dwPrice;
    float fBasePrice = (float)dwBasePrice;
    DWORD dwRate = (DWORD)(__int64)(fRate * 100.0);
    float fRounded = (float)((double)dwRate / 100.0);
    int nDelta = (int)(fRounded * fBasePrice - fBasePrice);                // __ftol2_sse
    if (!(dwBasePrice + nDelta))
        BSAssertFail();
    pQuot->dwPrice = pQuot->dwBasePrice + nDelta;
    return dwOldPrice != pQuot->dwPrice;
}

void CGObjNPCNPC::UpdateAllQuotationPrices()
{
    for (NPCQuotationMap::iterator it = m_mapQuotation.begin(); it != m_mapQuotation.end();
         ++it)                                                          // sub_4CAAA0
        UpdateQuotationPrice(&it->second);
    BroadcastQuotation(NULL);
}

void CGObjNPCNPC::BroadcastQuotation(NPC_ITEM_QUOTATION* pQuot)
{
    CPublisher::ObserverSet& setObservers = m_RelationMgr.m_Publisher.m_setObservers;
    for (CPublisher::ObserverSet::iterator it = setObservers.begin(); it != setObservers.end();
         ++it)                                                          // sub_42A380
    {
        CGObjChar* pChar = (*it)->m_pOwner;
        if (pChar && pChar->IsPC())
            SendQuotation(pChar, pQuot);
    }
}

void CGObjNPCNPC::SendQuotation(CGObjChar* pTarget, NPC_ITEM_QUOTATION* pQuot)
{
    if (!pTarget->IHaveTradeItem())                                     // slot 186
        return;
    CMsg* pMsg = pTarget->AllocMsgForPeer(0x30E0);
    if (!pQuot)
    {
        BYTE byCount = (BYTE)m_mapQuotation.size();
        pMsg->WriteBytes(&byCount, 1);
        for (NPCQuotationMap::iterator it = m_mapQuotation.begin(); it != m_mapQuotation.end();
             ++it)
        {
            DWORD dwRefItemID = it->first;
            pMsg->WriteBytes(&dwRefItemID, 4);
            pMsg->WriteBytes(&it->second.dwPrice, 4);
        }
    }
    else
    {
        BYTE byCount = 1;
        pMsg->WriteBytes(&byCount, 1);
        pMsg->WriteBytes(&pQuot->pRecord->RefItemID, 4);
        pMsg->WriteBytes(&pQuot->dwPrice, 4);
    }
    pTarget->SendMsgToPeer(pMsg);
}

void CGObjNPCNPC::UpdateQuotationStock()
{
    for (NPCQuotationMap::iterator it = m_mapQuotation.begin(); it != m_mapQuotation.end();
         ++it)
    {
        NPC_ITEM_QUOTATION& quot = it->second;
        CInstanceQuot* pRecord = quot.pRecord;
        if (pRecord->CurStockAmount > pRecord->FluctuateAmount)
            pRecord->SetColumn(&InstanceQuotData::CurStockAmount,
                               pRecord->CurStockAmount - pRecord->FluctuateAmount);
        else
            pRecord->SetColumn(&InstanceQuotData::CurStockAmount, 0);

        if (quot.nLowerStock > quot.nUpperStock)
        {
            NetEngineLog(0x2000001, s_szClamp, (double)quot.nLowerStock,
                         (double)quot.nUpperStock, s_szNPCNPCFile, 1759);
            quot.pRecord->SetColumn(&InstanceQuotData::CurStockAmount, quot.nLowerStock);
        }

        int nStock = quot.pRecord->CurStockAmount;
        if (nStock < quot.nLowerStock)
            nStock = quot.nLowerStock;
        else if (nStock >= quot.nUpperStock)
            nStock = quot.nUpperStock;
        quot.pRecord->SetColumn(&InstanceQuotData::CurStockAmount, nStock);
    }
    UpdateAllQuotationPrices();
    SaveQuotations();
}

void CGObjNPCNPC::SaveQuotations()
{
    for (NPCQuotationMap::iterator it = m_mapQuotation.begin(); it != m_mapQuotation.end();
         ++it)
    {
        CInstanceQuot* pRecord = it->second.pRecord;
        if (!pRecord->m_qwDirty)
            continue;
        std::string strQuery;
        if (pRecord->BuildUpdate(strQuery, 2) == 1 && strQuery.size())  // sub_9742D0
            AQ_BrutalQuery::Post(strQuery);                             // sub_442120
    }
}

__int64 CGObjNPCNPC::CalcSellPrice(CGItem* pItem, CGObjChar* pSeller, int nCount,
                                   __int64* pnProfit, __int64* pnTax)
{
    if (!pItem)
        return 0;

    __int64 nGet = 0;
    *pnProfit = 0;
    if (pItem->IsSpecialty())
    {
        if (HasAvailableInteraction(13) == 1)
        {
            *pnProfit = GetRefPriceOf(pItem, nCount);
            nGet = (__int64)((double)*pnProfit * 0.75);
        }
        else if (IsShopItem(pItem) == 1)
        {
            goto NormalPrice;
        }
        else
        {
            if (!pItem->IsCreatedBy(pSeller))
            {
                LogPrintf(0x2000000,
                          "Trying to sell stolen Item to special merchant! [CharName: %s, NPC: %d]",
                          pSeller->GetCharName(), GetRefObjID());
            }
            else
            {
                if (pSeller->IsPC())
                {
                    PC_TRIJOB_BLOCK* pTrijob = &static_cast<CGObjPC*>(pSeller)->m_Trijob;
                    if (pTrijob && pTrijob->GetJobType() == 1)
                    {
                        static_cast<PC_TRIJOB_BLOCK*>(pTrijob)->SetSafeTradeStatus(0);
                        static_cast<CGObjPC*>(pSeller)->SendTrijobState(0x40);
                    }
                }
                NPC_ITEM_QUOTATION* pQuot = FindQuotation(pItem->GetRefObjID());
                if (!pQuot)
                {
                    LogPrintf(0x1000000, "CANNOT FIND QUOT DATA : (RefItemID %d)",
                              pItem->GetRefObjID());
                    goto NormalPrice;
                }
                pQuot->pRecord->SetCurStockAmount(pQuot->pRecord->CurStockAmount + nCount);
                if (pQuot->pRecord->CurStockAmount > pQuot->nUpperStock)
                    pQuot->pRecord->SetCurStockAmount(pQuot->nUpperStock);
                DWORD dwGet = pQuot->dwPrice * nCount;
                DWORD dwBase = pQuot->dwBasePrice * nCount;
                nGet = (unsigned __int64)dwGet;
                *pnProfit = (__int64)((unsigned __int64)dwGet - (unsigned __int64)dwBase);
                if (UpdateQuotationPrice(pQuot) == 1)
                    BroadcastQuotation(pQuot);
            }
        }
        // A stolen specialty gets nothing (the tax of 0 is still asked).
        if (*pnProfit < 0)
            *pnProfit = 0;
        *pnTax = GetFortressTax(((CGObjPC*)pSeller)->GetGuildID(), nGet);
        return nGet - *pnTax;
    }

    if (pItem->IsEquip())
    {
        WORD wID = 0;
        WORD wHigh;
        DWORD dwValue;
        if (pItem->FindMagParam(0x6E726570 /* 'nrep' */, &wHigh, &dwValue, NULL, &wID) != -1)
            return 1;
    }

NormalPrice:
    {
        const BYTE* pRef = NPCQuot_GetRef(pItem);
        if (!pRef)
            BSAssertFail();
        DWORD dwPrice = (DWORD)((const RefObjCommon*)pRef)->SellPrice * nCount;
        __int64 nPrice = (unsigned __int64)dwPrice;
        *pnTax = GetFortressTax(((CGObjPC*)pSeller)->GetGuildID(), nPrice);
        return nPrice - *pnTax;
    }
}

BOOL CGObjNPCNPC::CanTradeItem(CGItem* pItem)
{
    if (!HasAvailableInteraction(1))
        return 0;
    if (pItem->IsSpecialty() && !HasAvailableInteraction(12))
        return 0;
    return 1;
}

void CGObjNPCNPC::GetSpecialTradeQuestName(std::string* pstrName)
{
    pstrName->clear();
    const char* pszCodeName = GetCodeName();
    std::string strCode(pszCodeName, strlen(pszCodeName));
    if (strCode == "NPC_CH_SPECIAL2")
        pstrName->assign("QNO_TRADE_CH_SPECIAL2_1", 0x17);
    else if (strCode == "NPC_WC_SPECIAL2")
        pstrName->assign("QNO_TRADE_WC_SPECIAL2_1", 0x17);
    else if (strCode == "NPC_TK_SPECIAL")
        pstrName->assign("QNO_TRADE_TK_SPECIAL_1", 0x16);
    else if (strCode == "NPC_RM_SPECIAL")
        *pstrName = "QNO_TRADE_RM_SPECIAL_1";
    else if (strCode == "NPC_AM_SPECIAL")
        *pstrName = "QNO_TRADE_AM_SPECIAL_1";
}

INT_PTR CGObjNPCNPC::SetTalkMenuTitle(DWORD_PTR dwTitle)
{
    if (!dwTitle)
    {
        BSAssertFail();
        return 0;
    }
    m_dwTalkMenuTitle = dwTitle;
    return dwTitle;
}

BOOL CGObjNPCNPC::RegisterTalkMenuItem(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3)
{
    if (!dwArg1)
        BSAssertFail();
    GOBJ_TALK_MENU_ITEM item;
    item.adw[0] = dwArg1;
    item.adw[1] = dwArg2;
    item.adw[2] = dwArg3;
    m_vecTalkMenu.push_back(item);                                      // sub_4C99A0
    // The original returns eax of the push_back helper (an address, never 0).
    return TRUE;
}

int CGObjNPCNPC::IsFirstTalkMenuEnable()
{
    if (m_dwTalkMenuTitle && !m_vecTalkMenu.empty())
        return 1;
    return 0;
}

void CGObjNPCNPC::Update(float fElapsed)
{
    CGObj::Update(fElapsed);
}

BOOL CGObjNPCNPC::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                             DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    if (!CGObjNPC::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5) || !InitShop())
        return 0;
    InitParams();                                                       // slot 345
    PostInitialize();                                                   // slot 215

    // The interactions of the reference object (the set +0x90, when +0x190 is set).
    const RefObjCommon* pRef = (const RefObjCommon*)NPCNPC_GetRef(this);
    if (pRef->pTeleport)
    {
        const std::set<BYTE>& setKind = pRef->TeleportFlags;
        for (std::set<BYTE>::const_iterator it = setKind.begin(); it != setKind.end(); ++it)
        {
            if (!HasAvailableInteraction(*it))
                m_setInteraction.insert(*it);                           // sub_486FE0
        }
    }

    if (!g_pMainProcess)
        BSAssertFail();
    BYTE byTeenage = g_pMainProcess->m_ShardInfo.bTeenage;              // +0x42404

    const char* pszCodeName = GetCodeName();
    std::string strCode(pszCodeName, strlen(pszCodeName));
    const char* pszCode = strCode.c_str();

    NPCNPC_ApplyRules(this, pszCode, s_aRuleFirst, _countof(s_aRuleFirst));
    if (NPCNPC_ContainsAny(pszCode, s_apszAgent, _countof(s_apszAgent)) && byTeenage == 1)
        SetBodyMode(4, 0xFF, 0.0f, 0);
    NPCNPC_ApplyRules(this, pszCode, s_aRuleSecond, _countof(s_aRuleSecond));

    if (strstr(pszCode, "NPC_BATTLE_ARENA_MANAGER"))
        AddAvailableInteraction(0x21);
    else if (strstr(pszCode, "NPC_BATTLE_ARENA_EXCHANGER"))
        AddAvailableInteraction(0x22);
    if (strstr(pszCode, "NPC_OPEN_MARKET_JUEL"))
        AddAvailableInteraction(0x23);
    if (strstr(pszCode, "NPC_FWORLD_RECALL_PARTY"))
        AddAvailableInteraction(0x27);
    if (strstr(pszCode, "NPC_INS_EXIT_TELEPORT"))
        AddAvailableInteraction(0x29);
    if (NPCNPC_IsSameName(pszCode, "NPC_SIEGE_DUNGEON_TELEPORT"))
        AddAvailableInteraction(0x28);

    if (byTeenage)
    {
        LogPrintf(0x1000000, "%s", strCode.c_str());
        if (!_stricmp(strCode.c_str(), "NPC_CH_GACHA_MACHINE")
            || !_stricmp(strCode.c_str(), "NPC_CH_GACHA_OPERATOR"))
            SetBodyMode(4, 0xFF, 0.0f, 0);

        // A link of the reference object to "GATE_TD" removes interaction 8.
        const RefTeleportRow* pLinks = pRef->pTeleport;
        if (pLinks)
        {
            const std::vector<RefTeleLink*>& vecLink = pLinks->vecLink;
            int nCount = (int)vecLink.size();
            for (int i = 0; i < nCount; ++i)
            {
                const RefTeleLink* pLink = vecLink[i];
                if (!pLink)
                    continue;
                const RefTeleportRow* pTarget = pLink->pTargetTeleport;
                if (!pTarget)
                    continue;
                const std::string& strName = pTarget->CodeName128;
                if (NPCNPC_IsSameName(strName.c_str(), "GATE_TD"))
                {
                    RemoveAvailableInteraction(8);
                    break;
                }
            }
        }
    }
    else
    {
        if (!g_pGameReferenceData)
            BSAssertFail();
        const RefGachaNpcMapData* pEntry = MapFindValue(
            ((CReferenceData*)g_pGameReferenceData)->m_mapGachaNpcMap,
            (DWORD)GetRefObjID());                                      // sub_4CCB70
        if (pEntry && pEntry->Service)
            AddAvailableInteraction(0x11);
        if (strstr(strCode.c_str(), "NPC_CH_GACHA_OPERATOR"))
            AddAvailableInteraction(0x12);
    }
    return 1;
}

void CGObjNPCNPC::FreeToPool(CGObj** ppObj)
{
    GObjPool_Delete(s_Pool, ppObj, "CGObjNPCNPC");
}

void CGObjNPCNPC::Release()
{
    for (size_t i = 0; i < m_vecStorage.size(); ++i)
        m_vecStorage[i].Clear();                                        // sub_4B75D0
    m_vecStorage.erase(m_vecStorage.begin(), m_vecStorage.end());

    for (NPCCharDataHashMap::iterator it = m_hashCharData.begin(); it != m_hashCharData.end();
         ++it)
        CharDataVector_Release(&it->second);                            // sub_431420
    m_hashCharData.clear();

    // The quotation rows go back to instance table 9.
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pTable = g_pShardDB->GetTable(9);
    if (pTable && !m_mapQuotation.empty())
    {
        for (NPCQuotationMap::iterator it = m_mapQuotation.begin(); it != m_mapQuotation.end();
             ++it)
        {
            if (!it->second.pRecord)
                BSAssertFail();
            ((CDBTable*)pTable)->FreeRecord(it->second.pRecord);          // sub_972210
        }
        m_mapQuotation.clear();
    }
    CGObjNPC::Release();
}

void CGObjNPCNPC::WriteToStream(CByteStream* pStream, int nMode)
{
    CGObjNPC::WriteToStream(pStream, nMode);
}

void CGObjNPCNPC::WriteVitalInfo(BYTE byMode, CMsg* pMsg)
{
    BYTE byValue = 0;
    pMsg->WriteBytes(&byValue, 1);
}

void CGObjNPCNPC::OnTalkStart(CGObj* pTalker)
{
    if (!IsFirstTalkMenuEnable())
        return;
    std::set<BYTE>::iterator it = m_setInteractionPerGObj.find(2);
    if (it != m_setInteractionPerGObj.end() && !pTalker->IsFirstTalkMenuEnable())
        m_setInteractionPerGObj.erase(it);                              // sub_488650
}

BOOL CGObjNPCNPC::InitShop()
{
    if (!g_pGameReferenceData)
        BSAssertFail();
    const RefShopGroup* pShopRef = g_pGameReferenceData->FindShopGroupByNPC(GetRefObjID());
    if (!pShopRef)
        return 1;
    if (m_pShop)
        BSAssertFail();
    if (!g_pShopFactory)
        BSAssertFail();
    // The group comes from CGShopFactory's slot 1, a CGShopAppGroup.
    m_pShop = static_cast<CGShopAppGroup*>(
        g_pShopFactory->AddGroup(pShopRef));                           // sub_411BC0
    if (!m_pShop)
    {
        BSAssertFail();
        return 0;
    }
    m_pShop->m_pNPC = this;
    AddAvailableInteraction(1);
    DWORD dwKey = 0x46C;
    if (m_pShop->HasGoodsOfKey(&dwKey))
    {
        AddAvailableInteraction(0x0C);
        LoadQuotations();                                               // sub_4C8220
    }
    return 1;
}

// sub_4C93D0 (__stdcall NPC, player; CGObjChar::vf227): an NPC with interaction 0x17 (kind 0),
// 0x19 (1), 0x1A (2) or 0x1B (4) in a siege world keeps the interactions of this talk only when
// the player's guild passes the fortress checks; otherwise the set +0x1C78 is emptied.
void CGObjNPC::PrepareTalk(CGObjChar* pNPC, CGObjChar* pPC)
{
    std::set<BYTE>& setInteraction = pNPC->m_setInteractionPerGObj;
    int nKind = 0;
    if (setInteraction.find(0x17) == setInteraction.end())
    {
        if (setInteraction.find(0x19) != setInteraction.end())
            nKind = 1;
        else if (setInteraction.find(0x1A) != setInteraction.end())
            nKind = 2;
        else if (setInteraction.find(0x1B) != setInteraction.end())
            nKind = 4;
        else
            return;
    }

    if (!g_pGameWorldMgr)
        BSAssertFail();
    GOBJ_POSITION pos;
    if (!g_pGameWorldMgr->IsSiegeWorld(*(DWORD*)pNPC->GetWorldID(&pos)))  // sub_5F88F0
        return;
    if (!g_pGameWorldMgr)
        BSAssertFail();
    DWORD dwFortressID =
        g_pGameWorldMgr->OnLoginInSiegeWorld(pPC->GetWorldID(&pos)->wGameWorldID);  // sub_5F8920

    BOOL bKeep;
    if (!nKind)
    {
        if (!g_pSiegeFortressMgr)
            BSAssertFail();
        DWORD dwGuildID = ((CGObjPC*)pPC)->GetGuildID();
        if (g_pSiegeFortressMgr->Sub6353F0(dwFortressID, dwGuildID))
            return;
        dwGuildID = ((CGObjPC*)pPC)->GetGuildID();
        bKeep = GetSingleton_CSiegeFortressMgr()->Sub635440(dwFortressID,
                                           dwGuildID);
    }
    else
    {
        if (!g_pSiegeFortressMgr)
            BSAssertFail();
        DWORD dwGuildID = ((CGObjPC*)pPC)->GetGuildID();
        bKeep = g_pSiegeFortressMgr->Sub6353F0(dwFortressID, dwGuildID)
                && GetSingleton_CSiegeFortressMgr()->Sub6353C0(dwFortressID,
                                              nKind);
    }
    if (!bKeep)
        setInteraction.clear();
}

// sub_4C95C0 (NPC in eax, out pushed; CGObjChar::vf227): for interaction 0x1F the WORD of slot
// 405 of the fortress structure of the NPC's event zone (the zone of the reference string +0x48;
// its fortress by the world name +0x6C, its structure by the spot ID +0). FALSE without one;
// a missing zone is logged and asserted.
BOOL CGObjNPC::Sub4C95C0(CGObjChar* pNPC, WORD* pwOut)
{
    std::set<BYTE>& setInteraction = pNPC->m_setInteractionPerGObj;
    if (setInteraction.find(0x1F) == setInteraction.end())
        return 0;
    const BYTE* pRef = NPCReq_GetRef(pNPC);
    if (!pRef)
        return 0;
    if (!g_pGameReferenceData)
        BSAssertFail();
    const std::string& strZone = ((const RefObjCommon*)pRef)->OrgObjCodeName128;
    const BYTE* pZone = g_pGameReferenceData->FindEventZoneByName(strZone);
    if (!pZone)
    {
        const std::string& strCodeName = ((const RefObjCommon*)pRef)->CodeName128;
        LogPrintf(0x1000000,
                  "Siege Fortress Pulley CodeName is not registered!!. _RefObjCommon[CodeName = "
                  "%s, ObjCodeName = %s] exist, but _RefEventZone.ZoneName[%s] is not exist!",
                  strCodeName.c_str(), strZone.c_str(), strZone.c_str());
        BSAssertFail();
        return 0;
    }
    if (!g_pGameReferenceData)
        BSAssertFail();
    DWORD dwFortressID =
        g_pGameReferenceData->FindFortressIDOfWorld(
            ((const RefTeleportLinkedEvent*)pZone)->astrParam[1]);  // sub_4A21E0
    if (!g_pSiegeFortressMgr)
        BSAssertFail();
    CSiegeFortress* pFortress = g_pSiegeFortressMgr->FindFortress(dwFortressID);
    if (!pFortress)
        return 0;
    CGObj* pStruct = pFortress->FindStruct(*(const DWORD*)pZone);  // sub_62A3F0
    if (!pStruct)
        return 0;
    *pwOut = ((CGObjSiegeStruct*)pStruct)->GetState();                // slot 405
    return 1;
}

void CMsgStream::AttachBuffer(CStreamBuffer* pBuffer)
{
    m_pSource = pBuffer;
    m_nWritePos = pBuffer->m_nWritePos;
    m_nReadPos = pBuffer->m_nReadPos;
    m_dw08 = 0;
    m_nCapacity = pBuffer->m_nCapacity;
    if (pBuffer->m_nCapacity <= 0)
        BSAssertFail();
    m_pBuffer = pBuffer->m_pBuffer;
}

void CMsgStream::DetachBuffer(CStreamBuffer* pBuffer)
{
    if (m_nReadPos != pBuffer->m_nReadPos)
        pBuffer->m_nReadPos = m_nReadPos;
    if (m_nWritePos != pBuffer->m_nWritePos)
    {
        if (m_nWritePos < 0 || m_nWritePos >= pBuffer->m_nCapacity)
            BSAssertFail();
        pBuffer->m_nWritePos = m_nWritePos;
    }
    m_pSource = NULL;
    m_nWritePos = 0;
    m_nReadPos = 0;
    m_dw08 = 0;
    m_nCapacity = 0;
    m_pBuffer = NULL;
}

// sub_4CC460. The loop counts the entries itself (at most the size of the map).
const BYTE* CReferenceData::FindEventZoneByName(const std::string& strName)
{
    CReferenceData::RefEventZoneMap& map = m_mapEventZone;
    size_t nCount = map.size();
    size_t nIndex = 0;
    CReferenceData::RefEventZoneMap::iterator it = map.begin();
    while (nIndex < nCount)
    {
        const RefEventZoneRow* pZone = it->second;
        const char* pszName = strName.c_str();
        int nNameLength = lstrlenA(pszName);
        const char* pszZone = pZone->CodeName128.c_str();
        if (CompareStringA(0x400, 0x10001, pszZone, lstrlenA(pszZone), pszName, nNameLength) ==
            CSTR_EQUAL)
        {
            return (const BYTE*)pZone;
        }
        ++nIndex;
        ++it;
    }
    return NULL;
}

// sub_4CC5A0
void CInstanceQuot::SetCurStockAmount(int nAmount)
{
    SetColumn(&InstanceQuotData::CurStockAmount, nAmount);
}

// sub_4CC780. BUG(GS-611): only the first four characters are compared ("LOSE..." matches).
BOOL RefGachaCode::IsLose() const
{
    return HasPrefixNoCase(this->CodeName128.c_str(), "LOSE");
}

// sub_4CCA10 (the constant "WIN" 0xAEFCCC). BUG(GS-611): a prefix test as RefGachaCode_IsLose.
BOOL RefGachaCode::IsWin() const
{
    return HasPrefixNoCase(this->CodeName128.c_str(), "WIN");
}

// sub_4CC5D0. The lookups are MapFindValue instances (sub_4CC650 the gacha codes, sub_4CC7C0 the
// reward sets).
const RefGachaItemSetRow* CReferenceData::RollLoseReward(DWORD dwKey, WORD wRoll)
{
    if (wRoll >= 10000)
        BSAssertFail();
    CReferenceData* pData = this;
    const RefGachaCode* pCode = MapFindValue(pData->m_mapGachaCode, dwKey);
    if (!pCode)
        return NULL;
    if (!pCode->IsLose())
        return NULL;
    CReferenceData::RefWinLoseRewardSetMap* pSet = MapFindValue(pData->m_mapWinLoseReward, dwKey);
    if (!pSet)
        return NULL;
    CReferenceData::RefWinLoseRewardSetMap::iterator it = pSet->lower_bound(wRoll);
    return it->second;
}

// sub_4CC9D0 (sub_4CC650, sub_4CCA10, sub_4CC7C0, then the find sub_4CCA50 of the set)
const RefGachaItemSetRow* CReferenceData::FindWinReward(DWORD dwKey, DWORD dwItemKey)
{
    CReferenceData* pData = this;
    const RefGachaCode* pCode = MapFindValue(pData->m_mapGachaCode, dwKey);
    if (!pCode)
        return NULL;
    if (!pCode->IsWin())
        return NULL;
    CReferenceData::RefWinLoseRewardSetMap* pSet = MapFindValue(pData->m_mapWinLoseReward, dwKey);
    if (!pSet)
        return NULL;
    return MapFindValue(*pSet, dwItemKey);
}

// sub_4CCAA0
const RefShopGroup* CReferenceData::FindShopGroupByNPC(DWORD dwRefObjID)
{
    CReferenceData::RefShopGroupMap& map = m_mapShopGroup;
    for (CReferenceData::RefShopGroupMap::iterator it = map.begin(); it != map.end(); ++it)
    {
        if (it->second->RefNPCID == dwRefObjID)
            return it->second;
    }
    return NULL;
}

// sub_4CCB50
int RefTeleportRow::GetLinkCount() const
{
    return (int)this->vecLink.size();
}

// 0x4CCB10 (j_STL_vector_Xran_59)
RefTeleLink* RefTeleportRow::GetLink(int nIndex) const
{
    if (nIndex < 0 || (size_t)nIndex >= this->vecLink.size())
        return NULL;
    return this->vecLink[nIndex];
}

#undef NPCNPC_RULE1
#undef NPCNPC_RULE2
