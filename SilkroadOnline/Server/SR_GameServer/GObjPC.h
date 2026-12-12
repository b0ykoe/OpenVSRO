#pragma once

#include <winsock2.h>
#include <windows.h>
#include <list>
#include <map>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/CoolTime.h"
#include "SR_GameServer/TimedJob.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjPC_COSManager.h"
#include "SR_GameServer/GObjPC_QuestManager.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/OpenMarketAgent.h"          // COpenMarketAgent (+0x21DC)
#include "SR_GameServer/PotionRecovery.h"
#include "SR_GameServer/GItemExpendable.h"
#include "SR_GameServer/TimedJobManagerForPC.h"
#include "SR_GameServer/WhisperManager.h"
#include <string>
#include "SR_GameServer/CollectionBook.h"
#include "SR_GameServer/GObjPC_SpotManager.h"      // CGObjPC_SpotManager (+0x1DE8)

class AlchemyMeritOp;

class CCmdSrcNet;

class CByteStream;

class CMsg;

class CInstanceObj;

class CDBRecord;

class CTrainingCampCommon;

class CGame;

class CInstanceShopItemStockQuantity;

struct RefObjCommon;

class CTimedJob;

class CTimedJobManager;

// Parameter types of the R4a members (CGObjPC former free functions).
struct AGENT_CLIENT_CONTEXT;

class CFleaMarket;

class CGuild;
class CMessenger;

class CParty;

struct GUILD_NPC_REQUEST;

struct RefGachaItemSetRow;

// GObjPC.cpp: CGObjPC, the player character. The class layout follows the constructor
// (CGObjPC::ctor 0x4DE300; sizeof 0x2308 from the pool block sub_4F6530); the slots follow the
// vftable 0xAF59FC (427 slots; CBase at +4 with vftable 0xAF60AC). Slot bodies other than the
// small ones of GObjPC.cpp belong to the CGObjPC parts that follow (0x4DE720 ..).

// ---------------------------------------------------------------------------------------------
// Provided by later parts: the member objects of CGObjPC that have no class yet. Each is the
// size the constructor leaves for it; the owning part replaces the block with the class.

// CGObjPC_COSManager (+0x1CE8, 0x70): GObjPC_COSManager.h (included above).

// CGObjPC_QuestManager (+0x1D98, 0x50): GObjPC_QuestManager.h (included above).

// CGObjPC_SpotManager (+0x1DE8, 0x14): GObjPC_SpotManager.h (included above).

// CTimedJobManagerForPC (+0x1DFC, 0x124): TimedJob.h (included above). Slot 374 returns it
// (OpenMarket.h reads it as CTimedJobManager).

// The cool time block (+0x1F40, 0x60): PC_BLOCK_1F40 (CoolTime.h, included above).

// The trijob block of a player (+0x1FB4, 0x0C; its class name is not known; ctor sub_60D940
// (block in eax), dtor sub_60D950 (block in esi)): the owner, the CInstanceCharTrijob record and
// the CInstanceCharTrijobSafeTrade record (AQTrijob.h).
class CInstanceCharTrijob;

class CInstanceCharTrijobSafeTrade;

struct PC_TRIJOB_BLOCK
{
    PC_TRIJOB_BLOCK();                          // sub_60D940
    // sub_60D950: Release.
    ~PC_TRIJOB_BLOCK();

    // sub_60D960 (CGObjPC::vf214, the dtor): both records go back to their owner tables (logged
    // "Cant't find OwnerTable to delete(Trijob / SafeTrade is not NULL)!" without one), the three
    // members NULL.
    void Release();
    // sub_60D9D0 (CGObjPC::vf212): each member asserted NULL, then set. Returns 1.
    BOOL Init(CGObjPC* pOwner, CDBRecord* pTrijob, CDBRecord* pSafeTrade);
    // sub_60E1E0 (CGObjPC::OnTrijobRewardReq): the Reward of the trijob record
    // (asserted to exist).
    int GetReward();
    // sub_60E200 (CGObjPC::OnTrijobRewardReq): the Reward set to 0 (update group 4).
    void ClearReward();
    // sub_60E370 (CGObjPC::WriteStateToStream): the job type and level; with mode 1 also the exp,
    // contribution and reward.
    void WriteToStream(CByteStream* pStream, int nMode);
    // sub_60E040 (CDataDrivenGameWorld::GetEntryPoint, CAssociationReputationMgr::
    // RemoveTempleUser): the JobType of the trijob record (asserted; 0 none, 1 trader, 2 thief,
    // 3 hunter).
    BYTE GetJobType();
    // sub_60E0A0 (chunk 66): the Contribution of the trijob record
    // (asserted) plus nOffset in 64 bits: 0 or less stores 0; above 2000000000 the CLAMP log
    // (TrijobMgr.cpp line 306) and the offset is added a second time; the result is the sum
    // when it is above the old value, else the old value capped at 2000000000 (update group 2).
    void AddContribution(int nOffset);
    // sub_60E240 (CGObjPC::CollectUpdateQueries 0x400): with a
    // trijob record (and for a trader the safe trade record) the update statements of the
    // records (CDBRecord::BuildUpdate -1) go to the list when they are not empty.
    void CollectUpdateQueries(std::list<std::string>* pList);
    // sub_60E3D0 (the state 0x34D5): the AbleCount of the safe trade record
    // (asserted) for a trader, 0 otherwise; the trijob record is asserted.
    int GetSafeTradeAbleCount();
    // sub_60E400: for a trader the AbleCount of the safe trade record (asserted)
    // becomes 0 (update group 2); the trijob record is asserted.
    void ClearSafeTradeAbleCount();
    // Chunk 108:
    // sub_60DD90 (CGObjPC::GainTrijobExp): the job exp (a level up below level 7,
    // the contribution for a thief / hunter, _LogChar 90 / 91). 1, 0 for a loss at exp 0.
    BYTE AddExp(int nAmount);                                               // 0x60DD90
    // sub_60E890: the safe trade check of a trader: 1, 65 (the able count is used
    // up) or 0x482D (no safe trade here).
    WORD CheckSafeTrade();                                                  // 0x60E890
    // sub_60E800 (the end of a talk): a trader at an NPC with interaction 12 starts or
    // ends the safe trade (CheckSafeTrade, the state 0x50 / 0x41 / 0x40), then BackupData.
    void OnTalkEnd(CGObj* pNPC);                                            // 0x60E800
    // Chunk 80 (the trijob record asserted):
    // sub_60DA10: "None" / "Trader" / "Robber" / "Hunter" by the JobType,
    // "UNKNOWN" for another value.
    void GetJobTypeName(std::string& strName);                              // 0x60DA10
    // sub_60DAC0: asserts a job already set and a type above 3, then JobType (update group 3),
    // Level and Exp (group 2) of the trijob record.
    void SetJob(BYTE byType, BYTE byLevel, int nExp);                       // 0x60DAC0
    // sub_60DA90: SetJob, a type other than 1 (trader) asserted, then the safe trade record is
    // kept.
    void SetTraderJob(BYTE byType, BYTE byLevel, int nExp,
                      CInstanceCharTrijobSafeTrade* pSafeTrade);            // 0x60DA90
    // sub_60DB70: "NickName: %s, JobType: %s, Lvl: %d, Exp: %d,
    // Contribution: %d" to the _LogChar of the owner (operation 94), then JobType 0, Level 1,
    // Exp 0, Contribution 0, Reward 0 (groups 3 / 2 / 2 / 2 / 4) and the safe trade record back
    // to its table (logged without one).
    void ResetJob();                                                        // 0x60DB70
    // sub_60E060 / sub_60E080: the Level / the Exp of the trijob record.
    BYTE GetLevel();                                                        // 0x60E060
    int GetExp();                                                           // 0x60E080
    // Chunk 86: the safe trade record of a trader (the trijob record asserted; for another job
    // type or without the safe trade record "I'm Not Trader, My JID is %d !!!" is logged).
    // sub_60E4D0 (the state 0x34D5, the trade checks): the low byte of Status;
    // 0 when not a trader.
    BYTE GetSafeTradeStatus();                                              // 0x60E4D0
    // sub_60E520: Status (update group 2).
    void SetSafeTradeStatus(BYTE byStatus);                                 // 0x60E520
    // sub_60E5A0: LastSafeTrade into pOut (the local time when not a trader); pOut.
    TIMESTAMP_STRUCT* GetLastSafeTrade(TIMESTAMP_STRUCT* pOut);             // 0x60E5A0
    // sub_60E630: LastSafeTrade (update group 3).
    void SetLastSafeTrade(const TIMESTAMP_STRUCT* pTime);                   // 0x60E630
    // sub_60E450 (no caller in the binary): for a trader (the safe trade record
    // asserted) AbleCount becomes TRADE_SAFETY_NUM, or AbleCount + 1 when the setting is
    // above it: 1. 0 for another job type or without the setting.
    int UpdateSafeTradeAbleCount();                                         // 0x60E450
    // sub_60E690 (the select answer of CGObjPC sub_52B040): a NULL object asserts; for an NPC (slot 9) with the
    // interaction 12 and a trader block: TRADE_SAFETY_OPTION (0xFF without the setting) as
    // BYTE; with option 0 a LastSafeTrade of another day clears AbleCount, becomes today
    // 00:00:00 (the fraction stays) and the owner backs up (slot 157: 0x400, 0); then
    // TRADE_SAFETY_NUM (0 without) and AbleCount as BYTEs.
    void WriteSafeTradeState(CGObjChar* pTarget, CMsg* pMsg);               // 0x60E690

    CGObjPC*                        m_pOwner;       // +00
    CInstanceCharTrijob*            m_pTrijob;      // +04
    CInstanceCharTrijobSafeTrade*   m_pSafeTrade;   // +08
};

C_ASSERT(sizeof(PC_TRIJOB_BLOCK) == 0x0C);

// The collection book of the player (+0x22C0, 0x10 bytes; members in CollectionBook.cpp): the
// owner and the player's themes (sThemeData, CollectionBook.h) by theme ID. Missing reference
// data, NULL themes and bad slots are logged; several of them disconnect the player (reason 4).
struct sThemeData;

struct RefCollectionBookTheme;

struct RefCollectionBookItem;

struct PC_BLOCK_22C0
{
    // sub_69E0B0 (__stdcall): the map, the owner 0, the map cleared once more.
    PC_BLOCK_22C0();
    // sub_69E190 (__stdcall): Release, then the map.
    ~PC_BLOCK_22C0();

    // sub_69E1F0 (owner in eax, block in ecx, list pushed; CGObjPC::vf212): with an owner, the
    // owner set and Load; FALSE (the NULL owner) without one.
    BOOL Init(CGObjPC* pOwner, std::list<CDBRecord*>* pList);
    // sub_69E2D0 (__stdcall block, list): the CInstanceCollectionBook records of the player into
    // their themes (a theme of the reference data is made on its first record; a record of an
    // unknown theme or a slot beyond the theme's CompleteNum is logged and skipped), then the
    // records go back to table 0x37. FALSE for a NULL record or a theme that cannot be made.
    BOOL Load(std::list<CDBRecord*>* pList);
    // sub_69E210 (block in eax; CGObjPC::vf214, the destructor): owner 0, every theme released
    // (slot 0), the map emptied.
    void Release();
    // sub_69E530 (stream in eax; block, mode pushed; CGObjPC::vf294): mode 1 only (else an
    // assert): the theme count, then (theme ID, word index, bits) for every nonzero word of every
    // theme. A NULL theme or one without slot words is logged, asserted and disconnects the
    // player (the stream stops there).
    void WriteToStream(CByteStream* pStream, int nMode);
    // sub_69E790 (__stdcall block, code name; CGObjPC::RegisterCollectionBookItem): the item of the
    // code name into its theme (made when needed) unless its slot is set already, then
    // AQ_CollectionBook posted. FALSE for an unknown item, a NULL theme (disconnect), a set slot
    // or a job that cannot be built. BUG(GS-2053): a theme that fails its Init is released and
    // used anyway.
    BOOL RegisterItem(const char* pszCodeName);
    // sub_69E9B0 (name in esi, block pushed; CGObjPC::vf208) / sub_69EAA0 (ID in esi, block
    // pushed; CGObjPC::vf207): IsThemeComplete of the reference theme (logged when unknown).
    BOOL IsThemeAccomplishedByName(const char* pszTheme);
    BOOL IsThemeAccomplished(DWORD dwThemeID);
    // sub_69EB00 (name in esi, block pushed; CGObjPC::vf210) / sub_69EC00 (slot in eax, theme ID
    // in edi, block pushed; CGObjPC::vf209): IsItemSlotRegistered of the reference item (logged
    // when unknown).
    BOOL IsItemRegisteredByName(const char* pszCodeName);
    BOOL IsItemRegistered(DWORD dwSlot, DWORD dwThemeID);
    // sub_69EC50 (theme row in edi, block pushed): the player's theme has CompleteNum items.
    // FALSE (logged) for a NULL row or theme, FALSE for a theme the player does not have.
    BOOL IsThemeComplete(const RefCollectionBookTheme* pRefTheme);
    // sub_69ECE0 (item row in eax, block pushed): IsSlotSet of the item's slot in the player's
    // theme of the item. A NULL row is logged, asserted and disconnects the player.
    BOOL IsItemSlotRegistered(const RefCollectionBookItem* pRefItem);
    // sub_69EDC0 (slot in eax, block in ebx, slot words in edi): the bit of the 1-based slot; a
    // slot beyond the words is logged, asserted and disconnects the player (FALSE).
    BOOL IsSlotSet(DWORD dwSlot, const std::vector<DWORD>* pvecBits);

    CGObjPC*                m_pOwner;           // +00
    CollectionBookThemeMap  m_mapTheme;         // +04
};

C_ASSERT(sizeof(PC_BLOCK_22C0) == 0x10);

// ---------------------------------------------------------------------------------------------
// The blocks of CGObjPC defined here (GObjPC.cpp)

// The state block of a player (+0x1F28, 0x18): CGObj +0x30 points to it. Bytes 2 / 3 motion
// state / body mode, 4 the pending asynchronous query (CGObjChar), 6 the trade / stall state,
// 0x0C slot 321 (1 or 2), 0x0E slot 336, 0x0F the job state (slot 71), 0x10 the teleport state
// (slot 72). The constructor sets 0x0F to 4, the rest to 0.
struct PC_STATE_BLOCK
{
    BYTE    ab00[8];        // +00
    DWORD   dw08;           // +08
    BYTE    ab0C[9];        // +0C .. +14
    BYTE    pad15[3];       // +15
};

C_ASSERT(sizeof(PC_STATE_BLOCK) == 0x18);

// The make-stuff block of a player (+0x2210; ctor sub_4DD8F0, reset sub_4DD990, dtor
// sub_4DE6A0): reset by slots 214 / 358 / 415, CMakeStuff_Compound and sub_506740 /
// sub_506E20. The elements of the first vector are freed by the reset; the second is only
// emptied. Five {0xFF, 0, 0} entries follow.
#pragma pack(push, 1)
struct PC_MAKESTUFF_ENTRY
{
    DWORD   dwSlot;         // +0 0xFF when unset
    DWORD_PTR   dw4;            // +4
    DWORD   dw8;            // +8
};

struct PC_MAKESTUFF_STATE
{
    PC_MAKESTUFF_STATE();
    ~PC_MAKESTUFF_STATE();
    // sub_4DD990 (block in esi): every value back to 0 (the slots to 0xFF), the elements of the
    // first vector freed, both vectors emptied.
    void Reset();

    BYTE                    by00;           // +00
    BYTE                    by01;           // +01
    DWORD                   dw02;           // +02
    DWORD                   dw06;           // +06
    DWORD                   dw0A;           // +0A
    DWORD                   dw0E;           // +0E
    std::vector<PC_MAKESTUFF_ENTRY*> vecOwned; // +12 the new'd entries (freed by Reset)
    std::vector<PC_MAKESTUFF_ENTRY> vec22;   // +22 the rondo stacks (CMakeStuff_ResolveMaterial)
    PC_MAKESTUFF_ENTRY      aEntry[5];      // +32
};
#pragma pack(pop)

C_ASSERT(FIELD_OFFSET(PC_MAKESTUFF_STATE, vecOwned) == 0x12);

C_ASSERT(FIELD_OFFSET(PC_MAKESTUFF_STATE, vec22) == 0x22);

C_ASSERT(FIELD_OFFSET(PC_MAKESTUFF_STATE, aEntry) == 0x32);

C_ASSERT(sizeof(PC_MAKESTUFF_STATE) == 0x6E);

// The chat limiter of a player (+0x1FA0; slot 398 refuses a chat while +04 is not reached,
// then asks Check): four messages within 4 s or six within 10 s block the chat for 10 s.
struct PC_CHAT_LIMITER
{
    BYTE    by00;           // +00
    BYTE    pad01[3];       // +01
    DWORD   dwBlockedUntil; // +04 the tick count until which chat is refused
    DWORD   dwFirstShort;   // +08 the first message of the 4 s window
    DWORD   dwFirstLong;    // +0C the first message of the 10 s window
    BYTE    byShortCount;   // +10
    BYTE    byLongCount;    // +11
    BYTE    pad12[2];       // +12

    // sub_4DDAE0 (limiter in esi): 1 when the message may be sent.
    BYTE Check();
};

C_ASSERT(sizeof(PC_CHAT_LIMITER) == 0x14);

// The look of another object a player takes (+0x21A0, 0x34): the reference object (NULL when
// the player looks like himself), the fixed walk / run speeds (CGObjChar::UpdateSpeed reads
// +04 / +08 / +0C) and nine DWORDs (item IDs; the nonzero ones
// are written by PC_TRANSFORM::Write).
struct PC_TRANSFORM
{
    RefObjCommon*   pRefObj;            // +00
    BYTE            bFixedSpeed;        // +04
    BYTE            by05;               // +05 written after the ID of a player look
    BYTE            pad06[2];           // +06
    float           fWalkSpeed;         // +08
    float           fRunSpeed;          // +0C
    DWORD           adwItem[9];         // +10
    void Write(CByteStream* pStream) const;
};

C_ASSERT(sizeof(PC_TRANSFORM) == 0x34);

// The value types of the containers of CGObjPC whose elements are not known yet.
struct PC_MAP2030_VALUE
{
    DWORD   dw00;           // +0
    DWORD   dw04;           // +4
};

struct PC_LIST2194_ENTRY
{
    DWORD_PTR   adw[3];         // +0
};

