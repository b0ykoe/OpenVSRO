#pragma once

#include <winsock2.h>
#include <windows.h>
#include "BSLib/StdextHash.h"
#include <map>
#include <string>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GObjNPC.h"
#include "SR_GameServer/GStorage.h"
#include "ServerCommon/InstanceRecords.h"

class CReferenceData;

// sub_4EDD20 (win in ecx; player, slot, RefItemID, count, reward pushed; sub_4C7E20): the gacha
// item of the slot is exchanged for the reward, 0 on failure.
struct RefGachaItemSetRow;

// CSiegeFortressMgr::Sub6353F0 (SiegeFortress.h).
// sub_635440 (__stdcall manager, fortress ID; guild in esi; sub_4C93D0): sub_61D300 of the
// fortress for the guild (0: FALSE).
// CSiegeFortressMgr::Sub635440 (SiegeFortress.h).
// sub_6353C0 (fortress ID in eax; __stdcall manager, kind; sub_4C93D0): sub_620310 of the
// fortress with the kind (1, 2 or 4), FALSE without the fortress.
// CSiegeFortressMgr::Sub6353C0 (SiegeFortress.h).
// Slot 405 (+0x654) of a siege structure (sub_4C95C0): CGObjSiegeStruct::GetState
// (GObjSiegeStruct.h).

class CInstanceQuot;

struct RefGachaCode;

struct RefGachaItemSetRow;

struct RefTeleLink;

struct RefTeleportRow;

// GameRefDataLookup2.cpp: the reference data lookups and record setters of SR_GameServer
// 0x4CC460 .. 0x4CCB50 (used by the NPC NPCs, the triggers, the merchants and the siege). The
// containers of CReferenceData are reached by their offsets (as in GameRefDataLookup.cpp).
// The game server's reference data begins with the members of CReferenceData (the gacha codes
// +0x11C, the win / lose rewards +0x104).

// sub_4CCAA0 (reference data in eax, RefObjID in ebx; sub_4C7920): the _RefShopGroup row of
// the map +0x170 whose RefNPCID is dwRefObjID (the NPC of the shop), NULL without one.
struct RefShopGroup;

class CDBRecord;

class CGItem;

class CMsg;

class AQ_CharDataLoader;

class CGShopAppGroup;

// The price data of one item an NPC buys at a fluctuating price (the map +0x1CE8, by the
// RefItemID; built by LoadQuotations from the _ItemQuotation rows of the NPC). The bounds are the
// stock amounts at which the rate reaches Quot_UB / Quot_LB (LoadQuotations 0x4C8220, the
// clamps of 0x4C8B90 and 0x4C8D10 compare them signed).
struct NPC_ITEM_QUOTATION
{
    CInstanceQuot*  pRecord;        // +00 the _ItemQuotation row (released to table 9)
    DWORD           dwBasePrice;    // +04 the price of the reference item (1 when it has none)
    DWORD           dwPrice;        // +08 the current price (UpdateQuotationPrice)
    int             nLowerStock;    // +0C the lowest CurStockAmount (the rate at Quot_UB)
    int             nUpperStock;    // +10 the highest CurStockAmount (the rate at Quot_LB)
};

C_ASSERT(sizeof(NPC_ITEM_QUOTATION) == 0x14);

typedef std::vector<CGStorage>                          NPCStorageVector;

typedef std::map<DWORD, NPC_ITEM_QUOTATION>             NPCQuotationMap;

typedef stdext::hash_map<DWORD, std::vector<CharData> > NPCCharDataHashMap;

// CGObjNPCNPC (vftable 0xAEF674, 401 slots; CBase vftable 0xAEFCBC with CGObjNPC's runtime class
// 0x4C3430 and the deleting destructor 0x4CC310; 0x1D34 bytes; TypeID 1-2-2): the town NPCs. Pool
// s_Pool (0xCD3540, CChunkAllocatorST<CGObjNPCNPC>, 500, "CGObjNPCNPC"), getter
// GObjPool_New1_2_2 (sub_4C5DC0, GObjFactory.h). The ctor (0x4C5E60) and the dtor (0x4C5FB0)
// only build and destroy the members.
class CGObjNPCNPC : public CGObjNPC
{
public:
    CGObjNPCNPC() : m_pShop(NULL), m_dwTalkMenuTitle(0) {}
    virtual ~CGObjNPCNPC() {}

