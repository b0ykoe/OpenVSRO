#pragma once

#include <list>
#include <string>

#include "BSLib/DB/Database.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"

class CGObjPC;

class COpenMarketMgr;

struct openmarket_goods;

// The operations of an AQ_OpenMarket (m_nKind; COpenMarketMgr::PostAsyncQeury passes them).
enum
{
    OPEN_MARKET_OP_INSERT       = 0,    // _OpenMarket_Insert per goods (DoWorkInsert)
    OPEN_MARKET_OP_RECEIPT      = 1,    // _OpenMarket_Receipt (DoWorkReceipt)
    OPEN_MARKET_OP_CANCLE_2     = 2,    // _OpenMarket_Cancle (DoWorkCancle)
    OPEN_MARKET_OP_CANCLE_3     = 3,    // the same
    OPEN_MARKET_OP_SEARCH       = 4,    // SELECT TOP 500 of a group (LOADTARGET__OPEN_MARKET_SEARCH)
    OPEN_MARKET_OP_PURCHASE     = 5,    // _OpenMarket_Purchase (DoWorkPurchase)
    OPEN_MARKET_OP_SELECT       = 6,    // the goods of the player (LOADTARGET__OPEN_MARKET_SELECT)
    OPEN_MARKET_OP_SELECT_ITEMS = 7,    // the items, options and COS of the goods
    OPEN_MARKET_OP_UPDATE       = 8,    // _OpenMarket_Update (DoWorkUpdate)
    OPEN_MARKET_OP_NONE         = 9,    // the constructor's value (ReleaseId sets -1)
};

// AQ_OpenMarket (vftable 0xAE4460, 0x68 bytes; AsyncQuery_OpenMarket.cpp): the database side of
// the open market (consignment) of COpenMarketMgr. The fill builds one statement per goods
// entry; the answer goes to the manager (sub_47B2C0).
class AQ_OpenMarket : public AQ_Base
{
    AQ_JOB_PARTS(AQ_OpenMarket)
public:
    typedef std::list<std::string>          StringList;
    typedef std::list<openmarket_goods*>    GoodsList;

    // AQ_OpenMarket::ctor (0x451f20)
    AQ_OpenMarket();
    // sub_451FE0 (deleting vf00 0x455910): ReleaseId, then the members.
    virtual ~AQ_OpenMarket();                                               // 0

    // AQ_OpenMarket::vf02 (0x452230): the values and the three lists (the goods and records
    // are not released).
    virtual void ReleaseId();                                               // 2
    // AQ_OpenMarket::vf06 (0x452270): the DoWork function of the kind; false (asserted) for
    // an unknown kind.
    virtual bool Execute();                                                 // 6
    // AQ_OpenMarket::vf07 (0x4534c0) / vf08 (0x4534f0): OnUnpost, then the manager gets the
    // answer (sub_47B2C0). Always true.
    virtual bool OnComplete();                                              // 7
    virtual bool OnFail();                                                  // 8
    // AQ_OpenMarket::vf09 (0x453520): the player of m_dwCharID is busy (slot 342 with 1).
    virtual void OnPost();                                                  // 9
    // AQ_OpenMarket::vf10 (0x453550): the player of m_dwCharID, when it is still a player with
    // that CharID, is free again (slot 342 with 0).
    virtual void OnUnpost();                                                // 10