// ---------------------------------------------------------------------------------------------
// CGObjPC (vftable 0xAF59FC, 427 slots; CBase at +4 with vftable 0xAF60AC): runtime class
// 0xADE9B8 ("CGObjPC", base CGObjChar). The pool is s_Pool (0xCD3A20, 500 objects, "CGObjPC");
// the factory's getter is GObjPool_NewPC (sub_4DE260). Overridden slots keep the names and the
// signatures of the base classes; the new slots 397 .. 426 are vfNNN with neutral DWORD
// arguments (counts from the retn of each body) until their parts name them. The address after
// each slot is the body in the vftable; bodies of other parts are named by IDA there.

class CGObjPC : public CGObjChar
{
    BS_DECLARE_RUNTIME_CLASS(CGObjPC)                   // CBase slot 0 (0x4DE250)

public:
    // CGObjPC::ctor (0x4DE300)
    CGObjPC();
    // CGObjPC::dtor (CBase slot 1 CGObjPC::vf01 0x4F83E0, GS37)
    virtual ~CGObjPC();

    virtual void Reset();                                   // 0 0x4DE9B0 sub_4DE9B0
    virtual DWORD GetJID();                                 // 2 0x4E5920
    virtual const char* GetNickName();                      // 60 0x4DDC50 GObjPC.cpp
    virtual BYTE IsTargeting();                             // 70 0x4F0550
    virtual BYTE GetJobState();                             // 71 0x4DDC80 GObjPC.cpp
    virtual BYTE GetTeleportState();                        // 72 0x4DDC90 GObjPC.cpp
    virtual BYTE GetMaxLevel();                             // 74 0x4EF470
    virtual int GetPartyInfo(DWORD_PTR dwArg1);                 // 76 0x4F09D0
    // 84 0x4EC930
    virtual int ShowMenu(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4,
                         DWORD dwArg5,
                         DWORD_PTR dwArg6, DWORD_PTR dwArg7, DWORD dwArg8);
    virtual void TerminateMenu();                           // 85 0x4ECB60
    virtual INT_PTR GetMenuContext();                           // 86 0x4ECBB0
    virtual int CompareGold(DWORD dwArg1);                  // 90 0x4ECB70
    virtual BOOL OffsetGold(__int64 nAmount, int nReason, int nArg3, int nArg4); // 91 0x4E4B60
    // 92 0x4E5250
    virtual BOOL OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                                INT_PTR nArg6);
    virtual BOOL OffsetSkillPoint(DWORD dwArg1, DWORD dwArg2); // 93 0x4E4C60
    virtual BOOL GetGuildName(std::string* pstrName);       // 94 0x4EA640
    virtual int GetPCGuildMemberAverageLevel();             // 95 0x4ECE50
    virtual int GetPCGuildMemberHighestLevel();             // 96 0x4ECE60
    virtual INT_PTR GetQuestData(DWORD dwArg1);                 // 97 0x4ECE70
    virtual int PrepareQuestData(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 98 0x4ECE90
    virtual int PrepareClosedQuestData(DWORD dwArg1);       // 99 0x4ECEB0
    virtual int SaveClearQuestNow(DWORD dwArg1);            // 100 0x4ECED0
    virtual BYTE GetQuestStatus(DWORD dwArg1);              // 101 0x4ECEF0
    virtual BYTE GetQuestStatusByName(DWORD_PTR dwArg1);        // 102 0x4ECF10
    // 103 0x4ECF50
    virtual BOOL UpdateQuestStatus(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4);
    virtual BOOL SaveQuestNow(DWORD dwArg1);                // 104 0x4ECF80
    virtual WORD GetQuestAchievementCount(DWORD dwArg1);    // 105 0x4ECFA0
    virtual INT_PTR GetQuestEndDate(DWORD_PTR dwArg1, DWORD dwArg2); // 106 0x4ECFC0
    virtual WORD GetQuestAchievementCountByName(DWORD_PTR dwArg1); // 107 0x4ECFE0
    virtual BOOL AddQuestAchievementCount(DWORD dwArg1);    // 108 0x4ED000
    virtual BOOL SetQuestAchievementCount(DWORD dwArg1, DWORD dwArg2); // 109 0x4ED030
    virtual BYTE GetRecvQuestCount();                       // 110 0x4ED020
    // 111 0x4ED050
    virtual BOOL UpdateQuestContentsString(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3,
                                           DWORD dwArg4,
                                           DWORD dwArg5, DWORD dwArg6, DWORD dwArg7, DWORD dwArg8,
                                           DWORD dwArg9);
    virtual BOOL UpdateQuestStartDataAll(DWORD dwArg1);     // 112 0x4ED0C0
    // 113 0x4ED090
    virtual BOOL UpdateQuestTimeLimit(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4);
    virtual BOOL UpdateQuestNpcID(DWORD dwArg1, DWORD dwArg2); // 114 0x4ED0E0
    // 115 0x4ED4A0
    virtual BOOL SendQuestEventMessage(DWORD_PTR dwArg1, DWORD dwArg2, DWORD dwArg3);
    virtual BOOL SendQuestNpcChat(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 116 0x4ED180
    virtual BOOL SendQuestStartTimeBar(DWORD dwArg1, DWORD dwArg2); // 117 0x4ED1F0
    virtual BOOL SendQuestCatchMobResult(DWORD dwArg1, DWORD dwArg2); // 118 0x4ED240
    virtual int IsCatchMob(DWORD_PTR dwArg1);                   // 119 0x4ED290
    virtual int DeleteMobForCatchQuest(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 120 0x4ED310
    virtual int SpawnCatchCOSForCatchQuest(DWORD_PTR dwArg1, DWORD dwArg2); // 121 0x4ED3F0
    virtual int SearchHaveCatchMob(DWORD dwArg1);           // 122 0x4ED430
    virtual BOOL DeleteCatchCOS(DWORD dwArg1);              // 123 0x4ED450
    virtual BOOL SetInsDungeonInfo(DWORD dwArg1, DWORD dwArg2); // 126 0x4ED460
    virtual int GetInsDungeonInfo(DWORD dwArg1);            // 127 0x4ED470
    virtual BOOL SetEventResultInfo(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3); // 128 0x4ED480
    virtual BYTE GetEventResultInfo(DWORD dwArg1, DWORD dwArg2); // 129 0x4ED490
    virtual INT_PTR GetVolatileQuestData(DWORD dwArg1);         // 131 0x4ED4E0
    virtual INT_PTR GetVolatileEventData(DWORD dwArg1);         // 132 0x4ED500
    // 133 0x4ED520
    virtual INT_PTR RegisterSpot_Object(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                    DWORD dwArg5);
    // 134 0x4ED5D0
    virtual INT_PTR RegisterSpot_Position(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4,
                                      DWORD dwArg5, DWORD dwArg6, DWORD dwArg7);
    virtual BOOL UnregisterSpot(DWORD dwArg1);              // 135 0x4ED640
    virtual BOOL UnregisterSpotByQuest(DWORD dwArg1);       // 136 0x4ED660
    // 137 0x4ED680
    virtual int InquireSameItem(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4,
                                DWORD dwArg5);
    virtual BYTE FindEmptySlotNum(DWORD dwArg1, DWORD_PTR dwArg2); // 138 0x4ED880
    // 139 0x4EE370
    virtual INT_PTR AddItem_EXT(int nArg1, const char* pszCodeName, int nCount, DWORD* pdwResult,
                            int nArg5, int nArg6, int nArg7, int nArg8, INT_PTR nArg9, int nArg10,
                            int nArg11, INT_PTR nArg12);
    // 140 0x4EEB70
    virtual INT_PTR DelItem_EXT(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD_PTR dwArg4,
                                DWORD dwArg5,
                            DWORD dwArg6);
    virtual int MutateItemAt(DWORD dwArg1, DWORD_PTR dwArg2);   // 141 0x4EFB60
    virtual int CompareMyAndGuildMaster();                  // 142 0x4E4B30
    virtual BOOL QB_ForceBlockOperation(DWORD dwArg1);      // 143 0x4DDD10 GObjPC.cpp
    virtual BOOL QB_ReleaseBlockedJob(DWORD dwArg1);        // 144 0x4DDD20 GObjPC.cpp
    virtual int QB_IsBlocked(DWORD dwFlag);                 // 145 0x4DDD30 GObjPC.cpp
    virtual BYTE GetCurArmorType(DWORD_PTR dwArg1);             // 146 0x4EEF20
    virtual void SaveCurPosAsLastTelPosition();             // 153 0x4E0250
    virtual BOOL GetEquipedWeaponType(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 154 0x4EF000
    virtual void RefreshEventGuideData();                   // 155 0x4EF030
    virtual BOOL BackupData(int nArg1, int nArg2);          // 157 0x4E64D0
    virtual CMsg* AllocMsgForPeer(WORD wOpcode);            // 158 0x4E0830
    virtual BOOL SendMsgToPeer(CMsg* pMsg);                 // 159 0x4E0860
    virtual int IsFirstTalkMenuEnable();                    // 162 0x4F0730
    virtual void ShowFirstTalkMenu();                       // 163 0x4F05D0
    virtual BOOL EnableTalkMenuItem(DWORD_PTR dwArg1, DWORD dwArg2); // 164 0x4F0490
    virtual void ResetQuestBlock();                         // 165 0x4F03B0
    virtual int RegisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2); // 166 0x4F03C0
    virtual int UnregisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2); // 167 0x4F03E0
    virtual int IsInteractionAble(DWORD_PTR dwArg1);            // 168 0x4F0400
    // Slots 169 / 170: CGObjNPC's bodies (0x4C48D0 / 0x4C4940, folded; GObjNPC.cpp).
    virtual BOOL ChattingByProxy(DWORD_PTR dwText);             // 169 0x4C48D0 sub_4C48D0
    virtual BOOL ChattingByProxyArg(DWORD_PTR dwText, DWORD_PTR dwArgs); // 170 0x4C4940 sub_4C4940
    virtual BOOL SetCharacterState(DWORD dwArg1, DWORD dwArg2); // 171 0x4F0AD0
    virtual WORD ExpandInventory(DWORD dwArg1, DWORD dwArg2); // 173 0x4E1910
    virtual WORD ExpandInventory2(DWORD dwArg1);            // 174 0x4E19D0
    virtual int IsUsingBunusTimeOfGoldTimeItem();           // 175 0x4F1030
    virtual int IsPremiumItemPlayState();                   // 176 0x4F1080
    virtual int IsQuestByCompositeItem(DWORD dwArg1);       // 177 0x4F0F30
    virtual int UseQuestByCompositeItem(DWORD dwArg1);      // 178 0x4F0F70
    virtual BYTE GetRemainCountOfQuestByCompositeItem(DWORD dwArg1); // 179 0x4F0FD0
    virtual BYTE GetMaxCountOfQuestByCompositeItem(DWORD dwArg1); // 180 0x4F1000
    virtual INT_PTR GetCurSelectedObj();                        // 185 0x4ED300
    virtual int IHaveTradeItem();                           // 186 0x4EC890
    virtual int IHaveCart();                                // 187 0x4EC8A0
    virtual int GetWorldLayerEventHandlers2();              // 188 0x4EC8B0
    virtual int IHaveMercenary();                           // 189 0x4DDC70 GObjPC.cpp
    virtual BOOL BanToDefaultWorld(DWORD dwArg1);           // 190 0x4F1190
    virtual int EnterScriptMode(DWORD_PTR dwArg1, DWORD dwArg2); // 196 0x4F12B0
    // 199 0x4F15B0
    virtual int CountEmptyInventory(DWORD dwArg1, DWORD_PTR dwArg2, DWORD dwArg3, DWORD dwArg4);
    virtual BOOL EngageBuffSkill(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 200 0x4F1800
    virtual int PostTempleReputationSetReq(std::string strArg1, DWORD dwArg2); // 201 0x4F1640
    virtual int PostTempleReputationCheckReq(std::string strArg1); // 202 0x4F1740
    virtual void NotifyClientAPIconStatus();                // 203 0x51ABB0
    virtual int IsActiveBuff(DWORD_PTR dwArg1);                 // 204 0x4F1920
    virtual int GetRemainSkillPoint();                      // 205 0x4DDD00 GObjPC.cpp
    // 206 0x4EC8C0
    virtual int ShowRewardWindow(DWORD dwArg1, DWORD dwArg2, DWORD_PTR dwArg3, DWORD_PTR dwArg4);
    virtual int IsAccomplishedCollectionBook_Theme(DWORD dwArg1); // 207 0x4F2AB0
    virtual int IsAccomplishedCollectionBook_Theme2(DWORD_PTR dwArg1); // 208 0x4F2A90
    virtual int IsRegisteredCollectionBook_Item(DWORD dwArg1, DWORD dwArg2); // 209 0x4F2AF0
    virtual int IsRegisteredCollectionBook_Item2(DWORD_PTR dwArg1); // 210 0x4F2AD0
    // 212 0x4E0DC0
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);
    virtual void FreeToPool(CGObj** ppObj);                 // 213 0x4DE2A0 GObjPC.cpp
    virtual void Release();                                 // 214 0x4DEC10
    virtual void PostInitialize();                          // 215 0x4E2EC0
    virtual BYTE OnDecayed();                               // 218 0x4E6F40
    virtual int CanChangeRegion(DWORD_PTR dwArg1, DWORD_PTR dwArg2); // 220 0x4EB220
    virtual int CanEnterProxyTerrain() { return 1; }        // 221 0x5ECFD0 ReturnConst_1_3
    // 222 0x4DF590
    virtual int MoveTo(DWORD* pdwWorldRegion, WORD wRegionID, float x, float y, float z, int nMode);
    // 0x699D80 (folded: an assert, then retn 8; C111)
    virtual void SetID64(__int64 nID64) { BSAssertFail(); } // 223
    virtual __int64 GetID64();                              // 224 0x4DDCC0 GObjPC.cpp
    virtual void WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg); // 227 0x4EF0C0
    virtual void SetRegion(void* pRegion);                  // 235 0x4E6FE0
    virtual BYTE ReadMoveState(CMsg* pMsg);                 // 291 0x4E6130
    virtual void WriteMoveState(CMsg* pMsg, BYTE byValue);  // 292 0x4E6040
    virtual void WriteStateToStream(CByteStream* pStream, int nMode); // 293 0x4E5B00
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294 0x4E5A10
    virtual void SetRegionLink(void* pLink, DWORD dwArg2);  // 299 0x4E6F60
    virtual void StopMove(float fAngle, int nArg2);         // 300 0x4EF340
    virtual void SetSpeedMode(BYTE byMode);                 // 303 0x4EC820
    virtual BOOL IsMoving();                                // 304 0x4EF380
    virtual int MoveBy(const Vector3* pStep);                 // 305 0x4EF300
    virtual int DieDefault();                               // 306 0x529B10
    virtual int DieInSiege();                               // 307 0x52CDB0
    virtual int UseTeleport(const DWORD* pTarget, int nFlag); // 309 0x4EF480
    virtual void WriteVitalInfo(BYTE byMode, CMsg* pMsg);   // 310 0x4E6330
    virtual void OnDeath(DWORD_PTR dwArg1);                     // 311 0x4E67E0
    virtual int OffsetItemDurability(DWORD dwArg1, DWORD dwArg2); // 312 0x4E7100
    virtual BYTE SendVitalChange();                         // 313 0x4E3F30
    // 317 0x52AA30
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);
    // 318 0x52D860
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    virtual void BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID); // 320 0x4E63F0
    virtual int vf321();                                    // 321 0x4DDCD0 GObjPC.cpp
    virtual void OnDamageDealt(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3); // 322 0x4E27C0
    virtual void NotifyRelations(DWORD dwFlags);            // 323 0x4EBD50
    virtual int vf329(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3); // 329 0x4E8F20
    virtual int vf330(DWORD_PTR dwArg1, DWORD_PTR dwArg2, DWORD_PTR dwArg3); // 330 0x4E8FC0
    virtual int GetRefObjDword250();                        // 332 0x4E6F30
    virtual INT_PTR vf333(DWORD_PTR dwArg1);                        // 333 0x4F0320
    virtual void SendCharStats();                           // 334 0x4EBE30
    virtual int IsGM();                                     // 335 0x4E5950
    virtual int IsRiding();                                 // 336 0x4DDCA0 GObjPC.cpp
    virtual int IsTraderSideJob();                          // 337 0x4E59C0
    virtual int IsThiefSideJob();                           // 338 0x4E59E0
    virtual int IsJobEnemy(DWORD_PTR dwArg1);                   // 339 0x4EB5C0
    virtual int GetUserExtra4(DWORD_PTR dwArg1);                // 340 0x4E5980
    virtual int GetUserExtra3(DWORD_PTR dwArg1);                // 341 0x4E59A0
    virtual void SetAsyncQueryPending(BYTE byValue);        // 342 0x4E0A60
    virtual void LoadRefParams(DWORD dwArg1);               // 346 0x4E3200
    virtual int vf347();                                    // 347 0x4EAE50
    virtual int CreateInventory(DWORD_PTR dwArg1);              // 349 0x4E12E0
    virtual BOOL InventoryHasItem();                        // 351 0x4DDCF0 GObjPC.cpp
    virtual int CreateAvatarInventory(DWORD_PTR dwArg1);        // 352 0x4E1340
    virtual void OnCmd(CMsg* pMsg);                         // 358 0x4ECBC0
    virtual BOOL IsCasting();                               // 360 0x4EF880
    virtual void RegenerateHPMP();                          // 362 0x4E2990
    virtual void OnTick1s();                                // 364 0x4EB780
    virtual void OnTick10s();                               // 365 0x4EB7A0
    virtual void OnTick60s();                               // 366 0x4EB7C0
    virtual void OnTick600s();                              // 367 0x4EB850
    virtual void ReleaseRelations();                        // 370 0x4EBD90
    virtual int HasAmmo();                                  // 371 0x4EC510
    virtual int vf372();                                    // 372 0x4EC5A0
    virtual void OnAsyncQueryResult(DWORD_PTR dwArg1, DWORD dwArg2); // 373 0x4E9440
    virtual CTimedJobManager* vf374();                      // 374 0x4DDD50 GObjPC.cpp
    virtual INT_PTR vf375(DWORD dwArg1);                        // 375 0x4DDBA0 GObjPC.cpp
    virtual int DispatchMsg(CMsg* pMsg);                    // 376 0x50EEE0
    virtual void StorageOperation(DWORD_PTR dwArg1);            // 386 0x50F5C0
    virtual WORD CheckPickItem(DWORD dwArg1);               // 387 0x526AC0
    virtual int OnTownGuardCreated();                       // 391 0x4DF9E0
    virtual int vf392(DWORD_PTR dwArg1);                        // 392 0x4F1230
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 394 0x5293A0
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3); // 395 0x52BF90
    virtual int vf397(DWORD dwArg1);                        // 397 0x4E5960
    // 0x4F0C20 (no argument, plain retn): the chat limiter m_ChatLimiter of a region chat
    // (CGObjChar::vf382).
    virtual int CheckChatLimit();                           // 398 0x4F0C20
    virtual int vf399();                                    // 399 0x4EC5D0
    virtual int vf400(DWORD dwArg1);                        // 400 0x4EC600
    virtual int vf401(DWORD_PTR dwArg1, DWORD_PTR dwArg2);          // 401 0x529770
    virtual int vf402(DWORD dwArg1, DWORD dwArg2);          // 402 0x52CA40 (jumps to 401)
    virtual int vf403(DWORD_PTR dwArg1);                        // 403 0x52B6D0
    virtual int vf404(DWORD_PTR dwArg1);                        // 404 0x52DA50
    virtual int vf405(DWORD_PTR dwArg1);                        // 405 0x52BC10
    virtual int vf406(DWORD_PTR dwArg1, DWORD dwArg2, DWORD_PTR dwArg3); // 406 0x52BC90
    virtual int vf407(DWORD_PTR dwArg1, DWORD dwArg2);          // 407 0x52BD70
    virtual int vf408() { return 0; }                       // 408 0x559C70 ReturnConst_0_6
    virtual int vf409(DWORD dwArg1, DWORD_PTR dwArg2);          // 409 0x528F30
    virtual int vf410(DWORD_PTR dwArg1);                        // 410 0x528CF0
    virtual int vf411(DWORD_PTR dwArg1, DWORD_PTR dwArg2);          // 411 0x528E90
    virtual int vf412() { return 0; }                       // 412 0x559C70 ReturnConst_0_6
    virtual int vf413(DWORD dwArg1, DWORD_PTR dwArg2);          // 413 0x528F30
    virtual int vf414(DWORD dwArg1, DWORD dwArg2);          // 414 0x4EB670
    virtual INT_PTR vf415();                                    // 415 0x52AA90
    virtual int vf416();                                    // 416 0x52D9B0
    virtual int vf417();                                    // 417 0x52B030
    virtual int vf418();                                    // 418 0x52DA30
    virtual int vf419(DWORD dwArg1, DWORD dwArg2);          // 419 0x4EF120
    // 420 0x4EA6A0 (GObjPC_Exp.cpp): the experience of a killed character for the damage.
    virtual int GainKillExp(CGObjChar* pTarget, DWORD dwDamage, float fRate, int nFlags);
    virtual int vf421(DWORD_PTR dwArg1, DWORD dwArg2);          // 421 0x4EAC40
    virtual INT_PTR vf422(DWORD_PTR dwArg1);                        // 422 0x50F1A0
    virtual int vf423(DWORD dwArg1);                        // 423 0x4ED100
    virtual void vf424(DWORD dwEventID, BYTE byNext, DWORD dwShare02); // 424 0x4ED120
    virtual BOOL vf425(GOBJ_PARTY_SHARE* pShare, DWORD dwEventID); // 425 0x4ED160
    virtual void vf426();                                   // 426 0x4EBE20

    // The storage operation handlers of g_apfnPCStorageOp (GObjPC_StorageManipulator.cpp; the
    // table is filled by the dynamic initializer of GObjPC_StorageOp.cpp). The operations of
    // each handler follow its address.
    WORD StorageOp_MoveItem(STORAGE_UPDATE* pUpdate);              // 0x523860 0x00 / 0x10
    WORD StorageOp_MoveAlliedStorage(STORAGE_UPDATE* pUpdate);     // 0x523AA0 0x1A / 0x1B
    WORD StorageOp_ChestMoveItem(STORAGE_UPDATE* pUpdate);         // 0x523EC0 0x01
    WORD StorageOp_ChestToInventory(STORAGE_UPDATE* pUpdate);      // 0x524090 0x03
    WORD StorageOp_InventoryToChest(STORAGE_UPDATE* pUpdate);      // 0x524160 0x02
    WORD StorageOp_GuildChestGold(STORAGE_UPDATE* pUpdate);        // 0x5243D0 0x20 / 0x21
    WORD StorageOp_InventoryToGuildChest(STORAGE_UPDATE* pUpdate); // 0x524510 0x1E
    WORD StorageOp_GuildChestToInventory(STORAGE_UPDATE* pUpdate); // 0x5247D0 0x1F
    WORD StorageOp_GuildChestMoveItem(STORAGE_UPDATE* pUpdate);    // 0x5248A0 0x1D
    WORD StorageOp_PickItem(STORAGE_UPDATE* pUpdate);              // 0x526090 0x06 / 0x11
    WORD StorageOp_DropItem(STORAGE_UPDATE* pUpdate);              // 0x5264E0 0x07 / 0x12 / 0x17
    // sub_4B29A0 (item in edi; player, update pushed; CGObjCOS_Pet::vf386, sub_526090;
    // GParamKeeper.cpp): the item goes into the inventory (gold to the price block, slot 0xFE).
    WORD PickItemIntoInventory(CGItem* pItem, STORAGE_UPDATE* pUpdate);
    // sub_4B2AB0 (__stdcall; sub_5264E0; GParamKeeper.cpp): the item of slot +3 drops to the
    // player's place.
    WORD DropInventoryItem(STORAGE_UPDATE* pUpdate);
    // RemoveParamKeeperItemEntry_2 (0x4E3860; item in eax, owner and mode pushed; GObjPC.cpp):
    // the parameters of the item (and of its set) leave the player (mode 1 without the notice)
    // and the skill block; a weapon resets the base values 33 .. 37 and the ranges, an armour
    // its element pair (by the TypeID group), the speed of the equip set (23 / 24, 141: 1 / 9
    // 20 / 80, 2 / 10 10 / 90, 3 / 11 and none 0 / 100; another type is asserted and logged) and
    // calls slot 314; a shield clears 58 / 59.
    void RemoveItemParamEntries(CGItem* pItem, int nMode);
    WORD StorageOp_BuySilkmallItem(STORAGE_UPDATE* pUpdate);       // 0x526610 0x18
    WORD StorageOp_BuyItem(STORAGE_UPDATE* pUpdate);               // 0x5266A0 0x08 / 0x13 / 0x2B
    WORD StorageOp_SellItem(STORAGE_UPDATE* pUpdate);              // 0x5267F0 0x09 / 0x14
    WORD StorageOp_TradeAddItem(STORAGE_UPDATE* pUpdate);          // 0x526910 0x04
    WORD StorageOp_TradeRemoveItem(STORAGE_UPDATE* pUpdate);       // 0x526A50 0x05
    WORD StorageOp_DropGold(STORAGE_UPDATE* pUpdate);              // 0x526B00 0x0A
    WORD StorageOp_ChestGold(STORAGE_UPDATE* pUpdate);             // 0x526CE0 0x0B / 0x0C
    WORD StorageOp_TradeSetGold(STORAGE_UPDATE* pUpdate);          // 0x526E20 0x0D
    WORD StorageOp_AvatarItem(STORAGE_UPDATE* pUpdate);            // 0x526ED0 0x23 / 0x24
    WORD StorageOp_PushToLinkedStorage(STORAGE_UPDATE* pUpdate);   // 0x526F20 0x27
    WORD StorageOp_PopFromLinkedStorage(STORAGE_UPDATE* pUpdate);  // 0x527090 0x28
    WORD StorageOp_CheckItemData(STORAGE_UPDATE* pUpdate);         // 0x527180 0x2A

    // Former free functions (R4a, CGObjPC / PC placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObjPC.
    // sub_430A20 (__cdecl): sends the size bytes of the buffer to the player's client in packets of
    // the opcode (slots 158 / 159), each filled up to 0x20 bytes below its capacity.
    void SendBufferSplit(const CStreamBuffer* pBuffer, WORD wOpcode); // 0x430A20
    // sub_4959D0 (player in eax): the player is in a free battle team (+0x21EC 1 .. 5).
    BOOL IsInFreeBattleTeam();                              // 0x4959D0
    // sub_49A390 (player in esi, 11 arguments): CTimedJobManager::AddJob (sub_655BE0) on the
    // service set (the timed job manager of the player, slot 374) registers a timed job; 0
    // without one, 1 on success.
    // 0x49A390
    int RegisterTimedJob(int nCategory, DWORD dwRefID, DWORD dwEndTime, int nArg5, int nArg6, int nArg7,
                         int nArg8, int nArg9, __int64 nItemID, int nArg12);
    // sub_49A400 (player in esi, category in bl): CTimedJobManager::HasJobOfCategory, 0 without
    // a manager.
    int HasTimedJobOfCategory(BYTE byCategory);             // 0x49A400
    // sub_49A430 (player in esi, code in ebx; CUsedItemLimit::vf07):
    // CTimedJobManager::HasCharParamJob, 0 without a manager.
    BOOL HasCharParamJob(int nParamCode);                   // 0x49A430
    // sub_49A460 (player in esi; CUsedItemLimit::vf07): CTimedJobManager::FindCompositeItemJob
    // found a job.
    BOOL HasCompositeItemJob(int nWorkKind, int nID);       // 0x49A460
    // sub_4AC8D0 (out in eax, player in ecx; sub_4AD4A0, sub_4B0490): the place +0x2284 of the
    // player (a copy of the place a structure is used from).
    GOBJ_PLACE* CopyPlace2284(GOBJ_PLACE* pOut);            // 0x4AC8D0
    // sub_4B26C0 (__fastcall; CGObjPC::vf139, sub_508950): the inventory slot of a stack of the
    // item with the code name that takes nCount more, 0xFF when there is none.
    BYTE FindStackSlotByCodeName(const char* pszCodeName, int nCount); // 0x4B26C0
    // sub_4B2890 (player in eax, item pushed): the inventory slot for the item: a stack it merges
    // into completely, else the first empty slot; 0xFF when there is none.
    BYTE FindSlotForItem(CGItem* pItem);                    // 0x4B2890
    // The DWORD at +0x2300 written by the 0x6903 packet: CGObjPC::m_dw2300 (GObjPC.h).
    // sub_4DEE90: the WORD of the 0x7803 request.
    void SetEnterGameValue(WORD wValue);                    // 0x4DEE90
    // GObjPC_World.cpp
    // sub_4DEF00
    void CloseTradeAndStall();                              // 0x4DEF00
    // sub_4DEF90
    void LeaveWorldMembers(BYTE byReason);                  // 0x4DEF90
    // sub_4DF050 (player in ecx, 4 pushed): closes the connection of the player (reason 4 when
    // the shard manager or the agent server is gone).
    void Disconnect(int nReason);                           // 0x4DF050
    // sub_4DF6B0 (__stdcall): the last step of the world entry.
    void OnEnteredWorld();                                  // 0x4DF6B0
    // sub_4E0050
    int ReleaseCmdSource(BYTE byReason);                    // 0x4E0050
    // sub_4E00A0 (player in eax): the ID of the agent server the player is connected through.
    WORD GetAgentServerID();                                // 0x4E00A0
    const AGENT_CLIENT_CONTEXT* GetClientContext();         // 0x4E00C0
    // sub_4E00D0
    BOOL IsClientKind3();                                   // 0x4E00D0
    // sub_4E00F0
    void GetSavedPlace(WORD* pwRegion, Vector3* pPos, WORD* pwWorld); // 0x4E00F0
    // sub_4E0330
    void SaveDeathPoint();                                  // 0x4E0330
    // sub_4E0410: moves the player to the position.
    void SetPosition(const Vector3* pPos, WORD wRegion, DWORD dwWorld); // 0x4E0410
    // GObjPC_Enter.cpp (CGObjPC::vf391): the siege fortress notices 0x385F.
    // sub_4E04D0
    void SendFortressGuildInfo();                           // 0x4E04D0
    // sub_4E05A0
    void SendFortressInfoA(DWORD dwFortress);               // 0x4E05A0
    // sub_4E0680
    void SendFortressInfoB(DWORD dwFortress);               // 0x4E0680
    // sub_4E0750
    void SendFortressInfoC(DWORD dwFortress);               // 0x4E0750
    // sub_4E08A0 (the player in ebx): the saved return point (region, position, world), region 0
    // without one.
    void GetReturnPoint(WORD* pwRegion, Vector3* pPos, DWORD* pdwWorld); // 0x4E08A0
    // sub_4E0A40
    // 0x4E0A40
    static void GetTeleportPoint(const void* pTeleport, WORD* pwRegion, Vector3* pPos,
                                 WORD* pwWorld);
    // sub_4E0AB0 (player in eax, cooldown ID in ebx, delay pushed): starts the cooldown.
    void StartItemCooldown(int nCoolID, float fDelay);      // 0x4E0AB0
    // GObjPC_State.cpp
    // sub_4E0C20
    void SetStateByte12(BYTE byValue);                      // 0x4E0C20
    // sub_4E0D50
    void StartState13Job(void* pTarget);                    // 0x4E0D50
    // sub_4E0DB0
    void SetStateByte14(BYTE byValue);                      // 0x4E0DB0
    // GObjPC_Life.cpp
    // sub_4E1120 (player in edi; CGObjPC::vf212): HP / MP of an empty record, the PK state, the
    // penalty, the job state and the job of the equipped suit.
    void InitStates();                                      // 0x4E1120
    // GObjPC_Inventory.cpp
    // sub_4E13B0
    BOOL HasExInventoryQuest();                             // 0x4E13B0
    // sub_4E1A30 / sub_4E1AD0 (player in eax, the job's data +0x40 in edi; sub_4C8180): the loaded
    // chest / avatar inventory to the player.
    BOOL OnChestLoaded(PCData* pData);                      // 0x4E1A30
    BOOL OnAvatarInventoryLoaded(PCData* pData);            // 0x4E1AD0
    // sub_4E1B70
    BOOL SendChest();                                       // 0x4E1B70
    // sub_4E1CB0
    BOOL SendGuildChest();                                  // 0x4E1CB0
    // sub_4E1DF0
    void OnAttacked(CGObjChar* pAttacker);                  // 0x4E1DF0
    // GObjPC_PK.cpp
    // sub_4E1EF0
    void ClearState2178();                                  // 0x4E1EF0
    // sub_4E1F60
    void OnKill(const BYTE* pAttack, CGObjChar* pTarget, CGObjChar* pHit); // 0x4E1F60
    // sub_4E2200
    BOOL IsHostileTo(CGObjPC* pA);                          // 0x4E2200
    // sub_4E2260
    BYTE GetRelationMask(DWORD* pdwLast);                   // 0x4E2260
    // sub_4E23E0
    BOOL CanAttackInRelation(int nRelation, CGObjPC* pB, int nFlag); // 0x4E23E0
    // sub_4E2570
    void EraseFromMap2030(DWORD dwGameID);                  // 0x4E2570
    // sub_4E25C0
    void OnAttackPC(CGObjChar* pOther, int nFlag);          // 0x4E25C0
    // sub_4E2730
    int GetCommonRelation(BYTE byMaskA, BYTE byMaskB, CGObjPC* pB); // 0x4E2730
    // sub_4E2830
    void OffsetTrijobExp(int nAmount);                      // 0x4E2830
    // sub_4E2910
    void SetStateByte0D(BYTE byValue);                      // 0x4E2910
    // sub_4E2940
    void SetPKState(BYTE byValue);                          // 0x4E2940
    // 0x4E2C30
    static BOOL RandomizeSpawnPlace(GOBJ_PLACE* pPlace, BYTE byRace, GOBJ_PLACE* pOut, int nFlag);
    // sub_4E30D0 (player in esi; CGObjPC::vf212, sub_4E4D90, sub_59C4E0, sub_59FD60): the
    // experience / skill point rates from the level and the highest mastery level.
    void UpdateExpRates();                                  // 0x4E30D0
    // sub_4E3BB0 / sub_4E3EB0: the steps of the world entry.
    void PrepareEnterWorld();                               // 0x4E3BB0
    void SendEnterWorldData();                              // 0x4E3EB0
    // GObjPC_Gold.cpp
    // sub_4E3FB0
    void SendStatUpdate(BYTE byKind, DWORD dwValue);        // 0x4E3FB0
    // sub_4E4140
    void PayGold500000();                                   // 0x4E4140
    // GObjPC_TrainingCamp.cpp (sub_4E4410 above)
    // sub_4E4580: CGObjPC::UpdateTrainingCampExpBuff (GameWorldExtern.h).
    // sub_4E4170
    void Sub4E4170();                                       // 0x4E4170
    // sub_4E41F0
    // 0x4E41F0
    void OnGainExpInCamp(int* pnExp, int* pnLeft, int* pnTaken, DWORD* pdwDonor, BYTE byKind);
    // sub_4E4250
    void SaveUpExp(int* pnExp);                             // 0x4E4250
    // sub_4E42B0
    void TakeDonorBuffPoints(int* pnLeft, int* pnTaken, DWORD* pdwDonor); // 0x4E42B0
    // sub_4E4340
    void Sub4E4340();                                       // 0x4E4340
    // sub_4E4360
    int Sub4E4360();                                        // 0x4E4360
    // sub_4E43A0
    int Sub4E43A0();                                        // 0x4E43A0
    // sub_4E43E0
    int Sub4E43E0();                                        // 0x4E43E0
    // GObjPC_TrainingCamp.cpp: sub_4E4410 (player in esi, kind pushed; CGObjPC::vf391): the camp
    // buff of
    // slot 0 of the member (kind 1 while minutes are left, 7 when it expired).
    void Sub4E4410(BYTE byKind);                            // 0x4E4410
    // sub_4E4650
    void PayGold100000();                                   // 0x4E4650
    // sub_4E4680
    WORD CheckCreateCamp(DWORD* pdwOut);                    // 0x4E4680
    // sub_4E4780
    WORD CheckCampLeaderRequest(DWORD* pdwOut);             // 0x4E4780
    // sub_4E4800
    WORD CheckCampInvite(DWORD dwGameID);                   // 0x4E4800
    // sub_4E4890
    WORD CheckCampJoin(CGObjPC* pInviter);                  // 0x4E4890
    // 0x4E4950
    WORD CheckCampLeaderAction();                           // 0x4E4950
    // sub_4E4A10
    WORD CheckCampLeader();                                 // 0x4E4A10
    // sub_4E4A90
    WORD CheckCampLeader2();                                // 0x4E4A90
    // sub_4E4AA0
    WORD CheckCampApply();                                  // 0x4E4AA0
    // sub_4E4D90 (__stdcall player, old level, new level; CGObjPC::vf92): the level change.
    void SetLevel(BYTE byOldLevel, BYTE byLevel);           // 0x4E4D90
    // sub_4E5940 (player in eax): byte 0x11 of the state block is 1.
    BOOL IsStateByte11Set();                                // 0x4E5940
    // +0xA30 of a character, the skill state block (sub_59B300): CGObjChar::GetSkillBlock,
    // GSkillObject.h; its roll (sub_5A1A20) is CGCharSkillBlock::Roll (GObjChar.h).
    // sub_59B300 (status in eax, block in ebx): CGCharSkillBlock::OnStatus24End.
    // sub_4E6590 (caster in eax, owner in ecx): the PvP value of a state between two players.
    static DWORD GetAbnormalPvPValue(CGObjChar* pCaster, CGObjChar* pOwner); // 0x4E6590
    // sub_4E67B0 (player in esi; CGObjPC::vf306 / vf307): the potion recoveries emptied, the
    // asynchronous job of type 0 with (6, 6) removed, the DWORD +8 of the state block 0.
    void ResetOnDie();                                      // 0x4E67B0
    // sub_4E6820 (player in eax, killer pushed)
    void TrijobDeathPenalty(CGObjChar* pKiller);            // 0x4E6820
    // sub_4E6930 (player in eax)
    int GetDeathDropChance();                               // 0x4E6930
    // sub_4E6980 (killer in ecx, player pushed)
    void DeathPenalty(CGObjChar* pKiller);                  // 0x4E6980
    // sub_4E6D60 (killer in eax, player in ebx)
    void SiegeDeathPenalty(CGObjChar* pKiller);             // 0x4E6D60
    // sub_4E6EC0 (player in eax, killer in esi)
    void ApplyDeathPenalty(CGObjChar* pKiller);             // 0x4E6EC0
    // sub_4E7210 (slot in dl, repair points in ecx, player in esi, gold pushed; sub_4C7AF0): the
    // repair of the inventory slot is paid and sent.
    void ApplyRepair(BYTE bySlot, int nRepair, __int64 nGold); // 0x4E7210
    // sub_4E7250 (opcode in ecx, player in esi, error pushed): the failure answer to the client.
    BOOL SendError(WORD wOpcode, WORD wError);              // 0x4E7250 (eax: the send's)
    // sub_4E72A0 (out in esi, player in edi, ID pushed; the NPC requests 0x511860 .. 0x513190): the
    // NPC of the ID the player talks to; 1, 0x1C0D when the NPC has no relation to the player, or
    // the error of the find.
    WORD FindInteractionNPC(CGObjChar** ppNPC, DWORD dwTargetID); // 0x4E72A0
    void OnQuerySucceeded(AQ_Base* pJob);                   // 0x4E73D0
    void OnQueryFailed(AQ_Base* pBase);                     // 0x4E9110
    // sub_4E9480 (owner ID in eax; player, update pushed; sub_4E73D0): the 0xB034 answer of a
    // storage update to the player (the storage of the owner: the player's chest for operation 2,
    // else the inventory of the owner), with the item data, the events and the pet notices of the
    // operation. Operations 4 / 5 assert.
    void SendStorageUpdate(DWORD dwOwnerID, STORAGE_UPDATE* pUpdate); // 0x4E9480
    // sub_4E9AE0 (player in eax, update in edi; sub_4E9480): the currencies of the price block:
    // the silk amounts (bits 2 / 4 / 0x10), the guild points (bit 8) and the honor points of the
    // training camp (bit 0x20).
    void ApplyUpdatePrice(STORAGE_UPDATE* pUpdate);         // 0x4E9AE0
    // sub_4E9C40 (__stdcall; sub_50F1xx): the equipment moves of an inventory / avatar update:
    // 0x3038 / 0x3039 to the region, the items put on into pvecEquipped and the items taken off
    // into pvecUnequipped, the binding options and the job state of a job suit.
    // 0x4E9C40
    void OnEquipMoved(STORAGE_UPDATE* pUpdate, std::vector<CGItem*>* pvecEquipped,
                      std::vector<CGItem*>* pvecUnequipped);
    // sub_4EA050 (player in esi): the player can start a trade (not in state 0x100 of slot 145,
    // alive, state block +6 0 and +7 not 1); a trade ID (+0x1CC0) is asserted to be 0.
    BOOL CanStartTrade();                                   // 0x4EA050
    // sub_4EA0A0 (trade ID in eax, player in ecx): +0x1CC0 and the trade flag of the inventory
    // (sub_4B8F50, 1 for a trade ID, 0 for none).
    void SetTradeID(DWORD dwTradeID);                       // 0x4EA0A0
    // CGObjCOS +0x1CD8 (also read through a player in sub_4A8200), the owner of a COS:
    // CGObjCOS::GetOwner.
    // CGObjPC::vf424 / vf425 (0x4ED120 / 0x4ED160, GObjPC.h), the share slots of a player: 425
    // fills the share of the party for the event ID (TRUE: shared), 424 gets the next member index
    // of kind 0.
    // sub_4EA200 (player in esi; GS35): BYTE +0x10 of the party (+0x1CB8, asserted); bit 1 lets the
    // members pick up the items of each other.
    BYTE GetPartyFlags();                                   // 0x4EA200
    // sub_4EA230 (player in esi): the member count of the party of the player (+0x1CB8).
    int GetPartyMemberCount();                              // 0x4EA230
    // sub_4EA260 (party in eax, player in ecx): the party (+0x1CB8); byte 7 of the state block is
    // 2 with a party, 0 without.
    void SetParty(CParty* pParty);                            // 0x4EA260
    // sub_4EA280 (player in eax): the ID (+8) of the party of the player (+0x1CB8), 0 without one.
    DWORD GetPartyID();                                     // 0x4EA280
    // sub_4EA290 (guild in ecx, player in esi): the guild (+0x1CBC); a changed guild ID goes into
    // GuildID of the record (the update flag of the table asserted, no dirty bit) and slot 323
    // gets 0x10.
    void SetGuild(CGuild* pGuild);                            // 0x4EA290
    // sub_4EA2F0 (__thiscall; CGObjPC::vf391, the guild parts): the guild of the player (0x30FF) to
    // the region; nothing without a guild.
    void SendGuildInfo();                                   // 0x4EA2F0
    // sub_4EA580 (player in eax): the guild ID of the player's guild member (+0x1CBC), 0 without.
    DWORD GetGuildID();                                     // 0x4EA580
    // sub_5B9E00 (__thiscall; CGItemExpendable's guild recall item, the call user manager
    // asserted by the caller; Party.cpp): the transaction message 0x7030 (Transaction_NewMsg7C00
    // with the JID) {slot 5, the region and position of the place, the seconds of
    // ITEM_ETC_GUILD_RECALL's second parameter} to the shard manager. 1; 0 (asserted) without
    // the message or the item (the message is released).
    BOOL RequestGuildRecall();                              // 0x5B9E00
    // sub_5B9F70 (__thiscall, JID pushed; the call of a party member, the call user manager
    // asserted by the caller; Party.cpp, was CallUserMgr_Sub5B9F70): the transaction message
    // 0x751A {the JID, world and layer, a random start position of the world, 5} to the shard
    // manager. 1; 0 (asserted) without the message, the world or a start position (the
    // message is released).
    BOOL RequestUserRecall(DWORD dwJID);                    // 0x5B9F70
    // sub_4EA590 (__thiscall): the player is the master of his guild
    // (CGuildCommon::IsMemberMaster),
    // 0 without a guild.
    BOOL IsGuildMaster();                                   // 0x4EA590
    // sub_4EA5C0 (__thiscall): the player is the master (+0x0C) of his party.
    BOOL IsPartyMaster();                                   // 0x4EA5C0
    // sub_4EA5F0 (player in eax): the ID of the training camp (+0x1CCC), 0 without one.
    DWORD GetTrainingCampID();                              // 0x4EA5F0
    // sub_4EA600 (player in esi): HonorPoint of the player's training camp member record, 0
    // without a camp or a member.
    DWORD GetHonorPoint();                                  // 0x4EA600
    // Provided by GS35 .. GS41 (CGObjChar / CGObjPC), GS63, GS74 and the owner of 0xCC387C for
    // slots 329 / 330.
    // sub_4EA630 (player in eax): the alliance ID of the player's guild, 0 without.
    DWORD GetAllianceID();                                  // 0x4EA630
    // GS45: the slots 306 / 307 / 356 / 357 of the COS classes (0x529xxx / 0x52Cxxx / 0x52Dxxx).
    // GS35: sub_4EA670 (player in eax): BYTE +0x98 of the guild (+4 of the guild member +0x1CBC),
    // 0 without a guild member.
    BYTE GetGuildMercenaryFlags();                          // 0x4EA670
    // sub_4EA690 (player in eax; CGuildManager::OnMercenaryAttrPaid): the COS manager's
    // ApplyMercenaryGuildBonus (sub_4FDC70).
    void ApplyMercenaryGuildBonus();                        // 0x4EA690
    // sub_4EACA0 (player in eax, amount in edi): the gold of a picked-up gold item.
    void AddGold(int nAmount);                              // 0x4EACA0
    // sub_4EAE70 (amount in eax, player in ecx): PKPenaltyPoint offset (0 .. 200000), the murder
    // state, the penalty job of a murderer and 0x30CD.
    void OffsetPKPenaltyPoint(int nAmount);                 // 0x4EAE70
    // sub_4EAFD0 (amount in edx, player in edi, save flag pushed): TotalPK offset (0 .. 15) and
    // 0x30D3; returns the new value.
    int OffsetTotalPK(int nAmount, BOOL bSave);             // 0x4EAFD0
    // sub_4EB080 (player in esi, save flag pushed): TotalPK and PKPenaltyPoint back to 0 and
    // 0x30D3.
    void ClearPK(BOOL bSave);                               // 0x4EB080
    // sub_4EB140 (amount in eax, player in esi, save flag pushed): DailyPK offset (the amount at
    // most 15, the value 0 .. 15) and 0x30CE.
    void OffsetDailyPK(int nAmount, BOOL bSave);            // 0x4EB140
    // sub_4EB200 (player in eax): the day of the local time changed.
    void OnDayChanged();                                    // 0x4EB200
    // sub_4EB2C0 (player in ecx, reference object in eax): 1 when the player may summon the COS of
    // the reference object, otherwise the error code.
    WORD CanSummonCOS(const RefObjCommon* pRefCOS);         // 0x4EB2C0
    // sub_4EB2D0 (player in eax): the trijob requirement (1 .. 3 by slots 262 / 263) of an
    // equipment item; 1 or the error.
    WORD CheckTrijobEquip(BYTE byKind);                     // 0x4EB2D0
    // sub_4EB320 (owner in edi, caster in esi): the PvP check of a damage tick.
    BOOL CanDamageByAbnormal(CGObjChar* pOther, BYTE bIgnoreParty); // 0x4EB320
    // sub_4EB390 (character in esi, other player pushed): the character is a player and the guild
    // of the other is hostile to his guild (CGuildCommon slot 7 of the other's guild).
    static BOOL IsHostileGuild(CGObjChar* pChar, CGObjPC* pOther); // 0x4EB390
    // sub_4EB3D0 (player in eax): the byte +0x44 of the guild, 0 without a guild.
    BYTE GetGuildByte44();                                  // 0x4EB3D0
    // sub_4EB3F0 (player in eax; GS35): FALSE while the DWORD +0x2180 is set; else sets it to 60.
    BOOL StartSummonDelay();                                // 0x4EB3F0
    // sub_4EB410 (item in esi; player, out pushed): the cooldown of the item allows its use;
    // *pnCoolID gets its cooldown ID.
    BOOL CheckItemCooldown(int* pnCoolID, CGItem* pItem);   // 0x4EB410
    // sub_4EB590 (player in eax, value in esi): slot 8 (+0x20) of the world context controller
    // with the value (asserted, 0 without a controller).
    int CallController8(INT_PTR nValue);                        // 0x4EB590
    // sub_4EB620 (player in edi, other in esi): the other is a player whose job is the enemy of
    // the player's (thief 3 against trader / hunter, trader / hunter 1 / 2 against thief).
    BOOL IsJobEnemyOf(CGObjChar* pOther);                   // 0x4EB620
    // The CGObjPC parts (GS35 ..) and the party part (GS67): the kill of an NPC (DistributeExp /
    // OnDeath of CGObjNPC and CGObjCOS_GoldPet).
    // sub_4EB6B0 (NPC in ecx, player in esi): the player killed the NPC (a pet too).
    void OnKillNPC(CGObjChar* pNPC);                        // 0x4EB6B0
    // sub_4EB860 / sub_4EBA60 (CGObjPC::vf366, sub_4DEF90; GObjPC_TrainingCampBuff.cpp).
    void NotifyTrainingCampExpBuff(int bForce);             // 0x4EB860
    void NotifyTrainingCampBuffs(int bForce);               // 0x4EBA60
    // sub_4EC220 / sub_4EC250 (player in eax; CheckSkillPreEngageCondition_2, sub_5857B0),
    // AutoReloadMagazine (0x4EC290, player in ebx; sub_5857B0), sub_4EC340 (GObjPC_Equipment.cpp).
    CGItem* GetAmmo();                                      // 0x4EC220
    int GetAmmoCount();                                     // 0x4EC250
    int AutoReloadMagazine(int nUsed);                      // 0x4EC290
    int ReloadAmmo(CGItem* pAmmo);                          // 0x4EC340
    // sub_4EC640 (ID in eax, result in ecx, player pushed; sub_4FA430, sub_4FB2C0, sub_5119B0) /
    // sub_4EC750 (result in eax, player in ecx; sub_4FBDD0, sub_5119B0) / sub_4EC860 (character in
    // esi; sub_6182A0) (GObjPC_Ride.cpp).
    BOOL MountCOS(WORD* pwResult, DWORD dwGameID);          // 0x4EC640
    BOOL DismountCOS(WORD* pwResult);                       // 0x4EC750
    // sub_4ED910 (__stdcall player; sub_4C8130): the request of interaction 18, 0 on failure.
    BOOL Sub4ED910();                                       // 0x4ED910
    // 0x4EDD20
    BOOL ExchangeGachaItem(BOOL bWin, BYTE bySlot, DWORD dwRefItemID, WORD wCount,
                           const RefGachaItemSetRow* pReward);
    void SendGachaNotice(CGItem* pItem, const BYTE* pRequest); // 0x4EDF80
    // sub_4EE090 / sub_4EE1D0 (__thiscall player, request pushed; handlers of the request table),
    // sub_4F0940 (the amounts in eax / edx / ecx, player in esi, flag pushed; sub_4E73D0,
    // sub_4E9AE0, sub_618930) (GObjPC_Shard.cpp). sub_4F0750 is GameExtern.h's
    // CGObjPC::OnShardMsgAA00.
    void RelayRequestB02E(CMsg* pMsg);                      // 0x4EE090
    void RelayRequestB030(CMsg* pMsg);                      // 0x4EE1D0
    // sub_4EF3B0 (player in eax, type out in ecx): the type of the equipment set the player wears;
    // FALSE without one.
    BOOL GetEquipSetType(BYTE* pbyType);                    // 0x4EF3B0
    // sub_4EF450 (HP in ecx, MP in eax, flag in edx, player pushed): CPotionRecovery::Add of the
    // player.
    void AddPotionRecovery(int nHP, int nMP, BOOL bOverTime); // 0x4EF450
    // sub_4EF8B0 (__stdcall; sub_4ED910, sub_4EDD20) / sub_4EDF80 (capsule in eax, player in edi,
    // request pushed; sub_4E73D0) (GObjPC_Gacha.cpp). sub_4ED910 / sub_4EDD20 are
    // CGObjPC::Sub4ED910
    // / CGObjPC::ExchangeGachaItem (GObjNPCNPC.h).
    // 0x4EF8B0
    BOOL SaveMutatedItem(BYTE bySlot, BYTE byFlags, DWORD dw28, WORD w50, DWORD_PTR dw54);
    // GS35: sub_4EFA00 (inventory in esi): the changed item of the slot to the player (byMask
    // selects
    // the field: 0x20 the item, 0x40 the COS state byte, 0x80 the remaining seconds).
    // 0x4EFA00
    int SendItemChange(CGStorage* /*pInventory*/, BYTE bySlot, BYTE byMask, BYTE byValue,
                       DWORD dwValue);
    // GS35 / GS36 (CGObjPC): the experience rate of the pets of a player is CGObjPC::m_fDropRate
    // (+0x2280); sub_4EFD10 (pet in eax, reference object in ebx, owner pushed): the pet becomes
    // the
    // reference object (1: done). The kill calls sub_4EB6B0 / sub_4EA230 / slot 420 / sub_5BCA60
    // are declared in GObjNPC.h (CGObjPC::OnKillNPC, CGObjPC::GetPartyMemberCount: +0.03 of the
    // experience bonus for each member above 1, CGObjPC::GainKillExp, CParty::ShareKillExp).
    static WORD MutateCOS(CGObjCOS* pCOS, const BYTE* pRefObj, CGObjChar* pOwner); // 0x4EFD10
    // sub_4F0040 (object in eax, player pushed) / sub_4F00F0 (reference object in ecx, player in
    // ebx)
    // (sub_593F50), sub_4F0210 (__stdcall; sub_5829D0) (GObjPC_Transform.cpp). sub_4EFD10 is
    // CGObjPC::MutateCOS (GObjCOS_GoldPet.h), DB_Update_CHAR is GItemExpendable.h's.
    BOOL TransformToObject(CGObjChar* pObj);                // 0x4F0040
    void TransformToRef(const RefObjCommon* pRef);          // 0x4F00F0
    void EndTransform();                                    // 0x4F0210
    void ShowTalkMenu(DWORD dwCount, GOBJ_TALK_MENU_ITEM* pItems); // 0x4F0420
    // sub_4F0540 (player in eax; CGObjPC::vf214, sub_4F0420, sub_5107C0; GObjPC_Talk.cpp).
    // sub_4F0420
    // is CGObjPC::ShowTalkMenu (GObjChar.h).
    void ClearTalkMenu();                                   // 0x4F0540
    // sub_4F0750 (packet in eax, player in ecx): the 0xAA00 request of the shard manager.
    void OnShardMsgAA00(CMsg* pMsg);                        // 0x4F0750
    void SetSilk(int nSilk0, int nSilk1, int nSilk2, int nSend); // 0x4F0940
    // sub_4F0E80 (player in eax; sub_4E3BB0), sub_4F14C0 (player in eax; CUsedItemLimit::vf07),
    // sub_4F14D0 (player in eax; CGObjPC::vf394), sub_4F1550 (player in eax; CGObjPC::vf365),
    // sub_4F1560 (player in esi; CGObjPC::vf367) (GObjPC_CharState.cpp). sub_4F0F00 / 0x4F0F20 are
    // FleaMarket.h's CGObjPC::GetAvatarNoticeParam / CGObjPC::SetField21D4.
    void SerializeClientConfig();                           // 0x4F0E80
    // sub_4F0E90 (__thiscall player, team pushed; sub_4F0C90), sub_4F1130 (player in edi, result
    // pushed; sub_58D480) (GObjPC_Cmd.cpp). sub_4F0A00 / sub_4F0C90 / sub_4F10D0 are FleaMarket.h's
    // CGObjPC::NotifyIfBlocked, GameServerExtern.h's CGObjChar::ApplyJobEquipMove and GCharAutoCommandActor.h's
    // CGObjChar::CanUseStructure.
    void SetFreeBattleTeam(BYTE byTeam);                    // 0x4F0E90
    // Obj::SetField_0x21D4 (0x4F0F20, player in eax, value in ecx)
    void SetField21D4(DWORD dwValue);                       // 0x4F0F20
    void CheckSiegeWeaponAuthority(WORD* pwResult);         // 0x4F1130
    CTimedJob* FindKind10Service();                // 0x4F14C0
    BOOL IsMap2030Total1();                                 // 0x4F14D0
    void CheckAvatarRentalItems();                          // 0x4F1550
    void SendLocalTime();                                   // 0x4F1560
    // sub_4F1DA0 (player in ecx; CGObjPC::vf214, sub_4E73D0, sub_4E9110, sub_4E9480, sub_617360,
    // sub_617950, sub_618FE0): the token map emptied.
    void ReleaseTokens();                                   // 0x4F1DA0
    // sub_4F1EE0 (player in ecx, update in edx, kind pushed; sub_618930): the price of the kind
    // (the value nKind of the price block of the update) is taken from the stacks of the kind in
    // their order; one sub-update 0x0F per stack used goes into the update.
    void PayWithTokens(STORAGE_UPDATE* pUpdate, int nKind); // 0x4F1EE0
    // OptLvGroupOp::ctor (0x4F2250, __stdcall; CGObjPC::vf212): the seven operations into
    // m_vecAlchemyMeritOp in group order (Rarity, OptLv, ATTR, three AlchemyMeritOp, Class); a
    // failed allocation is stored as NULL. 1.
    BOOL CreateAlchemyMeritOps();                           // 0x4F2250
    // sub_4F23C0 (player in edi; CGObjPC::vf214): every operation freed, the vector emptied.
    void DeleteAlchemyMeritOps();                           // 0x4F23C0
    // sub_4F2640 (__stdcall; sub_50B4E0): the alchemy merit of an item: the merits of the groups
    // (but 2 and 5), the attribute merits weighed by the variance, the magic parameters weighed by
    // group 4, the sum looked up in the table of group 5. 0 for an item that cannot be traded or
    // has no category.
    float CalcAlchemyMerit(CGItem* pItem);                  // 0x4F2640
    // sub_4F2A80 (player in ecx, code name in eax): registers the item in the collection book.
    BOOL RegisterCollectionBookItem(const char* pszCodeName); // 0x4F2A80
    // sub_4F2B10 (player in eax; GObjPC_TailHelpers.cpp): the days added to open market goods paid
    // with cash (0xA3 / 0xA4 / 0xA8 logs).
    int GetOpenMarketTicketDays();                          // 0x4F2B10
    // sub_4F2B50 (__stdcall): the teleport request 0x705A of a player (answer 0xB05A).
    void OnTeleportRequest(CMsg* pMsg);                     // 0x4F2B50
    // sub_506740 (__stdcall; CGObjPC::vf415): runs the stored request (kinds 3 .. 8); answers
    // 0xB150 / 0xB151 / 0x34A8.
    void ExecuteMakeStuff();                                // 0x506740
    // sub_506E20 (player in ecx): the 0x7150 request (answer 0xB150): byte 2 starts a request of
    // the kind that follows, anything else cancels a running one.
    void OnReinforceReq(CMsg* pMsg);                        // 0x506E20
    // sub_506EE0 (player in ecx): the 0x7151 request (answer 0xB151), the same way.
    void OnStoneEnchantReq(CMsg* pMsg);                     // 0x506EE0
    // sub_506FA0 (player in ecx): the 0x716A socket request: 1 cancels, 2 an insertion, 3 / 4 a
    // new socket or an erased stone (by the kind byte).
    void OnSocketReq(CMsg* pMsg);                           // 0x506FA0
    // sub_5070C0 (__stdcall): a new socket (kind 8) or an erased socket stone (kind 10), run at
    // once.
    void SocketMakeOrErase(BYTE byKind, CMsg* pMsg);        // 0x5070C0
    // sub_507420 (packet in ebx; player, kind pushed): stores a socket stone insertion (kind 9).
    void PrepareSocketInsert(BYTE byKind, CMsg* pMsg);      // 0x507420
    // sub_5076A0 (__stdcall; CGObjPC::vf415): runs the stored socket stone insertion (kind 9);
    // answers 0xB16A.
    void ExecuteSocketInsert();                             // 0x5076A0
    // sub_507910 (player in ecx): the 0x34A8 avatar enchant request (kind 7).
    void OnAvatarEnchantReq(CMsg* pMsg);                    // 0x507910
    // sub_5079C0 (player in ecx): the 0x34AA request: an NPC blesses an avatar item.
    void OnBlessAvatarItemReq(CMsg* pMsg);                  // 0x5079C0
    // sub_507CF0 (__stdcall): stores a make-stuff request of the kind (the item count, then the
    // inventory slots).
    void PrepareMakeStuff(BYTE byKind, CMsg* pMsg);         // 0x507CF0
    // sub_50A100 (player in ecx): the 0x7155 request: byte 2 starts a job of the kind that follows
    // (unless one is active), anything else cancels (answer 0xB155 {1, 1}).
    void OnMakeStuffReq(CMsg* pMsg);                        // 0x50A100
    // sub_50A1B0 (__stdcall; sub_50A100): the request of the kind is checked, stored and its first
    // step run.
    void StartMakeStuff(BYTE byKind, CMsg* pMsg);           // 0x50A1B0
    // sub_50A460 (player in edi; CGObjPC::vf415): the next step of the stored job.
    void ContinueMakeStuff();                               // 0x50A460
    // sub_50C160 (__stdcall): the 0x7157 request: the equipment resolution (answer 0xB157 {1}).
    void OnResolveEquipReq(CMsg* pMsg);                     // 0x50C160
    // sub_50EF70 (GS41): logs the player out of the world (bSave 0 from the 0x7804 request).
    void Logout(BOOL bSave);                                // 0x50EF70
    // sub_50EFF0 (GObjPC_Msg.cpp): the 0x7005 logout request (answer 0xB005).
    void OnLogoutReq(CMsg* pMsg);                           // 0x50EFF0
    void ApplyEquipChanges(STORAGE_UPDATE* pUpdate, WORD* pwResult); // 0x50F1F0
    // sub_50FAF0 (__thiscall player): the first target of another player is selected (0xB045).
    void OnSelectTargetOfReq(CMsg* pMsg);                   // 0x50FAF0
    // sub_50FE50 (__thiscall player): an object is selected through the world controller (slot 13).
    void OnWorldSelectReq(CMsg* pMsg);                      // 0x50FE50
    // sub_50FEE0 (__thiscall player): the resurrection option of a dead player.
    void OnResurrectReq(CMsg* pMsg);                        // 0x50FEE0
    // sub_510250 (__thiscall player): the interaction request of an NPC (answer 0xB046).
    void OnNPCTalkReq(CMsg* pMsg);                          // 0x510250
    // sub_510660 (__thiscall player): the close request of an NPC talk.
    void OnCloseNPCReq(CMsg* pMsg);                         // 0x510660
    // sub_5107C0 (__thiscall player; CGObjPC::vf85 / vf163): the menu ends (the talk menu items
    // go).
    void TerminateMenuReq();                                // 0x5107C0
    // sub_510980 (__thiscall player; "PC::UseItem"): the use of an inventory item (0xB04C).
    void OnUseItemReq(CMsg* pMsg);                          // 0x510980
    // sub_5112F0 / sub_5113B0 (__thiscall player): one stat point into strength (0xB050) /
    // intellect (0xB051).
    void OnStrPointReq(CMsg* /*pMsg*/);                     // 0x5112F0
    void OnIntPointReq(CMsg* /*pMsg*/);                     // 0x5113B0
    // GS34 (GObjPCState.h): CGObjPC::SendStatUpdate (sub_4E3FB0), CGObjPC::Sub4E4170,
    // CGObjPC::UpdateExpRates (sub_4E30D0), CGObjPC::SetStateByte0D (sub_4E2910),
    // CGObjPC::Sub4E4360 /
    // _Sub4E43E0 / _Sub4E43A0, CGObjPC::OnGainExpInCamp (sub_4E41F0). GS38: sub_4FC960 / sub_4FCB00
    // are CGObjPC_COSManager::RefreshCartInventory / ShareExpWithGoldPet.
    // sub_511470 (strength points in eax, player in ebx, intellect points pushed;
    // GObjPC_StatPoints.cpp): the stat points are invested; 1 on success.
    int InvestStatPoints(int nStr, int nInt);               // 0x511470
    // sub_511570 (player in ecx): the gacha request of an NPC (answer 0xB118 on an error).
    void OnGachaReq(CMsg* pMsg);                            // 0x511570
    // sub_5115E0 (player in ecx): interaction 18 of an NPC (answer 0xB119 on an error).
    void OnInteraction18Req(CMsg* pMsg);                    // 0x5115E0
    // sub_511640 / sub_511730 (__thiscall player): the two service requests (0xB15F / 0xB160).
    void OnServiceUseReq(CMsg* pMsg);                       // 0x511640
    void OnServiceUse2Req(CMsg* pMsg);                      // 0x511730
    // sub_511800 (__thiscall player): the item mall shop of an ID (0xB121 on an error).
    void OnSilkmallShopReq(CMsg* pMsg);                     // 0x511800
    // sub_511860 (ID in eax, player in edi; sub_5118A0): the NPC of the ID for a player's request;
    // 1, its error or 3 when it does not offer interaction 1.
    WORD FindTradeNPC(DWORD dwTargetID);                    // 0x511860
    // sub_5118A0 (__thiscall player): the buy back request (0xB168 on an error).
    void OnBuyBackReq(CMsg* pMsg);                          // 0x5118A0
    // sub_511910 (__thiscall player): the chest request of an NPC (0xB03C on an error).
    void OnChestReq(CMsg* pMsg);                            // 0x511910
    // sub_5119B0 (player in ecx): mounting / dismounting a COS (answer 0xB0CB on an error).
    void OnMountReq(CMsg* pMsg);                            // 0x5119B0
    // sub_511A60 (__thiscall player): a pet goes back into its item (0xB116 on an error).
    void OnCOSStoreReq(CMsg* pMsg);                         // 0x511A60
    // sub_511BB0 (__thiscall player): the name of a COS (0xB117 on an error).
    void OnCOSRenameReq(CMsg* pMsg);                        // 0x511BB0
    // sub_511D10 (__thiscall player): the option of a gold / silk pet (0xB420).
    void OnPetOptionReq(CMsg* pMsg);                        // 0x511D10
    // sub_511DE0 (player in ecx): a command for the player's COS of the ID.
    WORD OnCOSCommandReq(CMsg* pMsg);                       // 0x511DE0
    // sub_511E00 (__thiscall player): the release of a COS (0xB0C6).
    void OnCOSReleaseReq(CMsg* pMsg);                       // 0x511E00
    // NoOp_4 (0x511EF0; player in ecx, data in edi; CGItemCOSSummoner::vf304): the pet data goes to
    // the COS manager (CGObjPC_COSManager::AddPetData).
    BOOL AddPetData(CharData* pData);                       // 0x511EF0
    // GObjPC_Requests.cpp: PC::RelaseCOS (0x511F00; reason block in eax, flag in cl, edx, player in
    // esi, the game ID
    // of the COS pushed): the COS of the player is released.
    void ReleaseCOS(DWORD* pdwReason, BYTE byFlag, DWORD dwArg, DWORD_PTR dwCOSGameID); // 0x511F00
    // sub_511F40 (__thiscall player): the cart is sold to an NPC (0xB0C7).
    void OnCOSSellReq(CMsg* pMsg);                          // 0x511F40
    // sub_5120F0 / sub_5122B0 / sub_512540 / sub_512C20 / sub_512E70 / sub_513190 (__thiscall
    // player): join a job (0xB0E1), leave it (0xB0E2), the nick name (0xB0E3), the ranking
    // (0xB0E4), the reward (0xB0E5) and the old jobs (0xB0E6).
    void OnTrijobJoinReq(CMsg* pMsg);                       // 0x5120F0
    void OnTrijobLeaveReq(CMsg* pMsg);                      // 0x5122B0
    void OnTrijobNickNameReq(CMsg* pMsg);                   // 0x512540
    void OnTrijobRankingReq(CMsg* pMsg);                    // 0x512C20
    void OnTrijobRewardReq(CMsg* pMsg);                     // 0x512E70
    void OnTrijobOldDataReq(CMsg* pMsg);                    // 0x513190
    // sub_513250 (__thiscall player): the repair requests 0x703E / 0x703F (0xB03E / 0xB03F).
    void OnRepairReq(CMsg* pMsg);                           // 0x513250
    // sub_513410 (__thiscall player): the NPC becomes the designated return point (0xB059).
    void OnDesignateReq(CMsg* pMsg);                        // 0x513410
    // sub_513590 (__thiscall player; a handler of the message table): the teleport request of a
    // player whose target is handled by the shard manager: the world / instance DWORD of the target
    // and the JID go with the whole request to the shard manager (0x7CE6 kind 4); errors 0xB05A.
    void OnTeleportRelayReq(CMsg* pMsg);                    // 0x513590
    // Part 42 (GObjPC_Teleport.cpp as well):
    // sub_513A70 (player in ebx, link pushed; CGObjPC::vf309, sub_4F2B50): the restrictions of the
    // link for the player (RestrictBindMethod 0: the first failing one is returned; 1 asserts and
    // returns 2); the items of the restrictions 5 are taken from the inventory. 1 when they pass,
    // else the error code.
    WORD CheckTeleportLink(const RefTeleLink* pLink);       // 0x513A70
    // sub_513EA0 (__thiscall player, request unused): the running teleport is cancelled unless its
    // target is AJ_TARGET_SLOT183; 0xB05B 6 when the player does not teleport.
    void OnTeleportCancelReq(CMsg* /*pMsg*/);               // 0x513EA0
    // sub_513F20 (GObjPC_Shard.cpp; text, player): the GM command log of the player.
    void LogGMCommand(const std::string* pText);            // 0x513F20
    // sub_513F90 (player in esi; sub_5143B0): the player may found a party (1 or the error).
    WORD CheckPartyMaster();                                // 0x513F90
    // sub_514010 (inviter in eax, target in esi; sub_5143B0, sub_514560): the target may be invited
    // (in a battle arena only into his own team).
    WORD CheckPartyInvitee(CGObjPC* pTarget);               // 0x514010
    // sub_514170 / sub_514260 / sub_5142C0 / sub_514300 (player in esi; CPartyManager sub_5BF4D0 /
    // sub_5BF500 / sub_5BF530 / sub_5BF570): the party matching checks: a new entry, the master of
    // an entry, an entry, the join of a matching party.
    WORD CheckPartyMatchingForm();                          // 0x514170
    WORD CheckPartyMatchingMaster();                        // 0x514260
    WORD CheckPartyMatchingEntry();                         // 0x5142C0
    WORD CheckPartyMatchingJoin();                          // 0x514300
    // Request handlers (__thiscall player, request pushed; the player's message table):
    // sub_5143B0: a party with the target is founded (target ID, party type; 0xB060).
    void OnPartyCreateReq(CMsg* pMsg);                      // 0x5143B0
    // sub_5144E0 (player in esi, mode pushed; sub_4DEF90): the player leaves his party (mode 3, 1
    // for the leave reason 4).
    void LeaveParty(int nMode);                             // 0x5144E0
    // sub_514560: the target is invited into the party (0xB062).
    void OnPartyInviteReq(CMsg* pMsg);                      // 0x514560
    // sub_5146D0: the master kicks the member of the JID (no answer).
    void OnPartyKickReq(CMsg* pMsg);                        // 0x5146D0
    // sub_514860 / sub_5148B0: two party matching requests handled by the party manager (0xB06C /
    // 0xB06D on a refusal).
    void OnPartyMatchingReqA(CMsg* pMsg);                   // 0x514860
    void OnPartyMatchingReqB(CMsg* pMsg);                   // 0x5148B0
    // sub_514900: a party matching request relayed to the shard manager (0xBC00 / 0xB06D); a player
    // without a party adds his member info when the request's BYTE is 1.
    void OnPartyMatchingRelayReq(CMsg* pMsg);               // 0x514900
    // sub_514B20 (player in eax, out pushed; sub_514CE0): the player may found a guild; a running
    // guild penalty (timed job 2 / 1) gives 0x4C3C with its seconds left in *pdwPenalty.
    WORD CheckGuildCreate(DWORD* pdwPenalty);               // 0x514B20
    // sub_514C40 (target in esi, inviter pushed; sub_514F10): the target may join the guild.
    WORD CheckGuildInvitee(CGObjPC* pInviter);              // 0x514C40
    // sub_514CE0: a guild is founded at a guild NPC (the penalty answer {2, 0x4C3C, seconds};
    // 0xB0F0).
    void OnGuildCreateReq(CMsg* pMsg);                      // 0x514CE0
    // sub_514F10: a player is invited into the guild (0xB0F3).
    void OnGuildInviteReq(CMsg* pMsg);                      // 0x514F10
    // sub_515070: the player leaves his guild (0xB0F2; the master gets no answer).
    void OnGuildLeaveReq(CMsg* pMsg);                       // 0x515070
    // sub_5151D0: a member of the name is kicked (0xB0F4).
    void OnGuildKickReq(CMsg* pMsg);                        // 0x5151D0
    // sub_515340: the master disbands the guild (0xB0F1; the checks before the NPC answer 0xB0F4).
    void OnGuildDisbandReq(CMsg* pMsg);                     // 0x515340
    // sub_515490 (error in ax; sub_515820, sub_5158F0, sub_526910, sub_526A50, sub_526E20): the
    // result of a trade step ends the trade (2, 3, 5, 0x1811, 0x181B, 0x181C, 0x181F, 0x1820,
    // 0x1823, 0x1825, 0x1841).
    static BOOL IsTradeCloseError(WORD wError);             // 0x515490
    // sub_5154E0: a trade with the target player (closer than 320; a running trade with another
    // player is cancelled first; 0xB081).
    void OnTradeReq(CMsg* pMsg);                            // 0x5154E0
    // sub_515820 / sub_5158F0: the confirm (0xB082) and the exchange (0xB083) of the trade.
    void OnTradeConfirmReq(CMsg* pMsg);                     // 0x515820
    void OnTradeExchangeReq(CMsg* pMsg);                    // 0x5158F0
    // sub_5159C0 (also sub_5154E0 with a message of its own): the trade is cancelled (0x182C;
    // 0xB084).
    void OnTradeCancelReq(CMsg* pMsg);                      // 0x5159C0
    // sub_515AB0: the mastery request (DWORD mastery ID, BYTE); the relations hear 0x20 when the
    // skill block took it (no answer here).
    void OnMasteryReq(CMsg* pMsg);                          // 0x515AB0
    // sub_515B30: the berserk request (kind 1 starts it with a full gauge; 0xB0A7 on a refusal).
    void OnBerserkReq(CMsg* pMsg);                          // 0x515B30
    // sub_515D10 (player in eax; sub_515F10, sub_516270): slot 7 of the world context controller
    // (asserted FALSE without one): a stall may be opened or visited here.
    BOOL IsFMarketAllowed();                                // 0x515D10
    // sub_515D40 (player in ecx): the player owns his stall (+0x1CC4 set, state block +6 == 4 and
    // the owner of the stall).
    BOOL IsFMarketOwner();                                  // 0x515D40
    // sub_515D70 (owner in ecx, visitor in edi; sub_516270): CFleaMarket::CanEnter of the stall of
    // the owner, 3 when he does not own one.
    WORD CanEnterFMarket(CGObjPC* pVisitor);                // 0x515D70
    // sub_515DA0 (error in eax, player in esi; sub_4DEF00): the owner closes his stall (the manager
    // closes it with the error; the log 0x47 with the kind of the reason).
    void CloseOwnFMarket(WORD wError);                      // 0x515DA0
    // sub_515E90 (stall in eax, owner flag in ecx, player in edi): the stall of the player
    // (+0x1CC4) and the state block +6 (4 owner, 2 visitor, 0 none); the inventory of an owner is
    // protected from the penalty drop while the stall is open.
    void SetFMarket(CFleaMarket* pMarket, BOOL bOwner);     // 0x515E90
    // sub_515EE0 (player in eax; sub_4DEF00): a visitor (or the owner) leaves the stall.
    void LeaveFMarket();                                    // 0x515EE0
    // Request handlers (__thiscall player, request pushed; the player's message table):
    // sub_515F10 the stall opens (0xB0B1), sub_5161B0 a change of the owner (0xB0BA, the answer
    // goes to every participant), sub_516270 a visitor enters the stall of the target (0xB0B3),
    // sub_5164C0 a visitor leaves (0xB0B5; a player who is no visitor is disconnected).
    void OnFMarketOpenReq(CMsg* pMsg);                      // 0x515F10
    void OnFMarketChangeReq(CMsg* pMsg);                    // 0x5161B0
    // sub_516250 (__stdcall request): the request is skipped (a handler of the message table).
    void OnSkippedReq(CMsg* pMsg);                          // 0x516250
    void OnFMarketEnterReq(CMsg* pMsg);                     // 0x516270
    void OnFMarketLeaveReq(CMsg* /*pMsg*/);                 // 0x5164C0
    // sub_516670 (__thiscall player): the menu entry chosen in the talk with the target NPC.
    void OnTalkMenuSelectReq(CMsg* pMsg);                   // 0x516670
    // sub_5167D0 (player, request): the quest of the ID to the quest manager (sub_571B80).
    void OnQuestReq5167D0(CMsg* pMsg);                      // 0x5167D0
    // sub_516870 (__thiscall player): QuestData1 bits of the QEVENT_GUIDE quest (0xB0EA).
    void OnEventGuideReq(CMsg* pMsg);                       // 0x516870
    // sub_5169D0 / sub_516BB0: the skill restoration items (the item's RefObjID, a DWORD, a BYTE;
    // 0xB202 / 0xB203 {2, error} unless the skill block posted the job).
    void OnSkillRestoreReq(CMsg* pMsg);                     // 0x5169D0
    void OnSkillRestore2Req(CMsg* pMsg);                    // 0x516BB0
    // sub_516DA0 / sub_516EA0 / sub_5170B0 / sub_517250 / sub_517300 / sub_5173E0 / sub_517600:
    // the guild requests answered with 0xB0FA / 0xB0F9 (two names) / 0xB0FB (a target) / 0xB0FD (a
    // guild ID) / 0xB103 / 0xB104 (pairs) / 0xB105.
    void OnGuildReqB0FA(CMsg* pMsg);                        // 0x516DA0
    void OnGuildReqB0F9(CMsg* pMsg);                        // 0x516EA0
    void OnGuildReqB0FB(CMsg* pMsg);                        // 0x5170B0
    void OnGuildReqB0FD(CMsg* pMsg);                        // 0x517250
    void OnGuildReqB103(CMsg* pMsg);                        // 0x517300
    void OnGuildReqB104(CMsg* pMsg);                        // 0x5173E0
    void OnGuildReqB105(CMsg* pMsg);                        // 0x517600
    // sub_517730: a vote of the guild through the vote manager (0xB107).
    void OnGuildVoteReq(CMsg* pMsg);                        // 0x517730
    // sub_5178B0 / sub_517980: 0xB250 / 0xB251 at a guild NPC.
    void OnGuildReqB250(CMsg* pMsg);                        // 0x5178B0
    void OnGuildReqB251(CMsg* pMsg);                        // 0x517980
    // sub_517A50: the guild storage at a guild NPC for the member that holds the guild lock
    // (CGObjNPCNPC::OnAvatarStorageRequest; 0xB252).
    void OnGuildStorageReq(CMsg* pMsg);                     // 0x517A50
    // sub_517B70 / sub_517CC0 / sub_517D60 / sub_517E30: 0xB256 (DWORD, text) / 0xB258 (DWORD) /
    // 0xB259 (NPC, BYTE) / 0xB0FF (DWORD, BYTE).
    void OnGuildReqB256(CMsg* pMsg);                        // 0x517B70
    void OnGuildReqB258(CMsg* pMsg);                        // 0x517CC0
    void OnGuildReqB259(CMsg* pMsg);                        // 0x517D60
    void OnGuildReqB0FF(CMsg* pMsg);                        // 0x517E30
    // sub_517E90: the guild data at a guild NPC ({1, the guild}; 0xB501).
    void OnGuildInfoReq(CMsg* pMsg);                        // 0x517E90
    // sub_517F90 / sub_5180B0: 0xB302 (a name) / 0xB304 (a DWORD).
    void OnMessengerReqB302(CMsg* pMsg);                    // 0x517F90
    void OnMessengerReqB304(CMsg* pMsg);                    // 0x5180B0
    // sub_518120: two names through the name check (the first refused: 2, the second: 0x6410;
    // 0xB309).
    void OnMessengerReqB309(CMsg* pMsg);                    // 0x518120
    // sub_518330: a mail to the members of the guild (kind 1: the listed names that are members,
    // guild level 3; kind 2: every listed name, guild level 4); a name or text the check refuses
    // ends the request without an answer (0xB30C).
    void OnGuildMailReq(CMsg* pMsg);                        // 0x518330
    // sub_518780 / sub_5187D0: 0xB308 / 0xB30A (a BYTE).
    void OnMessengerReqB308(CMsg* pMsg);                    // 0x518780
    void OnMessengerReqB30A(CMsg* pMsg);                    // 0x5187D0
    // sub_518820: a guild war against the guild of the name (0xB110).
    void OnGuildWarReq(CMsg* pMsg);                         // 0x518820
    // sub_5189A0 / sub_518A80: 0xB114 / 0xB113 at a guild NPC.
    void OnGuildReqB114(CMsg* pMsg);                        // 0x5189A0
    void OnGuildReqB113(CMsg* pMsg);                        // 0x518A80
    // sub_518B50 (__thiscall player, request pushed): the auto invest request (BYTE setting).
    void OnAutoInvestReq(CMsg* pMsg);                       // 0x518B50
    // sub_518B80 (player in eax, auto invest byte pushed; sub_4E4D90, sub_518B50): the auto invest
    // setting of the record (AutoInvestExp; bit 0 only up to MaxLevel 19), told to the region as
    // 0xB402 {GameID, setting}; nothing when it is refused or unchanged.
    void SetAutoInvest(BYTE byAutoInvest);                  // 0x518B80
    // sub_518C20 (__thiscall player, request pushed; CGObjPC::vf358; GObjPC_Requests.cpp): the
    // 0x7158 request of the client configuration (ClientConfig.h).
    void OnClientConfigRequest(CMsg* pMsg);                 // 0x518C20
    // sub_518CD0 (__thiscall player): two BYTEs of the request go to the shard manager as 0x711B
    // {JID, GameID, BYTE, BYTE}; no answer.
    void RelayRequest711B(CMsg* pMsg);                      // 0x518CD0
    // sub_518DB0 (__thiscall player): the whisper block list (kind 1 add, 2 remove, a name; 0xB30D
    // {kind, result}; no answer when the block list posted the job).
    void OnWhisperBlockReq(CMsg* pMsg);                     // 0x518DB0
    // sub_518FD0: a camp is founded at an NPC with interaction 3 (0xB470; the refusal 0x681C
    // carries the DWORD of the check: {2, 0x681C, DWORD}).
    void OnCampCreateReq(CMsg* pMsg);                       // 0x518FD0
    // sub_519120: the leader request 0xB471 (the refusal 0x681D carries the DWORD of the check).
    void OnCampReqB471(CMsg* pMsg);                         // 0x519120
    // sub_519230: the leader invites the player of the game ID (0xB472; a level up to 39 joins as
    // a trainee, up to 59 as a mentor).
    void OnCampInviteReq(CMsg* pMsg);                       // 0x519230
    // sub_5193A0: the leader removes the member of the name (0xB473).
    void OnCampKickReq(CMsg* pMsg);                         // 0x5193A0
    // sub_519510: a member leaves the camp (0xB474).
    void OnCampLeaveReq(CMsg* pMsg);                        // 0x519510
    // sub_519600: a member graduates (0xB475; a trainee rates with a BYTE index 0 .. 4).
    void OnCampGraduateReq(CMsg* pMsg);                     // 0x519600
    // sub_519770: the leader graduates the member of the name (0xB476).
    void OnCampGraduateMemberReq(CMsg* pMsg);               // 0x519770
    // sub_519900: the leader sends two names (0xB477; a name taken in the shard database ends the
    // request without an answer).
    void OnCampReqB477(CMsg* pMsg);                         // 0x519900
    // sub_519AD0: the request 0xB478 at an NPC with interaction 3.
    void OnCampReqB478(CMsg* pMsg);                         // 0x519AD0
    // sub_519C70 / sub_519CC0: the requests 0xB47D / 0xB47E, read by the manager.
    void OnCampReqB47D(CMsg* pMsg);                         // 0x519C70
    void OnCampReqB47E(CMsg* pMsg);                         // 0x519CC0
    // sub_519D40: a member (not the leader) whose save-up buff runs 60 minutes or more tells the
    // shard manager 0x7C84 {own name, leader name, RemainBuffPoint}; no answer.
    void OnCampBuffNoticeReq(CMsg* /*pMsg*/);               // 0x519D40
    // sub_519E60 (__thiscall player, request pushed): {NPC game ID, kind, ...}: the NPC must offer
    // the interaction of the kind (23 .. 27, 31, 40; not for the kinds 22 / 23, which take the
    // game ID itself); a refusal is answered {kind, 2, WORD error} (3 interaction, 5 kind).
    void OnSiegeNPCReq(CMsg* pMsg);                         // 0x519E60
    // sub_51A4F0 (player in eax, kind in cl, request in esi; the GM command 32): the jobs 10, 11,
    // 12
    // and 21 of the manager without an NPC; 0 for the other kinds.
    int RunSiegeGMJob(CMsg* pMsg, BYTE byKind);             // 0x51A4F0
    // sub_51A5B0 (__thiscall player, request pushed): {DWORD}: the player is moved to a random
    // structure of the fortress (timed job 2 / 5 of 600 seconds); 0xB05D {2, WORD error} on a
    // refusal (3 no fortress, 2 no structure, 0x7C09 the world, 0x7C08 the timed job runs, or the
    // result of the manager's check).
    void OnFortressTeleportReq(CMsg* pMsg);                 // 0x51A5B0
    // sub_51A7E0 (__thiscall player): a BYTE to the battle arena manager (sub_669350 with the JID
    // and the request); no answer here.
    void OnBattleArenaReq(CMsg* pMsg);                      // 0x51A7E0
    // sub_51A840 (__thiscall player): {kind, BYTE}: the service entry of the kind of the player's
    // timed job manager gets the BYTE (sub_653560); nothing without one.
    void OnServiceEntryReq(CMsg* pMsg);                     // 0x51A840
    // sub_51A8C0 (__thiscall player): {NPC ID}: AQ_ItemQuotation selects the quotation of the NPC
    // for the player (posted with 0; a failure is logged).
    void OnItemQuotationReq(CMsg* pMsg);                    // 0x51A8C0
    // sub_51A960 (__stdcall player, mask; sub_4C8D10): the trijob state 0x34D5 of the mask to the
    // player.
    void SendTrijobState(DWORD dwMask);                     // 0x51A960
    // sub_51AD80 (__thiscall player): the association reputation at an association NPC (0xB4DF).
    void OnAssociationInfoReq(CMsg* pMsg);                  // 0x51AD80
    // sub_51B240 (__thiscall player): the two values of both association reputations (0xB4E0).
    void OnAssociationReputationReq(CMsg* /*pMsg*/);        // 0x51B240
    // sub_51B370 (__thiscall player): the reward items chosen at the talk NPC (0xB515).
    void OnRewardSelectReq(CMsg* pMsg);                     // 0x51B370
    // sub_51B580 (player in eax; the NPC talk kind 35, GObjPC_NPCTalk.cpp): 0x7016 while
    // CGObjPC::NotifyIfBlocked (kind 1) refuses; else the motion 4 ends, slot 426 runs and the search starts
    // (state 9); 1.
    WORD StartOpenMarketSearch();                           // 0x51B580
    // sub_51B5D0 (player in esi; sub_4DEF00, sub_4DF050): the open market search of the player
    // ends.
    void EndOpenMarketSearch();                             // 0x51B5D0
    // sub_51B610 (__thiscall player): the search ends (0xB507 {1}).
    void OnOpenMarketSearchEndReq(CMsg* /*pMsg*/);          // 0x51B610
    // sub_51B7B0 (__thiscall player, request pushed; GObjPC_FreeBattle.cpp, part 43): {team 0 ..
    // 5}:
    // the player joins the free battle team (0x3041 {GameID, 2, 1, 10} to the region while the
    // state 0x13 job runs) or leaves it with team 0 while the job runs. A refusal is 0xB516 with
    // 0x8006 (join), 0x8008 (leave), 0x800A (state) or 0x8007 (a job suit is worn).
    void OnFreeBattleTeamReq(CMsg* pMsg);                   // 0x51B7B0
    BOOL WearsJobSuit();                                    // 0x51BA00
    void RefuseFreeBattle(BYTE byTeam, BYTE byCurrentTeam); // 0x51BA30
    // sub_51BA80 (__thiscall player): an NPC with interaction 38 answers 0xB518 {1}.
    void OnCallUserNPCReq(CMsg* pMsg);                      // 0x51BA80
    // sub_51BB70 (__thiscall player): {NPC ID}: the party master (2 members or more) calls the
    // party: 0x7C00 / 0x7D1B {position, 15.0} to the shard manager (0xB519 on a refusal: 0x1C33
    // no party, 0x1C34 not the master).
    void OnPartyCallReq(CMsg* pMsg);                        // 0x51BB70
    // sub_51BD60 (__thiscall player): {JID}: the party master calls the member of the JID (0xB51A
    // on a refusal; 0x1C35 the member is in the same world); the log 0xF4.
    void OnPartyCallMemberReq(CMsg* pMsg);                  // 0x51BD60
    // sub_51BF10 (GObjPC_Shard.cpp, part 43): the same relay as 0xBC00 / 0xB51A.
    void RelayRequestB51A(CMsg* pMsg);                      // 0x51BF10
    // sub_51C050 (__thiscall player): {NPC ID}: the player returns to his saved place (0xB51D {1};
    // 0x1C36 dead, 0x1C10 with a cart).
    void OnReturnToSavedPlaceReq(CMsg* pMsg);               // 0x51C050
    // sub_51DE90 (__thiscall player, request pushed)
    void OnGMCommandReq(CMsg* pMsg);                        // 0x51DE90
    // The default entry of the message table (j_CGObjChar::vf376) and the requests only the
    // message table reaches (GObjPC_MsgHandler.cpp; filler sub_50D0C0).
    int DefaultMsgHandler(CMsg* pMsg);                      // 0x50EF60
    void OnLogoutCancelReq(CMsg* /*pMsg*/);                 // 0x50F130
    void OnPartyLeaveReq(CMsg* /*pMsg*/);                   // 0x514530
    void OnPartyMatchingRegisterReq(CMsg* pMsg);            // 0x514750
    void OnPartyMatchingChangeReq(CMsg* pMsg);              // 0x5147C0
    void OnPartyMatchingDeleteReq(CMsg* pMsg);              // 0x514810
    void OnPartyMatchingCancelReq(CMsg* /*pMsg*/);          // 0x514AF0
    void OnCampBoardRegisterReq(CMsg* pMsg);                // 0x519B80
    void OnCampBoardChangeReq(CMsg* pMsg);                  // 0x519BD0
    void OnCampBoardRemoveReq(CMsg* pMsg);                  // 0x519C20
    void OnCampRelayReq(CMsg* pMsg);                        // 0x519D10
    void OnFlagWorldParticipationReq(CMsg* /*pMsg*/);       // 0x51A7B0
    void OnGuildLeaveAllianceReq(CMsg* /*pMsg*/);           // 0x5171D0
    void OnGuildWarHostileReq(CMsg* pMsg);                  // 0x518930
    void OnGuildVoteCandidatesReq(CMsg* pMsg);              // 0x5176D0
    void OnReleaseMercenariesReq(CMsg* pMsg);               // 0x517D20
    void OnOverlappedJobResultReq(CMsg* pMsg);              // 0x5157F0
    void OnLearnSkillReq(CMsg* pMsg);                       // 0x515A60
    void OnFMarketCloseReq(CMsg* pMsg);                     // 0x516130
    void OnFMarketBuyReq(CMsg* pMsg);                       // 0x516560
    void OnNoOpReq(CMsg* /*pMsg*/);                         // 0x9BF500
    void OnQuestReqB0D8(CMsg* pMsg);                        // 0x516780
    void OnQuestReqB0DB(CMsg* pMsg);                        // 0x516820
    void OnShardLocaleCheckReq(CMsg* pMsg);                 // 0x516960
    void OnSkippedReq70ED(CMsg* pMsg);                      // 0x5169A0
    void OnMessengerRelayReq(CMsg* pMsg);                   // 0x518080
    void OnMemoListReq(CMsg* /*pMsg*/);                     // 0x5180F0
    void OnResolveEquipCheckedReq(CMsg* pMsg);              // 0x50C140
    void OnOpenMarketGoodsDetailReq(CMsg* pMsg);            // 0x51B780
    void OnOpenMarketPutonReq(CMsg* pMsg);                  // 0x51B6C0
    void OnOpenMarketPutoutReq(CMsg* pMsg);                 // 0x51B6F0
    void OnOpenMarketPurchaseReq(CMsg* pMsg);               // 0x51B660
    void OnOpenMarketReceiptReq(CMsg* pMsg);                // 0x51B750
    void OnOpenMarketSearchReq(CMsg* pMsg);                 // 0x51B720
    void OnOpenMarketSelectReq(CMsg* pMsg);                 // 0x51B690
    // sub_5237B0 (owner in ecx, mode in eax, flag pushed; GObjPC_Trijob.cpp): the trader state of
    // the owner: on a change 0x30E8 {state}; a player who is no trader any more loses value +0x20.
    void UpdateTraderState(int nMode, BYTE byFlag);         // 0x5237B0
    // 0x523960
    static WORD CheckAlliedStorageMove(CGItem** ppItem, STORAGE_UPDATE* pUpdate,
                                       CGStorage* pInventory, CGStorage* pPetInventory);
    WORD AttachJobEquipItem(STORAGE_UPDATE* pUpdate);       // 0x524950
    WORD DetachJobEquipItem(STORAGE_UPDATE* pUpdate);       // 0x524B20
    WORD AttachEquipItem(STORAGE_UPDATE* pUpdate);          // 0x524CD0
    WORD DetachEquipItem(STORAGE_UPDATE* pUpdate);          // 0x5255E0
    WORD AttachAvatarItem(STORAGE_UPDATE* pUpdate);         // 0x525950
    WORD DetachAvatarItem(STORAGE_UPDATE* pUpdate);         // 0x525AC0
    WORD DetachAvatarAttachment(STORAGE_UPDATE* pUpdate);   // 0x525C50
    WORD SelectPickReceiver(CGItem* pItem, STORAGE_UPDATE* pUpdate); // 0x525DC0
    // sub_5297E0 (job in bl, player in edi, error pushed; sub_605120): the player may enter the job
    // mode byJob: *pwError 1 and TRUE; 4 gives 1 and FALSE; else 0x189E (another trijob), 0x189F
    // (no
    // nickname: FALSE is the 0 of lstrlenA), 0x18A2 (a PK region), 0x18A0 (in a party or a party
    // matching).
    BOOL CanEnterJobMode(BYTE byJob, WORD* pwError);        // 0x5297E0
    // sub_529880 (player in esi; sub_52CA60 jumps to it for CSiegeWorldContextController::vf07,
    // sub_604E40): no stall, alive, no trade state and the state byte 7 not 1 / 3.
    BOOL IsFreeForJobMode();                                // 0x529880
    int SelectObject(CGObjChar* pObj);                      // 0x52B040
    // sub_5C6080 (__thiscall on the player; sub_4DEF90): the player's entry in his guild forgets
    // the
    // player (member +0x10). sub_5C6080 (__thiscall on the player): the guild member leaves
    // (sub_4DEF90; sub_5C62E0 before it is CGuild::GatherSkillPoints, GObjPC_Exp.h). Guild.cpp.
    void GuildSub5C6080();                                  // 0x5C6080
    // sub_5DEE80 (__thiscall on the player; sub_4DEF90): the player's entry in his camp forgets the
    // player (member +0x38). sub_5DEE80 (__thiscall on the player, after the training camp manager
    // is asserted; TrainingCamp.cpp).
    void TrainingCampSub5DEE80();                           // 0x5DEE80
    CInstancePC* GetPCRecord();                             // rewrite helper
    CGStorage* GetStorage(DWORD dwKind);                    // rewrite helper
    PC_TRIJOB_BLOCK* GetTrijobBlock();                      // rewrite helper
    // sub_48B840 (player in esi): CGObjMobile::GetMoveAngle (defined in GObjMobile.cpp); the angle
    // goes to slot 172.
    float PrepareWorldEntry();                              // rewrite helper
    // sub_4A8AD0 (__stdcall): the network messages of the player.
    void PumpNetMsg();                                      // rewrite helper
    BYTE& RidingFlag();                                     // rewrite helper
    // slot 330 (+0x528): summons the COS of the character data for the item.
    void SummonCOS(CharData* pData, CGItem* pItem, WORD* pwResult); // rewrite helper
    // slot 329 (+0x524): summons a new COS of the reference object for the item.
    BOOL SummonNewCOS(const RefObjCommon* pRefCOS, CGItem* pItem, WORD* pwResult); // rewrite helper
    CMsg* BuildRelay(CMsg* pMsg, DWORD dwFirst);            // rewrite helper
    DWORD CharID();                                         // rewrite helper
    BOOL FindCallNPC(CMsg* pMsg, BYTE byInteraction);       // rewrite helper
    BOOL FindCampNPC(CMsg* pMsg);                           // rewrite helper
    BOOL FindGuildNPC(CMsg* pMsg, CGObjChar** ppNPC);       // rewrite helper
    void FinishTradeStep(CMsg* pMsg, WORD wAck, WORD wResult); // rewrite helper
    CFleaMarket* GetStall();                                // rewrite helper
    CGuildCommon* Guild();                                  // rewrite helper
    BOOL IsInNoPartyWorld();                                // rewrite helper
    BOOL IsSlotUsable(int nSlot);                           // rewrite helper
    BOOL MenuAllowed();                                     // rewrite helper
    DWORD_PTR* MenuContext();                                   // rewrite helper
    void OnGuildNPCRequest(CMsg* pMsg, const GUILD_NPC_REQUEST& request); // rewrite helper
    void SendRideState(BYTE byRiding, CGObjChar* pRide);    // rewrite helper
    void SendTransform();                                   // rewrite helper

    static CChunkAllocatorST<CGObjPC>   s_Pool;                 // 0xCD3A20

