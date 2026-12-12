#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/StdextHash.h"

#include "BSLib/BSDebug.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/GameSingleton.h"
#include "SR_GameServer/GStorageOP.h"
#include <list>
#include <string>
#include "BSLib/SingletonT.h"

// The two sides of a trade (0x90 bytes; AQ_ItemXChanger + 0x28, the exchange code of GS10 and
// later).
struct TRADE_INFO
{
    // sub_43C2B0 (__stdcall): the sides, then Reset.
    TRADE_INFO();
    // sub_43C7B0 (__stdcall): the sides.
    ~TRADE_INFO() {}

    // sub_43C320 (trade in ebx)
    void Reset();
    // sub_43C370 (trade in eax; Exchange): TRUE when a side gives gold or there are items.
    BOOL HasContent() const;
    // sub_43C3B0 (destination in eax, source in ecx): the result of the second side's copy.
    bool CopyTo(TRADE_INFO* pDest) const;
    // sub_471700 (trade in ecx, ID in edx; SellFMarketItem, the trade and the flea market
    // parts): appends the item to the list of the side of the ID (side 1 when the ID is its
    // dwID, side 0 otherwise; more than 12 items assert). *pbyIndex is the index of the new
    // entry, 0 when the item is in the list already (0xFF only while asserting).
    void AddItem(DWORD dwID, trade_item* pItem, BYTE* pbyIndex);

    // The trade helpers of TradeMgr.cpp (the trade_p2p of the log strings).
    // sub_47ED80 (trade in esi, ID in edx): the side of the ID, NULL when there is none.
    TRADE_SIDE* FindSide(DWORD dwID);
    // sub_47EDA0 (trade in esi, ID in edx): the item count of the side of the ID, 0 when there
    // is none.
    DWORD GetItemCount(DWORD dwID) const;
    // sub_47EDC0 (trade in eax, index in bl; ID, out pushed): the item at the index leaves the
    // list of the side of the ID (side 1 when it is its dwID, side 0 otherwise) and is
    // deleted; *pnDBID is its DBID. FALSE when the index is beyond the list (an index of 12
    // or more asserts).
    BOOL RemoveItem(DWORD dwID, BYTE byIndex, __int64* pnDBID);
    // sub_47EE70 (trade in ecx): the gold of the side of the ID; negative values are ignored.
    void SetGold(DWORD dwID, __int64 nGold);
    // sub_47EEB0 (trade in ecx, ID in edx; DBID pushed): an item with the DBID is in the list
    // of the side of the ID.
    BOOL HasItem(DWORD dwID, __int64 nDBID) const;
    // sub_47F0B0 (trade in esi): both sides have an ID and both players are present.
    BOOL BothPresent() const;
    // trade_p2p::VerifyLoadedItemValidity (sub_47F0F0, trade in eax; Exchange): every item of
    // both lists is in the inventory of its side's player with the same DBID, and no summoned
    // pet item (TypeID 3/2/1/1 or 3/2/1/2, not bionic) has its pet out (slot 375, logged to
    // InteractionAbuser.log). FALSE when a check fails.
    BOOL VerifyLoadedItemValidity() const;
    // sub_4801B0 (__stdcall; Exchange): the free inventory slots of the receiver from 13 on
    // become the destination slots (+09) of the items of each side. FALSE when the receiver
    // has too few empty slots or no free slot is found.
    BOOL AssignReceiverSlots();

    DWORD           dwContextID; // +00
    DWORD           dwStep;     // +04
    TRADE_SIDE      aSide[2];   // +08
    int             nContext;   // +88 -1 after Reset
    DWORD           dwSlotIndex; // +8C
};

C_ASSERT(FIELD_OFFSET(TRADE_INFO, aSide) == 0x08);

C_ASSERT(FIELD_OFFSET(TRADE_INFO, nContext) == 0x88);

C_ASSERT(sizeof(TRADE_INFO) == 0x90);

class CGObjChar;

class CGObjPC;

class CMsg;

