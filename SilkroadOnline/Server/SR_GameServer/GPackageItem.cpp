#include "SR_GameServer/GPackageItem.h"

#include <string.h>

#include <string>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/GameTime.h"
#include "SR_GameServer/GameExtern.h"          // g_pManager_D6A9B4, CReferenceData::FindObjByCodeName
#include "SR_GameServer/GameServerExtern.h"    // GetSingleton_CGameReferenceData
#include "SR_GameServer/EventArg.h"            // CGameWorldMgr::Broadcast

#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/MainProcess.h"          // GetSingleton_CMainProcess
#include "SR_GameServer/TrijobMgr.h"            // CGObjPC::GetCartValueLimit
#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GObjPoolT.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/PCClientConfig.h"        // g_PCDataStream
#include "Common/Framework/MassiveMsg.h"     // g_pBSNet
#include "EngineCommon/EngineMath.h"            // Vector3, RegionID::GetOffsetChecked
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/RefDataMisc.h"           // RefObjItem_GetSpecialItemIDSet
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery_Trijob.h"
#include "SR_GameServer/Formulae.h"             // GetSingleton_CFormulae
#include "SR_GameServer/GameTime.h"             // CharData
#include "SR_GameServer/GameWorldExtern.h"      // CGObj::GetPlace, CGObjPC::HasServiceEntry
#include "SR_GameServer/GItemExpendable.h"      // CTimedJobManager::HasEntry
#include "SR_GameServer/GItemStorage.h"
#include "SR_GameServer/GObjNPCNPC.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/InstanceItem.h"         // STORAGE_UPDATE, CBuyBackList, GameDBJob_Post
#include "SR_GameServer/Party.h"
#include "SR_GameServer/ServiceCondition.h"     // SC_CheckAll, SC_CheckItemConditions
#include "SR_GameServer/ShopAppFactory.h"       // SpecialItemSet_Contains
#include "SR_GameServer/Transaction.h"          // GetSingleton_CLogBuilder

// 0xD6A9B0 (set by the constructor, cleared by the destructor).
CManager_D6A9B0* g_pManager_D6A9B0 = NULL;

// 0xD155E8: sub_614800 is its dynamic initializer, sub_614870 its destructor.
CManager_D6A9B0 g_Manager_D6A9B0;

// sub_614800: the map is built after 0xD6A9B0 is set; nothing reads it in between.
CManager_D6A9B0::CManager_D6A9B0()
{
    if (g_pManager_D6A9B0)
        BSAssertFail();
    g_pManager_D6A9B0 = this;
}

// sub_614870: the binary clears 0xD6A9B0 after the map; nothing runs in between.
CManager_D6A9B0::~CManager_D6A9B0()
{
    g_pManager_D6A9B0 = NULL;
}

// sub_6149E0
void CManager_D6A9B0::WriteToPCDataStream()
{
    DWORD dwCount = 0;
    for (std::map<DWORD, DWORD>::iterator it = m_map.begin(); it != m_map.end(); ++it)
    {
        if (it->second)
            ++dwCount;
    }
    if (dwCount > 0xFF)
        BSAssertFail();
    g_PCDataStream.Write<BYTE>((BYTE)dwCount);
    for (std::map<DWORD, DWORD>::iterator it = m_map.begin(); it != m_map.end(); ++it)
    {
        if (it->second)
            g_PCDataStream.Write<DWORD>(it->first);
    }
}

// sub_614900: the lookup is a find (STL_tree_LowerBound_3); the value is compared as the
// zero-extended BYTE.
void CManager_D6A9B0::OnMsg34BA(DWORD dwKey, BYTE byValue)
{
    std::map<DWORD, DWORD>::iterator it = m_map.find(dwKey);
    if (it == m_map.end())
    {
        m_map.insert(std::map<DWORD, DWORD>::value_type(dwKey, byValue));
    }
    else
    {
        if (it->second == byValue)
            return;
        it->second = byValue;
    }
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(0x34BA);
    pMsg->WriteBytes(&dwKey, 4);
    pMsg->WriteBytes(&byValue, 1);
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->Broadcast(pMsg);
}

// sub_6159E0
BOOL CManager_D6A9B4::HasRefObj(DWORD dwRefObjID)
{
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        if ((*it)->dwRefObjID == dwRefObjID)
            return TRUE;
    }
    return FALSE;
}

// sub_615A20
WORD CManager_D6A9B4::GetFixedDamage(DWORD dwRefObjID)
{
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        if ((*it)->dwRefObjID == dwRefObjID)
            return (*it)->wFixedDamage;
    }
    return 0;
}

// sub_615A60 (in ecx, RefObjID in esi; CGObjMob::vf398): the +0x20 value of the first entry of
// the RefObjID, 0 without one.
int CManager_D6A9B4::GetEntryValue20(DWORD dwRefObjID)
{
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        if ((*it)->dwRefObjID == dwRefObjID)
            return (int)(*it)->dw20;
    }
    return 0;
}

// sub_615AA0 (chunk 94): the sum is kept as a float (stored after every add).
DWORD CManager_D6A9B4::GetTotalWeight()
{
    float fSum = 0.0f;
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        if ((*it)->dwEnabled == 1)
            fSum = (*it)->fWeight + fSum;
    }
    if (!(fSum <= 100.0))
        return (DWORD)(__int64)fSum;
    return 100;
}

// 0xD6A9B4 (set by the constructor, cleared by the destructor).
CManager_D6A9B4* g_pManager_D6A9B4 = NULL;

// 0xD155F4: sub_6156F0 is its dynamic initializer (the constructor with this = 0xD155F4).
CManager_D6A9B4 g_Manager_D6A9B4;

// sub_6156F0
CManager_D6A9B4::CManager_D6A9B4()
{
    if (g_pManager_D6A9B4)
        BSAssertFail();
    g_pManager_D6A9B4 = this;
}

// sub_615760
CManager_D6A9B4::~CManager_D6A9B4()
{
    Clear();
    // The vector frees its buffer.
    g_pManager_D6A9B4 = NULL;
}

// sub_615860
void CManager_D6A9B4::Clear()
{
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        operator delete(*it);
    }
    m_vecEntry.clear();
}

// sub_6159A0
BOOL CManager_D6A9B4::HasKey(DWORD dwKey)
{
    for (std::vector<AI_SPAWN_ENTRY*>::iterator it = m_vecEntry.begin(); it != m_vecEntry.end();
         ++it)
    {
        if ((*it)->dw00 == dwKey)
            return TRUE;
    }
    return FALSE;
}

// sub_6158D0
BOOL CManager_D6A9B4::AddEntry(AI_SPAWN_ENTRY* pEntry)
{
    if (!pEntry)
    {
        BSAssertFail();
        return FALSE;
    }
    if (HasKey(pEntry->dw00) == TRUE)
        return FALSE;
    m_vecEntry.push_back(pEntry);
    return TRUE;
}