public:
    DWORD                       m_bTalking;         // +1CA0 1 when a talk starts (slot 227)
    DWORD                       m_dw1CA4;           // +1CA4
    __int64                     m_nChestGold;       // +1CA8 the gold of the chest
    DWORD_PTR                   m_dw1CB0;           // +1CB0
    DWORD                       m_dw1CB4;           // +1CB4
    CParty*                     m_pParty;           // +1CB8 the party (+08 ID, +10 flags)
    CGuild*                     m_pGuildMember;     // +1CBC the guild (CGuild, Guild.h)
    DWORD                       m_dwTradeID;        // +1CC0 0 without a trade
    CFleaMarket*                m_pStall;           // +1CC4 the stall (FleaMarket.h)
    CMessenger*                 m_pMessenger;       // +1CC8 (MessengerMgr.h)
    CTrainingCampCommon*        m_pTrainingCamp;    // +1CCC
    DWORD                       m_dwPartyMatchingID; // +1CD0
    DWORD                       m_dw1CD4;           // +1CD4
    float                       m_fExpRate;         // +1CD8
    float                       m_fSpRate;          // +1CDC
    DWORD                       m_dwLostExp;        // +1CE0 the lost experience
    int                         m_nLockCount;       // +1CE4 the counted Unlock (Transaction.h)
    CGObjPC_COSManager          m_COSManager;       // +1CE8
    CPotionRecovery             m_PotionRecovery;   // +1D58 slots 212 / 214 / 415
    CGStorage                   m_Chest;            // +1D74 GOBJ_STORAGE_CHEST
    CGObjPC_QuestManager        m_QuestManager;     // +1D98
    CGObjPC_SpotManager         m_SpotManager;      // +1DE8
    CTimedJobManagerForPC       m_TimedJobMgr;      // +1DFC slot 374
    PC_STATIC_AVATAR            m_StaticAvatar;     // +1F20
    PC_STATE_BLOCK              m_StateBlock;       // +1F28 CGObj::m_pLifeState
    PC_BLOCK_1F40               m_Block1F40;        // +1F40
    PC_CHAT_LIMITER             m_ChatLimiter;      // +1FA0 slot 398
    PC_TRIJOB_BLOCK             m_Trijob;           // +1FB4
    WMGR::CWhisperManager       m_WhisperMgr;       // +1FC0
    CGStorage                   m_GuildChest;       // +1FD8 GOBJ_STORAGE_GUILD_CHEST
    DWORD                       m_dw1FFC;           // +1FFC
    __int64                     m_nGuildChestGold;  // +2000 the gold of the guild chest
    CBuyBackList                m_BuyBackList;      // +2008
    DWORD_PTR                   m_adw2018[6];       // +2018
    std::map<DWORD, PC_MAP2030_VALUE> m_map2030;    // +2030 (its size +0x2038 is tested)
    DWORD                       m_dw203C;           // +203C
    STORAGE_UPDATE              m_StorageUpdate;    // +2040
    DWORD                       m_dw2178;           // +2178
    DWORD                       m_dw217C;           // +217C
    DWORD                       m_dw2180;           // +2180 sub_4EB3F0
    DWORD                       m_dw2184;           // +2184
    DWORD                       m_adw2188[3];       // +2188 (LogBuilder.h)
    std::list<PC_LIST2194_ENTRY> m_lst2194;         // +2194
    PC_TRANSFORM                m_Transform;        // +21A0 slot 294 writes it when set
    DWORD                       m_dw21D4;           // +21D4 the DWORD of the 0x30B8 notice
    CDBRecord*                  m_pRecord21D8;      // +21D8 (AQ_StorageExpander kind 3)
    COpenMarketAgent            m_OpenMarketAgent;  // +21DC
    BYTE                        m_byFreeBattleTeam; // +21EC 1 .. 5 in a free battle team
    BYTE                        m_pad21ED[3];       // +21ED
    std::vector<DWORD>          m_vec21F0;          // +21F0
    std::vector<DWORD>          m_vec2200;          // +2200
    PC_MAKESTUFF_STATE          m_MakeStuff;        // +2210
    BYTE                        m_pad227E[2];       // +227E
    float                       m_fDropRate;        // +2280 the drop / pet experience rate
    GOBJ_PLACE                  m_Place2284;        // +2284 (w0A not set by the ctor)
    DWORD                       m_dw229C;           // +229C
    DWORD                       m_dw22A0;           // +22A0
    GObjPCTokenMap              m_mapToken;         // +22A4
    std::vector<AlchemyMeritOp*> m_vecAlchemyMeritOp; // +22B0 AlchemyMeritOp.h
    PC_BLOCK_22C0               m_Block22C0;        // +22C0
    CPCClientConfig             m_ClientConfig;     // +22D0
    BYTE                        m_pad22FF;          // +22FF
    DWORD                       m_dw2300;           // +2300
    DWORD                       m_dw2304;           // +2304