// The trade between two players (TradeMgr.cpp): the manager (CTradeMgr, 0xCCEE3C) keeps one
// TRADE_INFO (the trade_p2p of the log strings) per trade ID. The steps of a trade
// (TRADE_INFO::dwStep): 1 requested (the target is asked by a trs_wait_response of query type 1),
// 2 established, 3 confirmed by both sides, 5 being exchanged by an AQ_ItemXChanger. The step
// of a side (TRADE_SIDE::dwStep): 1 the requester / 0 the target after the request, 2
// established, 3 confirmed, 4 exchange accepted. TRADE_SIDE::dwCharID is the CharID of the side.
// A player in a trade has the trade ID at +0x1CC0 and its state block (+0x30) +6 at 1
// (requested) or 2 (established).

// ---------------------------------------------------------------------------------------------
// CTradeMgr

class CTradeMgr;

#define g_pTradeMgr (CSingletonT<CTradeMgr>::ms_pInstance)

// The trade manager (0xCCEE3C, a static object of TradeMgr.cpp; vftable 0xAE75A0, 0x30 bytes).
class CTradeMgr : public CSingletonT<CTradeMgr>
{
public:
    typedef stdext::hash_map<DWORD, TRADE_INFO*> TradeMap;

    // sub_47F2A0 (the static initializer of 0xCCEE3C): the map, the last trade ID 0.
    CTradeMgr();
    // sub_47F3A0 (deleting vf00 0x47F330): DeleteAll, then the map (sub_47F350).
    virtual ~CTradeMgr();                                                   // 0

    // sub_47F410 (__stdcall): every trade deleted, the map emptied.
    void DeleteAll();

    // sub_47F520 (player in ebx, manager in edi, out pushed): *ppTrade is the trade of the
    // player's trade ID (+0x1CC0). 0x181B without a trade ID or trade, 0x1825 when the player
    // is no side of it (*ppTrade is set anyway), 1 otherwise.
    WORD FindTrade(CGObjPC* pPC, TRADE_INFO** ppTrade);
    // sub_47F5B0 (object ID in ebx, manager in edi, trade ID pushed): the object is a side of
    // the trade (FALSE without the trade).
    BOOL IsParticipant(DWORD dwTradeID, DWORD dwObjectID);

    // CTradeMgr::OpenTradeSession (sub_47F620; manager in ecx, requester in edx, target ID and
    // out pushed): a new trade ID (*pdwTradeID, 0 skipped), the question to the target (a
    // trs_wait_response of query type 1), the trade with both sides at step 1 and the item
    // logs 50 / 51. 0x1811 (logged) when the requester cannot trade or the ID is in use, 3
    // without a target player, 0x181E when the target cannot trade, 2 when the question
    // fails, 1 otherwise.
    WORD OpenTradeSession(CGObjPC* pRequester, DWORD dwTargetID, DWORD* pdwTradeID);
    // CTradeMgr::EstablishTradeSession (sub_47F970, __stdcall; trs_wait_response::OnSuccess):
    // the target accepted. Both players closer than 320 go to step 2 (0xB081 to the requester,
    // 0x3085 to the target, item log 52); otherwise the trade is closed with the error.
    void EstablishTradeSession(DWORD dwTargetID, DWORD_PTR dwTradeID);

    // sub_47FC30 (player in eax, manager in ecx; five values pushed): the trade of the player
    // must be at dwStep (0x181F otherwise); the side of the player goes to dwSideStep and
    // *pbBoth tells whether both sides are at it. *ppOther is the other player (0x1820
    // without one). The error of FindTrade, 2 when the player is no side, 1 otherwise.
    WORD SetSideStep(CGObjPC* pPC, DWORD dwStep, DWORD dwSideStep, TRADE_INFO** ppTrade,
                     CGObjPC** ppOther, BOOL* pbBoth);
    // sub_47FD20 (player in eax, manager pushed; sub_515820): the side of the player
    // confirms (step 2 -> side step 3, the trade at 3 when both did); its items
    // and gold go to the other player (0x308C by SendSideItems, 0x3089 2 + gold, 0x3086).
    WORD ConfirmTrade(CGObjPC* pPC);
    // CTradeMgr::Exchange (0x47FE40, __stdcall; sub_5158F0): the side of the player accepts
    // (step 3 -> side step 4). When both did the items and the gold are checked and the trade
    // is posted to overlap task 1 as an AQ_ItemXChanger (step 5); the gold of each side
    // becomes what the player gains.
    WORD Exchange(CGObjPC* pPC);