    // CGObjNPCNPC::vf00 (0x4C6310)
    virtual void Reset();                                   // 0
    // CGObjNPCNPC::vf160 (0x4C92B0): the title of the first talk menu (asserted to be set).
    virtual INT_PTR SetTalkMenuTitle(DWORD_PTR dwTitle);           // 160
    // CGObjNPCNPC::vf161 (0x4C92D0): one item of the first talk menu.
    virtual BOOL RegisterTalkMenuItem(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD dwArg3); // 161
    // CGObjNPCNPC::vf162 (0x4C9390): a title and at least one item.
    virtual int IsFirstTalkMenuEnable();                    // 162
    // CGObjNPCNPC::vf211 (0x4C7910): only CGObj's update.
    virtual void Update(float fElapsed);                    // 211
    // CGObjNPCNPC::vf212 (0x4C6350): the shop and the interactions of the code name.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    // CGObjNPCNPC::vf213 (0x4C5E00)
    virtual void FreeToPool(CGObj** ppObj);                 // 213
    // CGObjNPCNPC::vf214 (0x4C6070)
    virtual void Release();                                 // 214
    virtual void SetID64(__int64 nID64) {}                  // 223 (nullsub 0x9371F0)
    virtual __int64 GetID64() { return 0; }                 // 224 (0x52DB70)
    // CGObjNPCNPC::vf294 (0x4C79E0): a thunk to CGObjNPC's.
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294
    // CGObjNPCNPC::vf310 (0x4C79F0): one BYTE 0.
    virtual void WriteVitalInfo(BYTE byMode, CMsg* pMsg);   // 310
    virtual BYTE SendVitalChange() { return 0; }            // 313 (0x4C5D50)
    // CGObjNPCNPC::vf400 (0x4C9310): interaction 2 is dropped for a talker without a first
    // talk menu.
    virtual void OnTalkStart(CGObj* pTalker);               // 400