public:
    // Former free functions (R4b2, CGObjPC placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    void ClearRecordDirty(unsigned int nGroup);             // rewrite helper

public:
    // Former free functions (R4b3, CGObjPC): the GS address of the body when it has one copy,
    // else see the comment at the definition (SR_ShardManager address).
    const std::string* GetBlock128Name(BOOL* pbFound);      // SM address at the definition
    // sub_4E4580 (player in eax; 0, the second DWORD, the first DWORD of the 0x7C85 packet).
    void UpdateTrainingCampExpBuff(int nKind, DWORD dwValue, DWORD dwDonor); // SM address at the definition
    // sub_4E4D00 (player in eax, value in esi, argument pushed; GObjPC_Exp.cpp): the Hwan count
    // (RemainHwanCount) offset by the signed value.
    void AddHwanCount(int nValue, int nArg);                // SM address at the definition
    // sub_4F0A00 (player in edi, kind pushed): 1 (after 0x3405 with the end time) while the command
    // source keeps a block time of the kind (0: extra 4, 1: extra 3); the requests are refused then.
    int NotifyIfBlocked(BYTE byKind);                       // 0x4F0A00
    // sub_4F0F00 (player in edx): the DWORD of the 0x30B8 notice (+0x21D4 when set).
    DWORD GetAvatarNoticeParam();                           // SM address at the definition
    CMsg* AllocClientMsg(WORD wOpcode);                     // SM address at the definition
    void ChangeGold(__int64 nAmount, int nReason, int n1, int n2); // SM address at the definition
    // SM address at the definition
    void CreateItemByCodeName(int nArg1, const char* pszCodeName, int nCount, DWORD* pdwResult,
                              int nArg5, int nArg6, int nArg7, int nArg8, int nArg9, int nArg10,
                              int nArg11, int nArg12);
    DWORD Field1CF0();                                      // SM address at the definition
    DWORD GetC0C();                                         // SM address at the definition
    DWORD GetCharID();                                      // SM address at the definition
    __int64 GetCharID64();                                  // SM address at the definition
    CCmdSrcNet* GetCmdSource();                             // SM address at the definition
    // The inventory (CGObjChar +0x1C10); its first 13 slots are the equipment when the storage
    // type is 0.
    CGStorage* GetInventory()
    {
        return &m_Inventory;
    }
    const char* GetName2();                                 // SM address at the definition
    COpenMarketAgent* GetOpenMarketAgent();                 // SM address at the definition
    BYTE* GetParty();                                       // SM address at the definition
    CInstancePC* GetRecord();                               // SM address at the definition
    // sub_4F1A30 (__stdcall; sub_4F1EE0, sub_617360): the stacks of the kind; with bRefresh 1 the
    // inventory (from slot 13) is searched first and a non-empty result replaces the entry (an empty
    // one leaves it). NULL without an entry. Another kind is asserted (no item name then).
    std::vector<GOBJPC_TOKEN>* GetTokens(int nKind, int bRefresh); // SM address at the definition
    CDBRecord* GetTrijobRecord();                           // SM address at the definition
    CDBRecord* GetTrijobSafeTradeRecord();                  // SM address at the definition
    BOOL IsBusy1CBC();                                      // SM address at the definition
    BOOL IsInSpecialState128();                             // SM address at the definition
    BOOL IsSaveReportedToPC();                              // SM address at the definition
    void SendClientMsg(CMsg* pMsg);                         // SM address at the definition
    BYTE* StateBlock();                                     // SM address at the definition

    // The trade of the player's cart (TrijobMgr.cpp).
    // sub_60BDD0 (player in eax): the continent of the player's region: 0 for CHINA, West_China,
    // Oasis_Kingdom, Roc; 1 for Eu, Am, Ca, DELTA, SD, KingsValley; else 2 (asserted).
    int GetTradeContinentSide();
    // sub_60C1F0 (cart in eax, player in ecx): the trade scale of the cart's goods (NULL: the
    // player's cart): the count of speciality goods * 348 / the level value of the player's
    // level (20 .. 140), divided by 40 / the cart's size factor; a value between 0 and 1 counts
    // as 1. 0 without a cart, for a cart that is no cart or with an empty inventory.
    int GetTradeGoodsScale(CGObjCOS* pCOS);
    // sub_60C160 (player in eax): GetTradeGoodsScale of the player's cart; a cart with slot 188:
    // (scale * 1.55 - 1) / TRADE_MON_FACTOR + 1; else above TRADESCALE1_AMOUNT_MAX
    // (scale - 1) / TRADE_MON_FACTOR + 1, otherwise 1. 0 when the scale is 0.
    int GetTradeMonsterCount();
    // sub_60C360 (player in ebx; CGPackageItem::CalcPrice): the highest inventory value the
    // player's cart may carry: (int)(the level value of the player's level * 10 * 0.125) *
    // (TRADESCALE3_AMOUNT_MAX / 348) * 348, times 40 / the cart's size factor (rarity factor,
    // else Speed2). 0 without a cart or for a cart that is no cart.
    __int64 GetCartValueLimit();
    // sub_60C4B0 (player in eax, count pushed): the count (at least 1, doubled for rand() % 100
    // below 2) plus the higher of the player's level and the highest mastery level, minus 4 (at
    // least 16), plus 0 .. 3 (rand() / 32767 as a float, times -4, truncated), minus 1.
    int RollTradeLevel(int nCount);
    // sub_60C330 (player in ecx; PC_TRIJOB_BLOCK::CheckSafeTrade): the step 0 .. 5 of the goods
    // scale of the player's cart among the trade scale limits (unsigned).
    BYTE GetTradeScaleLevel();
    // sub_60BF30 (cart in eax, player in esi; Caravan::Update): the thief / hunter monsters of
    // the trade around the cart (see the definition). 1; 0 without a count.
    int SpawnTradeRaiders(CGObjCOS* pCOS);
    // sub_411560 (player in esi; kind, ID pushed; Game.cpp): 1 when the service set (slot 374)
    // holds an entry of the kind for the reference ID, 0 without a set; sub_4115A0: the entry
    // of kind 12 (vf4 +0x10: its time, vf5 +0x14: its instance), NULL without one.
    int HasTimedJob(int nCategory, DWORD dwJobID);
    CTimedJob* FindEnterWorldGroupJob(DWORD dwJobID);
};