    // CTradeMgr::DealIt (sub_4802A0, __cdecl; Exchange, CFMarketManager::SellFMarketItem):
    // the trade done in memory. Per side: the gold (slot 91, reason 0x22) and the dirty group
    // 3 of a player whose gold changes, then every item from the giver's inventory into its
    // receiver slot (+09; the giver slot is written to +08). FALSE when an item is gone or a
    // summoned pet item has its pet out (InteractionAbuser.log); the moves done so far stay.
    static BOOL DealIt(TRADE_INFO* pTrade);
    // sub_480530 (__stdcall; AQ_ItemXChanger::OnComplete): the trade ID ended with the
    // exchange done: the trade goes to step 6, the slot 81 call (0x21) of both players for
    // every item with slot 46 that is still found in its giver's inventory, then the trade is
    // closed with 1.
    WORD OnExchanged(DWORD dwTradeID);
    // CloseTradeSession (0x4806D0, manager in eax; object ID (0 or a side), trade ID, error
    // pushed): deletes the trade synchronously. At step 5 (the exchange job runs) or for
    // 0x1811 both players are disconnected (4) after their trade ID is cleared (0x182A);
    // otherwise both are freed and told (0x3087 for 1, else 0x3088 with the error) and the
    // close is logged (op 53). 0x181B without the trade, 0x1825 when the object is no side
    // (the trade is deleted all the same), 1 otherwise.
    WORD CloseTradeSession(DWORD dwObjectID, DWORD_PTR dwTradeID, WORD wError);
    // sub_4808D0 (player in esi, error in di, first side in ecx): the item log op 53 of a
    // closed trade; its value names the reason (1 .. 9).
    static void LogTradeClosed(CGObjPC* pPC, WORD wError, BOOL bFirstSide);
    // sub_480A20 (__stdcall; sub_526910): the item of the inventory slot is put into the side
    // of the player (*pbyIndex its index, 0xFF until then); the side goes to its player
    // (0x308C), item log 54, item slot 322 (1). 0x181F not established, 0x182D already in,
    // 0x1806 equipment slot, 0x1821 12 items, 0x1820 no other player, 0x1836 the other player
    // has too few empty slots, 0x1850 item slot 22 set, 1 otherwise.
    WORD AddTradeItem(CGObjPC* pPC, BYTE bySlot, BYTE* pbyIndex);
    // sub_480C70 (__stdcall; sub_526A50): the item at the index leaves the side of the
    // player; the side goes to its player (0x308C), item log 55. 0x181F, 0x1824 no item,
    // 0x1806 bad index, 0x1820, 0x1809 not removed, 1 otherwise.
    WORD RemoveTradeItem(CGObjPC* pPC, BYTE byIndex);
    // sub_480F30 (player in eax, manager in edx; sub_526E20): the gold of the side of the
    // player, item log 56. 0x1829 not above 0, 2 above 1 000 000 000, 0x181F, 0x1820, 0x180F
    // above the player's gold, 1 otherwise.
    WORD SetTradeGold(CGObjPC* pPC, __int64 nGold);
    // sub_480E50 (trade in edx; ID, mode pushed): the items of the side of the ID (0x308C,
    // TRADE_SIDE::WriteItems, the slots for the side's own player) to both players, only to
    // the side's own player in mode 1. 0x1820 when a player is missing, 2 (asserted) when the
    // ID is no side, 1 otherwise.
    static WORD SendSideItems(TRADE_INFO* pTrade, DWORD dwID, int nMode);

public:
    DWORD       m_dwLastTradeID;    // +04
    TradeMap    m_mapTrade;         // +08
};

C_ASSERT(FIELD_OFFSET(CTradeMgr, m_dwLastTradeID) == 0x04);

C_ASSERT(FIELD_OFFSET(CTradeMgr, m_mapTrade) == 0x08);

C_ASSERT(sizeof(CTradeMgr) == 0x30);

// sub_442370 and the inlined copies: the trade manager, asserted.
inline CTradeMgr* GetSingleton_CTradeMgr()
{
    if (!g_pTradeMgr)
        BSAssertFail();
    return g_pTradeMgr;
}

// The trade ID of a player (+0x1CC0, 0 without a trade): CGObjPC::m_dwTradeID (GObjPC.h).

// ---------------------------------------------------------------------------------------------
// CGStorage (GStorageOP.cpp)

// ---------------------------------------------------------------------------------------------
// Provided by the item part (CGItem)