    // sub_4C7920 (NPC in esi; slot 212): the shop of the NPC (reference data), interaction 1;
    // with the shop child 0x46C also interaction 12 and the quotations. 0 when the shop cannot
    // be made.
    BOOL InitShop();
    // sub_4C8220 (__thiscall; InitShop): the _ItemQuotation rows of the NPC (instance table 9,
    // "WHERE AssocNPC=%d"). A row without Service or BaseStockAmount goes back to the table; the
    // others become quotations (bounds and prices asserted). An item of the reference set +0x22C
    // without a quotation that the shop does not list (CShopAppGroup::HasRefItem 0) shows a
    // message box and ends the process (line 1596).
    void LoadQuotations();
    // sub_4C5D60 (NPC in eax, RefItemID pushed; sub_4C8D10): the quotation of the item, NULL
    // without one.
    NPC_ITEM_QUOTATION* FindQuotation(DWORD dwRefItemID);
    // sub_4C81F0 (NPC in eax, item in ecx; sub_4C8D10): CShopAppGroup::HasRefItem of the shop and
    // the RefObjID of the item (1: the price is the normal one); 0 without an item or a shop.
    BOOL IsShopItem(CGItem* pItem);
    // sub_4C8810 (quotation in esi): the price of the rate of the stock (BaseQuot minus 0.01 per
    // FluctuateAmount above BaseStockAmount, clamped to Quot_LB .. Quot_UB, line 1617), cut to
    // two decimals. TRUE when the price changed.
    static BOOL UpdateQuotationPrice(NPC_ITEM_QUOTATION* pQuot);
    // sub_4C8950 (__stdcall; sub_4C8B90): every price, then all quotations to the observers.
    void UpdateAllQuotationPrices();
    // sub_4C89D0 (__stdcall; sub_4C8950, sub_4C8D10): the quotation (NULL: all) to every
    // player observing the NPC (the observer set of the relation manager).
    void BroadcastQuotation(NPC_ITEM_QUOTATION* pQuot);
    // sub_4C8A60 (quotation in eax, NPC in ecx, target pushed; sub_4C89D0, sub_510250): 0x30E0
    // to the target when slot 186 allows: the count BYTE, then per quotation the RefItemID and
    // the price (NULL: all of the map).
    void SendQuotation(CGObjChar* pTarget, NPC_ITEM_QUOTATION* pQuot);
    // sub_4C8B90 (__stdcall; sub_413FB0, the periodic update): each stock drops by
    // FluctuateAmount (not below 0) and is clamped to the bounds (line 1759); then the prices
    // and the save.
    void UpdateQuotationStock();
    // sub_4C8F90 (__stdcall; sub_4C8B90): the UPDATE of every changed row (group 2) is posted.
    void SaveQuotations();
    // sub_4C81D0 (item in ecx, count pushed; sub_4C8D10): the reference price (slot 234) times the
    // count, sign-extended; 0 without an item.
    static __int64 GetRefPriceOf(CGItem* pItem, int nCount);
    // sub_4C8D10 (item in eax; NPC, seller, count, two out pointers pushed; sub_6194E0): what the
    // seller gets for nCount of the item, the fortress tax already taken (*pnTax). A specialty
    // gets 75% of its reference price at an NPC with interaction 13, the quotation price at
    // another NPC unless the shop lists it (*pnProfit: the part above the base price). An equip
    // with an 'nrep' parameter returns 1 (*pnTax untouched); otherwise the reference sell price
    // (+0xB0) times the count. 0 without an item.
    __int64 CalcSellPrice(CGItem* pItem, CGObjChar* pSeller, int nCount, __int64* pnProfit,
                          __int64* pnTax);

    // GObjNPCNPCRequest.cpp: the NPC parts of the player's requests (a WORD result: 1 or the
    // error).
    // sub_4C7A10 (packet in eax, player in edx, NPC in ecx; sub_513250): a repair request with
    // interaction 4 and gold: kind 1 repairs the slot of the packet, kind 2 every inventory slot
    // until one lacks the gold; another kind asserts (2). Without the interaction (5) or gold
    // (0x1C07) the rest of the packet is skipped.
    WORD OnRepairRequest(CGObjChar* pPC, CMsg* pMsg);
    // sub_4C7AF0 (player in ebx, slot pushed): the repair of one inventory slot (a broken item
    // is revived first for its reference price +0xA8); the gold is clamped to 1 .. RemainGold
    // (line 1214).
    static WORD RepairItem(CGObjChar* pPC, BYTE bySlot);
    // sub_4C7D20 (NPC in eax, player in edi; sub_511910): interaction 3, the chest of the player
    // is loaded (AQ_CharDataLoader, CHAR_STORAGE_CHEST, the NPC as +0x34). 0x1C0F without the
    // interaction, 2 when the job cannot be posted.
    WORD OnChestRequest(CGObjChar* pPC);
    // sub_4C7DA0 (NPC in eax, player in edi; sub_517A50): the same with interaction 15 and
    // CHAR_STORAGE_AVATAR.
    WORD OnAvatarStorageRequest(CGObjChar* pPC);
    // sub_4C7E20 (NPC in ecx, player in edx, packet pushed; sub_511570): interaction 17, the
    // gacha: the key and the inventory slot of a rentable 3-3-14-1 item from the packet; the
    // win reward of the NPC's gacha entry is won below its chance (rand() % 10000), otherwise a
    // lose reward is rolled; the item is exchanged and logged (112).
    WORD OnGachaRequest(CGObjChar* pPC, CMsg* pMsg);
    // sub_4C8130 (NPC in ecx, player in esi; sub_5115E0): interaction 18, then
    // CGObjPC::Sub4ED910 (1, 5 when it fails); 0x1C0F without the interaction.
    WORD OnInteraction18Request(CGObjChar* pPC);
    // sub_4C8180 (job in ecx, player in eax; sub_4E73D0): the loaded storage of the NPC
    // requests to the player: the chest (1), the COS (2: nothing, 1), the avatar inventory (5);
    // another target asserts (0).
    static BOOL OnStorageLoaded(AQ_CharDataLoader* pJob, CGObjChar* pPC);
    // sub_4C90D0 (NPC in esi, item in edi; sub_617F70): interaction 1, and 12 for a specialty.
    BOOL CanTradeItem(CGItem* pItem);
    // sub_4C9110 (__thiscall, string pushed; sub_617F70, sub_6182A0): the special trade quest
    // of the code name (QNO_TRADE_*_SPECIAL*_1), empty for another NPC.
    void GetSpecialTradeQuestName(std::string* pstrName);