C_ASSERT(FIELD_OFFSET(CGObjPC, m_bTalking) == 0x1CA0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_nChestGold) == 0x1CA8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_pParty) == 0x1CB8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_fExpRate) == 0x1CD8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_COSManager) == 0x1CE8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_PotionRecovery) == 0x1D58);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Chest) == 0x1D74);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_QuestManager) == 0x1D98);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_SpotManager) == 0x1DE8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_TimedJobMgr) == 0x1DFC);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_StaticAvatar) == 0x1F20);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_StateBlock) == 0x1F28);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Block1F40) == 0x1F40);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_ChatLimiter) == 0x1FA0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Trijob) == 0x1FB4);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_WhisperMgr) == 0x1FC0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_GuildChest) == 0x1FD8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_nGuildChestGold) == 0x2000);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_BuyBackList) == 0x2008);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_map2030) == 0x2030);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_StorageUpdate) == 0x2040);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_dw2178) == 0x2178);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_lst2194) == 0x2194);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Transform) == 0x21A0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_pRecord21D8) == 0x21D8);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_OpenMarketAgent) == 0x21DC);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_byFreeBattleTeam) == 0x21EC);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_vec21F0) == 0x21F0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_vec2200) == 0x2200);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_MakeStuff) == 0x2210);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_fDropRate) == 0x2280);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Place2284) == 0x2284);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_mapToken) == 0x22A4);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_vecAlchemyMeritOp) == 0x22B0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_Block22C0) == 0x22C0);