    // sub_4520E0 (goods in ebx, job in esi; kind, CharID, argument on the stack;
    // COpenMarketMgr::PostAsyncQeury sub_47B230): the owner task, the kind, the CharID, then
    // the fill of the kind. FALSE without the player (not asserted), for an unknown kind
    // (asserted) or when the fill fails.
    BOOL Init(GoodsList* pGoods, int nKind, DWORD dwCharID, DWORD_PTR dwArg);

private:
    // The fills (the goods in edx / ecx, the job in ecx / pushed). Each appends the goods to
    // m_listGoods and the statement to m_listQuery.
    typedef HRESULT (AQ_OpenMarket::*PFN_FORMAT)(openmarket_goods* pGoods, char* pszQuery);
    // The loop the per-goods fills share: FALSE (asserted with bAssert) for a NULL goods or a
    // statement that does not fit; the goods and statements before it stay.
    BOOL FillEach(GoodsList* pGoods, PFN_FORMAT pfnFormat, BOOL bAssert);
    // sub_4535A0: _OpenMarket_Insert (asserted).
    BOOL FillInsert(GoodsList* pGoods);
    HRESULT FormatInsert(openmarket_goods* pGoods, char* pszQuery);
    // sub_453820 (goods in ecx, job pushed): _OpenMarket_Receipt (not asserted).
    BOOL FillReceipt(GoodsList* pGoods);
    HRESULT FormatReceipt(openmarket_goods* pGoods, char* pszQuery);
    // sub_453A20 (kind 3; kind 2 through the thunk sub_453A10): _OpenMarket_Cancle (asserted).
    BOOL FillCancle(GoodsList* pGoods);
    HRESULT FormatCancle(openmarket_goods* pGoods, char* pszQuery);
    // sub_453C20: _OpenMarket_Purchase (asserted; the local time it reads is not used).
    BOOL FillPurchase(GoodsList* pGoods);
    HRESULT FormatPurchase(openmarket_goods* pGoods, char* pszQuery);
    // sub_454270: _OpenMarket_Update (asserted).
    BOOL FillUpdate(GoodsList* pGoods);
    HRESULT FormatUpdate(openmarket_goods* pGoods, char* pszQuery);
    // sub_453E60 (job in ecx; goods, argument): the select of the group of the only goods
    // (with its item class when set) into m_listQuery; the goods are released (all of them,
    // FALSE, when there is more than one or the statement does not fit).
    BOOL FillSearch(GoodsList* pGoods, DWORD_PTR dwArg);
    // sub_454070 (player in ecx, job pushed): the clause of the player's own goods.
    BOOL FillSelect(CGObjPC* pPC);
    // sub_4541D0 (__stdcall): the only goods into m_listGoods; FALSE for none or several.
    BOOL FillSelectItems(GoodsList* pGoods, BYTE byArg);

    // The DoWork functions of Execute.
    // sub_452310 (__stdcall): every statement with two int outputs; the second is the
    // PersnalID of the goods (item log 0xA3); then the gold of the player.
    bool DoWorkInsert();
    // sub_452F90 (__stdcall): every statement (item log 0xA7); then the gold of the player.
    bool DoWorkReceipt();
    // sub_452630 (__stdcall): every statement, the items of the goods in the inventory (item
    // log 0xA4). True for no statements (asserted).
    bool DoWorkCancle();
    // sub_452940 (__stdcall): every statement with two int outputs; the second is the seller's
    // CharID; the prices are taken from the player's gold (slot 91, reason 44), the items of
    // the goods selected from the inventory, then the gold of the player.
    bool DoWorkPurchase();
    // sub_452E90 (__stdcall): every statement of m_listQuery into m_listRecord (table 0x38).
    bool DoWorkSearch();
    // sub_452D30 (__stdcall): kind 7 the items of every goods; kind 6 every clause of
    // m_listQuery into m_listRecord (table 0x38).
    bool DoWorkSelect();
    // sub_453250: every statement. True for no statements (asserted).
    bool DoWorkUpdate();

    // sub_454490 (goods in ebx): the items (table 4), binding options (table 0x33) and, for a
    // summon item, the COS (table 7) of the goods in the market into its lists; on failure the
    // lists are given back.
    static BOOL SelectItemsWithOMarket(openmarket_goods* pGoods);
    // sub_4548E0 (job in ecx, goods in ebx): the same from the player's inventory; exactly one
    // item must be found.
    BOOL SelectItemsWithInventory(openmarket_goods* pGoods);
    // DB_Update_Char (0x454d30, job in esi): the RemainGold of the player written back. FALSE
    // without the player (not asserted), for a long statement (asserted) or a database error.
    BOOL UpdateGold();

public:
    int             m_nKind;        // +28 OPEN_MARKET_OP_*
    DWORD           m_dw2C;         // +2C not set by this part
    __int64         m_nResult;      // +30 the return value of a failed purchase
    StringList      m_listQuery;    // +38
    DWORD_PTR       m_dwSearchArg;  // +44 the argument of kind 4
    BYTE            m_bySelectArg;  // +48 the argument of kind 7
    DWORD           m_dwCharID;     // +4C the player
    GoodsList       m_listGoods;    // +50 the goods of the statements (not owned)
    CDBRecordList   m_listRecord;   // +5C the selected CInstanceOpenMarket records
};

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_nKind) == 0x28);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_nResult) == 0x30);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_listQuery) == 0x38);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_dwSearchArg) == 0x44);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_bySelectArg) == 0x48);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_dwCharID) == 0x4C);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_listGoods) == 0x50);

C_ASSERT(FIELD_OFFSET(AQ_OpenMarket, m_listRecord) == 0x5C);

C_ASSERT(sizeof(AQ_OpenMarket) == 0x68);

AQ_JOB_POOL_DECL(AQ_OpenMarket);

// ---------------------------------------------------------------------------------------------
// Provided by GS19 / GS20 (CGObj)

// CGObjPC::ClearRecordDirty (CGObj::vf225 0x4823e0): GObjPC.h.