// sub_615B20
BOOL AI_SPAWN_ENTRY::InitSnowman(float fWeight)
{
    const BYTE* pRef;
    {
        std::string strCodeName("MOB_EV_WINTER_SNOWMAN");
        pRef = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    }
    if (!pRef)
        return BSAssertFail();
    this->fWeight = fWeight;
    dwEnabled = 1;
    dw00 = 20000;
    dw08 = 1;
    *(DWORD*)&wFixedDamage = 1;         // the WORDs +1C / +1E as one DWORD
    dw20 = 1;
    dwKind = 1;
    *(DWORD*)&byKind = 0;               // +18 .. +1B
    dwRefObjID = (DWORD)((const RefObjCommon*)pRef)->ID;
    return TRUE;
}

// sub_615910
BOOL CManager_D6A9B4::AddSnowmanEntry(float fWeight)
{
    AI_SPAWN_ENTRY* pEntry = (AI_SPAWN_ENTRY*)operator new(sizeof(AI_SPAWN_ENTRY));
    if (pEntry)
    {
        memset(pEntry, 0, sizeof(AI_SPAWN_ENTRY));
        pEntry->InitSnowman(fWeight);
    }
    return AddEntry(pEntry);
}

// sub_6157E0
void CManager_D6A9B4::Initialize()
{
    m_vecEntry.clear();
    if (g_bWinterEvent2009 == 1 && !AddSnowmanEntry(50.0f))
    {
        LogPrintf(0x2000001, "Failed to InsertNewSpawnData(). Winter event 2009");
        BSAssertFail();
    }
}

// ---------------------------------------------------------------------------------------------
// CGPackageItem

// CGPackageItem::ctor
CGPackageItem::CGPackageItem()
{
}

// CGPackageItem::dtor
CGPackageItem::~CGPackageItem()
{
}

// CGPackageItem::vf01
int CGPackageItem::Initialize(CShopApp* pOwner, const RefPackageItem* pRef)
{
    CPackageItem::Initialize(pOwner, pRef);
    CreateItems();
    return 1;
}

// CGPackageItem::vf03. With the shard flag +0x42404 of the main process set
// (m_ShardInfo.bTeenage) and a package of one scrap item: an item that is no trade good gives
// 2 when its slot 263 is set; a trade good needs the buyer's cart (2 without), the cart's
// inventory value plus one item must stay within CGObjPC::GetCartValueLimit (0x1893 otherwise),
// and a count that does not fit is cut to what fits (at most 0x7FFF; *pwCount, *pnPrice; 1).
// Everything else goes to the base. The item vector is copied first (the binary's local copy).
WORD CGPackageItem::CalcPrice(__int64* pnPrice, WORD* pwCount, void* pBuyer)
{
    CGObjPC* pPC = (CGObjPC*)pBuyer;
    if (!GetSingleton_CMainProcess()->m_ShardInfo.bTeenage)
        return CPackageItem::CalcPrice(pnPrice, pwCount, pBuyer);
    std::vector<CGItem*> vecItems(m_vecItems);
    if (m_pRef->m_vecAssignedScrapOfPackageItems.size() != 1)
        return CPackageItem::CalcPrice(pnPrice, pwCount, pBuyer);
    CGItem* pItem = vecItems.at(0);
    if (!pItem->IsSpecialty())
    {
        if (pItem->IsJobSuitType2())
            return 2;
        return CPackageItem::CalcPrice(pnPrice, pwCount, pBuyer);
    }
    if (!pPC || !pPC->m_COSManager.GetCart())
        return 2;
    __int64 nPrice = pItem->GetRefPrice();
    __int64 nValue = pPC->m_COSManager.GetCart()->GetInventoryValue();
    __int64 nLimit = pPC->GetCartValueLimit();
    if (nValue + nPrice > nLimit)
        return 0x1893;
    // A trade good whose reference price is 0 always fits.
    if (!nPrice || nValue + *pnPrice <= nLimit)
        return CPackageItem::CalcPrice(pnPrice, pwCount, pBuyer);
    __int64 nCount = (nLimit - nValue) / nPrice;
    if (nCount < 0)
        return 0x1893;
    if (nCount >= 0x7FFF)
        nCount = 0x7FFF;
    else if (!nCount)
        return 0x1893;
    *pwCount = (WORD)nCount;
    *pnPrice = nCount * nPrice;
    return 1;
}

// sub_6161C0
BOOL CGPackageItem::CreateItems()
{
    IGObj* pOwnerObj = static_cast<CGShop*>(m_pOwner)->GetNPC();
    CDBRecordList::iterator it = m_listRecord.begin();
    while (it != m_listRecord.end())
    {
        DWORD dwPlace = 0x00010001;
        if (pOwnerObj)
        {
            GOBJ_POSITION pos;
            dwPlace = *(const DWORD*)pOwnerObj->GetWorldID(&pos);
        }
        CGItem* pItem = (CGItem*)CGObjFactory::CreateNPC(dwPlace, *it, NULL, NULL, 1);
        if (!pItem)
            return FALSE;
        if (!pItem->IsGold())
        {
            if (!pItem->m_pRecord->m_pRefObj)
                BSAssertFail();
            int nMaxStack = ((const RefObjItem*)pItem->m_pRecord->m_pRefObj)->MaxStack;
            if (pItem->GetStockCount() > nMaxStack)
            {
                LogPrintf(0x2000000,
                          "Stoackable Item count is exceeded maximum count! [PackageItemID: %s, "
                          "ItemCodeName: %s]",
                          m_pRef->CodeName128.c_str(), pItem->GetCodeName());
                if (!pItem->m_pRecord->m_pRefObj)
                    BSAssertFail();
                pItem->SetStockCount(((const RefObjItem*)pItem->m_pRecord->m_pRefObj)->MaxStack);
                BSAssertFail();
            }
        }
        m_vecItems.push_back(pItem);
        it = m_listRecord.erase(it);
    }
    return TRUE;
}

// 0x616E50
CGItem* CGPackageItem::GetFirstItem() const
{
    if (m_vecItems.empty())
        return NULL;
    return m_vecItems.at(0);
}

// ---------------------------------------------------------------------------------------------
// CShopAppGroup (ServerCommon\ShopApp.h; its destructor lies in this file's range)

// CShopAppGroup::dtor (0x616880, chunk 94): the stock quantity map is emptied in the body (the
// inlined clear), then the members: the two maps and the vector's buffer (the shop
// applications are not freed).
CShopAppGroup::~CShopAppGroup()
{
    m_mapStockQuantity.clear();
}

// ---------------------------------------------------------------------------------------------
// CShopAppFactory (ShopAppFactory.h; the slot's body lies in this file's range)

// sub_616A00 (chunk 94): ReleaseGroups (a direct call), then the map.
CShopAppFactory::~CShopAppFactory()
{
    CShopAppFactory::ReleaseGroups();
}

// CShopAppFactory::vf02 (0x616AC0, chunk 79). The map is emptied after the loop, as in the
// binary (the deleted groups stay in it until then).
void CShopAppFactory::ReleaseGroups()
{
    for (ShopAppGroupMap::iterator it = m_mapGroup.begin(); it != m_mapGroup.end(); ++it)
    {
        CShopAppGroup* pGroup = it->second;
        if (pGroup)
            delete pGroup;
    }
    m_mapGroup.clear();
}

// CGShopAppGroup::vf00 (0x616BE0, chunk 94)
CShopApp* CGShopAppGroup::CreateShopApp()
{
    return new CGShop;
}