C_ASSERT(FIELD_OFFSET(CGObjPC, m_ClientConfig) == 0x22D0);

C_ASSERT(sizeof(CGObjPC) == 0x2308);

// sub_4DE260 (the factory's TypeID 1-1): GObjPool_NewPC (GObjFactory.h), GObjPC.cpp.

// The party of a player (+0x1CB8; BYTE +0x10 bit 0: the experience is shared, bit 1: the items,
// DWORD +0x0C the JID of the master, +0x1C the member count). NULL when the object is not a player:
// callers cast any character to CGObjPC for it.
inline BYTE* CGObjPC::GetParty()
{
    return IsPC() ? (BYTE*)m_pParty : NULL;
}

// sub_5BCF30: CParty::GiveHwanPoints (Party.h).

// ---------------------------------------------------------------------------------------------
// Helpers of the CGObjPC parts in GObjPC.cpp (inlined members of other classes that the
// compiler emitted here)

// sub_4DD590 (TypeID in eax; CGObjCOS_Assaulter::vf356, sub_546E60, sub_547C70): COS 1-2-3-8.
BOOL TypeID_Is1_2_3_8(const WORD* pwTypeID);

// sub_4DE0A0 (__thiscall; sub_4EDD20): bytes 0 / 1 / 2 and the DWORD +4 (shifted by 24) as one
// 64-bit value (edx:eax).
unsigned __int64 PackBytes3Dword(const BYTE* pData);