    static CChunkAllocatorST<CGObjNPCNPC> s_Pool;

public:
    NPCStorageVector                    m_vecStorage;       // +1CD8 slot 214
    NPCQuotationMap                     m_mapQuotation;     // +1CE8 by RefItemID
    NPCCharDataHashMap                  m_hashCharData;     // +1CF4 slot 214
    CGShopAppGroup*                     m_pShop;            // +1D1C InitShop (+0x30: the NPC)
    DWORD_PTR                           m_dwTalkMenuTitle;  // +1D20 slot 160
    std::vector<GOBJ_TALK_MENU_ITEM>    m_vecTalkMenu;      // +1D24 slot 161
};

C_ASSERT(sizeof(NPCCharDataHashMap) == 0x28);

C_ASSERT(FIELD_OFFSET(CGObjNPCNPC, m_vecStorage) == 0x1CD8);

C_ASSERT(FIELD_OFFSET(CGObjNPCNPC, m_mapQuotation) == 0x1CE8);

C_ASSERT(FIELD_OFFSET(CGObjNPCNPC, m_hashCharData) == 0x1CF4);

C_ASSERT(FIELD_OFFSET(CGObjNPCNPC, m_pShop) == 0x1D1C);

C_ASSERT(FIELD_OFFSET(CGObjNPCNPC, m_vecTalkMenu) == 0x1D24);

// BUILD: 0x1D38 (was 0x1D34): the pool of the class allocates 0x1D38-byte items (0x4CAB66
// mov edx, 1D38h / 0x4CABA7 push 1D38h); the class is 8-byte aligned (CGCharSkillBlock +1B0).
C_ASSERT(sizeof(CGObjNPCNPC) == 0x1D38);

// ---------------------------------------------------------------------------------------------
// The shop of the NPC is a CGShopAppGroup (GPackageItem.h; made by CShopAppFactory::AddGroup,
// ShopAppFactory.h). The reference data lookups are in GameRefDataLookup2.h (sub_4CCAA0 the
// _RefShopGroup row of the NPC); sub_4CCB70 is the MapFindValue of the gacha NPC map
// CReferenceData::m_mapGachaNpcMap (+0x110; Service enables interaction 17).

// ---------------------------------------------------------------------------------------------
// Provided by later parts (the quotations, GS30b; sub_4CC5A0 CInstanceQuot::SetCurStockAmount is
// in GameRefDataLookup2.h).

// sub_60E520: PC_TRIJOB_BLOCK::SetSafeTradeStatus (GObjPC.h).

// ---------------------------------------------------------------------------------------------
// Provided by GS35 (CGObjPC) and the siege parts (the NPC requests, GS30b).

// sub_4CC5D0 / sub_4CC9D0 (the gacha rewards) and sub_4CC460 (the event zone of the name):
// GameRefDataLookup2.h.

// sub_6353F0 (__stdcall manager, fortress ID; guild in edi; sub_4C93D0): the fortress of the ID
// and the guild (0: FALSE) pass the owner checks of sub_61D280.
class CSiegeFortressMgr;