// sub_616CA0 (chunk 94; the PRE94 row "inline" had no body in the rewrite): the vftable, then
// the base's destructor.
CGShopAppGroup::~CGShopAppGroup()
{
}

// ---------------------------------------------------------------------------------------------
// CGShop

// CGShop::vf00
CPackageItem* CGShop::CreatePackageItem()
{
    return new CGPackageItem;
}

// CGShop::vf02
int CGShop::Initialize(CShopAppGroup* pGroup, const RefShop* pRefShop)
{
    CShopApp::Initialize(pGroup, pRefShop);
    return 1;
}

// CGShop::vf03
int CGShop::LoadGoods()
{
    CShopApp::LoadGoods();
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The shop operations (chunk 77: the pending shop rows of chunks 43 and 75)

// The stock quantity record (CShopApp::LoadStockQuantity).
CInstanceShopItemStockQuantity* CPackageItem::GetStockRecord() const
{
    return static_cast<CInstanceShopItemStockQuantity*>(m_pRecord18);
}

namespace
{

// The reference data of the game server (0xD6AA14) has the CReferenceData layout.
CReferenceData* Shop_GetRefData()
{
    return GetSingleton_CGameReferenceData();
}

// The price list of a storage update (STORAGE_UPDATE_LIST, sub_42FAB0 resets it) is a RefPrice:
// the currency mask, then the 16 amounts.
C_ASSERT(sizeof(STORAGE_UPDATE_LIST) == sizeof(RefPrice));

RefPrice* Shop_GetUpdatePrice(STORAGE_UPDATE* pUpdate)
{
    return reinterpret_cast<RefPrice*>(&pUpdate->m_List);
}

// The token stacks of the kind (refreshed from the inventory): FALSE without stacks, else the
// sum of their counts in *pdwCount (the loop of each token currency of CGShop::CheckPayment).
BOOL Shop_GetTokenCount(CGObjPC* pPC, int nKind, DWORD* pdwCount)
{
    std::vector<GOBJPC_TOKEN>* pTokens = pPC->GetTokens(nKind, 1);
    if (!pTokens || pTokens->empty())
        return FALSE;
    DWORD dwCount = 0;
    for (size_t i = 0; i < pTokens->size(); ++i)
        dwCount += pTokens->at(i).nCount;
    *pdwCount = dwCount;
    return TRUE;
}

// The distance check of a trade good: the cart of the player at most 1000 away (the cart is not
// tested; the binary reads it as it is).
BOOL Shop_IsCartTooFar(CGObjPC* pPC)
{
    CGObjCOS* pCart = pPC->m_COSManager.GetCart();
    Vector3 vOffset;
    RegionID::GetOffsetChecked(&vOffset, &pCart->GetPlace().pos, &pPC->GetPlace().pos,
                               &pPC->GetPlace().wRegionID, &pCart->GetPlace().wRegionID);
    return (double)vOffset.Length() > 1000.0;
}

// The special trade quest of the NPC: FALSE when it has one the player has not achieved.
BOOL Shop_HasSpecialTradeQuest(CGObjNPCNPC* pNPC, CGObjPC* pPC)
{
    std::string strQuest;
    pNPC->GetSpecialTradeQuestName(&strQuest);
    if (strQuest.empty())
        return TRUE;
    return pPC->GetQuestAchievementCountByName((DWORD_PTR)strQuest.c_str()) != 0;
}

// A 64-bit amount the binary asserts to fit an int (0 .. 0x7FFFFFFE).
BOOL Shop_IsIntAmount(__int64 nAmount)
{
    return nAmount >= 0 && nAmount < 0x7FFFFFFF;
}

} // namespace

// sub_616D70
CDateTime CGPackageItem::GetStockPeriodBegin() const
{
    if (!m_pStockPeriod)
        return CDateTime((__time32_t)0);
    const TIMESTAMP_STRUCT& ts = m_pStockPeriod->ts44;
    return CDateTime(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
}

// sub_616DE0
CDateTime CGPackageItem::GetStockPeriodEnd() const
{
    if (!m_pStockPeriod)
        return CDateTime((__time32_t)0);
    const TIMESTAMP_STRUCT& ts = m_pStockPeriod->ts54;
    return CDateTime(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
}

// sub_616FE0
CGObjNPCNPC* CGShop::GetNPC() const
{
    if (!m_pGroup)
        BSAssertFail();
    return static_cast<CGShopAppGroup*>(m_pGroup)->m_pNPC;
}

// sub_616780
CGPackageItem* CGShop::GetPackageItem(WORD wTab, BYTE bySlot)
{
    ShopGoods* pGoods = m_pGoods;
    if (pGoods->empty() || wTab >= (WORD)pGoods->size())
        return NULL;
    ShopTabGoods* pTab = pGoods->at(wTab);
    if (!pTab)
        return NULL;
    if (bySlot >= pTab->size())
        return NULL;
    return static_cast<CGPackageItem*>(pTab->at(bySlot));
}

// sub_617000. The gold amounts go through RefPrice::SetCost (the binary inlines it: the amount
// 0x7FFFFFFFFFFFFFFF is asserted, a second silk price asserted and not stored). A trade good
// whose reference price is 0 always fits the cart.
WORD CGShop::CalcBuyPrice(RefPrice* pPrice, CGPackageItem* pPackageItem, WORD wCount,
                          CGObjPC* pPC, BOOL bWithTax)
{
    if (pPackageItem->m_pRef->m_vecAssignedScrapOfPackageItems.size() == 1)
    {
        if (pPackageItem->m_vecItems.empty())
            return 2;
        CGItem* pItem = pPackageItem->m_vecItems.at(0);
        if (!pItem)
            return 2;
        if (pItem->IsSpecialty() && GetSingleton_CMainProcess()->m_ShardInfo.bTeenage)
        {
            CShopApp::CalcPrice(pPackageItem, pPrice, &wCount, pPC);
            if (!pPC->m_COSManager.GetCart())
                return 2;
            __int64 nItemPrice = pItem->GetRefPrice();
            __int64 nValue = pPC->m_COSManager.GetCart()->GetInventoryValue();
            __int64 nLimit = pPC->GetCartValueLimit();
            if (nValue + nItemPrice > nLimit)
                return 0x1893;
            RefPrice price;
            CShopApp::CalcPrice(pPackageItem, &price, &wCount, pPC);
            if (!(price.dwMask & 1))
                return 2;
            if (nItemPrice && nValue + price.aCost[0] > nLimit)
            {
                __int64 nCount = (nLimit - nValue) / nItemPrice;
                if (nCount < 0)
                    return 0x1893;
                if (nCount >= 0x7FFF)
                    nCount = 0x7FFF;
                else if (!nCount)
                    return 0x1893;
                pPrice->SetCost(0, nCount * nItemPrice);
            }
            return 1;
        }
    }
    WORD wResult = CShopApp::CalcPrice(pPackageItem, pPrice, &wCount, pPC);
    if (wResult == 1 && bWithTax == 1 && (pPrice->dwMask & 1))
    {
        if (!pPC)
            BSAssertFail();
        DWORD dwGuildID = pPC->GetGuildID();
        __int64 nCost = GetNPC()->GetFortressTax(dwGuildID, pPrice->aCost[0]) + pPrice->aCost[0];
        pPrice->SetCost(0, nCost);
        if (pPrice->aCost[0] <= 0)
            pPrice->SetCost(0, 1);
    }
    return wResult;
}

// sub_617360
WORD CGShop::CheckPayment(CGPackageItem* pPackageItem, CGObjPC* pPC, STORAGE_UPDATE* pUpdate,
                          RefPrice* pPrice)
{
    WORD wResult = CalcBuyPrice(pPrice, pPackageItem, pUpdate->m_wCount, pPC, TRUE);
    if (wResult != 1)
    {
        pPrice->dwMask = 0;
        return wResult;
    }
    DWORD dwMask = pPrice->dwMask;
    if ((dwMask & 1) && pPrice->aCost[0] > pPC->GetRecord()->RemainGold)
        return 0x180F;
    pPC->ReleaseTokens();

    // The token currencies 6 .. 10: only an item mall purchase (operation 0x2B) pays with them.
    static const int s_anTokenKind[] = { 6, 7, 8, 9 };
    for (int i = 0; i < 4; ++i)
    {
        int nKind = s_anTokenKind[i];
        if (!(pPrice->dwMask & (1 << nKind)))
            continue;
        if (pUpdate->m_byOperation != 0x2B)
        {
            BSAssertFail();
            return 2;
        }
        DWORD dwCount;
        if (!Shop_GetTokenCount(pPC, nKind, &dwCount) || (DWORD)pPrice->aCost[nKind] > dwCount)
            return 0x184A;
    }
    if (pPrice->dwMask & 0x400)
    {
        if (pUpdate->m_byOperation != 0x2B)
            return 2;
        DWORD dwCount;
        if (!Shop_GetTokenCount(pPC, 10, &dwCount) || (DWORD)pPrice->aCost[10] > dwCount)
            return 0x184D;
    }
    if ((pPrice->dwMask & 0x20) && (DWORD)pPrice->aCost[5] > pPC->GetHonorPoint())
        return 0x18D4;

    // The silk: currency 1 (silk, +0x2188) or 2 (gift silk, +0x218C) pays the price less the
    // currency 4 part (+0x2190) the update already holds; with both, the gift silk first.
    dwMask = pPrice->dwMask;
    if ((dwMask & 2) | (dwMask & 4))
    {
        __int64 nSilk4 = (dwMask & 0x10) ? (int)pPC->m_adw2188[2] : 0;
        __int64 nSilk1 = (dwMask & 2) ? (int)pPC->m_adw2188[0] : 0;
        __int64 nSilk2 = (dwMask & 4) ? (int)pPC->m_adw2188[1] : 0;
        __int64 nCost = 0;
        if (dwMask & 2)
            nCost = pPrice->aCost[1];
        else if (dwMask & 4)
            nCost = pPrice->aCost[2];
        if (nSilk2 + nSilk1 + nSilk4 < nCost)
            return 0x1880;
        __int64 nPart4 = Shop_GetUpdatePrice(pUpdate)->aCost[4];
        if (nPart4 < 0 || nSilk4 < nPart4 || nCost < nPart4)
            return 2;
        __int64 nRest = nCost - nPart4;
        if (!(dwMask & 2) && (dwMask & 4))
        {
            if (nSilk2 < nRest)
                return 0x1880;
        }
        else if (!(dwMask & 4) && (dwMask & 2))
        {
            if (nSilk1 < nRest)
                return 0x1880;
        }
        else
        {
            if (!(dwMask & 2) || !(dwMask & 4))
            {
                BSAssertFail();
                return 2;
            }
            __int64 nPart2;
            __int64 nPart1;
            if (nSilk2 < nRest)
            {
                nPart2 = nSilk2;
                nPart1 = nRest - nSilk2;
                if (nPart1 < 0)
                    return 2;
            }
            else
            {
                nPart2 = nRest;
                nPart1 = 0;
            }
            if (nPart2 < 0 || nPart1 > nSilk1 || nPart2 > nSilk2)
                return 2;
        }
    }

    if (pPrice->dwMask & 8)
    {
        CGuild* pGuild = pPC->m_pGuildMember;
        if (!pGuild || !pGuild->IsMemberMaster((DWORD)pPC->GetID64()))
            return 0x18C4;
        if (pPrice->aCost[3] > (__int64)pPC->m_pGuildMember->m_pRecord->GatheredSP)
            return 0x18C5;
    }
    if (pUpdate->m_byOperation == 0x2B && !(pPrice->dwMask & 0x40) &&
        !(pPrice->dwMask & 0x80) && !(pPrice->dwMask & 0x100) && !(pPrice->dwMask & 0x400) &&
        !(pPrice->dwMask & 0x200))
    {
        BSAssertFail();
        return 2;
    }
    return 1;
}

// sub_617950. The local price is zeroed except its +04.
WORD CGShop::CheckPrice(CGPackageItem* pPackageItem, CGObjPC* pPC, STORAGE_UPDATE* pUpdate)
{
    RefPrice price;
    WORD wResult = CheckPayment(pPackageItem, pPC, pUpdate, &price);
    if (wResult != 1)
    {
        pPC->ReleaseTokens();
        return wResult;
    }
    const std::string& strTerm = pPackageItem->m_pRef->ExpandTerm;
    if (strTerm.compare("EXPAND_TERM_ONE") == 0)
    {
        BSAssertFail();
        if (price.dwMask)
            return 1;
    }
    else if (strTerm.compare("EXPAND_TERM_ALL") == 0)
    {
        if (price.dwMask == pPackageItem->m_pRef->Price.dwMask)
            return 1;
    }
    else
    {
        BSAssertFail();
    }
    return 2;
}

// sub_617A30
WORD CGShop::CheckAccess(CGObjPC* pPC)
{
    return SC_CheckAll(m_pRefShop->m_vecAccessPermission, &pPC);
}

// sub_617A50
WORD CGShop::CheckBuy(CGObjPC* pPC, CGStorage* pStorage, int nFirst, STORAGE_UPDATE* pUpdate)
{
    if (!pPC)
        return 2;
    WORD wTabCount = m_pGoods->empty() ? 0 : (WORD)m_pGoods->size();
    if ((WORD)pUpdate->m_by02 >= wTabCount)
        return 0x1806;
    if (!pStorage || (short)pUpdate->m_wCount <= 0)
        return 2;
    if (nFirst < 0)
        BSAssertFail();
    CGPackageItem* pPackageItem = GetPackageItem(pUpdate->m_by02, pUpdate->m_bySrcSlot);
    if (!pPackageItem)
        return 0x1809;
    if (pUpdate->m_byOperation == 0x18 && pUpdate->m_str11C != pPackageItem->m_pRef->CodeName128)
        return 0x18AB;

    if (pPackageItem->IsSingleScrap())
    {
        CGItem* pItem = pPackageItem->GetFirstItem();
        if (!pItem)
        {
            BSAssertFail();
            return 2;
        }
        if (pItem->IsExpendables())
        {
            CInstanceItem* pRecord = pItem->GetRecord();
            if (GetSingleton_CMainProcess()->m_ShardInfo.bTeenage)
            {
                if (!pItem->IsSpecialty())
                {
                    if (pItem->IsJobSuitType2())
                        return 2;
                }
                else
                {
                    // The cart limit of CalcBuyPrice; here the count of the update is cut.
                    if (!pPC->m_COSManager.GetCart())
                        return 2;
                    __int64 nItemPrice = pItem->GetRefPrice();
                    __int64 nValue = pPC->m_COSManager.GetCart()->GetInventoryValue();
                    __int64 nLimit = pPC->GetCartValueLimit();
                    if (nValue + nItemPrice > nLimit)
                        return 0x1893;
                    RefPrice price;
                    CShopApp::CalcPrice(pPackageItem, &price, &pUpdate->m_wCount, pPC);
                    if (!(price.dwMask & 1))
                        return 2;
                    if (nValue + price.aCost[0] > nLimit)
                    {
                        __int64 nCount = (nLimit - nValue) / nItemPrice;
                        if (nCount < 0)
                            return 0x1893;
                        if (nCount >= 0x7FFF)
                            nCount = 0x7FFF;
                        else if (!nCount)
                            return 0x1893;
                        pUpdate->m_wCount = (WORD)nCount;
                    }
                }
            }
            if (!pRecord->Data &&
                !static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)
                     ->IsValidDurabilityOrStack((DWORD)(short)pUpdate->m_wCount))
                return 2;
        }
    }

    BYTE byCount = pPackageItem->ClampBuyCount((short)pUpdate->m_wCount);
    if (byCount > 5)
        return 2;
    if (pStorage->FindTotalEmptySlot(nFirst) < byCount)
        return 0x1807;
    CInstanceShopItemStockQuantity* pStock = pPackageItem->GetStockRecord();
    if (pStock && (WORD)pStock->StockQuantity < byCount)
        return 0x18CF;
    if (pPackageItem->m_pStockPeriod)
    {
        CDateTime now = CDateTime::GetCurrent();
        CDateTime begin = pPackageItem->GetStockPeriodBegin();
        CDateTime end = pPackageItem->GetStockPeriodEnd();
        if (pPackageItem->m_pStockPeriod->b64 == 1)
        {
            // A yearly period: this year's begin and end. BUG(GS-2731): the hour argument of
            // the date-time is the day of the month.
            int nYear = now.GetYear();
            begin = CDateTime(nYear, begin.GetMonth(), begin.GetDay(), begin.GetDay(),
                              begin.GetMinute(), begin.GetSecond());
            end = CDateTime(nYear, end.GetMonth(), end.GetDay(), end.GetDay(), end.GetMinute(),
                            end.GetSecond());
        }
        if ((now - begin).GetTotalSeconds() < 0)
            return 0x18AA;
        if ((end - now).GetTotalSeconds() <= 0)
            return 0x18AA;
    }
    WORD wResult = CheckPrice(pPackageItem, pPC, pUpdate);
    if (wResult == 1)
        return SC_CheckConditions(pPC, &pPackageItem->m_pRef->m_vecConditionToSell);
    return wResult;
}

// sub_617EC0
WORD CGShop::CheckTreatItem(CGObjPC* pPC, CGItem* pItem)
{
    return SC_CheckItemConditions(pPC, &m_pRefShop->m_mmapTreatItem, (CGObj*)pItem);
}

// sub_617EE0
WORD CGShop::CheckSell(CGStorage* pStorage, CGObjPC* pPC, STORAGE_UPDATE* pUpdate)
{
    if (!pPC || !pStorage)
        return 2;
    CGItem* pItem = pStorage->GetItem(pUpdate->m_bySrcSlot);
    if (!pItem)
        return 0x1809;
    WORD wResult = CheckTreatItem(pPC, pItem);
    if (wResult != 1)
        return wResult;
    wResult = SC_CheckItemConditions(pPC, &Shop_GetRefData()->m_mapConditionToBuyScrapItem,
                                     (CGObj*)pItem);
    if (wResult != 1)
        return wResult;
    return SC_CheckItemConditions(pPC, &Shop_GetRefData()->m_mapRewardPolicyToBuyScrapItem,
                                  (CGObj*)pItem);
}

// sub_617F70
WORD CGShop::CheckSellItem(CGObjPC* pPC, CGItem* pItem, STORAGE_UPDATE* pUpdate)
{
    if (!pPC || !pItem)
    {
        BSAssertFail();
        return 2;
    }
    if (!pItem->GetRecord()->ID64)
        return 3;
    if (pItem->IsContainerSummonerItem() == 1)
    {
        CharData* pData = pItem->GetCharData();
        if (pData && pData->m_pRecord &&
            (static_cast<CInstanceCOS*>(pData->m_pRecord)->State & 2))
            return 0x18B7;
    }
    if (pItem->IsSpecialty())
    {
        if (pPC->GetJobState() == 3 || pPC->GetJobState() == 4 || !GetNPC())
            return 5;
        if (!GetNPC()->HasAvailableInteraction(12))
            return 0x1845;
        if (GetNPC() && !Shop_HasSpecialTradeQuest(GetNPC(), pPC))
            return 0x18B0;
        if (!pItem->IsCreatedBy(pPC) && GetNPC() && !GetNPC()->HasAvailableInteraction(13))
            return 0x1868;
        if (Shop_IsCartTooFar(pPC))
            return 0x1865;
    }
    else if (GetNPC() && GetNPC()->HasAvailableInteraction(12) == 1)
    {
        return 0x1845;
    }
    if (!pItem->CanSell())
        return 0x183B;
    if (GetNPC() && !GetNPC()->CanTradeItem(pItem))
        return 0x1845;
    if ((short)pUpdate->m_wCount > pItem->GetMaxStack())
        return 0x1815;
    if ((short)pUpdate->m_wCount > pItem->GetStockCount())
        return 0x1814;
    WORD wTypeID;
    if (!InstanceItem_IsTypeID(*pItem->GetTID(&wTypeID), 2, 3, 1))
        return 1;
    // An item 3-2-3-1 is a bag (CGItemStorage): it is not sold with items in it.
    int nStored = static_cast<CGItemStorage*>(pItem)->CountStoredItems();
    if (!nStored || nStored == -1)
        return 1;
    return 0x188E;
}

// sub_6182A0
WORD CGShop::CheckBuyItem(CGStorage* pStorage, CGItem* pItem, CGObjPC* pPC, WORD wCount)
{
    if (!pStorage->CanStoreThisItem(pItem))
        return 0x180B;
    if (!g_pMainProcess)
        BSAssertFail();
    if (g_pMainProcess->m_ShardInfo.bTeenage)
    {
        if (pItem->IsJobSuitType2())
            return 2;
        if (!_stricmp(pItem->GetCodeName(), "ITEM_MALL_GACHA_CARD"))
            return 2;
    }
    if (pItem->IsSpecialty())
    {
        if (!pPC->HasCartAndJobState1())
            return 0x1860;
        if (pPC->GetLevel() < 20)
            return 0x184E;
        if (GetNPC())
        {
            if (!Shop_HasSpecialTradeQuest(GetNPC(), pPC))
                return 0x18B0;
            if (pItem->IsSpecialtyType2())
            {
                if (!GetSingleton_CMainProcess()->m_ShardInfo.b05)
                    return 0x18AF;
                if (pPC->HasTimedJob(TIMED_JOB_SPECIAL_TRADE, 1))
                    return 0x18D1;
            }
        }
        if (Shop_IsCartTooFar(pPC))
            return 0x1865;
    }
    if (!pItem->CanSell())
        return 0x183B;
    int nMaxContain = pItem->GetMaxContain();
    if (nMaxContain != -1)
    {
        if ((DWORD)wCount > (DWORD)nMaxContain)
            return 0x1872;
        int nHave = pPC->m_Inventory.CountItemsHasSameRefObj(TRUE, 13, pPC->m_Inventory.m_nSize,
                                                             pItem->GetRecord()->m_pRefObj);
        if (nHave < 0)
            BSAssertFail();
        if ((DWORD)(nHave + wCount) > (DWORD)nMaxContain)
            return 0x1872;
    }
    if (!static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)->IsWithinMaxStack(wCount))
        return 0x1815;
    return SC_CheckItemConditions(pPC, &Shop_GetRefData()->m_mapConditionToSellScrapItem,
                                  (CGObj*)pItem);
}

// sub_618580
WORD CGShop::PutBoughtItem(CGItem* pItem, CGStorage* pStorage, CGObjPC* pPC, BYTE bySlot,
                           STORAGE_UPDATE* pUpdate, WORD wCount)
{
    if (pItem->IsExpendables())
        pItem->SetStockCount(wCount);
    BYTE byTraderFlag = pPC->Sub5237A0(pItem->IsSpecialty());
    pStorage->SetItem(bySlot, pItem);
    pUpdate->m_vec64.push_back(bySlot);
    return OnItemBought(pItem, pPC, byTraderFlag);
}

// sub_6185F0
WORD CGShop::OnItemBought(CGItem* pItem, CGObjPC* pPC, BYTE byTraderFlag)
{
    if (pItem->IsSpecialty() == 1)
        pItem->SetCreaterName(pPC->GetNickName());
    pPC->UpdateTraderState(pItem->IsSpecialty(), byTraderFlag);
    if (pItem->IsSpecialtyType2() == 1)
    {
        if (!pPC->vf374() ||
            !((CTimedJobManager*)pPC->vf374())->HasJobWithID(TIMED_JOB_SPECIAL_TRADE, 0))
        {
            if (!pPC->RegisterTimedJob(7, 0, 0, 0, 0, 0, 0, 0, 0, 0))
                BSAssertFail();
        }
    }
    if (!g_pGameReferenceData)
        BSAssertFail();
    return SC_CheckItemConditions(
        pPC, &reinterpret_cast<CReferenceData*>(g_pGameReferenceData)->m_mapRewardPolicyToSellScrapItem,
        (CGObj*)pItem);
}

// sub_6186D0. BUG(GS-2733): the reason of the gold payment is a DWORD whose low byte is set
// (0, 0x13 for a trade good package); the binary leaves its upper bytes uninitialised (the
// rewrite passes the byte).
WORD CGShop::PayAndUpdateStock(STORAGE_UPDATE* pUpdate, CGObjPC* pPC, CGPackageItem* pPackageItem)
{
    RefPrice price;
    WORD wResult = CalcBuyPrice(&price, pPackageItem, pUpdate->m_wCount, pPC, TRUE);
    if (wResult != 1)
        return wResult;
    BYTE byReason = pPackageItem->m_pRef->m_bSpecialty ? 0x13 : 0;
    if (GetNPC())
    {
        RefPrice priceNoTax;
        wResult = CalcBuyPrice(&priceNoTax, pPackageItem, pUpdate->m_wCount, pPC, FALSE);
        if (wResult != 1)
            return wResult;
        if ((priceNoTax.dwMask & 1) && (price.dwMask & 1) &&
            price.aCost[0] > priceNoTax.aCost[0])
            GetNPC()->AddFortressTax(price.aCost[0] - priceNoTax.aCost[0]);
    }
    PayPrice(&price, pPC, pUpdate, byReason);
    pUpdate->m_adwParam[2] = (DWORD_PTR)GetNPC();
    pUpdate->m_dwGuildID = pPC->GetGuildID();
    BYTE byCount = pPackageItem->ClampBuyCount((short)pUpdate->m_wCount);
    if (!pPackageItem->GetStockRecord())
        return 1;
    if ((WORD)pPackageItem->GetStockRecord()->StockQuantity < byCount)
        BSAssertFail();
    WORD wQuantity = pPackageItem->GetStockRecord() ? (WORD)pPackageItem->GetStockRecord()->StockQuantity : 0;
    pPackageItem->SetStockQuantity((short)(wQuantity - byCount));
    static_cast<CGShopAppGroup*>(GetGroup())->SendStockInfo(pPC);
    if (!GetNPC())
    {
        // The item mall (no NPC): the shard manager hears of the sale.
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        *pMsg->m_pOpcode = 0x3167;
        if (!pPackageItem->m_pRef)
            BSAssertFail();
        DWORD dwPackageItemID = pPackageItem->m_pRef->ID;
        DWORD dwGroupID = GetGroup()->m_pRef->ID;
        pMsg->WriteBytes(&dwGroupID, 2);
        pMsg->WriteBytes(&dwPackageItemID, 4);
        pMsg->WriteBytes(&byCount, 1);
        CMainProcess::SendToShardManager(pMsg);
    }
    return 1;
}

// sub_618930. A failed range check asserts once and skips the remaining checks.
void CGShop::PayPrice(const RefPrice* pPrice, CGObjPC* pPC, STORAGE_UPDATE* pUpdate,
                      int nReason)
{
    RefPrice* pPaid = Shop_GetUpdatePrice(pUpdate);
    if (pPrice->dwMask & 1)
    {
        if (pPrice->aCost[0] >= 0x7FFFFFFF)
            BSAssertFail();
        pPC->OffsetGold(-pPrice->aCost[0], nReason, 1, 0);
    }
    for (int nKind = 6; nKind <= 10; ++nKind)
    {
        if (pPrice->dwMask & (1 << nKind))
        {
            pPaid->SetCost(nKind, pPrice->aCost[nKind]);
            pPC->PayWithTokens(pUpdate, nKind);
        }
    }
    if (pPrice->dwMask & 8)
    {
        if (pPrice->aCost[3] >= 0x7FFFFFFF)
            BSAssertFail();
        pPaid->SetCost(3, pPrice->aCost[3]);
    }
    if (pPrice->dwMask & 0x20)
    {
        if (pPrice->aCost[5] >= 0x7FFFFFFF)
            BSAssertFail();
        pPaid->SetCost(5, pPrice->aCost[5]);
    }
    DWORD dwMask = pPrice->dwMask;
    if (!(dwMask & 4) && !(dwMask & 2) && !(dwMask & 0x10))
        return;

    __int64 nSilk4 = (int)pPC->m_adw2188[2];
    __int64 nSilk1 = (int)pPC->m_adw2188[0];
    __int64 nSilk2 = (int)pPC->m_adw2188[1];
    __int64 nCost = 0;
    if (dwMask & 2)
        nCost = pPrice->aCost[1];
    else if (dwMask & 4)
        nCost = pPrice->aCost[2];
    __int64 nPart2 = 0;
    __int64 nPart1 = 0;
    __int64 nPart4 = 0;
    if (dwMask & 0x10)
        nPart4 = pPaid->aCost[4];
    nCost -= nPart4;
    BOOL bValid;
    if (!(dwMask & 2) && (dwMask & 4))
    {
        nPart2 = nCost;
        bValid = Shop_IsIntAmount(nPart2) && Shop_IsIntAmount(nPart1) && Shop_IsIntAmount(nPart4);
    }
    else if (!(dwMask & 4) && (dwMask & 2))
    {
        nPart1 = nCost;
        bValid = Shop_IsIntAmount(nPart1) && Shop_IsIntAmount(nPart4);
    }
    else if ((dwMask & 2) && (dwMask & 4))
    {
        if (nSilk2 >= nCost)
        {
            nPart2 = nCost;
            nPart1 = 0;
        }
        else
        {
            nPart2 = nSilk2;
            nPart1 = nCost - nSilk2;
        }
        bValid = Shop_IsIntAmount(nPart2) && Shop_IsIntAmount(nPart1) && Shop_IsIntAmount(nPart4);
    }
    else
    {
        BSAssertFail();
        bValid = Shop_IsIntAmount(nPart4);
    }
    if (!bValid)
        BSAssertFail();
    __int64 nNew1 = nSilk1 - nPart1;
    __int64 nNew2 = nSilk2 - nPart2;
    __int64 nNew4 = nSilk4 - nPart4;
    if ((unsigned __int64)nNew1 > 0x7FFFFFFE || (unsigned __int64)nNew2 > 0x7FFFFFFE ||
        !Shop_IsIntAmount(nNew4))
        BSAssertFail();
    pPC->SetSilk((int)nNew1, (int)nNew2, (int)nNew4, 0);
    if (dwMask & 2)
        pPaid->SetCost(1, (int)nPart1);
    else if (nPart1)
        BSAssertFail();
    if (dwMask & 4)
        pPaid->SetCost(2, (int)nPart2);
    else if (nPart2)
        BSAssertFail();
}

// sub_618FE0. The item objects of the package item are copied (sub_616660) before the loop.
WORD CGShop::BuyItem(CGObjPC* pPC, CGStorage* pStorage, int nFirst, STORAGE_UPDATE* pUpdate)
{
    WORD wResult = CheckBuy(pPC, pStorage, nFirst, pUpdate);
    if (wResult != 1)
        return wResult;
    CGPackageItem* pPackageItem = GetPackageItem(pUpdate->m_by02, pUpdate->m_bySrcSlot);
    pUpdate->m_dwPackageOrder = (DWORD_PTR)pPackageItem;
    std::vector<CGItem*> vecItems(pPackageItem->m_vecItems);
    BYTE byCount = pPackageItem->ClampBuyCount((short)pUpdate->m_wCount);
    for (std::vector<CGItem*>::iterator it = vecItems.begin(); it != vecItems.end(); ++it)
    {
        CGItem* pItem = *it;
        WORD wItemCount;
        if (pItem->IsExpendables())
        {
            DWORD dwData = (DWORD)pItem->GetRecord()->Data;
            if (dwData)
            {
                if (dwData >= 0xFFFF)
                    BSAssertFail();
                wItemCount = (WORD)pItem->GetRecord()->Data;
            }
            else
            {
                wItemCount = pUpdate->m_wCount;
            }
        }
        else
        {
            wItemCount = 1;
        }
        for (int i = 0; i < byCount; ++i)
        {
            wResult = CheckBuyItem(pStorage, pItem, pPC, wItemCount);
            if (wResult != 1)
                goto Failed;
            BYTE bySlot = pStorage->FindFirstEmptySlot(nFirst);
            if (bySlot == 0xFF)
            {
                BSAssertFail();
                wResult = 0x1807;
                goto Failed;
            }
            if (pStorage->GetItem(bySlot))
            {
                BSAssertFail();
                wResult = 2;
                goto Failed;
            }
            const RefRentItem* pRent = pPackageItem->FindRentItem(pItem->GetRefObjID());
            if (pRent && (pRent->dwFlags & 1))
            {
                // A rent row with a period: its end must lie ahead.
                CDateTime now = CDateTime::GetCurrent();
                TIMESTAMP_STRUCT ts;
                OpenMarket_ToTimestamp(&ts, &now);
                const TIMESTAMP_STRUCT& tsEnd = pRent->ts1C;
                CDateTime end(tsEnd.year, tsEnd.month, tsEnd.day, tsEnd.hour, tsEnd.minute,
                              tsEnd.second);
                now = CDateTime(ts.year, ts.month, ts.day, ts.hour, ts.minute, ts.second);
                if ((now - end).GetTotalSeconds() >= 0)
                {
                    wResult = 0x1842;
                    goto Failed;
                }
            }
            GOBJ_POSITION pos;
            CGItem* pNew = (CGItem*)pItem->CloneItem((const DWORD*)pPC->GetWorldID(&pos));
            if (!pNew)
            {
                wResult = 2;
                goto Failed;
            }
            if (pRent)
            {
                CInstanceItem* pRecord = pNew->GetRecord();
                if (!g_pShardDB)
                    BSAssertFail();
                if (!pRecord->CreateRentInfo(g_pShardDB->GetTable(0x34), pRent))
                {
                    // BUG(GS-2732): the item record goes back to the rent info table 0x34
                    // instead of its own, and the copied item object is never released.
                    if (!g_pShardDB)
                        BSAssertFail();
                    g_pShardDB->GetTable(0x34)->FreeRecord(pRecord);
                    wResult = 0x1842;
                    goto Failed;
                }
            }
            wResult = PutBoughtItem(pNew, pStorage, pPC, bySlot, pUpdate, wItemCount);
            if (wResult != 1)
                goto Failed;
        }
    }
    return PayAndUpdateStock(pUpdate, pPC, pPackageItem);

Failed:
    for (std::vector<BYTE>::iterator itSlot = pUpdate->m_vec64.begin();
         itSlot != pUpdate->m_vec64.end(); ++itSlot)
    {
        if (!pStorage->GetItem(*itSlot))
            BSAssertFail();
        pStorage->RemoveItem(*itSlot);
    }
    pUpdate->m_vec64.clear();
    if (!pPC->m_mapToken.empty())
        pPC->ReleaseTokens();
    return wResult;
}

// sub_6194E0
WORD CGShop::SellItem(CGStorage* pStorage, CGObjPC* pPC, STORAGE_UPDATE* pUpdate)
{
    WORD wResult = CheckSell(pStorage, pPC, pUpdate);
    if (wResult != 1)
        return wResult;
    CGItem* pItem = pStorage->GetItem(pUpdate->m_bySrcSlot);
    WORD wTypeID;
    if (TypeID_Is3_3_13_15(pItem->GetTID(&wTypeID)))
    {
        // A stack that is sold whole (the reference's Params[5] bit 1).
        const RefObjItem* pRef = static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
        BYTE byFlags = pRef ? (BYTE)pRef->Params[5].Param : 0;
        if (byFlags & 2)
            pUpdate->m_wCount = (WORD)pItem->GetStockCount();
    }
    wResult = CheckSellItem(pPC, pItem, pUpdate);
    if (wResult != 1)
        return wResult;

    if (!pItem->GetRecord()->m_pRefObj)
        BSAssertFail();
    short nCount = (short)pUpdate->m_wCount;
    DWORD dwRefValue = (DWORD)(nCount * pItem->GetRecord()->m_pRefObj->SellPrice);
    __int64 nProfit = 0;
    __int64 nTax = 0;
    __int64 nPrice = GetNPC()->CalcSellPrice(pItem, pPC, nCount, &nProfit, &nTax);
    if (nPrice <= 0)
        nPrice = 0;
    GetNPC()->AddFortressTax(nTax);
    if (pItem->IsSpecialty() && nProfit > 0)
    {
        CParty* pParty = pPC->m_pParty;
        if (pParty)
        {
            pParty->ShareTradeProfit(&nProfit, pPC, nPrice);
            pParty->ShareTradeExp(pPC, nProfit);
        }
        else
        {
            pPC->OffsetGold(nPrice, 0x14, 1, 0);
            pPC->OffsetTrijobExp(GetSingleton_CFormulae()->CalcValueByKind(pPC, nProfit));
        }
        // The weekly trijob reward: a tenth of the sale.
        __int64 nReward = (__int64)((double)nPrice * 0.1);
        if ((DWORD)nReward == 0xFFFFFFFF)
            BSAssertFail();
        DWORD dwReward = (DWORD)nReward;
        if (pPC->m_Trijob.GetJobType() == 1)
        {
            pPC->m_Trijob.AddContribution(dwReward);
            pPC->BackupData(0x400, 0);
            GetSingleton_CLogBuilder()->LogChar(NULL, pPC, 0x61, dwReward, 0);
        }
        AQ_Trijob* pJob = AQ_Trijob::Alloc();
        if (!pJob)
            BSAssertFail();
        // The binary sets only the first DWORD of the 64 bytes it passes (the rest is stack).
        TRIJOB_JOB_DATA data;
        memset(&data, 0, sizeof(data));
        data.dwValue = dwReward;
        if (!pJob->Init(pPC, TRIJOB_ADD_REWARD, data))
        {
            pJob->ReturnToPool();
            LogPrintf(0x1000000, "Failed To Update Weekly Trijob Reward!!");
        }
        else if (!GameDBJob_Post(pJob, 1))
        {
            LogPrintf(0x1000000, "Failed To Post AsycQuery for Update Weekly Trijob Reward!!");
        }
    }
    else
    {
        pPC->OffsetGold(nPrice, 0x24, 1, 0);
    }

    // The buy back list: no rent item and no special (quest / event) item; the price is at
    // least the reference sell price of the count.
    int nRentType = pItem->GetRentType();
    DWORD dwRefObjID = pItem->GetRefObjID();
    stdext::hash_set<int>& setSpecial = RefObjItem_GetSpecialItemIDSet();
    if (!nRentType && !SpecialItemSet_Contains(setSpecial, (int)dwRefObjID))
    {
        __int64 nBuyBackPrice = nPrice;
        if (nPrice < (__int64)dwRefValue)
            nBuyBackPrice = dwRefValue;
        if (pItem->IsExpendables())
            pUpdate->m_byIndex = pPC->m_BuyBackList.Add(pItem->GetRecord(), nBuyBackPrice,
                                                        (short)pUpdate->m_wCount, 0);
        else
            pUpdate->m_byIndex = pPC->m_BuyBackList.Add(pItem->GetRecord(), nBuyBackPrice, 0,
                                                        pItem->GetID64());
    }
    BOOL bSpecialty = pItem->IsSpecialty();
    BYTE byTraderFlag = pPC->Sub5237A0(bSpecialty);
    Shop_GetUpdatePrice(pUpdate)->SetCost(0, nPrice);
    pUpdate->m_adwParam[1] = pItem->GetRefObjID();
    pUpdate->m_adwParam[2] = (DWORD_PTR)GetNPC();
    pUpdate->m_adwParam[3] = pItem->GetStockCount() - (short)pUpdate->m_wCount;
    pUpdate->m_dwGuildID = pPC->GetGuildID();
    pUpdate->m_nItemSerial = pItem->GetSerial();
    if ((short)pUpdate->m_wCount == pItem->GetStockCount())
    {
        pUpdate->m_adwParam[0] = 0;
        pStorage->RemoveItemByUpdate(pUpdate, 0);
    }
    else
    {
        pUpdate->m_adwParam[0] = 1;
        pItem->AddStockCount(-(short)pUpdate->m_wCount);
    }
    pPC->UpdateTraderState(bSpecialty, byTraderFlag);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CGShopAppGroup

// sub_6199A0
int CGShopAppGroup::SendStockInfo(CGObjPC* pPC)
{
    if (!pPC)
        BSAssertFail();
    BYTE byCount = (BYTE)m_mapStockQuantity.size();
    if (!byCount)
        return 0;
    CMsg* pMsg = pPC->AllocMsgForPeer(0xB121);
    BYTE byOne = 1;
    DWORD dwGroupID = m_pRef->ID;
    pMsg->WriteBytes(&byOne, 1);
    pMsg->WriteBytes(&dwGroupID, 2);
    pMsg->WriteBytes(&byCount, 1);
    for (std::map<DWORD, CPackageItem*>::iterator it = m_mapStockQuantity.begin();
         it != m_mapStockQuantity.end(); ++it)
    {
        CPackageItem* pPackageItem = it->second;
        WORD wQuantity = pPackageItem->GetStockRecord()
                             ? (WORD)pPackageItem->GetStockRecord()->StockQuantity
                             : 0;
        if (!pPackageItem->m_pRef)
            BSAssertFail();
        DWORD dwID = pPackageItem->m_pRef->ID;
        pMsg->WriteBytes(&dwID, 4);
        pMsg->WriteBytes(&wQuantity, 2);
    }
    pPC->SendMsgToPeer(pMsg);
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The shop groups and factories: construction (chunk 108; the shared classes CShopApp /
// CShopAppGroup of ServerCommon\ShopApp.h have these bodies in this file's range)

// sub_616760 (shop in eax; CShopAppGroup::HasRefItem / HasGoodsOfKey): the number of tabs of the
// goods list (0 for an empty vector). The callers read ax.
WORD CShopApp::GetTabCount() const
{
    if (m_pGoods->empty())
        return 0;
    return (WORD)m_pGoods->size();
}

// sub_616800 (__stdcall)
CShopAppGroup::CShopAppGroup()
    : m_pRef(NULL)
{
}

// Slot 0 of the base (sub_5ECF80, the folded "assert, return 0" body CGameWorld shares).
CShopApp* CShopAppGroup::CreateShopApp()
{
    BSAssertFail();
    return NULL;
}

// sub_6169A0 (the first step of the dynamic initializer sub_619B10 of 0xD15604): the vftable
// and the map.
CShopAppFactory::CShopAppFactory()
{
}

// CShopAppFactory::vf01 (0x616A60)
CShopAppGroup* CShopAppFactory::CreateShopAppGroup()
{
    return new CShopAppGroup;
}

// CGShopAppGroup::ctor (0x616C40)
CGShopAppGroup::CGShopAppGroup()
    : m_pNPC(NULL)
{
}

// CGShopFactory::vf01 (0x616D10)
CShopAppGroup* CGShopFactory::CreateShopAppGroup()
{
    return new CGShopAppGroup;
}