// 0x616E50: CGPackageItem::GetFirstItem (GPackageItem.h).

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC.cpp calls.

class CGItem;

class CGObjPC;

class CReferenceData;

// AlchemyMeritOp.cpp: the alchemy merit operations of a player (the vector +0x22B0 of CGObjPC,
// seven 8-byte objects made by CGObjPC::CreateAlchemyMeritOps). Each one reads one value of an
// item (slot 0) and looks the merit of that value up in the merit table of its group (slots 1 /
// 2, CReferenceData). The classes have no destructor slot: the player frees them with
// operator delete.

// ---------------------------------------------------------------------------------------------
// AlchemyMeritOp (vftable 0xAF60B8, 4 slots): groups 3 .. 5. The derived classes override slot 0
// (ATTRGroupOp also slot 2); slots 1 .. 3 are shared.

class AlchemyMeritOp
{
public:
    explicit AlchemyMeritOp(DWORD dwGroup)
        : m_dwGroup(dwGroup)
    {
    }

    // AlchemyMeritOp::vf00 (0x4DDB80): no value.
    virtual __int64 GetValue(CGItem* pItem) { return 0; }                  // 0
    // AlchemyMeritOp::vf01 (0x4F2610): the merit of the value in the table of the group.
    virtual float GetMerit(int nCategory, BYTE byValue);                    // 1
    // AlchemyMeritOp::vf02 (0x4F25B0): the merit of the item's value, 0 for an item without a
    // category.
    virtual float GetItemMerit(CGItem* pItem);                              // 2
    // AlchemyMeritOp::vf03 (0x4F2530): 0 weapon, 1 armor, 2 accessory, 3 shield; any other item
    // is asserted and 4.
    virtual int GetCategory(CGItem* pItem);                                 // 3

    DWORD   m_dwGroup;      // +04 the index in the vector
};

C_ASSERT(sizeof(AlchemyMeritOp) == 8);

// RarityGroupOp (vftable 0xAF60CC): group 0.
class RarityGroupOp : public AlchemyMeritOp
{
public:
    RarityGroupOp() : AlchemyMeritOp(0) {}

    // RarityGroupOp::vf00 (0x4F24A0): Rarity of the reference item, 0 without one.
    virtual __int64 GetValue(CGItem* pItem);                                // 0
};

// OptLvGroupOp (vftable 0xAF60E0): group 1.
class OptLvGroupOp : public AlchemyMeritOp
{
public:
    OptLvGroupOp() : AlchemyMeritOp(1) {}

    // OptLvGroupOp::vf00 (0x4F24C0): the total OptLevel (CGItem::GetOptLevel(pItem, 1, 0)).
    virtual __int64 GetValue(CGItem* pItem);                                // 0
};

// ATTRGroupOp (vftable 0xAF60F4): group 2.
class ATTRGroupOp : public AlchemyMeritOp
{
public:
    ATTRGroupOp() : AlchemyMeritOp(2) {}

    // ATTRGroupOp::vf00 (0x4F24E0): the Variance of the item record.
    virtual __int64 GetValue(CGItem* pItem);                                // 0
    // ATTRGroupOp::vf02 (0x4DDB90): always 0 (the variance is weighed per attribute by
    // CGObjPC::CalcAlchemyMerit).
    virtual float GetItemMerit(CGItem* pItem) { return 0.0f; }              // 2
};

// ClassGroupOp (vftable 0xAF6108): group 6.
class ClassGroupOp : public AlchemyMeritOp
{
public:
    ClassGroupOp() : AlchemyMeritOp(6) {}

    // ClassGroupOp::vf00 (0x4F24F0): the class within the degree (ItemClass 1 .. 3, BYTE
    // arithmetic), 0 without a reference item.
    virtual __int64 GetValue(CGItem* pItem);                                // 0
};

// ---------------------------------------------------------------------------------------------
// The operations of a player

// sub_6BF560 (chunk 65): CReferenceData::GetAlchemyMerit (ServerCommon\ReferenceData.h).

// GObjPC_Basic.cpp: the small slots of CGObjPC (command source, job, the world context
// controller, the ticks) and the equipment / cooldown helpers of 0x4E5920 .. 0x4EB850. The
// helpers other parts already call are declared where those parts declared them
// (GCharAutoCommandActor.h, GItemCOSSummoner.h, GItemEquip.h, GItemExpendable.h).

class CGObjPC;

class CGObjChar;

class CGItem;

class CGStorage;

class CGObjPC_COSManager;

struct RefObjCommon;

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Basic.cpp, not declared elsewhere yet

// sub_4E73D0 (job in edx, player in ecx) / sub_4E9110 (job in eax, player pushed): the
// asynchronous query of the player succeeded / failed (CGObjPC::vf373).
class AQ_Base;

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Basic.cpp calls

// GS36 (GObjPC_Calls.h): sub_4EB860 / sub_4EBA60 CGObjPC::NotifyTrainingCampExpBuff / _Buffs (the
// 60 s tick), sub_4F1550 CGObjPC::CheckAvatarRentalItems (10 s), sub_4F1560 CGObjPC::SendLocalTime
// (600 s).

// GS38: sub_4FCEF0 / sub_4FCDA0 are CGObjPC_COSManager::CanSummon / ShareGoldExp.
// sub_59E650: CGCharSkillBlock::GetWeaponSkillID (GObjChar.h).
// The slots of the world context controller (GameWorldContextEX +0x64): CWorldContextController
// (WorldContextController.h).

// GObjPC_COS.cpp: CGObjPC slots 329 / 330 (the COS summons) and the wrappers CGObjPC::SummonNewCOS
// / CGObjPC::SummonCOS (GItemCOSSummoner.h).

class CGItem;

class CGObjPC_COSManager;

// GS38: sub_4FBFD0 / sub_4FAA60 / sub_4FAAB0 are CGObjPC_COSManager::FindDataByCOSID /
// PostLoadJob / StoreCOS.

// GObjPC_Death.cpp: CGObjPC slot 311 and the death penalties (0x4E6820 .. 0x4E6EC0).

class CGObjChar;

class CGObjPC;

class CMsg;

struct STORAGE_UPDATE;

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Death.cpp

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Death.cpp calls

// GS34: sub_4E2830 CGObjPC::OffsetTrijobExp (GObjPCState.h). GS37: sub_4F76E0
// STORAGE_UPDATE::Write (GObjPC_StorageMsg.h).

// GObjPC_Exp.cpp: CGObjPC slot 92 (OffsetExpPoint), slot 420 (GainKillExp; GObjNPC.h's
// CGObjPC::GainKillExp calls it), sub_4E4D90 and sub_4E4D00 (CGObjPC::AddHwanCount, declared in
// GItemExpendableUse.h).

class CGObjPC;

class CGObjPC_COSManager;

class CGObjPC_QuestManager;

class CTrainingCampCommon;

struct TrainingCampMember;

class CGObjChar;

class CMsg;

namespace Quest { class CQuestManager; }

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Exp.cpp

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Exp.cpp calls

// GS57: sub_570CB0 is CGObjPC_QuestManager::PrepareQuestData: the default quest of a new level.

// GS73: sub_5DE6C0 is CTrainingCamp::SendMemberChanged (TrainingCamp.h).
// sub_5E3A20: TrainingCampMember::CountDonorBuffs (TrainingCampCommon.h).


// GObjPC_Jobs.cpp: CGObjPC slots 157 and 320 and the job helpers of 0x4E7210 .. 0x4E7350.
// GameDBJob_Post (sub_4E7350) is declared in BuyBackList.h, CGObjPC::SendError (sub_4E7250) in
// GameWorldExtern.h, CGObjPC::ApplyRepair (sub_4E7210) in GObjNPCNPC.h.

class CGObjChar;

class CGObjPC;

class CGObjPC_COSManager;

class CGObjPC_QuestManager;

struct PC_TRIJOB_BLOCK;

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Jobs.cpp, not declared elsewhere yet

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Jobs.cpp calls (slot 320)

// sub_60E240 (chunk 66): PC_TRIJOB_BLOCK::CollectUpdateQueries.

// GObjPC_Place.cpp: CGObjPC slots 235, 299 and 312. CGObjPC::OffsetItemDurability (the body of
// slot 312) is declared in GItemExpendable.h.

class CInstancePC;

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Place.cpp calls

// GS38: sub_4F9850 CInstancePC::SetPosition (GObjPCRecord.h).

// sub_59F0E0 (the skills follow the changed equipment): CGCharSkillBlock::ReapplyItemBuffs
// (GCharSkillBlock.h).

// GObjPC_Query.cpp: the answers of the asynchronous queries of a player (CGObjPC::vf373 calls
// CGObjPC::OnQuerySucceeded / CGObjPC::OnQueryFailed, declared in GObjPC_Basic.h), the storage
// update answer they send and the equipment swap of a storage update.

class CGObjPC;

class CGObjChar;

class CGItem;

class CDBRecord;

class AQ_COSManipulator;

class CGObjPC_COSManager;

class CTrainingCampCommon;

struct TrainingCampMember;

struct STORAGE_UPDATE;

struct PC_TRIJOB_BLOCK;

namespace Quest { class CQuestManager; }

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Query.cpp

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Query.cpp calls

// GS36 (GObjPC_Calls.h): sub_4F0940 CGObjPC::SetSilk, sub_4EDF80 CGObjPC::SendGachaNotice.

// GS37: sub_4F1DA0 CGObjPC::ReleaseTokens (GObjPC_Token.h). GS38: sub_4FAF60
// CGObjPC_COSManager::OnCOSJob; sub_418100 Game_OnTraderCart (GObjPC_COSManager.h).

// GS74: sub_5E3760 is TrainingCampMember::AddHonorPoint (TrainingCampCommon.h).

// The binding option operator 2 of a character (+0x1C64): slot 6 (+0x18) the options of an
// item put on, slot 7 (+0x1C) of an item taken off (__thiscall; character, item).
// BindingOptionOP_OnEquip: IBindingOptionOP::PutOnTheBindingItem (slot 6; LINKGAP pass 3).

// BindingOptionOP_OnUnequip: IBindingOptionOP::PutoutTheBindingItem (slot 7; LINKGAP pass 3).


// GObjPC_Social.cpp: the party, guild, training camp, trade and murder (PK) helpers of CGObjPC
// (0x4E6590, 0x4E7310, 0x4EA050 .. 0x4EB6B0). The helpers other parts already call are declared
// where those parts declared them (TradeMgr.h, GObjChar.h, GObj.h, AQCharData.h, GObjNPC.h,
// GItem.h, GItemExpendable.h, GObjCOS_Summoned.h, GCharAbnormalStatusMgr.h, GameExtern.h).

class CGObj;

class CGObjChar;

class CGObjPC;

class CAlliance;

class CGuildManager;

struct GuildMember;

class CFlagWorldManager;

class CBattleArenaManager;

struct transaction;

struct GOBJ_PLACE;

// ---------------------------------------------------------------------------------------------
// Defined in GObjPC_Social.cpp, not declared elsewhere yet

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Social.cpp calls

// GS34: sub_4E2940 CGObjPC::SetPKState (GObjPCState.h). GS38: sub_4FDC70 is
// CGObjPC_COSManager::ApplyMercenaryGuildBonus.

// Alliance_GetCurCrestRev: CAlliance::GetCurCrestRevChecked (sub_5B9350; the calls 0x4E5E18 / 0x4EA3EE; LINKGAP pass 3).

// Slot 9 (+0x24) of the guild manager is CGuildMgrCommon::FindAlliance (GuildCommon.h).
// sub_5D0070: GuildMember::GetNickname (GuildCommon.h).
// sub_648220 / sub_646160: CFlagWorldManager::HasWorld / Sub646160 (FlagWorld.h).
// GS96: sub_6676C0 (world / layer in eax, manager in ecx): an arena world. sub_669C80 is
// CBattleArenaManager::AreEnemies (BattleArena.h).
// BattleArenaManager_HasWorld: CBattleArenaManager::IsArenaSlotTimeOver (sub_6676C0; LINKGAP pass 3).

// GObjPC_Stream.cpp: CGObjPC slots 291 .. 294 and 310.

class CByteStream;

class CGObjPC;

class CGCharSkillBlock;

class CGObjPC_COSManager;

class CGObjPC_QuestManager;

class CGObjPC_SpotManager;

class CFlagWorldManager;

class CBattleArenaManager;

struct PC_TRIJOB_BLOCK;

struct PC_BLOCK_22C0;

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjPC_Stream.cpp calls

// sub_69E530 is PC_BLOCK_22C0::WriteToStream (GObjPC.h).
// sub_60E370: PC_TRIJOB_BLOCK::WriteToStream (GObjPC.h).
// sub_645B70: CFlagWorldManager::WriteToStream (FlagWorld.h).
// sub_669F00: CBattleArenaManager::WriteToStream (BattleArena.h).

class CMsg;

struct PC_BLOCK_22C0;

// GObjPC_TailHelpers.cpp: small helpers the compiler emitted after the members of CGObjPC
// (0x4F2A80 .. 0x4F8A50): inlined members of other classes, and the collection book calls of
// the player (CGObjPC slots 207 .. 210 and CGObjPC::RegisterCollectionBookItem).

// The request of an instance world (0x30 bytes): the world and the layer, then the create
// parameters (CGameWorldMgr::CreateInstanceWorld takes the first DWORD as the key and the
// parameters). The teleport answer of the player and the quest scripts (CQNO_*::vf103) build it
// on the stack.
struct GAMEWORLD_CREATE_REQUEST
{
    // sub_4F37F0 (__stdcall): world and layer 1, the parameters constructed.
    GAMEWORLD_CREATE_REQUEST();
    // sub_4F3850 (__stdcall): the parameters destructed.
    ~GAMEWORLD_CREATE_REQUEST();

    WORD                    wWorldID;       // +00
    WORD                    wLayer;         // +02
    sGameWorldCreateParam   Param;          // +04
};

C_ASSERT(FIELD_OFFSET(GAMEWORLD_CREATE_REQUEST, Param) == 0x04);

C_ASSERT(sizeof(GAMEWORLD_CREATE_REQUEST) == 0x30);

// sub_4F8820 (TypeID in eax; sub_4F2B50): TypeID 4-1-1-1.
BOOL TypeID_Is4_1_1_1(const WORD* pwTypeID);

// sub_4F8860 (time in ecx, out in esi; sub_4F0A00): the time packed into one DWORD from bit 0:
// year - 2000 (6 bits; wYear - 16), month (4), day (5), hour (5), minute (6), second (6).
DWORD* SystemTime_Pack(const SYSTEMTIME* pTime, DWORD* pdwOut);

// Original sub_4F88D0 reads the teleport link vector at +0x38 (begin pointer +0x3C).
// CGObjPC::UseTeleport now uses the typed RefTeleportRow::GetLink(0).

// sub_4F89F0 (map in eax, key pushed; CGObjPC::vf309, CGameWorld_Siege::vf43, sub_4F2B50,
// sub_6A7460, sub_6B5200, sub_6E3570, sub_6E4960): the value of the key, NULL without one.
typedef std::map<DWORD, void*> DwordPtrMap;

void* DwordPtrMap_Find(DwordPtrMap* pMap, DWORD dwKey);

// ---------------------------------------------------------------------------------------------
// Provided by GS103 (the collection book of the player, PC_BLOCK_22C0)

// sub_69E790, sub_69E9B0, sub_69EAA0, sub_69EB00, sub_69EC00: the members of PC_BLOCK_22C0
// (GObjPC.h, CollectionBook.cpp).

class CGObjPC;

struct STORAGE_UPDATE;

// GObjPC_Token.cpp: the token items of a player (CGObjPC::m_mapToken, +0x22A4): per kind the
// inventory stacks of the token item (6 .. 9 ITEM_ETC_SD_TOKEN_01 .. 04, 10 ITEM_ETC_ARENA_COIN)
// that the token shops are paid with.

// CGObj::vf225 (0x4823e0, slot 225 +0x384): clears dirty group nGroup (0 .. 63, asserted) of
// the object's record (+0x34). (R4b2: formerly GObj_ClearRecordDirty, AsyncQuery_OpenMarket.h.)
class CGuildCommon;

inline CGuildCommon* GObjPC_GetGuild(CGObjPC* pPC)
{
    return (CGuildCommon*)pPC->m_pGuildMember;
}

inline void CGObjPC::ClearRecordDirty(unsigned int nGroup)
{
    GObj_Cast(this)->ClearDirty(nGroup);
}
